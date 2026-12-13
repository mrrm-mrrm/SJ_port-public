// [DR-1.0.1 #27] [DR-1.0.1 #79] [DR-1.0.1 #80] Public header of module engine/anim: animation
// (TA-1.0.1 §3). #79 fills it with TA-1.0.1.3 §4.7's MDA player and anim_reset (coding plan CP_79
// D-1); #80 adds the BDA player (CP_80 D-1).
#ifndef SJ_ENGINE_ANIM_ANIM_H
#define SJ_ENGINE_ANIM_ANIM_H

// [DR-1.0.1 #79] RECT.
#include "engine/draw/draw.h"

#include <stdint.h>

// [DR-1.0.1 #79] An MDA player's state (SJ_decomp docs/formats/MDA.md "Playback"): the whole file
// as loaded, the position, the next frame (0: the key frame is not drawn yet), the delay in BIOS
// ticks (0: a frame per call) and the BIOS tick of the next frame.
typedef struct MDA_ANIM {
    uint8_t *data;
    int16_t x, y, frame;
    uint16_t delay;
    uint32_t next_tick;
} MDA_ANIM;

// [DR-1.0.1 #79] The bounding box of the last delta frame drawn, drawable coordinates.
extern RECT g_mda_dirty_rect;

// [DR-1.0.1 #79] Loads <name>.mda whole (any length of name; the extension is always appended) into
// a new player at (x, y) with the file's delay, frame 0. NULL when the file is absent or the
// player's block cannot be had, which then frees the file's.
MDA_ANIM *mda_load(const char *name, int16_t x, int16_t y);

// [DR-1.0.1 #79] Sets the delay, and the next frame's tick to the BIOS tick count + ticks.
void mda_set_delay(MDA_ANIM *anim, uint16_t ticks);

// [DR-1.0.1 #79] Draws the key frame at the position, marks it dirty, makes frame 1 next and sets
// the next frame's tick to the BIOS tick count + delay, read after the drawing.
void mda_start(MDA_ANIM *anim);

// [DR-1.0.1 #79] One step: frame 0 is mda_start. Else, with a delay of 0 or the BIOS tick count at
// or past the next frame's tick, draws that delta frame (unless it is a lone FFh), marks
// g_mda_dirty_rect dirty, moves on (after the last frame, to frame 1) and sets the next tick.
// Never waits.
void mda_update(MDA_ANIM *anim);

// [DR-1.0.1 #79] Frees the file and the player. No NULL guard, as the original.
void mda_free(MDA_ANIM *anim);

// [DR-1.0.1 #79] count pixels of RLE at bitmap coordinates: no origin, no clipping, opaque, each
// pixel kept only inside the target's bitmap (AD-12 (a)); a run that would pass count is cut
// (AD-12 (f)). Returns the bytes read.
int16_t mda_draw_rle_row(const uint8_t *src, int16_t x, int16_t y, int16_t count);

// [DR-1.0.1 #79] One delta frame's records at (x, y), up to an opcode other than 0-3: spans through
// mda_draw_rle_row, lines through gfx_hline (which sets g_gfx_color). Restarts g_mda_dirty_rect and
// grows it; marks nothing.
void mda_draw_delta(const uint8_t *frame, int16_t x, int16_t y);

// [DR-1.0.1 #80] A BDA delta rectangle (SJ_decomp docs/formats/BDA.md "Frames"; TA-1.0.1.3 §4.7): a
// host struct, read from the file field by field. size is the span bytes.
typedef struct BDA_DELTA {
    int16_t type, x, y, width, height;
    uint16_t size;
} BDA_DELTA;

// [DR-1.0.1 #80] Plays <name>.bda: a 4-character extension is cut off name, in the caller's string
// (so name is writable). Sets the palette, shows the key frame, then one frame per delay ticks of
// g_timer_ticks (a nonzero delay replaces the file's). Returns 0 at the end, 1 when an input event
// ended the play.
int16_t bda_play(char *name, int16_t delay);

// [DR-1.0.1 #80] XORs one rectangle of spans into the drawing target, unclipped but bounded by
// AD-12 (a), and marks it dirty first; each row runs until the rectangle's width of pixels.
void bda_apply_delta(const uint8_t *spans, const BDA_DELTA *rect);

// [DR-1.0.1 #79] The program image: g_mda_dirty_rect zeroed; nothing is freed (TA-1.0.1.3 §4.1,
// §4.7, §4.11).
void anim_reset(void);

#endif
