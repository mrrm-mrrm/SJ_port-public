// [DR-1.0.1 #96] game/shared's record readers (TA-1.0.1.4 §4.3, AD-1, AD-3, AD-8, AD-9; coding plan
// CP_96 D-3 to D-10): SJ_decomp src/common/game_records.c's module, its 20 ported functions in its
// order (AD-2 leaves out party_items_read, party_items_write, crew_list_write and crew_chain_free)
// and the private save-buffer depth with its reset. Behaviour: SJ_decomp docs/game/characters.md.
//
// Every record goes through game/world's codecs over a byte buffer of its size (TA-1.0.1.4 §4.1
// Records; CODE_GUIDELINE §Data), and the order of the steps keeps the original's result of a short
// read (D-3): a "keep" reader encodes the caller's record first and lays the bytes read over it, a
// "clear" reader reads into a zeroed buffer. File offsets are computed in int32_t by
// multiplication, never by a shift of a value that may be negative; a negative target is the file
// layer's refused seek, which keeps the position, as DOS did. The names resolve by TA-1.0.1 §4.3:
// DEFAULT.PTY, DEFAULT.PIM, the .ROL files and the game's cargo files in the current game,
// TEMP<n>.SF in the hand-off store, the databases in the installation, whose own error_exit checks
// therefore stand behind C2's FATAL_FILE (TA-1.0.1.4 §7, AD-9 (d)).
#include "game/shared/shared.h"
#include "shared_internal.h"

#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The save buffer's size (SJ_decomp src/sf3/OVL17.c wildspace_screen_init; GSF.md TEMP<n>.SF).
#define SAVE_BUFFER_SIZE 24000u
// The ITEMs of one officer's block of DEFAULT.PIM.
#define CREW_ITEMS 16
// The weapon slots of a ship.
#define SHIP_WEAPONS 10
// The bearings of an OFFSET.DAT or YOFFSET.DAT record.
#define BEARINGS 16

// The depth of the save buffer's pushes (SJ_decomp GLOBALS.tsv g_save_buffer_depth, init no).
static uint16_t g_save_buffer_depth;

// The original's names and modes (game_records.c's data), and SF3's block name (OVL17.c).
static const char str_text1_rum[] = "text1.rum";
static const char str_cargo_file_append_mode_r[] = "r";
static const char str_text2_rum[] = "text2.rum";
static const char str_cargo_file_append_mode_w[] = "w";
static const char str_cargo_crg[] = "cargo.crg";
static const char str_load_cargo[] = "load cargo";
static const char str_offset_dat[] = "offset.dat";
static const char str_yoffset_dat[] = "yoffset.dat";
static const char str_ships_shi[] = "ships.shi";
static const char str_items_itm[] = "items.itm";
static const char str_monsters_chr[] = "monsters.chr";
static const char str_default_pim[] = "default.pim";
static const char str_ext_prt[] = ".prt";
static const char str_save_sf[] = "save sf";

// A byte read as signed without C's implementation-defined conversion of an out-of-range value: 80h
// to FFh become -128 to -1, as the original's byte move did.
static int8_t records_s8(uint8_t v) { return (int8_t)((int)v - (int)((v & 0x80u) << 1)); }

// A 16-bit word read as signed in the same way.
static int16_t records_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// A cargo file's count word, little-endian.
static int16_t records_count_get(const uint8_t word[2])
{
    return records_s16((uint16_t)(word[0] | (unsigned)word[1] << 8));
}

static void records_count_put(uint16_t count, uint8_t word[2])
{
    word[0] = (uint8_t)(count & 0xFFu);
    word[1] = (uint8_t)(count >> 8);
}

// Original: SJ rumor_read (OVL06:0000). Record index of TEXT1.RUM (is_true nonzero) or TEXT2.RUM,
// from the position (whence 1, which is 0 after the open); buf holds 257 bytes.
char *rumor_read(int16_t is_true, int16_t index, char *buf)
{
    SJ_TRACE_FN();
    FILEOBJ *f;
    if (is_true == 0) {
        f = file_open(str_text2_rum, str_cargo_file_append_mode_r);
    } else {
        f = file_open(str_text1_rum, str_cargo_file_append_mode_r);
    }
    if (f == NULL) {
        error_exit(0x30);
    }
    file_seek(f, (int32_t)index * 256, 1);
    file_read(f, buf, 0x100);
    xor_decode_record(buf);
    buf[0x100] = '\0';
    str_trim_right(buf);
    file_close(f);
    return buf;
}

// Original: SJ save_buffer_push (OVL06:00D6). AD-8 (GD-1.0.1 PD-23; D-4): with no buffer, SF3's
// allocation first. The name stays in g_sprintf_buf, as the original's sprintf left it; the
// original's format is str_temp_sf_fmt, "temp%d.sf".
void save_buffer_push(void)
{
    SJ_TRACE_FN();
    if (g_save_buffer == NULL) {
        g_save_buffer = mem_alloc(str_save_sf, SAVE_BUFFER_SIZE);
        if (g_save_buffer == NULL) {
            proc_fatal(FATAL_PORT, 0, "save_buffer_push");
        }
    }
    g_save_buffer_depth = (uint16_t)(g_save_buffer_depth + 1u);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "temp%d.sf", (int)g_save_buffer_depth);
    FILEOBJ *f = file_open(g_sprintf_buf, str_cargo_file_append_mode_w);
    if (f == NULL) {
        error_exit(0x4F);
    }
    file_write(f, g_save_buffer, SAVE_BUFFER_SIZE);
    file_close(f);
}

// Original: SJ save_buffer_pop (OVL06:014F), in the original's order: read, delete, decrement,
// close.
void save_buffer_pop(void)
{
    SJ_TRACE_FN();
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, "temp%d.sf", (int)g_save_buffer_depth);
    FILEOBJ *f = file_open(g_sprintf_buf, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x5E);
    }
    file_read(f, g_save_buffer, SAVE_BUFFER_SIZE);
    files_unlink(g_sprintf_buf);
    g_save_buffer_depth = (uint16_t)(g_save_buffer_depth - 1u);
    file_close(f);
}

// Original: SJ cargo_read (OVL06:02B5). Keep: from the position (whence 1).
void cargo_read(int16_t index, CARGO *cargo)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_cargo_crg, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0xA0);
    }
    file_seek(f, (int32_t)index * CARGO_SIZE, 1);
    uint8_t rec[CARGO_SIZE];
    world_cargo_write(cargo, rec);
    file_read(f, rec, CARGO_SIZE);
    world_cargo_read(rec, cargo);
    file_close(f);
}

// Original: SJ cargo_file_append (OVL06:0346). D-5: the count in 16 bits (7FFFh becomes 8000h);
// D-7 (AD-9 (g)): a file shorter than its count word reads it from a zeroed word, where the
// original kept an uninitialised stack word.
// [DR-1.0.1 #259] GD:PD-82 (TA-1.0.1.4 §4.3, AD-9 (c)): a count word of 7FFFh, the most lines a
// count word states, adds no record and leaves the file as it was; the original added for every
// word, and the port still does for every other (8000h-FFFFh too, FFFFh becoming 0).
enum { CARGO_FILE_MOST = 0x7FFF };

void cargo_file_append(const CARGO *cargo, const char *name)
{
    SJ_TRACE_FN();
    uint8_t word[2] = {0, 0};
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_r);
    if (f == NULL) {
        f = file_open(name, str_cargo_file_append_mode_w);
        if (f == NULL) {
            return;
        }
        file_write(f, word, 2);
    } else {
        file_read(f, word, 2);
    }
    uint16_t count = (uint16_t)records_count_get(word);
    if (count == CARGO_FILE_MOST) { // [DR-1.0.1 #259]
        file_close(f);
        return;
    }
    records_count_put((uint16_t)(count + 1u), word);
    file_seek(f, 0, 0);
    file_write(f, word, 2);
    file_seek(f, 0, 2);
    uint8_t rec[CARGO_SIZE];
    world_cargo_write(cargo, rec);
    file_write(f, rec, CARGO_SIZE);
    file_close(f);
}

// [DR-1.0.1 #215] [DR-1.0.1 #248]
// Original: SJ cargo_file_load (OVL06:0444). AD-9 (c) as amended (GD:PD-76; #248, CP_248 D-1): a
// positive count gets a block of its records at full width, every one read (the original's 16-bit
// size word held 1-704 records and read past its block from 705); a count word of 8000h or more is
// the negative count, whose block is sized by the original's word (uint16_t)(count * 5Dh), unsigned
// as mem_alloc passed it to malloc (SF3 0x29f04, 0x115c1), in whole records, and none is read (the
// original's signed loop). 0EDh only for a refused block. Keep: each record is encoded from the
// zeroed block before its read (D-7 for a short count word).
CARGO *cargo_file_load(const char *name, int16_t *count)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_r);
    if (f == NULL) {
        return NULL;
    }
    uint8_t word[2] = {0, 0};
    file_read(f, word, 2);
    int16_t n = records_count_get(word);
    *count = n;
    CARGO *cargo = NULL;
    if (n != 0) {
        // [DR-1.0.1 #248] 1-32,767 records: the count's own; below 0: the size word's.
        uint32_t records = (uint32_t)n;
        if (n < 0) {
            uint16_t size = (uint16_t)(((uint32_t)(uint16_t)n * CARGO_SIZE) & 0xFFFFu);
            records = ((uint32_t)size + CARGO_SIZE - 1u) / CARGO_SIZE;
        }
        cargo = mem_alloc(str_load_cargo, records * (uint32_t)sizeof(CARGO));
        if (cargo == NULL) {
            error_exit(0xED);
        }
        for (int i = 0; i < n; i++) {
            uint8_t rec[CARGO_SIZE];
            world_cargo_write(&cargo[i], rec);
            file_read(f, rec, CARGO_SIZE);
            world_cargo_read(rec, &cargo[i]);
        }
    }
    file_close(f);
    return cargo;
}

// Original: SJ cargo_file_save (OVL06:052D). D-5: a negative count writes its word and no record.
void cargo_file_save(const CARGO *cargo, const char *name, int16_t count)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_w);
    if (f == NULL) {
        return;
    }
    uint8_t word[2];
    records_count_put((uint16_t)count, word);
    file_write(f, word, 2);
    if (count != 0 && cargo != NULL) {
        for (int i = 0; i < count; i++) {
            uint8_t rec[CARGO_SIZE];
            world_cargo_write(&cargo[i], rec);
            file_write(f, rec, CARGO_SIZE);
        }
    }
    file_close(f);
}

// Original: SJ ship_offsets_load (OVL06:05C0). Clear: g_ship_offsets is the zeroed record and the
// bytes read. The original's open is unchecked; OFFSET.DAT is a required manifest name, so a failed
// open is C2's FATAL_FILE first (AD-9 (d)). The original shifted type left by 5: type * 32 here.
void ship_offsets_load(int16_t type)
{
    SJ_TRACE_FN();
    for (int b = 0; b < BEARINGS; b++) {
        g_ship_offsets[b].dx = 0;
        g_ship_offsets[b].dy = 0;
    }
    if (type == -1) {
        type = 1;
    }
    FILEOBJ *f = file_open(str_offset_dat, str_cargo_file_append_mode_r);
    file_seek(f, (int32_t)type * (BEARINGS * SHIP_OFFSET_SIZE), 0);
    uint8_t rec[BEARINGS * SHIP_OFFSET_SIZE];
    memset(rec, 0, sizeof rec);
    file_read(f, rec, sizeof rec);
    for (int b = 0; b < BEARINGS; b++) {
        world_ship_offset_read(rec + b * SHIP_OFFSET_SIZE, &g_ship_offsets[b]);
    }
    file_close(f);
}

// Original: SJ ship_yoffsets_load (OVL06:064F). Its record is 16 signed bytes, read straight into
// the cleared g_ship_yoffsets (TA-1.0.1.4 §4.3); AD-9 (d) as ship_offsets_load; type * 16 for the
// original's shift by 4.
void ship_yoffsets_load(int16_t type)
{
    SJ_TRACE_FN();
    memset(g_ship_yoffsets, 0, sizeof g_ship_yoffsets);
    if (type == -1) {
        type = 1;
    }
    FILEOBJ *f = file_open(str_yoffset_dat, str_cargo_file_append_mode_r);
    file_seek(f, (int32_t)type * BEARINGS, 0);
    file_read(f, g_ship_yoffsets, sizeof g_ship_yoffsets);
    file_close(f);
}

// Original: SJ ship_read (OVL06:06DE). Clear; weapons_items is the codec's to leave alone (AD-3).
void ship_read(int16_t type, SHIP *ship)
{
    SJ_TRACE_FN();
    if (type == -1) {
        type = 1;
    }
    FILEOBJ *f = file_open(str_ships_shi, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x164);
    }
    file_seek(f, (int32_t)type * SHIP_SIZE, 0);
    uint8_t rec[SHIP_SIZE];
    memset(rec, 0, sizeof rec);
    file_read(f, rec, SHIP_SIZE);
    world_ship_read(rec, ship);
    file_close(f);
}

// Original: SJ item_read (OVL06:078D). Keep, then both fired counters -10.
void item_read(int16_t id, ITEM *item)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_items_itm, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x17C);
    }
    file_seek(f, (int32_t)id * ITEM_SIZE, 0);
    uint8_t rec[ITEM_SIZE];
    world_item_write(item, rec);
    file_read(f, rec, ITEM_SIZE);
    world_item_read(rec, item);
    item->fired_min = -10;
    item->fired_sec = -10;
    file_close(f);
}

// Original: SJ ship_load (OVL06:082D). D-9 (AD-3): the type goes to the offset loaders unchanged,
// one record too far (characters.md "Open questions"); ac_magic is durability's byte read as
// signed; weapons_items holds weapons where the original stored its far pointer, and the record's
// weapons keeps the bytes read.
void ship_load(SHIP *ship, ITEM *weapons, int16_t type)
{
    SJ_TRACE_FN();
    ship_read(type, ship);
    ship_offsets_load(type);
    ship_yoffsets_load(type);
    ship->hull = ship->hull_max;
    if (ship->unknown_196 == 0) {
        ship->maneuver_base = ship->maneuver;
    }
    if (weapons != NULL) {
        for (int i = 0; i < SHIP_WEAPONS; i++) {
            if (ship->slots[i].item == 0) {
                weapons[i].id = 0;
            } else {
                item_read(ship->slots[i].item, &weapons[i]);
                weapons[i].flags = (uint16_t)(weapons[i].flags | 0x40u);
                weapons[i].ac_magic = records_s8(weapons[i].durability);
            }
        }
    }
    ship->weapons_items = weapons;
}

// Original: SJ party_read (OVL06:0933). Clear, also when the file is missing.
void party_read(PARTY *party, const char *name)
{
    SJ_TRACE_FN();
    static uint8_t rec[PARTY_SIZE];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_r);
    if (f == NULL) {
        world_party_read(rec, party);
        return;
    }
    file_read(f, rec, PARTY_SIZE);
    world_party_read(rec, party);
    file_close(f);
}

// Original: SJ party_write (OVL06:09B6). Nothing when the file cannot be created.
void party_write(const PARTY *party, const char *name)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_w);
    if (f != NULL) {
        static uint8_t rec[PARTY_SIZE];
        world_party_write(party, rec);
        file_write(f, rec, PARTY_SIZE);
        file_close(f);
    }
}

// Original: SJ monster_read (OVL06:0B57). Keep; record index + 1 (record 0 is "not used") at the
// original's 16-bit offset (TA-1.0.1.4 §4.1 Integers): index 125 wraps to 488.
void monster_read(int16_t index, CHARACTER *ch)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_monsters_chr, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x270);
    }
    uint16_t offset = (uint16_t)((uint32_t)((int32_t)index + 1) * (uint32_t)CHARACTER_SIZE);
    file_seek(f, (int32_t)offset, 0);
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(ch, rec);
    file_read(f, rec, CHARACTER_SIZE);
    world_character_read(rec, ch);
    file_close(f);
}

// Original: SJ crew_items_read (OVL06:0BE6). Keep, over the 16 ITEMs (880h bytes); the original's
// empty loop is dropped.
void crew_items_read(ITEM *items, int16_t index)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_default_pim, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x285);
    }
    file_seek(f, (int32_t)index * (CREW_ITEMS * ITEM_SIZE), 0);
    static uint8_t rec[CREW_ITEMS * ITEM_SIZE];
    for (int i = 0; i < CREW_ITEMS; i++) {
        world_item_write(&items[i], rec + i * ITEM_SIZE);
    }
    file_read(f, rec, sizeof rec);
    for (int i = 0; i < CREW_ITEMS; i++) {
        world_item_read(rec + i * ITEM_SIZE, &items[i]);
    }
    file_close(f);
}

// Original: SJ crew_items_write (OVL06:0C94). Opens "r", as the original, whose object took the
// write; the port's disk objects do (engine/files file_write). Its empty loops are dropped.
void crew_items_write(const ITEM *items, int16_t index)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_default_pim, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x29D);
    }
    file_seek(f, (int32_t)index * (CREW_ITEMS * ITEM_SIZE), 0);
    static uint8_t rec[CREW_ITEMS * ITEM_SIZE];
    for (int i = 0; i < CREW_ITEMS; i++) {
        world_item_write(&items[i], rec + i * ITEM_SIZE);
    }
    file_write(f, rec, sizeof rec);
    file_close(f);
}

// Original: SJ port_file_load (OVL06:0D4C). D-8: AD-9 (b), the name <name>.prt built in a block of
// its own length, as msh_load does, where the original's 16-byte buffer overflowed past 11
// characters; AD-9 (e), a file under 152 bytes is FATAL_PORT before the copy, where the original
// read past file_load's block. The original freed that block at once, so none is allocated here.
int16_t port_file_load(PRT *dest, const char *name)
{
    SJ_TRACE_FN();
    size_t len = strlen(name);
    char *full = malloc(len + sizeof str_ext_prt);
    if (full == NULL) {
        SJ_LOG("port_file_load: no memory for the name");
        return 1;
    }
    memcpy(full, name, len);
    memcpy(full + len, str_ext_prt, sizeof str_ext_prt);
    FILEOBJ *f = file_open(full, str_cargo_file_append_mode_r);
    free(full);
    if (f == NULL) {
        return 1;
    }
    if (files_open_length(f) < PRT_SIZE) {
        proc_fatal(FATAL_PORT, 0, "port_file_load");
    }
    uint8_t rec[PRT_SIZE];
    file_read(f, rec, PRT_SIZE);
    file_close(f);
    world_prt_read(rec, dest);
    return 0;
}

// Original: SJ rol_file_read (OVL06:0DCF). Keep; returns 0.
int16_t rol_file_read(ROL *rol, const char *name)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_r);
    if (f == NULL) {
        error_exit(0x2CE);
    }
    uint8_t rec[ROL_SIZE];
    world_rol_write(rol, rec);
    file_read(f, rec, ROL_SIZE);
    world_rol_read(rec, rol);
    file_close(f);
    return 0;
}

// Original: SJ rol_file_write (OVL06:0E34). Returns 0.
int16_t rol_file_write(const ROL *rol, const char *name)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(name, str_cargo_file_append_mode_w);
    if (f == NULL) {
        error_exit(0x2E0);
    }
    uint8_t rec[ROL_SIZE];
    world_rol_write(rol, rec);
    file_write(f, rec, ROL_SIZE);
    file_close(f);
    return 0;
}

// The depth's program image (TA-1.0.1.4 §4.3 State): shared_reset's last step.
void shared_records_reset(void) { g_save_buffer_depth = 0; }

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
