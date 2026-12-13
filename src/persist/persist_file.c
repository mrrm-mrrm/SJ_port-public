// [DR-1.0.1 #183] persist: the save's one file (TA-1.0.1.7 §4.3, AD-5; TA-1.0.1 §4.8's frame;
// GD-1.0.1 PD-12, RL-20; coding plan CP_183 D-1, D-2, D-5 to D-8). Its CRC-32, its build from the
// three sections that hold the original codec's bytes and WorldOwners, and its reader's check. The
// sections' own checks are C5's (persist_sections_check, persist_original.c). Port-only functions:
// no trace (TA-1.0.1.7 §4.1), no state; the bytes go through no struct layout.
// [DR-1.0.1 #184] The save's three files packed into the one file before the commit, and the one
// file read whole for a load, which replaces the three-file read (TA-1.0.1.7 §4.3; coding plan
// CP_184 D-6, D-7). [DR-1.0.1 #173] The fifth section ECHP, the enemy crew table's entries
// 120-143 (TA-1.0.1.7 §4.3, GD:PD-69; coding plan CP_173 D-6 to D-8).
#include "persist/persist.h"
#include "persist_internal.h"

#include "engine/files/files.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The frame's sizes (D-1): a file is FRAME_SIZE + g + p + s + PERSIST_OWNR_SIZE +
// [DR-1.0.1 #173] PERSIST_ECHP_SIZE bytes, five sections (CP_173 D-6).
enum {
    TAG_SIZE = 4,
    HEADER_SIZE = 8, /* magic, format_version, section_count */
    ENTRY_SIZE = 12, /* tag, offset, length */
    SECTIONS = 5,
    TABLE_END = HEADER_SIZE + SECTIONS * ENTRY_SIZE,
    CRC_SIZE = 4,
    FRAME_SIZE = TABLE_END + CRC_SIZE
};
_Static_assert(TABLE_END == 68 && FRAME_SIZE == 72, "CP_173 D-6: the table ends at 68");

// The reflected polynomial (TA-1.0.1 §4.8); an enum cannot hold it in C17's int.
static const uint32_t crc_poly = 0xEDB88320u;

// WorldOwners' element counts, never its layout (D-7; CODE_GUIDELINE: no struct layout for I/O).
#define OWNR_PORTS (sizeof((WorldOwners *)0)->port / sizeof((WorldOwners *)0)->port[0])
#define OWNR_ROWS (sizeof((WorldOwners *)0)->building / sizeof((WorldOwners *)0)->building[0])
#define OWNR_SLOTS                                                                                 \
    (sizeof((WorldOwners *)0)->building[0] / sizeof((WorldOwners *)0)->building[0][0])
_Static_assert(OWNR_ROWS == OWNR_PORTS, "TA-1.0.1 §4.7: one row of buildings per port");
_Static_assert(PERSIST_OWNR_SIZE == 2 * (OWNR_PORTS + OWNR_ROWS * OWNR_SLOTS),
               "TA-1.0.1.7 §4.3: OWNR holds every owner as a uint16");

// [DR-1.0.1 #173] ECHP: the enemy crew table's entries past the .GSF's (CP_173 D-6).
_Static_assert(PERSIST_ECHP_SIZE == 2 * (WORLD_ENEMY_CREW_HP_SLOTS - WORLD_GSF_ENEMY_CREW_HP),
               "TA-1.0.1.7 §4.3: ECHP holds entries 120-143 as int16");

static const uint8_t g_magic[TAG_SIZE] = {'S', 'J', 'P', 'S'};

// Version 1's tags, in the table's and the file's order (TA-1.0.1.7 §4.3). [DR-1.0.1 #173] ECHP.
static const uint8_t g_tags[SECTIONS][TAG_SIZE] = {{'.', 'G', 'S', 'F'},
                                                   {'.', 'P', 'T', 'Y'},
                                                   {'.', 'S', 'F', 'I'},
                                                   {'O', 'W', 'N', 'R'},
                                                   {'E', 'C', 'H', 'P'}};

// Little-endian scalars at a byte pointer (D-8, as world.c's and persist_original.c's).
static uint16_t get_u16(const uint8_t *p)
{
    return (uint16_t)((uint32_t)p[0] | (uint32_t)p[1] << 8);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put_u16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
    p[2] = (uint8_t)(v >> 16 & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

// [DR-1.0.1 #173] ECHP's int16 in world.c's form: unsigned to signed through a bias, defined for
// every value (CP_173 D-6).
static int16_t get_i16(const uint8_t *p)
{
    return (int16_t)((int32_t)(get_u16(p) ^ 0x8000u) - 0x8000);
}

static void put_i16(uint8_t *p, int16_t v) { put_u16(p, (uint16_t)v); }

// D-2: bitwise, eight shifts per byte, no table and no state.
uint32_t persist_crc32(const uint8_t *bytes, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 0; i < size; i++) {
        crc ^= bytes[i];
        for (int k = 0; k < 8; k++) {
            crc = (crc & 1u) != 0 ? crc >> 1 ^ crc_poly : crc >> 1;
        }
    }
    return crc ^ 0xFFFFFFFFu;
}

// D-6: the check, the size, the bytes; *in, *owners and [DR-1.0.1 #173] enemy_crew_hp only read.
uint8_t *persist_file_build(const PersistSections *in, const WorldOwners *owners,
                            const int16_t *enemy_crew_hp, uint32_t *size)
{
    *size = 0;
    PARTY party;
    PersistSfiParts parts;
    if (!persist_sections_check(in, &party, &parts)) {
        return NULL;
    }
    uint32_t length[SECTIONS] = {in->gsf_size, in->pty_size, in->sfi_size, PERSIST_OWNR_SIZE,
                                 PERSIST_ECHP_SIZE};
    uint64_t total = FRAME_SIZE;
    for (int i = 0; i < SECTIONS; i++) {
        total += length[i];
    }
    // Offsets and lengths are uint32: a larger file could not say where its sections lie.
    if (total > UINT32_MAX) {
        return NULL;
    }
    uint8_t *file = malloc((size_t)total);
    if (file == NULL) {
        return NULL;
    }

    memcpy(file, g_magic, TAG_SIZE);
    put_u16(file + 4, PERSIST_FORMAT_VERSION);
    put_u16(file + 6, SECTIONS);
    uint32_t offset[SECTIONS];
    uint32_t at = TABLE_END;
    for (int i = 0; i < SECTIONS; i++) {
        uint8_t *e = file + HEADER_SIZE + i * ENTRY_SIZE;
        offset[i] = at;
        memcpy(e, g_tags[i], TAG_SIZE);
        put_u32(e + 4, offset[i]);
        put_u32(e + 8, length[i]);
        at += length[i];
    }
    memcpy(file + offset[0], in->gsf, in->gsf_size);
    memcpy(file + offset[1], in->pty, in->pty_size);
    memcpy(file + offset[2], in->sfi, in->sfi_size);

    uint8_t *o = file + offset[3];
    for (size_t i = 0; i < OWNR_PORTS; i++, o += 2) {
        put_u16(o, owners->port[i]);
    }
    for (size_t i = 0; i < OWNR_ROWS; i++) {
        for (size_t j = 0; j < OWNR_SLOTS; j++, o += 2) {
            put_u16(o, owners->building[i][j]);
        }
    }
    // [DR-1.0.1 #173] CP_173 D-7: ECHP, the table's entries 120-143; 0-119 are never read.
    uint8_t *h = file + offset[4];
    for (size_t i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++, h += 2) {
        put_i16(h, enemy_crew_hp[i]);
    }

    put_u32(file + at, persist_crc32(file, at));
    *size = (uint32_t)total;
    return file;
}

// D-5's order: no read passes size, and *out, *owners and [DR-1.0.1 #173] enemy_crew_hp's entries
// 120-143 are written only after every check (CP_173 D-7).
bool persist_file_sections(const uint8_t *file, uint32_t size, PersistSections *out,
                           WorldOwners *owners, int16_t *enemy_crew_hp)
{
    if (size < HEADER_SIZE || memcmp(file, g_magic, TAG_SIZE) != 0) {
        return false;
    }
    uint16_t version = get_u16(file + 4);
    if (version == 0 || version > PERSIST_FORMAT_VERSION || get_u16(file + 6) != SECTIONS) {
        return false;
    }
    if (size < FRAME_SIZE ||
        persist_crc32(file, size - CRC_SIZE) != get_u32(file + size - CRC_SIZE)) {
        return false;
    }
    for (int i = 0; i < SECTIONS; i++) {
        if (memcmp(file + HEADER_SIZE + i * ENTRY_SIZE, g_tags[i], TAG_SIZE) != 0) {
            return false;
        }
    }
    // The layout in 64-bit sums, so no length wraps an offset round.
    uint32_t offset[SECTIONS];
    uint32_t length[SECTIONS];
    uint64_t end = TABLE_END;
    for (int i = 0; i < SECTIONS; i++) {
        const uint8_t *e = file + HEADER_SIZE + i * ENTRY_SIZE;
        offset[i] = get_u32(e + 4);
        length[i] = get_u32(e + 8);
        if (offset[i] != end) {
            return false;
        }
        end += length[i];
    }
    if (end != (uint64_t)size - CRC_SIZE) {
        return false;
    }

    PersistSections s = {.gsf = file + offset[0],
                         .pty = file + offset[1],
                         .sfi = file + offset[2],
                         .gsf_size = length[0],
                         .pty_size = length[1],
                         .sfi_size = length[2]};
    PARTY party;
    PersistSfiParts parts;
    if (!persist_sections_check(&s, &party, &parts) || length[3] != PERSIST_OWNR_SIZE ||
        length[4] != PERSIST_ECHP_SIZE) { // [DR-1.0.1 #173]
        return false;
    }

    *out = s;
    const uint8_t *o = file + offset[3];
    for (size_t i = 0; i < OWNR_PORTS; i++, o += 2) {
        owners->port[i] = get_u16(o);
    }
    for (size_t i = 0; i < OWNR_ROWS; i++) {
        for (size_t j = 0; j < OWNR_SLOTS; j++, o += 2) {
            owners->building[i][j] = get_u16(o);
        }
    }
    // [DR-1.0.1 #173] ECHP into entries 120-143 only.
    const uint8_t *h = file + offset[4];
    for (size_t i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++, h += 2) {
        enemy_crew_hp[i] = get_i16(h);
    }
    return true;
}

// ------------------------------------------------------------------------- the save's file

// [DR-1.0.1 #184] The file layer's 16-bit count (TA-1.0.1.5 AD-4).
enum { FILE_CALL_MAX = 0xFFFF, PACKED = 3 };

// [DR-1.0.1 #184] CP_184 D-6: the list's last three files, the .GSF, the .PTY and the .SFI, become
// the one file under the first's name; the list stays as it was until the build has succeeded.
bool persist_save_pack(PersistSave *save, const World *world)
{
    if (save == NULL || world == NULL || save->count < PACKED || save->count > PERSIST_FILES_MAX) {
        return false;
    }
    PersistFile *f = &save->files[save->count - PACKED];
    PersistSections in = {.gsf = f[0].bytes,
                          .pty = f[1].bytes,
                          .sfi = f[2].bytes,
                          .gsf_size = f[0].size,
                          .pty_size = f[1].size,
                          .sfi_size = f[2].size};
    uint32_t size = 0;
    uint8_t *file = persist_file_build(&in, &world->owners, world->enemy_crew_hp, &size);
    if (file == NULL) {
        return false;
    }
    for (int i = 0; i < PACKED; i++) {
        free(f[i].bytes);
        f[i].bytes = NULL;
        f[i].size = 0;
    }
    f[0].bytes = file;
    f[0].size = size;
    f[1].name[0] = '\0';
    f[2].name[0] = '\0';
    save->count = (int16_t)(save->count - (PACKED - 1));
    return true;
}

// [DR-1.0.1 #184] Moved from persist_original.c with its last caller (CP_184 D-7): a file read
// whole into malloc's bytes, in calls of at most FFFFh bytes; false, nothing held, when it cannot
// be opened, a read stops short or memory runs out.
static bool read_whole(const char *name, uint8_t **bytes, uint32_t *len)
{
    *bytes = NULL;
    *len = 0;
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        return false;
    }
    uint32_t n = files_open_length(f);
    uint8_t *p = malloc(n > 0 ? n : 1);
    uint32_t got = 0;
    while (p != NULL && got < n) {
        uint32_t want = n - got < FILE_CALL_MAX ? n - got : FILE_CALL_MAX;
        uint16_t k = file_read(f, p + got, want);
        if (k == 0) {
            break;
        }
        got += k;
    }
    file_close(f);
    if (p == NULL || got < n) {
        free(p);
        return false;
    }
    *bytes = p;
    *len = n;
    return true;
}

// [DR-1.0.1 #184] CP_184 D-7: the file read whole and checked, then *out filled as the three-file
// read filled it (TA-1.0.1.5 §4.3), the owners from OWNR; the .SFI copied into a block of its own,
// so persist_load_free stays the one free. [DR-1.0.1 #173] CP_173 D-8: the enemy crew table's
// entries 120-143 from ECHP, so the caller's never survive a successful read.
bool persist_save_read(const char *name, const World *current, PersistLoad *out)
{
    memset(out, 0, sizeof *out);
    uint8_t *file = NULL;
    uint32_t size = 0;
    if (name == NULL || current == NULL || !read_whole(name, &file, &size)) {
        return false;
    }
    PersistSections s;
    WorldOwners owners;
    int16_t crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0}; // [DR-1.0.1 #173]
    PersistSfiParts parts;
    memset(&parts, 0, sizeof parts);
    uint8_t *sfi = NULL;
    bool ok = persist_file_sections(file, size, &s, &owners, crew_hp) &&
              persist_sections_check(&s, &out->party, &parts);
    if (ok) {
        sfi = malloc(s.sfi_size > 0 ? s.sfi_size : 1u);
        ok = sfi != NULL;
    }
    if (ok) {
        memcpy(sfi, s.sfi, s.sfi_size);
        out->world = *current;
        world_gsf_read(s.gsf, &out->world);
        out->world.owners = owners;
        for (size_t i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
            out->world.enemy_crew_hp[i] = crew_hp[i]; // [DR-1.0.1 #173]
        }
        out->sfi = sfi;
        out->sfi_size = s.sfi_size;
        out->parts = parts;
    } else {
        memset(out, 0, sizeof *out);
    }
    free(file);
    return ok;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
