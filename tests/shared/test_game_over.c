// [DR-1.0.1 #345] shared.game_over (TA-1.0.1.11 §4.6, §8, AD-11, AD-12; GD-1.0.1 FL-7, RL-4,
// AC-6; coding plan CP_345 §4, D-3): game/shared's game_over (SJ_decomp
// src/common/game_over_otc_sf3.c; work/xmatch/disasm_sf3.txt 94236-94354).
//
// Every case starts each call from the program image of every module the function touches, in
// virtual time with an observer, in a scratch installation (SCRATCH/<case>/game), save folder and
// current game of synthetic test data (Install S), not game data (REQ-1.0.1 NFR-7): the three
// fonts of engine/text's test support; a 320 x 200 NEBULA1.PCX with pixels below C0h and its
// palette all 15h; DEFSF0, DEFNA0, DEFEN0, DEFOH0 and DEFSN0.MSH, picture k 20 x (8 + k) with flags
// 1 (transparent, not packed, as the game's), its first pixel the key FEh and every other one
// C1h + k, a value the PCX lacks; DEFSF1.MSH (C7h), which a count of 1 never loads; FINALE.BDA
// (test_menu.c's three frames, its palette all 21h, its key frame at (100, 80)); FINALE0.MSH,
// 30 x 20, C6h. Each call is a module's: lib_init(3), then a probe handler registered and the
// palette set (entry 0 (40, 0, 0), entry 255 (0, 0, 40), the rest 0); the call runs in a landing
// (test_round.c's run_landed), which catches the request.
//
// The probe runs in the pass game_over makes and records the hide count, g_font_tiny and whether
// two loggers it registers then run in the same pass: the pass runs from slot 9 down and the
// loggers take the lowest free slots, so they run in it only when game_over has freed slots 2
// (MEL) and 3 (video). The observer records at each wait the DAC, the BDA's frames by their pixels,
// and at each scroll step (scroller_tick's globals through game/shared/shared_test.h, a step seen
// once it is drawn) the draw buffer, the decompression buffer, the song, the ticks and the screen
// under the picture and beside it; at a chosen step it pushes a key.
//
// shared.game_over_sandbox reads SJPORT_GAME_DIR's files and skips without it; shared.game_over_
// trace exists only under SJPORT_TRACE. Built a second time with SHARED_GAME_OVER_EXITS as
// test_shared_game_over_exits, whose game_over_exit cases end the process; CTest runs each through
// tests/app/expect_exit.cmake and matches its stderr. main refuses to run without SDL's dummy
// video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #374] GO-14 (TA-1.0.1.12 §5 step 4; coding plan CP_374 §4, D-13): Mel started by the
// module's lib_init(3) plays the ending's song through lib_init(-1) with g_sound_enabled 0, and the
// flag back at 1 lets game_over's sound_shutdown bring it down. begin_call brings Mel down first
// (audio_reset), so each call starts it afresh; each step records the flag and the song's state.
//
// [DR-1.0.1 #375] GO-15, GO-16 (TA-1.0.1.12 §4.10, §10 T-3.3; coding plan CP_375 §4, D-4 b): the
// call hook's record, cleared and set at the end of begin_call, holds every call Mel reports in
// game_over; the observer notes its length at FINALE.BDA's key frame, at the scroll's start and at
// its first step, which tells game_over's finale song from the scroller's.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #374]
#include "audio/audio.h"
#include "audio/audio_test.h"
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
#include "engine/text/text_test.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/shared/shared_test.h"
#include "host/host.h"

#include <setjmp.h>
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
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))
// A tick of the 100-Hz clock in virtual time.
#define TICK_NS 10000000ULL

enum { W = 320, H = 200, SCREEN = W * H, PAL = 768, PCX_HEADER = 0x80 };

// Install S: the PCX's pixel base and palette; the pictures' key, first colour (picture k C1h + k),
// DEFSF1's colour, the finale's colour and size; the BDA's palette and key frame; the palette set
// at each call's start.
enum {
    PCX_BASE = 0x40,
    PCX_PAL = 0x15,
    PIC_KEY = 0xFE,
    PIC_COLOR = 0xC1,
    SF1_COLOR = 0xC7,
    FIN_COLOR = 0xC6,
    FIN_W = 30,
    FIN_H = 20,
    BDA_PAL = 0x21,
    BDA_KX = 100,
    BDA_KY = 80,
    START_RED = 40,
    START_BLUE = 40
};

// The disassembly's and the scroller's numbers (CP_345 F-1, F-8): the default delay 19h, the
// start at y C7h, a picture under 112 rows ending at step 312 (-113), the 10 update rectangles,
// the finale's 64000-byte buffer and its BDA delay 10.
enum {
    DELAY = 25,
    Y0 = 199,
    END_STEP = 312,
    END_Y = -113,
    N_UPDATE = 10,
    UNPACK_FINALE = 64000,
    BDA_DELAY = 10
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------- fixtures

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    const char *install; // the installation of the calls: game, or the sandbox
} Fixture;

static Fixture fx;

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// A file being built (the BDA).
static uint8_t fb[4096];
static size_t fb_n;

static void b8(uint8_t v)
{
    if (fb_n < sizeof fb) {
        fb[fb_n++] = v;
    }
}

static void b16(uint16_t v)
{
    b8((uint8_t)(v & 0xFF));
    b8((uint8_t)(v >> 8));
}

// NEBULA1.PCX (test_menu.c's pcx_file): every pixel PCX_BASE + ((x + 3y) & 3Fh) as a literal, its
// palette all PCX_PAL (the file holds it << 2).
static uint8_t pcx_px(int x, int y) { return (uint8_t)(PCX_BASE + ((x + 3 * y) & 0x3F)); }

static bool pcx_file(void)
{
    static uint8_t b[PCX_HEADER + SCREEN + PAL];
    memset(b, 0, sizeof b);
    b[0] = 0x0A;
    b[1] = 5;
    b[2] = 1;
    b[3] = 8;
    b[8] = (uint8_t)((W - 1) & 0xFF);
    b[9] = (uint8_t)((W - 1) >> 8);
    b[10] = (uint8_t)(H - 1);
    b[0x42] = (uint8_t)(W & 0xFF);
    b[0x43] = (uint8_t)(W >> 8);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b[PCX_HEADER + y * W + x] = pcx_px(x, y);
        }
    }
    memset(b + PCX_HEADER + SCREEN, PCX_PAL << 2, PAL);
    return put(fx.game, "NEBULA1.PCX", b, sizeof b);
}

// A raw MSH of w x h, flags 1: its first pixel the key, every other one color.
static bool msh_file(const char *rel, int w, int h, uint8_t color)
{
    static uint8_t b[9 + 64 * 64];
    size_t n = 9 + (size_t)w * (size_t)h;
    if (n > sizeof b) {
        return false;
    }
    memset(b, 0, 9);
    b[4] = (uint8_t)w;
    b[6] = (uint8_t)h;
    b[8] = 1;
    memset(b + 9, color, n - 9);
    b[9] = PIC_KEY;
    return put(fx.game, rel, b, n);
}

// FINALE.BDA (test_menu.c's bda_file): a raw 10 x 6 key frame at (kx, ky), first pixel 20h, then
// frame 1 (spans 1-8 XORed at (60, 30), 4 x 2) and frame 2 (a run of 3 of 0Fh at (41, 21)); its
// palette all pal.
static bool bda_file(const char *name, uint8_t pal, uint16_t kx, uint16_t ky)
{
    fb_n = 0;
    b16(3);
    b16(5);
    for (int i = 0; i < PAL; i++) {
        b8(pal);
    }
    b16(0);
    b16(kx);
    b16(ky);
    b16(0);
    b16(0);
    b16(10);
    b16(6);
    b8(0);
    b8(0x9D);
    for (int i = 0; i < 60; i++) {
        b8((uint8_t)(0x20 + i));
    }
    b16(2);
    b16(60);
    b16(30);
    b16(4);
    b16(2);
    b16(8);
    for (int i = 1; i <= 8; i++) {
        b8((uint8_t)i);
    }
    b16(3);
    b16(2);
    b16(41);
    b16(21);
    b16(3);
    b16(1);
    b16(3);
    b8(0xFF);
    b8(3);
    b8(0x0F);
    b16(3);
    return put(fx.game, name, fb, fb_n);
}

static const char *const DEF_FILES[5] = {"DEFSF0.MSH", "DEFNA0.MSH", "DEFEN0.MSH", "DEFOH0.MSH",
                                         "DEFSN0.MSH"};

// Install S in fx.game.
static bool install_s(void)
{
    if (!text_test_write_fonts(fx.game) || !pcx_file() ||
        !bda_file("FINALE.BDA", BDA_PAL, BDA_KX, BDA_KY) ||
        !msh_file("FINALE0.MSH", FIN_W, FIN_H, FIN_COLOR) ||
        !msh_file("DEFSF1.MSH", 20, 10, SF1_COLOR)) {
        return false;
    }
    for (int k = 0; k < 5; k++) {
        if (!msh_file(DEF_FILES[k], 20, 8 + k, (uint8_t)(PIC_COLOR + k))) {
            return false;
        }
    }
    return true;
}

// The case's folders rebuilt from nothing, Install S in game; the installation of the calls.
static bool setup(const char *leaf, const char *install)
{
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.game) || !host_make_dirs(fx.save) ||
        !host_make_dirs(fx.current)) {
        return false;
    }
    fx.install = install != NULL ? install : fx.game;
    return install_s();
}

// [DR-1.0.1 #375] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_375 D-1): every call
// Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start clears it
// and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown", "play <n>",
// "stop" and "sound <n>" joined by spaces ("" for none).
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

#ifndef SHARED_GAME_OVER_EXITS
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
#endif

// ------------------------------------------------------------------------------- the observer

// The probe and its loggers (the header).
typedef struct Probe {
    int calls;
    int16_t hide;
    const FONT *tiny;
    char log[32];
} Probe;

static Probe probe_seen;

static void probe_log(const char *w)
{
    size_t len = strlen(probe_seen.log);
    snprintf(probe_seen.log + len, sizeof probe_seen.log - len, "%s%s", len > 0 ? " " : "", w);
}

static void logger_a(void) { probe_log("La"); }
static void logger_b(void) { probe_log("Lb"); }

static void probe(void)
{
    probe_seen.calls++;
    probe_seen.hide = g_mouse_hide_count;
    probe_seen.tiny = g_font_tiny;
    shutdown_register(logger_a, "La");
    shutdown_register(logger_b, "Lb");
}

enum { STEPS_MAX = 400 };

// One scroll step as the observer saw it, at the first wait after its drawing.
typedef struct Step {
    int16_t y;
    uint16_t next; // g_scroll_next_tick: the step's tick + the delay
    int16_t song;
    bool buffer_ok; // the current buffer 320 x 200, 10 updates, no erase buffer, pos and margin 0
    uint16_t unpack_size;
    bool unpack_null;
    uint8_t pic_px; // the screen at (9, y + 1): the picture's row 1, column 5
    uint8_t bg_px;  // the screen at (300, 100), beside it
    // [DR-1.0.1 #374] g_sound_enabled and mel_music_is_playing at the step.
    int16_t sound_enabled;
    int16_t playing;
} Step;

// What one call showed.
typedef struct Run {
    bool armed;
    int key_step; // push a key once this step has been seen (0: none)
    // The waits up to the BDA's palette.
    int waits;
    bool bda_seen;
    int waits_before_bda;
    int fade_steps;   // waits whose DAC maximum fell below the previous one
    int dac_max_seen; // the highest DAC component seen at any wait before the BDA's palette
    int prev_max;
    bool prev_zero;  // the DAC all 0 at the previous wait
    bool zero_last;  // ... at the last wait before the BDA's palette
    bool start_seen; // the start's DAC: entry 0 (40, 0, 0), entry 255 (0, 0, 40)
    // The BDA's frames by their pixels, and the decompression buffer while it plays.
    bool key_frame;
    uint64_t key_ns, f1_ns, f2_ns; // the observer's times of the first waits after the presents
    bool f1, f2;
    uint16_t bda_unpack_size;
    bool bda_unpack_set;
    // The scroll.
    bool started;
    uint16_t last_next;
    int steps;
    Step step[STEPS_MAX];
    // [DR-1.0.1 #375] g_rec_n at the BDA's key frame, at the scroll's start and at its first step.
    int rec_key, rec_started, rec_step1;
} Run;

static Run run;
static uint64_t obs_now; // the time the observer was last called with

static int dac_max(void)
{
    const uint8_t *d = host_dac();
    int m = 0;
    for (int i = 0; i < PAL; i++) {
        m = d[i] > m ? d[i] : m;
    }
    return m;
}

static bool dac_all(uint8_t v)
{
    const uint8_t *d = host_dac();
    for (int i = 0; i < PAL; i++) {
        if (d[i] != v) {
            return false;
        }
    }
    return true;
}

static void push_key(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static bool buffer_ok(void)
{
    const DRAWBUF *b = g_drawbuf_current;
    return b != NULL && b->width == W && b->height == H && b->n_update == N_UPDATE &&
           b->erase_buf == NULL && b->pos.x == 0 && b->pos.y == 0 && b->margin.x == 0 &&
           b->margin.y == 0;
}

static void observe_waits(void)
{
    run.waits++;
    if (run.bda_seen) {
        return;
    }
    if (dac_all(BDA_PAL)) {
        run.bda_seen = true;
        run.waits_before_bda = run.waits - 1;
        run.zero_last = run.prev_zero;
        return;
    }
    int m = dac_max();
    if (run.waits == 1) {
        const uint8_t *d = host_dac();
        run.start_seen = d[0] == START_RED && d[1] == 0 && d[2] == 0 && d[765] == 0 &&
                         d[766] == 0 && d[767] == START_BLUE;
    } else if (m < run.prev_max) {
        run.fade_steps++;
    }
    run.dac_max_seen = m > run.dac_max_seen ? m : run.dac_max_seen;
    run.prev_max = m;
    run.prev_zero = m == 0;
}

static void observe_bda(void)
{
    if (!run.bda_seen) {
        return;
    }
    if (!run.key_frame && g_screen[BDA_KY * W + BDA_KX] == 0x20) {
        run.key_frame = true;
        run.key_ns = obs_now;
        run.rec_key = g_rec_n; // [DR-1.0.1 #375]
        run.bda_unpack_size = g_unpack_buf_size;
        run.bda_unpack_set = g_unpack_buf != NULL;
    }
    if (run.key_frame && !run.f1 && g_screen[30 * W + 60] != 0) {
        run.f1 = true;
        run.f1_ns = obs_now;
    }
    if (run.key_frame && !run.f2 && g_screen[21 * W + 41] != 0) {
        run.f2 = true;
        run.f2_ns = obs_now;
    }
}

static void observe_scroll(void)
{
    SharedTestScroller s;
    shared_test_scroller(&s);
    if (!run.started) {
        if (s.delay == DELAY && s.next_tick == 1 + DELAY && s.redraw == 0) {
            run.started = true;
            run.last_next = s.next_tick;
            run.rec_started = g_rec_n; // [DR-1.0.1 #375]
        }
        return;
    }
    if (s.redraw != 0 || s.next_tick == run.last_next) {
        return;
    }
    run.last_next = s.next_tick;
    if (run.steps < STEPS_MAX) {
        Step *st = &run.step[run.steps];
        st->y = s.pos[0].y;
        st->next = s.next_tick;
        st->song = s.song;
        st->buffer_ok = buffer_ok();
        st->unpack_size = g_unpack_buf_size;
        st->unpack_null = g_unpack_buf == NULL;
        int py = s.pos[0].y + 1;
        st->pic_px = py >= 0 && py < H ? g_screen[py * W + 9] : 0;
        st->bg_px = g_screen[100 * W + 300];
        st->sound_enabled = g_sound_enabled; // [DR-1.0.1 #374]
        st->playing = mel_music_is_playing();
    }
    run.steps++;
    if (run.steps == 1) {
        run.rec_step1 = g_rec_n; // [DR-1.0.1 #375]
    }
    if (run.key_step != 0 && run.steps == run.key_step) {
        push_key(0x1E);
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    obs_now = now;
    if (!run.armed) {
        return;
    }
    observe_waits();
    observe_bda();
    observe_scroll();
}

// --------------------------------------------------------------------------------- one call

// Every module the function touches at its program image, virtual time at 0 with the observer, the
// places and the installation; then a module's lib_init(3), the probe and the start's palette.
// [DR-1.0.1 #374] Mel down and the flag 1 (audio_reset) before the module's lib_init(3).
// [DR-1.0.1 #375] The call hook's record cleared and set at the end.
static bool begin_call(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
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
    world_reset();
    shared_reset();
    util_reset();
    audio_reset(); // [DR-1.0.1 #374]
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    if (!content_set_installation(fx.install)) {
        return false;
    }
    lib_init(3);
    shutdown_register(probe, "probe");
    uint8_t pal[PAL];
    memset(pal, 0, sizeof pal);
    pal[0] = START_RED;
    pal[767] = START_BLUE;
    video_set_palette(pal);
    memset(&probe_seen, 0, sizeof probe_seen);
    rec_start(); // [DR-1.0.1 #375] the record from here: lib_init(3)'s init left out
    return true;
}

#ifndef SHARED_GAME_OVER_EXITS

// game_over(reason) in a landing, observed (a key once step key_step is seen): true when it landed.
static bool call(int16_t reason, int key_step)
{
    memset(&run, 0, sizeof run);
    run.key_step = key_step;
    SharedTestScroller zero;
    memset(&zero, 0, sizeof zero);
    shared_test_scroller_set(&zero);
    run.armed = true;
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        run.armed = false;
        // The last step, drawn with no wait after it (a run that ended by its own end).
        SharedTestScroller s;
        shared_test_scroller(&s);
        if (run.started && s.redraw == 0 && s.next_tick != run.last_next) {
            if (run.steps < STEPS_MAX) {
                memset(&run.step[run.steps], 0, sizeof run.step[run.steps]);
                run.step[run.steps].y = s.pos[0].y;
            }
            run.steps++;
        }
        return true;
    }
    game_over(reason);
    proc_begin_dispatch(NULL);
    run.armed = false;
    fprintf(stderr, "game_over(%d) returned\n", reason);
    return false;
}

// The request MODULE_SJ, every other field 0, exit 0, no fatal.
static bool requested(void)
{
    const ModuleRequest *r = proc_next();
    bool ok = r != NULL && r->module == MODULE_SJ && r->sf3_start_mode == 0 &&
              r->otc_our_type == 0 && r->otc_enemy_type == 0 && r->otc_refusal == 0 &&
              r->exit_code == 0 && proc_last_fatal() == NULL;
    if (!ok) {
        fprintf(stderr, "not the request to SJ: module %d, exit %d, fatal %s\n",
                r != NULL ? (int)r->module : -1, r != NULL ? r->exit_code : -1,
                proc_last_fatal() != NULL ? proc_last_fatal()->what : "none");
    }
    return ok;
}

// The run's last step and y: the scroll's own end, or the end by a key.
static bool ended_at(int steps, int16_t y)
{
    int16_t last = run.steps > 0 && run.steps <= STEPS_MAX ? run.step[run.steps - 1].y : 0;
    bool ok = run.started && run.steps == steps && last == y;
    if (!ok) {
        fprintf(stderr, "scroll: started %d, %d steps, last y %d; want %d steps, y %d\n",
                run.started, run.steps, last, steps, y);
    }
    return ok;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// Every observed step (the last, seen after the return, not) holds this: the buffer, the song,
// 25 ticks after the one before, the decompression buffer of size and NULL (or any pointer).
static bool steps_hold(int16_t song, uint16_t unpack_size, bool unpack_null)
{
    int seen = run.steps - 1 < STEPS_MAX ? run.steps - 1 : STEPS_MAX;
    for (int i = 0; i < seen; i++) {
        const Step *st = &run.step[i];
        bool ok = st->buffer_ok && st->song == song && st->y == Y0 - (i + 1) &&
                  st->unpack_size == unpack_size && (!unpack_null || st->unpack_null) &&
                  (i == 0 || (uint16_t)(st->next - run.step[i - 1].next) == DELAY);
        if (!ok) {
            fprintf(stderr,
                    "step %d: buffer %d, song %d, y %d, unpack %u %s, next %u (before %u)\n", i + 1,
                    st->buffer_ok, st->song, st->y, st->unpack_size,
                    st->unpack_null ? "NULL" : "set", st->next, i > 0 ? run.step[i - 1].next : 0);
            return false;
        }
    }
    return seen > 0;
}

// ------------------------------------------------------------------------- the files (GO-12)

enum { FILES_MAX = 32 };

typedef struct FileSnap {
    char name[3][FILES_MAX][64];
    uint64_t hash[3][FILES_MAX];
    size_t size[3][FILES_MAX];
    int count[3];
} FileSnap;

typedef struct ListCtx {
    FileSnap *snap;
    int folder;
    const char *dir;
} ListCtx;

static bool snap_visit(const char *name, HostPathKind kind, void *ctx)
{
    ListCtx *l = ctx;
    int i = l->snap->count[l->folder];
    if (i >= FILES_MAX || strlen(name) >= 64) {
        return false;
    }
    snprintf(l->snap->name[l->folder][i], 64, "%s", name);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", l->dir, name);
    size_t n = 0;
    uint8_t *b = kind == HOST_PATH_FILE ? host_load_file(path, &n) : NULL;
    uint64_t h = 0xCBF29CE484222325ULL;
    for (size_t k = 0; k < n; k++) {
        h = (h ^ b[k]) * 0x100000001B3ULL;
    }
    host_free(b);
    l->snap->hash[l->folder][i] = h;
    l->snap->size[l->folder][i] = n + (kind == HOST_PATH_FILE ? 0 : 1000000);
    l->snap->count[l->folder]++;
    return true;
}

// The game, save and current folders: each entry's name, size and bytes' hash.
static bool files_snap(FileSnap *s)
{
    memset(s, 0, sizeof *s);
    const char *dirs[3] = {fx.game, fx.save, fx.current};
    for (int f = 0; f < 3; f++) {
        ListCtx l = {s, f, dirs[f]};
        if (!host_list_folder(dirs[f], snap_visit, &l)) {
            return false;
        }
    }
    return true;
}

static bool files_same(const FileSnap *a, const FileSnap *b)
{
    for (int f = 0; f < 3; f++) {
        if (a->count[f] != b->count[f]) {
            fprintf(stderr, "folder %d: %d entries, then %d\n", f, a->count[f], b->count[f]);
            return false;
        }
        for (int i = 0; i < a->count[f]; i++) {
            bool found = false;
            for (int j = 0; j < b->count[f] && !found; j++) {
                found = strcmp(a->name[f][i], b->name[f][j]) == 0 &&
                        a->size[f][i] == b->size[f][j] && a->hash[f][i] == b->hash[f][j];
            }
            if (!found) {
                fprintf(stderr, "folder %d: %s changed or gone\n", f, a->name[f][i]);
                return false;
            }
        }
    }
    return true;
}

// ----------------------------------------------------------------------------------- the rows

// GO-1: reasons -1 and 6 in a landing: exit 1 and FATAL_PORT "game_over"; the probe ran in the
// fatal's pass with the hide count and the fonts as they were, and the loggers did not run (no
// slot freed); no new block (the module's decompression buffer freed by its own handler).
UTEST(game_over, GO_1_reason_outside)
{
    ASSERT_TRUE(setup("go1", NULL));
    static const int16_t reasons[2] = {-1, 6};
    for (int r = 0; r < 2; r++) {
        ASSERT_TRUE(begin_call());
        g_mouse_present = 0xFFFF;
        g_mouse_hide_count = 3;
        const FONT *tiny = g_font_tiny;
        ASSERT_TRUE(tiny != NULL);
        size_t live = mem_test_live();
        EXPECT_TRUE(call(reasons[r], 0));
        EXPECT_EQ(1, N(proc_next()->exit_code));
        const ProcFatal *f = proc_last_fatal();
        ASSERT_TRUE(f != NULL);
        EXPECT_EQ(N(FATAL_PORT), N(f->kind));
        EXPECT_STREQ("game_over", f->what);
        EXPECT_EQ(1, N(probe_seen.calls));
        EXPECT_EQ(3, N(probe_seen.hide));
        EXPECT_TRUE(probe_seen.tiny == tiny);
        EXPECT_STREQ("", probe_seen.log);
        EXPECT_FALSE(run.started);
        // No new block: those before less the decompression buffer, which the module's own
        // handler ("DECOMP") frees in the fatal's pass.
        EXPECT_EQ(N(live - 1), N(mem_test_live()));
    }
    shutdown_init();
}

// GO-2: reasons 0 and 5, the two sides of GO-1's bounds: no fatal, the request (a key at reason
// 0's first step).
UTEST(game_over, GO_2_reasons_0_and_5)
{
    ASSERT_TRUE(setup("go2", NULL));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(0, 1));
    EXPECT_TRUE(requested());
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(5, 1));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(run.bda_seen);
}

// GO-3: reason 0 with a mouse: the probe ran once in game_over's pass, after the hide (count 1
// up) and before lib_init(-1) (the module's tiny font), and both loggers ran, the second in slot
// 3 first; after the call the probe is gone (lib_init(-1)'s shutdown_init: the exec's pass did not
// run it) and g_font_tiny is a new block.
UTEST(game_over, GO_3_pass)
{
    ASSERT_TRUE(setup("go3", NULL));
    ASSERT_TRUE(begin_call());
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 3;
    const FONT *tiny = g_font_tiny;
    ASSERT_TRUE(tiny != NULL);
    EXPECT_TRUE(call(0, 1));
    EXPECT_TRUE(requested());
    EXPECT_EQ(1, N(probe_seen.calls));
    EXPECT_EQ(4, N(probe_seen.hide));
    EXPECT_TRUE(probe_seen.tiny == tiny);
    EXPECT_STREQ("Lb La", probe_seen.log);
    EXPECT_TRUE(g_font_tiny != NULL && g_font_tiny != tiny);
}

// GO-4, GO-6: reason 0 run to its end: at every step the buffer 320 x 200 with 10 updates, no erase
// buffer, pos and margin 0; song 5; steps 25 ticks apart; no decompression buffer (F-5); the last
// step 312 at y -113, so DEFSF1 was never loaded (count 1); after it the save-under off and no
// current buffer; the request.
UTEST(game_over, GO_4_GO_6_reason_0)
{
    ASSERT_TRUE(setup("go4", NULL));
    ASSERT_TRUE(begin_call());
    ASSERT_EQ(7, N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(call(0, 0));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(steps_hold(5, 0, true));
    EXPECT_TRUE(ended_at(END_STEP, END_Y));
    EXPECT_EQ(0, N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(g_drawbuf_current == NULL);
}

// GO-5: reasons 0-4, the last 4: each one's first step shows its own picture's colour under the
// picture (defsn's C5h last; defen's C3h for reason 2, which no caller reaches) and the PCX beside
// it; each gives the request.
UTEST(game_over, GO_5_pictures)
{
    ASSERT_TRUE(setup("go5", NULL));
    for (int16_t reason = 0; reason <= 4; reason++) {
        ASSERT_TRUE(begin_call());
        EXPECT_TRUE(call(reason, 1));
        EXPECT_TRUE(requested());
        ASSERT_TRUE(run.steps >= 1);
        EXPECT_EQ(N(PIC_COLOR + reason), N(run.step[0].pic_px));
        EXPECT_EQ(N(pcx_px(300, 100)), N(run.step[0].bg_px));
        EXPECT_EQ(N(Y0 - 1), N(run.step[0].y));
    }
}

// GO-7: reason 3 with a key pushed once step 1, then once step 5, has been seen: each run ends
// before the next step, at y 199 - that step; the request.
UTEST(game_over, GO_7_key)
{
    ASSERT_TRUE(setup("go7", NULL));
    static const int keys[2] = {1, 5};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(begin_call());
        EXPECT_TRUE(call(3, keys[k]));
        EXPECT_TRUE(requested());
        EXPECT_TRUE(ended_at(keys[k], (int16_t)(Y0 - keys[k])));
    }
}

// GO-8: reason 5 from a DAC whose highest component is 40: before FINALE.BDA's palette the fade
// takes 40 steps (video_init's default DAC, a lib_init mode other than -1, would give 63), no
// higher component is ever seen, and the DAC is all 0 at the last wait before it. 42 waits in all:
// the fade's 40 retraces, then drawbuf_present_full's and video_set_palette's.
UTEST(game_over, GO_8_fade)
{
    ASSERT_TRUE(setup("go8", NULL));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(5, 1));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(run.start_seen);
    EXPECT_TRUE(run.bda_seen);
    EXPECT_EQ(40, N(run.fade_steps));
    EXPECT_EQ(40, N(run.dac_max_seen));
    EXPECT_TRUE(run.zero_last);
    EXPECT_EQ(42, N(run.waits_before_bda));
}

// GO-9, GO-10: reason 5 run to its end. During the BDA: the buffer 64000 bytes and allocated; the
// key frame at (100, 80) under palette 21h; the frames 10 ticks apart. During the scroll: size 0
// (the explicit decomp_buffer_free); FINALE0 (C6h) with no background (the fill's black beside it,
// the BDA's palette kept); song 0, steps 25 ticks apart, the end at 312 (-113); the request.
UTEST(game_over, GO_9_GO_10_finale)
{
    ASSERT_TRUE(setup("go9", NULL));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(5, 0));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(run.key_frame);
    EXPECT_EQ(N(UNPACK_FINALE), N(run.bda_unpack_size));
    EXPECT_TRUE(run.bda_unpack_set);
    EXPECT_TRUE(run.f1 && run.f2);
    EXPECT_EQ(N(BDA_DELAY * TICK_NS), N(run.f1_ns - run.key_ns));
    EXPECT_EQ(N(BDA_DELAY * TICK_NS), N(run.f2_ns - run.f1_ns));
    EXPECT_TRUE(steps_hold(0, 0, false));
    EXPECT_TRUE(ended_at(END_STEP, END_Y));
    ASSERT_TRUE(run.steps >= 1);
    EXPECT_EQ(N(FIN_COLOR), N(run.step[0].pic_px));
    EXPECT_EQ(0, N(run.step[0].bg_px));
    bool kept = true;
    for (int i = 0; i < PAL; i++) {
        kept = kept && g_palette[i] == BDA_PAL;
    }
    EXPECT_TRUE(kept);
}

// GO-11: reason 5 twice in one process: the second plays FINALE.BDA as the first (F-4: the name
// filled anew at each call).
UTEST(game_over, GO_11_finale_twice)
{
    ASSERT_TRUE(setup("go11", NULL));
    for (int i = 0; i < 2; i++) {
        ASSERT_TRUE(begin_call());
        EXPECT_TRUE(call(5, 1));
        EXPECT_TRUE(requested());
        EXPECT_TRUE(run.bda_seen && run.key_frame && run.f1 && run.f2);
    }
}

// GO-12, GO-13: reasons 0 and 5: every file of the game, save and current folders the same, by
// name and bytes; the stream untouched; the live blocks those before less the module's
// decompression buffer plus lib_init(-1)'s three fonts (the module's stay: R-3).
UTEST(game_over, GO_12_GO_13_files_and_blocks)
{
    ASSERT_TRUE(setup("go12", NULL));
    static const int16_t reasons[2] = {0, 5};
    for (int r = 0; r < 2; r++) {
        ASSERT_TRUE(begin_call());
        ASSERT_TRUE(put(fx.save, "DEFAULT.NAM", "toril_fn", 8));
        ASSERT_TRUE(put(fx.current, "DEFAULT.PTY", "party", 5));
        static FileSnap before;
        static FileSnap after;
        ASSERT_TRUE(files_snap(&before));
        ASSERT_TRUE(before.count[0] >= 12 && before.count[1] == 1 && before.count[2] == 1);
        brand_srand(&g_rand, 0x1234);
        uint32_t seed = g_rand.seed;
        size_t live = mem_test_live();
        EXPECT_TRUE(call(reasons[r], 0));
        EXPECT_TRUE(requested());
        ASSERT_TRUE(files_snap(&after));
        EXPECT_TRUE(files_same(&before, &after));
        EXPECT_EQ(N(seed), N(g_rand.seed));
        EXPECT_EQ(N(live - 1 + 3), N(mem_test_live()));
    }
}

// [DR-1.0.1 #374] GO-14 (CP_374 §4, D-13): the fixture plus song 5 (ST6_GR1.XMI, 6,000 ticks) and
// the library; reason 0 with a key at the first step. At that step the flag is 0 and the song
// plays (Mel kept through lib_init(-1)); after the landing the flag is 1 and Mel is down, so a
// play of song 5 does not start it.
UTEST(game_over, GO_14_sound_flag)
{
    ASSERT_TRUE(setup("go14", NULL));
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    ASSERT_TRUE(audio_test_write_song(fx.game, 5, 6000, lib, 2));
    ASSERT_TRUE(audio_test_write_library(fx.game, lib, 2));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(0, 1));
    EXPECT_TRUE(requested());
    ASSERT_TRUE(run.steps >= 1);
    EXPECT_EQ(0, N(run.step[0].sound_enabled));
    EXPECT_EQ(1, N(run.step[0].playing));
    EXPECT_EQ(1, N(g_sound_enabled));
    mel_music_play(5);
    EXPECT_EQ(0, N(mel_music_is_playing()));
    audio_reset();
    shutdown_init();
}

// [DR-1.0.1 #375] The kept calls [from, g_rec_n - 1) are all song number's plays, at least one;
// the record fits (R-2).
static bool plays_only(int from, int number)
{
    int n = 0;
    for (int i = from; i < g_rec_n - 1 && i < REC_MAX; i++) {
        if (g_rec[i].kind != AUDIO_CALL_MUSIC_PLAY || g_rec[i].number != number) {
            fprintf(stderr, "call %d: %s\n", i, rec_slice(i, i + 1));
            return false;
        }
        n++;
    }
    return g_rec_n <= REC_MAX && n > 0;
}

// [DR-1.0.1 #375] GO-15 (CP_375 §4, D-4 b): reason 5 run to its end, Mel started by the module's
// lib_init(3) and no song file. At FINALE.BDA's key frame: the stop, lib_init(-1)'s start and the
// finale's song 0; then only the scroller's song 0 and, last, game_over's sound_shutdown.
UTEST(game_over, GO_15_finale_calls)
{
    ASSERT_TRUE(setup("go15", NULL));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(5, 0));
    EXPECT_TRUE(requested());
    ASSERT_TRUE(run.key_frame);
    EXPECT_STREQ("stop init play 0", rec_slice(0, run.rec_key));
    EXPECT_TRUE(plays_only(run.rec_key, 0));
    EXPECT_STREQ("shutdown", rec_slice(g_rec_n - 1, g_rec_n));
    audio_reset();
}

// [DR-1.0.1 #375] GO-16 (CP_375 §4): reasons 0 and 4 run to their end: before the scroll starts,
// the stop and lib_init(-1)'s start; at its first step the scroller's song 5; then only song 5 and,
// last, game_over's sound_shutdown.
UTEST(game_over, GO_16_ending_calls)
{
    ASSERT_TRUE(setup("go16", NULL));
    static const int16_t reasons[2] = {0, 4};
    for (int r = 0; r < 2; r++) {
        ASSERT_TRUE(begin_call());
        EXPECT_TRUE(call(reasons[r], 0));
        EXPECT_TRUE(requested());
        ASSERT_TRUE(run.started && run.steps >= 1);
        EXPECT_STREQ("stop init", rec_slice(0, run.rec_started));
        EXPECT_STREQ("stop init play 5", rec_slice(0, run.rec_step1));
        EXPECT_TRUE(plays_only(2, 5));
        EXPECT_STREQ("shutdown", rec_slice(g_rec_n - 1, g_rec_n));
        audio_reset();
    }
}

// --------------------------------------------------------------------------------- the sandbox

// The sandbox's ART/<name>'s height word (+6), -1 without it.
static int sandbox_height(const char *name)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), name);
    size_t n = 0;
    uint8_t *b = host_load_file(path, &n);
    int h = b != NULL && n >= 9 ? (int16_t)(b[6] | b[7] << 8) : -1;
    host_free(b);
    return h;
}

// g_palette is the sandbox file's palette: bytes at off, >> shift.
static bool palette_is(const char *name, bool at_end, size_t off, int shift)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), name);
    size_t n = 0;
    uint8_t *b = host_load_file(path, &n);
    bool ok = b != NULL && n >= off + PAL;
    size_t at = at_end ? n - PAL : off;
    for (size_t i = 0; ok && i < PAL; i++) {
        ok = g_palette[i] == (uint8_t)(b[at + i] >> shift);
    }
    host_free(b);
    return ok;
}

// SB-1: the sandbox's installation. Reason 0: DEFSF0 (87 rows) has left the screen at step 287
// (y -88) and the scroll ends at step 312 (-113) over NEBULA1's palette. Reason 5: FINALE.BDA
// plays, then FINALE0 (151 rows) ends at step 351 (-152) under the BDA's palette. Each gives the
// request.
UTEST(game_over_sandbox, SB_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SB-1 needs the sandbox's endings");
    }
    ASSERT_TRUE(setup("sb1", game_dir()));
    ASSERT_EQ(87, N(sandbox_height("DEFSF0.MSH")));
    ASSERT_EQ(151, N(sandbox_height("FINALE0.MSH")));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(0, 0));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(ended_at(END_STEP, END_Y));
    EXPECT_TRUE(run.steps > 287 && run.step[286].y == -88);
    EXPECT_TRUE(palette_is("NEBULA1.PCX", true, 0, 2));
    ASSERT_TRUE(begin_call());
    EXPECT_TRUE(call(5, 0));
    EXPECT_TRUE(requested());
    EXPECT_TRUE(ended_at(351, -152));
    EXPECT_TRUE(palette_is("FINALE.BDA", false, 4, 0));
}

// ----------------------------------------------------------------------------------- the trace

#ifdef SJPORT_TRACE

static char trace_names[1024];

// The names of the functions TR-1 follows, in call order.
static void trace_hook(const char *function)
{
    static const char *const followed[7] = {"game_over", "decomp_buffer_free", "decomp_buffer_init",
                                            "font_load", "gui_init",           "scroller_run",
                                            "bda_play"};
    for (int i = 0; i < 7; i++) {
        if (strcmp(function, followed[i]) == 0) {
            size_t len = strlen(trace_names);
            snprintf(trace_names + len, sizeof trace_names - len, "%s%s", len > 0 ? " " : "",
                     function);
        }
    }
}

// TR-1: reason 0: game_over, the pass's decomp_buffer_free, lib_init(-1)'s decomp_buffer_init,
// three font_load and gui_init, scroller_run, then the exec's pass's decomp_buffer_free. Reason
// 5: after gui_init, bda_play, the explicit decomp_buffer_free and scroller_run, and no
// decomp_buffer_free after it (the handler unregistered).
UTEST(game_over_trace, TR_1_order)
{
    ASSERT_TRUE(setup("tr1", NULL));
    ASSERT_TRUE(begin_call());
    trace_names[0] = '\0';
    trace_set_entry_hook(trace_hook);
    EXPECT_TRUE(call(0, 1));
    trace_set_entry_hook(NULL);
    EXPECT_TRUE(requested());
    EXPECT_STREQ("game_over decomp_buffer_free decomp_buffer_init font_load font_load font_load "
                 "gui_init scroller_run decomp_buffer_free",
                 trace_names);
    ASSERT_TRUE(begin_call());
    trace_names[0] = '\0';
    trace_set_entry_hook(trace_hook);
    EXPECT_TRUE(call(5, 1));
    trace_set_entry_hook(NULL);
    EXPECT_TRUE(requested());
    EXPECT_STREQ("game_over decomp_buffer_free decomp_buffer_init font_load font_load font_load "
                 "gui_init bda_play decomp_buffer_free scroller_run",
                 trace_names);
}

#endif

#else

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). The
// marker proves the case ran to its call; "returned" and 99 follow a call that returned, 98 a
// broken fixture.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

static void exit_case(const char *leaf)
{
    if (!setup(leaf, NULL) || !begin_call()) {
        exit(98);
    }
    run.armed = false;
}

// GX-1: reason 6, past the five names: FATAL_PORT "game_over" outside a dispatch.
UTEST(game_over_exit, X_1_reason_6)
{
    (void)utest_result;
    exit_case("x1");
    mark("X-1");
    game_over(6);
    fprintf(stderr, "returned\n");
    exit(99);
}

// GX-2: reason -1, before them.
UTEST(game_over_exit, X_2_reason_minus_1)
{
    (void)utest_result;
    exit_case("x2");
    mark("X-2");
    game_over(-1);
    fprintf(stderr, "returned\n");
    exit(99);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_shared_game_over: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
