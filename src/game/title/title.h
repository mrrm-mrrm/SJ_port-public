// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #106] [DR-1.0.1 #107] [DR-1.0.1 #108] Public header of
// module game/title: SJ: intro, title menu, captain creation (TA-1.0.1 §3). #37 declares SJ's
// module entry (TA-1.0.1 §4.2; TA-1.0.1.1 §4.8). #106 adds SjState, g_sj, title_reset and the
// title sequence's seven functions (TA-1.0.1.4 §4.8; coding plan CP_106 D-1, D-2). #107 adds
// captain creation's five functions (TA-1.0.1.4 §4.8; coding plan CP_107 D-1). #108 makes sj_main
// SJ's entry and adds the menu's five functions and the credits (TA-1.0.1.4 §4.8; coding plan
// CP_108 D-1).
#ifndef SJ_GAME_TITLE_TITLE_H
#define SJ_GAME_TITLE_TITLE_H

// [DR-1.0.1 #106] MDA_ANIM, and through it RECT, POINT, DRAWBUF and GFX_LAYER.
#include "engine/anim/anim.h"
// [DR-1.0.1 #106] GADGET and GUI_RESULT.
#include "engine/gui/gui.h"
// [DR-1.0.1 #106] INPUT_EVENT.
#include "engine/input/input.h"

// [DR-1.0.1 #107] CHARACTER, and BorlandRand through engine/util.
#include "game/world/world.h"

// [DR-1.0.1 #106]
#include <stdint.h>

// [DR-1.0.1 #106] SJ's variable globals (TA-1.0.1.4 §4.8, AD-4; SJ_decomp docs/game/title.md
// "Globals", src/sj/GLOBALS.tsv): each under its name less g_ (TA-1.0.1 AD-7), with the original's
// width, in DGROUP order. MSH images are bytes (TA-1.0.1.3 AD-3). The tables SJ never writes are
// static const in game/title.
typedef struct SjState {
    int16_t quit_to_dos;         /* 0096 */
    uint8_t *title_pic;          /* 1254: the zoomed or slid picture */
    GFX_LAYER *title_layer;      /* 1288: the zoom's and slide's background */
    MDA_ANIM *title_sphere;      /* 2B24 */
    uint8_t *mouse_cursor_image; /* 2B58 */
    DRAWBUF *main_drawbuf;       /* 2C68 */
    uint8_t title_in_handler;    /* 2C6C */
    INPUT_EVENT title_event;     /* 2C6D */
    GUI_RESULT title_result;     /* 2C7D */
    uint8_t title_play;          /* 2C83 */
    uint32_t title_ticks;        /* 2C84 */
    GADGET *title_buttons;       /* 2C88 */
    RECT title_dirty;            /* 42FE */
    uint32_t title_slide_ticks;  /* 4306 */
    int16_t title_slide_hold_count;
    int16_t title_slide_phase;
    POINT title_slide_pos;
    POINT title_slide_step;
    int16_t title_slide_index;
    uint32_t title_zoom_ticks; /* 4318 */
    int16_t title_zoom_scale;  /* 4.12 fixed point */
    int16_t title_zoom_phase;
    int16_t title_zoom_hold_count;
    int16_t title_zoom_index;
} SjState;

// [DR-1.0.1 #106] SJ's state, one per program (TA-1.0.1.4 §4.8, AD-4).
extern SjState g_sj;

// [DR-1.0.1 #37] [DR-1.0.1 #108] SJ's module entry, called by app's dispatcher (TA-1.0.1.4 §4.8):
// the original's main up to the title menu; with quit_to_dos it returns (X1), else E1 is a
// proc_exec of SF3 with start mode 3 and never returns. A NULL sphere is AD-9 (p)'s FATAL_PORT.
void sj_main(void);

// [DR-1.0.1 #106] Port-only: g_sj at its DGROUP image, all zero and NULL (TA-1.0.1.4 §4.8, §4.9).
// app_start adds it to the resets right after shared_reset.
void title_reset(void);

// [DR-1.0.1 #106] The title sequence (TA-1.0.1.4 §4.8): SJ_decomp docs/game/title.md "The title
// sequence (OVL11)", with §4.8's clarification of 2026-11-12 and AD-9 (n).
void title_sequence(void);
void title_zoom_tick(void);
void title_zoom_stop(void);
void title_zoom_start(void);
void title_slide_tick(void);
void title_slide_stop(void);
void title_slide_start(void);

// [DR-1.0.1 #107] Captain creation (TA-1.0.1.4 §4.8, AD-5, AD-9 (a), (o), AD-11): SJ_decomp
// docs/game/title.md "Captain creation (captain_create)".
// The index of the per-class tables: 0 fighter (4), 1 ranger (10h), 2 paladin (8), 3 cleric (1),
// 4 thief (40h), 5 mage (20h); any other class is AD-9 (a)'s FATAL_PORT.
int16_t class_index(int16_t class_bits);
// The 16 item ids cleared, then the class's 8 starting items; any other class keeps none.
void char_set_start_items(CHARACTER *ch);
// A party member's alignment for a captain who is not good: the good/evil bits kept, a law/chaos
// bit drawn from rng, with the cleric, thief, ranger and paladin rules; may set *class_bits to
// fighter. Draws only from rng (AD-5).
uint8_t crew_alignment_roll(uint8_t alignment, uint8_t *class_bits, BorlandRand *rng);
// CREATE CAPTAIN's screens and files, drawing from &g_rand: 1 created, 0 cancelled.
int16_t captain_create(void);
// default.crg of the current game: the count 3, then CARGO.CRG's records 8Ah, 89h and ABh.
void captain_write_start_cargo(void);

// [DR-1.0.1 #108] The title menu and the credits (TA-1.0.1.4 §4.8, AD-6, AD-9 (p)): SJ_decomp
// docs/game/title.md "The title menu (OVL02)", with §4.8's clarification of 2026-11-12.
// The idle screens: CYBTEXT, then SSITEXT over NEBULA1, each 500 ticks or until an input event;
// then MTITLE and the buttons again.
void title_credits(void);
// The menu's tick handler: title_ticks + 1; every 5th, song 0 when music is on and none plays.
void title_menu_tick(void);
// Ends the menu: the handler off, the buttons freed, the mouse hidden, unless quitting a full
// present and a fade out; then unregistered.
void title_menu_close(void);
// Opens the menu: MTITLE, the menu's fields cleared, PLAY.BTN drawn, the handler, Ctrl+S, the
// shutdown entry, the mouse shown.
void title_menu_open(void);
// A fired button: PLAY GAME (14h) sets title_play when DEFAULT.PTY exists, else the message box;
// CREATE CAPTAIN (15h) the creation, the sheet, the story and the title again; EXIT (16h)
// quit_to_dos. A NULL sphere after the story is AD-9 (p)'s FATAL_PORT.
void title_menu_on_button(GUI_RESULT *result);
// The menu's loop until title_play or quit_to_dos; returns title_play. A first control that is
// not a button with a record is AD-9 (p)'s FATAL_PORT when a result is dispatched.
int16_t title_menu(void);

#endif
