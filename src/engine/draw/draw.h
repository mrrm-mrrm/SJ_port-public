// [DR-1.0.1 #27] [DR-1.0.1 #40] [DR-1.0.1 #68] [DR-1.0.1 #69] [DR-1.0.1 #71] Public header of
// module engine/draw: the video module with its fades, the draw buffers with the screen g_screen,
// the software cursor (TA-1.0.1 §3; TA-1.0.1.1 §4.5, AD-1, AD-5, AD-6, AD-18), from #68 the drawing
// primitives, layers, line clippers and the screen-update pair, from #69 the scalers, from #71 the
// MSH images and the decompression buffer (TA-1.0.1.3 §4.2, §4.3). Game code includes it, so it
// needs
// nothing but <stdint.h>; tests and the probe also see engine/draw/draw_test.h. The original's
// names and 16-bit widths (TA-1.0.1 AD-7), host pointers in place of far ones.
#ifndef SJ_ENGINE_DRAW_DRAW_H
#define SJ_ENGINE_DRAW_DRAW_H

#include <stdint.h>

// [DR-1.0.1 #40] A rectangle, inclusive (x1, y1)-(x2, y2); callers give drawable coordinates and
// the draw-buffer functions add the margins (SJ_decomp docs/platform/video.md "Data").
typedef struct RECT {
    int16_t x1, y1, x2, y2;
} RECT;
_Static_assert(sizeof(RECT) == 8, "TA-1.0.1.1 §4.5: RECT is four 16-bit words");

// [DR-1.0.1 #40] A point or a size.
typedef struct POINT {
    int16_t x, y;
} POINT;

// [DR-1.0.1 #40] An update rectangle in bitmap coordinates: flag 0 free, 7 pending.
typedef struct DRAWBUF_UPDATE {
    uint8_t flag;
    RECT r;
} DRAWBUF_UPDATE;

// [DR-1.0.1 #40] A save-under record: the rectangle in bitmap coordinates and its saved pixels in
// the erase buffer.
typedef struct DRAWBUF_ERASE {
    RECT r;
    uint8_t *pixels;
} DRAWBUF_ERASE;

// [DR-1.0.1 #40] A draw buffer (SJ_decomp docs/platform/video.md "The draw buffer"): the guard
// band, the screen position and size of the drawable area, the update rectangles and their count,
// the erase buffer (base and top) with its records and their number in use, the bitmap
// (width + 2·margin.x) × (height + 2·margin.y), the list links. The original's +24h list and
// +2Ah-+33h are dropped (AD-6).
typedef struct DRAWBUF {
    POINT margin, pos;
    int16_t width, height;
    DRAWBUF_UPDATE *update;
    int16_t n_update;
    uint8_t *erase_buf, *erase_top;
    DRAWBUF_ERASE *erase;
    int16_t n_erase;
    uint8_t *bits;
    struct DRAWBUF *next, *prev;
} DRAWBUF;

// [DR-1.0.1 #40] A000:0000's counterpart, the 320 × 200 indices that drawbuf_present copies to and
// presents; it and the DAC live for the process (TA-1.0.1.1 §3).
extern uint8_t g_screen[64000];

// [DR-1.0.1 #40] The DAC's shadow: 256 RGB triplets of 6-bit components.
extern uint8_t g_palette[768];

// [DR-1.0.1 #40] The video variables video_init sets (320, 200, 320; mode 3, index 6), and the
// DAC parameter lib_init sets to 3 (read by nothing in C1).
extern int16_t g_screen_width, g_screen_height, g_screen_stride;
extern int16_t g_video_mode, g_video_mode_index, g_video_dac_param;

// [DR-1.0.1 #40] The screen's own draw buffer (head of the list; bitmap g_screen after video_init)
// and the current one (NULL after drawbuf_free of it).
extern DRAWBUF g_screen_drawbuf, *g_drawbuf_current;

// [DR-1.0.1 #40] Save-under on (nonzero, initially 7) or off.
extern uint16_t g_drawbuf_erase_enabled;

// [DR-1.0.1 #40] The drawing target, copied from a buffer by drawbuf_create and drawbuf_select:
// its bitmap, max_y = height - 1, max_x = width - 1, the margins as origin, stride and rows of the
// bitmap. C3's primitives draw into it.
extern uint8_t *g_gfx_target_bits;
extern int16_t g_gfx_target_max_y, g_gfx_target_max_x, g_gfx_target_origin_y, g_gfx_target_origin_x,
    g_gfx_target_stride, g_gfx_target_rows;

// [DR-1.0.1 #40] The mode set at each entry (GD:RL-9): the variables, g_screen_drawbuf (unlinked,
// bitmap g_screen), g_screen cleared and presented, the default VGA palette written to the DAC;
// g_palette, the current buffer and the target stay. The argument is ignored.
void video_init(int16_t mode);

// [DR-1.0.1 #40] Empty (AD-6): no BIOS mode and no svvid.dat in the port; the mains keep their
// calls.
void video_shutdown(void);
void video_save_mode(void);
void video_load_mode(void);

// [DR-1.0.1 #40] Copies the 768 bytes of pal into g_palette (unless pal is g_palette), waits for
// the retrace, then writes all 256 DAC entries from g_palette.
void video_set_palette(const uint8_t *pal);

// [DR-1.0.1 #40] As video_set_palette (all 768 bytes copied, as the original), but writes only DAC
// entries first..first+count-1.
void video_set_palette_range(const uint8_t *pal, int16_t first, int16_t count);

// [DR-1.0.1 #40] Moves each component of entries first..first+count-1 of g_palette by up to step
// towards target, read from its start; writes those entries (one retrace) when something changed.
// 1 when nothing changed, else 0; 1 with nothing done outside 0 <= first, first + count <= 256.
int16_t video_fade_step(const uint8_t *target, int16_t first, int16_t count, int16_t step);

// [DR-1.0.1 #40] Fades entries first..first+count-1 in from black to g_palette: the whole palette
// blacked out, the range written, the current buffer presented in full, then steps of 1, one per
// retrace.
void video_fade_in(int16_t first, int16_t count);

// [DR-1.0.1 #40] Fades entries first..first+count-1 to black, one step of 1 per retrace.
void video_fade_out(int16_t first, int16_t count);

// [DR-1.0.1 #40] Fades all 256 entries in at component-dependent rates: rounds of one step (a
// component with target t goes up in round r when (64 / (64 - t)) & r), one retrace and ticks
// 100-Hz ticks each, until a round finds nothing to change (127 rounds for a 63).
void video_fade_in_timed(int16_t ticks);

// [DR-1.0.1 #40] Bytes of a width × height 8-bpp bitmap (mode 3).
uint32_t video_bitmap_size(uint16_t width, uint16_t height);

// [DR-1.0.1 #40] Writes count DAC entries from first with pal + 3·first (host_set_dac); nothing
// unless 0 <= first, count >= 1, first + count <= 256 (AD-18).
void video_dac_write(const uint8_t *pal, int16_t first, int16_t count);

// [DR-1.0.1 #40] A new draw buffer with a zeroed bitmap, n_update update rectangles and, when
// erase_size is not 0, n_erase erase records and erase_size bytes; appended to the list, current,
// the drawing target, all of it marked dirty. NULL when a block cannot be had, with nothing
// changed. unused is ignored.
DRAWBUF *drawbuf_create(int16_t width, int16_t height, int16_t unused, int16_t n_update,
                        int32_t erase_size, int16_t n_erase, const POINT *pos, const POINT *margin);

// [DR-1.0.1 #40] Unlinks and frees a buffer; the current pointer becomes NULL when it was db, the
// target is cleared when it was db's bitmap. NULL and &g_screen_drawbuf do nothing.
void drawbuf_free(DRAWBUF *db);

// [DR-1.0.1 #40] Makes db current and the drawing target; NULL keeps both.
void drawbuf_select(DRAWBUF *db);

// [DR-1.0.1 #40] Waits for the retrace, copies the current buffer's pending update rectangles from
// the target to g_screen at the buffer's position and frees them, then presents g_screen.
// [DR-1.0.1 #201] In a replay build, waits for drawbuf_set_present_retraces' n retraces (1 unless
// set); in a trace build, each record copied gives trace_present its rectangle cut to the screen.
void drawbuf_present(void);

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] TA-1.0.1.1 §4.9 (frames <n>): every drawbuf_present from now waits for n retrace
// boundaries (0 taken as 1); no reset changes it. Replay builds only.
void drawbuf_set_present_retraces(uint8_t n);
#endif

// [DR-1.0.1 #40] Frees every update rectangle, marks the whole drawable area, presents.
void drawbuf_present_full(void);

// [DR-1.0.1 #40] Clips r (drawable coordinates) and puts what is left, moved by the margins, into
// the first free update rectangle; with none free, one rectangle of the whole area replaces them
// all (AD-18).
void drawbuf_mark_dirty(const RECT *r);

// [DR-1.0.1 #40] [DR-1.0.1 #71] The save-under: with an erase buffer and saving on, the clipped
// pixels under r go to the erase stack and r is marked; with saving off, r is only marked; without
// an erase buffer, nothing. A rectangle the buffer's records or bytes cannot take is marked and not
// saved (TA-1.0.1.3 AD-6).
void drawbuf_erase_save(const RECT *r);

// [DR-1.0.1 #40] Puts every saved block back, newest first, marking each, and empties the stack.
void drawbuf_erase_restore(void);

// [DR-1.0.1 #40] Clips r in place to the target's drawable area: 7 when something is left, 0 when
// r lies outside.
int16_t drawbuf_clip_rect(RECT *r);

// [DR-1.0.1 #40] Mouse start-up: g_mouse_present FFFFh or 0 (host_mouse_present); with a mouse the
// cursor hidden (count 1), the position and Windows' pointer at (0, 0), the save buffer FFh.
void mouse_init(void);

// [DR-1.0.1 #40] The cursor takes an MSH image as loaded: width LE16 at +4, height at +6, pixels
// from +9, FFh transparent. The default arrow is lost until draw_reset.
void mouse_set_cursor(const uint8_t *shape);

// [DR-1.0.1 #40] Hides the cursor, sets g_mouse_x and g_mouse_y, warps Windows' pointer there,
// shows the cursor.
void mouse_set_position(int16_t x, int16_t y);

// [DR-1.0.1 #40] Hide count + 1; the first hide erases the cursor.
void mouse_hide(void);

// [DR-1.0.1 #40] Hide count - 1 unless 0; reaching 0 sets the activity to 1 and draws the cursor.
void mouse_show(void);

// [DR-1.0.1 #40] Puts back the pixels a drawn cursor saved and marks them.
void mouse_cursor_erase(void);

// [DR-1.0.1 #40] Erases a drawn cursor, then, shown and active, saves the pixels under the cursor
// at (g_mouse_x - pos.x, g_mouse_y - pos.y), marks them and draws its opaque pixels into the
// target, clipped to it and to the 400-byte save buffer (AD-18).
void mouse_cursor_draw(void);

// [DR-1.0.1 #68] The drawing colour: the word gfx_set_color keeps; every primitive draws its low
// byte.
extern uint16_t g_gfx_color;

// [DR-1.0.1 #68] Sets g_gfx_color.
void gfx_set_color(int16_t color);

// [DR-1.0.1 #68] One pixel at bitmap coordinates: no margins, no clipping (AD-12 (a)'s bound).
void gfx_put_pixel(int16_t x, int16_t y);

// [DR-1.0.1 #68] A line at bitmap coordinates: no margins, no clipping (AD-12 (a)'s bound).
void gfx_line(int16_t x1, int16_t y1, int16_t x2, int16_t y2);

// [DR-1.0.1 #68] A span at drawable coordinates: either end first, clipped to the target, then
// moved by the margins.
void gfx_hline(int16_t x1, int16_t x2, int16_t y);

// [DR-1.0.1 #68] A filled rectangle, inclusive, drawable coordinates: the margins are added here
// and again by gfx_hline; y2 < y1 runs 65,536 + (y2 - y1 + 1) rows as the original's LOOP.
void gfx_fill_rect(const RECT *r);

// [DR-1.0.1 #68] Copies width x height bytes from (sx, sy) of src to (dx, dy) of dst, row by row;
// a size <= 0 copies nothing (AD-12 (b)). A bitmap pointer-equal to g_gfx_target_bits is bounded by
// AD-12 (a); any other is the caller's to stay inside.
void gfx_blit(const uint8_t *src, int16_t sx, int16_t sy, int16_t src_stride, uint8_t *dst,
              int16_t dx, int16_t dy, int16_t dst_stride, int16_t width, int16_t height);

// [DR-1.0.1 #68] As gfx_blit; a source byte equal to the low byte of key is not written.
void gfx_blit_transparent(const uint8_t *src, int16_t sx, int16_t sy, int16_t src_stride,
                          uint8_t *dst, int16_t dx, int16_t dy, int16_t dst_stride, int16_t width,
                          int16_t height, int16_t key);

// [DR-1.0.1 #68] Copies the inclusive rectangle of the target's bitmap into buf, row after row
// (bitmap coordinates; a height of 0 runs 65,536 rows). buf is the caller's to size.
void gfx_get_area(uint8_t *buf, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

// [DR-1.0.1 #68] The reverse of gfx_get_area.
void gfx_put_area(const uint8_t *buf, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

// [DR-1.0.1 #68] Fills the inclusive rectangle of the target's bitmap with the low byte of color.
void gfx_fill_area(int16_t color, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

// [DR-1.0.1 #68] The target's byte at y x stride + x (no origin, no clipping), 0 outside it.
int16_t gfx_get_pixel(int16_t x, int16_t y);

// [DR-1.0.1 #68] Moves the rectangle's rows by dy (negative: up), then clears |dy| + 1 rows; marks
// nothing dirty.
void gfx_scroll_area(int16_t dy, int16_t x1, int16_t y1, int16_t x2, int16_t y2);

// [DR-1.0.1 #69] Copies the src_w x src_h block at (sx, sy) of src scaled to dst_w columns at
// (dx, dy) of dst, with the original's error-term stepping and row counts (dst_h + 1 when
// shrinking, dst_h when equal, dst_h - 1 when stretching); src_rows is the source bitmap's height
// (AD-5). A size <= 0 draws nothing (AD-12 (b)); a bitmap pointer-equal to g_gfx_target_bits is
// bounded by AD-12 (a), any other is the caller's to stay inside.
void gfx_blit_scaled(const uint8_t *src, int16_t src_stride, int16_t src_rows, int16_t sx,
                     int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst, int16_t dst_stride,
                     int16_t dx, int16_t dy, int16_t dst_w, int16_t dst_h);

// [DR-1.0.1 #69] As gfx_blit_scaled; a source byte of colour 0 is not written (there is no key).
void gfx_blit_scaled_transparent(const uint8_t *src, int16_t src_stride, int16_t src_rows,
                                 int16_t sx, int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                                 int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                                 int16_t dst_h);

// [DR-1.0.1 #69] As gfx_blit_scaled, each row mirrored; a row enlarged more than 2x starts with
// the byte right of the row, or src[0] when that lies past the source bitmap (GD:PD-43).
void gfx_blit_scaled_mirror(const uint8_t *src, int16_t src_stride, int16_t src_rows, int16_t sx,
                            int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                            int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                            int16_t dst_h);

// [DR-1.0.1 #69] gfx_blit_scaled_mirror skipping colour 0.
void gfx_blit_scaled_mirror_transparent(const uint8_t *src, int16_t src_stride, int16_t src_rows,
                                        int16_t sx, int16_t sy, int16_t src_w, int16_t src_h,
                                        uint8_t *dst, int16_t dst_stride, int16_t dx, int16_t dy,
                                        int16_t dst_w, int16_t dst_h);

// [DR-1.0.1 #69] Clips a scaled blit against the inclusive *clip (the right bound x2 + 1, the
// bottom bound y2 when reduced and y2 + 2 otherwise) and calls the scaler mode selects: bit 0
// transparent, bit 1 mirrored. A size <= 0 or a mode outside 0-3 draws nothing; src_rows passes
// through.
void gfx_blit_scaled_clipped(int16_t mode, const uint8_t *src, int16_t src_stride, int16_t src_rows,
                             int16_t sx, int16_t sy, int16_t src_w, int16_t src_h, uint8_t *dst,
                             int16_t dst_stride, int16_t dx, int16_t dy, int16_t dst_w,
                             int16_t dst_h, const RECT *clip);

// [DR-1.0.1 #68] Pixels saved from a rectangle of the target. size (port-only) is the bytes pixels
// holds: width x height for a layer gfx_layer_save allocated, the caller's buffer's bytes for one
// passed in, which the caller sets (TA-1.0.1.3 §4.2, AD-12 (c)).
typedef struct GFX_LAYER {
    RECT r;
    int16_t width, height;
    uint8_t *pixels;
    uint32_t size;
} GFX_LAYER;

// [DR-1.0.1 #68] Saves the inclusive rectangle (bitmap coordinates) into layer and returns it; a
// NULL layer is allocated (error_exit 147h, 14Bh, also for a rectangle with nothing to hold). Only
// the whole rows size holds are copied.
GFX_LAYER *gfx_layer_save(int16_t x1, int16_t y1, int16_t x2, int16_t y2, GFX_LAYER *layer);

// [DR-1.0.1 #68] Copies a layer's rows back to its rectangle of the current target.
void gfx_layer_restore(const GFX_LAYER *layer);

// [DR-1.0.1 #68] Frees a layer's pixels, then the record; NULL does nothing (AD-12 (c)).
void gfx_layer_free(GFX_LAYER *layer);

// [DR-1.0.1 #68] Exchanges two words.
void swap_int(int16_t *a, int16_t *b);

// [DR-1.0.1 #68] The Cohen-Sutherland outcode of (x, y) against the target's drawable limits:
// bit 0 x < 0, bit 1 y < 0, bit 2 x > max_x, bit 3 y > max_y.
void clip_outcode(uint16_t *code, int16_t x, int16_t y);

// [DR-1.0.1 #68] Clips the line to the target's limits, writing the points back (swapped when the
// first was inside): 1 when a part is visible, else 0.
int16_t clip_line(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2);

// [DR-1.0.1 #68] clip_outcode against the rectangle clip_line_rect last copied.
void clip_outcode_rect(uint16_t *code, int16_t x, int16_t y);

// [DR-1.0.1 #68] clip_line against the inclusive rectangle *r, which it copies privately first.
int16_t clip_line_rect(int16_t *x1, int16_t *y1, int16_t *x2, int16_t *y2, const RECT *r);

// [DR-1.0.1 #68] Opens a screen update: the cursor erased, the erase stack restored when the
// current buffer has one.
void screen_update_begin(void);

// [DR-1.0.1 #68] Closes it: the cursor drawn, the current buffer presented.
void screen_update_end(void);

// [DR-1.0.1 #71] The decompression buffer (TA-1.0.1.3 §4.3, AD-4): the block a packed image is
// unpacked into, its size in bytes (static 14,000), the last unpack id given out and the id of the
// image the buffer holds.
extern uint8_t *g_unpack_buf;
extern uint16_t g_unpack_buf_size;
extern uint16_t g_unpack_last_id;
extern uint16_t g_unpack_buf_id;

// [DR-1.0.1 #71] Unpacks a packed MSH payload (img + 9) of src_size bytes into dst: at most
// src_size bytes read, at most dst_size written (AD-12 (d)). Returns the original's 16-bit count,
// the bytes the payload makes whether or not they fitted, and 100h when the input ends first.
uint16_t msh_unpack(const uint8_t *src, uint8_t *dst, uint16_t src_size, uint16_t dst_size);

// [DR-1.0.1 #71] Draws an image as loaded at (x, y) of the drawing target, without clipping; the
// rectangle is saved under or marked first. A packed image goes through g_unpack_buf (AD-4), of
// which only the rows it holds are drawn; the image's id word (+2) is written here.
void msh_draw(uint8_t *img, int16_t x, int16_t y);

// [DR-1.0.1 #71] msh_draw clipped to the target's drawable area; outside, nothing happens at all.
void msh_draw_clipped(uint8_t *img, int16_t x, int16_t y);

// [DR-1.0.1 #71] msh_draw without the save-under and the mark.
void msh_draw_nodirty(uint8_t *img, int16_t x, int16_t y);

// [DR-1.0.1 #71] msh_draw_nodirty clipped to the inclusive *clip: 0 outside (nothing happens), 1
// clipped, 2 whole.
int16_t msh_draw_clip_rect_nodirty(uint8_t *img, int16_t x, int16_t y, const RECT *clip);

// [DR-1.0.1 #71] Loads an image whole with file_load, ".msh" appended unless the name has at least
// 5 characters and a '.' fourth from the end. NULL when the file is not found. Free with mem_free.
uint8_t *msh_load(const char *name);

// [DR-1.0.1 #71] Allocates g_unpack_buf_size bytes as "Uncomp Buff" (none for a size of 0;
// error_exit 98h on failure), zeroes both ids and registers decomp_buffer_free as "DECOMP".
void decomp_buffer_init(void);

// [DR-1.0.1 #71] Frees the buffer (shutdown handler "DECOMP"): the size and both ids 0, the
// handler unregistered; g_unpack_buf keeps its value, as the original's.
void decomp_buffer_free(void);

// [DR-1.0.1 #72] The last loaded picture's size, from its header (TA-1.0.1.3 §4.3).
extern int16_t g_pcx_width, g_pcx_height;

// [DR-1.0.1 #72] [DR-1.0.1 #87] Loads a PCX file, sets both sizes and g_palette (the file's last
// 768 bytes, >> 2), decodes it at (0, 0) of the drawing target, sets the DAC and presents in full.
// error_exit A71h when it cannot be opened, A77h when it cannot be held (an empty file too); a file
// under 768 bytes is proc_fatal(FATAL_PORT, 0, "pcx_show") (AD-12 (q)).
void pcx_show(const char *name);

// [DR-1.0.1 #72] [DR-1.0.1 #87] pcx_show without the DAC and the present; error_exit AE7h and
// AEDh, and FATAL_PORT "pcx_draw" for a file under 768 bytes.
void pcx_draw(const char *name);

// [DR-1.0.1 #72] [DR-1.0.1 #87] Decodes a PCX file held in a block of size bytes into the drawing
// target at (x, y); offsets outside the bitmap are dropped (AD-12 (a)). A block under the 80h-byte
// header, or a token or run value at or past size, is proc_fatal(FATAL_PORT, 0, "pcx_decode")
// before the read (AD-12 (q)).
void pcx_decode(const uint8_t *pcx, uint32_t size, int16_t x, int16_t y);

// [DR-1.0.1 #144] MPL partial palette into g_palette, in video mode 3 only (any other: nothing).
// ".mpl" is appended when the name is under 5 characters or its fourth-last is not '.'. A missing
// manifest name is FATAL_FILE inside file_open; any other missing file does nothing. Bytes 0 and 1
// are first and last; with length >= 2 and last >= first, min((last - first + 1) * 3, length - 2)
// bytes from byte 2 go to g_palette + first * 3. The DAC is not written (TA-1.0.1.6 §4.7).
void mpl_load(const char *name);

// [DR-1.0.1 #40] The program image (TA-1.0.1 §4.2): every draw buffer linked freed, the globals as
// the original's image holds them, the default arrow; g_screen and the DAC stay until the entry's
// video_init.
void draw_reset(void);

#endif
