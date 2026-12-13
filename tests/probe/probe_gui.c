// [DR-1.0.1 #84] sjport_probe gui: the GUI by hand on a real window (TA-1.0.1.3 §4.12, AD-13, §8
// row T-4.3; coding plan CP_84 D-21). On the installation SJPORT_GAME_DIR names (probe.c refuses
// the mode without it): lib_init(3), a 320 x 200 draw buffer, SJ's title colours, MTITLE.PCX with
// its palette, PLAY.BTN's three buttons (ids 20-22), a plain list of 20 items (id 40) with its
// vertical slider (id 41, a scale of page 6) and a text input (id 42, "NAME", at most 12), the
// SPHERE animation at (133, 59), the window and the cursor at the centre. A game's frame loop runs
// the dispatcher with default id 40 (D-4's pass) and the animation; with g_gui_state 0 a key M, G,
// Y, I or S (either case) opens the message box, the paged box, the confirm box, the input box
// (ESC result 7) or the status box (shown, removed by the next S), then the dispatcher is reset
// with the chain; F10 opens the pause box through a hook around gui_pause_box. A slider result
// scrolls the list (gui_slider_scroll_list), a list result moves the knob (gui_slider_sync). Rows:
// "gui start interactive", "gui result <id> <value>", "gui dialog message|paged|pause done",
// "gui dialog confirm <0|1>", "gui dialog input <result> <buf>", "gui dialog status
// shown|removed", "gui end closed". A window close ends the loop (inside a dialog, once it ends)
// with 0; --frames has no effect.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24).
#define _CRT_SECURE_NO_WARNINGS
#include "probe.h"

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "game/shared/shared.h"
#include "host/host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    GUI_PROBE_LIST = 40,
    GUI_PROBE_SLIDER = 41,
    GUI_PROBE_INPUT = 42,
    GUI_PROBE_ITEMS = 20,
    GUI_PROBE_KEY = 6,
    GUI_PROBE_TEXT = 15
};

static bool gui_closed;
static bool gui_write_failed;

static void gui_on_close(void) { gui_closed = true; }

static void gui_row(const char *key, const char *fmt, const char *a, long n)
{
    char value[160];
    if (a != NULL) {
        snprintf(value, sizeof value, fmt, a);
    } else {
        snprintf(value, sizeof value, fmt, n);
    }
    if (!probe_row("gui", key, "%s", value)) {
        gui_write_failed = true;
    }
}

// F10's hook: the real box, then its row.
static void gui_probe_pause(char *text, int16_t color, int16_t dx, int16_t dy)
{
    gui_pause_box(text, color, dx, dy);
    gui_row("dialog", "%s", "pause done", 0);
}

// The list, the slider and the input after PLAY.BTN's buttons; records on the probe's own memory.
static GADGET list, slider, input;
static GUI_LIST list_rec;
static GUI_SLIDER slider_rec;
static GUI_INPUT input_rec;
static GUI_SCALE scale;
static char items[GUI_PROBE_ITEMS][8];
static char *item_ptrs[GUI_PROBE_ITEMS];
static int16_t marks[GUI_PROBE_ITEMS];
static char name_buf[32] = "NAME";
static char input_buf[32];

static void gui_probe_controls(GADGET *chain)
{
    for (int i = 0; i < GUI_PROBE_ITEMS; i++) {
        snprintf(items[i], sizeof items[i], "ITEM %02d", i + 1);
        item_ptrs[i] = items[i];
    }
    list = (GADGET){GUI_PROBE_LIST, 4, 4, 130, 70, 42, 0xC8, 1, 0, &list_rec, &slider};
    list_rec =
        (GUI_LIST){0xCF, 0xC0, 0x0F, 0x0F, 0xC0, 7, GUI_PROBE_ITEMS, 0, 0, 0, marks, item_ptrs};
    // A vertical slider with its track; its record word at +8 (unknown_8) is 0.
    slider = (GADGET){GUI_PROBE_SLIDER, 2, 78, 130, 8, 42, 0xC8, 5, 0, &slider_rec, &input};
    slider_rec = (GUI_SLIDER){0, 40, 0, 0, {0, 0, 0, 0}};
    scale.page = 6;
    gui_slider_scale_init(&scale, GUI_PROBE_ITEMS, &slider_rec);
    // The input: its record word at +8 (cursor_color[0]) is CFh, none of G I M S Y.
    input = (GADGET){GUI_PROBE_INPUT, 3, 250, 140, 60, 9, 0xC8, 1, 0, &input_rec, NULL};
    input_rec = (GUI_INPUT){0, 0, 12, 0x0F, {0xCF, 0xC0}, 1, name_buf};
    GADGET *last = chain;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = &list;
}

// A dialog key (either case), with g_gui_state 0: the dialog and its row.
static void gui_probe_dialog(int16_t code, GADGET *chain)
{
    static bool status_up;
    static const char paged[] =
        "THIS IS THE FIRST PAGE OF A LONG TEXT THAT THE PAGED BOX SHOWS A PAGE AT A TIME WITH "
        "MORE AND QUIT, AND ENTER ACTS AS MORE. THIS IS THE SECOND PAGE OF THE SAME TEXT, LONG "
        "ENOUGH TO GO ON TO A THIRD PAGE BEFORE IT ENDS. AND THIS IS THE THIRD AND LAST PAGE, "
        "WHICH HAS AN OK BUTTON ALONE.";
    switch (code | 0x20) {
    case 'm':
        gui_message_box("A MESSAGE BOX", GUI_PROBE_TEXT, 0, 0);
        gui_row("dialog", "%s", "message done", 0);
        break;
    case 'g':
        gui_message_paged(paged, GUI_PROBE_TEXT, 0, 0);
        gui_row("dialog", "%s", "paged done", 0);
        break;
    case 'y':
        gui_row("dialog", "confirm %ld", NULL, gui_confirm_box("ARE YOU SURE?", GUI_PROBE_TEXT));
        break;
    case 'i': {
        snprintf(input_buf, sizeof input_buf, "%s", "BUF");
        int16_t r = gui_input_box(input_buf, GUI_PROBE_TEXT, "ENTER A NAME:", 12, 7);
        char value[64];
        snprintf(value, sizeof value, "input %d %s", r, input_buf);
        gui_row("dialog", "%s", value, 0);
        break;
    }
    case 's':
        if (!status_up) {
            gui_status_box("A STATUS BOX", GUI_PROBE_TEXT, 0, 0);
            gui_row("dialog", "%s", "status shown", 0);
        } else {
            gui_status_box(NULL, GUI_PROBE_TEXT, 0, 0);
            gui_row("dialog", "%s", "status removed", 0);
        }
        status_up = !status_up;
        break;
    default:
        return;
    }
    gui_dispatch(chain, NULL, NULL, -1);
}

int probe_gui(const ProbeOptions *options)
{
    (void)options;
    const char *game = getenv("SJPORT_GAME_DIR");
    if (game == NULL || !content_set_installation(game)) {
        probe_check("installation", PROBE_FAIL, "SJPORT_GAME_DIR cannot be listed");
        return 1;
    }
    lib_init(3);
    static const POINT zero = {0, 0};
    if (drawbuf_create(PROBE_W, PROBE_H, 0, 50, 0, 0, &zero, &zero) == NULL) {
        probe_check("buffer", PROBE_FAIL, "drawbuf_create failed");
        return 1;
    }
    gui_set_colors(0xC0, 0xC8, 0xCF);
    pcx_show("mtitle.pcx");
    video_set_palette(g_palette);
    GADGET *chain = btn_load("play");
    gui_probe_controls(chain);
    MDA_ANIM *anim = mda_load("sphere", 133, 59);
    gui_draw_controls(chain);
    drawbuf_present_full();
    host_show_window();
    mouse_set_position(160, 100);
    mouse_show();
    host_set_quit_handler(gui_on_close);
    tick_set_pause_box(gui_probe_pause);
    gui_dispatch(chain, NULL, NULL, -1);
    gui_row("start", "%s", "interactive", 0);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!gui_closed) {
        do {
            game_poll();
        } while (g_timer_ticked == 0 && !gui_closed);
        mouse_cursor_erase();
        int16_t got = input_get(&ev);
        int16_t code = got != 0 ? ev.code : 0;
        if (code != 0 || g_gui_state != 0) {
            if (gui_dispatch(chain, &res, &ev, GUI_PROBE_LIST) != 0) {
                char value[64];
                snprintf(value, sizeof value, "%d %ld", res.id, (long)res.value);
                gui_row("result", "%s", value, 0);
                if (res.id == GUI_PROBE_SLIDER) {
                    gui_slider_scroll_list(&scale, &slider_rec, &list);
                } else if (res.id == GUI_PROBE_LIST) {
                    gui_slider_sync(&scale, &slider, &list);
                }
            }
        }
        if (got != 0 && ev.type == GUI_PROBE_KEY && g_gui_state == 0) {
            gui_probe_dialog(ev.code, chain);
        }
        if (anim != NULL) {
            mda_update(anim);
        }
        mouse_cursor_draw();
        drawbuf_present();
        if (!probe_tsv_flush(false)) {
            gui_write_failed = true;
        }
    }
    gui_row("end", "%s", "closed", 0);
    if (!probe_tsv_flush(true)) {
        gui_write_failed = true;
    }
    return gui_write_failed ? 1 : 0;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
