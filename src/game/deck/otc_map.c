// [DR-1.0.1 #302] game/deck's map file (TA-1.0.1.10 §4.1, §4.4; coding plan CP_302 D-6, D-8): the
// level reader of a deck map and its buffers, oml_level_read and oml_level_free (SJ_decomp
// src/otc/CODE_04E2.c; docs/formats/OML.md), and deck_oml_level_header, the port-only header read
// oml_random_open_cell shares. [DR-1.0.1 #305] T-3.1 (coding plan CP_305 D-1 to D-8): the cell
// accessor deck_oml_cell, through which every cell access goes; the view, the animations and the
// tick handler, the visibility pass, and the drawing of the tiles, dressings, animated dressings,
// clouds, figures and the walker (docs/game/otc-fight.md "Coordinates and the view",
// "Animations", "Visibility", "Drawing the figures"; LIB.md), as the original in its order.
// [DR-1.0.1 #306] Its "%d" is shared with otc_panel.c through deck_internal.h (coding plan CP_306
// D-1).
#include "game/deck/deck.h"
#include "deck_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

// [DR-1.0.1 #305] snprintf, memcpy and memmove are bounded here; the analyzer asks for Annex K's _s
// forms, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The original's error codes of the three buffers, the slot table's first negative level's slot and
// its size, and an unused slot's offset.
enum {
    OML_ERROR_CELLS = 0x1F2,
    OML_ERROR_DANIMS = 0x206,
    OML_ERROR_DRESSINGS = 0x219,
    OML_NEGATIVE_BASE = 0x80,
    OML_SLOTS = 256
};
#define OML_SLOT_UNUSED 0xFFFFFFFFu

// OTC DGROUP 00ED, 00F6 and 0102: the buffers' names (src/otc/CODE_04E2.c).
static const char str_over_map[] = "over map";
static const char str_over_danims[] = "over danims";
static const char str_over_dressings[] = "over dressings";

// Port-only (CP_302 D-6): the level's slot (level, or 80h - level when negative), its offset from
// the slot table, the 22 header bytes at it through the codec, over *h's own bytes, so a short read
// keeps what h held, as the original's read into its struct. A slot past 255, an unused slot
// (FFFFFFFFh) and cells past FFFFh bytes are FATAL_PORT fn (TA-1.0.1.10 AD-12 (c)). The position is
// left at the cells.
void deck_oml_level_header(FILEOBJ *f, int16_t level, OML_LEVEL_HEADER *h, const char *fn)
{
    int32_t slot = level < 0 ? OML_NEGATIVE_BASE - (int32_t)level : level;
    if (slot >= OML_SLOTS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    uint8_t word[4] = {0};
    file_seek(f, slot * 4, 0);
    file_read(f, word, sizeof word);
    uint32_t offset = (uint32_t)word[0] | (uint32_t)word[1] << 8 | (uint32_t)word[2] << 16 |
                      (uint32_t)word[3] << 24;
    if (offset == OML_SLOT_UNUSED) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    uint8_t rec[OML_LEVEL_HEADER_SIZE];
    world_oml_level_header_write(h, rec);
    file_seek(f, (int32_t)offset, 0);
    file_read(f, rec, sizeof rec);
    world_oml_level_header_read(rec, h);
    if ((uint32_t)h->width * h->height * OML_CELL_SIZE > 0xFFFFu) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// A buffer of the level's records (CP_302 D-6): when the buffer is NULL or bytes passes the
// high-water mark *max, the mark rises, the old buffer goes and a buffer of mark / record entries
// takes its place, extra bytes more (the original's + 1); NULL is error_exit(code). The capacity at
// the mark is the original's size with its one map struct, and stays safe for a second one.
static void *level_buffer(void *buf, uint16_t bytes, uint16_t *max, uint16_t record, size_t entry,
                          size_t extra, const char *name, int16_t code)
{
    if (buf != NULL && bytes <= *max) {
        return buf;
    }
    if (*max < bytes) {
        *max = bytes;
    }
    if (buf != NULL) {
        mem_free(buf, NULL);
    }
    buf = mem_alloc(name, (uint32_t)((size_t)(*max / record) * entry + extra));
    if (buf == NULL) {
        error_exit(code);
    }
    return buf;
}

// Reads level of the deck's map file (deck 0 the enemy's, else ours) into map: the header, then the
// cells, the animated dressings and the dressings into buffers of the largest size read
// (TA-1.0.1.10 §4.4; OML.md "Quirks"); the dressings always (GD-1.0.1 RL-10). Each record is read
// over its entry's own bytes, as the original's read into the buffer. Returns 0. Original: OTC
// oml_level_read (CODE_04E2:0829)
int16_t oml_level_read(OtcState *s, int16_t deck, int16_t level, OML_LEVEL *map)
{
    SJ_TRACE_FN();
    FILEOBJ *f = deck != 0 ? s->map_file : s->enemy_map_file;
    deck_oml_level_header(f, level, &map->h, "oml_level_read");

    uint16_t bytes = (uint16_t)(map->h.width * map->h.height * OML_CELL_SIZE);
    map->cells = level_buffer(map->cells, bytes, &s->oml_cells_max, OML_CELL_SIZE, sizeof(OML_CELL),
                              0, str_over_map, OML_ERROR_CELLS);
    uint8_t rec[OML_DANIM_SIZE];
    // [DR-1.0.1 #305] Through the accessor (CP_305 D-1), in range by construction.
    for (uint16_t i = 0; i < bytes / OML_CELL_SIZE; i++) {
        OML_CELL *cell = deck_oml_cell(map, i, "oml_level_read");
        world_oml_cell_write(cell, rec);
        file_read(f, rec, OML_CELL_SIZE);
        world_oml_cell_read(rec, cell);
    }

    bytes = (uint16_t)(map->h.danim_count * OML_DANIM_SIZE);
    map->danims = level_buffer(map->danims, bytes, &s->oml_danims_max, OML_DANIM_SIZE,
                               sizeof(OML_DANIM), 1, str_over_danims, OML_ERROR_DANIMS);
    for (uint16_t i = 0; i < map->h.danim_count; i++) {
        world_oml_danim_write(&map->danims[i], rec);
        file_read(f, rec, OML_DANIM_SIZE);
        world_oml_danim_read(rec, &map->danims[i]);
    }

    bytes = (uint16_t)(map->h.dressing_count * OML_DRESSING_SIZE);
    map->dressings = level_buffer(map->dressings, bytes, &s->oml_dressings_max, OML_DRESSING_SIZE,
                                  sizeof(OML_DRESSING), 1, str_over_dressings, OML_ERROR_DRESSINGS);
    for (uint16_t i = 0; i < map->h.dressing_count; i++) {
        world_oml_dressing_write(&map->dressings[i], rec);
        file_read(f, rec, OML_DRESSING_SIZE);
        world_oml_dressing_read(rec, &map->dressings[i]);
    }
    return 0;
}

// The dressings and the animated dressings when not NULL, the cells, then the map. Original: OTC
// oml_level_free (CODE_04E2:0B01)
void oml_level_free(OML_LEVEL *map)
{
    SJ_TRACE_FN();
    if (map->dressings != NULL) {
        mem_free(map->dressings, NULL);
    }
    if (map->danims != NULL) {
        mem_free(map->danims, NULL);
    }
    mem_free(map->cells, NULL);
    mem_free(map, NULL);
}

// ------------------------------------------------------------------------------ T-3.1

// [DR-1.0.1 #305] The original's constants (CP_305 C-2): a cell's pixels, the view's origin and
// cells, the clamp's limits, the flags, the tiles, the palette's rotating runs, the song that
// wraps, the colours, the clouds' kinds, the condition that shows the invisible, the MSH fields.
enum {
    CELL_PX = 24,
    VIEW_X0 = 8,
    VIEW_Y0 = 7,
    VIEW_COLS = 7,
    VIEW_ROWS = 6,
    VIS_COLS = 9,
    VIS_ROWS = 8,
    VIEW_MIN = 2,
    VIEW_SPAN = 11,
    CENTRE = 3,
    F_BLOCKS = 0x01,
    F_DOOR = 0x02,
    F_VISIBLE = 0x04,
    F_STAIRS = 0x08,
    F_SEE_THROUGH = 0x10,
    F_OPEN = 0x20,
    F_ALWAYS = 0x40,
    F_IN_SIGHT = 0x80,
    TILE_BYTES = 0x249,
    TILE_JOINS = 0x0C,
    TILE_ABOVE_LIMIT = 0x11,
    DANIM_TICKS = 50,
    RUN_A = 0xF0 * 3,
    RUN_B = 0xF8 * 3,
    RUN_TAIL = 7 * 3,
    SONG_WRAPS = 7,
    TIMER_TICKED = 7,
    COLOR_PLAYER = 0xF0,
    COLOR_COMPUTER = 0xF8,
    COLOR_COUNT = 7,
    KIND_CLOUD = 0x39,
    KIND_GAS = 0x3A,
    COND_SEE_INVISIBLE = 0x36,
    MSH_W = 4,
    MSH_H = 6,
    MSH_PIXELS = 9,
    ICON_PIXELS = 576
};
#define SLOT_UNUSED 0xFFFFFFFFu

// [DR-1.0.1 #305] OTC DGROUP 01C1: a group's count (CP_305 D-6). [DR-1.0.1 #306] otc_panel.c
// reads it too, so it is deck_internal.h's (coding plan CP_306 D-1).
const char str_combat_d_fmt[] = "%d";

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

// [DR-1.0.1 #305] Port-only (TA-1.0.1.10 §4.4; CP_305 D-1): cell index of map, the linear
// y x width + x; an index below 0 or at or past width x height is proc_fatal(FATAL_PORT, 0, fn)
// (AD-12 (c)), the original's reads into the neighbouring row kept.
OML_CELL *deck_oml_cell(const OML_LEVEL *map, int32_t index, const char *fn)
{
    if (index < 0 || index >= (int32_t)map->h.width * map->h.height) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return &map->cells[index];
}

// The linear index of (x, y) in map, in 32 bits, so that a negative stays negative (D-1).
static int32_t cell_index(const OML_LEVEL *map, int32_t x, int32_t y)
{
    return x + y * (int32_t)map->h.width;
}

// The view's column and row: the view cell's remainder and quotient by the width, C's truncation
// being the original's idiv (D-2).
static int16_t view_x_of(const OML_LEVEL *map, int16_t view_cell)
{
    return (int16_t)(view_cell % (int16_t)map->h.width);
}

static int16_t view_y_of(const OML_LEVEL *map, int16_t view_cell)
{
    return (int16_t)(view_cell / (int16_t)map->h.width);
}

// [DR-1.0.1 #305] A cross in color over cell (x, y) of the view: two 9-pixel strokes either side
// of the cell's centre on each axis, without the view's origin, as the original (C-2). Original:
// OTC map_draw_target_mark (CODE_04E2:000F)
void map_draw_target_mark(int16_t color, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    gfx_set_color(color);
    const OML_LEVEL *map = g_otc.map;
    int16_t px = (int16_t)((x - view_x_of(map, g_otc.view_cell)) * CELL_PX);
    int16_t py = (int16_t)((y - view_y_of(map, g_otc.view_cell)) * CELL_PX);
    gfx_hline((int16_t)(px + 10), (int16_t)(px + 18), (int16_t)(py + 19));
    gfx_hline((int16_t)(px + 22), (int16_t)(px + 30), (int16_t)(py + 19));
    gfx_line((int16_t)(px + 20), (int16_t)(py + 9), (int16_t)(px + 20), (int16_t)(py + 17));
    gfx_line((int16_t)(px + 20), (int16_t)(py + 21), (int16_t)(px + 20), (int16_t)(py + 29));
}

// [DR-1.0.1 #305] The re-centring of combat_view_center and combat_view_follow (C-2, D-2): row
// and column 3, the top-left cell at (x - 3, y - 3), then the row loop and the column loop, each
// step writing the view cell, as the original. A loop that cannot end (fewer than 13 rows or
// columns: its limit below 2) is proc_fatal(FATAL_PORT, 0, fn) before it (AD-12 (e)).
static void view_recentre(const OML_LEVEL *map, int16_t x, int16_t y, const char *fn)
{
    int16_t w = (int16_t)map->h.width;
    int16_t row_max = (int16_t)(map->h.height - VIEW_SPAN);
    int16_t col_max = (int16_t)(w - VIEW_SPAN);
    g_otc.view_row = CENTRE;
    g_otc.view_col = CENTRE;
    int16_t cx = (int16_t)(x - CENTRE);
    int16_t cy = (int16_t)(y - CENTRE);
    if (row_max < VIEW_MIN) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    g_otc.view_cell = (int16_t)(cx + cy * w);
    while (cy < VIEW_MIN || cy > row_max) {
        if (cy < VIEW_MIN) {
            cy++;
            g_otc.view_row--;
        } else {
            cy--;
            g_otc.view_row++;
        }
        g_otc.view_cell = (int16_t)(cx + cy * w);
    }
    if (col_max < VIEW_MIN) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    while (cx < VIEW_MIN || cx > col_max) {
        if (cx < VIEW_MIN) {
            cx++;
            g_otc.view_col--;
        } else {
            cx--;
            g_otc.view_col++;
        }
        g_otc.view_cell = (int16_t)(cx + cy * w);
    }
}

// [DR-1.0.1 #305] Keeps the view when (x, y) lies strictly inside it (vx < x < vx + 6, vy < y <
// vy + 5) and the view within the limits 2 to height - 11 and width - 11, with view_row and
// view_col the cell's place in it; else re-centres (C-2). Original: OTC combat_view_center
// (CODE_04E2:03D1)
void combat_view_center(int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    const OML_LEVEL *map = g_otc.map;
    int16_t vx = view_x_of(map, g_otc.view_cell);
    int16_t vy = view_y_of(map, g_otc.view_cell);
    bool keep = vx < x && x < vx + 6 && vy < y && y < vy + 5;
    if (vy < VIEW_MIN || vy > (int16_t)(map->h.height - VIEW_SPAN)) {
        keep = false;
    }
    if (vx < VIEW_MIN || vx > (int16_t)(map->h.width - VIEW_SPAN)) {
        keep = false;
    }
    if (!keep) {
        view_recentre(map, x, y, "combat_view_center");
        return;
    }
    g_otc.view_row = (int16_t)(y - vy);
    g_otc.view_col = (int16_t)(x - vx);
}

// [DR-1.0.1 #305] Keeps the view while the figure is more than the margin inside it and the view
// plus the margin lies within the limits (the original's test: CP_305 C-2, C-3), leaving view_row
// and view_col; else re-centres. Original: OTC combat_view_follow (CODE_04E2:21BE)
void combat_view_follow(FIGURE_POS *pos)
{
    SJ_TRACE_FN();
    const OML_LEVEL *map = g_otc.map;
    int16_t vx = view_x_of(map, g_otc.view_cell);
    int16_t vy = view_y_of(map, g_otc.view_cell);
    int16_t mx = (int16_t)(vx + g_otc.margin);
    int16_t my = (int16_t)(vy + g_otc.margin);
    bool keep = mx < pos->x && pos->x < vx + 7 - g_otc.margin && my < pos->y &&
                pos->y < vy + 6 - g_otc.margin;
    if (my < VIEW_MIN || my > (int16_t)(map->h.height - VIEW_SPAN)) {
        keep = false;
    }
    if (mx < VIEW_MIN || mx > (int16_t)(map->h.width - VIEW_SPAN)) {
        keep = false;
    }
    if (!keep) {
        view_recentre(map, pos->x, pos->y, "combat_view_follow");
    }
}

// [DR-1.0.1 #305] One step of an animation record (C-2, D-3): mode bit 0 clear, frame + 1, back
// to 0 at frame_count; bit 0 set and bit 1 clear, frame - 1, at -1 frame 1 and bit 1 set; bit 1
// set, frame + 1, at frame_count frame - 2 and bit 1 cleared. The frame is compared as a byte.
static void anim_step(OML_DANIM *a)
{
    if ((a->mode & 1) == 0) {
        a->frame = (int8_t)(a->frame + 1);
        if ((uint8_t)a->frame == a->frame_count) {
            a->frame = 0;
        }
    } else if ((a->mode & 2) == 0) {
        a->frame = (int8_t)(a->frame - 1);
        if (a->frame == -1) {
            a->frame = 1;
            a->mode = (uint8_t)(a->mode | 2);
        }
    } else {
        a->frame = (int8_t)(a->frame + 1);
        if ((uint8_t)a->frame == a->frame_count) {
            a->frame = (int8_t)(a->frame - 2);
            a->mode = (uint8_t)(a->mode & 0xFD);
        }
    }
}

// A record whose delay is 0 steps every call; else when delay ticks have passed since *last (the
// unsigned 16-bit difference), *last then the tick.
static void anim_tick(OML_DANIM *a, uint16_t *last, uint16_t ticks)
{
    if (a->delay == 0) {
        anim_step(a);
    } else if (a->delay <= (uint16_t)(ticks - *last)) {
        anim_step(a);
        *last = ticks;
    }
}

// [DR-1.0.1 #305] Steps the level's animated dressings, the spell's animation while a target is
// chosen, and anim10 and anim11, by g_timer_ticks read once (C-2, D-3; AD-4: as the original has
// it). danim_ticks has 50 entries: a delayed danim at index 50 or more is proc_fatal(FATAL_PORT,
// 0, "combat_anims_step") before its read (AD-12 (c)). Original: OTC combat_anims_step
// (CODE_04E2:2B36)
void combat_anims_step(void)
{
    SJ_TRACE_FN();
    uint16_t ticks = g_timer_ticks;
    OML_LEVEL *map = g_otc.map;
    for (int16_t i = 0; i < (int16_t)map->h.danim_count; i++) {
        OML_DANIM *d = &map->danims[i];
        if (d->delay == 0) {
            anim_step(d);
            continue;
        }
        if (i >= DANIM_TICKS) {
            proc_fatal(FATAL_PORT, 0, "combat_anims_step");
        }
        anim_tick(d, &g_otc.danim_ticks[i], ticks);
    }
    if (g_otc.target_mode != 0) {
        anim_tick(&g_otc.spell_anim, &g_otc.spell_anim_tick, ticks);
    }
    anim_tick(&g_otc.anim10, &g_otc.anim_ticks[0], ticks);
    anim_tick(&g_otc.anim11, &g_otc.anim_ticks[1], ticks);
}

// Rotates the 8 entries of g_palette from byte first up by one, the last to the first (D-3).
static void palette_rotate(int first)
{
    uint8_t last[3];
    memcpy(last, g_palette + first + RUN_TAIL, sizeof last);
    memmove(g_palette + first + 3, g_palette + first, RUN_TAIL);
    memcpy(g_palette + first, last, sizeof last);
}

// [DR-1.0.1 #305] The fight's tick handler, run where C1's tick service runs handlers, on the main
// thread (TA-1.0.1.10 §7): ticks + 1; on an odd count before it F0h-F7h and F8h-FFh rotate up by
// one and the palette is written; the animations step; with the music on and none playing, song
// 7 becomes 0 and the song restarts; g_timer_ticked 7 (C-2, D-3). Original: OTC
// combat_tick_handler (CODE_04E2:31C1)
void combat_tick_handler(void)
{
    SJ_TRACE_FN();
    uint16_t old = g_otc.ticks;
    g_otc.ticks = (uint16_t)(old + 1);
    if ((old & 1) != 0) {
        palette_rotate(RUN_A);
        palette_rotate(RUN_B);
        video_set_palette(g_palette);
    }
    combat_anims_step();
    if (g_prefs.music != 0 && mel_music_is_playing() == 0) {
        if (g_otc.song == SONG_WRAPS) {
            g_otc.song = 0;
        }
        mel_music_play((int16_t)g_otc.song);
    }
    g_timer_ticked = TIMER_TICKED;
}

// [DR-1.0.1 #305] 1 when a cell of these flags blocks sight: 1 without 10h, 2 without 20h, or 8.
// Original: OTC oml_flags_opaque (CODE_04E2:3284)
int16_t oml_flags_opaque(uint8_t flags)
{
    SJ_TRACE_FN();
    if ((flags & F_BLOCKS) != 0 && (flags & F_SEE_THROUGH) == 0) {
        return 1;
    }
    if ((flags & F_DOOR) != 0 && (flags & F_OPEN) == 0) {
        return 1;
    }
    return (flags & F_STAIRS) != 0 ? 1 : 0;
}

// [DR-1.0.1 #305] The visibility flood (C-2, D-4): a cell inside s's map, not yet visible, not
// opaque and strictly inside the window gets 4, then (x, y + 1), (x, y - 1), (x - 1, y), (x + 1,
// y). Original: OTC combat_vis_flood (CODE_04E2:32BE)
void combat_vis_flood(OtcState *s, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    const OML_LEVEL *map = s->map;
    if (x < 0 || y < 0 || x >= (int16_t)map->h.width || y >= (int16_t)map->h.height) {
        return;
    }
    OML_CELL *c = deck_oml_cell(map, cell_index(map, x, y), "combat_vis_flood");
    uint8_t flags = c->flags;
    if ((flags & F_VISIBLE) == 0 && oml_flags_opaque(flags) == 0 && x < s->vis_x_max &&
        s->vis_x_min < x && y < s->vis_y_max && s->vis_y_min < y) {
        c->flags = (uint8_t)(c->flags | F_VISIBLE);
        combat_vis_flood(s, x, (int16_t)(y + 1));
        combat_vis_flood(s, x, (int16_t)(y - 1));
        combat_vis_flood(s, (int16_t)(x - 1), y);
        combat_vis_flood(s, (int16_t)(x + 1), y);
    }
}

// 80h on cell index of map when it is opaque.
static void wall_mark(const OML_LEVEL *map, int32_t index)
{
    OML_CELL *c = deck_oml_cell(map, index, "combat_vis_walls");
    if (oml_flags_opaque(c->flags) != 0) {
        c->flags = (uint8_t)(c->flags | F_IN_SIGHT);
    }
}

// [DR-1.0.1 #305] Over the 9 x 8 cells from view_cell - 1 - width: 40h gives 80h; a visible cell
// gives 80h to its opaque neighbours +1, -1, +w, -w, -w-1, -w+1, +w+1, +w-1; then every 80h cell
// gets 4 (C-2, D-4). Original: OTC combat_vis_walls (CODE_04E2:33A8)
void combat_vis_walls(OtcState *s)
{
    SJ_TRACE_FN();
    const OML_LEVEL *map = s->map;
    int32_t w = map->h.width;
    int32_t at = (int32_t)s->view_cell - 1 - w;
    for (int row = 0; row < VIS_ROWS; row++) {
        for (int col = 0; col < VIS_COLS; col++) {
            OML_CELL *c = deck_oml_cell(map, at, "combat_vis_walls");
            if ((c->flags & F_ALWAYS) != 0) {
                c->flags = (uint8_t)(c->flags | F_IN_SIGHT);
            }
            if ((c->flags & F_VISIBLE) != 0) {
                wall_mark(map, at + 1);
                wall_mark(map, at - 1);
                wall_mark(map, at + w);
                wall_mark(map, at - w);
                wall_mark(map, at - w - 1);
                wall_mark(map, at - w + 1);
                wall_mark(map, at + w + 1);
                wall_mark(map, at + w - 1);
            }
            at++;
        }
        at += w - VIS_COLS;
    }
    at = (int32_t)s->view_cell - 1 - w;
    for (int row = 0; row < VIS_ROWS; row++) {
        for (int col = 0; col < VIS_COLS; col++) {
            OML_CELL *c = deck_oml_cell(map, at, "combat_vis_walls");
            if ((c->flags & F_IN_SIGHT) != 0) {
                c->flags = (uint8_t)(c->flags | F_VISIBLE);
            }
            at++;
        }
        at += w - VIS_COLS;
    }
}

// [DR-1.0.1 #305] The visible cells (C-2, D-4; otc-fight.md "Visibility"): the window view x - 2
// to + 8, view y - 2 to + 7, exclusive; the centre the active figure's cell, or the target's while
// target_mode; on it 1 and 8 cleared for the pass and 20h set for good on a door (kept: GD-1.0.1
// RL-1); the flood from it, the walls; 1 and 8 put back. Original: OTC combat_vis_update
// (CODE_04E2:369F)
void combat_vis_update(OtcState *s)
{
    SJ_TRACE_FN();
    const OML_LEVEL *map = s->map;
    int16_t vx = view_x_of(map, s->view_cell);
    int16_t vy = view_y_of(map, s->view_cell);
    s->vis_x_max = (int16_t)(vx + 8);
    s->vis_y_max = (int16_t)(vy + 7);
    s->vis_x_min = (int16_t)(vx - 2);
    s->vis_y_min = (int16_t)(vy - 2);
    int16_t cx = s->target_mode == 0 ? s->active_pos->x : s->target_x;
    int16_t cy = s->target_mode == 0 ? s->active_pos->y : s->target_y;
    OML_CELL *c = deck_oml_cell(map, cell_index(map, cx, cy), "combat_vis_update");
    uint8_t flags = c->flags;
    if ((flags & F_BLOCKS) != 0) {
        c->flags = (uint8_t)(c->flags & ~F_BLOCKS);
    }
    if ((flags & F_DOOR) != 0) {
        c->flags = (uint8_t)(c->flags | F_OPEN);
    }
    if ((flags & F_STAIRS) != 0) {
        c->flags = (uint8_t)(c->flags & ~F_STAIRS);
    }
    combat_vis_flood(s, cx, cy);
    combat_vis_walls(s);
    if ((flags & F_BLOCKS) != 0) {
        c->flags = (uint8_t)(c->flags | F_BLOCKS);
    }
    if ((flags & F_STAIRS) != 0) {
        c->flags = (uint8_t)(c->flags | F_STAIRS);
    }
}

// The flags of cell index of map, for map_draw_tiles' neighbour reads.
static uint8_t tile_flags(const OML_LEVEL *map, int32_t index)
{
    return deck_oml_cell(map, index, "map_draw_tiles")->flags;
}

// The tile of a visible cell below 0Ch that is no door, by the join table (cs:3BADh; C-2, D-5):
// r and b the flags of the cells right and below, read before the switch as the original; the
// cells left and above are read where a branch tests them.
static uint16_t tile_join(const OML_LEVEL *map, int32_t at, uint8_t tile, uint8_t r, uint8_t b)
{
    int32_t w = map->h.width;
    uint16_t t = tile;
    bool r_seen = (r & F_VISIBLE) != 0;
    bool b_seen = (b & F_VISIBLE) != 0;
    switch ((uint16_t)(tile - 1)) {
    case 0:
        if (!r_seen) {
            if (!b_seen) {
                t = 0x0A;
            } else if ((tile_flags(map, at - w) & F_VISIBLE) == 0) {
                t = 0x0C;
            } else if (deck_oml_cell(map, at - w, "map_draw_tiles")->tile < TILE_ABOVE_LIMIT) {
                t = 5;
            } else {
                t = 0x0C;
            }
        } else if ((tile_flags(map, at - 1) & F_VISIBLE) == 0 && !b_seen) {
            t = 8;
        } else if (!b_seen) {
            t = 7;
        }
        break;
    case 1:
        if (!b_seen || (tile_flags(map, at - 1) & F_VISIBLE) == 0) {
            t = 8;
        }
        break;
    case 2:
        if (!r_seen) {
            t = 0x0C;
        }
        break;
    case 3:
        if (!b_seen) {
            t = 9;
        }
        break;
    case 4:
        if (!r_seen) {
            if (!b_seen) {
                t = 0x0A;
            } else if ((tile_flags(map, at - w) & F_VISIBLE) == 0) {
                t = 0x0C;
            }
        }
        break;
    case 5:
        if (!r_seen) {
            t = 0x0B;
        }
        break;
    case 6:
        if ((tile_flags(map, at - 1) & F_VISIBLE) == 0) {
            t = 8;
        } else if (!r_seen) {
            t = 0x0A;
        }
        break;
    default:
        break;
    }
    return t;
}

// [DR-1.0.1 #305] Clears 4 and 80h on the 9 x 8 cells from view_cell - width - 1, recomputes the
// visible cells (combat_vis_update on g_otc), then draws the 7 x 6 view: a hidden cell tile 0, a
// door tile + 1 when open, a tile below 0Ch by the join table, at (8 + 24c, 7 + 24r), the erase
// buffer off for each (C-2, D-5). A tile's address is tiles + the 16-bit tile x 249h. Original:
// OTC map_draw_tiles (CODE_04E2:380B)
void map_draw_tiles(OML_LEVEL *map, uint8_t *tiles, int16_t view_cell)
{
    SJ_TRACE_FN();
    int32_t w = map->h.width;
    int32_t at = (int32_t)view_cell - w - 1;
    for (int row = 0; row < VIS_ROWS; row++) {
        for (int col = 0; col < VIS_COLS; col++) {
            OML_CELL *c = deck_oml_cell(map, at, "map_draw_tiles");
            c->flags = (uint8_t)(c->flags & ~F_VISIBLE);
            c->flags = (uint8_t)(c->flags & ~F_IN_SIGHT);
            at++;
        }
        at += w - VIS_COLS;
    }
    combat_vis_update(&g_otc);
    at = view_cell;
    int16_t y = VIEW_Y0;
    for (int row = 0; row < VIEW_ROWS; row++) {
        int16_t x = VIEW_X0;
        for (int col = 0; col < VIEW_COLS; col++) {
            const OML_CELL *c = deck_oml_cell(map, at, "map_draw_tiles");
            uint8_t *image = tiles;
            if ((c->flags & F_VISIBLE) != 0) {
                uint16_t t = c->tile;
                if ((c->flags & F_DOOR) != 0) {
                    if ((c->flags & F_OPEN) != 0) {
                        t++;
                    }
                } else if (c->tile < TILE_JOINS) {
                    uint8_t r = tile_flags(map, at + 1);
                    uint8_t b = tile_flags(map, at + w);
                    t = tile_join(map, at, c->tile, r, b);
                }
                image = tiles + (uint16_t)(t * TILE_BYTES);
            }
            g_drawbuf_erase_enabled = 0;
            msh_draw_nodirty(image, x, y);
            at++;
            x = (int16_t)(x + CELL_PX);
        }
        y = (int16_t)(y + CELL_PX);
        at += w - VIEW_COLS;
    }
}

// The offset of a library's entry: its u32, unused (FFFFFFFFh: the low word past every block)
// proc_fatal(FATAL_PORT, 0, fn) (AD-12 (c)); else the low word, the libraries being under 64 KB
// (CP_305 C-5, D-5).
static uint16_t lib_slot(const uint8_t *lib, uint8_t entry, const char *fn)
{
    uint32_t slot = le32(lib + (size_t)entry * 4);
    if (slot == SLOT_UNUSED) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
    return (uint16_t)slot;
}

// [DR-1.0.1 #305] Every dressing on a visible cell that is not opaque, or whose right and lower
// neighbours are visible, drawn clipped to the view at ((x - vx) x 24 + dx + 8, (y - vy) x 24 + dy
// + 7), the erase buffer off; always (GD-1.0.1 RL-10: no DOS-version test) (C-2, D-5). Original:
// OTC map_draw_dressings (CODE_04E2:3BBB)
void map_draw_dressings(OML_LEVEL *map, uint8_t *dress, int16_t view_cell)
{
    SJ_TRACE_FN();
    int16_t vx = view_x_of(map, view_cell);
    int16_t vy = view_y_of(map, view_cell);
    int32_t w = map->h.width;
    for (int16_t i = 0; i < (int16_t)map->h.dressing_count; i++) {
        const OML_DRESSING *d = &map->dressings[i];
        int32_t at = cell_index(map, d->x, d->y);
        const OML_CELL *c = deck_oml_cell(map, at, "map_draw_dressings");
        if ((c->flags & F_VISIBLE) == 0) {
            continue;
        }
        if (oml_flags_opaque(c->flags) != 0 &&
            ((deck_oml_cell(map, at + 1, "map_draw_dressings")->flags & F_VISIBLE) == 0 ||
             (deck_oml_cell(map, at + w, "map_draw_dressings")->flags & F_VISIBLE) == 0)) {
            continue;
        }
        int16_t px = (int16_t)((d->x - vx) * CELL_PX + d->dx + VIEW_X0);
        int16_t py = (int16_t)((d->y - vy) * CELL_PX + d->dy + VIEW_Y0);
        uint16_t off = lib_slot(dress, d->entry, "map_draw_dressings");
        g_drawbuf_erase_enabled = 0;
        (void)msh_draw_clip_rect_nodirty(dress + off, px, py, &g_otc.view_rect);
    }
}

// The frame of a SPELLANM block (frame 0's size word first, each frame that size + 2 apart) at
// the 16-bit offset, and its centring in a cell, (24 - w) / 2 and (24 - h) / 2 with C's
// truncation as the original's idiv (D-7).
static uint8_t *spellanm_frame(uint8_t *block, int8_t frame, int16_t *cx, int16_t *cy)
{
    uint16_t step = (uint16_t)(le16(block) + 2);
    uint8_t *image = block + (uint16_t)(step * frame + 2);
    *cx = (int16_t)((int16_t)(CELL_PX - (int16_t)le16(image + MSH_W)) / 2);
    *cy = (int16_t)((int16_t)(CELL_PX - (int16_t)le16(image + MSH_H)) / 2);
    return image;
}

// [DR-1.0.1 #305] The animated dressings on visible cells: the TNM entry walked to the frame (its
// count word, then each frame's size word + 2), clipped, the erase buffer off; an unused slot or a
// frame at or past the entry's count is proc_fatal(FATAL_PORT, 0, "map_draw_danims") (AD-12
// (c)), a negative frame drawing frame 0 as the original. Then the clouds (39h, 3Ah): anim10's
// frame of SPELLANM entry 10 centred in the cell, clipped, on every level and hidden cell and
// without an erase write (GD-1.0.1 RL-1: otc-fight.md "Quirks (part 2)") (C-2, D-5). Original:
// OTC map_draw_danims (CODE_04E2:3D58)
void map_draw_danims(OML_LEVEL *map, uint8_t *tnm, int16_t view_cell)
{
    SJ_TRACE_FN();
    int16_t vx = view_x_of(map, view_cell);
    int16_t vy = view_y_of(map, view_cell);
    for (int16_t i = 0; i < (int16_t)map->h.danim_count; i++) {
        const OML_DANIM *d = &map->danims[i];
        const OML_CELL *c = deck_oml_cell(map, cell_index(map, d->x, d->y), "map_draw_danims");
        if ((c->flags & F_VISIBLE) == 0) {
            continue;
        }
        int16_t px = (int16_t)((d->x - vx) * CELL_PX + d->dx);
        int16_t py = (int16_t)((d->y - vy) * CELL_PX + d->dy);
        uint16_t off = lib_slot(tnm, d->entry, "map_draw_danims");
        if ((int32_t)d->frame >= (int32_t)le16(tnm + off)) {
            proc_fatal(FATAL_PORT, 0, "map_draw_danims");
        }
        off = (uint16_t)(off + 2);
        for (int16_t k = 0; k < d->frame; k++) {
            off = (uint16_t)(off + le16(tnm + off) + 2);
        }
        off = (uint16_t)(off + 2);
        g_drawbuf_erase_enabled = 0;
        (void)msh_draw_clip_rect_nodirty(tnm + off, (int16_t)(px + VIEW_X0),
                                         (int16_t)(py + VIEW_Y0), &g_otc.view_rect);
    }
    for (int16_t i = 0; i < g_otc.effect_count; i++) {
        const COMBAT_EFFECT *e = &g_otc.effects[i];
        if (e->kind != KIND_GAS && e->kind != KIND_CLOUD) {
            continue;
        }
        int16_t cx = 0;
        int16_t cy = 0;
        uint8_t *image = spellanm_frame(g_otc.spellanm10, g_otc.anim10.frame, &cx, &cy);
        int16_t px = (int16_t)((e->x - vx) * CELL_PX);
        int16_t py = (int16_t)((e->y - vy) * CELL_PX);
        (void)msh_draw_clip_rect_nodirty(image, (int16_t)(px + cx + VIEW_X0),
                                         (int16_t)(py + cy + VIEW_Y0), &g_otc.view_rect);
    }
}

// [DR-1.0.1 #305] Unless the active figure (the order's entry at order_pos) has able 0, a frame
// round its 24 x width by 24 x height pixels in F0h for the player's combatant, F8h for the
// computer's (C-2). Original: OTC figure_draw_active_frame (CODE_04E2:3FBE)
void figure_draw_active_frame(void)
{
    SJ_TRACE_FN();
    if (g_otc.figures[g_otc.init_order[g_otc.order_pos].figure].able == 0) {
        return;
    }
    const OML_LEVEL *map = g_otc.map;
    const FIGURE_POS *p = g_otc.active_pos;
    int16_t x1 = (int16_t)((p->x - view_x_of(map, g_otc.view_cell)) * CELL_PX + VIEW_X0);
    int16_t y1 = (int16_t)((p->y - view_y_of(map, g_otc.view_cell)) * CELL_PX + VIEW_Y0);
    int16_t x2 = (int16_t)(x1 + p->width * CELL_PX);
    int16_t y2 = (int16_t)(y1 + p->height * CELL_PX);
    gfx_set_color(g_otc.active->ai == 0 ? COLOR_PLAYER : COLOR_COMPUTER);
    gfx_hline(x1, x2, y1);
    gfx_hline(x1, x2, y2);
    gfx_line(x1, y1, x1, y2);
    gfx_line(x2, y1, x2, y2);
}

// [DR-1.0.1 #305] With the fire shield (flags bit 1), anim11's frame of SPELLANM entry 11 centred
// in each of the figure's cells from (x + 8, y + 7), clipped, the erase buffer off for each
// (disassembly 18f25). Original: OTC figure_draw_overlay (CODE_04E2:40E5)
void figure_draw_overlay(FIGURE *fig, int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    if ((fig->flags & 2) == 0) {
        return;
    }
    int16_t cx = 0;
    int16_t cy = 0;
    uint8_t *image = spellanm_frame(g_otc.spellanm11, g_otc.anim11.frame, &cx, &cy);
    for (int16_t r = 0; r < fig->pos.height; r++) {
        for (int16_t c = 0; c < fig->pos.width; c++) {
            g_drawbuf_erase_enabled = 0;
            (void)msh_draw_clip_rect_nodirty(image, (int16_t)(x + cx + VIEW_X0),
                                             (int16_t)(y + cy + VIEW_Y0), &g_otc.view_rect);
            x = (int16_t)(x + CELL_PX);
        }
        x = (int16_t)(x - fig->pos.width * CELL_PX);
        y = (int16_t)(y + CELL_PX);
    }
}

// [DR-1.0.1 #305] Over the 576 pixels of two 24 x 24 images after their 9-byte headers: where the
// mask's pixel is 0 the shape's becomes the shape's first (its key). Original: OTC
// icon_mask_with_tile (CODE_04E2:41D1)
void icon_mask_with_tile(uint8_t *shape, uint8_t *mask)
{
    SJ_TRACE_FN();
    uint8_t key = shape[MSH_PIXELS];
    for (int i = 0; i < ICON_PIXELS; i++) {
        if (mask[MSH_PIXELS + i] == 0) {
            shape[MSH_PIXELS + i] = key;
        }
    }
}

// The frame pos->facing of the icon block's entry at byte entry (its u32's low word + 4 + facing x
// (w x h + 9), in 16 bits) copied, 249h bytes, into mask_shape, and masked on a door cell with
// tile + 2 of the tile library, on a non-stairs cell with 20h with tile + 1, the cell and the
// library read from g_otc as the original (C-2, D-6).
static void icon_frame_masked(const uint8_t *icons, uint16_t entry, const FIGURE_POS *pos,
                              const char *fn)
{
    uint16_t base = le16(icons + entry);
    uint16_t off = (uint16_t)(base + 4);
    if (pos->facing != 0) {
        uint16_t size = (uint16_t)((uint32_t)le16(icons + base + 8) * le16(icons + base + 10) + 9);
        off = (uint16_t)(off + (uint16_t)(size * pos->facing));
    }
    uint8_t *shape = g_otc.mask_shape;
    memcpy(shape, icons + off, TILE_BYTES);
    const OML_LEVEL *map = g_otc.map;
    const OML_CELL *c = deck_oml_cell(map, cell_index(map, pos->x, pos->y), fn);
    uint8_t *tile_lib = g_otc.tile_lib;
    if ((c->flags & F_DOOR) != 0) {
        icon_mask_with_tile(shape, tile_lib + (uint16_t)((c->tile + 2) * TILE_BYTES));
    } else if ((c->flags & F_STAIRS) == 0 && (c->flags & F_OPEN) != 0) {
        icon_mask_with_tile(shape, tile_lib + (uint16_t)((c->tile + 1) * TILE_BYTES));
    }
}

// Whether pos stands on the shown level and deck on a visible cell (through g_otc.map).
static bool pos_shown(const FIGURE_POS *pos, const char *fn)
{
    if (pos->level != g_otc.level || pos->deck != g_otc.deck) {
        return false;
    }
    const OML_LEVEL *map = g_otc.map;
    return (deck_oml_cell(map, cell_index(map, pos->x, pos->y), fn)->flags & F_VISIBLE) != 0;
}

// [DR-1.0.1 #305] The dead (dead 1) or the living (dead 0) figures on the shown deck and level on
// a visible cell, the invisible ones only with all: a dead one only for our officers (side 0, first
// below officer_count), slot 0, or 1 when unconscious; a living one its overlay, then its icon. The
// frame copied and masked, drawn clipped at (X + 8, Y + 7), the erase buffer off; drawn whole
// with more than one living member, the count in colour 7 at its bottom left (disassembly 19067;
// C-2, D-6). Original: OTC figures_draw_pass (CODE_04E2:4227)
void figures_draw_pass(uint8_t *icons, int16_t all, int16_t dead, int16_t view_x, int16_t view_y)
{
    SJ_TRACE_FN();
    for (int16_t i = 0; i < g_otc.figure_count; i++) {
        FIGURE *f = &g_otc.figures[i];
        if (all == 0 && (f->flags & 1) != 0) {
            continue;
        }
        if (!((f->alive != 0 && dead == 0) || (f->alive == 0 && dead == 1))) {
            continue;
        }
        if (!pos_shown(&f->pos, "figures_draw_pass")) {
            continue;
        }
        int16_t px = (int16_t)((f->pos.x - view_x) * CELL_PX);
        int16_t py = (int16_t)((f->pos.y - view_y) * CELL_PX);
        uint16_t entry = 0;
        if (f->alive == 0) {
            if (f->side != 0 || g_otc.officer_count <= (int16_t)f->first) {
                continue;
            }
            entry = f->unconscious == 0 ? 0 : 4;
        } else {
            figure_draw_overlay(f, px, py);
            entry = (uint16_t)(f->pos.icon * 4);
        }
        icon_frame_masked(icons, entry, &f->pos, "figures_draw_pass");
        g_drawbuf_erase_enabled = 0;
        px = (int16_t)(px + VIEW_X0);
        py = (int16_t)(py + VIEW_Y0);
        int16_t drawn = msh_draw_clip_rect_nodirty(g_otc.mask_shape, px, py, &g_otc.view_rect);
        if (drawn == 2 && f->alive > 1) {
            text_move_to(px, (int16_t)(py + f->pos.height * CELL_PX - 6));
            gfx_set_color(COLOR_COUNT);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_combat_d_fmt, (int)f->alive);
            text_draw(g_sprintf_buf);
        }
    }
}

// [DR-1.0.1 #305] Every figure over the view, the dead first, then the living; the invisible too
// when the active combatant has condition 36h. Original: OTC figures_draw (CODE_04E2:4595)
void figures_draw(uint8_t *icons, int16_t view_cell)
{
    SJ_TRACE_FN();
    int16_t vx = view_x_of(g_otc.map, view_cell);
    int16_t vy = view_y_of(g_otc.map, view_cell);
    int16_t all = char_has_condition(g_otc.active, COND_SEE_INVISIBLE);
    figures_draw_pass(icons, all, 1, vx, vy);
    figures_draw_pass(icons, all, 0, vx, vy);
}

// [DR-1.0.1 #305] The walk's one figure as figures_draw_pass draws a living one, without the
// overlay and the count, when it stands on the shown level and deck on a visible cell (disassembly
// 1944c-195ea). Original: OTC walker_draw (CODE_04E2:460C)
void walker_draw(uint8_t *icons, int16_t view_cell)
{
    SJ_TRACE_FN();
    int16_t vx = view_x_of(g_otc.map, view_cell);
    int16_t vy = view_y_of(g_otc.map, view_cell);
    const FIGURE_POS *p = &g_otc.walker;
    if (!pos_shown(p, "walker_draw")) {
        return;
    }
    int16_t px = (int16_t)((p->x - vx) * CELL_PX);
    int16_t py = (int16_t)((p->y - vy) * CELL_PX);
    icon_frame_masked(icons, (uint16_t)(p->icon * 4), p, "walker_draw");
    g_drawbuf_erase_enabled = 0;
    (void)msh_draw_clip_rect_nodirty(g_otc.mask_shape, (int16_t)(px + VIEW_X0),
                                     (int16_t)(py + VIEW_Y0), &g_otc.view_rect);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
