// [DR-1.0.1 #40] engine/draw's screen and draw buffers (TA-1.0.1.1 §4.5 Draw buffers, row V2,
// AD-6, AD-18; coding plan CP_40 D-4): g_screen, A000:0000's counterpart, and SJ_decomp
// src/common/drawbuf.c with the retrace as tick_wait_retrace, the copy to the screen as the
// original's linear gfx_blit followed by host_present, without the overlap split and the empty
// subtraction (AD-6), allocations through draw_alloc, and AD-18's guards: no current buffer or no
// target bitmap, NULL and g_screen_drawbuf freed, a failed create, empty or off-screen copies, a
// buffer with no update rectangle, a full update list.
// [DR-1.0.1 #201] TA-1.0.1.1 §4.7, §4.9 as amended 2026-11-28 (coding plan CP_201 D-3, D-5): the
// present's rect rows (SJPORT_TRACE) and its n retraces (SJPORT_REPLAY).
#include "engine/draw/draw.h"
#include "draw_internal.h"

#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The screen's size, the pending flag (drawbuf.c: '\a'), clip_rect's "visible".
enum {
    DRAWBUF_SCREEN_W = 320,
    DRAWBUF_SCREEN_H = 200, /* [DR-1.0.1 #201] the rect rows' cut */
    DRAWBUF_SCREEN_BYTES = 64000,
    DRAWBUF_PENDING = 7,
    DRAWBUF_VISIBLE = 7,
};

uint8_t g_screen[DRAWBUF_SCREEN_BYTES];
DRAWBUF g_screen_drawbuf;
DRAWBUF *g_drawbuf_current = &g_screen_drawbuf;
uint16_t g_drawbuf_erase_enabled = 7;
uint8_t *g_gfx_target_bits;
int16_t g_gfx_target_max_y, g_gfx_target_max_x, g_gfx_target_origin_y, g_gfx_target_origin_x,
    g_gfx_target_stride, g_gfx_target_rows;

// AD-18 (a): what the functions that work on the current buffer and the target need.
static bool drawbuf_ready(void) { return g_drawbuf_current != NULL && g_gfx_target_bits != NULL; }

// The drawing target from a buffer, as drawbuf_create and drawbuf_select set it.
static void drawbuf_set_target(const DRAWBUF *db)
{
    g_gfx_target_bits = db->bits;
    g_gfx_target_stride = (int16_t)(db->width + db->margin.x * 2);
    g_gfx_target_rows = (int16_t)(db->height + db->margin.y * 2);
    g_gfx_target_origin_x = db->margin.x;
    g_gfx_target_origin_y = db->margin.y;
    g_gfx_target_max_x = (int16_t)(db->width - 1);
    g_gfx_target_max_y = (int16_t)(db->height - 1);
}

// AD-18 (b): no target.
static void drawbuf_clear_target(void)
{
    g_gfx_target_bits = NULL;
    g_gfx_target_max_y = 0;
    g_gfx_target_max_x = 0;
    g_gfx_target_origin_y = 0;
    g_gfx_target_origin_x = 0;
    g_gfx_target_stride = 0;
    g_gfx_target_rows = 0;
}

// [DR-1.0.1 #71] TA-1.0.1.3 AD-6 (CP_71 D-9): what drawbuf_create allocates in place of a bare
// DRAWBUF, so the erase stack's capacity stays out of C1's public struct: the records and bytes it
// received, each 0 when not above 0. db comes first, so a DRAWBUF * is this block.
typedef struct DrawbufBlock {
    DRAWBUF db;
    int16_t erase_records;
    uint32_t erase_bytes;
} DrawbufBlock;

// A list's byte size: count records of size bytes, 0 for a count of 0 or less (draw_alloc then
// gives 1 byte).
static size_t drawbuf_list_size(int32_t count, size_t size)
{
    return count > 0 ? (size_t)count * size : 0;
}

// [DR-1.0.1 #71] D-4: the blocks in the original's order (the struct, the bitmap of
// video_bitmap_size(w + 2·mx, h + 2·my), the update list, then with erase_size != 0 the erase
// records and the erase buffer); a failure frees what was had and returns NULL with the current
// buffer, the target and the list unchanged (AD-18 (c)). On success: the fields, appended after the
// list's last buffer, current, the target, the whole drawable area marked. Original: SJ
// drawbuf_create (CODE_0816:000B).
DRAWBUF *drawbuf_create(int16_t width, int16_t height, int16_t unused, int16_t n_update,
                        int32_t erase_size, int16_t n_erase, const POINT *pos, const POINT *margin)
{
    (void)unused;
    DrawbufBlock *block = draw_alloc(sizeof *block);
    if (block == NULL) {
        return NULL;
    }
    DRAWBUF *db = &block->db;
    uint32_t bitmap =
        video_bitmap_size((uint16_t)(width + margin->x * 2), (uint16_t)(height + margin->y * 2));
    db->bits = draw_alloc(bitmap);
    if (db->bits != NULL) {
        db->update = draw_alloc(drawbuf_list_size(n_update, sizeof(DRAWBUF_UPDATE)));
    }
    bool ok = db->bits != NULL && db->update != NULL;
    if (ok && erase_size != 0) {
        db->erase = draw_alloc(drawbuf_list_size(n_erase, sizeof(DRAWBUF_ERASE)));
        if (db->erase != NULL) {
            db->erase_buf = draw_alloc(erase_size > 0 ? (size_t)erase_size : 0);
        }
        ok = db->erase != NULL && db->erase_buf != NULL;
    }
    if (!ok) {
        draw_free_block(db->erase);
        draw_free_block(db->update);
        draw_free_block(db->bits);
        draw_free_block(db);
        return NULL;
    }
    block->erase_records = n_erase > 0 ? n_erase : 0;
    block->erase_bytes = erase_size > 0 ? (uint32_t)erase_size : 0;
    db->erase_top = db->erase_buf;
    db->n_update = n_update;
    db->n_erase = 0;
    db->pos = *pos;
    db->margin = *margin;
    db->width = width;
    db->height = height;
    DRAWBUF *last = &g_screen_drawbuf;
    while (last->next != NULL) {
        last = last->next;
    }
    db->prev = last;
    db->next = NULL;
    last->next = db;
    g_drawbuf_current = db;
    drawbuf_set_target(db);
    RECT all = {0, 0, g_gfx_target_max_x, g_gfx_target_max_y};
    drawbuf_mark_dirty(&all);
    return db;
}

// D-4: AD-18 (b): NULL and the screen's own buffer do nothing; freeing the target's bitmap clears
// the target. Unlinked, then the erase blocks, the update list, the bitmap and the struct; the
// current pointer NULL when it was db. Original: SJ drawbuf_free (CODE_0816:03CA).
void drawbuf_free(DRAWBUF *db)
{
    if (db == NULL || db == &g_screen_drawbuf) {
        return;
    }
    if (db == g_drawbuf_current) {
        g_drawbuf_current = NULL;
    }
    if (db->next != NULL) {
        db->next->prev = db->prev;
    }
    if (db->prev != NULL) {
        db->prev->next = db->next;
    }
    if (db->bits != NULL && db->bits == g_gfx_target_bits) {
        drawbuf_clear_target();
    }
    if (db->erase_buf != NULL) {
        draw_free_block(db->erase_buf);
        draw_free_block(db->erase);
    }
    draw_free_block(db->update);
    draw_free_block(db->bits);
    draw_free_block(db);
}

// D-4: NULL keeps the current buffer and the target. Original: SJ drawbuf_select (CODE_0816:04C5).
void drawbuf_select(DRAWBUF *db)
{
    if (db != NULL) {
        drawbuf_set_target(db);
        g_drawbuf_current = db;
    }
}

// D-4: exact. Original: SJ drawbuf_clip_rect (CODE_0816:1565).
int16_t drawbuf_clip_rect(RECT *r)
{
    if (r->x2 >= 0 && r->x1 <= g_gfx_target_max_x && r->y2 >= 0 && r->y1 <= g_gfx_target_max_y) {
        if (r->x1 < 0) {
            r->x1 = 0;
        }
        if (r->y1 < 0) {
            r->y1 = 0;
        }
        if (r->x2 > g_gfx_target_max_x) {
            r->x2 = g_gfx_target_max_x;
        }
        if (r->y2 > g_gfx_target_max_y) {
            r->y2 = g_gfx_target_max_y;
        }
        return DRAWBUF_VISIBLE;
    }
    return 0;
}

// D-4: the first free record takes the rectangle, flag 7. Returns false when every record is
// pending (the original then wrote past the list). Original: SJ drawbuf_rect_list_add
// (CODE_0816:092D).
static bool drawbuf_rect_list_add(DRAWBUF_UPDATE *list, const RECT *rect, int16_t capacity)
{
    for (int i = 0; i < capacity; i++) {
        if (list[i].flag == 0) {
            list[i].r = *rect;
            list[i].flag = DRAWBUF_PENDING;
            return true;
        }
    }
    return false;
}

// D-4: a local copy clipped, nothing left → nothing; moved by the margins into the first free
// record; with every record pending, AD-18's merge: all freed, record 0 the whole drawable area.
// AD-18 (a), (f): no current buffer, no target bitmap or no update record → nothing. Original: SJ
// drawbuf_mark_dirty (CODE_0816:089A).
void drawbuf_mark_dirty(const RECT *r)
{
    if (!drawbuf_ready() || g_drawbuf_current->n_update <= 0 || g_drawbuf_current->update == NULL) {
        return;
    }
    RECT c = *r;
    if (drawbuf_clip_rect(&c) == 0) {
        return;
    }
    c.x1 = (int16_t)(c.x1 + g_gfx_target_origin_x);
    c.y1 = (int16_t)(c.y1 + g_gfx_target_origin_y);
    c.x2 = (int16_t)(c.x2 + g_gfx_target_origin_x);
    c.y2 = (int16_t)(c.y2 + g_gfx_target_origin_y);
    DRAWBUF_UPDATE *list = g_drawbuf_current->update;
    int16_t n = g_drawbuf_current->n_update;
    if (drawbuf_rect_list_add(list, &c, n)) {
        return;
    }
    for (int i = 0; i < n; i++) {
        list[i].flag = 0;
    }
    RECT all = {g_gfx_target_origin_x, g_gfx_target_origin_y,
                (int16_t)(g_gfx_target_max_x + g_gfx_target_origin_x),
                (int16_t)(g_gfx_target_max_y + g_gfx_target_origin_y)};
    drawbuf_rect_list_add(list, &all, n);
}

// The original's gfx_blit of one update rectangle from the target to A000h: each byte at the
// linear offset (y1 + pos.y - origin.y + row)·320 + x1 + pos.x - origin.x + column (TA-1.0.1.1
// §4.5, amended by CP_40 S0); AD-18 (d): nothing for a width or height of 0 or less, bytes outside
// g_screen dropped.
static void drawbuf_blit_rect(const RECT *r, const DRAWBUF *db)
{
    int32_t w = (int32_t)r->x2 - r->x1 + 1;
    int32_t h = (int32_t)r->y2 - r->y1 + 1;
    if (w <= 0 || h <= 0) {
        return;
    }
    int32_t dx = (int32_t)r->x1 + db->pos.x - g_gfx_target_origin_x;
    int32_t dy = (int32_t)r->y1 + db->pos.y - g_gfx_target_origin_y;
#ifdef SJPORT_TRACE
    // [DR-1.0.1 #201] D-3: the copied rectangle cut to the screen's columns 0-319 and rows 0-199;
    // nothing left, no row. AD-18 (d)'s linear wrap past an edge is not described (R-2).
    int32_t x0 = dx > 0 ? dx : 0;
    int32_t y0 = dy > 0 ? dy : 0;
    int32_t x1 = dx + w < DRAWBUF_SCREEN_W ? dx + w : DRAWBUF_SCREEN_W;
    int32_t y1 = dy + h < DRAWBUF_SCREEN_H ? dy + h : DRAWBUF_SCREEN_H;
    if (x0 < x1 && y0 < y1) {
        trace_present((int16_t)x0, (int16_t)y0, (int16_t)(x1 - x0), (int16_t)(y1 - y0));
    }
#endif
    for (int32_t j = 0; j < h; j++) {
        const uint8_t *src = g_gfx_target_bits + ((int32_t)r->y1 + j) * g_gfx_target_stride + r->x1;
        int32_t dst = (dy + j) * DRAWBUF_SCREEN_W + dx;
        for (int32_t i = 0; i < w; i++) {
            if (dst + i >= 0 && dst + i < DRAWBUF_SCREEN_BYTES) {
                g_screen[dst + i] = src[i];
            }
        }
    }
}

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] D-5: the retraces each present waits for (frames <n>); kept by every reset.
static uint8_t drawbuf_present_retraces = 1;

void drawbuf_set_present_retraces(uint8_t n) { drawbuf_present_retraces = n != 0 ? n : 1; }
#endif

// D-4: the retrace, then each pending record in order copied and freed, then g_screen presented;
// with no current buffer or no target, the wait and the present only (AD-18 (a)). Original: SJ
// drawbuf_present (CODE_0816:0545). [DR-1.0.1 #201] D-5: in a replay build, n retraces, each
// waiting for the boundary after now, so n calls pass n boundaries.
void drawbuf_present(void)
{
#ifdef SJPORT_REPLAY
    for (int i = 0; i < drawbuf_present_retraces; i++) {
        tick_wait_retrace();
    }
#else
    tick_wait_retrace();
#endif
    if (drawbuf_ready() && g_drawbuf_current->update != NULL) {
        DRAWBUF_UPDATE *list = g_drawbuf_current->update;
        for (int i = 0; i < g_drawbuf_current->n_update; i++) {
            if (list[i].flag != 0) {
                drawbuf_blit_rect(&list[i].r, g_drawbuf_current);
                list[i].flag = 0;
            }
        }
    }
    host_present(g_screen);
}

// D-4: every record freed, the whole drawable area marked, presented. Original: SJ
// drawbuf_present_full (CODE_0816:14B7).
void drawbuf_present_full(void)
{
    if (g_drawbuf_current != NULL && g_drawbuf_current->update != NULL) {
        for (int i = 0; i < g_drawbuf_current->n_update; i++) {
            g_drawbuf_current->update[i].flag = 0;
        }
    }
    RECT all = {0, 0, g_gfx_target_max_x, g_gfx_target_max_y};
    drawbuf_mark_dirty(&all);
    drawbuf_present();
}

// [DR-1.0.1 #71] AD-6's test: a rectangle of size bytes fits db's stack. The screen's own buffer
// was not made by drawbuf_create, so it has no block to read.
static bool drawbuf_erase_fits(const DRAWBUF *db, uint32_t size)
{
    if (db == &g_screen_drawbuf) {
        return false;
    }
    const DrawbufBlock *block = (const DrawbufBlock *)db;
    return db->n_erase < block->erase_records &&
           (uint32_t)(db->erase_top - db->erase_buf) + size <= block->erase_bytes;
}

// D-4, as the exported C: no erase buffer → nothing at all; saving off → the mark only; else the
// rectangle clipped, a record {rectangle + origin, the stack's top}, the pixels copied there at
// stride w, the top raised by w·h, r marked. AD-18 (d): an inverted rectangle keeps no record and
// is still marked; the original kept a zero-size record for a width of 0, for which gfx_blit copies
// nothing, and overran the erase buffer for a height of 0, which gfx_blit reads as 65,536 rows, or
// for a negative size (SJ_decomp docs/asm/CODE_0689.md): for a width of 0 only n_erase differs.
// [DR-1.0.1 #71] TA-1.0.1.3 AD-6: a rectangle past the records or the bytes is marked and keeps no
// record; a later one that fits is kept. Original: SJ drawbuf_erase_save (CODE_0816:073E).
void drawbuf_erase_save(const RECT *r)
{
    if (!drawbuf_ready() || g_drawbuf_current->erase_buf == NULL) {
        return;
    }
    if (g_drawbuf_erase_enabled == 0) {
        drawbuf_mark_dirty(r);
        return;
    }
    RECT c = *r;
    if (drawbuf_clip_rect(&c) == 0) {
        return;
    }
    if (c.x2 < c.x1 || c.y2 < c.y1) {
        drawbuf_mark_dirty(r);
        return;
    }
    uint16_t w = (uint16_t)(c.x2 - c.x1 + 1);
    uint16_t h = (uint16_t)(c.y2 - c.y1 + 1);
    uint32_t size = video_bitmap_size(w, h);
    if (!drawbuf_erase_fits(g_drawbuf_current, size)) {
        drawbuf_mark_dirty(r);
        return;
    }
    c.x1 = (int16_t)(c.x1 + g_gfx_target_origin_x);
    c.y1 = (int16_t)(c.y1 + g_gfx_target_origin_y);
    c.x2 = (int16_t)(c.x2 + g_gfx_target_origin_x);
    c.y2 = (int16_t)(c.y2 + g_gfx_target_origin_y);
    DRAWBUF *db = g_drawbuf_current;
    DRAWBUF_ERASE *rec = &db->erase[db->n_erase];
    rec->r = c;
    rec->pixels = db->erase_top;
    for (int32_t j = 0; j < h; j++) {
        memcpy(db->erase_top + j * w,
               g_gfx_target_bits + ((int32_t)c.y1 + j) * g_gfx_target_stride + c.x1, w);
    }
    db->erase_top += size;
    db->n_erase++;
    drawbuf_mark_dirty(r);
}

// D-4: newest first, each rectangle marked (less the origin) and its pixels copied back; then the
// stack emptied. Nothing without an erase buffer. Original: SJ drawbuf_erase_restore
// (CODE_0816:0622).
void drawbuf_erase_restore(void)
{
    if (!drawbuf_ready() || g_drawbuf_current->erase_buf == NULL) {
        return;
    }
    DRAWBUF *db = g_drawbuf_current;
    for (int i = db->n_erase - 1; i >= 0; i--) {
        RECT c = db->erase[i].r;
        RECT mark = {
            (int16_t)(c.x1 - g_gfx_target_origin_x), (int16_t)(c.y1 - g_gfx_target_origin_y),
            (int16_t)(c.x2 - g_gfx_target_origin_x), (int16_t)(c.y2 - g_gfx_target_origin_y)};
        drawbuf_mark_dirty(&mark);
        int32_t w = (int32_t)c.x2 - c.x1 + 1;
        int32_t h = (int32_t)c.y2 - c.y1 + 1;
        for (int32_t j = 0; j < h; j++) {
            memcpy(g_gfx_target_bits + ((int32_t)c.y1 + j) * g_gfx_target_stride + c.x1,
                   db->erase[i].pixels + j * w, (size_t)w);
        }
    }
    db->erase_top = db->erase_buf;
    db->n_erase = 0;
}

// D-6: every buffer linked after g_screen_drawbuf freed; g_screen_drawbuf zero, current
// &g_screen_drawbuf, save-under 7, no target. g_screen stays.
void draw_drawbuf_reset(void)
{
    while (g_screen_drawbuf.next != NULL) {
        drawbuf_free(g_screen_drawbuf.next);
    }
    memset(&g_screen_drawbuf, 0, sizeof g_screen_drawbuf);
    g_drawbuf_current = &g_screen_drawbuf;
    g_drawbuf_erase_enabled = 7;
    drawbuf_clear_target();
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
