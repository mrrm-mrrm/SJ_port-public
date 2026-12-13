// [DR-1.0.1 #128] persist: the original codec's files (TA-1.0.1.5 §4.3, AD-4, AD-6, AD-7, AD-10;
// coding plan CP_128 D-2 to D-6). The byte work of SJ_decomp src/sf3/OVL01.c's save_game
// (OVL01:0000) and load_game (OVL01:07B1), step 4 of each (docs/formats/GSF.md "Saving and
// loading", ".SFI layout", "DEFAULT.NAM"), as port-only functions: no trace (TA-1.0.1.5 §4.1), no
// state (only static const tables at file scope). The .SFI's records are copied as bytes, through
// no struct layout (AD-7); the World and the party go through game/world's codecs. Every file goes
// through the file layer, the state files resolving to the current game (TA-1.0.1 §4.3 rule 2), and
// each file is read or written whole in calls of at most FFFFh bytes (AD-4).
//
// [DR-1.0.1 #148] persist_nam_path: the save a last-save record names (TA-1.0.1.6 §4.4; GD-1.0.1
// PD-9, PD-66; coding plan CP_148 D-5), port-only, beside persist_nam_encode.
//
// [DR-1.0.1 #183] persist_sections_check: the read's checks of the three parts on spans, shared
// with persist_file.c (TA-1.0.1.7 AD-5; coding plan CP_183 D-3, D-4).
//
// [DR-1.0.1 #184] The three-file read, persist_original_read, is gone with its read_whole: a save
// is read as the one file by persist_save_read (persist_file.c; TA-1.0.1.7 §4.3, CP_184 D-7).
//
// [DR-1.0.1 #339] persist_sfi_split's snapshot case (TA-1.0.1.11 §4.3, AD-6; CP_339 D-1).
#include "persist/persist.h"
#include "persist_internal.h"

#include "engine/files/files.h"
#include "engine/proc/proc.h"
#include "engine/util/util.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    PARTY_ITEMS = 160,      /* DEFAULT.PIM: 10 x 16 ITEMs */
    BLOCK_ITEMS = 16,       /* CREW.PIM: one block of ITEMs per sailor */
    PORTS = 6,              /* the .ROL files */
    RECORD_BUFFER = 550,    /* save_game's local_238 */
    LOG_CHUNK = 500,        /* CAPLOG.LOG's reads */
    FILE_CALL_MAX = 0xFFFF, /* the file layer's 16-bit count */
    COUNT_SIZE = 2,
    LENGTH_SIZE = 4,
    GROWTH_START = 128 * 1024
};

// OVL01's own table (src/sf3/GLOBALS.tsv g_port_numbers).
static const uint8_t g_port_numbers[PORTS] = {10, 20, 21, 30, 60, 70};

// The original's names (OVL01's strings).
static const char str_default_crw[] = "default.crw";
static const char str_opcrew_crw[] = "opcrew.crw";
static const char str_default_crg[] = "default.crg";
static const char str_default_pim[] = "default.pim";
static const char str_crew_pim[] = "crew.pim";
static const char str_port_rol_fmt[] = "port%d.rol";
static const char str_caplog_log[] = "caplog.log";

// Little-endian scalars at a byte pointer, as world.c's: unsigned to signed through a bias.
static int16_t get_i16(const uint8_t *p)
{
    uint16_t v = (uint16_t)((uint32_t)p[0] | (uint32_t)p[1] << 8);
    return (int16_t)((int32_t)(v ^ 0x8000u) - 0x8000);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8 & 0xFFu);
    p[2] = (uint8_t)(v >> 16 & 0xFFu);
    p[3] = (uint8_t)(v >> 24);
}

// A count of records: none for 0 or less (the original's signed loop).
static uint32_t records_of(int16_t count) { return count > 0 ? (uint32_t)count : 0u; }

// ------------------------------------------------------------------------------ DEFAULT.NAM

// save_game's file_write(DEFAULT.NAM, name, 3Ch), with GD-1.0.1 PD-13: the bytes after the name's
// NUL are zeros instead of the buffer's stale text.
void persist_nam_encode(const char *name, uint8_t out[PERSIST_NAM_SIZE])
{
    memset(out, 0, PERSIST_NAM_SIZE);
    for (size_t i = 0; i < PERSIST_NAM_SIZE && name[i] != '\0'; i++) {
        out[i] = (uint8_t)name[i];
    }
}

// [DR-1.0.1 #148] The save folder's DOS path and the save's extension (GD-1.0.1 PD-9). The longest
// name built, the folder, a 59-byte name and the extension, fits PERSIST_NAME_SIZE (CP_148 C-4).
static const char str_nam_folder[] = "C:\\SPELLJAM\\";
static const char str_nam_ext[] = ".gsf";
_Static_assert(sizeof str_nam_folder - 1 + PERSIST_NAM_SIZE - 1 + sizeof str_nam_ext - 1 <
                   PERSIST_NAME_SIZE,
               "CP_148 D-5: persist_nam_path's names fit PERSIST_NAME_SIZE");

// [DR-1.0.1 #148] folder, then the len bytes of name, then ".gsf" and the NUL, into out.
static void nam_join(char out[PERSIST_NAME_SIZE], const char *folder, const uint8_t *name,
                     size_t len)
{
    size_t n = strlen(folder);
    memcpy(out, folder, n);
    memcpy(out + n, name, len);
    memcpy(out + n + len, str_nam_ext, sizeof str_nam_ext);
}

// [DR-1.0.1 #148] TA-1.0.1.6 §4.4 (CP_148 C-4, D-5): GD-1.0.1 PD-9's mapping, PD-66's record with
// no NUL. A drive is files.h's, a letter of either case and ':' first. The resolution is lexical:
// no disk is touched. out is written only on true (CP_148 R-5). Port-only: no trace, no state.
// [DR-1.0.1 #182] TA-1.0.1.7 §4.4: false when the candidate does not resolve to FILES_SAVE.
bool persist_nam_path(const uint8_t record[PERSIST_NAM_SIZE], char out[PERSIST_NAME_SIZE])
{
    const uint8_t *nul = memchr(record, 0, PERSIST_NAM_SIZE);
    if (nul == NULL) {
        return false;
    }
    size_t len = (size_t)(nul - record);
    uint8_t first = record[0];
    bool drive =
        ((first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z')) && record[1] == ':';
    bool folder = memchr(record, '\\', len) != NULL;
    char candidate[PERSIST_NAME_SIZE];
    nam_join(candidate, drive || folder ? "" : str_nam_folder, record, len);
    FilesPlace place;
    if (files_resolve(candidate, &place) == FILES_OK && place.store == FILES_SAVE) {
        memcpy(out, candidate, strlen(candidate) + 1);
        return true;
    }
    // [DR-1.0.1 #182] TA-1.0.1.7 §4.4, PD-9 as amended: a name outside the save folder names
    // nothing; no fallback to its last component.
    return false;
}

// ------------------------------------------------------------------------------ the build

// The .SFI's bytes as they grow. After a failed growth the bytes are gone and the build goes on
// reading, so its error exits keep their order (D-4).
typedef struct SfiOut {
    uint8_t *bytes;
    size_t size;
    size_t cap;
    bool failed;
} SfiOut;

static void out_append(SfiOut *o, const uint8_t *src, size_t n)
{
    if (o->failed) {
        return;
    }
    if (n > (size_t)UINT32_MAX - o->size) {
        free(o->bytes);
        o->bytes = NULL;
        o->failed = true;
        return;
    }
    if (o->size + n > o->cap) {
        size_t cap = o->cap > 0 ? o->cap : (size_t)GROWTH_START;
        while (cap < o->size + n) {
            cap *= 2;
        }
        uint8_t *p = realloc(o->bytes, cap);
        if (p == NULL) {
            free(o->bytes);
            o->bytes = NULL;
            o->failed = true;
            return;
        }
        o->bytes = p;
        o->cap = cap;
    }
    memcpy(o->bytes + o->size, src, n);
    o->size += n;
}

// A counted file (save_game's DEFAULT.CRW, OPCREW.CRW, DEFAULT.CRG): its count word read into word
// and appended, then count reads of size bytes into rec, each appended whole (AD-7: a short read
// leaves the buffer's earlier bytes).
static void build_counted(SfiOut *o, FILEOBJ *f, uint8_t word[COUNT_SIZE], uint8_t *rec,
                          uint32_t size)
{
    file_read(f, word, COUNT_SIZE);
    out_append(o, word, COUNT_SIZE);
    uint32_t count = records_of(get_i16(word));
    for (uint32_t i = 0; i < count; i++) {
        file_read(f, rec, size);
        out_append(o, rec, size);
    }
}

// n reads of size bytes into rec, each appended whole (DEFAULT.PIM, CREW.PIM, a .ROL).
static void build_fixed(SfiOut *o, FILEOBJ *f, uint8_t *rec, uint32_t n, uint32_t size)
{
    for (uint32_t i = 0; i < n; i++) {
        file_read(f, rec, size);
        out_append(o, rec, size);
    }
}

// save_game's step 4 from the current game's files (OVL01:0000, after the .SFI's open).
uint8_t *persist_sfi_build(bool temp, int16_t sailor_count, uint32_t *size)
{
    uint8_t word[COUNT_SIZE] = {0};
    uint8_t rec[RECORD_BUFFER] = {0};
    SfiOut o = {NULL, 0, 0, false};

    FILEOBJ *f = file_open(str_default_crw, "r");
    if (f == NULL) {
        error_exit(0x80);
    }
    build_counted(&o, f, word, rec, CHARACTER_SIZE);
    file_close(f);

    f = temp ? NULL : file_open(str_opcrew_crw, "r");
    if (f == NULL) {
        memset(word, 0, sizeof word);
        out_append(&o, word, COUNT_SIZE);
    } else {
        build_counted(&o, f, word, rec, CHARACTER_SIZE);
        file_close(f);
    }

    f = file_open(str_default_crg, "r");
    if (f == NULL) {
        error_exit(0xAA);
    }
    build_counted(&o, f, word, rec, CARGO_SIZE);
    file_close(f);

    f = file_open(str_default_pim, "r");
    if (f == NULL) {
        error_exit(0xB8);
    }
    build_fixed(&o, f, rec, PARTY_ITEMS, ITEM_SIZE);
    file_close(f);

    f = file_open(str_crew_pim, "r");
    if (f == NULL) {
        error_exit(0xC7);
    }
    build_fixed(&o, f, rec, records_of(sailor_count) * BLOCK_ITEMS, ITEM_SIZE);
    file_close(f);

    for (int i = 0; i < PORTS; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_port_rol_fmt, (int)g_port_numbers[i]);
        f = file_open(g_sprintf_buf, "r");
        if (f == NULL) {
            error_exit(0xDA);
        }
        build_fixed(&o, f, rec, 1, ROL_SIZE);
        file_close(f);
    }

    // The original's seek to the end and tell give the length the file had at its open.
    uint8_t length[LENGTH_SIZE] = {0};
    f = file_open(str_caplog_log, "r");
    if (f == NULL) {
        out_append(&o, length, LENGTH_SIZE);
    } else {
        put_u32(length, files_open_length(f));
        out_append(&o, length, LENGTH_SIZE);
        for (;;) {
            uint16_t n = file_read(f, rec, LOG_CHUNK);
            if (n == 0) {
                break;
            }
            out_append(&o, rec, n);
        }
        file_close(f);
    }

    if (o.failed) {
        *size = 0;
        return NULL;
    }
    *size = (uint32_t)o.size;
    return o.bytes;
}

// ------------------------------------------------------------------------------ the read

// The .SFI's walk: a position that never passes its size.
typedef struct SfiWalk {
    const uint8_t *bytes;
    uint32_t size;
    uint32_t pos;
} SfiWalk;

// n bytes more, or false when fewer remain.
static bool need(SfiWalk *w, uint32_t n)
{
    if (n > w->size - w->pos) {
        return false;
    }
    w->pos += n;
    return true;
}

// A count word and its records: the part's offset, then its count.
static bool walk_counted(SfiWalk *w, uint32_t size, uint32_t *offset, int16_t *count)
{
    *offset = w->pos;
    if (!need(w, COUNT_SIZE)) {
        return false;
    }
    *count = get_i16(w->bytes + *offset);
    return need(w, records_of(*count) * size);
}

// load_game's reads of the .SFI (OVL01:07B1, step 4) as checks: every part the original reads
// must be there (AD-6), the parts' offsets and counts kept.
static bool walk_parts(const uint8_t *bytes, uint32_t size, int16_t sailor_count,
                       PersistSfiParts *p)
{
    SfiWalk w = {bytes, size, 0};
    p->sailor_count = sailor_count;
    if (!walk_counted(&w, CHARACTER_SIZE, &p->crew, &p->crew_count) ||
        !walk_counted(&w, CHARACTER_SIZE, &p->opcrew, &p->opcrew_count) ||
        !walk_counted(&w, CARGO_SIZE, &p->cargo, &p->cargo_count)) {
        return false;
    }
    p->party_items = w.pos;
    if (!need(&w, PARTY_ITEMS * ITEM_SIZE)) {
        return false;
    }
    p->crew_items = w.pos;
    if (!need(&w, records_of(sailor_count) * BLOCK_ITEMS * ITEM_SIZE)) {
        return false;
    }
    p->ports = w.pos;
    if (!need(&w, PORTS * ROL_SIZE)) {
        return false;
    }
    p->caplog = w.pos;
    if (!need(&w, LENGTH_SIZE)) {
        return false;
    }
    uint32_t length = get_u32(bytes + p->caplog);
    if (!need(&w, length)) {
        return false;
    }
    // The original's 500-byte reads while fewer than L bytes were taken: up to the next multiple
    // of 500, or the file's end.
    uint64_t chunks = ((uint64_t)length + LOG_CHUNK - 1) / LOG_CHUNK * LOG_CHUNK;
    uint64_t rest = (uint64_t)size - ((uint64_t)p->caplog + LENGTH_SIZE);
    p->caplog_size = (uint32_t)(chunks < rest ? chunks : rest);
    return true;
}

// [DR-1.0.1 #183] The three parts' checks on spans (TA-1.0.1.5 AD-6, TA-1.0.1.7 AD-5; CP_183 D-3):
// the sizes before any byte, then the .PTY decoded for the .SFI's walk.
bool persist_sections_check(const PersistSections *in, PARTY *party, PersistSfiParts *parts)
{
    if (in->gsf_size < WORLD_GSF_SIZE || in->pty_size < PARTY_SIZE) {
        return false;
    }
    world_party_read(in->pty, party);
    return walk_parts(in->sfi, in->sfi_size, party->sailor_count, parts);
}

// ------------------------------------------------------------------------------ the split

// One state file created and written whole from its part, in calls of at most FFFFh bytes (AD-4);
// a failed create is code's error exit, a failed write is ignored, as the original ignores it.
static void split_write(const char *name, const uint8_t *bytes, uint32_t n, int16_t code)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        error_exit(code);
    }
    for (uint32_t done = 0; done < n;) {
        uint32_t k = n - done < FILE_CALL_MAX ? n - done : FILE_CALL_MAX;
        file_write(f, bytes + done, k);
        done += k;
    }
    file_close(f);
}

// load_game's step 4 into the current game's files (OVL01:07B1, after the .SFI's open).
// [DR-1.0.1 #339] TA-1.0.1.11 AD-6 (§4.3; GD-1.0.1 PD-6, PD-53, PD-95; CP_339 D-1): for the
// snapshot DEFAULT.CRW, DEFAULT.PIM and CREW.PIM are not written; every other step stays in its
// order, OPCREW.CRW's count-word test included.
void persist_sfi_split(const PersistLoad *load, bool snapshot)
{
    const uint8_t *s = load->sfi;
    const PersistSfiParts *p = &load->parts;
    if (!snapshot) {
        split_write(str_default_crw, s + p->crew, p->opcrew - p->crew, 0x187);
    }
    // OPCREW.CRW only on a count other than 0: otherwise the old file stays (GSF.md "Quirks").
    if (p->opcrew_count != 0) {
        split_write(str_opcrew_crw, s + p->opcrew, p->cargo - p->opcrew, 0x19C);
    }
    split_write(str_default_crg, s + p->cargo, p->party_items - p->cargo, 0x1AA);
    if (!snapshot) {
        split_write(str_default_pim, s + p->party_items, p->crew_items - p->party_items, 0x1BE);
        split_write(str_crew_pim, s + p->crew_items, p->ports - p->crew_items, 0x1CD);
    }
    for (int i = 0; i < PORTS; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_port_rol_fmt, (int)g_port_numbers[i]);
        split_write(g_sprintf_buf, s + p->ports + (uint32_t)i * ROL_SIZE, ROL_SIZE, 0x1E4);
    }
    split_write(str_caplog_log, s + p->caplog + LENGTH_SIZE, p->caplog_size, 0x1F1);
}

void persist_load_free(PersistLoad *load)
{
    free(load->sfi);
    load->sfi = NULL;
    load->sfi_size = 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
