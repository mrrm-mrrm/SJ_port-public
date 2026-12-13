// [DR-1.0.1 #106] title.sequence (TA-1.0.1.4 §4.8, §8, AD-9 (n); GD-1.0.1 RL-1, RL-4; coding plan
// CP_106 §4, D-8): game/title's g_sj, title_reset and the title sequence's seven functions
// (SJ_decomp src/sj/OVL11.c, docs/game/title.md "The title sequence (OVL11)").
//
// Four suites. sequence always runs. Each case starts from the program image of every module it
// touches and a scratch installation (SCRATCH/<case>/game) of synthetic test data, written field
// by field: the four pictures raw with the game's sizes and flags (PIRATE 252 x 27 and ADND2
// 209 x 48 with flags 0 and colour-0 pixels, mode 1's key; 2ND 79 x 18 and COPYR 244 x 16 with
// flags 1 and their first pixel's value among them), each with its own pixel values; a 320 x 200
// NEBULA1.PCX of its own, its palette all 20; SPINN.BDA (a raw key frame and two small delta
// frames, its palette all 30); 2FLASH.MDA (74 x 13, 21 frames, delay 1, each delta frame one pixel
// in its own colour); and SPHERE.MDA, 1 x 1 at (0, 0), 200 frames, delay 0, each delta frame one
// pixel in its own colour, so (0, 0) names the number of updates. None of it is game data
// (REQ-1.0.1 NFR-7). A 320 x 200 target with an update list and no erase buffer, g_screen
// prefilled differently, and virtual time with an observer that pushes host events and runs the
// frame check. Each run loads the sphere into g_sj.title_sphere first, as sj_main will.
//
// The frame check compares every frame of a run with MODEL, the test's own step functions written
// from CP_106 C-1-C-6 (SJ_decomp work/xmatch/disasm_sj.txt 0x40ba0-0x41304), never calling title
// code: the handlers' phases, scales, holds, indices, positions and saves per handler tick, and
// per pass the expected target (the background, each hold's rectangle saved from the expected
// target, the frame's picture drawn by the engine's own gfx_blit_scaled_clipped (mode 1) or
// msh_draw_clipped, and the MDA players' frames by the engine's RLE and delta drawers, all on the
// model's bitmap at the model's sizes and places), the update list it marks, and the expected
// screen, the previous one with each marked rectangle copied from the expected target. A present
// is seen inside its retrace wait, where the pass's drawing is done and its marks are pending.
//
// sequence_sandbox reads SJPORT_GAME_DIR's files and skips without it; sequence_trace exists only
// under SJPORT_TRACE. Every case ends with shutdown_init.
//
// Built a second time with TITLE_SEQUENCE_EXITS as test_title_sequence_exits, whose sequence_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake and matches its
// stderr. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.
//
// [DR-1.0.1 #375] TS-1-TS-6 (TA-1.0.1.12 §4.10, §10 T-3.3, AD-14; coding plan CP_375 §4): the
// call hook's record, set by start, holds every call Mel reports. The zoom's and the slide's
// handlers play song 0 at an even count when none plays, the zoom's phase 0 sound 6 (TS-1, TS-3);
// in virtual time their playing branch on a song of the case's own (12 ticks: ended a second
// later; TS-2, TS-4); a whole sequence makes sound 8 last unless skipped before the flash (TS-5,
// TS-6). start brings Mel down, so no case inherits a started Mel.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #375]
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
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/title/title.h"
#include "host/host.h"

#include <stdarg.h>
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
#define TICK_NS (10ULL * MS)

enum { W = 320, H = 200, SCREEN = W * H, REF_ROWS = H + 4, N_UPDATE = 50, PAL = 768 };

// The pictures: the zoom's two, then the slide's two, as the files' names and the game's sizes and
// flags (the sandbox's ART: CP_106 §References).
enum { P_PIRATE, P_ADND2, P_2ND, P_COPYR, PICS };
enum { OMIT_PIRATE = 1, OMIT_ADND2 = 2, OMIT_2ND = 4, OMIT_COPYR = 8, OMIT_PICS = 15 };

typedef struct PicSpec {
    const char *file;
    int16_t w, h;
    uint8_t flags;
} PicSpec;

static const PicSpec SPECS[PICS] = {{"PIRATE.MSH", 252, 27, 0},
                                    {"ADND2.MSH", 209, 48, 0},
                                    {"2ND.MSH", 79, 18, 1},
                                    {"COPYR.MSH", 244, 16, 1}};

// The synthetic files' palettes (6-bit): NEBULA1.PCX's 80 in the file (20 after the loader's
// >> 2), SPINN.BDA's 30.
enum { PCX_HEADER = 0x80, PCX_PAL_FILE = 80, PCX_PAL = 20, BDA_PAL = 30 };

// SPINN.BDA's key frame and its two delta frames.
enum { BDA_KX = 40, BDA_KY = 20, BDA_KW = 10, BDA_KH = 6, BDA_F1X = 60, BDA_F1Y = 30 };
enum { BDA_F2X = 41, BDA_F2Y = 21, BDA_F2N = 3, BDA_F2V = 0x0F };

// 2FLASH.MDA and SPHERE.MDA.
enum { FLASH_W = 74, FLASH_H = 13, FLASH_FRAMES = 21, SPHERE_FRAMES = 200, SPHERE_KEY = 0x30 };

// Set-1 make codes of the keys the cases type.
enum { K_A = 0x1E, K_B = 0x30 };

// ------------------------------------------------------------------------------------- fixtures

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

typedef struct Fixture {
    char root[PATH_LEN];
    char game[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;

static bool put(const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", fx.game, rel);
    return host_save_file(path, data, n);
}

// The case's files and the bytes the model reads: the pictures, 2FLASH and the sphere, owned by
// malloc or (the sandbox's) by host.
typedef struct Owned {
    uint8_t *bytes;
    size_t size;
    bool host;
} Owned;

static Owned pics[PICS];
static Owned flash_file;
static Owned sphere_file;

static void owned_free(Owned *o)
{
    if (o->bytes != NULL) {
        if (o->host) {
            host_free(o->bytes);
        } else {
            free(o->bytes);
        }
    }
    o->bytes = NULL;
    o->size = 0;
    o->host = false;
}

static void files_free(void)
{
    for (int i = 0; i < PICS; i++) {
        owned_free(&pics[i]);
    }
    owned_free(&flash_file);
    owned_free(&sphere_file);
}

static uint8_t *block(size_t n)
{
    uint8_t *b = calloc(n, 1);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// The synthetic NEBULA1.PCX: 320 x 200, every pixel a literal 40h + ((x + 3y) & 3Fh).
static uint8_t pcx_px(int x, int y) { return (uint8_t)(0x40 + ((x + 3 * y) & 0x3F)); }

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
    memset(b + PCX_HEADER + SCREEN, PCX_PAL_FILE, PAL);
    return put("NEBULA1.PCX", b, sizeof b);
}

// A file being built.
static uint8_t fb[4096];
static size_t fb_n;

static void fb_byte(uint8_t v)
{
    if (fb_n >= sizeof fb) {
        exit(98);
    }
    fb[fb_n++] = v;
}

static void fb_u16(uint16_t v)
{
    fb_byte((uint8_t)(v & 0xFF));
    fb_byte((uint8_t)(v >> 8));
}

// The key frame's pixel and the first delta frame's XOR bytes (row by row).
static uint8_t bda_px(int x, int y) { return (uint8_t)(0x20 + x + BDA_KW * y); }

// SPINN.BDA (docs/formats/BDA.md): 3 frames, the file's delay 5 (bda_play's 10 replaces it), the
// palette all 30; a raw 10 x 6 key frame at (40, 20); frame 1 XORs bytes 1-8 into (60, 30), 4 x 2;
// frame 2 a run of 3 XOR 0Fh at (41, 21).
static bool bda_file(void)
{
    fb_n = 0;
    fb_u16(3);
    fb_u16(5);
    for (int i = 0; i < PAL; i++) {
        fb_byte(BDA_PAL);
    }
    fb_u16(0);
    fb_u16(BDA_KX);
    fb_u16(BDA_KY);
    fb_u16(0);
    fb_u16(0);
    fb_u16(BDA_KW);
    fb_u16(BDA_KH);
    fb_byte(0);
    fb_byte(0x9D);
    for (int y = 0; y < BDA_KH; y++) {
        for (int x = 0; x < BDA_KW; x++) {
            fb_byte(bda_px(x, y));
        }
    }
    fb_u16(2);
    fb_u16(BDA_F1X);
    fb_u16(BDA_F1Y);
    fb_u16(4);
    fb_u16(2);
    fb_u16(8);
    for (int i = 1; i <= 8; i++) {
        fb_byte((uint8_t)i);
    }
    fb_u16(3);
    fb_u16(2);
    fb_u16(BDA_F2X);
    fb_u16(BDA_F2Y);
    fb_u16(BDA_F2N);
    fb_u16(1);
    fb_u16(3);
    fb_byte(0xFF);
    fb_byte(BDA_F2N);
    fb_byte(BDA_F2V);
    fb_u16(3);
    return put("SPINN.BDA", fb, fb_n);
}

// 2FLASH's key pixel and delta frame f's pixel and colour; the sphere's.
static uint8_t flash_key(int x, int y) { return (uint8_t)(0x90 + (x + 4 * y) % 13); }

// An MDA file (docs/formats/MDA.md "Layout"): "TWDL", the size, count and delay, the offset
// table, the key frame's rows as literal bytes, then each delta frame f as one op 2 record of one
// pixel (a run C1h v) and op 4, which ends it. 2FLASH's frame f sets (3f, f mod 13) to E0h + f;
// the sphere's sets (0, 0) to 30h + f.
static bool mda_file(const char *rel, bool flash, int count, Owned *out)
{
    int w = flash ? FLASH_W : 1;
    int h = flash ? FLASH_H : 1;
    size_t key = (size_t)w * (size_t)h;
    size_t n = 12 + 4 * (size_t)count + key + 7 * (size_t)(count - 1);
    uint8_t *b = block(n);
    memcpy(b, "TWDL", 4);
    b[4] = (uint8_t)w;
    b[6] = (uint8_t)h;
    b[8] = (uint8_t)(count & 0xFF);
    b[9] = (uint8_t)(count >> 8);
    b[10] = flash ? 1 : 0;
    size_t at = 12 + 4 * (size_t)count;
    for (int f = 0; f < count; f++) {
        b[12 + 4 * f] = (uint8_t)(at & 0xFF);
        b[13 + 4 * f] = (uint8_t)(at >> 8);
        if (f == 0) {
            for (int y = 0; y < h; y++) {
                for (int x = 0; x < w; x++) {
                    b[at++] = flash ? flash_key(x, y) : SPHERE_KEY;
                }
            }
            continue;
        }
        b[at++] = 2;
        b[at++] = (uint8_t)(flash ? 3 * f : 0);
        b[at++] = (uint8_t)(flash ? f % FLASH_H : 0);
        b[at++] = 1;
        b[at++] = 0xC1;
        b[at++] = (uint8_t)(flash ? 0xE0 + f : SPHERE_KEY + f);
        b[at++] = 4;
    }
    out->bytes = b;
    out->size = n;
    out->host = false;
    return put(rel, b, n);
}

// Picture i's pixel: where (3x + 5y) mod 11 is 0, the first pixel among them, the key (0 for the
// zoom's, 10h + i for the slide's); else 80h + 10h i + (x + 2y) mod 15.
static uint8_t pic_px(int i, int x, int y)
{
    if ((x * 3 + y * 5) % 11 == 0) {
        return SPECS[i].flags != 0 ? (uint8_t)(0x10 + i) : 0;
    }
    return (uint8_t)(0x80 + 0x10 * i + (x + 2 * y) % 15);
}

static bool pic_make(int i, bool file)
{
    int w = SPECS[i].w;
    int h = SPECS[i].h;
    size_t n = 9 + (size_t)w * (size_t)h;
    uint8_t *b = block(n);
    b[4] = (uint8_t)(w & 0xFF);
    b[5] = (uint8_t)(w >> 8);
    b[6] = (uint8_t)h;
    b[8] = SPECS[i].flags;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            b[9 + y * w + x] = pic_px(i, x, y);
        }
    }
    pics[i].bytes = b;
    pics[i].size = n;
    pics[i].host = false;
    return !file || put(SPECS[i].file, b, n);
}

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

#ifndef TITLE_SEQUENCE_EXITS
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
    title_reset();
    util_reset();
    audio_reset(); // [DR-1.0.1 #375] Mel down (CP_375 D-2), the record cleared and the hook set
    rec_start();
    return true;
}

// The case's folders rebuilt from nothing and its installation: every synthetic file but the
// omitted pictures, 2FLASH with flashes frames.
static bool setup(const char *leaf, int omit, int flashes)
{
    if (!start()) {
        return false;
    }
    files_free();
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
    for (int i = 0; i < PICS; i++) {
        if (!pic_make(i, (omit & (1 << i)) == 0)) {
            return false;
        }
    }
    return pcx_file() && bda_file() && mda_file("2FLASH.MDA", true, flashes, &flash_file) &&
           mda_file("SPHERE.MDA", false, SPHERE_FRAMES, &sphere_file) &&
           content_set_installation(fx.game);
}

// --------------------------------------------------------------------------------- the screen

// The patterns P (the target) and Q (g_screen), which differ at every pixel.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }
static uint8_t qat(int x, int y) { return (uint8_t)(pat(x, y) ^ 0xA5); }

static DRAWBUF *tgt;

// The target filled with P, current, its update list empty; g_screen Q; the screen's size
// video_init sets; a mouse present.
static void screen(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pat(x, y);
            g_screen[y * W + x] = qat(x, y);
        }
    }
    drawbuf_select(tgt);
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    g_screen_width = W;
    g_screen_height = H;
    g_mouse_present = 1;
}

#ifdef TITLE_SEQUENCE_EXITS

// ---------------------------------------------------------------------------- the exits build

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt). 99
// means the call returned, 98 a fixture failure.

#define EXIT_CASE(leaf, omit)                                                                      \
    do {                                                                                           \
        ASSERT_TRUE(setup((leaf), (omit), FLASH_FRAMES));                                          \
        screen();                                                                                  \
    } while (0)

// X-1: ZT-2 without PIRATE.MSH: the manifest name's FATAL_FILE, never error_exit(61h).
UTEST(sequence_exit, X_1_no_pirate)
{
    EXIT_CASE("x1", OMIT_PIRATE);
    g_sj.title_zoom_ticks = 1;
    title_zoom_tick();
    exit(99);
}

// X-2: ST-2's index 1 without COPYR.MSH: FATAL_FILE, never error_exit(B7h).
UTEST(sequence_exit, X_2_no_copyr)
{
    EXIT_CASE("x2", OMIT_COPYR);
    g_sj.title_slide_ticks = 1;
    g_sj.title_slide_index = 1;
    title_slide_tick();
    exit(99);
}

// X-3: the second allocation, 2flash's player after its file, fails: AD-9 (n) 2's FATAL_PORT.
UTEST(sequence_exit, X_3_no_flash_player)
{
    EXIT_CASE("x3", 0);
    mem_test_fail_alloc(2);
    title_sequence();
    exit(99);
}

#else

// ---------------------------------------------------------------------------------- the model

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | (uint16_t)(p[1] << 8)); }

static int16_t t_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// CP_106 C-1-C-6: the model's own copy of the disassembly's tables and constants.
static const int16_t T_ZOOM_DY[2] = {10, 45};
static const int16_t T_ZOOM_HOLD[2] = {1, 25};
static const int16_t T_SLIDE_HOLD[2] = {25, 25};
static const int16_t T_SLIDE_X[2] = {121, 33};
static const int16_t T_SLIDE_STOP[2] = {160, 180};
static const RECT R_ZOOM = {31, 100, 292, 129};
static const RECT R_ZOOM_SAVE = {49, 115, 271, 177};
static const RECT R_SLIDE = {115, 151, 210, 199};
static const RECT R_SLIDE_SAVE = {0, 175, 319, 199};

enum {
    T_SLIDE_Y = 205,
    T_SCALE0 = 100,
    T_STEP = 20,
    T_SCALE_MAX = 0x1000,
    T_FLASH_X = 123,
    T_FLASH_Y = 160,
    T_FLASH_TICKS = 400,
    T_FLASH_LAST = 20,
    T_NULL_W = 0x0E,
    T_NULL_H = 0x70
};

// The size the zoom computes, before (raw) and after its clamp to 1: fix_mul's bits 12-27 of the
// product, then / 16 toward zero (C-5), here in the test's own arithmetic.
static int16_t t_raw(int16_t scale, int16_t word)
{
    int32_t shifted = t_s16((uint16_t)((uint32_t)(uint16_t)word << 4));
    int16_t fixed = t_s16((uint16_t)((uint32_t)(scale * shifted) >> 12));
    return (int16_t)(fixed / 16);
}

static int16_t t_size(int16_t scale, int16_t word)
{
    int16_t s = t_raw(scale, word);
    return s < 1 ? 1 : s;
}

static uint32_t le32(const uint8_t *p) { return le16(p) | ((uint32_t)le16(p + 2) << 16); }

// The BIOS tick of port time t (TA-1.0.1.1 §4.4).
static uint32_t bios_at(uint64_t t) { return (uint32_t)((t / MS) * 1193182ULL / 65536000ULL); }

// A 1/70-s boundary: floor(k * 10^9 / 70), k the floor of t's 70ths or one more (the boundary is
// floored, so t * 70 can fall just short of k * 10^9).
static bool on_retrace(uint64_t t)
{
    uint64_t k = t * 70ULL / 1000000000ULL;
    return k * 1000000000ULL / 70ULL == t || (k + 1) * 1000000000ULL / 70ULL == t;
}

// An MDA player of the model (docs/formats/MDA.md "Playback").
typedef struct MAnim {
    const uint8_t *data;
    int16_t x, y, frame;
    uint16_t delay;
    uint32_t next;
} MAnim;

enum { PART_NONE, PART_ZOOM, PART_SLIDE, PART_FLASH, PARTS };

typedef struct Model {
    bool armed, sandbox, flash_idle, pass_now;
    int part;
    int passes[PARTS];
    uint8_t *pic[PICS];
    // The zoom's handler.
    uint32_t zt;
    int16_t zscale, zphase, zhold, zindex;
    int zpic;
    uint32_t zt_pass; // the count at the last zoom pass
    // The slide's handler.
    uint32_t st;
    int16_t shold, sphase, sindex;
    POINT spos, sstep;
    int spic;
    uint32_t st_pass;
    RECT dirty;
    RECT layer_r;
    // C-6's ticks and places; the first zoom pass; each picture's last place and size.
    uint32_t zload[2], zphase2[2], zsave[2], zdone;
    uint32_t sload[2], sphase2[2], ssave[2], sdone;
    int16_t sload_y[2], sphase2_y[2];
    int first_phase;
    bool first_pic_null;
    int16_t zx[2], zy[2], zw[2], zh[2];
    int16_t slx[2], sly[2];
    // The players.
    MAnim sphere, flash;
    int16_t flash_done;
    bool flash_was20;
    int flash_calls, sphere_updates;
    uint16_t ticks_pass; // g_timer_ticks at the last flash pass
    uint64_t last_now;
    RECT marks[8];
    int marks_n;
    char miss[256];
    uint8_t layer[SCREEN];
    uint8_t bg[SCREEN], scr[SCREEN], tgt[W * REF_ROWS];
} Model;

static Model m;

static void miss(const char *fmt, ...)
{
    if (m.miss[0] != '\0') {
        return;
    }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(m.miss, sizeof m.miss, fmt, ap);
    va_end(ap);
}

// The number of the part's pass being checked, for the messages.
static int pass_no(void) { return (m.part >= 0 && m.part < PARTS ? m.passes[m.part] : 0) + 1; }

static int passes_all(void)
{
    return m.passes[PART_ZOOM] + m.passes[PART_SLIDE] + m.passes[PART_FLASH];
}

// The expected background of the synthetic run: NEBULA1.PCX, then SPINN.BDA's key frame and its
// first frames delta frames (0-2).
static void bg_synth(uint8_t *out, int frames)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            out[y * W + x] = pcx_px(x, y);
        }
    }
    for (int y = 0; y < BDA_KH; y++) {
        for (int x = 0; x < BDA_KW; x++) {
            out[(BDA_KY + y) * W + BDA_KX + x] = bda_px(x, y);
        }
    }
    if (frames >= 1) {
        for (int i = 0; i < 8; i++) {
            out[(BDA_F1Y + i / 4) * W + BDA_F1X + i % 4] ^= (uint8_t)(i + 1);
        }
    }
    if (frames >= 2) {
        for (int i = 0; i < BDA_F2N; i++) {
            out[BDA_F2Y * W + BDA_F2X + i] ^= BDA_F2V;
        }
    }
}

// The drawing target's globals pointed at the model's bitmap while the engine's drawers draw the
// model's frame, with no current buffer, so nothing is marked; then everything restored.
typedef struct RefSave {
    uint8_t *bits;
    int16_t max_y, max_x, origin_y, origin_x, stride, rows;
    DRAWBUF *current;
    uint16_t color;
    RECT mda_rect;
} RefSave;

static RefSave ref_saved;

static void ref_begin(void)
{
    ref_saved.bits = g_gfx_target_bits;
    ref_saved.max_y = g_gfx_target_max_y;
    ref_saved.max_x = g_gfx_target_max_x;
    ref_saved.origin_y = g_gfx_target_origin_y;
    ref_saved.origin_x = g_gfx_target_origin_x;
    ref_saved.stride = g_gfx_target_stride;
    ref_saved.rows = g_gfx_target_rows;
    ref_saved.current = g_drawbuf_current;
    ref_saved.color = g_gfx_color;
    ref_saved.mda_rect = g_mda_dirty_rect;
    g_gfx_target_bits = m.tgt;
    g_gfx_target_max_y = H - 1;
    g_gfx_target_max_x = W - 1;
    g_gfx_target_origin_y = 0;
    g_gfx_target_origin_x = 0;
    g_gfx_target_stride = W;
    g_gfx_target_rows = H;
    g_drawbuf_current = NULL;
}

static void ref_end(void)
{
    g_gfx_target_bits = ref_saved.bits;
    g_gfx_target_max_y = ref_saved.max_y;
    g_gfx_target_max_x = ref_saved.max_x;
    g_gfx_target_origin_y = ref_saved.origin_y;
    g_gfx_target_origin_x = ref_saved.origin_x;
    g_gfx_target_stride = ref_saved.stride;
    g_gfx_target_rows = ref_saved.rows;
    g_drawbuf_current = ref_saved.current;
    g_gfx_color = ref_saved.color;
    g_mda_dirty_rect = ref_saved.mda_rect;
}

// One update of a model player at BIOS tick bios: frame 0 draws the key frame and marks its
// rectangle; else, due (delay 0 or bios at or past next), the delta frame unless a lone FFh, its
// rectangle marked, the next frame (after the last, 1), next = bios + delay. True when marked.
static bool manim_update(MAnim *a, uint32_t bios, RECT *mark)
{
    const uint8_t *d = a->data;
    if (a->frame == 0) {
        int16_t w = t_s16(le16(d + 4));
        int16_t h = t_s16(le16(d + 6));
        const uint8_t *p = d + le32(d + 12);
        ref_begin();
        for (int16_t row = 0; row < h; row++) {
            p += (uint16_t)mda_draw_rle_row(p, a->x, (int16_t)(a->y + row), w);
        }
        ref_end();
        *mark = (RECT){a->x, a->y, (int16_t)(a->x + w - 1), (int16_t)(a->y + h - 1)};
        a->frame = 1;
        a->next = bios + a->delay;
        return true;
    }
    if (a->delay != 0 && bios < a->next) {
        return false;
    }
    const uint8_t *p = d + le32(d + 12 + (uint32_t)(uint16_t)a->frame * 4u);
    bool drawn = false;
    if (*p != 0xFF) {
        ref_begin();
        mda_draw_delta(p, a->x, a->y);
        *mark = g_mda_dirty_rect;
        ref_end();
        drawn = true;
    }
    a->frame = (int16_t)(a->frame + 1);
    if ((uint16_t)a->frame == le16(d + 8)) {
        a->frame = 1;
    }
    a->next = bios + a->delay;
    return drawn;
}

static void manim_init(MAnim *a, const uint8_t *data, int16_t x, int16_t y)
{
    a->data = data;
    a->x = x;
    a->y = y;
    a->frame = 0;
    a->delay = le16(data + 10);
    a->next = 0;
}

// A rectangle marked: clipped to the screen as drawbuf_mark_dirty does; nothing when outside.
static void mark(RECT r)
{
    r.x1 = r.x1 < 0 ? 0 : r.x1;
    r.y1 = r.y1 < 0 ? 0 : r.y1;
    r.x2 = r.x2 > W - 1 ? (int16_t)(W - 1) : r.x2;
    r.y2 = r.y2 > H - 1 ? (int16_t)(H - 1) : r.y2;
    if (r.x1 > r.x2 || r.y1 > r.y2) {
        return;
    }
    if (m.marks_n >= (int)COUNT(m.marks)) {
        miss("too many marks");
        return;
    }
    m.marks[m.marks_n++] = r;
}

static int pending_count(void)
{
    int n = 0;
    for (int i = 0; i < tgt->n_update; i++) {
        n += tgt->update[i].flag != 0;
    }
    return n;
}

static const char *part_name(int part)
{
    static const char *const names[PARTS] = {"none", "zoom", "slide", "flash"};
    return part >= 0 && part < PARTS ? names[part] : "?";
}

static void compare_bytes(const char *what, const uint8_t *got, const uint8_t *want)
{
    for (int i = 0; i < SCREEN; i++) {
        if (got[i] != want[i]) {
            miss("%s pass %d: %s (%d, %d) is %02X, want %02X", part_name(m.part), pass_no(), what,
                 i % W, i / W, got[i], want[i]);
            return;
        }
    }
}

// The pass's marks against the pending list, in order; then copied into the expected screen.
static void marks_apply(void)
{
    int k = 0;
    for (int i = 0; i < tgt->n_update; i++) {
        if (tgt->update[i].flag == 0) {
            continue;
        }
        const RECT *r = &tgt->update[i].r;
        if (k >= m.marks_n) {
            miss("%s pass %d: an extra mark (%d, %d)-(%d, %d)", part_name(m.part), pass_no(), r->x1,
                 r->y1, r->x2, r->y2);
        } else if (memcmp(r, &m.marks[k], sizeof *r) != 0) {
            miss("%s pass %d: mark %d (%d, %d)-(%d, %d), want (%d, %d)-(%d, %d)", part_name(m.part),
                 pass_no(), k, r->x1, r->y1, r->x2, r->y2, m.marks[k].x1, m.marks[k].y1,
                 m.marks[k].x2, m.marks[k].y2);
        }
        k++;
    }
    if (k != m.marks_n) {
        miss("%s pass %d: %d marks, want %d", part_name(m.part), pass_no(), k, m.marks_n);
    }
    for (int j = 0; j < m.marks_n; j++) {
        const RECT *r = &m.marks[j];
        for (int y = r->y1; y <= r->y2; y++) {
            memcpy(m.scr + y * W + r->x1, m.tgt + y * W + r->x1, (size_t)(r->x2 - r->x1 + 1));
        }
    }
}

// A hold's save: the dirty rectangle and the layer, from the expected target as it stands (the
// previous pass's frame: the handler runs inside the next pass's game_poll).
static void model_save(const RECT *r)
{
    m.dirty = *r;
    m.layer_r = *r;
    int w = r->x2 - r->x1 + 1;
    for (int y = r->y1; y <= r->y2; y++) {
        memcpy(m.layer + (y - r->y1) * w, m.tgt + y * W + r->x1, (size_t)w);
    }
}

static void model_restore(void)
{
    const RECT *r = &m.layer_r;
    int w = r->x2 - r->x1 + 1;
    for (int y = r->y1; y <= r->y2; y++) {
        memcpy(m.tgt + y * W + r->x1, m.layer + (y - r->y1) * w, (size_t)w);
    }
}

// C-1: one zoom handler tick.
static void mz_tick(void)
{
    m.zt++;
    if (m.zt % 2 != 0) {
        return;
    }
    int i = m.zindex;
    if (m.zphase == 0) {
        if (i < 0 || i > 1 || m.pic[i] == NULL) {
            miss("zoom tick %u loads picture %d, which the case has not", (unsigned)m.zt, i);
            return;
        }
        m.zpic = i;
        m.zload[i] = m.zt;
        m.zscale = T_SCALE0;
        m.zphase = 1;
        return;
    }
    if (m.zphase == 1) {
        m.zscale = (int16_t)(m.zscale + T_STEP);
        if (m.zscale > T_SCALE_MAX) {
            m.zphase = 2;
            m.zhold = 0;
            m.zphase2[i] = m.zt;
        }
        return;
    }
    if (m.zphase != 2) {
        return;
    }
    m.zhold++;
    if (T_ZOOM_HOLD[i] >= m.zhold) {
        return;
    }
    m.zsave[i] = m.zt;
    model_save(&R_ZOOM_SAVE);
    m.zindex++;
    if (m.zindex != 2) {
        m.zphase = 0;
    } else {
        m.zphase = 3;
        m.zdone = m.zt;
    }
}

// C-3: one slide handler tick.
static void ms_tick(void)
{
    m.st++;
    if (m.st % 2 != 0) {
        return;
    }
    int i = m.sindex;
    if (m.sphase == 0) {
        if (i < 0 || i > 1 || m.pic[P_2ND + i] == NULL) {
            miss("slide tick %u loads picture %d, which the case has not", (unsigned)m.st, i);
            return;
        }
        m.spic = P_2ND + i;
        m.spos = (POINT){T_SLIDE_X[i], T_SLIDE_Y};
        m.sstep = (POINT){0, -1};
        m.sload[i] = m.st;
        m.sload_y[i] = m.spos.y;
        m.sphase = 1;
        return;
    }
    if (m.sphase == 1) {
        m.spos.x = (int16_t)(m.spos.x + m.sstep.x);
        m.spos.y = (int16_t)(m.spos.y + m.sstep.y);
        if (T_SLIDE_STOP[i] > m.spos.y) {
            m.sphase = 2;
            m.shold = 0;
            m.sphase2[i] = m.st;
            m.sphase2_y[i] = m.spos.y;
        }
        return;
    }
    if (m.sphase != 2) {
        return;
    }
    m.shold++;
    if (T_SLIDE_HOLD[i] >= m.shold) {
        return;
    }
    m.ssave[i] = m.st;
    model_save(&R_SLIDE_SAVE);
    m.sindex++;
    if (m.sindex != 2) {
        m.sphase = 0;
    } else {
        m.sphase = 3;
        m.sdone = m.st;
    }
}

// The handlers' ticks up to g_sj's counters (a pass runs one or two: R-5).
static void zoom_advance(void)
{
    uint32_t want = g_sj.title_zoom_ticks;
    if (want < m.zt || want - m.zt > 2000) {
        miss("zoom ticks %u after %u", (unsigned)want, (unsigned)m.zt);
        return;
    }
    while (m.zt != want && m.miss[0] == '\0') {
        mz_tick();
    }
}

static void slide_advance(void)
{
    uint32_t want = g_sj.title_slide_ticks;
    if (want < m.st || want - m.st > 2000) {
        miss("slide ticks %u after %u", (unsigned)want, (unsigned)m.st);
        return;
    }
    while (m.st != want && m.miss[0] == '\0') {
        ms_tick();
    }
}

// g_sj's handler fields against the model; with deref, title_pic's bytes too (inside a part,
// where the picture is live).
static void check_zoom(bool deref)
{
    if (g_sj.title_zoom_scale != m.zscale || g_sj.title_zoom_phase != m.zphase ||
        g_sj.title_zoom_hold_count != m.zhold || g_sj.title_zoom_index != m.zindex) {
        miss("zoom at tick %u: scale %d phase %d hold %d index %d, want %d %d %d %d",
             (unsigned)m.zt, g_sj.title_zoom_scale, g_sj.title_zoom_phase,
             g_sj.title_zoom_hold_count, g_sj.title_zoom_index, m.zscale, m.zphase, m.zhold,
             m.zindex);
    }
    if (deref) {
        if (m.zpic < 0 ? g_sj.title_pic != NULL
                       : g_sj.title_pic == NULL ||
                             memcmp(g_sj.title_pic, m.pic[m.zpic], pics[m.zpic].size) != 0) {
            miss("zoom at tick %u: title_pic is not picture %d", (unsigned)m.zt, m.zpic);
        }
    }
}

static void check_slide(bool deref)
{
    if (g_sj.title_slide_phase != m.sphase || g_sj.title_slide_hold_count != m.shold ||
        g_sj.title_slide_index != m.sindex || g_sj.title_slide_pos.x != m.spos.x ||
        g_sj.title_slide_pos.y != m.spos.y || g_sj.title_slide_step.x != m.sstep.x ||
        g_sj.title_slide_step.y != m.sstep.y) {
        miss("slide at tick %u: phase %d hold %d index %d pos (%d, %d) step (%d, %d), want %d %d "
             "%d (%d, %d) (%d, %d)",
             (unsigned)m.st, g_sj.title_slide_phase, g_sj.title_slide_hold_count,
             g_sj.title_slide_index, g_sj.title_slide_pos.x, g_sj.title_slide_pos.y,
             g_sj.title_slide_step.x, g_sj.title_slide_step.y, m.sphase, m.shold, m.sindex,
             m.spos.x, m.spos.y, m.sstep.x, m.sstep.y);
    }
    if (deref && (m.spic < 0 || g_sj.title_pic == NULL ||
                  memcmp(g_sj.title_pic, m.pic[m.spic], pics[m.spic].size) != 0)) {
        miss("slide at tick %u: title_pic is not picture %d", (unsigned)m.st, m.spic);
    }
}

static void check_dirty(void)
{
    if (memcmp(&g_sj.title_dirty, &m.dirty, sizeof m.dirty) != 0) {
        miss("%s pass %d: title_dirty (%d, %d)-(%d, %d), want (%d, %d)-(%d, %d)", part_name(m.part),
             pass_no(), g_sj.title_dirty.x1, g_sj.title_dirty.y1, g_sj.title_dirty.x2,
             g_sj.title_dirty.y2, m.dirty.x1, m.dirty.y1, m.dirty.x2, m.dirty.y2);
    }
}

// The sphere's update of every pass, at the time the pass drew.
static void sphere_step(void)
{
    m.sphere_updates++;
    RECT r;
    if (manim_update(&m.sphere, bios_at(m.last_now), &r)) {
        mark(r);
    }
}

// The zoom starts: the background (synthetic: NEBULA1 and SPINN's whole play; the sandbox's: the
// target as the first pass left it, the sphere's key frame over its own rectangle), the screen as
// SPINN left it, (31, 100)-(292, 129) saved and dirty.
static void zoom_begin(void)
{
    m.part = PART_ZOOM;
    m.zt = 0;
    m.zscale = m.zphase = m.zhold = m.zindex = 0;
    m.zpic = -1;
    if (m.sandbox) {
        memcpy(m.bg, tgt->bits, SCREEN);
        memcpy(m.scr, g_screen, SCREEN);
    } else {
        bg_synth(m.bg, 2);
        memcpy(m.scr, m.bg, SCREEN);
    }
    memcpy(m.tgt, m.bg, SCREEN);
    model_save(&R_ZOOM);
}

// The slide starts: (115, 151)-(210, 199) saved anew from the zoom's last frame.
static void slide_begin(void)
{
    m.part = PART_SLIDE;
    m.st = 0;
    m.shold = m.sphase = m.sindex = 0;
    m.spos = (POINT){0, 0};
    m.sstep = (POINT){0, 0};
    m.spic = -1;
    model_save(&R_SLIDE);
}

static void zoom_pass(void)
{
    check_zoom(true);
    check_dirty();
    compare_bytes("screen", g_screen, m.scr);
    model_restore();
    const uint8_t *pic = m.zpic >= 0 ? m.pic[m.zpic] : NULL;
    int16_t h = t_size(m.zscale, pic != NULL ? t_s16(le16(pic + 6)) : (int16_t)T_NULL_H);
    int16_t w = t_size(m.zscale, pic != NULL ? t_s16(le16(pic + 4)) : (int16_t)T_NULL_W);
    if (m.passes[PART_ZOOM] == 0) {
        m.first_phase = m.zphase;
        m.first_pic_null = g_sj.title_pic == NULL;
    }
    if (m.zphase != 0) {
        if (pic == NULL) {
            miss("zoom pass %d draws no picture", m.passes[PART_ZOOM] + 1);
        } else {
            int16_t pw = t_s16(le16(pic + 4));
            int16_t ph = t_s16(le16(pic + 6));
            int16_t dx = (int16_t)((W - 1) / 2 - w / 2);
            int16_t dy = (int16_t)((H - 1) / 2 - h / 2 + T_ZOOM_DY[m.zindex]);
            RECT view = {0, 0, W - 1, H - 1};
            gfx_blit_scaled_clipped(1, pic + 9, pw, ph, 0, 0, pw, ph, m.tgt, W, dx, dy, w, h,
                                    &view);
            m.zx[m.zpic] = dx;
            m.zy[m.zpic] = dy;
            m.zw[m.zpic] = w;
            m.zh[m.zpic] = h;
        }
    }
    m.marks_n = 0;
    sphere_step();
    mark(m.dirty);
    compare_bytes("target", tgt->bits, m.tgt);
    marks_apply();
    m.zt_pass = m.zt;
    m.passes[PART_ZOOM]++;
}

static void slide_pass(void)
{
    check_slide(true);
    check_dirty();
    compare_bytes("screen", g_screen, m.scr);
    model_restore();
    m.marks_n = 0;
    if (m.spic < 0) {
        miss("slide pass %d has no picture", m.passes[PART_SLIDE] + 1);
    } else {
        uint8_t *pic = m.pic[m.spic];
        int16_t x = m.spos.x;
        int16_t y = m.spos.y;
        RECT r = {x, y, (int16_t)(x + t_s16(le16(pic + 4)) - 1),
                  (int16_t)(y + t_s16(le16(pic + 6)) - 1)};
        if (!(x > W - 1 || r.x2 < 0 || y > H - 1 || r.y2 < 0)) {
            mark(r);
        }
        ref_begin();
        msh_draw_clipped(pic, x, y);
        ref_end();
        m.slx[m.spic - P_2ND] = x;
        m.sly[m.spic - P_2ND] = y;
    }
    sphere_step();
    mark(m.dirty);
    compare_bytes("target", tgt->bits, m.tgt);
    marks_apply();
    m.st_pass = m.st;
    m.passes[PART_SLIDE]++;
}

static void flash_pass(uint64_t now, int pending)
{
    if (g_timer_ticks >= T_FLASH_TICKS) {
        miss("flash pass %d at g_timer_ticks %u", m.passes[PART_FLASH] + 1, g_timer_ticks);
    }
    if (pending == 0 && !on_retrace(now)) {
        miss("flash pass %d: a wait to %llu ns, no retrace", m.passes[PART_FLASH] + 1,
             (unsigned long long)now);
    }
    compare_bytes("screen", g_screen, m.scr);
    m.marks_n = 0;
    if (m.flash_done == 0) {
        RECT r;
        m.flash_calls++;
        if (manim_update(&m.flash, bios_at(m.last_now), &r)) {
            mark(r);
        }
    }
    if (m.flash.frame == T_FLASH_LAST) {
        m.flash_done++;
        m.flash_was20 = true;
    }
    sphere_step();
    compare_bytes("target", tgt->bits, m.tgt);
    marks_apply();
    m.ticks_pass = g_timer_ticks;
    m.passes[PART_FLASH]++;
}

// The observer's part: the zoom seen once its background is saved and its first frame pending;
// each part's handler advanced to g_sj's counter, the next part begun at phase 3 (the pass that
// reaches it draws nothing); a zoom or slide pass checked at its present, which always marks; in
// 2flash's part, after the one wait game_poll makes before its first pass, every wait is a pass's
// present.
static void frame_check(uint64_t now)
{
    m.pass_now = false;
    if (!m.armed) {
        return;
    }
    int pending = pending_count();
    if (m.part == PART_NONE) {
        if (g_sj.title_layer == NULL || pending == 0) {
            return;
        }
        zoom_begin();
    }
    if (m.part == PART_ZOOM) {
        zoom_advance();
        if (m.zphase == 3) {
            slide_begin();
        } else {
            if (pending > 0) {
                zoom_pass();
                m.pass_now = true;
            }
            return;
        }
    }
    if (m.part == PART_SLIDE) {
        slide_advance();
        if (m.sphase == 3) {
            m.part = PART_FLASH;
            m.flash_idle = true;
        } else {
            if (pending > 0) {
                slide_pass();
                m.pass_now = true;
            }
            return;
        }
    }
    if (m.flash_idle && pending == 0) {
        m.flash_idle = false;
        return;
    }
    m.flash_idle = false;
    flash_pass(now, pending);
    m.pass_now = true;
}

// Before the call: the model cleared and armed; the players at frame 0.
static void model_arm(bool sandbox, int16_t sphere_x, int16_t sphere_y)
{
    memset(&m, 0, sizeof m);
    m.armed = true;
    m.sandbox = sandbox;
    m.first_phase = -1;
    for (int i = 0; i < PICS; i++) {
        m.pic[i] = pics[i].bytes;
    }
    manim_init(&m.sphere, sphere_file.bytes, sphere_x, sphere_y);
    manim_init(&m.flash, flash_file.bytes, T_FLASH_X, T_FLASH_Y);
    m.last_now = host_time_ns();
}

// After the return: the handlers advanced to their counters and checked; the last frame and
// screen (a pass ended by input or phase 3 draws nothing); then the check disarmed.
static void frame_final(void)
{
    if (m.part != PART_NONE) {
        zoom_advance();
        check_zoom(false);
        if (m.part == PART_ZOOM && g_sj.title_slide_ticks != 0) {
            m.part = PART_SLIDE;
            m.st = 0;
            m.spic = -1;
        }
        if (m.part >= PART_SLIDE) {
            slide_advance();
            check_slide(false);
        }
        compare_bytes("final target", tgt->bits, m.tgt);
        compare_bytes("final screen", g_screen, m.scr);
    }
    m.armed = false;
}

// ------------------------------------------------------------------------- the time observer

// Host events pushed when a pass's present shows that the next pass's handler or clock reaches a
// count (its game_poll runs one handler tick per 10-ms boundary this wait crossed), or, for
// SPINN, a time after its palette was first seen.
typedef enum { TRIG_ZOOM, TRIG_SLIDE, TRIG_FLASH, TRIG_BDA_MS } TrigKind;

typedef struct Action {
    TrigKind kind;
    uint32_t at;
    HostInput in;
    bool done;
} Action;

static Action acts[16];
static int acts_n;
static bool bda_seen;
static uint64_t bda_seen_at;

static bool all_bytes(const uint8_t *p, size_t n, uint8_t v)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != v) {
            return false;
        }
    }
    return true;
}

static void triggers(uint64_t now)
{
    if (!bda_seen && all_bytes(g_palette, PAL, BDA_PAL)) {
        bda_seen = true;
        bda_seen_at = now;
    }
    uint32_t crossed = (uint32_t)(now / TICK_NS - m.last_now / TICK_NS);
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done) {
            continue;
        }
        bool fire = false;
        switch (a->kind) {
        case TRIG_ZOOM:
            fire = m.pass_now && m.part == PART_ZOOM && g_sj.title_zoom_ticks + crossed >= a->at;
            break;
        case TRIG_SLIDE:
            fire = m.pass_now && m.part == PART_SLIDE && g_sj.title_slide_ticks + crossed >= a->at;
            break;
        case TRIG_FLASH:
            fire = m.pass_now && m.part == PART_FLASH && g_timer_ticks + crossed >= a->at;
            break;
        case TRIG_BDA_MS:
            fire = bda_seen && now >= bda_seen_at + (uint64_t)a->at * MS;
            break;
        }
        if (fire) {
            a->done = host_push_input(&a->in);
        }
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    frame_check(now);
    triggers(now);
    if (m.armed) {
        m.last_now = now;
    }
}

static void push(TrigKind kind, uint32_t at, HostInput in)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    a->kind = kind;
    a->at = at;
    a->in = in;
    a->done = false;
}

// A key's make and break.
static void key(TrigKind kind, uint32_t at, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    push(kind, at, make);
    push(kind, at, brk);
}

// A screen case: the screen, the observer at time 0, nothing pushed.
static void scr_case(void)
{
    screen();
    acts_n = 0;
    bda_seen = false;
    memset(&m, 0, sizeof m);
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
}

// --------------------------------------------------------------------------------- the runs

// A run: the screen, g_sj at its image with the sphere loaded as sj_main will, the model armed;
// the live blocks before the call.
static size_t run_begin(bool sandbox, int16_t sphere_x, int16_t sphere_y)
{
    scr_case();
    title_reset();
    g_sj.title_sphere = mda_load("sphere", sphere_x, sphere_y);
    if (g_sj.title_sphere == NULL) {
        exit(98);
    }
    model_arm(sandbox, sphere_x, sphere_y);
    return mem_test_live();
}

// After the call: the final check, then the sphere and the target freed.
static void run_end(void)
{
    if (m.armed) {
        frame_final();
    }
    mda_free(g_sj.title_sphere);
    g_sj.title_sphere = NULL;
    drawbuf_free(tgt);
    tgt = NULL;
}

static bool run_ok(void)
{
    if (m.miss[0] != '\0') {
        fprintf(stderr, "frame check: %s\n", m.miss);
        return false;
    }
    return true;
}

// ------------------------------------------------------------------------------------ helpers

#define CASE_BEGIN(leaf, omit, flashes) ASSERT_TRUE(setup((leaf), (omit), (flashes)))
#define CASE_END()                                                                                 \
    do {                                                                                           \
        shutdown_init();                                                                           \
        files_free();                                                                              \
    } while (0)

// A unit case: the screen and virtual time with the observer, nothing armed.
#define UNIT_CASE(leaf, omit)                                                                      \
    do {                                                                                           \
        CASE_BEGIN((leaf), (omit), FLASH_FRAMES);                                                  \
        scr_case();                                                                                \
    } while (0)

// Logging shutdown handlers L0-L10.
static char hlog[128];

static void log_word(const char *w)
{
    size_t len = strlen(hlog);
    snprintf(hlog + len, sizeof hlog - len, "%s%s", len > 0 ? " " : "", w);
}

#define LOGGER(n)                                                                                  \
    static void logger_##n(void) { log_word("L" #n); }
LOGGER(0)
LOGGER(1)
LOGGER(2)
LOGGER(3)
LOGGER(4)
LOGGER(5)
LOGGER(6)
LOGGER(7)
LOGGER(8)
LOGGER(10)

static void (*const loggers[9])(void) = {logger_0, logger_1, logger_2, logger_3, logger_4,
                                         logger_5, logger_6, logger_7, logger_8};

static void nine_loggers(void)
{
    shutdown_init();
    for (int i = 0; i < 9; i++) {
        shutdown_register(loggers[i], "log");
    }
}

static const char *const LOG_9 = "L8 L7 L6 L5 L4 L3 L2 L1 L0";
static const char *const LOG_10 = "L10 L8 L7 L6 L5 L4 L3 L2 L1 L0";

// All ten slots free: ten loggers fit and run; the slots cleared after.
static bool slots_free(void)
{
    for (int i = 0; i < 9; i++) {
        shutdown_register(loggers[i], "log");
    }
    shutdown_register(logger_10, "log");
    hlog[0] = '\0';
    shutdown_run_all();
    shutdown_init();
    bool ok = strcmp(hlog, LOG_10) == 0;
    if (!ok) {
        fprintf(stderr, "slots: \"%s\"\n", hlog);
    }
    return ok;
}

// No handler tick comes any more: 40 polls leave both counters while the clock moves on.
static bool handler_off(void)
{
    uint32_t z = g_sj.title_zoom_ticks;
    uint32_t s = g_sj.title_slide_ticks;
    uint16_t ticks = g_timer_ticks;
    for (int i = 0; i < 40; i++) {
        game_poll();
    }
    bool ok = g_sj.title_zoom_ticks == z && g_sj.title_slide_ticks == s &&
              (uint16_t)(g_timer_ticks - ticks) >= 30;
    if (!ok) {
        fprintf(stderr, "a handler tick after the stop: zoom %u -> %u, slide %u -> %u\n",
                (unsigned)z, (unsigned)g_sj.title_zoom_ticks, (unsigned)s,
                (unsigned)g_sj.title_slide_ticks);
    }
    return ok;
}

// Every field of a and b equal (no memcmp: padding).
static bool sj_equal(const SjState *a, const SjState *b)
{
    return a->quit_to_dos == b->quit_to_dos && a->title_pic == b->title_pic &&
           a->title_layer == b->title_layer && a->title_sphere == b->title_sphere &&
           a->mouse_cursor_image == b->mouse_cursor_image && a->main_drawbuf == b->main_drawbuf &&
           a->title_in_handler == b->title_in_handler &&
           memcmp(&a->title_event, &b->title_event, sizeof a->title_event) == 0 &&
           a->title_result.id == b->title_result.id &&
           a->title_result.value == b->title_result.value && a->title_play == b->title_play &&
           a->title_ticks == b->title_ticks && a->title_buttons == b->title_buttons &&
           memcmp(&a->title_dirty, &b->title_dirty, sizeof a->title_dirty) == 0 &&
           a->title_slide_ticks == b->title_slide_ticks &&
           a->title_slide_hold_count == b->title_slide_hold_count &&
           a->title_slide_phase == b->title_slide_phase &&
           a->title_slide_pos.x == b->title_slide_pos.x &&
           a->title_slide_pos.y == b->title_slide_pos.y &&
           a->title_slide_step.x == b->title_slide_step.x &&
           a->title_slide_step.y == b->title_slide_step.y &&
           a->title_slide_index == b->title_slide_index &&
           a->title_zoom_ticks == b->title_zoom_ticks &&
           a->title_zoom_scale == b->title_zoom_scale &&
           a->title_zoom_phase == b->title_zoom_phase &&
           a->title_zoom_hold_count == b->title_zoom_hold_count &&
           a->title_zoom_index == b->title_zoom_index;
}

// Every field off zero; the pointers name the case's dummies, which nothing frees.
static uint8_t dummy_bytes[16];
static GFX_LAYER dummy_layer;
static MDA_ANIM dummy_anim;
static DRAWBUF dummy_drawbuf;
static GADGET dummy_gadget;

static void sj_off(void)
{
    g_sj.quit_to_dos = 1;
    g_sj.title_pic = dummy_bytes;
    g_sj.title_layer = &dummy_layer;
    g_sj.title_sphere = &dummy_anim;
    g_sj.mouse_cursor_image = dummy_bytes + 1;
    g_sj.main_drawbuf = &dummy_drawbuf;
    g_sj.title_in_handler = 2;
    g_sj.title_event = (INPUT_EVENT){1, 2, 3, 4, 5, 6, 7, 8};
    g_sj.title_result.id = 9;
    g_sj.title_result.value = 10;
    g_sj.title_play = 11;
    g_sj.title_ticks = 12;
    g_sj.title_buttons = &dummy_gadget;
    g_sj.title_dirty = (RECT){13, 14, 15, 16};
    g_sj.title_slide_ticks = 17;
    g_sj.title_slide_hold_count = 18;
    g_sj.title_slide_phase = 19;
    g_sj.title_slide_pos = (POINT){20, 21};
    g_sj.title_slide_step = (POINT){22, 23};
    g_sj.title_slide_index = 24;
    g_sj.title_zoom_ticks = 25;
    g_sj.title_zoom_scale = 26;
    g_sj.title_zoom_phase = 27;
    g_sj.title_zoom_hold_count = 28;
    g_sj.title_zoom_index = 29;
}

static bool sj_zero(void)
{
    static const SjState zero = {0};
    return sj_equal(&g_sj, &zero) && g_sj.title_event.x == 0 && g_sj.title_event.type == 0;
}

static bool zoom_is(int16_t scale, int16_t phase, int16_t hold, int16_t index)
{
    bool ok = g_sj.title_zoom_scale == scale && g_sj.title_zoom_phase == phase &&
              g_sj.title_zoom_hold_count == hold && g_sj.title_zoom_index == index;
    if (!ok) {
        fprintf(stderr, "zoom {scale %d, phase %d, hold %d, index %d}, want {%d, %d, %d, %d}\n",
                g_sj.title_zoom_scale, g_sj.title_zoom_phase, g_sj.title_zoom_hold_count,
                g_sj.title_zoom_index, scale, phase, hold, index);
    }
    return ok;
}

static bool slide_is(int16_t x, int16_t y, int16_t sx, int16_t sy, int16_t phase, int16_t hold,
                     int16_t index)
{
    bool ok = g_sj.title_slide_pos.x == x && g_sj.title_slide_pos.y == y &&
              g_sj.title_slide_step.x == sx && g_sj.title_slide_step.y == sy &&
              g_sj.title_slide_phase == phase && g_sj.title_slide_hold_count == hold &&
              g_sj.title_slide_index == index;
    if (!ok) {
        fprintf(stderr,
                "slide {(%d, %d), (%d, %d), phase %d, hold %d, index %d}, want {(%d, %d), (%d, "
                "%d), %d, %d, %d}\n",
                g_sj.title_slide_pos.x, g_sj.title_slide_pos.y, g_sj.title_slide_step.x,
                g_sj.title_slide_step.y, g_sj.title_slide_phase, g_sj.title_slide_hold_count,
                g_sj.title_slide_index, x, y, sx, sy, phase, hold, index);
    }
    return ok;
}

static bool rect_is(const RECT *r, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    bool ok = r->x1 == x1 && r->y1 == y1 && r->x2 == x2 && r->y2 == y2;
    if (!ok) {
        fprintf(stderr, "rect (%d, %d)-(%d, %d), want (%d, %d)-(%d, %d)\n", r->x1, r->y1, r->x2,
                r->y2, x1, y1, x2, y2);
    }
    return ok;
}

// title_pic holds picture i's bytes.
static bool pic_is(int i)
{
    return g_sj.title_pic != NULL && memcmp(g_sj.title_pic, pics[i].bytes, pics[i].size) == 0;
}

// The layer is the rectangle of the target's pixels.
static bool layer_is(const GFX_LAYER *layer, int16_t x1, int16_t y1, int16_t x2, int16_t y2)
{
    if (layer == NULL || !rect_is(&layer->r, x1, y1, x2, y2) || layer->pixels == NULL) {
        return false;
    }
    int w = x2 - x1 + 1;
    for (int y = y1; y <= y2; y++) {
        if (memcmp(layer->pixels + (y - y1) * w, tgt->bits + y * W + x1, (size_t)w) != 0) {
            return false;
        }
    }
    return true;
}

// A tick that must change only its counter.
static bool only_ticks(void (*tick)(void), bool zoom, uint32_t from, uint32_t to)
{
    if (zoom) {
        g_sj.title_zoom_ticks = from;
    } else {
        g_sj.title_slide_ticks = from;
    }
    SjState want = g_sj;
    if (zoom) {
        want.title_zoom_ticks = to;
    } else {
        want.title_slide_ticks = to;
    }
    tick();
    return sj_equal(&g_sj, &want);
}

// ---------------------------------------------------------------------------- the zoom's start

// ZS-1: every field off zero; title_zoom_start: the zoom's five zero, title_pic NULL (the dummy not
// freed), the view the whole screen, the rest unchanged, the clock at 1; one game_poll runs the
// handler once (count 1, odd: nothing else).
UTEST(sequence, ZS_1_zoom_start)
{
    UNIT_CASE("zs1", 0);
    sj_off();
    SjState want = g_sj;
    want.title_zoom_ticks = 0;
    want.title_zoom_scale = 0;
    want.title_zoom_phase = 0;
    want.title_zoom_hold_count = 0;
    want.title_zoom_index = 0;
    want.title_pic = NULL;
    g_timer_ticks = 500;
    g_view_rect = (RECT){5, 6, 7, 8}; /* off the result, so x1 = 0 and y1 = 0 show */
    title_zoom_start();
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    EXPECT_TRUE(rect_is(&g_view_rect, 0, 0, 319, 199));
    EXPECT_EQ(N(1), N(g_timer_ticks));
    game_poll();
    want.title_zoom_ticks = 1;
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    title_zoom_stop();
    CASE_END();
}

// ZS-2: a 100 x 60 screen: the view (0, 0)-(99, 59).
UTEST(sequence, ZS_2_view)
{
    UNIT_CASE("zs2", 0);
    g_screen_width = 100;
    g_screen_height = 60;
    g_view_rect = (RECT){5, 6, 7, 8};
    title_zoom_start();
    EXPECT_TRUE(rect_is(&g_view_rect, 0, 0, 99, 59));
    title_zoom_stop();
    CASE_END();
}

// SS-1: every field off zero, no 2ND.MSH; title_slide_start: the slide's six zero but its count 1
// (the direct call: nothing opened, no fatal), title_pic NULL, the view, the rest unchanged; with
// 2ND.MSH added, one game_poll: count 2, 2ND loaded at (121, 205).
UTEST(sequence, SS_1_slide_start)
{
    UNIT_CASE("ss1", OMIT_2ND);
    sj_off();
    SjState want = g_sj;
    want.title_slide_ticks = 1;
    want.title_slide_hold_count = 0;
    want.title_slide_phase = 0;
    want.title_slide_pos = (POINT){0, 0};
    want.title_slide_step = (POINT){0, 0};
    want.title_slide_index = 0;
    want.title_pic = NULL;
    size_t live = mem_test_live();
    g_view_rect = (RECT){5, 6, 7, 8}; /* off the result, so x1 = 0 and y1 = 0 show */
    title_slide_start();
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    EXPECT_TRUE(rect_is(&g_view_rect, 0, 0, 319, 199));
    EXPECT_EQ(N(1), N(g_timer_ticks));
    EXPECT_EQ(N(live), N(mem_test_live()));
    ASSERT_TRUE(put(SPECS[P_2ND].file, pics[P_2ND].bytes, pics[P_2ND].size));
    ASSERT_TRUE(content_set_installation(fx.game));
    game_poll();
    EXPECT_EQ(N(2), N(g_sj.title_slide_ticks));
    EXPECT_TRUE(pic_is(P_2ND));
    EXPECT_TRUE(slide_is(121, 205, 0, -1, 1, 0, 0));
    title_slide_stop();
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// HND-1: with nine loggers, each start takes the tenth slot (L10 finds none); run_all calls the
// stop from slot 9, which turns the handler off and unregisters itself, so L10 then fits.
UTEST(sequence, HND_1_handlers)
{
    UNIT_CASE("hnd1", 0);
    for (int k = 0; k < 2; k++) {
        nine_loggers();
        if (k == 0) {
            title_zoom_start();
        } else {
            title_slide_start();
        }
        shutdown_register(logger_10, "log");
        hlog[0] = '\0';
        shutdown_run_all();
        EXPECT_STREQ(LOG_9, hlog);
        EXPECT_TRUE(handler_off());
        shutdown_register(logger_10, "log");
        hlog[0] = '\0';
        shutdown_run_all();
        EXPECT_STREQ(LOG_10, hlog);
    }
    CASE_END();
}

// ---------------------------------------------------------------------------- the zoom's handler

// ZT-1: count 0, phase 0, no PIRATE.MSH: count 1 and nothing else (no open, no fatal).
UTEST(sequence, ZT_1_odd)
{
    UNIT_CASE("zt1", OMIT_PIRATE);
    EXPECT_TRUE(only_ticks(title_zoom_tick, true, 0, 1));
    CASE_END();
}

// ZT-2: count 1, phase 0, index 0, no picture: count 2, PIRATE (252 wide), scale 100, phase 1,
// one more live block.
UTEST(sequence, ZT_2_load_pirate)
{
    UNIT_CASE("zt2", 0);
    size_t live = mem_test_live();
    g_sj.title_zoom_ticks = 1;
    title_zoom_tick();
    EXPECT_EQ(N(2), N(g_sj.title_zoom_ticks));
    EXPECT_TRUE(pic_is(P_PIRATE));
    EXPECT_EQ(N(252), N(le16(g_sj.title_pic + 4)));
    EXPECT_TRUE(zoom_is(100, 1, 0, 0));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    mem_free(g_sj.title_pic, NULL);
    CASE_END();
}

// ZT-3: as ZT-2 with index 1 and a block as the picture: the block freed, ADND2 (209 wide).
UTEST(sequence, ZT_3_load_adnd2)
{
    UNIT_CASE("zt3", 0);
    g_sj.title_pic = mem_alloc("old", 16);
    ASSERT_TRUE(g_sj.title_pic != NULL);
    size_t live = mem_test_live();
    g_sj.title_zoom_ticks = 1;
    g_sj.title_zoom_index = 1;
    title_zoom_tick();
    EXPECT_TRUE(pic_is(P_ADND2));
    EXPECT_EQ(N(209), N(le16(g_sj.title_pic + 4)));
    EXPECT_TRUE(zoom_is(100, 1, 0, 1));
    EXPECT_EQ(N(live), N(mem_test_live()));
    mem_free(g_sj.title_pic, NULL);
    CASE_END();
}

// ZT-4: phase 1 from scale 4076: 4096, still phase 1; from 4077 (hold 7): 4097, phase 2, hold 0.
UTEST(sequence, ZT_4_scale_limit)
{
    UNIT_CASE("zt4", 0);
    g_sj.title_zoom_phase = 1;
    g_sj.title_zoom_ticks = 1;
    g_sj.title_zoom_scale = 4076;
    title_zoom_tick();
    EXPECT_TRUE(zoom_is(4096, 1, 0, 0));
    g_sj.title_zoom_ticks = 3;
    g_sj.title_zoom_scale = 4077;
    g_sj.title_zoom_hold_count = 7;
    title_zoom_tick();
    EXPECT_TRUE(zoom_is(4097, 2, 0, 0));
    CASE_END();
}

// ZT-5: phase 2, index 0: from hold 0, 1 and nothing else; from hold 1: (49, 115)-(271, 177)
// dirty, the old layer freed, the new one the target's pixels there, index 1, phase 0.
UTEST(sequence, ZT_5_hold_pirate)
{
    UNIT_CASE("zt5", 0);
    g_sj.title_layer = gfx_layer_save(0, 0, 9, 9, NULL);
    ASSERT_TRUE(g_sj.title_layer != NULL);
    g_sj.title_zoom_phase = 2;
    g_sj.title_zoom_hold_count = 0;
    g_sj.title_zoom_ticks = 1;
    SjState want = g_sj;
    want.title_zoom_ticks = 2;
    want.title_zoom_hold_count = 1;
    title_zoom_tick();
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    int blocks = draw_test_live_blocks();
    g_sj.title_zoom_ticks = 3;
    title_zoom_tick();
    EXPECT_TRUE(rect_is(&g_sj.title_dirty, 49, 115, 271, 177));
    EXPECT_TRUE(layer_is(g_sj.title_layer, 49, 115, 271, 177));
    EXPECT_EQ(N(blocks), N(draw_test_live_blocks()));
    EXPECT_TRUE(zoom_is(0, 0, 2, 1));
    gfx_layer_free(g_sj.title_layer);
    CASE_END();
}

// ZT-6: phase 2, index 1: from hold 24, 25 and nothing else; from 25: saved, index 2, phase 3.
UTEST(sequence, ZT_6_hold_adnd2)
{
    UNIT_CASE("zt6", 0);
    g_sj.title_layer = gfx_layer_save(0, 0, 9, 9, NULL);
    ASSERT_TRUE(g_sj.title_layer != NULL);
    g_sj.title_zoom_phase = 2;
    g_sj.title_zoom_index = 1;
    g_sj.title_zoom_hold_count = 24;
    g_sj.title_zoom_ticks = 1;
    SjState want = g_sj;
    want.title_zoom_ticks = 2;
    want.title_zoom_hold_count = 25;
    title_zoom_tick();
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    g_sj.title_zoom_ticks = 3;
    title_zoom_tick();
    EXPECT_TRUE(rect_is(&g_sj.title_dirty, 49, 115, 271, 177));
    EXPECT_TRUE(layer_is(g_sj.title_layer, 49, 115, 271, 177));
    EXPECT_TRUE(zoom_is(0, 3, 26, 2));
    gfx_layer_free(g_sj.title_layer);
    CASE_END();
}

// ZT-7: phases 3, 4 and -1 at an even count: only the count changes.
UTEST(sequence, ZT_7_other_phases)
{
    UNIT_CASE("zt7", 0);
    static const int16_t phases[3] = {3, 4, -1};
    for (int i = 0; i < 3; i++) {
        g_sj.title_zoom_phase = phases[i];
        g_sj.title_zoom_scale = 50;
        g_sj.title_zoom_hold_count = 5;
        EXPECT_TRUE(only_ticks(title_zoom_tick, true, 7, 8));
    }
    CASE_END();
}

// ZT-8: phase 1 across the 32-bit count: FFFFh to 10000h (even: scale + 20); FFFFFFFFh to 0 (even:
// + 20); FFFEh to FFFFh (odd: nothing).
UTEST(sequence, ZT_8_count_carry)
{
    UNIT_CASE("zt8", 0);
    g_sj.title_zoom_phase = 1;
    g_sj.title_zoom_scale = 200;
    g_sj.title_zoom_ticks = 0xFFFFu;
    title_zoom_tick();
    EXPECT_EQ(N(0x10000), N(g_sj.title_zoom_ticks));
    EXPECT_EQ(N(220), N(g_sj.title_zoom_scale));
    g_sj.title_zoom_ticks = 0xFFFFFFFFu;
    title_zoom_tick();
    EXPECT_EQ(N(0), N(g_sj.title_zoom_ticks));
    EXPECT_EQ(N(240), N(g_sj.title_zoom_scale));
    EXPECT_TRUE(only_ticks(title_zoom_tick, true, 0xFFFEu, 0xFFFFu));
    CASE_END();
}

// [DR-1.0.1 #375] The kept calls of kind with number (for a play or a sound; else 0); -1 when the
// record did not fit (R-2).
static int rec_count(AudioCallKind kind, int number)
{
    int n = 0;
    for (int i = 0; i < g_rec_n && i < REC_MAX; i++) {
        n += g_rec[i].kind == kind && g_rec[i].number == number;
    }
    return g_rec_n <= REC_MAX ? n : -1;
}

// [DR-1.0.1 #375] CP_375 D-2, a song that plays (TA-1.0.1.12 §4.10, AD-14): song 0 of 12 ticks and
// the library in the case's installation, Mel started in virtual time and the song played; true
// when it plays. The record is cleared after.
static bool song_playing(void)
{
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    audio_reset();
    if (!audio_test_write_song(fx.game, 0, 12, lib, 2) ||
        !audio_test_write_library(fx.game, lib, 2) || !content_set_installation(fx.game)) {
        return false;
    }
    sound_init();
    mel_music_play(0);
    g_rec_n = 0;
    return mel_music_is_playing() != 0;
}

// A second of port time on: the 12 ticks have ended.
static void second_later(void) { host_advance_to_ns(host_time_ns() + 1000 * MS); }

// [DR-1.0.1 #375] One call of tick from count, in phase (zoom: zoom's fields, else the slide's);
// the record of that call alone.
static const char *tick_rec(bool zoom, uint32_t count, int16_t phase)
{
    if (zoom) {
        g_sj.title_zoom_ticks = count;
        g_sj.title_zoom_phase = phase;
        g_sj.title_zoom_hold_count = 0;
    } else {
        g_sj.title_slide_ticks = count;
        g_sj.title_slide_phase = phase;
        g_sj.title_slide_hold_count = 0;
    }
    g_rec_n = 0;
    (zoom ? title_zoom_tick : title_slide_tick)();
    return rec_text();
}

// [DR-1.0.1 #375] The case's picture freed, if any.
static void pic_free(void)
{
    if (g_sj.title_pic != NULL) {
        mem_free(g_sj.title_pic, NULL);
        g_sj.title_pic = NULL;
    }
}

// [DR-1.0.1 #375] TS-1 (CP_375 §4): Mel down. Phase 0 from count 1 (index 0's picture): song 0,
// then sound 6; from count 2 (odd): none; phase 1 from count 3: song 0; phases 2 and 3 from an odd
// count: song 0 each.
UTEST(sequence, TS_1_zoom_calls)
{
    UNIT_CASE("ts1", 0);
    EXPECT_STREQ("play 0 sound 6", tick_rec(true, 1, 0));
    EXPECT_TRUE(pic_is(P_PIRATE));
    pic_free();
    EXPECT_STREQ("", tick_rec(true, 2, 1));
    EXPECT_STREQ("play 0", tick_rec(true, 3, 1));
    EXPECT_STREQ("play 0", tick_rec(true, 5, 2));
    EXPECT_STREQ("play 0", tick_rec(true, 7, 3));
    CASE_END();
}

// [DR-1.0.1 #375] TS-2 (CP_375 §4, D-2): song 0 playing: phase 1 from an odd count none, phase 0
// sound 6 alone; a second later, the song ended, phase 1 song 0, which plays again.
UTEST(sequence, TS_2_zoom_playing)
{
    UNIT_CASE("ts2", 0);
    ASSERT_TRUE(song_playing());
    EXPECT_STREQ("", tick_rec(true, 1, 1));
    EXPECT_STREQ("sound 6", tick_rec(true, 3, 0));
    pic_free();
    second_later();
    ASSERT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_STREQ("play 0", tick_rec(true, 5, 1));
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
    CASE_END();
}

// --------------------------------------------------------------------------- the slide's handler

// ST-1: count 0: count 1, nothing else.
UTEST(sequence, ST_1_odd)
{
    UNIT_CASE("st1", OMIT_2ND);
    EXPECT_TRUE(only_ticks(title_slide_tick, false, 0, 1));
    CASE_END();
}

// ST-2: count 1, phase 0: index 0 and no picture: 2ND at (121, 205), step (0, -1), phase 1; then
// index 1 with that block as the picture: the block freed, COPYR at (33, 205).
UTEST(sequence, ST_2_load)
{
    UNIT_CASE("st2", 0);
    size_t live = mem_test_live();
    g_sj.title_slide_ticks = 1;
    title_slide_tick();
    EXPECT_TRUE(pic_is(P_2ND));
    EXPECT_TRUE(slide_is(121, 205, 0, -1, 1, 0, 0));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    g_sj.title_slide_ticks = 1;
    g_sj.title_slide_phase = 0;
    g_sj.title_slide_index = 1;
    title_slide_tick();
    EXPECT_TRUE(pic_is(P_COPYR));
    EXPECT_TRUE(slide_is(33, 205, 0, -1, 1, 0, 1));
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    mem_free(g_sj.title_pic, NULL);
    CASE_END();
}

// ST-3: phase 1 with step (3, -1) by hand: index 0 from (121, 161): (124, 160), phase 1; from 160
// (hold 7): 159, phase 2, hold 0; index 1 from 181: 180, phase 1; from 180: 179, phase 2.
UTEST(sequence, ST_3_move)
{
    UNIT_CASE("st3", 0);
    static const int16_t index[4] = {0, 0, 1, 1};
    static const int16_t from[4] = {161, 160, 181, 180};
    static const int16_t phase[4] = {1, 2, 1, 2};
    for (int i = 0; i < 4; i++) {
        g_sj.title_slide_ticks = 1;
        g_sj.title_slide_phase = 1;
        g_sj.title_slide_hold_count = 7;
        g_sj.title_slide_index = index[i];
        g_sj.title_slide_pos = (POINT){121, from[i]};
        g_sj.title_slide_step = (POINT){3, -1};
        title_slide_tick();
        EXPECT_TRUE(slide_is(124, (int16_t)(from[i] - 1), 3, -1, phase[i],
                             (int16_t)(phase[i] == 2 ? 0 : 7), index[i]));
    }
    CASE_END();
}

// ST-4: phase 2: index 0 from hold 24: 25, nothing else; from 25: (0, 175)-(319, 199) dirty and
// saved, index 1, phase 0; index 1 from 25: index 2, phase 3.
UTEST(sequence, ST_4_hold)
{
    UNIT_CASE("st4", 0);
    g_sj.title_layer = gfx_layer_save(0, 0, 9, 9, NULL);
    ASSERT_TRUE(g_sj.title_layer != NULL);
    g_sj.title_slide_phase = 2;
    g_sj.title_slide_hold_count = 24;
    g_sj.title_slide_ticks = 1;
    SjState want = g_sj;
    want.title_slide_ticks = 2;
    want.title_slide_hold_count = 25;
    title_slide_tick();
    EXPECT_TRUE(sj_equal(&g_sj, &want));
    int blocks = draw_test_live_blocks();
    g_sj.title_slide_ticks = 3;
    title_slide_tick();
    EXPECT_TRUE(rect_is(&g_sj.title_dirty, 0, 175, 319, 199));
    EXPECT_TRUE(layer_is(g_sj.title_layer, 0, 175, 319, 199));
    EXPECT_EQ(N(blocks), N(draw_test_live_blocks()));
    EXPECT_TRUE(slide_is(0, 0, 0, 0, 0, 26, 1));
    g_sj.title_slide_phase = 2;
    g_sj.title_slide_hold_count = 25;
    g_sj.title_slide_ticks = 5;
    title_slide_tick();
    EXPECT_TRUE(slide_is(0, 0, 0, 0, 3, 26, 2));
    gfx_layer_free(g_sj.title_layer);
    CASE_END();
}

// ST-5: phase 3 at an even count: only the count changes.
UTEST(sequence, ST_5_done)
{
    UNIT_CASE("st5", 0);
    g_sj.title_slide_phase = 3;
    g_sj.title_slide_index = 2;
    EXPECT_TRUE(only_ticks(title_slide_tick, false, 9, 10));
    CASE_END();
}

// [DR-1.0.1 #375] TS-3 (CP_375 §4): Mel down. Phases 0 (index 0's picture) and 1 from an odd count:
// song 0 each, no sound; phases 0, 1 and 2 from an even count: none.
UTEST(sequence, TS_3_slide_calls)
{
    UNIT_CASE("ts3", 0);
    EXPECT_STREQ("play 0", tick_rec(false, 1, 0));
    EXPECT_TRUE(pic_is(P_2ND));
    pic_free();
    EXPECT_STREQ("play 0", tick_rec(false, 3, 1));
    for (int16_t phase = 0; phase < 3; phase++) {
        EXPECT_STREQ("", tick_rec(false, 4, phase));
    }
    CASE_END();
}

// [DR-1.0.1 #375] TS-4 (CP_375 §4, D-2): song 0 playing: phase 1 from an odd count none; a second
// later, the song ended, song 0, which plays again.
UTEST(sequence, TS_4_slide_playing)
{
    UNIT_CASE("ts4", 0);
    ASSERT_TRUE(song_playing());
    EXPECT_STREQ("", tick_rec(false, 1, 1));
    second_later();
    ASSERT_EQ(N(0), N(mel_music_is_playing()));
    EXPECT_STREQ("play 0", tick_rec(false, 3, 1));
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
    CASE_END();
}

// ------------------------------------------------------------------------------------ the stops

// SP-1: the zoom started with nine loggers, a block as the picture; title_zoom_stop: freed, the
// pointer kept, no handler tick after, the slot free; again with no picture: nothing freed.
UTEST(sequence, SP_1_zoom_stop)
{
    UNIT_CASE("sp1", 0);
    nine_loggers();
    title_zoom_start();
    g_sj.title_pic = mem_alloc("pic", 16);
    ASSERT_TRUE(g_sj.title_pic != NULL);
    uint8_t *pic = g_sj.title_pic;
    size_t live = mem_test_live();
    title_zoom_stop();
    EXPECT_EQ(N(live - 1), N(mem_test_live()));
    EXPECT_TRUE(g_sj.title_pic == pic);
    EXPECT_TRUE(handler_off());
    shutdown_register(logger_10, "log");
    hlog[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ(LOG_10, hlog);
    nine_loggers();
    title_zoom_start();
    live = mem_test_live();
    title_zoom_stop();
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// SP-2: the same for the slide ("title2").
UTEST(sequence, SP_2_slide_stop)
{
    UNIT_CASE("sp2", 0);
    nine_loggers();
    title_slide_start();
    g_sj.title_pic = mem_alloc("pic", 16);
    ASSERT_TRUE(g_sj.title_pic != NULL);
    uint8_t *pic = g_sj.title_pic;
    size_t live = mem_test_live();
    title_slide_stop();
    EXPECT_EQ(N(live - 1), N(mem_test_live()));
    EXPECT_TRUE(g_sj.title_pic == pic);
    EXPECT_TRUE(handler_off());
    shutdown_register(logger_10, "log");
    hlog[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ(LOG_10, hlog);
    nine_loggers();
    title_slide_start();
    live = mem_test_live();
    title_slide_stop();
    EXPECT_EQ(N(live), N(mem_test_live()));
    CASE_END();
}

// RST-1: every field of g_sj off zero; title_reset: every field zero or NULL.
UTEST(sequence, RST_1_reset)
{
    UNIT_CASE("rst1", 0);
    sj_off();
    ASSERT_FALSE(sj_zero());
    title_reset();
    EXPECT_TRUE(sj_zero());
    CASE_END();
}

// ------------------------------------------------------------------------------------- the runs

// The model's sizes and places (C-5), independent of any run: scales 100-140 clamp to 1 (PIRATE's
// height 0 before), 160 gives 1; scale 4100 gives the pictures' own sizes.
UTEST(sequence, SEQ_0_model_sizes)
{
    EXPECT_EQ(N(0), N(t_raw(100, 27)));
    EXPECT_EQ(N(0), N(t_raw(140, 27)));
    EXPECT_EQ(N(1), N(t_size(100, 27)));
    EXPECT_EQ(N(1), N(t_raw(160, 27)));
    EXPECT_EQ(N(27), N(t_size(4100, 27)));
    EXPECT_EQ(N(252), N(t_size(4100, 252)));
    EXPECT_EQ(N(48), N(t_size(4100, 48)));
    EXPECT_EQ(N(209), N(t_size(4100, 209)));
}

// C-6's ticks and SEQ-1's final places, which the frames followed.
static void expect_c6(int *fails)
{
    static const uint32_t zload[2] = {2, 408};
    static const uint32_t zphase2[2] = {402, 808};
    static const uint32_t zsave[2] = {406, 860};
    static const uint32_t sload[2] = {2, 148};
    static const uint32_t sphase2[2] = {94, 200};
    static const uint32_t ssave[2] = {146, 252};
    static const int16_t sphase2_y[2] = {159, 179};
    for (int i = 0; i < 2; i++) {
        *fails += m.zload[i] != zload[i];
        *fails += m.zphase2[i] != zphase2[i];
        *fails += m.zsave[i] != zsave[i];
        *fails += m.sload[i] != sload[i];
        *fails += m.sload_y[i] != 205;
        *fails += m.sphase2[i] != sphase2[i];
        *fails += m.sphase2_y[i] != sphase2_y[i];
        *fails += m.ssave[i] != ssave[i];
    }
    *fails += m.zdone != 860;
    *fails += m.sdone != 252;
    // PIRATE (33, 96) 252 x 27, its rows 96-99 above the layer; ADND2 (55, 120) 209 x 48; 2ND
    // (121, 159); COPYR (33, 179).
    *fails += m.zx[0] != 33 || m.zy[0] != 96 || m.zw[0] != 252 || m.zh[0] != 27;
    *fails += m.zx[1] != 55 || m.zy[1] != 120 || m.zw[1] != 209 || m.zh[1] != 48;
    *fails += m.slx[0] != 121 || m.sly[0] != 159;
    *fails += m.slx[1] != 33 || m.sly[1] != 179;
    if (*fails != 0) {
        fprintf(stderr,
                "C-6: zoom load %u %u, phase 2 %u %u, save %u %u, done %u; slide load %u %u (y %d "
                "%d), phase 2 %u %u (y %d %d), save %u %u, done %u; places (%d, %d) %dx%d, (%d, "
                "%d) %dx%d, (%d, %d), (%d, %d)\n",
                (unsigned)m.zload[0], (unsigned)m.zload[1], (unsigned)m.zphase2[0],
                (unsigned)m.zphase2[1], (unsigned)m.zsave[0], (unsigned)m.zsave[1],
                (unsigned)m.zdone, (unsigned)m.sload[0], (unsigned)m.sload[1], m.sload_y[0],
                m.sload_y[1], (unsigned)m.sphase2[0], (unsigned)m.sphase2[1], m.sphase2_y[0],
                m.sphase2_y[1], (unsigned)m.ssave[0], (unsigned)m.ssave[1], (unsigned)m.sdone,
                m.zx[0], m.zy[0], m.zw[0], m.zh[0], m.zx[1], m.zy[1], m.zw[1], m.zh[1], m.slx[0],
                m.sly[0], m.slx[1], m.sly[1]);
    }
}

// [DR-1.0.1 #375] TS-5 (CP_375 §4, D-4 e): a whole sequence's record: sound 6 at each zoom
// picture's phase 0, sound 8 once and last, every other call song 0 (Mel down).
static bool whole_sequence_calls(void)
{
    int six = rec_count(AUDIO_CALL_SOUND_PLAY, 6);
    int eight = rec_count(AUDIO_CALL_SOUND_PLAY, 8);
    int songs = rec_count(AUDIO_CALL_MUSIC_PLAY, 0);
    const char *last = rec_slice(g_rec_n - 1, g_rec_n);
    bool ok =
        six == 2 && eight == 1 && songs > 0 && songs + 3 == g_rec_n && strcmp(last, "sound 8") == 0;
    if (!ok) {
        fprintf(stderr, "record: %d calls, sound 6 x%d, sound 8 x%d, play 0 x%d, last %s\n",
                g_rec_n, six, eight, songs, last);
    }
    return ok;
}

// SEQ-1: the whole sequence with no input: every frame the model's; C-6's ticks; the first frame
// draws no picture (AD-9 (n) 1); the final places; 2flash's part ends at the first check with
// g_timer_ticks at 400 or more, 2flash at its frame 20 from then on; the sphere once per pass;
// live blocks balanced; no title slot left; the handler off; the ring empty.
UTEST(sequence, SEQ_1_full_run)
{
    CASE_BEGIN("seq1", 0, FLASH_FRAMES);
    size_t live = run_begin(false, 0, 0);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_GT(N(m.passes[PART_ZOOM]), N(400));
    EXPECT_GT(N(m.passes[PART_SLIDE]), N(100));
    EXPECT_GT(N(m.passes[PART_FLASH]), N(200));
    int fails = 0;
    expect_c6(&fails);
    EXPECT_EQ(N(0), N(fails));
    EXPECT_EQ(N(0), N(m.first_phase));
    EXPECT_TRUE(m.first_pic_null);
    EXPECT_LT(N(m.ticks_pass), N(400));
    EXPECT_GE(N(g_timer_ticks), N(400));
    EXPECT_TRUE(m.flash_was20);
    EXPECT_EQ(N(T_FLASH_LAST), N(m.flash.frame));
    EXPECT_GT(N(m.flash_done), N(0));
    EXPECT_EQ(N(passes_all()), N(m.sphere_updates));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(slots_free());
    EXPECT_TRUE(handler_off());
    INPUT_EVENT ev;
    kbd_poll();
    EXPECT_EQ(N(0), N(input_get(&ev)));
    EXPECT_TRUE(whole_sequence_calls()); // [DR-1.0.1 #375] TS-5
    run_end();
    CASE_END();
}

// SEQ-2: a 2flash of 20 frames never shows frame 20: updated in every pass of its part, to the end.
UTEST(sequence, SEQ_2_flash_20_frames)
{
    CASE_BEGIN("seq2", 0, 20);
    size_t live = run_begin(false, 0, 0);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_FALSE(m.flash_was20);
    EXPECT_EQ(N(0), N(m.flash_done));
    EXPECT_GT(N(m.passes[PART_FLASH]), N(200));
    EXPECT_EQ(N(m.passes[PART_FLASH]), N(m.flash_calls));
    EXPECT_TRUE(whole_sequence_calls()); // [DR-1.0.1 #375] TS-5
    EXPECT_EQ(N(live), N(mem_test_live()));
    run_end();
    CASE_END();
}

// SEQ-3: no pictures installed; a key during spinn.bda: the call returns with no fatal (no
// msh_load); no frame after SPINN's first delta frame; zoom count 0, slide count 1, 2flash
// never drawn; g_timer_ticks 0; live blocks balanced.
UTEST(sequence, SEQ_3_skip_in_bda)
{
    CASE_BEGIN("seq3", OMIT_PICS, FLASH_FRAMES);
    size_t live = run_begin(false, 0, 0);
    key(TRIG_BDA_MS, 30, K_A);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_EQ(N(PART_NONE), N(m.part));
    EXPECT_EQ(N(0), N(g_sj.title_zoom_ticks));
    EXPECT_EQ(N(1), N(g_sj.title_slide_ticks));
    EXPECT_EQ(N(0), N(g_timer_ticks));
    // [DR-1.0.1 #375] TS-6: no handler tick at an even count, no sound 8: no call at all.
    EXPECT_STREQ("", rec_text());
    static uint8_t want[SCREEN];
    bg_synth(want, 1);
    EXPECT_EQ(0, memcmp(tgt->bits, want, SCREEN));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_TRUE(slots_free());
    run_end();
    CASE_END();
}

// SEQ-4: a key at zoom tick 100, then a left press at 500: the pass that reaches it draws nothing
// (the target the previous frame); slide count 1; the picture freed; 2flash never drawn.
UTEST(sequence, SEQ_4_skip_in_zoom)
{
    CASE_BEGIN("seq4", 0, FLASH_FRAMES);
    static const uint32_t at[2] = {100, 500};
    for (int k = 0; k < 2; k++) {
        size_t live = run_begin(false, 0, 0);
        g_rec_n = 0; // [DR-1.0.1 #375]
        if (k == 0) {
            key(TRIG_ZOOM, at[k], K_A);
        } else {
            HostInput press = {HOST_MOUSE_BUTTON, 0, false, true, 0, 10, 10, 0};
            push(TRIG_ZOOM, at[k], press);
        }
        title_sequence();
        frame_final();
        EXPECT_TRUE(run_ok());
        EXPECT_LT(N(m.zt_pass), N(at[k]));
        EXPECT_GE(N(g_sj.title_zoom_ticks), N(at[k]));
        EXPECT_EQ(N(0), N(m.passes[PART_SLIDE]));
        EXPECT_EQ(N(0), N(m.passes[PART_FLASH]));
        EXPECT_EQ(N(1), N(g_sj.title_slide_ticks));
        EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_SOUND_PLAY, 8))); // [DR-1.0.1 #375] TS-6
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_TRUE(slots_free());
        run_end();
    }
    CASE_END();
}

// SEQ-5: no COPYR.MSH; a key at slide tick 120: the slide ends, no fatal; 2flash never drawn.
UTEST(sequence, SEQ_5_skip_in_slide)
{
    CASE_BEGIN("seq5", OMIT_COPYR, FLASH_FRAMES);
    size_t live = run_begin(false, 0, 0);
    key(TRIG_SLIDE, 120, K_A);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_GT(N(m.passes[PART_SLIDE]), N(0));
    EXPECT_LT(N(m.st_pass), N(120));
    EXPECT_GE(N(g_sj.title_slide_ticks), N(120));
    EXPECT_EQ(N(0), N(m.passes[PART_FLASH]));
    EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_SOUND_PLAY, 8))); // [DR-1.0.1 #375] TS-6
    EXPECT_EQ(N(live), N(mem_test_live()));
    run_end();
    CASE_END();
}

// SEQ-6: two keys and a left press in one pass at g_timer_ticks 200: the call returns from that
// pass; input_flush emptied both queues. The pass's poll moves the press straight into the ring and
// one key from the BIOS buffer after it; its input_get takes one event, so one stays in the ring
// and K_B in the BIOS buffer. kbd_poll then input_get 0 shows both gone: without the flush the
// ring's event, then K_B, would come back ([DR-1.0.1 #106] cycle 2, review finding 1).
UTEST(sequence, SEQ_6_skip_in_flash)
{
    CASE_BEGIN("seq6", 0, FLASH_FRAMES);
    size_t live = run_begin(false, 0, 0);
    key(TRIG_FLASH, 200, K_A);
    key(TRIG_FLASH, 200, K_B);
    HostInput press = {HOST_MOUSE_BUTTON, 0, false, true, 0, 10, 10, 0};
    push(TRIG_FLASH, 200, press);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_GT(N(m.passes[PART_FLASH]), N(0));
    EXPECT_LT(N(m.ticks_pass), N(200));
    EXPECT_GE(N(g_timer_ticks), N(200));
    EXPECT_LT(N(g_timer_ticks), N(400));
    EXPECT_TRUE(whole_sequence_calls()); // [DR-1.0.1 #375] TS-5: the key after the sound
    INPUT_EVENT ev;
    kbd_poll();
    EXPECT_EQ(N(0), N(input_get(&ev)));
    kbd_poll();
    EXPECT_EQ(N(0), N(input_get(&ev)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    run_end();
    CASE_END();
}

// SEQ-7: two keys at zoom tick 860: the zoom ends by its phase test, so the slide's first pass
// takes the first: no slide frame, slide count 2 or more (2ND loaded, then freed); 2flash never
// drawn; the second, left in the BIOS buffer, flushed ([DR-1.0.1 #106] cycle 2: kbd_poll first).
UTEST(sequence, SEQ_7_key_at_zoom_end)
{
    CASE_BEGIN("seq7", 0, FLASH_FRAMES);
    size_t live = run_begin(false, 0, 0);
    key(TRIG_ZOOM, 860, K_A);
    key(TRIG_ZOOM, 860, K_B);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    EXPECT_EQ(N(860), N(m.zdone));
    EXPECT_EQ(N(3), N(g_sj.title_zoom_phase));
    EXPECT_EQ(N(0), N(m.passes[PART_SLIDE]));
    EXPECT_GE(N(g_sj.title_slide_ticks), N(2));
    EXPECT_EQ(N(0), N(m.passes[PART_FLASH]));
    INPUT_EVENT ev;
    kbd_poll();
    EXPECT_EQ(N(0), N(input_get(&ev)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    run_end();
    CASE_END();
}

// ------------------------------------------------------------------------------ the sandbox

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static bool sandbox_file(const char *name, Owned *o)
{
    owned_free(o);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), name);
    size_t size = 0;
    o->bytes = host_load_file(path, &size);
    o->size = size;
    o->host = true;
    return o->bytes != NULL && size >= 12;
}

// SBX-1: the sandbox's files, the sphere at (133, 59) as sj_main loads it, the decompression
// buffer of 64000 bytes: C-6's ticks; every frame the model's; SEQ-1's final places; 2FLASH
// reaches frame 20; live blocks balanced.
UTEST(sequence_sandbox, SBX_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SBX-1 needs the sandbox's title files");
    }
    CASE_BEGIN("sbx1", 0, FLASH_FRAMES);
    ASSERT_TRUE(content_set_installation(game_dir()));
    for (int i = 0; i < PICS; i++) {
        ASSERT_TRUE(sandbox_file(SPECS[i].file, &pics[i]));
        EXPECT_EQ(N(SPECS[i].w), N(le16(pics[i].bytes + 4)));
        EXPECT_EQ(N(SPECS[i].h), N(le16(pics[i].bytes + 6)));
        EXPECT_EQ(N(SPECS[i].flags), N(pics[i].bytes[8]));
    }
    ASSERT_TRUE(sandbox_file("2FLASH.MDA", &flash_file));
    ASSERT_TRUE(sandbox_file("SPHERE.MDA", &sphere_file));
    EXPECT_EQ(N(21), N(le16(flash_file.bytes + 8)));
    EXPECT_EQ(N(24), N(le16(sphere_file.bytes + 8)));
    g_unpack_buf_size = 64000;
    decomp_buffer_init();
    size_t live = run_begin(true, 133, 59);
    title_sequence();
    frame_final();
    EXPECT_TRUE(run_ok());
    int fails = 0;
    expect_c6(&fails);
    EXPECT_EQ(N(0), N(fails));
    EXPECT_TRUE(m.flash_was20);
    EXPECT_GE(N(g_timer_ticks), N(400));
    EXPECT_EQ(N(live), N(mem_test_live()));
    run_end();
    CASE_END();
}

// ------------------------------------------------------------------------------- the traces

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (-1 when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSJ\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1: SEQ-1 traced, title_reset called inside the run: the seven present, title_sequence and
// both starts and stops once; the ranks title_sequence < title_zoom_start < title_zoom_tick <
// fix_mul < msh_load < title_zoom_stop < title_slide_start < title_slide_tick < title_slide_stop;
// no title_reset row.
UTEST(sequence_trace, TRC_1_functions)
{
    CASE_BEGIN("trc1", 0, FLASH_FRAMES);
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", fx.root);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    size_t live = run_begin(false, 0, 0);
    title_sequence();
    frame_final();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(run_ok());
    EXPECT_EQ(N(live), N(mem_test_live()));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[9] = {
        "title_sequence",  "title_zoom_start",  "title_zoom_tick",  "fix_mul",         "msh_load",
        "title_zoom_stop", "title_slide_start", "title_slide_tick", "title_slide_stop"};
    long prev = 0;
    for (int i = 0; i < 9; i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
        bool once = i == 0 || i == 1 || i == 5 || i == 6 || i == 8;
        if (once) {
            EXPECT_EQ(N(1), N(calls));
        }
    }
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(text, "title_reset", &calls, &rank));
    host_free(text);
    run_end();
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
        fprintf(stderr, "test_title_sequence: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
