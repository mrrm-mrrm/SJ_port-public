// [DR-1.0.1 #103] game/shared's preferences module (TA-1.0.1.4 §4.7, AD-1, AD-9 (l); GD-1.0.1
// §13; coding plan CP_103 D-1-D-8): SJ_decomp src/common/prefs.c (SJ OVL10, OTC OVL27, SF3 OVL14),
// its five functions in the original's order, then game_util.c's music_toggle_hotkey (SJ
// CODE_058B:000D), which TA-1.0.1.4 AD-1 places here. Behaviour: SJ_decomp docs/game/
// preferences.md and docs/platform/util.md, read with the disassembly (work/xmatch/disasm_sj.txt
// 0x40000-0x40b8a, 0x158fd-0x15927), which fixes what §4.7's clarification of 2026-11-11 states
// (CP_103 C-1-C-5, C-9). Kept: Ctrl+S turning the music off turns the effects off for good
// (GD-1.0.1 §13); the combat delay's 16-bit steps with their signed clamps, and a click or drag
// setting it to the knob's start. Both panels are gui_draw_panel's style 0, the face colour with
// the light/dark frame, which never reads the panel's colour field. A difficulty outside 0-2,
// whose name the original read past its 12-byte copy of g_difficulty_names, and a NULL
// g_panel_last_button, which the original wrote through, are FATAL_PORT before the access (AD-9
// (l)). The texts and the names are the binary's (SJ DGROUP 116A-1253).
#include "game/shared/shared.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "game/world/world.h"

#include <stdint.h>
#include <string.h>

// Every memset below clears a local of its own size; the analyzer asks for Annex K's _s functions,
// which are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// SJ DGROUP 1176-1253: the file's name and the modes, the dialogs' files and texts, the menu's file
// and its eight replacement labels.
static const char str_prefs_dat[] = "prefs.dat";
static const char str_mode_r[] = "r";
static const char str_mode_w[] = "w";
static const char str_setdif[] = "setdif";
static const char str_set_difficulty_level[] = "SET DIFFICULTY LEVEL";
static const char str_cmbtdel[] = "cmbtdel";
static const char str_fast[] = "FAST";
static const char str_combat_speed[] = "COMBAT SPEED";
static const char str_slow[] = "SLOW";
static const char str_pref[] = "pref";
static const char str_music_on[] = "^MUSIC ON";
static const char str_sound_effects_on[] = "SOUND ^EFFECTS ON";
static const char str_button_anims_on[] = "BUTTON ^ANIMS ON";
static const char str_bars_to_numbers[] = "^BARS TO NUMBERS";
static const char str_music_off[] = "^MUSIC OFF";
static const char str_sound_effects_off[] = "SOUND ^EFFECTS OFF";
static const char str_numbers_to_bars[] = "NUMBERS TO ^BARS";
static const char str_button_anims_off[] = "BUTTON ^ANIMS OFF";

// SJ DGROUP 116A: the far pointers to 1184 "EASY", 1189 "MEDIUM" and 1190 "HARD".
enum { PREF_DIFFICULTIES = 3 };
static const char *const g_difficulty_names[PREF_DIFFICULTIES] = {"EASY", "MEDIUM", "HARD"};

// The difficulty dialog (0x400e2-0x403be): its box (4Bh, 1Eh)-(0FAh, 5Ah) and the name's
// (66h, 2Fh)-(87h, 37h); the panel (x + 2, y + 2), 4 smaller, flags 40h; the title at (x + 5,
// y + 0Ah), its tail "LEVEL" (the title + 0Fh, DGROUP 11ABh) at (x + 5, y + 14h), both in 21h; the
// name at (x + 1Eh, y + 14h) in 0Fh.
enum {
    PREF_DIF_X1 = 0x4B,
    PREF_DIF_Y1 = 0x1E,
    PREF_DIF_X2 = 0xFA,
    PREF_DIF_Y2 = 0x5A,
    PREF_NAME_X1 = 0x66,
    PREF_NAME_Y1 = 0x2F,
    PREF_NAME_X2 = 0x87,
    PREF_NAME_Y2 = 0x37,
    PREF_PANEL_OFF = 2,
    PREF_PANEL_LESS = 4,
    PREF_PANEL_FLAGS = 0x40,
    PREF_TEXT_COLOR = 0x21,
    PREF_TITLE_X = 5,
    PREF_TITLE_Y = 0x0A,
    PREF_TAIL = 0x0F,
    PREF_TAIL_Y = 0x14,
    PREF_NAME_X = 0x1E,
    PREF_NAME_COLOR = 0x0F,
    PREF_ID_EASY = 0x14,
    PREF_ID_DIF_EXIT = 0x17
};

// The speed dialog (0x403bf-0x4080f): its box (4Bh, 1Eh)-(0FAh, 64h); the texts at y + 0Ah, x +
// 0Ah, 37h and 8Ch; the slider 3EAh (type 2) at (x + 0Ah, y + 12h), 97h x 0Fh, flags 4, its record
// 0-96h with a knob 0Ah long; the steps of 5 clamped at 0 and 8Ch; the erase flag 8 and the
// dragging state bit 0; FASTER, SLOWER, EXIT.
enum {
    PREF_SPD_Y2 = 0x64,
    PREF_FAST_X = 0x0A,
    PREF_SPEED_X = 0x37,
    PREF_SLOW_X = 0x8C,
    PREF_SLIDER_ID = 0x3EA,
    PREF_SLIDER_TYPE = 2,
    PREF_SLIDER_X = 0x0A,
    PREF_SLIDER_Y = 0x12,
    PREF_SLIDER_W = 0x97,
    PREF_SLIDER_H = 0x0F,
    PREF_SLIDER_FLAGS = 0x0004,
    PREF_SLIDER_ERASE = 0x0008,
    PREF_SLIDER_DRAGGING = 0x0001,
    PREF_SLIDER_MAX = 0x96,
    PREF_KNOB = 0x0A,
    PREF_STEP = 5,
    PREF_DELAY_MAX = 0x8C,
    PREF_ID_FASTER = 0x14,
    PREF_ID_SLOWER = 0x15,
    PREF_ID_SPD_EXIT = 0x16
};

// The menu (0x40810-0x40b8a): the buttons' group 100, the eight cases of its jump table (0x40b8b)
// by offset from the first pref id, the relabelled ids 14h, 15h, 18h, 19h with their hotkeys M, E,
// B, A; the keys and events every loop reads; prefs_save's error code.
enum {
    PREF_GROUP = 100,
    PREF_MUSIC = 0,
    PREF_SOUND = 1,
    PREF_DIFFICULTY = 2,
    PREF_DELAYS = 3,
    PREF_BARS = 4,
    PREF_ANIMS = 5,
    PREF_SAVE = 6,
    PREF_EXIT = 7,
    PREF_ID_MUSIC = 0x14,
    PREF_ID_SOUND = 0x15,
    PREF_ID_BARS = 0x18,
    PREF_ID_ANIMS = 0x19,
    PREF_KEY_MUSIC = 0x4D,
    PREF_KEY_SOUND = 0x45,
    PREF_KEY_BARS = 0x42,
    PREF_KEY_ANIMS = 0x41,
    PREF_KEY_ESC = 0x1B,
    PREF_KEY_LEFT = -0x4B,
    PREF_KEY_RIGHT = -0x4D,
    PREF_EV_RIGHT_RELEASE = 4,
    PREF_ERROR_SAVE = 0x37
};

// A 16-bit word read as signed without C's implementation-defined conversion (inventory.c's
// inv_s16).
static int16_t pref_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// The original's 16-bit add, its wrap explicit (inventory.c's inv_add).
static int16_t pref_add(int16_t a, int16_t b)
{
    return pref_s16((uint16_t)((uint16_t)a + (uint16_t)b));
}

// The level's name of the difficulty dialog (0x4024b, 0x40340). AD-9 (l): a difficulty outside
// 0-2, whose name the original read past its 12-byte stack copy, is FATAL_PORT first.
static const char *pref_difficulty_name(void)
{
    if (g_prefs.difficulty < 0 || g_prefs.difficulty >= PREF_DIFFICULTIES) {
        proc_fatal(FATAL_PORT, 0, "prefs_difficulty_screen");
    }
    return g_difficulty_names[g_prefs.difficulty];
}

// FASTER, SLOWER and the arrow keys (0x40613-0x40689, 0x40734-0x407a4): the knob erased, the delay
// stepped in 16 bits and clamped on its own side only, by a signed compare, the knob set to it,
// the slider drawn again.
static void pref_step(GADGET *slider, GUI_SLIDER *rec, int16_t delta)
{
    slider->flags |= PREF_SLIDER_ERASE;
    gui_slider_draw(slider);
    int16_t delay = pref_add(g_prefs.combat_delay, delta);
    if (delta < 0 && delay < 0) {
        delay = 0;
    } else if (delta > 0 && delay > PREF_DELAY_MAX) {
        delay = PREF_DELAY_MAX;
    }
    g_prefs.combat_delay = delay;
    rec->knob_start = delay;
    rec->knob_end = pref_add(delay, PREF_KNOB);
    gui_slider_draw(slider);
}

// A toggle's label (0x409a3-0x40b0d): when_zero for a value of 0, else when_set; then the redraw.
static void pref_relabel(GADGET *pref, int16_t id, uint8_t value, const char *when_zero,
                         const char *when_set, int16_t hotkey)
{
    gui_button_set_label(pref, id, value == 0 ? when_zero : when_set, hotkey);
    screen_update_begin();
    gui_redraw_buttons(pref);
}

// v = 1 - (v != 0), the original's toggle (neg, sbb, inc).
static uint8_t pref_toggle(uint8_t v) { return v == 0 ? 1u : 0u; }

// Original: SJ prefs_load (OVL10:0000). The block zeroed whether or not prefs.dat opens, then at
// most its 8 bytes read: a short file leaves zeros where nothing was read (CP_103 C-1).
void prefs_load(PREFS *prefs)
{
    SJ_TRACE_FN();
    uint8_t bytes[PREFS_SIZE];
    memset(bytes, 0, sizeof bytes);
    FILEOBJ *f = file_open(str_prefs_dat, str_mode_r);
    if (f != NULL) {
        (void)file_read(f, bytes, PREFS_SIZE);
        file_close(f);
    }
    world_prefs_read(bytes, prefs);
}

// Original: SJ prefs_save (OVL10:007E). The 8 bytes into prefs.dat ("w"); error_exit(37h) when
// the file cannot be created.
void prefs_save(const PREFS *prefs)
{
    SJ_TRACE_FN();
    FILEOBJ *f = file_open(str_prefs_dat, str_mode_w);
    if (f == NULL) {
        error_exit(PREF_ERROR_SAVE);
    }
    uint8_t bytes[PREFS_SIZE];
    world_prefs_write(prefs, bytes);
    (void)file_write(f, bytes, PREFS_SIZE);
    file_close(f);
}

// Original: SJ prefs_difficulty_screen (OVL10:00E2). As CP_103 C-2: the layer before setdif.btn,
// the panel in style 0 (its colour field 0, never set and never read: 0x401bd-0x40204); a pass
// dispatches only with a code or g_gui_state; every nonzero result, EXIT included, redraws the
// name. btn_load never returns NULL, so the original's error_exit(62h) is dead and dropped (C-7).
// The event and the result start zeroed (C-8).
void prefs_difficulty_screen(void)
{
    SJ_TRACE_FN();
    RECT box = {PREF_DIF_X1, PREF_DIF_Y1, PREF_DIF_X2, PREF_DIF_Y2};
    RECT name = {PREF_NAME_X1, PREF_NAME_Y1, PREF_NAME_X2, PREF_NAME_Y2};
    mouse_hide();
    GFX_LAYER *layer = gfx_layer_save(box.x1, box.y1, box.x2, box.y2, NULL);
    GADGET *buttons = btn_load(str_setdif);
    const int16_t first_id = buttons->id; // the dispatch's default: btn_load never gives NULL (C-7)
    for (GADGET *g = buttons; g != NULL; g = g->next) {
        g->x = pref_add(g->x, box.x1);
        g->y = pref_add(g->y, box.y1);
    }
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = pref_add(box.x1, PREF_PANEL_OFF);
    panel.y = pref_add(box.y1, PREF_PANEL_OFF);
    panel.w = pref_add(pref_add(box.x2, (int16_t)-box.x1), -PREF_PANEL_LESS);
    panel.h = pref_add(pref_add(box.y2, (int16_t)-box.y1), -PREF_PANEL_LESS);
    panel.flags = PREF_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    text_draw_shadowed(pref_add(box.x1, PREF_TITLE_X), pref_add(box.y1, PREF_TITLE_Y),
                       PREF_TEXT_COLOR, str_set_difficulty_level);
    text_draw_shadowed(pref_add(box.x1, PREF_TITLE_X), pref_add(box.y1, PREF_TAIL_Y),
                       PREF_TEXT_COLOR, str_set_difficulty_level + PREF_TAIL);
    text_draw_shadowed(pref_add(box.x1, PREF_NAME_X), pref_add(box.y1, PREF_TAIL_Y),
                       PREF_NAME_COLOR, pref_difficulty_name());
    drawbuf_mark_dirty(&box);
    gui_dispatch(buttons, NULL, NULL, -1);
    gui_redraw_buttons(buttons);
    mouse_show();

    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int done = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
        }
        if (code == PREF_KEY_ESC || ev.type == PREF_EV_RIGHT_RELEASE) {
            break;
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, &res, &ev, first_id) != 0) {
            if (res.id == PREF_ID_DIF_EXIT) {
                done = 1;
            } else {
                g_prefs.difficulty = pref_add(res.id, -PREF_ID_EASY);
            }
            gfx_set_color(g_gui_color_face);
            mouse_hide();
            gfx_fill_rect(&name);
            text_draw_shadowed(pref_add(box.x1, PREF_NAME_X), pref_add(box.y1, PREF_TAIL_Y),
                               PREF_NAME_COLOR, pref_difficulty_name());
            drawbuf_mark_dirty(&name);
            mouse_show();
        }
        mouse_cursor_draw();
        drawbuf_present();
    }

    mouse_hide();
    gui_controls_free(buttons);
    gfx_layer_restore(layer);
    gfx_layer_free(layer);
    drawbuf_mark_dirty(&box);
    mouse_show();
    drawbuf_present();
}

// Original: SJ prefs_combat_speed_screen (OVL10:03BF). As CP_103 C-3: cmbtdel.btn moved, the last
// control after the walk; the layer; the panel in style 0 (its colour field face + 2, a dead store
// style 0 never reads, kept); the slider in a zeroed GADGET of colour 0, which gui_slider_draw
// reads under its track, chained after the last control. The arrow keys come before any dispatch
// and skip the pass's screen_update_end; the results are compared as unsigned words; after the
// slider's result the delay is the knob's start. btn_load never returns NULL, so error_exit(0CAh)
// is dropped (C-7); an empty file's bare GADGET is moved and the slider chained after it. The event
// and the result start zeroed (C-8).
void prefs_combat_speed_screen(void)
{
    SJ_TRACE_FN();
    RECT box = {PREF_DIF_X1, PREF_DIF_Y1, PREF_DIF_X2, PREF_SPD_Y2};
    mouse_hide();
    GADGET *buttons = btn_load(str_cmbtdel);
    GADGET *last = buttons;
    while (last->next != NULL) {
        last->x = pref_add(last->x, box.x1);
        last->y = pref_add(last->y, box.y1);
        last = last->next;
    }
    last->x = pref_add(last->x, box.x1);
    last->y = pref_add(last->y, box.y1);
    GFX_LAYER *layer = gfx_layer_save(box.x1, box.y1, box.x2, box.y2, NULL);
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = pref_add(box.x1, PREF_PANEL_OFF);
    panel.y = pref_add(box.y1, PREF_PANEL_OFF);
    panel.color = pref_add(g_gui_color_face, 2);
    panel.w = pref_add(pref_add(box.x2, (int16_t)-box.x1), -PREF_PANEL_LESS);
    panel.h = pref_add(pref_add(box.y2, (int16_t)-box.y1), -PREF_PANEL_LESS);
    panel.flags = PREF_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    int16_t text_y = pref_add(box.y1, PREF_TITLE_Y);
    text_draw_shadowed(pref_add(box.x1, PREF_FAST_X), text_y, PREF_TEXT_COLOR, str_fast);
    text_draw_shadowed(pref_add(box.x1, PREF_SPEED_X), text_y, PREF_TEXT_COLOR, str_combat_speed);
    text_draw_shadowed(pref_add(box.x1, PREF_SLOW_X), text_y, PREF_TEXT_COLOR, str_slow);
    GUI_SLIDER rec;
    memset(&rec, 0, sizeof rec);
    rec.min = 0;
    rec.max = PREF_SLIDER_MAX;
    rec.knob_start = g_prefs.combat_delay;
    rec.knob_end = pref_add(g_prefs.combat_delay, PREF_KNOB);
    GADGET slider;
    memset(&slider, 0, sizeof slider);
    slider.type = PREF_SLIDER_TYPE;
    slider.id = PREF_SLIDER_ID;
    slider.x = pref_add(box.x1, PREF_SLIDER_X);
    slider.y = pref_add(box.y1, PREF_SLIDER_Y);
    slider.w = PREF_SLIDER_W;
    slider.h = PREF_SLIDER_H;
    slider.flags |= PREF_SLIDER_FLAGS;
    slider.data = &rec;
    last->next = &slider;
    gui_draw_controls(buttons);
    drawbuf_mark_dirty(&box);
    mouse_show();
    screen_update_end();
    gui_dispatch(buttons, NULL, NULL, -1);

    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int done = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
        }
        if (code == PREF_KEY_ESC || ev.type == PREF_EV_RIGHT_RELEASE) {
            break;
        }
        if (code == PREF_KEY_LEFT) {
            pref_step(&slider, &rec, -PREF_STEP);
            continue; // 0x4064c: no screen_update_end
        }
        if (code == PREF_KEY_RIGHT) {
            pref_step(&slider, &rec, PREF_STEP);
            continue; // 0x4068e: no screen_update_end
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(buttons, &res, &ev, buttons->id) != 0) {
            switch ((uint16_t)res.id) {
            case PREF_ID_SPD_EXIT:
                done = 1;
                break;
            case PREF_ID_FASTER:
                pref_step(&slider, &rec, -PREF_STEP);
                break;
            case PREF_ID_SLOWER:
                pref_step(&slider, &rec, PREF_STEP);
                break;
            case PREF_SLIDER_ID:
                if ((slider.state & PREF_SLIDER_DRAGGING) != 0) {
                    while ((slider.state & PREF_SLIDER_DRAGGING) != 0) {
                        (void)input_get(&ev);
                        (void)gui_slider_handle(&slider, &res, &ev);
                    }
                    gui_dispatch(buttons, NULL, NULL, -1);
                }
                g_prefs.combat_delay = rec.knob_start; // 0x4072c, after a click or a drag
                break;
            default:
                break;
            }
        }
        screen_update_end();
    }

    mouse_hide();
    last->next = NULL;
    gui_controls_free(buttons);
    gfx_layer_restore(layer);
    gfx_layer_free(layer);
    drawbuf_mark_dirty(&box);
    mouse_show();
    drawbuf_present();
}

// Original: SJ prefs_screen (OVL10:0810). As CP_103 C-4: pref.btn linked after
// g_panel_last_button (AD-9 (l): NULL is FATAL_PORT first) and the screen's buttons dispatched
// with the first pref id as default; the opening relabels BARS only for hp_bars 1. A result of
// 32-bit value 100 picks its case by the unsigned word offset from the first pref id (the jump
// table at 0x40b8b), any offset past the eight doing nothing, and is always followed by a reset;
// any other value closes the menu with its id. ESC and a right release skip the pass's
// screen_update_end. btn_load never returns NULL, so error_exit(189h) is dropped (C-7). The event
// and the result start zeroed (C-8).
int16_t prefs_screen(void)
{
    SJ_TRACE_FN();
    GADGET *pref = btn_load(str_pref);
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "prefs_screen");
    }
    g_panel_last_button->next = pref;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    if (g_prefs.music == 0) {
        gui_button_set_label(pref, PREF_ID_MUSIC, str_music_on, PREF_KEY_MUSIC);
    }
    if (g_prefs.sound == 0) {
        gui_button_set_label(pref, PREF_ID_SOUND, str_sound_effects_on, PREF_KEY_SOUND);
    }
    if (g_prefs.button_anims == 0) {
        gui_button_set_label(pref, PREF_ID_ANIMS, str_button_anims_on, PREF_KEY_ANIMS);
    }
    if (g_prefs.hp_bars == 1) {
        gui_button_set_label(pref, PREF_ID_BARS, str_bars_to_numbers, PREF_KEY_BARS);
    }
    gui_redraw_buttons(pref);

    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t result = 0;
    int done = 0;
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
        }
        if (code == PREF_KEY_ESC || ev.type == PREF_EV_RIGHT_RELEASE) {
            break;
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, pref->id) != 0) {
            if (res.value != PREF_GROUP) {
                result = res.id;
                done = 1;
            } else {
                switch ((uint16_t)((uint16_t)res.id - (uint16_t)pref->id)) {
                case PREF_MUSIC:
                    g_prefs.music = pref_toggle(g_prefs.music);
                    if (g_prefs.music == 0) {
                        mel_music_stop(); // 0x409b7
                    }
                    pref_relabel(pref, PREF_ID_MUSIC, g_prefs.music, str_music_on, str_music_off,
                                 PREF_KEY_MUSIC);
                    break;
                case PREF_SOUND:
                    g_prefs.sound = pref_toggle(g_prefs.sound);
                    pref_relabel(pref, PREF_ID_SOUND, g_prefs.sound, str_sound_effects_on,
                                 str_sound_effects_off, PREF_KEY_SOUND);
                    break;
                case PREF_DIFFICULTY:
                    prefs_difficulty_screen();
                    break;
                case PREF_DELAYS:
                    prefs_combat_speed_screen();
                    break;
                case PREF_BARS:
                    g_prefs.hp_bars = pref_toggle(g_prefs.hp_bars);
                    pref_relabel(pref, PREF_ID_BARS, g_prefs.hp_bars, str_numbers_to_bars,
                                 str_bars_to_numbers, PREF_KEY_BARS);
                    break;
                case PREF_ANIMS:
                    g_prefs.button_anims = pref_toggle(g_prefs.button_anims);
                    pref_relabel(pref, PREF_ID_ANIMS, g_prefs.button_anims, str_button_anims_on,
                                 str_button_anims_off, PREF_KEY_ANIMS);
                    break;
                case PREF_SAVE:
                    prefs_save(&g_prefs);
                    break;
                case PREF_EXIT:
                    done = 1;
                    break;
                default:
                    break;
                }
                gui_dispatch(g_screen_buttons, NULL, NULL, -1); // 0x40b1c
            }
        }
        screen_update_end();
    }

    g_panel_last_button->next = NULL;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(pref);
    button_panel_redraw();
    return result;
}

// Original: SJ music_toggle_hotkey (CODE_058B:000D). With hotkey 0 (Ctrl+S) hit, the music
// toggled; turned off, the music stops (0x1591c) and the effects go off too, and turning the music
// on again leaves them off (GD-1.0.1 §13, kept).
void music_toggle_hotkey(void)
{
    SJ_TRACE_FN();
    if ((g_hotkeys_hit & 1u) != 0) {
        g_prefs.music = pref_toggle(g_prefs.music);
        if (g_prefs.music == 0) {
            mel_music_stop();
            g_prefs.sound = 0;
        }
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
