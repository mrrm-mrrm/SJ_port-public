// [DR-1.0.1 #108] game/title's title menu and credits (TA-1.0.1.4 §4.8, AD-6, AD-9 (p); coding plan
// CP_108 C-1-C-6, D-2): SJ_decomp src/sj/OVL00.c (title_credits) and src/sj/OVL02.c (the menu's
// five functions), in the original's order. Behaviour: SJ_decomp docs/game/title.md "The title
// menu (OVL02)", read with the disassembly (work/xmatch/disasm_sj.txt 0x35341-0x35684,
// 0x35bde-0x35d44, 0x374bb-0x378c2), which fixes what §4.8's clarification of 2026-11-12 states:
// the menu's and the credits' deadlines are 16-bit sums on g_timer_ticks; the menu dispatches on a
// nonzero code or a set g_gui_state with the event as input_get left it, and reads the group of
// the chain's first control. PLAY GAME with DEFAULT.PTY sets title_play and calls nothing more
// (GD:PD-8, AD-6). AD-9 (p): a NULL sphere after the story, and a first control that is not a
// button with a record, are FATAL_PORT before the access. The state is g_sj's.
#include "game/title/title.h"

#include "audio/audio.h"
#include "engine/anim/anim.h"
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

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Every memcpy below copies the palette's 300h bytes between blocks of that size; the analyzer asks
// for Annex K's _s functions, which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP's names (OVL00's and OVL02's own copies, as the original's two "mtitle.pcx" and two
// "nebula1.pcx"): the credits' blocks and pictures, the menu's picture, buttons, shutdown entry,
// files, cursors, story and message.
static const char str_opal[] = "opal";
static const char str_opal2[] = "opal2";
static const char str_credits_nebula1_pcx[] = "nebula1.pcx";
static const char str_cybtext[] = "cybtext";
static const char str_ssitext[] = "ssitext";
static const char str_credits_mtitle_pcx[] = "mtitle.pcx";
static const char str_mtitle_pcx[] = "mtitle.pcx";
static const char str_play[] = "play";
static const char str_roll_char[] = "roll char";
static const char str_default_pty[] = "default.pty";
static const char str_must_create_captain[] = "YOU MUST CREATE A CAPTAIN";
static const char str_mou2_msh[] = "mou2.msh";
static const char str_nebula1_pcx[] = "nebula1.pcx";
static const char str_sjintro[] = "sjintro";
static const char str_unpack[] = "unpack";
static const char str_sphere[] = "sphere";
static const char str_mou3_msh[] = "mou3.msh";

// The disassembly's constants (CP_108 C-1-C-6): the palette's size, the credits' places and wait,
// the menu's deadlines and draw range, the colours, the box's arguments, the sheet's place, flags
// and label colour, the gold's quarters, the error codes, the button group and ids, the sphere's
// place, the song, the music's period and the hotkey Ctrl+S.
enum {
    TM_PAL = 0x300,
    TM_CYBTEXT_X = 20,
    TM_CYBTEXT_Y = 10,
    TM_SSITEXT_X = 3,
    TM_SSITEXT_Y = 5,
    TM_CREDITS_WAIT = 500,
    TM_FIRST_WAIT = 800,
    TM_CREDITS_AGAIN = 900,
    TM_BUTTON_AGAIN = 800,
    TM_DRAW_RANGE = 300,
    TM_RAND_DIVISOR = 0x8000,
    TM_FADE_FIRST = 0,
    TM_FADE_COUNT = 0x100,
    TM_LIGHT = 0x53,
    TM_FACE = 0x34,
    TM_DARK = 0x0B,
    TM_SHEET_LIGHT = 0xB0,
    TM_SHEET_FACE = 0xB5,
    TM_SHEET_DARK = 0xBA,
    TM_BOX_COLOR = 0x6F,
    TM_BOX_DX = 5,
    TM_BOX_DY = -0x17,
    TM_SHEET_X = 86,
    TM_SHEET_Y = 50,
    TM_SHEET_FLAGS = 0x0D,
    TM_SHEET_LABEL = 0xB0,
    TM_GOLD_QUARTERS = 4,
    TM_GOLD_BASE = 3,
    TM_GOLD_UNIT = 1000,
    TM_ERROR_OPAL = 0x72,
    TM_ERROR_OPAL2 = 0x75,
    TM_ERROR_CYBTEXT = 0x7D,
    TM_ERROR_SSITEXT = 0x9B,
    TM_ERROR_PLAY = 0x9F,
    TM_ERROR_MOU2 = 0x4F8,
    TM_ERROR_UNPACK = 0x515,
    TM_ERROR_MOU3 = 0x51C,
    TM_GROUP = 100,
    TM_ID_PLAY = 0x14,
    TM_ID_CREATE = 0x15,
    TM_ID_EXIT = 0x16,
    TM_SPHERE_X = 133,
    TM_SPHERE_Y = 59,
    TM_SONG = 0,
    TM_MUSIC_PERIOD = 5,
    TM_HOTKEY_CTRL_S = 0x13,
    TM_KEY_ESC = 0x1B,
    TM_EVENT_RIGHT_RELEASE = 4,
    TM_STORY_PICTURES = 3,
    TM_BUTTON = 1
};

// A 32-bit word read as signed without C's implementation-defined conversion (title_sequence.c's
// ts_s16).
static int32_t tm_s32(uint32_t v)
{
    return v < 0x80000000u ? (int32_t)v : (int32_t)(v - 0x80000000u) - 0x7FFFFFFF - 1;
}

// One wait of the credits (0x353f8-0x35418, 0x354a9-0x354c9): the deadline start + 500 in 16 bits,
// tested before each pass (jb); each pass polls to a handled tick, and an input event ends it. The
// ring is flushed after.
static void tm_credits_wait(void)
{
    INPUT_EVENT ev;
    uint16_t deadline = (uint16_t)(g_timer_ticks + TM_CREDITS_WAIT);
    while (g_timer_ticks < deadline) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (input_get(&ev) != 0) {
            break;
        }
    }
    input_flush();
}

// One picture of the credits: the palette kept in a, NEBULA1 drawn and its palette kept in e, the
// MSH at (x, y) (error_exit code: unreachable, CP_108 C-8), the old palette faded out and the new
// one in.
static void tm_credits_picture(uint8_t *a, uint8_t *e, const char *name, int16_t code, int16_t x,
                               int16_t y)
{
    memcpy(a, g_palette, TM_PAL);
    pcx_draw(str_credits_nebula1_pcx);
    memcpy(e, g_palette, TM_PAL);
    uint8_t *img = msh_load(name);
    if (img == NULL) {
        error_exit(code);
    }
    g_drawbuf_erase_enabled = 0;
    msh_draw(img, x, y);
    mem_free_wrapper(img, NULL);
    memcpy(g_palette, a, TM_PAL);
    video_fade_out(TM_FADE_FIRST, TM_FADE_COUNT);
    memcpy(g_palette, e, TM_PAL);
    video_fade_in(TM_FADE_FIRST, TM_FADE_COUNT);
}

// Original: SJ title_credits (OVL00:01A1). C-6: the blocks "opal" and "opal2" (error_exit 72h,
// 75h); CYBTEXT at (20, 10) and its wait, SSITEXT at (3, 5) and its wait; then MTITLE and the
// buttons under the hidden mouse, faded out and in; both blocks freed.
void title_credits(void)
{
    SJ_TRACE_FN();
    uint8_t *a = mem_alloc(str_opal, TM_PAL);
    if (a == NULL) {
        error_exit(TM_ERROR_OPAL);
    }
    uint8_t *e = mem_alloc(str_opal2, TM_PAL);
    if (e == NULL) {
        error_exit(TM_ERROR_OPAL2);
    }
    tm_credits_picture(a, e, str_cybtext, TM_ERROR_CYBTEXT, TM_CYBTEXT_X, TM_CYBTEXT_Y);
    tm_credits_wait();
    tm_credits_picture(a, e, str_ssitext, TM_ERROR_SSITEXT, TM_SSITEXT_X, TM_SSITEXT_Y);
    tm_credits_wait();
    mouse_hide();
    memcpy(a, g_palette, TM_PAL);
    pcx_draw(str_credits_mtitle_pcx);
    gui_redraw_buttons(g_sj.title_buttons);
    memcpy(e, g_palette, TM_PAL);
    memcpy(g_palette, a, TM_PAL);
    video_fade_out(TM_FADE_FIRST, TM_FADE_COUNT);
    memcpy(g_palette, e, TM_PAL);
    video_fade_in(TM_FADE_FIRST, TM_FADE_COUNT);
    mouse_show();
    mem_free(a, NULL);
    mem_free(e, NULL);
}

// [DR-1.0.1 #375]
// Original: SJ title_menu_tick (OVL02:00CE). C-2: the 32-bit count; at each fifth, with music on,
// song 0 when none plays.
void title_menu_tick(void)
{
    SJ_TRACE_FN();
    g_sj.title_ticks++;
    if (g_sj.title_ticks % TM_MUSIC_PERIOD == 0 && g_prefs.music != 0) {
        if (mel_music_is_playing() == 0) {
            mel_music_play(TM_SONG);
        }
    }
}

// Original: SJ title_menu_close (OVL02:010C). C-3: with the clock suspended, the handler off, the
// buttons freed (the pointer kept), the mouse hidden and, unless quitting, a full present and the
// fade out. The original passes "option" where title_menu_open registered "roll char", a name
// shutdown_unregister never reads: the port removes the entry by its handler.
void title_menu_close(void)
{
    SJ_TRACE_FN();
    g_timer_suspended = 1;
    timer_disable_tick_handler();
    gui_controls_free(g_sj.title_buttons);
    mouse_hide();
    if (g_sj.quit_to_dos == 0) {
        drawbuf_present_full();
        video_fade_out(TM_FADE_FIRST, TM_FADE_COUNT);
    }
    g_timer_suspended = 0;
    shutdown_unregister(title_menu_close);
}

// Original: SJ title_menu_open (OVL02:015D). C-1: MTITLE shown; the six menu fields of DGROUP
// 2C6C-2C8B cleared one by one; the colours 53h/34h/0Bh; PLAY.BTN (error_exit 9Fh, unreachable:
// btn_load never returns NULL) drawn with erasing off; the handler installed (the clock at 1);
// Ctrl+S the one hotkey; quit_to_dos cleared; title_menu_close registered as "roll char"; the
// mouse shown. The original's two unused local POINTs have no counterpart.
void title_menu_open(void)
{
    SJ_TRACE_FN();
    static const int16_t keys[1] = {TM_HOTKEY_CTRL_S};
    static const INPUT_EVENT no_event = {0};
    static const GUI_RESULT no_result = {0};
    pcx_show(str_mtitle_pcx);
    g_sj.title_in_handler = 0;
    g_sj.title_event = no_event;
    g_sj.title_result = no_result;
    g_sj.title_play = 0;
    g_sj.title_ticks = 0;
    g_sj.title_buttons = NULL;
    gui_set_colors(TM_LIGHT, TM_FACE, TM_DARK);
    g_sj.title_buttons = btn_load(str_play);
    if (g_sj.title_buttons == NULL) {
        error_exit(TM_ERROR_PLAY);
    }
    g_drawbuf_erase_enabled = 0;
    gui_redraw_buttons(g_sj.title_buttons);
    timer_set_tick_handler(title_menu_tick);
    hotkeys_set(music_toggle_hotkey, 1, keys);
    g_sj.quit_to_dos = 0;
    shutdown_register(title_menu_close, str_roll_char);
    mouse_show();
}

// A draw of the menu's: brand_rand(&g_rand) × range / 8000h in 32 bits (LXMUL, LDIV), as 16 bits.
static int16_t tm_draw(int32_t range)
{
    return (int16_t)(((int32_t)brand_rand(&g_rand) * range) / TM_RAND_DIVISOR);
}

// Original: SJ title_menu_on_button (OVL02:19AB). C-5: PLAY GAME, CREATE CAPTAIN, EXIT; any other
// id does nothing. PLAY GAME with DEFAULT.PTY sets title_play and returns: copy_protection_check
// is not ported (GD:PD-8, AD-6). CREATE CAPTAIN: the cursor MOU2 (error_exit 4F8h, unreachable),
// hit-point bars off in memory, the colours B0h/B5h/BAh, captain_create; when it created one, the
// sheet (86, 50, flags 0Dh) with char_roll on RE-ROLL until it returns 0, then 3000-6000 gold
// added in 32 bits and DEFAULT.PTY written. Created or not: the cursor, the sphere and
// g_unpack_buf freed, the story, g_unpack_buf again (error_exit 515h), the sphere again (NULL:
// AD-9 (p) 1), the handler, the cursor MOU3 (error_exit 51Ch, unreachable), the title redrawn.
void title_menu_on_button(GUI_RESULT *result)
{
    SJ_TRACE_FN();
    int16_t id = result->id;
    if (id == TM_ID_PLAY) {
        if (files_access(str_default_pty, 0) == 0) {
            g_sj.title_play = 1;
            return;
        }
        gui_message_box(str_must_create_captain, TM_BOX_COLOR, TM_BOX_DX, TM_BOX_DY);
        return;
    }
    if (id != TM_ID_CREATE) {
        if (id == TM_ID_EXIT) {
            g_sj.quit_to_dos = 1;
        }
        return;
    }
    mouse_hide();
    mem_free(g_sj.mouse_cursor_image, NULL);
    g_sj.mouse_cursor_image = msh_load(str_mou2_msh);
    if (g_sj.mouse_cursor_image == NULL) {
        error_exit(TM_ERROR_MOU2);
    }
    mouse_set_cursor(g_sj.mouse_cursor_image);
    mouse_show();
    g_prefs.hp_bars = 0;
    gui_set_colors(TM_SHEET_LIGHT, TM_SHEET_FACE, TM_SHEET_DARK);
    if (captain_create() != 0) {
        while (char_sheet_screen(TM_SHEET_X, TM_SHEET_Y, &g_party.crew[0], TM_SHEET_FLAGS,
                                 TM_SHEET_LABEL) != 0) {
            char_roll(&g_party.crew[0], &g_rand);
        }
        // The quarter is 3-6, so the 16-bit sum needs no wrap.
        int16_t quarter = (int16_t)(tm_draw(TM_GOLD_QUARTERS) + TM_GOLD_BASE);
        g_party.crew[0].gold =
            tm_s32((uint32_t)g_party.crew[0].gold + (uint32_t)((int32_t)quarter * TM_GOLD_UNIT));
        party_write(&g_party, str_default_pty);
    }
    mouse_hide();
    mem_free_wrapper(g_sj.mouse_cursor_image, NULL);
    mda_free(g_sj.title_sphere);
    if (g_unpack_buf != NULL) {
        mem_free(g_unpack_buf, NULL);
    }
    g_unpack_buf = NULL;
    scroller_run(str_nebula1_pcx, str_sjintro, TM_STORY_PICTURES, 0, 0);
    g_unpack_buf = mem_alloc(str_unpack, g_unpack_buf_size);
    if (g_unpack_buf == NULL) {
        error_exit(TM_ERROR_UNPACK);
    }
    g_sj.title_sphere = mda_load(str_sphere, TM_SPHERE_X, TM_SPHERE_Y);
    if (g_sj.title_sphere == NULL) {
        proc_fatal(FATAL_PORT, 0, "title_menu_on_button");
    }
    timer_set_tick_handler(title_menu_tick);
    g_sj.mouse_cursor_image = msh_load(str_mou3_msh);
    if (g_sj.mouse_cursor_image == NULL) {
        error_exit(TM_ERROR_MOU3);
    }
    mouse_set_cursor(g_sj.mouse_cursor_image);
    pcx_show(str_mtitle_pcx);
    gui_set_colors(TM_LIGHT, TM_FACE, TM_DARK);
    gui_redraw_buttons(g_sj.title_buttons);
    mouse_show();
}

// The group of the chain's first control (0x37820-0x37828), which the original read at +0Ah of
// its record whatever its type: a first control that is not a button with a record is AD-9 (p)
// 2's FATAL_PORT before the read.
static int16_t tm_first_group(void)
{
    const GADGET *first = g_sj.title_buttons;
    if (first == NULL || first->type != TM_BUTTON || first->data == NULL) {
        proc_fatal(FATAL_PORT, 0, "title_menu");
    }
    return ((const GUI_BUTTON *)first->data)->group;
}

// Original: SJ title_menu (OVL02:1C12). C-4: the menu opened, the deadline the clock + 800 in 16
// bits (801), the dispatcher reset and the buttons redrawn. Each pass polls to a handled tick;
// past the deadline (unsigned, jbe) the credits, a new deadline + 900 and a reset. The event's
// code (0 when none came); ESC or a type-4 event (as input_get left it) sets quit_to_dos; a
// nonzero code or a set g_gui_state dispatches with the chain's first id, and a fired button with
// group 100 first in the chain goes to title_menu_on_button, then a reset and a new deadline +
// 800. The pass ends the loop on title_play or quit_to_dos, else redraws the sphere under the
// cursor and presents. Then title_menu_close; returns title_play.
int16_t title_menu(void)
{
    SJ_TRACE_FN();
    title_menu_open();
    uint16_t deadline = (uint16_t)(g_timer_ticks + TM_FIRST_WAIT);
    gui_dispatch(g_sj.title_buttons, NULL, NULL, -1);
    gui_redraw_buttons(g_sj.title_buttons);
    for (;;) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        if (deadline < g_timer_ticks) {
            title_credits();
            deadline =
                (uint16_t)(g_timer_ticks + (uint16_t)tm_draw(TM_DRAW_RANGE) + TM_CREDITS_AGAIN);
            gui_dispatch(g_sj.title_buttons, NULL, NULL, -1);
        }
        int16_t code = 0;
        if (input_get(&g_sj.title_event) != 0) {
            code = g_sj.title_event.code;
        }
        if (code == TM_KEY_ESC || g_sj.title_event.type == TM_EVENT_RIGHT_RELEASE) {
            g_sj.quit_to_dos = 1;
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_sj.title_buttons, &g_sj.title_result, &g_sj.title_event,
                         g_sj.title_buttons->id) != 0) {
            g_sj.title_in_handler = 1;
            if (tm_first_group() == TM_GROUP) {
                title_menu_on_button(&g_sj.title_result);
                gui_dispatch(g_sj.title_buttons, NULL, NULL, -1);
                deadline =
                    (uint16_t)(g_timer_ticks + (uint16_t)tm_draw(TM_DRAW_RANGE) + TM_BUTTON_AGAIN);
            }
            g_sj.title_in_handler = 0;
        }
        if (g_sj.title_play != 0 || g_sj.quit_to_dos != 0) {
            break;
        }
        mouse_cursor_erase();
        mda_update(g_sj.title_sphere);
        mouse_cursor_draw();
        drawbuf_present();
    }
    title_menu_close();
    return g_sj.title_play;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
