// [DR-1.0.1 #103] shared.prefs (TA-1.0.1.4 §4.7, §8, AD-9 (l); GD-1.0.1 RL-1, RL-4, AC-11, §13;
// coding plan CP_103 §4, D-9): game/shared's prefs_load, prefs_save, prefs_difficulty_screen,
// prefs_combat_speed_screen, prefs_screen and music_toggle_hotkey.
//
// Four suites. prefs always runs. Each case starts from the program image of every module it
// touches, a scratch installation (SCRATCH/<case>/game) of synthetic test data (PREF.BTN,
// SETDIF.BTN and CMBTDEL.BTN with the controls SJ_decomp's tools/fmt/btn.py -v lists for the
// sandbox's files, written field by field, and their variants; OPSF.MSH, an unpacked 150 x 143
// picture of its own) and a scratch current game (SCRATCH/<case>/current) holding the case's
// PREFS.DAT: not game data (REQ-1.0.1 NFR-7). Identity fonts, a 320 x 200 target filled with the
// pattern P and virtual time with an observer that pushes host events and takes snapshots.
// Pictures are checked against REF, a second buffer filled with P on which the case replays its
// own literal call script (the panel, its own btn_load chain moved, the texts, the slider, the
// labels set, button_panel_redraw; the GUI's primitives, which gui.* prove) with the offsets, ids,
// texts and colours of the disassembly (SJ_decomp work/xmatch/disasm_sj.txt 0x40000-0x40b8a,
// 0x158fd-0x15927; CP_103 C-1-C-6, D-2), never values taken from the code under test.
// prefs_sandbox reads SJPORT_GAME_DIR's three .BTN files and PREFS.DAT and skips without it;
// prefs_trace exists only under SJPORT_TRACE. Every case asserts the hand-off store empty first
// and clears it last.
//
// Built a second time with SHARED_PREFS_EXITS as test_shared_prefs_exits, whose prefs_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr.
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #375] PF-1-PF-5 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14, §13; coding plan CP_375
// §4): the call hook's record, set by start, holds every call Mel reports; a snapshot keeps its
// length. prefs_screen's MUSIC stops the music when it turns it off and only then; the Ctrl+S
// hotkey stops it at each turn off, and the effects go off with it for good.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "audio/audio.h"
#include "audio/audio_test.h" // [DR-1.0.1 #375]
#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
#define MS 1000000ULL
// The plan's event steps: 100 ms apart, far more than a pass of a screen takes, so each scripted
// event comes one step after the screen that reads it opened (CP_103 R-4).
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, N_UPDATE = 50, PREFS_N = 8 };

// Set-1 make codes of the keys the cases type.
enum {
    K_ESC = 0x01,
    K_Q = 0x10,
    K_W = 0x11,
    K_E = 0x12,
    K_Y = 0x15,
    K_CTRL = 0x1D,
    K_A = 0x1E,
    K_S = 0x1F,
    K_D = 0x20,
    K_F = 0x21,
    K_H = 0x23,
    K_L = 0x26,
    K_Z = 0x2C,
    K_X = 0x2D,
    K_B = 0x30,
    K_M = 0x32,
    K_LEFT = 0x4B,
    K_RIGHT = 0x4D
};

// The disassembly's places (CP_103 C-2-C-4): the difficulty box (4Bh, 1Eh)-(0FAh, 5Ah) and its
// name (66h, 2Fh)-(87h, 37h); the speed box (4Bh, 1Eh)-(0FAh, 64h) and its slider at (55h, 30h),
// 97h x 0Fh; OPSF at (0AAh, 4).
enum {
    BX = 0x4B,
    BY = 0x1E,
    DIF_X2 = 0xFA,
    DIF_Y2 = 0x5A,
    SPD_Y2 = 0x64,
    NAME_X1 = 0x66,
    NAME_Y1 = 0x2F,
    NAME_X2 = 0x87,
    NAME_Y2 = 0x37,
    SL_X = BX + 0x0A,
    SL_Y = BY + 0x12,
    SL_W = 0x97,
    SL_H = 0x0F,
    OPSF_X = 0xAA,
    OPSF_Y = 4,
    OPSF_W = 150,
    OPSF_H = 143
};

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    int exports;
} Fixture;

static Fixture fx;

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// OPSF.MSH of the plan: 150 x 143, unpacked, pixels 40h + (i mod 64), none 0.
static bool opsf_file(void)
{
    static uint8_t b[9 + OPSF_W * OPSF_H];
    memset(b, 0, sizeof b);
    b[4] = OPSF_W;
    b[6] = OPSF_H;
    for (int i = 0; i < OPSF_W * OPSF_H; i++) {
        b[9 + i] = (uint8_t)(0x40 + i % 64);
    }
    return put(fx.game, "OPSF.MSH", b, sizeof b) && content_set_installation(fx.game);
}

// A .BTN file written field by field (tests/gui/test_btn.c's way).
static uint8_t fb[4096];
static size_t fb_n;

static void b16(uint16_t v)
{
    fb[fb_n++] = (uint8_t)(v & 0xFF);
    fb[fb_n++] = (uint8_t)(v >> 8);
}

static void b32(uint32_t v)
{
    b16((uint16_t)(v & 0xFFFF));
    b16((uint16_t)(v >> 16));
}

// A button of the sandbox's files: place, size, state, navigation, hotkey, group, label.
typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group;
    const char *label;
} BtnRow;

// A type-1 control as btn.py -v lists the sandbox's: its GADGET (colour 01h, flags 0Bh, two stale
// far pointers), the 36-byte record (navigation, hotkey, group, label pointer, colour 21h, hot
// colour 10h, font 1) and the label.
static void b_button(const BtnRow *b)
{
    b16(b->id);
    b16(1);
    b16(b->x);
    b16(b->y);
    b16(b->w);
    b16(b->h);
    b16(0x01);
    b16(0x0B);
    b16(b->state);
    b32(0x24D90006u);
    b32(0x24DD0006u);
    for (int i = 0; i < 4; i++) {
        b16(b->nav[i]);
    }
    b16(b->hotkey);
    b16(b->group);
    b32(0x24DC0006u);
    b16(0x21);
    b16(0);
    b16(0x10);
    b16(0);
    b16(1);
    b16(0);
    b16(0);
    b16(0);
    b32(0);
    size_t n = strlen(b->label);
    b16((uint16_t)n);
    memcpy(fb + fb_n, b->label, n);
    fb_n += n;
}

// SJ_decomp tools/fmt/btn.py -v of the sandbox's ART files.
static const BtnRow PREF[8] = {
    {20, 177, 33, 140, 8, 7, {24, 21, 20, 20}, 'M', 100, "^MUSIC OFF"},
    {21, 177, 45, 140, 8, 5, {20, 22, 21, 21}, 'E', 100, "SOUND ^EFFECTS OFF"},
    {22, 177, 57, 140, 8, 5, {21, 23, 22, 22}, 'L', 100, "SET DIFFICULTY ^LEVEL"},
    {23, 177, 69, 140, 8, 5, {22, 24, 23, 23}, 'D', 100, "SET COMBAT ^DELAYS"},
    {24, 177, 81, 140, 8, 5, {23, 25, 24, 24}, 'B', 100, "NUMBERS TO ^BARS"},
    {25, 177, 93, 140, 8, 5, {24, 26, 25, 25}, 'A', 100, "BUTTON ^ANIMS OFF"},
    {26, 177, 105, 140, 8, 5, {25, 27, 26, 26}, 'S', 100, "^SAVE PREFERENCES"},
    {27, 177, 117, 140, 8, 5, {26, 20, 27, 27}, 'X', 100, "E^XIT PREFERENCES MENU"}};
static const BtnRow SETDIF[4] = {{20, 10, 30, 35, 20, 7, {20, 20, 23, 21}, 'E', 101, "^EASY"},
                                 {21, 49, 30, 35, 20, 5, {21, 21, 20, 22}, 'M', 101, "^MEDIUM"},
                                 {22, 88, 30, 35, 20, 5, {22, 22, 21, 23}, 'H', 101, "^HARD"},
                                 {23, 127, 30, 35, 20, 5, {23, 23, 22, 20}, 'X', 101, "E^XIT"}};
static const BtnRow CMBTDEL[3] = {{20, 30, 40, 35, 20, 7, {20, 20, 22, 21}, 'F', 100, "^FASTER"},
                                  {21, 69, 40, 35, 20, 5, {21, 21, 20, 22}, 'S', 100, "^SLOWER"},
                                  {22, 108, 40, 35, 20, 5, {22, 22, 21, 20}, 'X', 100, "E^XIT"}};

// The variants' extra buttons (ids given per variant), hotkeys Y, Z, Q, group 99, 28 x 6 at
// (6 + 33i, 2) inside the dialogs' boxes.
static bool btn_file(const char *file, const BtnRow *rows, size_t n, const uint16_t *extra,
                     size_t n_extra)
{
    static const uint16_t keys[3] = {'Y', 'Z', 'Q'};
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i]);
    }
    for (size_t i = 0; i < n_extra && i < COUNT(keys); i++) {
        BtnRow b;
        memset(&b, 0, sizeof b);
        b.id = extra[i];
        b.x = (uint16_t)(6 + 33 * i);
        b.y = 2;
        b.w = 28;
        b.h = 6;
        b.state = 5;
        b.hotkey = keys[i];
        b.group = 99;
        b.label = "^EE";
        b_button(&b);
    }
    return put(fx.game, file, fb, fb_n) && content_set_installation(fx.game);
}

#ifndef SHARED_PREFS_EXITS
// An empty .BTN file: btn_load gives one bare GADGET.
static bool btn_empty(const char *file)
{
    return put(fx.game, file, fb, 0) && content_set_installation(fx.game);
}

// The current game's PREFS.DAT: n bytes.
static bool prefs_file(const uint8_t *bytes, size_t n)
{
    return put(fx.current, "PREFS.DAT", bytes, n);
}
#endif

// [DR-1.0.1 #375] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_375 D-1): every call
// Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start clears it
// and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown", "play <n>",
// "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
enum { REC_MAX = 4096 };
static AudioCall g_rec[REC_MAX];
static int g_rec_n;

static void rec_hook(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (g_rec_n < REC_MAX) {
        g_rec[g_rec_n] = *call;
    }
    g_rec_n++;
}

static void rec_start(void)
{
    g_rec_n = 0;
    audio_test_set_call_hook(rec_hook, NULL);
}

#ifndef SHARED_PREFS_EXITS
static const char *rec_slice(int from, int to)
{
    static char text[REC_MAX * 14 + 1];
    static const char *const names[] = {"init", "shutdown", "play", "stop", "sound"};
    size_t n = 0;
    text[0] = '\0';
    for (int i = from < 0 ? 0 : from; i < to && i < REC_MAX; i++) {
        const AudioCall *c = &g_rec[i];
        const char *sep = n == 0 ? "" : " ";
        int k = c->kind == AUDIO_CALL_MUSIC_PLAY || c->kind == AUDIO_CALL_SOUND_PLAY
                    ? snprintf(text + n, sizeof text - n, "%s%s %d", sep, names[c->kind], c->number)
                    : snprintf(text + n, sizeof text - n, "%s%s", sep, names[c->kind]);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            break;
        }
        n += (size_t)k;
    }
    return text;
}

static const char *rec_text(void) { return rec_slice(0, g_rec_n); }
#endif

// Every module the functions touch at its program image, virtual time at 0 without an observer.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    // [DR-1.0.1 #126] g_party is game/world's from C5: world_reset right before shared_reset,
    // app_start's order (TA-1.0.1.5 §4.6; CP_126 D-8).
    world_reset();
    shared_reset();
    util_reset();
    rec_start(); // [DR-1.0.1 #375] the record cleared and the hook set
    return true;
}

// The case's folders rebuilt from nothing with the plan's test data: the installation, the save
// folder and the current game (no PREFS.DAT).
static bool setup(const char *leaf)
{
    if (!start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.game) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    return opsf_file() && btn_file("PREF.BTN", PREF, COUNT(PREF), NULL, 0) &&
           btn_file("SETDIF.BTN", SETDIF, COUNT(SETDIF), NULL, 0) &&
           btn_file("CMBTDEL.BTN", CMBTDEL, COUNT(CMBTDEL), NULL, 0);
}

#ifndef SHARED_PREFS_EXITS
// g_prefs set field by field.
static void prefs_set(uint8_t music, uint8_t sound, uint8_t anims, uint8_t bars, int16_t difficulty,
                      int16_t delay)
{
    g_prefs.music = music;
    g_prefs.sound = sound;
    g_prefs.button_anims = anims;
    g_prefs.hp_bars = bars;
    g_prefs.difficulty = difficulty;
    g_prefs.combat_delay = delay;
}

// *p holds exactly these fields, else the difference on stderr.
static bool prefs_are(const PREFS *p, uint8_t music, uint8_t sound, uint8_t anims, uint8_t bars,
                      int16_t difficulty, int16_t delay)
{
    bool ok = p->music == music && p->sound == sound && p->button_anims == anims &&
              p->hp_bars == bars && p->difficulty == difficulty && p->combat_delay == delay;
    if (!ok) {
        fprintf(stderr, "prefs {%d,%d,%d,%d,%d,%d}, want {%d,%d,%d,%d,%d,%d}\n", p->music, p->sound,
                p->button_anims, p->hp_bars, p->difficulty, p->combat_delay, music, sound, anims,
                bars, difficulty, delay);
    }
    return ok;
}
#endif

// --------------------------------------------------------------------------- fonts and targets

// Identity fonts (gui.controls): a glyph's rows are its character's code, MSB the left column.
static FONT *font_make(uint8_t height, uint8_t advance)
{
    size_t size = 98 + (size_t)96 * height;
    uint8_t *b = calloc(size, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = height;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = (uint8_t)(advance - 1);
        for (int r = 0; r < height; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static FONT *f_tiny, *f_normal, *f_large, *f_caller;

static void fonts_once(void)
{
    if (f_tiny == NULL) {
        f_tiny = font_make(5, 9);
        f_normal = font_make(6, 5);
        f_large = font_make(7, 9);
        f_caller = font_make(6, 4);
    }
}

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static DRAWBUF *tgt;
#ifndef SHARED_PREFS_EXITS
static DRAWBUF *ref; // REF: only the cases that compare pictures draw it
#endif

static DRAWBUF *buffer_p(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (b == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = pat(x, y);
        }
    }
    return b;
}

// The screen of D-9: REF, then the target (current), the GUI colours 11h, 22h, 33h, a present
// mouse hidden once.
static void screen(void)
{
    fonts_once();
#ifndef SHARED_PREFS_EXITS
    ref = buffer_p();
#endif
    tgt = buffer_p();
    drawbuf_select(tgt);
    g_font = f_caller;
    g_font_tiny = f_tiny;
    g_font_normal = f_normal;
    g_font_large = f_large;
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_mouse_x = 300;
    g_mouse_y = 190;
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
}

// ------------------------------------------------------------------------- the time observer

// Host events pushed and snapshots taken at their times.
typedef enum { A_PUSH, A_SNAP } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    HostInput in;
    int n;
    bool done;
} Action;

static Action acts[256];
static int acts_n;

enum { LABEL_LEN = 32 };

// A snapshot, its fields in the analyzer's padding order.
typedef struct Snap {
    GADGET *link; // g_panel_last_button->next, NULL without a last button; compared, never read
    size_t live;
    int n_labels;
    int tick_calls; // [DR-1.0.1 #138] the test tick handler's calls so far (DIF-8)
    int16_t default_id;
    uint16_t gui_state;
    int16_t link_id;
    PREFS prefs;
    int16_t hotkeys[PREFS_N];
    int16_t anim_frame; // [DR-1.0.1 #138] snap_anim's frame, -1 without one
    int rec;            // [DR-1.0.1 #375] g_rec_n
    bool taken;
    bool cursor_drawn; // [DR-1.0.1 #138] the cursor's save-under is valid (draw_test_cursor)
    char labels[PREFS_N][LABEL_LEN];
    uint8_t tgt[SCREEN];
    uint8_t scr[SCREEN]; // [DR-1.0.1 #138] the last presented picture (host_screen)
} Snap;

static Snap snaps[6];

// [DR-1.0.1 #138] The animation whose frame a snapshot records (PS-14); the calls of the test tick
// handler (DIF-8).
static const MDA_ANIM *snap_anim;
static int tick_calls;

static void snap_take(Snap *s)
{
    s->taken = true;
    memcpy(s->tgt, g_drawbuf_current->bits, SCREEN);
    // [DR-1.0.1 #138]
    memcpy(s->scr, host_screen(), SCREEN);
    DrawTestCursor c;
    draw_test_cursor(&c);
    s->cursor_drawn = c.save_valid != 0;
    s->anim_frame = snap_anim != NULL ? snap_anim->frame : -1;
    s->tick_calls = tick_calls;
    s->rec = g_rec_n; // [DR-1.0.1 #375]
    s->prefs = g_prefs;
    s->default_id = g_gui_default_id;
    s->gui_state = g_gui_state;
    s->link = g_panel_last_button != NULL ? g_panel_last_button->next : NULL;
    s->link_id = s->link != NULL ? s->link->id : -1;
    s->live = mem_test_live();
    s->n_labels = 0;
    for (const GADGET *g = s->link; g != NULL && s->n_labels < PREFS_N; g = g->next) {
        const GUI_BUTTON *b = g->data;
        snprintf(s->labels[s->n_labels], LABEL_LEN, "%s",
                 b != NULL && b->label != NULL ? (const char *)b->label : "(null)");
        s->hotkeys[s->n_labels] = b != NULL ? b->hotkey : -1;
        s->n_labels++;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done || a->at > now) {
            continue;
        }
        if (a->kind == A_PUSH) {
            a->done = host_push_input(&a->in);
        } else {
            snap_take(&snaps[a->n]);
            a->done = true;
        }
    }
}

static Action *act_new(uint64_t at, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    a->kind = kind;
    return a;
}

static void push(uint64_t at, HostInput in) { act_new(at, A_PUSH)->in = in; }

// A key's make and break.
static void key_ext(uint64_t at, uint8_t scan, bool extended)
{
    HostInput make = {HOST_KEY, scan, extended, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, extended, false, 0, 0, 0, 0};
    push(at, make);
    push(at, brk);
}

static void key(uint64_t at, uint8_t scan) { key_ext(at, scan, false); }
#ifndef SHARED_PREFS_EXITS
static void arrow(uint64_t at, uint8_t scan) { key_ext(at, scan, true); }
#endif

// A screen case: the screen, the observer at time 0.
static void scr_case(void)
{
    screen();
    acts_n = 0;
    snap_anim = NULL; // [DR-1.0.1 #138]
    for (size_t i = 0; i < COUNT(snaps); i++) {
        snaps[i].taken = false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

#ifndef SHARED_PREFS_EXITS
// The screen's buttons of D-9 at y 130 inside OPSF's area: 30h Q and 31h W in group 99, and with
// extra 1Ch Y and 13h Z in group 100; g_screen_buttons the first, g_panel_last_button the last.
static GADGET *panel_make(bool extra)
{
    static const int16_t ids[4] = {0x30, 0x31, 0x1C, 0x13};
    static const int16_t groups[4] = {99, 99, 100, 100};
    static const int16_t keys[4] = {'Q', 'W', 'Y', 'Z'};
    static const char *const labels[4] = {"^Q", "^W", "^Y", "^Z"};
    GADGET *first = NULL;
    GADGET *last = NULL;
    for (int i = 0; i < (extra ? 4 : 2); i++) {
        GADGET *g = gui_button_create(ids[i], groups[i], (int16_t)(175 + 35 * i), 130, 28, 10,
                                      keys[i], labels[i]);
        if (g == NULL) {
            exit(98);
        }
        if (last == NULL) {
            first = g;
        } else {
            last->next = g;
        }
        last = g;
    }
    g_screen_buttons = first;
    g_panel_last_button = last;
    return first;
}
#endif

#ifdef SHARED_PREFS_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

#define EXIT_CASE(leaf)                                                                            \
    do {                                                                                           \
        ASSERT_TRUE(setup(leaf));                                                                  \
        scr_case();                                                                                \
    } while (0)

// X-1: prefs_save with the current game's folder removed: error_exit(37h).
UTEST(prefs_exit, X_1_save_fails)
{
    EXIT_CASE("x1");
    ASSERT_TRUE(host_remove_tree(fx.current));
    prefs_save(&g_prefs);
    exit(99);
}

// X-2, X-3: the difficulty dialog opened at difficulty 3 and -1.
UTEST(prefs_exit, X_2_difficulty_3)
{
    EXIT_CASE("x2");
    g_prefs.difficulty = 3;
    prefs_difficulty_screen();
    exit(99);
}

UTEST(prefs_exit, X_3_difficulty_minus_1)
{
    EXIT_CASE("x3");
    g_prefs.difficulty = -1;
    prefs_difficulty_screen();
    exit(99);
}

// X-4: SETDIF with an extra button 18h (Y), pressed from 0: the difficulty becomes 4.
UTEST(prefs_exit, X_4_difficulty_id_18)
{
    EXIT_CASE("x4");
    static const uint16_t extra[1] = {0x18};
    ASSERT_TRUE(btn_file("SETDIF.BTN", SETDIF, COUNT(SETDIF), extra, 1));
    g_prefs.difficulty = 0;
    key(STEP(1), K_Y);
    key(STEP(2), K_X);
    prefs_difficulty_screen();
    exit(99);
}

// X-5: the menu with g_panel_last_button NULL.
UTEST(prefs_exit, X_5_no_last_button)
{
    EXIT_CASE("x5");
    g_screen_buttons = NULL;
    g_panel_last_button = NULL;
    key(STEP(1), K_X);
    (void)prefs_screen();
    exit(99);
}

#else

// ------------------------------------------------------------------------------ the hand-off store

#define NAMES_MAX 64
#define NAME_LEN 16

typedef struct Names {
    char items[NAMES_MAX][NAME_LEN];
    size_t count;
} Names;

static bool collect_name(const char *name, HostPathKind kind, void *ctx)
{
    Names *names = ctx;
    (void)kind;
    if (names->count == NAMES_MAX || strlen(name) >= NAME_LEN) {
        return false;
    }
    snprintf(names->items[names->count++], NAME_LEN, "%s", name);
    return true;
}

// The store's named entries, exported into a fresh folder of the case.
static bool handoff_names(Names *names)
{
    char folder[PATH_LEN];
    snprintf(folder, sizeof folder, "%s/handoff_%d", fx.root, fx.exports++);
    memset(names, 0, sizeof *names);
    return files_handoff_export(folder) && host_list_folder(folder, collect_name, names);
}

static bool handoff_empty(void)
{
    Names names;
    return handoff_names(&names) && names.count == 0;
}

static bool handoff_clear(void)
{
    Names names;
    if (!handoff_names(&names)) {
        return false;
    }
    for (size_t i = 0; i < names.count; i++) {
        files_unlink(names.items[i]);
    }
    return handoff_empty();
}

#define CASE_BEGIN(name)                                                                           \
    do {                                                                                           \
        ASSERT_TRUE(setup(name));                                                                  \
        ASSERT_TRUE(handoff_empty());                                                              \
    } while (0)
#define CASE_END() EXPECT_TRUE(handoff_clear())

#define SCR_CASE(leaf)                                                                             \
    do {                                                                                           \
        CASE_BEGIN(leaf);                                                                          \
        scr_case();                                                                                \
    } while (0)

// ------------------------------------------------------------------------------- more input

static void button(uint64_t at, uint8_t which, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, which, x, y, 0};
    push(at, in);
}

// A left click: press and release queued together, read in two passes.
static void click(uint64_t at, int16_t x, int16_t y)
{
    button(at, 0, true, x, y);
    button(at, 0, false, x, y);
}

static void move(uint64_t at, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    push(at, in);
}

// A right release, the screens' type-4 event.
static void right_release(uint64_t at) { button(at, 1, false, 10, 10); }

static void snap(uint64_t at, int n)
{
    snaps[n].taken = false;
    act_new(at, A_SNAP)->n = n;
}

// The current game's PREFS.DAT is exactly want[0..n-1].
static bool file_is(const uint8_t *want, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/PREFS.DAT", fx.current);
    size_t got = 0;
    uint8_t *bytes = host_load_file(path, &got);
    bool ok = bytes != NULL && got == n && memcmp(bytes, want, n) == 0;
    if (!ok) {
        fprintf(stderr, "PREFS.DAT (%zu bytes):", bytes != NULL ? got : (size_t)0);
        for (size_t i = 0; bytes != NULL && i < got; i++) {
            fprintf(stderr, " %02X", bytes[i]);
        }
        fprintf(stderr, "\n");
    }
    if (bytes != NULL) {
        host_free(bytes);
    }
    return ok;
}

// ----------------------------------------------------------------------------------------- REF

// The font REF's script has left current, as the target's calls leave theirs (a button's label
// sets its own font and keeps it current: gui_button_draw_label).
static FONT *ref_font;

// A fresh REF: P, and the caller's font of D-9 current.
static void ref_p(void)
{
    for (int i = 0; i < SCREEN; i++) {
        ref->bits[i] = pat(i % W, i / W);
    }
    ref_font = f_caller;
}

// REF selected with its script's font; returns the target's font for ref_end.
static FONT *ref_begin(void)
{
    FONT *keep = g_font;
    drawbuf_select(ref);
    g_font = ref_font;
    return keep;
}

static void ref_end(FONT *keep)
{
    ref_font = g_font;
    g_font = keep;
    drawbuf_select(tgt);
}

static bool is_p(const uint8_t *bits)
{
    for (int i = 0; i < SCREEN; i++) {
        if (bits[i] != pat(i % W, i / W)) {
            fprintf(stderr, "(%d, %d) is %02X, not P\n", i % W, i / W, bits[i]);
            return false;
        }
    }
    return true;
}

// bits against REF over (x1, y1)-(x2, y2), the first difference on stderr.
static bool same_in(const uint8_t *bits, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            int i = y * W + x;
            if (bits[i] != ref->bits[i]) {
                fprintf(stderr, "first difference at (%d, %d): %02X, REF %02X\n", x, y, bits[i],
                        ref->bits[i]);
                return false;
            }
        }
    }
    return true;
}

static bool same_as_ref(const uint8_t *bits) { return same_in(bits, 0, 0, W - 1, H - 1); }

// Two pictures equal over (x1, y1)-(x2, y2).
static bool same_between(const uint8_t *a, const uint8_t *b, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        if (memcmp(a + y * W + x1, b + y * W + x1, (size_t)(x2 - x1 + 1)) != 0) {
            fprintf(stderr, "pictures differ in row %d\n", y);
            return false;
        }
    }
    return true;
}

// The slider's region: its track with the frame around it.
static bool same_slider(const uint8_t *bits)
{
    return same_in(bits, SL_X - 2, SL_Y - 2, SL_X + SL_W + 1, SL_Y + SL_H + 1);
}

// A .BTN chain moved by (dx, dy), as the dialogs move theirs.
static GADGET *ref_btn_moved(const char *name, int16_t dx, int16_t dy)
{
    GADGET *chain = btn_load(name);
    for (GADGET *g = chain; g != NULL; g = g->next) {
        g->x = (int16_t)(g->x + dx);
        g->y = (int16_t)(g->y + dy);
    }
    return chain;
}

// What the difficulty dialog draws at its opening (0x401bd-0x40288): the panel (4Dh, 20h) ABh x
// 38h, flags 40h, in style 0 (the face colour; its colour field is never read); the title and
// "LEVEL" in 21h at (50h, 28h) and (50h, 32h); the name in 0Fh at (69h, 32h); SETDIF moved by (4Bh,
// 1Eh), drawn with gui_redraw_buttons. Into the current REF picture; the chain's states set per id
// (0: as the file).
static void ref_dif(const char *name, const int16_t *states)
{
    FONT *keep = ref_begin();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0x4D;
    panel.y = 0x20;
    panel.w = 0xAB;
    panel.h = 0x38;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    text_draw_shadowed(0x50, 0x28, 0x21, "SET DIFFICULTY LEVEL");
    text_draw_shadowed(0x50, 0x32, 0x21, "LEVEL");
    text_draw_shadowed(0x69, 0x32, 0x0F, name);
    GADGET *b = ref_btn_moved("setdif", BX, BY);
    int i = 0;
    for (GADGET *g = b; g != NULL; g = g->next, i++) {
        if (states != NULL && states[i] != 0) {
            g->state = (uint16_t)states[i];
        }
    }
    gui_redraw_buttons(b);
    gui_controls_free(b);
    ref_end(keep);
}

// The name's redraw (0x40312-0x40362): the area in the face colour, the name in 0Fh.
static void ref_name(const char *name)
{
    FONT *keep = ref_begin();
    RECT r = {NAME_X1, NAME_Y1, NAME_X2, NAME_Y2};
    gfx_set_color(0x22);
    gfx_fill_rect(&r);
    text_draw_shadowed(0x69, 0x32, 0x0F, name);
    ref_end(keep);
}

// The speed dialog's REF: its slider and record kept for the steps.
static GUI_SLIDER ref_rec;
static GADGET ref_slider;

// What the speed dialog draws at its opening (0x4047f-0x405a1): the panel (4Dh, 20h) ABh x 42h,
// flags 40h, in style 0 (the face colour; its colour field face + 2 is never read); FAST, COMBAT
// SPEED, SLOW in 21h at y 28h, x 55h, 82h, 0D7h; the slider 3EAh at (55h, 30h) 97h x 0Fh, colour 0,
// flags 4, record 0-96h with the knob delay to delay + 0Ah, chained after CMBTDEL moved by (4Bh,
// 1Eh); gui_draw_controls. Into the current REF picture.
static void ref_spd(int16_t delay)
{
    FONT *keep = ref_begin();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = 0x4D;
    panel.y = 0x20;
    panel.w = 0xAB;
    panel.h = 0x42;
    panel.color = 0x24;
    panel.flags = 0x40;
    gui_draw_panel(&panel, 0);
    text_draw_shadowed(0x55, 0x28, 0x21, "FAST");
    text_draw_shadowed(0x82, 0x28, 0x21, "COMBAT SPEED");
    text_draw_shadowed(0xD7, 0x28, 0x21, "SLOW");
    memset(&ref_rec, 0, sizeof ref_rec);
    ref_rec.max = 0x96;
    ref_rec.knob_start = delay;
    ref_rec.knob_end = (int16_t)(delay + 0x0A);
    memset(&ref_slider, 0, sizeof ref_slider);
    ref_slider.id = 0x3EA;
    ref_slider.type = 2;
    ref_slider.x = SL_X;
    ref_slider.y = SL_Y;
    ref_slider.w = SL_W;
    ref_slider.h = SL_H;
    ref_slider.flags = 4;
    ref_slider.data = &ref_rec;
    GADGET *b = ref_btn_moved("cmbtdel", BX, BY);
    GADGET *last = b;
    while (last->next != NULL) {
        last = last->next;
    }
    last->next = &ref_slider;
    gui_draw_controls(b);
    last->next = NULL;
    gui_controls_free(b);
    ref_end(keep);
}

// A step's redraw of the slider (0x40613-0x40647): the knob erased, then drawn at delay.
static void ref_step(int16_t delay)
{
    FONT *keep = ref_begin();
    ref_slider.flags |= 8;
    gui_slider_draw(&ref_slider);
    ref_rec.knob_start = delay;
    ref_rec.knob_end = (int16_t)(delay + 0x0A);
    gui_slider_draw(&ref_slider);
    ref_end(keep);
}

// The menu's REF: the screen's buttons as panel_make makes them, drawn on P, then PREF with labels
// (NULL: the file's) and states (0: the file's), drawn with gui_redraw_buttons (0x408e2).
static void ref_menu(bool extra, const char *const *labels, const int16_t *states)
{
    ref_p();
    FONT *keep = ref_begin();
    GADGET *saved_first = g_screen_buttons;
    GADGET *saved_last = g_panel_last_button;
    GADGET *panel = panel_make(extra);
    gui_draw_controls(panel);
    GADGET *pref = btn_load("pref");
    int i = 0;
    for (GADGET *g = pref; g != NULL; g = g->next, i++) {
        GUI_BUTTON *b = g->data;
        if (labels != NULL && labels[i] != NULL) {
            gui_button_set_label(pref, g->id, labels[i], b->hotkey);
        }
        if (states != NULL && states[i] != 0) {
            g->state = (uint16_t)states[i];
        }
    }
    gui_redraw_buttons(pref);
    gui_controls_free(pref);
    gui_controls_free(panel);
    g_screen_buttons = saved_first;
    g_panel_last_button = saved_last;
    ref_end(keep);
}

// The menu's exit on REF (0x40b7f): the screen's buttons drawn on P, then button_panel_redraw.
static void ref_menu_exit(bool extra)
{
    ref_p();
    FONT *keep = ref_begin();
    GADGET *saved_first = g_screen_buttons;
    GADGET *saved_last = g_panel_last_button;
    GADGET *panel = panel_make(extra);
    gui_draw_controls(panel);
    button_panel_redraw();
    gui_controls_free(panel);
    g_screen_buttons = saved_first;
    g_panel_last_button = saved_last;
    ref_end(keep);
}

// The pref buttons' region: (177, 33)-(317, 125) with their frames.
static bool same_pref(const uint8_t *bits) { return same_in(bits, 176, 32, 318, 126); }

// ------------------------------------------------------------------------------- the file

// LD-1: no PREFS.DAT and g_prefs prefilled nonzero: all zero.
UTEST(prefs, LD_1_missing)
{
    CASE_BEGIN("ld1");
    prefs_set(9, 9, 9, 9, 99, 99);
    prefs_load(&g_prefs);
    EXPECT_TRUE(prefs_are(&g_prefs, 0, 0, 0, 0, 0, 0));
    CASE_END();
}

// LD-2: 01-08 decodes field by field.
UTEST(prefs, LD_2_fields)
{
    CASE_BEGIN("ld2");
    static const uint8_t bytes[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    ASSERT_TRUE(prefs_file(bytes, 8));
    PREFS p;
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 1, 2, 3, 4, 0x0605, 0x0807));
    CASE_END();
}

// LD-3: 0 bytes, 3 bytes and 9 bytes: zeros where nothing was read; the first 8 of 9.
UTEST(prefs, LD_3_lengths)
{
    CASE_BEGIN("ld3");
    static const uint8_t nine[9] = {9, 10, 11, 12, 13, 14, 15, 16, 17};
    PREFS p;
    ASSERT_TRUE(prefs_file(nine, 0));
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 0, 0, 0, 0, 0, 0));
    ASSERT_TRUE(prefs_file(nine, 3));
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 9, 10, 11, 0, 0, 0));
    ASSERT_TRUE(prefs_file(nine, 9));
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 9, 10, 11, 12, 0x0E0D, 0x100F));
    CASE_END();
}

// LD-4: PREFS.DAT only in the installation and the save folder: the current game's is read (rule
// 2), so all zero.
UTEST(prefs, LD_4_current_game_only)
{
    CASE_BEGIN("ld4");
    static const uint8_t bytes[8] = {1, 1, 1, 1, 2, 0, 50, 0};
    ASSERT_TRUE(put(fx.game, "PREFS.DAT", bytes, 8));
    ASSERT_TRUE(content_set_installation(fx.game));
    ASSERT_TRUE(put(fx.save, "PREFS.DAT", bytes, 8));
    PREFS p;
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 0, 0, 0, 0, 0, 0));
    // The oracle can fail: the same bytes in the current game are read.
    ASSERT_TRUE(prefs_file(bytes, 8));
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 1, 1, 1, 1, 2, 50));
    CASE_END();
}

// SV-1: {1,0,1,0,2,140} over an existing 10-byte file: exactly the 8 bytes; g_prefs unchanged.
UTEST(prefs, SV_1_write)
{
    CASE_BEGIN("sv1");
    static const uint8_t old[10] = {0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA};
    ASSERT_TRUE(prefs_file(old, 10));
    prefs_set(1, 0, 1, 0, 2, 140);
    prefs_save(&g_prefs);
    static const uint8_t want[8] = {0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x8C, 0x00};
    EXPECT_TRUE(file_is(want, 8));
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 0, 1, 0, 2, 140));
    CASE_END();
}

// SV-2: difficulty -1 and delay -32768: FF FF 00 80; the round trip gives the same.
UTEST(prefs, SV_2_round_trip)
{
    CASE_BEGIN("sv2");
    prefs_set(0xFF, 7, 0, 2, -1, -32768);
    prefs_save(&g_prefs);
    static const uint8_t want[8] = {0xFF, 0x07, 0x00, 0x02, 0xFF, 0xFF, 0x00, 0x80};
    EXPECT_TRUE(file_is(want, 8));
    PREFS p;
    memset(&p, 0, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 0xFF, 7, 0, 2, -1, -32768));
    CASE_END();
}

// --------------------------------------------------------------------------------- the hotkey

// HOT-1: bit 0 clear (hit 0, then 2): nothing changes.
UTEST(prefs, HOT_1_not_hit)
{
    CASE_BEGIN("hot1");
    prefs_set(1, 1, 5, 6, 7, 8);
    g_hotkeys_hit = 0;
    music_toggle_hotkey();
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 5, 6, 7, 8));
    g_hotkeys_hit = 2;
    music_toggle_hotkey();
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 5, 6, 7, 8));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] PF-3: not hit, no stop
    CASE_END();
}

// HOT-2: hit 1 from music 1, sound 1: 0, 0; again: 1, 0 (the effects stay off: GD §13).
UTEST(prefs, HOT_2_toggle_twice)
{
    CASE_BEGIN("hot2");
    prefs_set(1, 1, 5, 6, 7, 8);
    g_hotkeys_hit = 1;
    music_toggle_hotkey();
    EXPECT_TRUE(prefs_are(&g_prefs, 0, 0, 5, 6, 7, 8));
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375] PF-4: turned off, the music stopped
    music_toggle_hotkey();
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 0, 5, 6, 7, 8));
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375] PF-4: turned on, no stop
    CASE_END();
}

// HOT-3: hit 3 from music 0, sound 1: music 1, sound kept.
UTEST(prefs, HOT_3_on_keeps_sound)
{
    CASE_BEGIN("hot3");
    prefs_set(0, 1, 5, 6, 7, 8);
    g_hotkeys_hit = 3;
    music_toggle_hotkey();
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 5, 6, 7, 8));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] PF-3: turned on, no stop
    CASE_END();
}

// HOT-4: music 2 and FFh count as on: 0 and the sound 0 each.
UTEST(prefs, HOT_4_nonzero_music)
{
    CASE_BEGIN("hot4");
    static const uint8_t values[2] = {2, 0xFF};
    for (size_t i = 0; i < COUNT(values); i++) {
        prefs_set(values[i], 1, 5, 6, 7, 8);
        g_hotkeys_hit = 1;
        music_toggle_hotkey();
        EXPECT_TRUE(prefs_are(&g_prefs, 0, 0, 5, 6, 7, 8));
    }
    EXPECT_STREQ("stop stop", rec_text()); // [DR-1.0.1 #375] PF-5: a stop at each value
    CASE_END();
}

// Pushes Ctrl+S (Ctrl held over S) or a plain S into host's queue, then polls 20 times.
static void poll_after(bool ctrl)
{
    HostInput ctrl_make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput ctrl_break = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    HostInput s_make = {HOST_KEY, K_S, false, true, 0, 0, 0, 0};
    HostInput s_break = {HOST_KEY, K_S, false, false, 0, 0, 0, 0};
    if (ctrl) {
        host_push_input(&ctrl_make);
    }
    host_push_input(&s_make);
    host_push_input(&s_break);
    if (ctrl) {
        host_push_input(&ctrl_break);
    }
    for (int i = 0; i < 20; i++) {
        game_poll();
    }
}

// CTX-1: the handler installed as the programs do (hotkeys_set with 13h): Ctrl+S through
// game_poll turns music and sound off, again turns the music on, a plain S does nothing.
UTEST(prefs, CTX_1_ctrl_s)
{
    CASE_BEGIN("ctx1");
    static const int16_t keys[1] = {0x13};
    hotkeys_set(music_toggle_hotkey, 1, keys);
    prefs_set(1, 1, 5, 6, 7, 8);
    poll_after(true);
    EXPECT_TRUE(prefs_are(&g_prefs, 0, 0, 5, 6, 7, 8));
    poll_after(true);
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 0, 5, 6, 7, 8));
    poll_after(false);
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 0, 5, 6, 7, 8));
    hotkeys_set(NULL, 0, NULL);
    CASE_END();
}

// ------------------------------------------------------------------------ the difficulty dialog

// The SETDIF buttons' centres at their moved places: E, M, H, X.
static int16_t dif_cx(int i) { return (int16_t)(BX + 10 + 39 * i + 17); }
static const int16_t DIF_CY = BY + 30 + 10;

// DIF-1: difficulty 1: the opening against REF; EXIT by click; the target P again; live balanced.
UTEST(prefs, DIF_1_layout)
{
    SCR_CASE("dif1");
    g_prefs.difficulty = 1;
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    click(STEP(1), dif_cx(3), DIF_CY);
    prefs_difficulty_screen();
    ASSERT_TRUE(snaps[0].taken);
    ref_p();
    ref_dif("MEDIUM", NULL);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(1, N(g_mouse_hide_count)); // [DR-1.0.1 #103] the hides and shows balanced
    EXPECT_EQ(1, N(g_prefs.difficulty));
    // The oracle can fail: another name is seen.
    ref_p();
    ref_dif("EASY", NULL);
    EXPECT_FALSE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// DIF-2: E, M, H by key, then a click on each: 0, 1, 2 each time; the box above the buttons (the
// texts and the name) REF after each, the name redrawn after every choice.
static bool same_above_buttons(const uint8_t *bits)
{
    return same_in(bits, BX + 2, BY + 2, DIF_X2 - 2, BY + 29);
}

UTEST(prefs, DIF_2_choices)
{
    SCR_CASE("dif2");
    g_prefs.difficulty = 1;
    static const uint8_t keys3[3] = {K_E, K_M, K_H};
    for (int i = 0; i < 3; i++) {
        key(STEP(1 + i), keys3[i]);
        snap(STEP(1 + i) + 50 * MS, i);
    }
    click(STEP(4), dif_cx(0), DIF_CY);
    click(STEP(5), dif_cx(1), DIF_CY);
    snap(STEP(5) + 50 * MS, 3);
    click(STEP(6), dif_cx(2), DIF_CY);
    snap(STEP(6) + 50 * MS, 4);
    key(STEP(7), K_X);
    prefs_difficulty_screen();
    static const char *const names[6] = {"EASY", "MEDIUM", "HARD", "EASY", "MEDIUM", "HARD"};
    static const int shot[6] = {0, 1, 2, -1, 3, 4};
    ref_p();
    ref_dif("MEDIUM", NULL);
    for (int i = 0; i < 6; i++) {
        ref_name(names[i]);
        if (shot[i] < 0) {
            continue;
        }
        const Snap *sn = &snaps[shot[i]];
        ASSERT_TRUE(sn->taken);
        EXPECT_EQ(N(i % 3), N(sn->prefs.difficulty));
        EXPECT_TRUE(same_above_buttons(sn->tgt));
    }
    EXPECT_EQ(2, N(g_prefs.difficulty)); // EXIT keeps the last choice
    // The oracle can fail: the opening's name is not the last one's.
    ref_p();
    ref_dif("MEDIUM", NULL);
    EXPECT_FALSE(same_above_buttons(snaps[4].tgt));
    CASE_END();
}

// DIF-3: H, X keeps 2; ESC and a right release close unchanged.
UTEST(prefs, DIF_3_leave)
{
    for (int c = 0; c < 3; c++) {
        SCR_CASE(c == 0 ? "dif3a" : c == 1 ? "dif3b" : "dif3c");
        g_prefs.difficulty = 1;
        if (c == 0) {
            key(STEP(1), K_H);
            key(STEP(2), K_X);
        } else if (c == 1) {
            key(STEP(1), K_ESC);
        } else {
            right_release(STEP(1));
        }
        prefs_difficulty_screen();
        EXPECT_EQ(c == 0 ? 2 : 1, N(g_prefs.difficulty));
        EXPECT_TRUE(is_p(tgt->bits));
        CASE_END();
    }
}

// DIF-4: the name at the opening for 0 and 2.
UTEST(prefs, DIF_4_names)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "dif4a" : "dif4b");
        g_prefs.difficulty = (int16_t)(c * 2);
        snap(15 * MS, 0);
        key(STEP(1), K_ESC);
        prefs_difficulty_screen();
        ASSERT_TRUE(snaps[0].taken);
        ref_p();
        ref_dif(c == 0 ? "EASY" : "HARD", NULL);
        EXPECT_TRUE(same_as_ref(snaps[0].tgt));
        CASE_END();
    }
}

// DIF-5: idle passes change nothing and dispatch nothing (the default id stays -1 after the reset).
UTEST(prefs, DIF_5_idle)
{
    SCR_CASE("dif5");
    g_prefs.difficulty = 0;
    snap(15 * MS, 0);
    snap(STEP(2), 1);
    key(STEP(3), K_ESC);
    prefs_difficulty_screen();
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));
    EXPECT_EQ(-1, N(snaps[0].default_id));
    EXPECT_EQ(-1, N(snaps[1].default_id));
    CASE_END();
}

// [DR-1.0.1 #103] Cycle 2 (review note 3): a press held with no event, the pass's code 0 with
// g_gui_state set, still dispatches (the "or g_gui_state" of each loop): a control pressed at
// (px, py) stays pressed (GUI_PRESSED, 4) while the mouse rests on it; moved off with no event, the
// next pass's dispatch lets it go without a fire (g_gui_state 0); the release off it fires nothing.
// The script; the caller runs the screen and checks the two snapshots.
static void held_press(int16_t px, int16_t py, int16_t ox, int16_t oy)
{
    g_mouse_x = px;
    g_mouse_y = py;
    button(STEP(1), 0, true, px, py);
    snap(STEP(2), 0);
    move(STEP(3), ox, oy);
    snap(STEP(4), 1);
    button(STEP(5), 0, false, ox, oy);
}

static bool held_press_seen(void)
{
    return snaps[0].taken && snaps[1].taken && snaps[0].gui_state == 4 && snaps[1].gui_state == 0;
}

// DIF-6: EXIT held, the mouse moved off, released off: the dialog stays open, then ESC; the
// difficulty kept.
UTEST(prefs, DIF_6_held_press)
{
    SCR_CASE("dif6");
    g_prefs.difficulty = 1;
    held_press(dif_cx(3), DIF_CY, BX + 5, BY + 5);
    snap(STEP(6), 2);
    key(STEP(7), K_ESC);
    prefs_difficulty_screen();
    EXPECT_TRUE(held_press_seen());
    ASSERT_TRUE(snaps[2].taken);
    EXPECT_EQ(0, N(snaps[2].gui_state));
    EXPECT_EQ(1, N(g_prefs.difficulty));
    EXPECT_TRUE(is_p(tgt->bits));
    CASE_END();
}

// ----------------------------------------------------------------------------- the speed dialog

// CMBTDEL's buttons' centres at their moved places: FASTER, SLOWER, EXIT.
static int16_t spd_cx(int i) { return (int16_t)(BX + 30 + 39 * i + 17); }
static const int16_t SPD_CY = BY + 40 + 10;

// One speed run from delay inside the caller's case: the script, then the screen; returns the
// delay after.
static int16_t spd_run(int16_t delay, void (*script)(void))
{
    g_prefs.combat_delay = delay;
    script();
    prefs_combat_speed_screen();
    return g_prefs.combat_delay;
}

// SPD-1: delay 50: the opening against REF; EXIT by a click at its moved place; P again; live
// balanced.
UTEST(prefs, SPD_1_layout)
{
    SCR_CASE("spd1");
    g_prefs.combat_delay = 50;
    size_t live = mem_test_live();
    snap(15 * MS, 0);
    click(STEP(1), spd_cx(2), SPD_CY);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken);
    ref_p();
    ref_spd(50);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_TRUE(is_p(tgt->bits));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(1, N(g_mouse_hide_count)); // [DR-1.0.1 #103] the hides and shows balanced
    EXPECT_EQ(50, N(g_prefs.combat_delay));
    // The oracle can fail: another knob is seen.
    ref_p();
    ref_spd(55);
    EXPECT_FALSE(same_as_ref(snaps[0].tgt));
    CASE_END();
}

// SPD-2: Left, then Right: 45, then 50; the whole picture REF after each.
UTEST(prefs, SPD_2_arrows)
{
    SCR_CASE("spd2");
    g_prefs.combat_delay = 50;
    arrow(STEP(1), K_LEFT);
    snap(STEP(2), 0);
    arrow(STEP(3), K_RIGHT);
    snap(STEP(4), 1);
    key(STEP(5), K_ESC);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(45, N(snaps[0].prefs.combat_delay));
    EXPECT_EQ(50, N(snaps[1].prefs.combat_delay));
    ref_p();
    ref_spd(50);
    ref_step(45);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    ref_step(50);
    EXPECT_TRUE(same_as_ref(snaps[1].tgt));
    EXPECT_EQ(50, N(g_prefs.combat_delay));
    CASE_END();
}

static void s_faster(void)
{
    key(STEP(1), K_F);
    key(STEP(2), K_X);
}
static void s_slower(void)
{
    key(STEP(1), K_S);
    key(STEP(2), K_X);
}
static void s_left(void)
{
    arrow(STEP(1), K_LEFT);
    key(STEP(2), K_ESC);
}
static void s_right(void)
{
    arrow(STEP(1), K_RIGHT);
    key(STEP(2), K_ESC);
}

// SPD-3: FASTER at 5, 4, 0 gives 0; SLOWER at 135, 136, 140 gives 140; the slider REF after.
UTEST(prefs, SPD_3_buttons_clamp)
{
    static const int16_t from[6] = {5, 4, 0, 135, 136, 140};
    static const int16_t want[6] = {0, 0, 0, 140, 140, 140};
    for (int c = 0; c < 6; c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "spd3_%d", c);
        SCR_CASE(leaf);
        snap(STEP(1) + 50 * MS, 0);
        EXPECT_EQ(N(want[c]), N(spd_run(from[c], c < 3 ? s_faster : s_slower)));
        ASSERT_TRUE(snaps[0].taken);
        ref_p();
        ref_spd(from[c]);
        ref_step(want[c]);
        EXPECT_TRUE(same_slider(snaps[0].tgt));
        CASE_END();
    }
}

// SPD-4: Left at 5, 4 gives 0; Right at 135, 136 gives 140.
UTEST(prefs, SPD_4_arrows_clamp)
{
    static const int16_t from[4] = {5, 4, 135, 136};
    static const int16_t want[4] = {0, 0, 140, 140};
    for (int c = 0; c < 4; c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "spd4_%d", c);
        SCR_CASE(leaf);
        EXPECT_EQ(N(want[c]), N(spd_run(from[c], c < 2 ? s_left : s_right)));
        CASE_END();
    }
}

// SPD-5: Right at 32767 wraps to -32764; FASTER at -32768 wraps to 32763 (the signed clamps keep
// them).
UTEST(prefs, SPD_5_wraps)
{
    SCR_CASE("spd5a");
    EXPECT_EQ(-32764, N(spd_run(32767, s_right)));
    CASE_END();
    SCR_CASE("spd5b");
    EXPECT_EQ(32763, N(spd_run(-32768, s_faster)));
    CASE_END();
}

// SPD-6: the knob dragged from 50: pressed on it, moved to x + 40 within the first drag window and
// to x + 100 two windows later, released; the delay is the knob's start at the last point (C3's
// knob_to: 100 - 1 - 5 = 94); the slider REF; the reset after the drag loop leaves the default id
// -1 through the idle passes.
UTEST(prefs, SPD_6_drag)
{
    SCR_CASE("spd6");
    g_prefs.combat_delay = 50;
    g_mouse_x = SL_X + 56;
    g_mouse_y = SL_Y + 7;
    button(STEP(1), 0, true, SL_X + 56, SL_Y + 7);
    move(STEP(4), SL_X + 40, SL_Y + 7);
    move(STEP(8), SL_X + 100, SL_Y + 7);
    button(STEP(11), 0, false, SL_X + 100, SL_Y + 7);
    snap(STEP(14), 0);
    snap(STEP(16), 1);
    key(STEP(17), K_ESC);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_EQ(94, N(snaps[0].prefs.combat_delay));
    EXPECT_EQ(-1, N(snaps[0].default_id));
    EXPECT_EQ(-1, N(snaps[1].default_id));
    EXPECT_EQ(0, N(snaps[1].gui_state));
    ref_p();
    ref_spd(50);
    ref_step(94);
    EXPECT_TRUE(same_slider(snaps[1].tgt));
    EXPECT_EQ(94, N(g_prefs.combat_delay));
    CASE_END();
}

// SPD-7: a click before the knob at 50 moves it by its length: 40; after it at 135: 140 (its end
// at 150); a double click at x + 100 centres it there: 94.
UTEST(prefs, SPD_7_clicks)
{
    static const int16_t from[3] = {50, 135, 50};
    static const int16_t at[3] = {SL_X + 21, SL_X + 148, SL_X + 100};
    static const int16_t want[3] = {40, 140, 94};
    for (int c = 0; c < 3; c++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "spd7_%d", c);
        SCR_CASE(leaf);
        g_prefs.combat_delay = from[c];
        click(STEP(1), at[c], SL_Y + 7);
        if (c == 2) {
            click(STEP(1), at[c], SL_Y + 7);
        }
        snap(STEP(5), 0);
        key(STEP(6), K_ESC);
        prefs_combat_speed_screen();
        ASSERT_TRUE(snaps[0].taken);
        EXPECT_EQ(N(want[c]), N(snaps[0].prefs.combat_delay));
        // [DR-1.0.1 #103] Cycle 2 (review note 3): a click is no drag, so no reset follows it
        // (0x406e6 test [bp-30h],1 / je 0x4072c): the default id latched by the dispatch stays.
        EXPECT_EQ(0x14, N(snaps[0].default_id));
        EXPECT_EQ(N(want[c]), N(g_prefs.combat_delay));
        ref_p();
        ref_spd(from[c]);
        ref_step(want[c]);
        EXPECT_TRUE(same_slider(snaps[0].tgt));
        CASE_END();
    }
}

// SPD-8: other results do nothing: variant A's 13h, 17h, 3E9h (Y, Z, Q), variant B's 3EBh (Y);
// the delay and the slider unchanged; then EXIT closes.
UTEST(prefs, SPD_8_other_ids)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "spd8a" : "spd8b");
        static const uint16_t a[3] = {0x13, 0x17, 0x3E9};
        static const uint16_t b[1] = {0x3EB};
        ASSERT_TRUE(
            btn_file("CMBTDEL.BTN", CMBTDEL, COUNT(CMBTDEL), c == 0 ? a : b, c == 0 ? 3 : 1));
        g_prefs.combat_delay = 50;
        snap(15 * MS, 0);
        key(STEP(1), K_Y);
        if (c == 0) {
            key(STEP(2), K_Z);
            key(STEP(3), K_Q);
        }
        snap(STEP(4), 1);
        key(STEP(5), K_X);
        prefs_combat_speed_screen();
        ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
        EXPECT_EQ(50, N(snaps[1].prefs.combat_delay));
        EXPECT_EQ(50, N(g_prefs.combat_delay));
        ref_p();
        ref_spd(50);
        EXPECT_TRUE(same_slider(snaps[1].tgt));
        EXPECT_TRUE(is_p(tgt->bits));
        CASE_END();
    }
}

// SPD-9: ESC and a right release close unchanged; idle passes change nothing, default id -1.
UTEST(prefs, SPD_9_leave_and_idle)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "spd9a" : "spd9b");
        g_prefs.combat_delay = 50;
        snap(15 * MS, 0);
        snap(STEP(2), 1);
        if (c == 0) {
            key(STEP(3), K_ESC);
        } else {
            right_release(STEP(3));
        }
        prefs_combat_speed_screen();
        ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
        EXPECT_EQ(0, memcmp(snaps[0].tgt, snaps[1].tgt, SCREEN));
        EXPECT_EQ(-1, N(snaps[1].default_id));
        EXPECT_EQ(50, N(g_prefs.combat_delay));
        EXPECT_TRUE(is_p(tgt->bits));
        CASE_END();
    }
}

// SPD-10: an empty CMBTDEL.BTN: the bare GADGET is moved and the slider chained after it; Right
// gives 55, ESC closes; live balanced.
UTEST(prefs, SPD_10_empty_btn)
{
    SCR_CASE("spd10");
    ASSERT_TRUE(btn_empty("CMBTDEL.BTN"));
    size_t live = mem_test_live();
    EXPECT_EQ(55, N(spd_run(50, s_right)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(is_p(tgt->bits));
    CASE_END();
}

// [DR-1.0.1 #103] SPD-11 (cycle 2, review note 3): FASTER held, the mouse moved off, released off
// (held_press): no step; ESC closes; the delay kept.
UTEST(prefs, SPD_11_held_press)
{
    SCR_CASE("spd11");
    g_prefs.combat_delay = 50;
    held_press(spd_cx(0), SPD_CY, BX + 5, BY + 5);
    key(STEP(7), K_ESC);
    prefs_combat_speed_screen();
    EXPECT_TRUE(held_press_seen());
    EXPECT_EQ(50, N(snaps[1].prefs.combat_delay));
    EXPECT_EQ(50, N(g_prefs.combat_delay));
    EXPECT_TRUE(is_p(tgt->bits));
    CASE_END();
}

// ---------------------------------------------------------------------------------- the menu

// The menu's case: the screen's buttons made and drawn on the target, prefs set.
static void menu_case(bool extra)
{
    GADGET *panel = panel_make(extra);
    gui_draw_controls(panel);
}

static void menu_free(void)
{
    gui_controls_free(g_screen_buttons);
    g_screen_buttons = NULL;
    g_panel_last_button = NULL;
}

// PS-1: prefs {1,1,1,0,0,50}: the pref buttons against REF with the file's labels; the link to
// the first pref control during, NULL after; 0 returned; OPSF and the panel redrawn (REF); the
// prefs unchanged; live balanced.
UTEST(prefs, PS_1_layout)
{
    SCR_CASE("ps1");
    prefs_set(1, 1, 1, 0, 0, 50);
    menu_case(false);
    GADGET *last = g_panel_last_button;
    size_t live = mem_test_live();
    g_gui_default_id = 0x30; // [DR-1.0.1 #103] a stale default id the opening's reset must clear
    snap(15 * MS, 0);
    key(STEP(1), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(-1, N(snaps[0].default_id));
    EXPECT_EQ(1, N(g_mouse_hide_count));
    ASSERT_TRUE(snaps[0].link != NULL);
    EXPECT_EQ(20, N(snaps[0].link_id));
    ASSERT_EQ(8, snaps[0].n_labels);
    EXPECT_STREQ("^MUSIC OFF", snaps[0].labels[0]);
    EXPECT_STREQ("NUMBERS TO ^BARS", snaps[0].labels[4]);
    ref_menu(false, NULL, NULL);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_TRUE(last->next == NULL);
    EXPECT_TRUE(g_panel_last_button == last);
    ref_menu_exit(false);
    EXPECT_TRUE(same_as_ref(tgt->bits));
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 1, 0, 0, 50));
    EXPECT_EQ(N(live), N(mem_test_live()));
    // The oracle can fail: a relabelled MUSIC is seen.
    static const char *const music_on[8] = {"^MUSIC ON"};
    ref_menu(false, music_on, NULL);
    EXPECT_FALSE(same_as_ref(snaps[0].tgt));
    menu_free();
    CASE_END();
}

// PS-2: the opening's labels: music, sound, anims 0 and bars 1 relabel all four; bars 2 and 0 keep
// the file's "NUMBERS TO ^BARS".
UTEST(prefs, PS_2_opening_labels)
{
    static const uint8_t bars[3] = {1, 2, 0};
    for (int c = 0; c < 3; c++) {
        SCR_CASE(c == 0 ? "ps2a" : c == 1 ? "ps2b" : "ps2c");
        prefs_set(0, 0, 0, bars[c], 0, 0);
        menu_case(false);
        snap(15 * MS, 0);
        key(STEP(1), K_X);
        EXPECT_EQ(0, N(prefs_screen()));
        ASSERT_TRUE(snaps[0].taken);
        ASSERT_EQ(8, snaps[0].n_labels);
        EXPECT_STREQ("^MUSIC ON", snaps[0].labels[0]);
        EXPECT_EQ('M', N(snaps[0].hotkeys[0]));
        EXPECT_STREQ("SOUND ^EFFECTS ON", snaps[0].labels[1]);
        EXPECT_EQ('E', N(snaps[0].hotkeys[1]));
        EXPECT_STREQ(c == 0 ? "^BARS TO NUMBERS" : "NUMBERS TO ^BARS", snaps[0].labels[4]);
        EXPECT_EQ('B', N(snaps[0].hotkeys[4]));
        EXPECT_STREQ("BUTTON ^ANIMS ON", snaps[0].labels[5]);
        EXPECT_EQ('A', N(snaps[0].hotkeys[5]));
        static const char *const relabel[8] = {"^MUSIC ON",        "SOUND ^EFFECTS ON", NULL, NULL,
                                               "^BARS TO NUMBERS", "BUTTON ^ANIMS ON"};
        static const char *const keep_bars[8] = {"^MUSIC ON", "SOUND ^EFFECTS ON", NULL, NULL,
                                                 NULL,        "BUTTON ^ANIMS ON"};
        ref_menu(false, c == 0 ? relabel : keep_bars, NULL);
        EXPECT_TRUE(same_pref(snaps[0].tgt));
        menu_free();
        CASE_END();
    }
}

// PS-3: M, M with sound 1: music 0 and "^MUSIC ON", then 1 and "^MUSIC OFF"; the sound stays 1.
UTEST(prefs, PS_3_music)
{
    SCR_CASE("ps3");
    prefs_set(1, 1, 1, 0, 0, 0);
    menu_case(false);
    key(STEP(1), K_M);
    snap(STEP(2), 0);
    key(STEP(3), K_M);
    snap(STEP(4), 1);
    key(STEP(5), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_TRUE(prefs_are(&snaps[0].prefs, 0, 1, 1, 0, 0, 0));
    EXPECT_STREQ("^MUSIC ON", snaps[0].labels[0]);
    EXPECT_EQ('M', N(snaps[0].hotkeys[0]));
    EXPECT_TRUE(prefs_are(&snaps[1].prefs, 1, 1, 1, 0, 0, 0));
    EXPECT_STREQ("^MUSIC OFF", snaps[1].labels[0]);
    // [DR-1.0.1 #375] PF-1: MUSIC off stops the music; MUSIC on again stops nothing.
    EXPECT_STREQ("stop", rec_slice(0, snaps[0].rec));
    EXPECT_STREQ("stop", rec_text());
    static const char *const on[8] = {"^MUSIC ON"};
    ref_menu(false, on, NULL);
    EXPECT_TRUE(same_pref(snaps[0].tgt));
    ref_menu(false, NULL, NULL);
    EXPECT_TRUE(same_pref(snaps[1].tgt));
    menu_free();
    CASE_END();
}

// PS-4: E, E; B, B; A, A: each toggles and back, the labels and the buttons REF after each press
// (a pressed button keeps its selected bit: state 7).
UTEST(prefs, PS_4_toggles)
{
    SCR_CASE("ps4");
    prefs_set(1, 1, 1, 0, 0, 0);
    menu_case(false);
    static const uint8_t keys6[6] = {K_E, K_E, K_B, K_B, K_A, K_A};
    for (int i = 0; i < 6; i++) {
        key(STEP(1 + 2 * i), keys6[i]);
        snap(STEP(2 + 2 * i), i);
    }
    key(STEP(13), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    for (int i = 0; i < 6; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    EXPECT_TRUE(prefs_are(&snaps[0].prefs, 1, 0, 1, 0, 0, 0));
    EXPECT_TRUE(prefs_are(&snaps[1].prefs, 1, 1, 1, 0, 0, 0));
    EXPECT_TRUE(prefs_are(&snaps[2].prefs, 1, 1, 1, 1, 0, 0));
    EXPECT_TRUE(prefs_are(&snaps[3].prefs, 1, 1, 1, 0, 0, 0));
    EXPECT_TRUE(prefs_are(&snaps[4].prefs, 1, 1, 0, 0, 0, 0));
    EXPECT_TRUE(prefs_are(&snaps[5].prefs, 1, 1, 1, 0, 0, 0));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375] PF-2: no toggle but MUSIC stops the music
    EXPECT_STREQ("SOUND ^EFFECTS ON", snaps[0].labels[1]);
    EXPECT_STREQ("SOUND ^EFFECTS OFF", snaps[1].labels[1]);
    EXPECT_STREQ("^BARS TO NUMBERS", snaps[2].labels[4]);
    EXPECT_STREQ("NUMBERS TO ^BARS", snaps[3].labels[4]);
    EXPECT_STREQ("BUTTON ^ANIMS ON", snaps[4].labels[5]);
    EXPECT_STREQ("BUTTON ^ANIMS OFF", snaps[5].labels[5]);
    static const char *const l0[8] = {NULL, "SOUND ^EFFECTS ON"};
    static const char *const l2[8] = {NULL, NULL, NULL, NULL, "^BARS TO NUMBERS"};
    static const char *const l4[8] = {NULL, NULL, NULL, NULL, NULL, "BUTTON ^ANIMS ON"};
    static const int16_t s1[8] = {0, 7};
    static const int16_t s3[8] = {0, 7, 0, 0, 7};
    static const int16_t s5[8] = {0, 7, 0, 0, 7, 7};
    ref_menu(false, l0, s1);
    EXPECT_TRUE(same_pref(snaps[0].tgt));
    ref_menu(false, NULL, s1);
    EXPECT_TRUE(same_pref(snaps[1].tgt));
    ref_menu(false, l2, s3);
    EXPECT_TRUE(same_pref(snaps[2].tgt));
    ref_menu(false, NULL, s3);
    EXPECT_TRUE(same_pref(snaps[3].tgt));
    ref_menu(false, l4, s5);
    EXPECT_TRUE(same_pref(snaps[4].tgt));
    ref_menu(false, NULL, s5);
    EXPECT_TRUE(same_pref(snaps[5].tgt));
    menu_free();
    CASE_END();
}

// PS-5: music 2 then M: 0 with "^MUSIC ON"; bars 2 then B: 0 with "NUMBERS TO ^BARS".
UTEST(prefs, PS_5_nonzero_values)
{
    SCR_CASE("ps5");
    prefs_set(2, 1, 1, 2, 0, 0);
    menu_case(false);
    key(STEP(1), K_M);
    key(STEP(2), K_B);
    snap(STEP(3), 0);
    key(STEP(4), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(prefs_are(&snaps[0].prefs, 0, 1, 1, 0, 0, 0));
    EXPECT_STREQ("^MUSIC ON", snaps[0].labels[0]);
    EXPECT_STREQ("NUMBERS TO ^BARS", snaps[0].labels[4]);
    menu_free();
    CASE_END();
}

// PS-6: L, E, X: the difficulty dialog over the menu (REF), then 0 and the menu restored; D,
// Right, X: the speed dialog over the menu (REF), then 55; X returns 0.
UTEST(prefs, PS_6_dialogs)
{
    SCR_CASE("ps6");
    prefs_set(1, 1, 1, 0, 2, 50);
    menu_case(false);
    key(STEP(1), K_L);
    snap(STEP(2), 0);
    key(STEP(3), K_E);
    key(STEP(4), K_X);
    snap(STEP(5), 1);
    key(STEP(6), K_D);
    snap(STEP(7), 2);
    arrow(STEP(8), K_RIGHT);
    key(STEP(9), K_X);
    snap(STEP(10), 3);
    key(STEP(11), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    for (int i = 0; i < 4; i++) {
        ASSERT_TRUE(snaps[i].taken);
    }
    // The dialogs over the menu whose LEVEL, then DELAYS, the hotkey left selected (state 7).
    static const int16_t sl[8] = {0, 0, 7};
    static const int16_t sd[8] = {0, 0, 7, 7};
    ref_menu(false, NULL, sl);
    ref_dif("HARD", NULL);
    EXPECT_TRUE(same_as_ref(snaps[0].tgt));
    EXPECT_EQ(0, N(snaps[1].prefs.difficulty));
    ref_menu(false, NULL, sl);
    EXPECT_TRUE(same_as_ref(snaps[1].tgt)); // the layer restored the menu
    ref_menu(false, NULL, sd);
    ref_spd(50);
    EXPECT_TRUE(same_as_ref(snaps[2].tgt));
    EXPECT_EQ(55, N(snaps[3].prefs.combat_delay));
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 1, 0, 0, 55));
    menu_free();
    CASE_END();
}

// PS-7: M, S: PREFS.DAT holds the toggled music.
UTEST(prefs, PS_7_save)
{
    SCR_CASE("ps7");
    prefs_set(1, 1, 1, 1, 0, 50);
    menu_case(false);
    key(STEP(1), K_M);
    key(STEP(2), K_S);
    key(STEP(3), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    static const uint8_t want[8] = {0x00, 0x01, 0x01, 0x01, 0x00, 0x00, 0x32, 0x00};
    EXPECT_TRUE(file_is(want, 8));
    menu_free();
    CASE_END();
}

// PS-8: a screen button of group 99 closes the menu with its id: Q by key (30h), W by click (31h);
// unlinked; OPSF and the panel REF.
UTEST(prefs, PS_8_other_button)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "ps8a" : "ps8b");
        prefs_set(1, 1, 1, 0, 0, 0);
        menu_case(false);
        if (c == 0) {
            key(STEP(1), K_Q);
        } else {
            click(STEP(1), 175 + 35 + 14, 135);
        }
        EXPECT_EQ(c == 0 ? 0x30 : 0x31, N(prefs_screen()));
        EXPECT_TRUE(g_panel_last_button->next == NULL);
        EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 1, 0, 0, 0));
        if (c == 0) {
            ref_menu_exit(false);
            EXPECT_TRUE(same_as_ref(tgt->bits));
        }
        menu_free();
        CASE_END();
    }
}

// PS-9: value-100 results outside the eight: Y (1Ch, offset 8) and Z (13h, offset FFFFh) do
// nothing and leave the menu open; then X returns 0.
UTEST(prefs, PS_9_outside_cases)
{
    SCR_CASE("ps9");
    prefs_set(1, 1, 1, 0, 0, 50);
    menu_case(true);
    snap(15 * MS, 0);
    key(STEP(1), K_Y);
    snap(STEP(2), 1);
    key(STEP(3), K_Z);
    snap(STEP(4), 2);
    key(STEP(5), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    for (int i = 0; i < 3; i++) {
        ASSERT_TRUE(snaps[i].taken);
        EXPECT_TRUE(snaps[i].link != NULL);
        EXPECT_TRUE(prefs_are(&snaps[i].prefs, 1, 1, 1, 0, 0, 50));
        EXPECT_TRUE(same_between(snaps[0].tgt, snaps[i].tgt, 0, 0, W - 1, 125));
    }
    EXPECT_EQ(-1, N(snaps[1].default_id)); // the reset after each value-100 result
    EXPECT_EQ(-1, N(snaps[2].default_id));
    menu_free();
    CASE_END();
}

// PS-10: ESC and a right release return 0, unlinked, prefs unchanged.
UTEST(prefs, PS_10_leave)
{
    for (int c = 0; c < 2; c++) {
        SCR_CASE(c == 0 ? "ps10a" : "ps10b");
        prefs_set(1, 1, 1, 0, 0, 50);
        menu_case(false);
        if (c == 0) {
            key(STEP(1), K_ESC);
        } else {
            right_release(STEP(1));
        }
        EXPECT_EQ(0, N(prefs_screen()));
        EXPECT_TRUE(g_panel_last_button->next == NULL);
        EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 1, 0, 0, 50));
        menu_free();
        CASE_END();
    }
}

// PS-11: Ctrl+S with the hotkey installed while the menu runs: music and sound 0, the menu open,
// the MUSIC label unchanged (REF); X returns 0.
UTEST(prefs, PS_11_ctrl_s_in_menu)
{
    SCR_CASE("ps11");
    static const int16_t keys[1] = {0x13};
    hotkeys_set(music_toggle_hotkey, 1, keys);
    prefs_set(1, 1, 1, 0, 0, 50);
    menu_case(false);
    HostInput ctrl_make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput ctrl_break = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(STEP(1), ctrl_make);
    key(STEP(1), K_S);
    push(STEP(1), ctrl_break);
    snap(STEP(3), 0);
    key(STEP(4), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(snaps[0].link != NULL);
    EXPECT_TRUE(prefs_are(&snaps[0].prefs, 0, 0, 1, 0, 0, 50));
    EXPECT_STREQ("^MUSIC OFF", snaps[0].labels[0]);
    ref_menu(false, NULL, NULL);
    EXPECT_TRUE(same_pref(snaps[0].tgt));
    hotkeys_set(NULL, 0, NULL);
    menu_free();
    CASE_END();
}

// PS-12: after M, idle passes dispatch nothing: the default id stays -1 (the reset after a
// value-100 result).
UTEST(prefs, PS_12_reset_after_case)
{
    SCR_CASE("ps12");
    prefs_set(1, 1, 1, 0, 0, 50);
    menu_case(false);
    key(STEP(1), K_M);
    snap(STEP(3), 0);
    key(STEP(4), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(0, N(snaps[0].prefs.music));
    EXPECT_EQ(-1, N(snaps[0].default_id));
    menu_free();
    CASE_END();
}

// [DR-1.0.1 #103] PS-13 (cycle 2, review note 3): MUSIC held, the mouse moved off, released off
// (held_press): no toggle, the menu open; X returns 0.
UTEST(prefs, PS_13_held_press)
{
    SCR_CASE("ps13");
    prefs_set(1, 1, 1, 0, 0, 50);
    menu_case(false);
    held_press(177 + 70, 33 + 4, 20, 20);
    key(STEP(7), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    EXPECT_TRUE(held_press_seen());
    EXPECT_TRUE(snaps[1].link != NULL);
    EXPECT_TRUE(prefs_are(&g_prefs, 1, 1, 1, 0, 0, 50));
    menu_free();
    CASE_END();
}

// ------------------------------------------------- [DR-1.0.1 #138] presents, cursor, erase, anims

// A snapshot's presented picture equals its target over (x1, y1)-(x2, y2), and the target there is
// not P (something was drawn), the first difference on stderr.
static bool presented_in(const Snap *s, int x1, int y1, int x2, int y2)
{
    bool drawn = false;
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            int i = y * W + x;
            if (s->scr[i] != s->tgt[i]) {
                fprintf(stderr, "presented (%d, %d): %02X, target %02X\n", x, y, s->scr[i],
                        s->tgt[i]);
                return false;
            }
            drawn = drawn || s->tgt[i] != pat(x, y);
        }
    }
    if (!drawn) {
        fprintf(stderr, "nothing drawn in (%d, %d)-(%d, %d)\n", x1, y1, x2, y2);
    }
    return drawn;
}

// The target is P over (x1, y1)-(x2, y2) and the presented picture shows it.
static bool restored_and_presented(int x1, int y1, int x2, int y2)
{
    const uint8_t *scr = host_screen();
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            int i = y * W + x;
            if (tgt->bits[i] != pat(x, y) || scr[i] != tgt->bits[i]) {
                fprintf(stderr, "(%d, %d): target %02X (P %02X), presented %02X\n", x, y,
                        tgt->bits[i], pat(x, y), scr[i]);
                return false;
            }
        }
    }
    return true;
}

// The target replaced by one with an erase buffer (8 records, 4096 bytes), filled with P and
// nothing pending, as SF3's view has when the menu opens over it.
static void erase_target(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = drawbuf_create(W, H, 0, N_UPDATE, 4096, 8, &pos, &margin);
    if (b == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = pat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
    tgt = b;
}

// A "sprite": the rectangle's P saved on the erase stack, then painted 77h over.
static const RECT SPRITE = {2, 2, 11, 11};

static void sprite_put(void)
{
    g_drawbuf_erase_enabled = 7;
    drawbuf_erase_save(&SPRITE);
    gfx_set_color(0x77);
    gfx_fill_rect(&SPRITE);
}

static bool sprite_erased(const uint8_t *bits)
{
    for (int y = SPRITE.y1; y <= SPRITE.y2; y++) {
        for (int x = SPRITE.x1; x <= SPRITE.x2; x++) {
            if (bits[y * W + x] != pat(x, y)) {
                fprintf(stderr, "sprite (%d, %d): %02X, P %02X\n", x, y, bits[y * W + x],
                        pat(x, y));
                return false;
            }
        }
    }
    return true;
}

// A blank presented screen: an earlier case's dialog, left presented at the same place, would
// otherwise pass a presented comparison whatever the code under test marks.
static void screen_blank(void)
{
    memset(g_screen, 0, sizeof g_screen);
    host_present(g_screen);
}

// DIF-7: with the mouse shown, as in play: each pass ends with the cursor drawn and the present, so
// the opening and a changed name ("EASY" over "MEDIUM", which the name's own mark covers) reach
// the screen; the close presents the restored box (the audit's DEL-94ce0479, -dafd8951, -fd450ba6).
UTEST(prefs, DIF_7_presented)
{
    SCR_CASE("dif7");
    g_prefs.difficulty = 1;
    g_mouse_hide_count = 0;
    screen_blank();
    snap(STEP(1), 0);
    key(STEP(2), K_E);
    snap(STEP(2) + 50 * MS, 1);
    key(STEP(3), K_X);
    prefs_difficulty_screen();
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_TRUE(snaps[0].cursor_drawn);
    EXPECT_TRUE(snaps[1].cursor_drawn);
    EXPECT_TRUE(presented_in(&snaps[0], BX, BY, DIF_X2, DIF_Y2));
    EXPECT_TRUE(presented_in(&snaps[1], BX, BY, DIF_X2, DIF_Y2));
    EXPECT_TRUE(restored_and_presented(BX, BY, DIF_X2, DIF_Y2));
    EXPECT_EQ(0, N(snaps[1].prefs.difficulty));
    EXPECT_EQ(0, N(g_mouse_hide_count));
    CASE_END();
}

// SPD-12: (a) with the mouse shown: each pass ends with the cursor drawn and the opening presented;
// the close marks the restored box, so the screen shows it; (b) each pass starts with
// screen_update_begin, which puts back the view's saved blocks (the audit's DEL-c9f872af,
// DEL-78ff542c, DEL-3a9ec371).
UTEST(prefs, SPD_12_passes_and_close)
{
    SCR_CASE("spd12a");
    g_prefs.combat_delay = 50;
    g_mouse_hide_count = 0;
    screen_blank();
    snap(STEP(1), 0);
    key(STEP(2), K_ESC);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(snaps[0].cursor_drawn);
    EXPECT_TRUE(presented_in(&snaps[0], BX, BY, DIF_X2, SPD_Y2));
    EXPECT_TRUE(restored_and_presented(BX, BY, DIF_X2, SPD_Y2));
    CASE_END();

    SCR_CASE("spd12b");
    g_prefs.combat_delay = 50;
    erase_target();
    sprite_put();
    ASSERT_EQ(0x77, N(tgt->bits[5 * W + 5]));
    snap(STEP(1), 0);
    key(STEP(2), K_ESC);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(sprite_erased(snaps[0].tgt));
    CASE_END();
}

// An MDA player of ANIM_FRAMES 1 x 1 frames, delay 0, frame 1 next (started), in mem_alloc blocks
// (mda_free's): the key frame's pixel 30h, every delta a lone FFh, which draws nothing
// (SJ_decomp docs/formats/MDA.md "Layout"; tests/title/test_captain.c's file).
enum { ANIM_FRAMES = 40 };

static MDA_ANIM *anim_make(void)
{
    uint32_t n = 12 + 4 * ANIM_FRAMES + ANIM_FRAMES;
    uint8_t *data = mem_alloc("anim data", n);
    MDA_ANIM *a = mem_alloc("anim", (uint32_t)sizeof *a);
    if (data == NULL || a == NULL) {
        exit(98);
    }
    memcpy(data, "TWDL", 4);
    data[4] = 1;
    data[6] = 1;
    data[8] = ANIM_FRAMES;
    uint32_t at = 12 + 4 * ANIM_FRAMES;
    for (int f = 0; f < ANIM_FRAMES; f++) {
        data[12 + 4 * f] = (uint8_t)(at & 0xFF);
        data[13 + 4 * f] = (uint8_t)(at >> 8);
        data[at++] = f == 0 ? 0x30 : 0xFF;
    }
    a->data = data;
    a->frame = 1;
    return a;
}

// The panel's button g given the player as its label: its text freed, its flags without the text
// style (02h) and with the MDA label (40h) (SJ_decomp docs/platform/gui.md "Flags and state bits").
static void anim_attach(GADGET *g, MDA_ANIM *a)
{
    GUI_BUTTON *rec = g->data;
    mem_free(rec->label, NULL);
    rec->label = a;
    g->flags = (uint16_t)((g->flags & ~0x02u) | 0x40u);
}

// PS-14: (a) the passes animate the screen's buttons only with button_anims set: anims 0 leaves the
// label's frame at 1, anims 1 moves it on (the audit's CONST-c8d24252; release lacks TRC-2); (b)
// each pass starts with screen_update_begin, which puts back the view's saved blocks, before the
// close's button_panel_redraw does (the audit's DEL-f52e0ca3).
UTEST(prefs, PS_14_anims_and_erase)
{
    for (int run = 0; run < 2; run++) {
        SCR_CASE(run == 0 ? "ps14a" : "ps14b");
        prefs_set(1, 1, (uint8_t)run, 0, 0, 50);
        menu_case(false);
        MDA_ANIM *a = anim_make();
        anim_attach(g_screen_buttons, a);
        snap_anim = a;
        snap(STEP(1) / 2, 0);
        key(STEP(1), K_X);
        EXPECT_EQ(0, N(prefs_screen()));
        ASSERT_TRUE(snaps[0].taken);
        if (run == 0) {
            EXPECT_EQ(1, N(snaps[0].anim_frame));
        } else {
            EXPECT_GT(N(snaps[0].anim_frame), 1);
        }
        snap_anim = NULL;
        menu_free();
        CASE_END();
    }

    SCR_CASE("ps14c");
    prefs_set(1, 1, 1, 0, 0, 50);
    erase_target();
    menu_case(false);
    sprite_put();
    ASSERT_EQ(0x77, N(tgt->bits[5 * W + 5]));
    snap(STEP(1) / 2, 0);
    key(STEP(1), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_TRUE(sprite_erased(snaps[0].tgt));
    menu_free();
    CASE_END();
}

// [DR-1.0.1 #138] The test tick handler: counts its calls.
static void count_tick(void) { tick_calls++; }

// [DR-1.0.1 #138] DIF-8: with a tick handler installed, as SF3's view has one when the menu opens,
// a pass starts only once game_poll has reported a tick, that is after the handler ran for it
// (SJ_decomp src/common/prefs.c: game_poll until g_timer_ticked; src/common/timer.c sets it only
// after the handler's calls). The case's own game_poll spends the tick before the dialog; the first
// pass's game_poll finds none and sleeps to 10 ms, the next runs the handler for that tick, so the
// first pass's present (its retrace at 14.3 ms) sees two calls, not one (the audit's
// CONST-7a66db98, LOOP1-380d1df6).
UTEST(prefs, DIF_8_pass_after_tick)
{
    SCR_CASE("dif8");
    g_prefs.difficulty = 1;
    tick_calls = 0;
    timer_set_tick_handler(count_tick);
    game_poll();
    ASSERT_EQ(1, N(tick_calls));
    snap(12 * MS, 0);
    key(STEP(1), K_ESC);
    prefs_difficulty_screen();
    timer_disable_tick_handler();
    ASSERT_TRUE(snaps[0].taken);
    EXPECT_EQ(2, N(snaps[0].tick_calls));
    EXPECT_GT(N(tick_calls), 2);
    EXPECT_EQ(1, N(g_prefs.difficulty));
    CASE_END();
}

// [DR-1.0.1 #138] The sprite's rectangle is colour c in bits, the first difference on stderr.
static bool sprite_is(const uint8_t *bits, uint8_t c)
{
    for (int y = SPRITE.y1; y <= SPRITE.y2; y++) {
        for (int x = SPRITE.x1; x <= SPRITE.x2; x++) {
            if (bits[y * W + x] != c) {
                fprintf(stderr, "sprite (%d, %d): %02X, want %02X\n", x, y, bits[y * W + x], c);
                return false;
            }
        }
    }
    return true;
}

// [DR-1.0.1 #138] SPD-13: the opening's screen_update_end presents the dialog at the first retrace
// (14.3 ms) before the first pass runs (SJ_decomp src/common/prefs.c), so the pass's erase restore
// reaches the screen only with the pass's own present at the second (28.6 ms). Between the two the
// screen shows the dialog with the sprite still painted (77h: drawbuf_erase_save marked it); after
// them, P (the audit's DEL-e9a036df).
UTEST(prefs, SPD_13_opening_present)
{
    SCR_CASE("spd13");
    g_prefs.combat_delay = 50;
    erase_target();
    sprite_put();
    screen_blank();
    snap(20 * MS, 0);
    snap(STEP(1), 1);
    key(STEP(2), K_ESC);
    prefs_combat_speed_screen();
    ASSERT_TRUE(snaps[0].taken && snaps[1].taken);
    EXPECT_TRUE(presented_in(&snaps[0], BX, BY, DIF_X2, SPD_Y2));
    EXPECT_TRUE(sprite_is(snaps[0].scr, 0x77));
    EXPECT_TRUE(sprite_erased(snaps[1].scr));
    CASE_END();
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// SBX-1: the sandbox's PREF, SETDIF and CMBTDEL equal the synthetic files field by field.
UTEST(prefs_sandbox, SBX_1_btn)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's .BTN files");
    }
    CASE_BEGIN("sbx1");
    static const char *const names[3] = {"pref", "setdif", "cmbtdel"};
    static const int sizes[3] = {8, 4, 3};
    GADGET *mine[3];
    for (int f = 0; f < 3; f++) {
        mine[f] = btn_load(names[f]);
    }
    char art[PATH_LEN];
    snprintf(art, sizeof art, "%s", game_dir());
    ASSERT_TRUE(content_set_installation(art));
    for (int f = 0; f < 3; f++) {
        GADGET *game = btn_load(names[f]);
        int n = 0;
        const GADGET *a = mine[f];
        const GADGET *b = game;
        for (; a != NULL && b != NULL; a = a->next, b = b->next, n++) {
            EXPECT_EQ(N(a->id), N(b->id));
            EXPECT_EQ(N(a->type), N(b->type));
            EXPECT_EQ(N(a->x), N(b->x));
            EXPECT_EQ(N(a->y), N(b->y));
            EXPECT_EQ(N(a->w), N(b->w));
            EXPECT_EQ(N(a->h), N(b->h));
            EXPECT_EQ(N(a->color), N(b->color));
            EXPECT_EQ(N(a->flags), N(b->flags));
            EXPECT_EQ(N(a->state), N(b->state));
            ASSERT_TRUE(a->data != NULL && b->data != NULL);
            const GUI_BUTTON *ra = a->data;
            const GUI_BUTTON *rb = b->data;
            EXPECT_EQ(N(ra->nav_up), N(rb->nav_up));
            EXPECT_EQ(N(ra->nav_down), N(rb->nav_down));
            EXPECT_EQ(N(ra->nav_left), N(rb->nav_left));
            EXPECT_EQ(N(ra->nav_right), N(rb->nav_right));
            EXPECT_EQ(N(ra->hotkey), N(rb->hotkey));
            EXPECT_EQ(N(ra->group), N(rb->group));
            EXPECT_EQ(N(ra->color), N(rb->color));
            EXPECT_EQ(N(ra->hot_color), N(rb->hot_color));
            EXPECT_EQ(N(ra->font), N(rb->font));
            EXPECT_STREQ((const char *)ra->label, (const char *)rb->label);
        }
        EXPECT_EQ(sizes[f], n);
        EXPECT_TRUE(a == NULL && b == NULL);
        gui_controls_free(mine[f]);
        gui_controls_free(game);
    }
    CASE_END();
}

// SBX-2: the sandbox's PREFS.DAT in the scratch current game: {1,1,1,1,0,0} (preferences.md);
// saved again, the same bytes.
UTEST(prefs_sandbox, SBX_2_prefs_dat)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-2 needs the sandbox's PREFS.DAT");
    }
    CASE_BEGIN("sbx2");
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/PREFS.DAT", game_dir());
    size_t n = 0;
    uint8_t *bytes = host_load_file(path, &n);
    ASSERT_TRUE(bytes != NULL);
    ASSERT_EQ(8, N(n));
    ASSERT_TRUE(prefs_file(bytes, n));
    PREFS p;
    memset(&p, 0xEE, sizeof p);
    prefs_load(&p);
    EXPECT_TRUE(prefs_are(&p, 1, 1, 1, 1, 0, 0));
    ASSERT_TRUE(prefs_file(bytes, 0));
    prefs_save(&p);
    EXPECT_TRUE(file_is(bytes, n));
    host_free(bytes);
    CASE_END();
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

static bool trace_row(const char *text, int run, const char *name, int calls)
{
    char row[96];
    snprintf(row, sizeof row, "%d\tSJ\t%s\t%d\t", run, name, calls);
    const char *at = strstr(text, row);
    bool ok = at != NULL && (at == text || at[-1] == '\n');
    if (!ok) {
        fprintf(stderr, "functions.tsv lacks run %d's %s with %d calls\n", run, name, calls);
    }
    return ok;
}

// Whether run's rows name the function at all.
static bool trace_has(const char *text, int run, const char *name)
{
    char row[96];
    snprintf(row, sizeof row, "%d\tSJ\t%s\t", run, name);
    for (const char *at = strstr(text, row); at != NULL; at = strstr(at + 1, row)) {
        if (at == text || at[-1] == '\n') {
            return true;
        }
    }
    return false;
}

static char *trace_text(const char *dir)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    return host_load_file(path, &size);
}

// TRC-1: prefs_load, then the menu with Ctrl+S, L (EXIT), D (EXIT), S (save), X: each of the six
// once.
UTEST(prefs_trace, TRC_1_functions)
{
    SCR_CASE("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    prefs_load(&g_prefs);
    static const int16_t keys[1] = {0x13};
    hotkeys_set(music_toggle_hotkey, 1, keys);
    menu_case(false);
    HostInput ctrl_make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput ctrl_break = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(STEP(1), ctrl_make);
    key(STEP(1), K_S);
    push(STEP(1), ctrl_break);
    key(STEP(2), K_L);
    key(STEP(3), K_X);
    key(STEP(4), K_D);
    key(STEP(5), K_X);
    key(STEP(6), K_S);
    key(STEP(7), K_X);
    EXPECT_EQ(0, N(prefs_screen()));
    ASSERT_TRUE(trace_finish());
    hotkeys_set(NULL, 0, NULL);
    char *text = trace_text(dir);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(trace_row(text, 0, "prefs_load", 1));
    EXPECT_TRUE(trace_row(text, 0, "prefs_screen", 1));
    EXPECT_TRUE(trace_row(text, 0, "prefs_difficulty_screen", 1));
    EXPECT_TRUE(trace_row(text, 0, "prefs_combat_speed_screen", 1));
    EXPECT_TRUE(trace_row(text, 0, "prefs_save", 1));
    EXPECT_TRUE(trace_row(text, 0, "music_toggle_hotkey", 1));
    host_free(text);
    menu_free();
    CASE_END();
}

// TRC-2: the menu with anims 0, then 1 (two runs): gui_update_anims absent, then present.
UTEST(prefs_trace, TRC_2_anims)
{
    SCR_CASE("trc2");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    menu_case(false);
    for (int run = 0; run < 2; run++) {
        trace_begin_run("SJ");
        prefs_set(1, 1, (uint8_t)run, 0, 0, 50);
        key(host_time_ns() + STEP(1), K_X);
        EXPECT_EQ(0, N(prefs_screen()));
    }
    ASSERT_TRUE(trace_finish());
    char *text = trace_text(dir);
    ASSERT_TRUE(text != NULL);
    EXPECT_TRUE(trace_has(text, 0, "prefs_screen"));
    EXPECT_FALSE(trace_has(text, 0, "gui_update_anims"));
    EXPECT_TRUE(trace_has(text, 1, "prefs_screen"));
    EXPECT_TRUE(trace_has(text, 1, "gui_update_anims"));
    host_free(text);
    menu_free();
    CASE_END();
}

#endif

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_shared_prefs: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
