// [DR-1.0.1 #302] game/deck's set-up (TA-1.0.1.10 §4.1, §4.3, §4.11, AD-4, AD-8, AD-12; coding plan
// CP_302 D-2 to D-8): combat_init and the functions it calls to build the fight, OVL00-OVL02 of
// SJ_decomp src/otc (docs/game/otc-combat.md "The set-up"), with the strings they read. Every
// CHARACTER, ITEM, IPC_POS and OML record goes through a byte buffer of its size, zeroed at the
// function's start, and game/world's codecs (D-8). [DR-1.0.1 #303] T-2.2's clean-up (coding plan
// CP_303 D-2 to D-5): combat_cleanup, combat_items_write_back (GD-1.0.1 PD-6, TA-1.0.1.10 AD-8)
// and crew_file_purge_dead (GD-1.0.1 PD-2, AD-7), with their strings and error codes.
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// snprintf, memset and memcpy are bounded here; the analyzer asks for Annex K's _s forms, which are
// not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's constants (CP_302 D-8): the error codes, at their places (GD-1.0.1 RL-22).
enum {
    ERROR_ENEMY_OP_ITEM = 0x57,
    ERROR_ICONS_FILE = 0x4D,
    ERROR_ICON0 = 0xB8,
    ERROR_ICON_LIB = 0xCC,
    ERROR_DEFAULT_CRW = 0xF0,
    ERROR_DEFAULT_PIM = 0x109,
    ERROR_OFFICER_BLOCK = 0x11B,
    ERROR_CREW_PIM = 0x122,
    ERROR_DEFAULT_CRW_2 = 0x125,
    ERROR_SAILOR_BLOCK = 0x139,
    ERROR_DEFAULT_PIM_2 = 0x14B,
    ERROR_OUR_IPC = 0x151,
    ERROR_BOARD_READ = 0x155,
    ERROR_CREW_PIM_2 = 0x16E,
    ERROR_DEFAULT_CRW_3 = 0x171,
    ERROR_BWOOD = 0x181,
    ERROR_ITEMS = 0x18A,
    ERROR_OPOH = 0x190,
    ERROR_BOARD_WRITE = 0x197,
    ERROR_DEFAULT_CRW_4 = 0x19E,
    ERROR_MASK_SHAPE = 0x1A6,
    ERROR_ENEMY_IPC = 0x1A8,
    ERROR_MAIN_BUTTONS = 0x1AD,
    ERROR_OPCREW_READ = 0x1AE,
    ERROR_PARLEY_BUTTONS = 0x1B1,
    ERROR_WALK_BUTTONS = 0x1B5,
    ERROR_TARGET_BUTTONS = 0x1B9,
    ERROR_OUR_MAP = 0x1BF,
    ERROR_OUR_MAP_AGAIN = 0x1C5,
    ERROR_SPELLANM = 0x1D8,
    ERROR_TILE_LIB = 0x1E3,
    ERROR_DRESS_LIB = 0x1EF,
    ERROR_TNM_LIB = 0x1FC,
    ERROR_EFFECTS = 0x207,
    ERROR_WALKER_IPC = 0x209,
    ERROR_TANM = 0x24A,
    ERROR_FIGURES = 0x254,
    ERROR_INIT_ORDER = 0x25B,
    // [DR-1.0.1 #303] The clean-up's (CP_303 C-4, D-5).
    ERROR_PURGE_READ = 0x9B,
    ERROR_PURGE_WRITE = 0xAB,
    ERROR_WRITE_BACK_DEFAULT_PIM = 0x1C0,
    ERROR_WRITE_BACK_CREW_PIM = 0x1D8
};

// The sizes, counts and values the set-up uses.
enum {
    OFFICERS = 10,
    ITEM_SLOTS = 16,
    CREW_COUNT_OFFSET = 2,
    ICON_IDS_MAX = 48,
    ICON_DEAD_OFFICER = 0x12,
    ICON_DEAD_OFFICER_2 = 0x13,
    ICON_FRAMES = 4,
    ICON_FRAME_HEADER = 9,
    ICON_ENTRY_HEADER = 4,
    ITEM_ARROWS = 0x3C,
    ITEM_SLING_STONES = 0x3E,
    ITEM_READIED = 0x40,
    CREATURE_UNDEAD = 0x200,
    PHASE_WALK = 0x32,
    PHASE_FIRST_ROUND = 1,
    FIGURES_PER_SIDE = 20,
    ENEMY_LEADERS = 8,
    GROUP_BASE = 4,
    SCATTER_FIGURES = 10,
    SCATTER_TRIES = 30,
    SCATTER_EDGE = 6,
    CITADEL = 99,
    EFFECT_MAX = 100,
    MASK_SHAPE_BYTES = 0x253,
    DRAWBUF_UPDATES = 0x4B,
    BWOOD_X = 184,
    BWOOD_Y = 106,
    SONG_COMBAT = 3,
    KEY_CTRL_S = 0x13,
    TIMER_SUSPENDED = 7
};

// OTC OVL00's names (DGROUP 04E6-0557; the modes taken from other strings' tails are plain "r" and
// "w").
static const char str_crew_mode_r[] = "r";                   /* 04E6 */
static const char str_op_items_list[] = "op items list";     /* 04E8 */
static const char str_op_item[] = "op item";                 /* 04F6 */
static const char str_ttemp_crw[] = "ttemp.crw";             /* 04FE [DR-1.0.1 #303] */
static const char str_default_pty[] = "default.pty";         /* 0508 */
static const char str_default_crw[] = "default.crw";         /* 0514 */
static const char str_plyrs_item_list[] = "plyrs item list"; /* 0520 */
static const char str_crew_default_pim[] = "default.pim";    /* 0530 */
static const char str_pl_item[] = "pl item";                 /* 053C */
static const char str_crew_pim[] = "crew.pim";               /* 0544 */
static const char str_crew_board_crw[] = "board.crw";        /* 054D */
static const char str_mode_w[] = "w";                        /* 04FE + 8 */
static const char str_tanm[] = "tanm";                       /* 0557 */
// Port-only (TA-1.0.1.10 AD-8): sailor_index's block.
static const char str_sailor_index[] = "sailor index";

// OTC OVL01's names (DGROUP 0565-063B).
static const char str_init_mode_r[] = "r";              /* 0565 */
static const char str_icon0_lib[] = "icon0.lib";        /* 0567 */
static const char str_icon_lib[] = "icon lib";          /* 0571 */
static const char str_oh_pcx[] = "oh.pcx";              /* 057A */
static const char str_bwood[] = "bwood";                /* 0581 */
static const char str_init_items_itm[] = "items.itm";   /* 0587 */
static const char str_init_mode_c[] = "c";              /* 0591 */
static const char str_opoh[] = "opoh";                  /* 0593 */
static const char str_mask_shape[] = "mask shape";      /* 0598 */
static const char str_omain[] = "omain";                /* 05A3 */
static const char str_oparly[] = "oparly";              /* 05A9 */
static const char str_owalk[] = "owalk";                /* 05B0 */
static const char str_target[] = "target";              /* 05B6 */
static const char str_dng_oml_fmt[] = "dng%d.oml";      /* 05BD */
static const char str_map_struct[] = "map struct";      /* 05C7 */
static const char str_spellanm_lib[] = "spellanm.lib";  /* 05D2 */
static const char str_tile_lib_fmt[] = "tile%d.lib";    /* 05DF */
static const char str_dress_lib_fmt[] = "dress%d.lib";  /* 05EA */
static const char str_tnm_lib_fmt[] = "tnm%d.lib";      /* 05F6 */
static const char str_map_effects[] = "map effects";    /* 0600 */
static const char str_init_board_crw[] = "board.crw";   /* 060C */
static const char str_init_opcrew_crw[] = "opcrew.crw"; /* 0616 */
static const char str_used[] = "used";                  /* 0621 */
static const char str_init_list[] = "init list";        /* 0626 */
static const char str_init_order[] = "init order";      /* 0630 */
static const char str_overhead[] = "overhead";          /* 063B */

// OTC OVL02's names (DGROUP 0644-0668; the mode "r" is str_over + 3, 064F + 3).
static const char str_cleanup_opcrew_crw[] = "opcrew.crw"; /* 0644 */
static const char str_place_mode_r[] = "r";                /* 064F + 3 */
static const char str_ipc_c1_fmt[] = "s%dc1.ipc";          /* 0654 */
static const char str_ipc_c0_fmt[] = "s%dc0.ipc";          /* 065E */
static const char str_place_board_crw[] = "board.crw";     /* 0668 */

// ------------------------------------------------------------------------------------- helpers

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// [DR-1.0.1 #303] CP_303 D-5.
static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// The figures' and the initiative order's entries: crew / 4 + enemy / 4 + 20, the original's 16-bit
// sum (combat_init's sizes; TA-1.0.1.10 AD-12 (c)). [DR-1.0.1 #309] Shared as deck_figures_max
// (deck_internal.h; coding plan CP_309 D-3).
int16_t deck_figures_max(const OtcState *s)
{
    return (int16_t)(s->crew_count / 4 + s->enemy_count / 4 + FIGURES_PER_SIDE);
}

// GD-1.0.1 PD-6: an officer's or an enemy's arrows, bolts or sling stones at 15 + rand * 5 / 8000h.
static bool is_ammunition(int16_t id) { return id >= ITEM_ARROWS && id <= ITEM_SLING_STONES; }

static int8_t ammunition_refill(BorlandRand *rng)
{
    return (int8_t)((int32_t)brand_rand(rng) * 5 / 0x8000 + 15);
}

// A COMBAT_ITEM from an ITEM: id, flags | or, quantity, charges and the five effects.
static void combat_item_from(COMBAT_ITEM *dst, const ITEM *it, uint16_t flags_or)
{
    dst->id = it->id;
    dst->flags = (uint16_t)(it->flags | flags_or);
    dst->quantity = it->quantity;
    dst->charges = it->charges;
    memcpy(dst->effects, it->effects, sizeof dst->effects);
}

// The nonzero entries of a record's 16 item ids.
static int16_t item_ids_count(const CHARACTER *c)
{
    int16_t n = 0;
    for (int16_t j = 0; j < ITEM_SLOTS; j++) {
        if (c->item_ids[j] != 0) {
            n++;
        }
    }
    return n;
}

// The 16 ITEMs of the next record of f: the nonzero ones counted (the ITEM read over the last).
static int16_t pim_block_count(FILEOBJ *f, uint8_t *rec, ITEM *it)
{
    int16_t n = 0;
    for (int16_t j = 0; j < ITEM_SLOTS; j++) {
        file_read(f, rec, ITEM_SIZE);
        world_item_read(rec, it);
        if (it->id != 0) {
            n++;
        }
    }
    return n;
}

// An item block of n COMBAT_ITEMs and the original's extra byte; NULL is error_exit(code).
static COMBAT_ITEM *item_block(const char *name, int16_t n, int16_t code)
{
    COMBAT_ITEM *block = mem_alloc(name, (uint32_t)((size_t)n * sizeof(COMBAT_ITEM) + 1));
    if (block == NULL) {
        error_exit(code);
    }
    return block;
}

// g_icon_slots[icon] for combat_place_figures: an icon past the 48 slots is FATAL_PORT fn
// (TA-1.0.1.10 AD-12 (c)).
static uint8_t icon_slot(const OtcState *s, uint8_t icon, const char *fn)
{
    if (icon >= ICON_IDS_MAX) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return s->icon_slots[icon];
}

// The fight's music hotkey (CP_302 D-2).
static const int16_t combat_hotkeys[1] = {KEY_CTRL_S};

// ------------------------------------------------------------------------------- OVL01

// Appends the icon of each of count CHARACTERs of name from offset to icon_ids, unless already
// there; the first call puts the dead officers' 12h and 13h first. The count is
// g_otc.icon_id_count, never reset here; an append at index 48, past combat_init's block, is
// FATAL_PORT (TA-1.0.1.10 AD-12 (c)). Returns the count. Original: OTC crew_icons_collect
// (OVL01:0000)
int16_t crew_icons_collect(char *name, int16_t count, uint8_t *icon_ids, int32_t offset)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    CHARACTER c;
    if (g_otc.icon_id_count == 0) {
        icon_ids[0] = ICON_DEAD_OFFICER;
        icon_ids[1] = ICON_DEAD_OFFICER_2;
        g_otc.icon_id_count = (uint8_t)(g_otc.icon_id_count + 2);
    }
    FILEOBJ *f = file_open(name, str_init_mode_r);
    if (f == NULL) {
        error_exit(ERROR_ICONS_FILE);
    }
    file_seek(f, offset, 0);
    for (int16_t i = 0; i < count; i++) {
        file_read(f, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        uint16_t j = 0;
        while (j < g_otc.icon_id_count && icon_ids[j] != c.icon) {
            j++;
        }
        if (j == g_otc.icon_id_count) {
            if (g_otc.icon_id_count >= ICON_IDS_MAX) {
                proc_fatal(FATAL_PORT, 0, "crew_icons_collect");
            }
            icon_ids[g_otc.icon_id_count] = c.icon;
            g_otc.icon_id_count++;
        }
    }
    file_close(f);
    return g_otc.icon_id_count;
}

// A write of n bytes at pos of the icon library: past its size is FATAL_PORT (TA-1.0.1.10 AD-12
// (c); the size's 16 bits wrap at 28 icons of 24 x 24, CP_302 C-2).
static uint8_t *icon_lib_at(uint8_t *block, uint16_t size, uint32_t pos, uint32_t n)
{
    if (pos + n > size) {
        proc_fatal(FATAL_PORT, 0, "icon_lib_load");
    }
    return block + pos;
}

// The ICON0.LIB entries of icon_ids[0..count - 1] into one block (g_otc.icon_lib): count + 1 u32
// offsets, then each entry's 4-byte header and 4 frames of a 9-byte header and its w x h pixels;
// the block's size in 16 bits from each id's first frame (LIB.md). g_otc.icon_slots: FFh below
// count, then slot i at icon_ids[i]; an index past 47 is FATAL_PORT. Original: OTC icon_lib_load
// (OVL01:00ED)
void icon_lib_load(uint8_t *icon_ids, int16_t count)
{
    SJ_TRACE_FN();
    uint8_t word[4] = {0};
    uint8_t frame[ICON_FRAME_HEADER] = {0};
    FILEOBJ *f = file_open(str_icon0_lib, str_init_mode_r);
    if (f == NULL) {
        error_exit(ERROR_ICON0);
    }
    uint16_t size = (uint16_t)(count * 8 + 0x14);
    for (int16_t i = 0; i < count; i++) {
        file_seek(f, (int32_t)icon_ids[i] * 4, 0);
        file_read(f, word, sizeof word);
        file_seek(f, (int32_t)(le32(word) + ICON_ENTRY_HEADER), 0);
        file_read(f, frame, sizeof frame);
        size = (uint16_t)(size + 0x28u + (uint32_t)le16(frame + 4) * le16(frame + 6) * 4u);
    }
    uint8_t *block = mem_alloc(str_icon_lib, size);
    g_otc.icon_lib = block;
    if (block == NULL) {
        error_exit(ERROR_ICON_LIB);
    }
    for (int16_t i = 0; i < count; i++) {
        if (i >= ICON_IDS_MAX) {
            proc_fatal(FATAL_PORT, 0, "icon_lib_load");
        }
        g_otc.icon_slots[i] = 0xFF;
    }
    for (int16_t i = 0; i < count; i++) {
        if (icon_ids[i] >= ICON_IDS_MAX) {
            proc_fatal(FATAL_PORT, 0, "icon_lib_load");
        }
        g_otc.icon_slots[icon_ids[i]] = (uint8_t)i;
    }
    uint32_t pos = (uint32_t)(int32_t)(count + 1) * 4;
    for (int16_t i = 0; i < count; i++) {
        put_le32(icon_lib_at(block, size, (uint32_t)i * 4, 4), pos);
        file_seek(f, (int32_t)icon_ids[i] * 4, 0);
        file_read(f, word, sizeof word);
        file_seek(f, (int32_t)le32(word), 0);
        file_read(f, word, sizeof word);
        memcpy(icon_lib_at(block, size, pos, ICON_ENTRY_HEADER), word, ICON_ENTRY_HEADER);
        pos += ICON_ENTRY_HEADER;
        for (int16_t k = 0; k < ICON_FRAMES; k++) {
            file_read(f, frame, sizeof frame);
            memcpy(icon_lib_at(block, size, pos, ICON_FRAME_HEADER), frame, ICON_FRAME_HEADER);
            pos += ICON_FRAME_HEADER;
            uint16_t pixels = (uint16_t)((uint32_t)le16(frame + 4) * le16(frame + 6));
            file_read(f, icon_lib_at(block, size, pos, pixels), pixels);
            pos += pixels;
        }
    }
    file_close(f);
}

// TA-1.0.1.10 §4.3 (CP_302 C-1, D-2): the original's steps in its order. The g_combat cluster's
// fields, which deck.h puts first, are cleared; the view, the screen and the files; the deck maps
// (the enemy's unchecked open FATAL_PORT, AD-12 (a)), the libraries (the dressings always, GD-1.0.1
// RL-10), both sides, the figures and the handlers. The map struct and "used" the original writes
// through unchecked: FATAL_PORT. Original: OTC combat_init (OVL01:03B2)
void combat_init(uint8_t ship_type, uint8_t enemy_ship_type, uint8_t refusal)
{
    SJ_TRACE_FN();
    POINT pos = g_otc.drawbuf_pos;
    POINT margin = g_otc.drawbuf_margin;
    memset(&g_otc, 0, offsetof(OtcState, ai_door_side));
    g_otc.ship_type = ship_type;
    g_otc.enemy_ship_type = enemy_ship_type;
    if (refusal == 0) {
        g_otc.enemy_talks = 1;
    } else {
        g_otc.refusal = refusal;
    }
    g_otc.view_row = 3;
    g_otc.view_col = 3;
    g_otc.view_cell = 0;
    g_otc.margin = 2;
    g_otc.view_rect.x1 = 8;
    g_otc.view_rect.x2 = 0xAF;
    g_otc.view_rect.y1 = 7;
    g_otc.view_rect.y2 = 0x96;
    gui_set_colors(0x30, 0x34, 0x3D);
    g_otc.drawbuf =
        drawbuf_create(g_screen_width, g_screen_height, 0, DRAWBUF_UPDATES, 0, 0, &pos, &margin);
    pcx_show(str_oh_pcx);
    g_otc.bwood = msh_load(str_bwood);
    if (g_otc.bwood == NULL) {
        error_exit(ERROR_BWOOD);
    }
    g_drawbuf_erase_enabled = 0;
    msh_draw(g_otc.bwood, BWOOD_X, BWOOD_Y);
    drawbuf_present();

    g_otc.items_file = file_open(str_init_items_itm, str_init_mode_c);
    if (g_otc.items_file == NULL) {
        error_exit(ERROR_ITEMS);
    }
    uint8_t *block = msh_load(str_opoh);
    if (block == NULL) {
        error_exit(ERROR_OPOH);
    }
    mem_free_wrapper(block, str_opoh);
    prefs_load(&g_prefs);
    if (g_prefs.music != 0) {
        mel_music_play(SONG_COMBAT);
        g_otc.song = SONG_COMBAT;
    }
    g_otc.mask_shape = mem_alloc(str_mask_shape, MASK_SHAPE_BYTES);
    if (g_otc.mask_shape == NULL) {
        error_exit(ERROR_MASK_SHAPE);
    }
    g_otc.main_buttons = btn_load(str_omain);
    if (g_otc.main_buttons == NULL) {
        error_exit(ERROR_MAIN_BUTTONS);
    }
    g_otc.parley_buttons = btn_load(str_oparly);
    if (g_otc.main_buttons == NULL) { // the original retests omain (CP_302 C-4)
        error_exit(ERROR_PARLEY_BUTTONS);
    }
    g_otc.walk_buttons = btn_load(str_owalk);
    if (g_otc.walk_buttons == NULL) {
        error_exit(ERROR_WALK_BUTTONS);
    }
    g_otc.target_buttons = btn_load(str_target);
    if (g_otc.target_buttons == NULL) {
        error_exit(ERROR_TARGET_BUTTONS);
    }

    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_dng_oml_fmt, (int)ship_type - 1);
    g_otc.map_file = file_open(g_sprintf_buf, str_init_mode_r);
    if (g_otc.map_file == NULL) {
        error_exit(ERROR_OUR_MAP);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_dng_oml_fmt, (int)enemy_ship_type - 1);
    g_otc.enemy_map_file = file_open(g_sprintf_buf, str_init_mode_r);
    if (g_otc.map_file == NULL) { // the original retests our map (CP_302 C-4)
        error_exit(ERROR_OUR_MAP_AGAIN);
    }
    if (g_otc.enemy_map_file == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_init");
    }
    g_otc.map = mem_alloc(str_map_struct, sizeof(OML_LEVEL));
    if (g_otc.map == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_init");
    }
    g_otc.map->cells = NULL;
    g_otc.map->danims = NULL;
    g_otc.map->dressings = NULL;
    g_otc.deck = 0;
    g_otc.level = 0;
    oml_level_read(&g_otc, 0, 0, g_otc.map);

    g_otc.spellanm_file = file_open(str_spellanm_lib, str_init_mode_c);
    if (g_otc.spellanm_file == NULL) {
        error_exit(ERROR_SPELLANM);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_tile_lib_fmt, (int)g_otc.map->h.tile_set);
    g_otc.tile_lib = file_load(g_sprintf_buf);
    if (g_otc.tile_lib == NULL) {
        error_exit(ERROR_TILE_LIB);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_dress_lib_fmt, (int)g_otc.map->h.dress_set);
    g_otc.dress_lib = file_load(g_sprintf_buf);
    if (g_otc.dress_lib == NULL) {
        error_exit(ERROR_DRESS_LIB);
    }
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_tnm_lib_fmt, (int)g_otc.map->h.tnm_set);
    g_otc.tnm_lib = file_load(g_sprintf_buf);
    if (g_otc.tnm_lib == NULL) {
        error_exit(ERROR_TNM_LIB);
    }
    g_otc.effect_max = EFFECT_MAX;
    g_otc.effect_count = 0;
    g_otc.effects = mem_alloc(str_map_effects, EFFECT_MAX * sizeof(COMBAT_EFFECT));
    if (g_otc.effects == NULL) {
        error_exit(ERROR_EFFECTS);
    }
    g_otc.anim10.delay = 0x10;
    g_otc.anim10.frame = 0;
    g_otc.anim10.frame_count = 4;
    g_otc.anim10.mode = 0;
    g_otc.anim10.entry = 0;
    g_otc.spellanm10 = spellanm_load(10);
    g_otc.anim11.delay = 10;
    g_otc.anim11.frame = 0;
    g_otc.anim11.frame_count = 3;
    g_otc.anim11.mode = 0;
    g_otc.anim11.entry = 0;
    g_otc.spellanm11 = spellanm_load(11);

    board_crew_build(&g_party, &g_otc, &g_rand);
    g_otc.board_file = file_open(str_init_board_crw, str_init_mode_c);
    if (enemy_items_load(&g_otc, (char *)str_init_opcrew_crw, &g_rand) == 0) {
        g_otc.opcrew_file = NULL;
        g_otc.enemy_count = 0;
    } else {
        g_otc.opcrew_file = file_open(str_init_opcrew_crw, str_init_mode_c);
    }
    uint8_t *icon_ids = mem_alloc(str_used, ICON_IDS_MAX);
    if (icon_ids == NULL) {
        proc_fatal(FATAL_PORT, 0, "combat_init");
    }
    crew_file_ac_update(&g_otc, g_otc.board_file, g_otc.crew_count, g_otc.crew_items, 0);
    int16_t icons = crew_icons_collect((char *)str_init_board_crw, g_otc.crew_count, icon_ids, 0);
    if (g_otc.enemy_count == 0) {
        g_otc.phase = PHASE_WALK;
    } else {
        crew_file_ac_update(&g_otc, g_otc.opcrew_file, g_otc.enemy_count, g_otc.enemy_items,
                            CREW_COUNT_OFFSET);
        icons = crew_icons_collect((char *)str_init_opcrew_crw, g_otc.enemy_count, icon_ids,
                                   CREW_COUNT_OFFSET);
        g_otc.phase = 0;
    }
    icon_lib_load(icon_ids, icons);
    mem_free(icon_ids, NULL);
    g_otc.panel = g_otc.walk_buttons;
    if (g_otc.phase < PHASE_WALK) {
        g_otc.panel = g_otc.main_buttons;
    }

    g_otc.figures = mem_alloc(str_init_list, (uint32_t)deck_figures_max(&g_otc) * sizeof(FIGURE));
    if (g_otc.figures == NULL) {
        error_exit(ERROR_FIGURES);
    }
    g_otc.init_order =
        mem_alloc(str_init_order, (uint32_t)deck_figures_max(&g_otc) * sizeof(COMBAT_ORDER));
    if (g_otc.init_order == NULL) {
        error_exit(ERROR_INIT_ORDER);
    }
    combat_place_figures(&g_party, &g_otc, &g_rand);
    if (g_otc.phase < PHASE_WALK) {
        combat_initiative_roll(&g_otc, &g_rand);
        g_otc.phase = PHASE_FIRST_ROUND;
    }
    if (g_otc.phase < PHASE_WALK) {
        g_otc.order_pos = 0;
    } else {
        g_otc.active_pos = &g_otc.walker;
        g_otc.active = &g_party.crew[0];
        combat_view_follow(&g_otc.walker);
    }
    g_timer_ticked = 0;
    g_otc.quit = 0;
    g_timer_suspended = TIMER_SUSPENDED;
    timer_set_tick_handler(combat_tick_handler);
    hotkeys_set(music_toggle_hotkey, 1, combat_hotkeys);
    mouse_show();
    g_timer_suspended = 0;
    input_flush();
    shutdown_register(combat_cleanup, str_overhead);
}

// ------------------------------------------------------------------------------- OVL00

// The enemy's side from name (combat_init: "opcrew.crw"): no file or an empty one leaves the items
// NULL and the count 0; else the count word (TA-1.0.1.10 §6's C8 line: every loop takes it), the
// first record's undead bit clears enemy_talks, the living's levels summed, an "op item" block per
// record, then each nonzero id's ITEMS.ITM record as a COMBAT_ITEM, flags | 40h, the ammunition
// refilled (GD-1.0.1 PD-6). The list the original writes through unchecked: FATAL_PORT. Returns the
// living. Original: OTC enemy_items_load (OVL00:0000)
int16_t enemy_items_load(OtcState *s, char *name, BorlandRand *rng)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    uint8_t item_rec[ITEM_SIZE];
    memset(rec, 0, sizeof rec);
    memset(item_rec, 0, sizeof item_rec);
    CHARACTER c;
    ITEM it;
    int16_t living = 0;
    s->enemy_levels = 0;
    FILEOBJ *f = file_open(name, str_crew_mode_r);
    if (f == NULL || files_open_length(f) == 0) {
        s->enemy_items = NULL;
        s->enemy_count = 0;
        if (f != NULL) {
            file_close(f);
        }
        return living;
    }
    uint8_t word[2] = {(uint8_t)s->enemy_count, (uint8_t)((uint16_t)s->enemy_count >> 8)};
    file_read(f, word, sizeof word);
    s->enemy_count = (int16_t)le16(word);
    if (s->enemy_count == 0) {
        s->enemy_items = NULL;
    } else {
        s->enemy_items = mem_alloc(str_op_items_list,
                                   (uint32_t)((uint16_t)s->enemy_count * sizeof(COMBAT_ITEM *)));
        if (s->enemy_items == NULL) {
            proc_fatal(FATAL_PORT, 0, "enemy_items_load");
        }
        file_read(f, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        if ((c.creature_bits & CREATURE_UNDEAD) != 0) {
            s->enemy_talks = 0;
        }
        for (int16_t i = 0; i < s->enemy_count; i++) {
            if (c.hp > 0) {
                s->enemy_levels = (int16_t)(s->enemy_levels + c.level);
            }
            s->enemy_items[i] = item_block(str_op_item, item_ids_count(&c), ERROR_ENEMY_OP_ITEM);
            file_read(f, rec, CHARACTER_SIZE);
            world_character_read(rec, &c);
        }
        file_seek(f, CREW_COUNT_OFFSET, 0);
        for (int16_t i = 0; i < s->enemy_count; i++) {
            file_read(f, rec, CHARACTER_SIZE);
            world_character_read(rec, &c);
            if (c.hp > 0) {
                living++;
            }
            COMBAT_ITEM *dst = s->enemy_items[i];
            for (int16_t j = 0; j < ITEM_SLOTS; j++) {
                if (c.item_ids[j] != 0) {
                    file_seek(s->items_file, (int32_t)c.item_ids[j] * ITEM_SIZE, 0);
                    file_read(s->items_file, item_rec, ITEM_SIZE);
                    world_item_read(item_rec, &it);
                    if (is_ammunition(it.id)) {
                        it.quantity = ammunition_refill(rng);
                    }
                    combat_item_from(dst, &it, ITEM_READIED);
                    dst++;
                }
            }
        }
    }
    file_close(f);
    return living;
}

// [DR-1.0.1 #303] GD-1.0.1 PD-2, TA-1.0.1.10 AD-7 (coding plan CP_303 D-4): the crew file name
// ("r", 9Bh) read twice from its count word, taken as signed: the living (hp > 0) counted, then
// TTEMP.CRW ("w", 0ABh) written with their count and their records as read. Both closed, then
// name unlinked and TTEMP.CRW renamed to it, across stores, both results unchecked as the
// original's rename. A short read keeps the previous record's bytes in the zeroed buffer.
// Original: OTC crew_file_purge_dead (OVL00:032F)
void crew_file_purge_dead(char *name)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    uint8_t word[2];
    memset(rec, 0, sizeof rec);
    memset(word, 0, sizeof word);
    CHARACTER c;
    FILEOBJ *f = file_open(name, str_crew_mode_r);
    if (f == NULL) {
        error_exit(ERROR_PURGE_READ);
    }
    int16_t living = 0;
    file_read(f, word, sizeof word);
    int16_t count = (int16_t)le16(word);
    for (int16_t i = 0; i < count; i++) {
        file_read(f, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        if (c.hp > 0) {
            living++;
        }
    }
    file_seek(f, CREW_COUNT_OFFSET, 0);
    FILEOBJ *t = file_open(str_ttemp_crw, str_mode_w);
    if (t == NULL) {
        error_exit(ERROR_PURGE_WRITE);
    }
    put_le16(word, (uint16_t)living);
    file_write(t, word, sizeof word);
    for (int16_t i = 0; i < count; i++) {
        file_read(f, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        if (c.hp > 0) {
            file_write(t, rec, CHARACTER_SIZE);
        }
    }
    file_close(f);
    file_close(t);
    (void)files_unlink(name);
    (void)files_rename(str_ttemp_crw, name);
}

// lists[0..count - 1], then lists; nothing for NULL. Original: OTC item_lists_free (OVL00:0485)
void item_lists_free(COMBAT_ITEM **lists, int16_t count)
{
    SJ_TRACE_FN();
    if (lists != NULL) {
        for (int16_t i = 0; i < count; i++) {
            mem_free(lists[i], NULL);
        }
        mem_free(lists, NULL);
    }
}

// Our side (combat_init): DEFAULT.PTY's 10 officers, all counted (a dead one ai 1), then
// DEFAULT.CRW's living sailors, read until a short read (no count word); an item block per officer
// from DEFAULT.PIM, the ammunition refilled (GD-1.0.1 PD-6) and every slot's id into item_ids, and
// per living sailor from CREW.PIM, flags | 40h, the dead's blocks skipped; BOARD.CRW (no count
// word): the officers, then each living sailor with ai 1, hp_max 0 rolled 1-3. Port-only
// (TA-1.0.1.10 AD-8): sailor_index[10 + k] is the k-th living sailor's DEFAULT.CRW record, the
// officers' 0. The two lists the original writes through unchecked: FATAL_PORT. Original: OTC
// board_crew_build (OVL00:04D1)
void board_crew_build(PARTY *party, OtcState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    uint8_t rec[CHARACTER_SIZE];
    uint8_t item_rec[ITEM_SIZE];
    memset(rec, 0, sizeof rec);
    memset(item_rec, 0, sizeof item_rec);
    CHARACTER c;
    ITEM it;
    party_read(party, str_default_pty);
    s->crew_levels = 0;
    s->officer_count = 0;
    s->crew_count = 0;
    for (int16_t i = 0; i < OFFICERS; i++) {
        CHARACTER *o = &party->crew[i];
        if (o->hp < 1) {
            o->ai = 1;
        } else {
            s->crew_levels = (int16_t)(s->crew_levels + o->level);
            o->ai = 0;
        }
        s->officer_count++;
        s->crew_count++;
        o->spell_lock = 1;
        char_update_thac0(o);
    }
    FILEOBJ *crw = file_open(str_default_crw, str_crew_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_DEFAULT_CRW);
    }
    file_seek(crw, CREW_COUNT_OFFSET, 0);
    while (file_read(crw, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        world_character_read(rec, &c);
        if (c.hp > 0) {
            s->crew_count++;
            s->crew_levels = (int16_t)(s->crew_levels + c.level);
        }
    }
    file_close(crw);
    s->crew_items =
        mem_alloc(str_plyrs_item_list, (uint32_t)((size_t)s->crew_count * sizeof(COMBAT_ITEM *)));
    if (s->crew_items == NULL) {
        proc_fatal(FATAL_PORT, 0, "board_crew_build");
    }
    s->sailor_index =
        mem_alloc(str_sailor_index, (uint32_t)((size_t)s->crew_count * sizeof(uint16_t)));
    if (s->sailor_index == NULL) {
        proc_fatal(FATAL_PORT, 0, "board_crew_build");
    }

    FILEOBJ *pim = file_open(str_crew_default_pim, str_crew_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_DEFAULT_PIM);
    }
    for (int16_t i = 0; i < OFFICERS; i++) {
        s->crew_items[i] =
            item_block(str_pl_item, pim_block_count(pim, item_rec, &it), ERROR_OFFICER_BLOCK);
    }
    file_close(pim);
    pim = file_open(str_crew_pim, str_crew_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_CREW_PIM);
    }
    crw = file_open(str_default_crw, str_crew_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_DEFAULT_CRW_2);
    }
    file_seek(crw, CREW_COUNT_OFFSET, 0);
    int16_t k = OFFICERS;
    uint16_t record = 0;
    while (file_read(crw, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        world_character_read(rec, &c);
        if (c.hp < 1) {
            for (int16_t j = 0; j < ITEM_SLOTS; j++) {
                file_read(pim, item_rec, ITEM_SIZE);
            }
        } else {
            s->crew_items[k] =
                item_block(str_pl_item, pim_block_count(pim, item_rec, &it), ERROR_SAILOR_BLOCK);
            s->sailor_index[k] = record;
            k++;
        }
        record++;
    }
    file_close(pim);
    file_close(crw);

    pim = file_open(str_crew_default_pim, str_crew_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_DEFAULT_PIM_2);
    }
    for (int16_t i = 0; i < OFFICERS; i++) {
        COMBAT_ITEM *dst = s->crew_items[i];
        for (int16_t j = 0; j < ITEM_SLOTS; j++) {
            file_read(pim, item_rec, ITEM_SIZE);
            world_item_read(item_rec, &it);
            if (it.id != 0) {
                if (is_ammunition(it.id)) {
                    it.quantity = ammunition_refill(rng);
                }
                combat_item_from(dst, &it, 0);
                dst++;
            }
            party->crew[i].item_ids[j] = it.id;
        }
    }
    file_close(pim);
    pim = file_open(str_crew_pim, str_crew_mode_r);
    if (pim == NULL) {
        error_exit(ERROR_CREW_PIM_2);
    }
    crw = file_open(str_default_crw, str_crew_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_DEFAULT_CRW_3);
    }
    file_seek(crw, CREW_COUNT_OFFSET, 0);
    k = OFFICERS;
    while (file_read(crw, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        world_character_read(rec, &c);
        if (c.hp < 1) {
            for (int16_t j = 0; j < ITEM_SLOTS; j++) {
                file_read(pim, item_rec, ITEM_SIZE);
            }
        } else {
            COMBAT_ITEM *dst = s->crew_items[k];
            for (int16_t j = 0; j < ITEM_SLOTS; j++) {
                file_read(pim, item_rec, ITEM_SIZE);
                world_item_read(item_rec, &it);
                if (it.id != 0) {
                    combat_item_from(dst, &it, ITEM_READIED);
                    dst++;
                }
            }
            k++;
        }
    }
    file_close(pim);
    file_close(crw);

    FILEOBJ *board = file_open(str_crew_board_crw, str_mode_w);
    if (board == NULL) {
        error_exit(ERROR_BOARD_WRITE);
    }
    for (int16_t i = 0; i < OFFICERS; i++) {
        world_character_write(&party->crew[i], rec);
        file_write(board, rec, CHARACTER_SIZE);
    }
    crw = file_open(str_default_crw, str_crew_mode_r);
    if (crw == NULL) {
        error_exit(ERROR_DEFAULT_CRW_4);
    }
    file_seek(crw, CREW_COUNT_OFFSET, 0);
    while (file_read(crw, rec, CHARACTER_SIZE) == CHARACTER_SIZE) {
        world_character_read(rec, &c);
        if (c.hp > 0) {
            c.ai = 1;
            if (c.hp_max == 0) {
                c.hp_max = (int16_t)((int32_t)brand_rand(rng) * 3 / 0x8000 + 1);
            }
            char_update_thac0(&c);
            world_character_write(&c, rec);
            file_write(board, rec, CHARACTER_SIZE);
        }
    }
    file_close(board);
    file_close(crw);
}

// [DR-1.0.1 #303] The next ITEM of f into rec (CP_303 D-3): when its id is nonzero, ci's id
// (with_id: the officers only), flags, quantity and charges copied into it and, after a whole read
// only, the record written back over itself; ci's next entry returned then, else ci.
static const COMBAT_ITEM *item_write_back(FILEOBJ *f, uint8_t *rec, const COMBAT_ITEM *ci,
                                          bool with_id)
{
    ITEM it;
    uint16_t got = file_read(f, rec, ITEM_SIZE);
    world_item_read(rec, &it);
    if (it.id == 0) {
        return ci;
    }
    if (with_id) {
        it.id = ci->id;
    }
    it.flags = ci->flags;
    it.quantity = ci->quantity;
    it.charges = ci->charges;
    world_item_write(&it, rec);
    if (got == ITEM_SIZE) {
        file_seek(f, -(int32_t)ITEM_SIZE, 1);
        file_write(f, rec, ITEM_SIZE);
    }
    return ci + 1;
}

// [DR-1.0.1 #303] GD-1.0.1 PD-6, TA-1.0.1.10 AD-8 (coding plan CP_303 D-3): the fight's items back
// into their records. DEFAULT.PIM ("r", 1C0h): the 10 officers' 16 ITEMs each in sequence, each
// nonzero one taking its block's next entry's id, flags, quantity and charges. CREW.PIM ("r",
// 1D8h): each living sailor from crew index 10 to crew_count - 1 (signed) at his own block,
// sailor_index[i] * 16 * 88h (32-bit), the same copy less the id. Each copy is written back over
// its record after a whole read; the original's seek of +65400 and its missing write are GD-1.0.1
// PD-6's fix. The records go through C4's codec in a buffer zeroed at entry. Original: OTC
// combat_items_write_back (OVL00:0C98)
void combat_items_write_back(const OtcState *s)
{
    SJ_TRACE_FN();
    uint8_t rec[ITEM_SIZE];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = file_open(str_crew_default_pim, str_crew_mode_r);
    if (f == NULL) {
        error_exit(ERROR_WRITE_BACK_DEFAULT_PIM);
    }
    int16_t i = 0;
    for (; i < OFFICERS; i++) {
        const COMBAT_ITEM *ci = s->crew_items[i];
        for (int16_t j = 0; j < ITEM_SLOTS; j++) {
            ci = item_write_back(f, rec, ci, true);
        }
    }
    file_close(f);
    f = file_open(str_crew_pim, str_crew_mode_r);
    if (f == NULL) {
        error_exit(ERROR_WRITE_BACK_CREW_PIM);
    }
    for (; i < s->crew_count; i++) {
        const COMBAT_ITEM *ci = s->crew_items[i];
        file_seek(f, (int32_t)s->sailor_index[i] * ITEM_SLOTS * ITEM_SIZE, 0);
        for (int16_t j = 0; j < ITEM_SLOTS; j++) {
            ci = item_write_back(f, rec, ci, false);
        }
    }
    file_close(f);
}

// Animation index of spellanm.lib (g_otc.spellanm_file): its offset, then the frame count n and the
// first frame's size s; a "tanm" block of n * s + 2n bytes (16-bit) and 4 more, read from the
// count word on (LIB.md). Original: OTC spellanm_load (OVL00:0E3F)
void *spellanm_load(int16_t index)
{
    SJ_TRACE_FN();
    FILEOBJ *f = g_otc.spellanm_file;
    int32_t offset = (int32_t)index * 4;
    uint8_t word[4];
    put_le32(word, (uint32_t)offset);
    uint8_t n[2] = {0};
    uint8_t size[2] = {0};
    file_seek(f, offset, 0);
    file_read(f, word, sizeof word);
    file_seek(f, (int32_t)le32(word), 0);
    file_read(f, n, sizeof n);
    file_read(f, size, sizeof size);
    int16_t bytes = (int16_t)(uint16_t)((uint32_t)le16(size) * le16(n) + (uint32_t)le16(n) * 2u);
    void *buf = mem_alloc(str_tanm, (uint32_t)(int32_t)(int16_t)(bytes + 4));
    if (buf == NULL) {
        error_exit(ERROR_TANM);
    }
    file_seek(f, -2, 1);
    file_read(f, buf, (uint32_t)(int32_t)bytes);
    return buf;
}

// ------------------------------------------------------------------------------- OVL02

// [DR-1.0.1 #303] TA-1.0.1.10 §4.3 (coding plan CP_303 C-2, D-2): the fight's end, in the
// original's order: the mouse hidden, the tick handler off under the suspension, the mask shape and
// the four button sets freed; BOARD.CRW and OPCREW.CRW (when open) closed before the write-back
// (GD-1.0.1 PD-6) and the purge of OPCREW.CRW (PD-2), between the crew's lists and the enemy's; the
// maps, items.itm and spellanm.lib closed, the libraries, the animations, bwood, the figures, the
// initiative order, the map and the effects freed; active only in a fight with an enemy crew (phase
// below 32h), as the walk's points at the party's captain; the draw buffer freed. The original's
// NULL tests stay. Port-only: sailor_index freed after the crew's lists (AD-8). Its unregister
// takes the handler only (AD-12: the original's "over" against "overhead"). Original: OTC
// combat_cleanup (OVL02:0000)
void combat_cleanup(void)
{
    SJ_TRACE_FN();
    mouse_hide();
    g_timer_suspended = TIMER_SUSPENDED;
    timer_disable_tick_handler();
    mem_free(g_otc.mask_shape, NULL);
    gui_controls_free(g_otc.main_buttons);
    gui_controls_free(g_otc.parley_buttons);
    gui_controls_free(g_otc.walk_buttons);
    gui_controls_free(g_otc.target_buttons);
    file_close(g_otc.board_file);
    if (g_otc.opcrew_file != NULL) {
        file_close(g_otc.opcrew_file);
    }
    combat_items_write_back(&g_otc);
    item_lists_free(g_otc.crew_items, g_otc.crew_count);
    mem_free(g_otc.sailor_index, NULL);
    crew_file_purge_dead((char *)str_cleanup_opcrew_crw);
    item_lists_free(g_otc.enemy_items, g_otc.enemy_count);
    file_close(g_otc.map_file);
    file_close(g_otc.enemy_map_file);
    file_close(g_otc.items_file);
    mem_free(g_otc.icon_lib, NULL);
    mem_free(g_otc.tile_lib, NULL);
    if (g_otc.dress_lib != NULL) {
        mem_free(g_otc.dress_lib, NULL);
    }
    if (g_otc.tnm_lib != NULL) {
        mem_free(g_otc.tnm_lib, NULL);
    }
    file_close(g_otc.spellanm_file);
    mem_free(g_otc.spellanm10, NULL);
    mem_free(g_otc.spellanm11, NULL);
    mem_free(g_otc.bwood, NULL);
    mem_free(g_otc.figures, NULL);
    mem_free(g_otc.init_order, NULL);
    oml_level_free(g_otc.map);
    if (g_otc.effects != NULL) {
        mem_free(g_otc.effects, NULL);
    }
    if (g_otc.phase < PHASE_WALK && g_otc.active != NULL) {
        mem_free(g_otc.active, NULL);
    }
    drawbuf_free(g_otc.drawbuf);
    g_timer_suspended = 0;
    shutdown_unregister(combat_cleanup);
}

// The figure's size in cells: the two words of its slot's entry in the icon library (the offset's
// low word). A slot at or past the library's entries (its first offset / 4 - 1) is FATAL_PORT
// (TA-1.0.1.10 AD-12 (c)). Original: OTC figure_size_from_icon (OVL02:0245)
void figure_size_from_icon(FIGURE_POS *pos, void *icon_lib)
{
    SJ_TRACE_FN();
    const uint8_t *lib = icon_lib;
    if ((uint32_t)pos->icon + 1 >= le32(lib) / 4) {
        proc_fatal(FATAL_PORT, 0, "figure_size_from_icon");
    }
    uint16_t at = le16(lib + (size_t)pos->icon * 4);
    pos->width = (int16_t)le16(lib + at);
    pos->height = (int16_t)le16(lib + (uint16_t)(at + 2));
}

// Record index of a .ipc file: x and y into pos; a short read gives the buffer's zeros (CP_302
// D-8). Returns 1. Original: OTC ipc_pos_read (OVL02:02B9)
int16_t ipc_pos_read(FIGURE_POS *pos, int16_t index, FILEOBJ *f)
{
    SJ_TRACE_FN();
    uint8_t rec[IPC_POS_SIZE];
    memset(rec, 0, sizeof rec);
    IPC_POS p;
    file_seek(f, (int32_t)index * IPC_POS_SIZE, 0);
    file_read(f, rec, IPC_POS_SIZE);
    world_ipc_pos_read(rec, &p);
    pos->x = p.x;
    pos->y = p.y;
    return 1;
}

// While no cell is found and fewer than 30 tries: x = 6 + (width - 6) * rand / 8000h, y likewise,
// and the cell is open with an area and no flags. A cell found on the 30th try is still a miss
// (CP_302 C-2; GD-1.0.1 RL-1). 1 with *x, *y, else 0 with them untouched. Original: OTC
// oml_random_open_cell (OVL02:031F)
int16_t oml_random_open_cell(FILEOBJ *map, int16_t level, int16_t *x, int16_t *y, BorlandRand *rng)
{
    SJ_TRACE_FN();
    OML_LEVEL_HEADER h;
    memset(&h, 0, sizeof h);
    uint8_t rec[OML_CELL_SIZE];
    memset(rec, 0, sizeof rec);
    OML_CELL cell;
    deck_oml_level_header(map, level, &h, "oml_random_open_cell");
    int32_t cells = file_tell(map);
    int16_t tries = 0;
    int16_t found = 0;
    int16_t cx = 0;
    int16_t cy = 0;
    while (found == 0 && tries < SCATTER_TRIES) {
        tries++;
        cx = (int16_t)((int32_t)(int16_t)(h.width - SCATTER_EDGE) * brand_rand(rng) / 0x8000 +
                       SCATTER_EDGE);
        cy = (int16_t)((int32_t)(int16_t)(h.height - SCATTER_EDGE) * brand_rand(rng) / 0x8000 +
                       SCATTER_EDGE);
        uint16_t at = (uint16_t)(((uint16_t)cx + (uint16_t)cy * h.width) * OML_CELL_SIZE);
        file_seek(map, (int32_t)((uint32_t)cells + at), 0);
        file_read(map, rec, OML_CELL_SIZE);
        world_oml_cell_read(rec, &cell);
        if (cell.area != 0 && cell.flags == 0) {
            found = 1;
        }
    }
    if (tries < SCATTER_TRIES) {
        *x = cx;
        *y = cy;
        return 1;
    }
    return 0;
}

// The citadel (combat_place_figures, enemy type 99): with more than 10 enemy figures, the first 10
// move to open cells of the enemy's level -1 (slot 129); a figure whose tries fail keeps its .ipc
// cell. Original: OTC citadel_defenders_scatter (OVL02:04B0)
void citadel_defenders_scatter(OtcState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int16_t ours = 0;
    int16_t theirs = 0;
    for (int16_t i = 0; i < s->figure_count; i++) {
        if (s->figures[i].side == 0) {
            ours++;
        } else {
            theirs++;
        }
    }
    if (theirs > SCATTER_FIGURES) {
        FIGURE *fig = s->figures + ours;
        for (int16_t i = 0; i < SCATTER_FIGURES; i++) {
            int16_t x = 0;
            int16_t y = 0;
            if (oml_random_open_cell(s->enemy_map_file, -1, &x, &y, rng) != 0) {
                fig->pos.x = x;
                fig->pos.y = y;
                fig->pos.level = -1;
            }
            fig++;
        }
    }
}

// The next figure of the set-up: past the figures' entries is FATAL_PORT (TA-1.0.1.10 AD-12 (c)).
static FIGURE *figure_at(const OtcState *s, FIGURE *fig)
{
    if (fig - s->figures >= deck_figures_max(s)) {
        proc_fatal(FATAL_PORT, 0, "combat_place_figures");
    }
    return fig;
}

// One figure's place: .ipc record n, facing rand * 4 / 8000h, deck 0, level 0, its size.
static void figure_place(const OtcState *s, FIGURE *fig, int16_t n, FILEOBJ *ipc, BorlandRand *rng)
{
    ipc_pos_read(&fig->pos, n, ipc);
    fig->pos.facing = (uint8_t)(((int32_t)brand_rand(rng) << 2) / 0x8000);
    fig->pos.deck = 0;
    fig->pos.level = 0;
    figure_size_from_icon(&fig->pos, s->icon_lib);
}

// The figures on deck 0 (the enemy's ship): ours from BOARD.CRW at s<enemy>c0.ipc, then the
// enemy's from OPCREW.CRW at s<enemy>c1.ipc; on our deck s<ship>c1 and c0, the kept code no caller
// reaches (TA-1.0.1.10 §4.1). Each side's first 10 (ours: officer_count) or 8 records a figure
// each, the rest up to 5 to a figure; a side's 20th figure is counted but not filled, and the
// regroup never repeats (otc-combat.md "Quirks"). Without an enemy crew (phase 32h) the walker at
// record 1 with the captain's icon. The citadel then scatters. Original: OTC combat_place_figures
// (OVL02:0569)
void combat_place_figures(PARTY *party, OtcState *s, BorlandRand *rng)
{
    SJ_TRACE_FN();
    const char *fn = "combat_place_figures";
    uint8_t rec[CHARACTER_SIZE];
    memset(rec, 0, sizeof rec);
    CHARACTER c;
    if (s->phase >= PHASE_WALK) {
        if (s->deck == 0) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c0_fmt, (int)s->enemy_ship_type);
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c1_fmt, (int)s->ship_type);
        }
        FILEOBJ *ipc = file_open(g_sprintf_buf, str_place_mode_r);
        if (ipc == NULL) {
            error_exit(ERROR_WALKER_IPC);
        }
        ipc_pos_read(&s->walker, 1, ipc);
        s->walker.facing = 0;
        s->walker.deck = 0;
        s->walker.level = 0;
        s->walker.icon = icon_slot(s, party->crew[0].icon, fn);
        figure_size_from_icon(&s->walker, s->icon_lib);
        file_close(ipc);
        return;
    }

    if (s->deck == 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c0_fmt, (int)s->enemy_ship_type);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c1_fmt, (int)s->ship_type);
    }
    FILEOBJ *ipc = file_open(g_sprintf_buf, str_place_mode_r);
    if (ipc == NULL) {
        error_exit(ERROR_OUR_IPC);
    }
    FILEOBJ *crew = file_open(str_place_board_crw, str_place_mode_r);
    if (crew == NULL) {
        error_exit(ERROR_BOARD_READ);
    }
    FIGURE *fig = NULL;
    int16_t group = GROUP_BASE;
    do {
        group++;
        s->figure_count = 0;
        fig = s->figures;
        file_seek(crew, 0, 0);
        file_read(crew, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        int16_t i = 0;
        while (i < s->crew_count) {
            figure_at(s, fig)->first = (uint8_t)i;
            s->figure_count++;
            if (s->figure_count > FIGURES_PER_SIDE - 1) {
                break;
            }
            fig->pos.icon = icon_slot(s, c.icon, fn);
            if (i < s->officer_count) {
                fig->alive = c.hp < 1 ? 0 : 1;
                fig->able = fig->alive;
                fig->members = 1;
                fig->unconscious = 0;
                i++;
                file_read(crew, rec, CHARACTER_SIZE);
                world_character_read(rec, &c);
            } else {
                int16_t members = 0;
                int16_t alive = 0;
                for (; members < group && i < s->crew_count; i++) {
                    if (c.hp > 0) {
                        alive++;
                    }
                    file_read(crew, rec, CHARACTER_SIZE);
                    world_character_read(rec, &c);
                    members++;
                }
                fig->unconscious = 0;
                fig->alive = (uint8_t)alive;
                fig->able = (uint8_t)alive;
                fig->members = (uint8_t)members;
            }
            fig->side = 0;
            figure_place(s, fig, s->figure_count, ipc, rng);
            fig++;
        }
    } while (s->figure_count > FIGURES_PER_SIDE);
    file_close(crew);
    file_close(ipc);

    if (s->deck == 0) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c1_fmt, (int)s->enemy_ship_type);
    } else {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_ipc_c0_fmt, (int)s->ship_type);
    }
    ipc = file_open(g_sprintf_buf, str_place_mode_r);
    if (ipc == NULL) {
        error_exit(ERROR_ENEMY_IPC);
    }
    crew = file_open(str_cleanup_opcrew_crw, str_place_mode_r);
    if (crew == NULL) {
        error_exit(ERROR_OPCREW_READ);
    }
    FIGURE *first = fig;
    int16_t placed = 0;
    group = GROUP_BASE;
    do {
        group++;
        placed = 0;
        fig = first;
        file_seek(crew, CREW_COUNT_OFFSET, 0);
        file_read(crew, rec, CHARACTER_SIZE);
        world_character_read(rec, &c);
        int16_t i = 0;
        while (i < s->enemy_count) {
            figure_at(s, fig)->first = (uint8_t)i;
            fig->side = 1;
            placed++;
            if (placed > FIGURES_PER_SIDE - 1) {
                break;
            }
            fig->pos.icon = icon_slot(s, c.icon, fn);
            if (i < ENEMY_LEADERS) {
                fig->alive = c.hp < 1 ? 0 : 1;
                fig->able = fig->alive;
                fig->unconscious = 0;
                fig->members = 1;
                i++;
                file_read(crew, rec, CHARACTER_SIZE);
                world_character_read(rec, &c);
            } else {
                int16_t members = 0;
                int16_t alive = 0;
                for (; members < group && i < s->enemy_count; i++) {
                    if (c.hp > 0) {
                        alive++;
                    }
                    file_read(crew, rec, CHARACTER_SIZE);
                    world_character_read(rec, &c);
                    members++;
                }
                fig->alive = (uint8_t)alive;
                fig->able = (uint8_t)alive;
                fig->members = (uint8_t)members;
                fig->unconscious = 0;
            }
            figure_place(s, fig, placed, ipc, rng);
            fig++;
        }
    } while (placed > FIGURES_PER_SIDE);
    file_close(crew);
    file_close(ipc);
    s->figure_count = (int16_t)(s->figure_count + placed);
    if (s->enemy_ship_type == CITADEL) {
        citadel_defenders_scatter(s, rng);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
