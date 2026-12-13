// [DR-1.0.1 #148] [DR-1.0.1 #159] [DR-1.0.1 #163] [DR-1.0.1 #191] [DR-1.0.1 #339] space.start
// (TA-1.0.1.6 §4.4, §8, AD-7, AD-8 (a), (f); GD-1.0.1 PD-9, PD-66, FL-2, RL-4; coding plan CP_148
// §4): game/space's apply_start_mode (SJ_decomp src/sf3/CODE_0BC5.c; docs/exe-flow.md "SF3: sf3.exe
// haha 6384548 <start mode>", docs/formats/GSF.md "DEFAULT.NAM").
//
// Every case starts from the program image of every module the function touches, in virtual time
// on a fixed clock ([maintenance #389] no hook). Its set-up makes SCRATCH/<leaf>/save (with SUB)
// and SCRATCH/<leaf>/current the places, a 320 x 200 target current with the identity font and the
// GUI colours of space.round_trip, a crafted panel chained to crafted travel buttons, g_sprintf_buf
// all 'X' and sentinels in the four fields the function clears. The "sandbox" cases copy the
// sandbox's S3 and, as the decoy under S3's name, S1 (SJPORT_GAME_DIR, read at run time; skipped
// without it): their own bytes are the expected World and party. The expected names are GD:PD-9's
// and TA-1.0.1.6 §4.4's literals; nothing expected is computed by src/.
//
// Built a second time with SPACE_START_EXITS as test_space_start_exits, whose start_exit cases end
// the process in its own scratch folder; CTest runs each through tests/app/expect_exit.cmake and
// matches its stderr. main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [DR-1.0.1 #184] The sandbox's saves go into the save folder as the port's one file
// S3_save.sav, built by persist_file_build from their three files with every owner OWNER_NONE
// (TA-1.0.1.7 §4.7; coding plan CP_184 §4, D-12); an empty record names nothing (TA-1.0.1.7 §4.2).
//
// [DR-1.0.1 #159] helm_idle is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_159 D-13, R-2): it
// leaves no name, so the redraw's stubs are view_frame_draw alone, and SA-10 queues its key at
// view_frame_draw (the first input_flush takes it) and reads helm_idle's effect after the call.
//
// [DR-1.0.1 #163] view_frame_draw is ported (TA-1.0.1.6 §4.6, §10; coding plan CP_163 D-5): it
// leaves no name. The set-up gives the frame strip crafted raw images (view_frame_images [0]-[4]:
// 2 x 1 to 6 x 1 in 27h-2Bh), and an observer, run before each stub's name and once after the call,
// logs "strip" when clearvw's pixel at (2Ch, 0) shows, notes whether bowvw is drawn beside it
// (the event no longer pending at the redraw) and clears the row. SA-10 queues its key at
// load_game_dialog; the hide count and g_gui_active at the redraw no longer show (CP_163 R-3).
//
// [DR-1.0.1 #191] load_game_dialog is the real dialog (TA-1.0.1.7 §4.6, §13; coding plan CP_191
// §4, D-8, R-6, R-9): the cases that reach it run on the sandbox (SJPORT_GAME_DIR: the
// requester's FILEREQ.BTN; skipped without it), the installation, lib_init(3) and shutdown_init
// first, then the target, the fonts and the panel, g_save_buffer a static 24,000-byte block. An
// observer of virtual time logs "requester" at its first sight of kbd_set_passthrough(-1) == 7
// (the requester's open), acts there for SA-9b and SA-10, and answers ESC a step later. The
// requester's save_buffer_push and save_buffer_pop leave "temp1.sf" and its NUL over
// g_sprintf_buf's first nine bytes. Its own flush, hide and dispatcher reset stand between
// apply_start_mode's steps, so SA-10 reads only the state it leaves alone and SA-11 reads the
// redraw's flush, reset and hide count at mode 3, which opens no requester.
//
// [DR-1.0.1 #339] Modes 2 and 4-9 are C11's branch (TA-1.0.1.11 §4.3; coding plan CP_339 §4):
// SA-7 makes C11's snapshot with save_game("temp") first and logs the branch's stubs; the branch's
// exit without a snapshot is space.handoff's HX-2.
//
// [DR-1.0.1 #342] loot_enemy_ship is ported (TA-1.0.1.11 §4.5; coding plan CP_342 D-9): the
// snapshot's enemy object is the citadel's kind at story stage 0, so mode 4's loot opens no box and
// calls no stub, and SA-7 gives it a save_op_buffer.
//
// [DR-1.0.1 #375] SA-12 (CP_375 SA-1; TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14): the call
// hook's record, set by start, holds every call Mel reports. apply_start_mode's own stop (mode 4
// from song 2) sits behind load_game's and board_result_apply's, so its rows keep an enemy alive
// in SA-7's snapshot (SA_12_songs).
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, hook_on and extra go, and run loses its action, which
// every caller left NULL; the log stays with the strip's observer and the requester, and run still
// empties it first. The paragraphs above that name the hook or a stub describe the file before
// #389.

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
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"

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

enum {
    W = 320,
    H = 200,
    N_UPDATE = 50,
    SPRINTF_SIZE = 256,
    // The four fields apply_start_mode clears: their sentinels.
    DUST_SENTINEL = 0x1111,
    TURN_SENTINEL = 0x22,
    SPEED_SENTINEL = 0x33,
    PENDING_SENTINEL = 7,
    // Their places in the .GSF (world.h's WorldDgroup offsets; the dgroup is the .GSF's first
    // part).
    GSF_DUST = 0x24,
    GSF_TURN = 0x201C,
    GSF_SPEED = 0x201D,
    GSF_PENDING = 0x2032,
    // [DR-1.0.1 #159] helm_idle's write after the load: the game block's helm_frame (203Fh + 48h)
    // takes frame_count (1F8Ch) (CP_159 C-9, D-13).
    GSF_HELM_FRAME = 0x2087,
    GSF_FRAME_COUNT = 0x1F8C,
    // GSF.md: every sandbox save's sizes; S1's and S3's logs are empty.
    GSF_BYTES = 13329,
    PTY_BYTES = 5290,
    SFI_BYTES = 103297 + 4,
    // The text window (text.h).
    TW_X1 = 8,
    TW_Y1 = 150,
    TW_X2 = 311,
    TW_Y2 = 192,
    // The panel picture's place (button_panel_redraw) and the last travel button's rectangle
    // (NSPACE.BTN id 19h, as space.screen's B19).
    OPSF_X = 170,
    OPSF_Y = 4,
    B19_X = 259,
    B19_Y = 120,
    B19_W = 20,
    B19_H = 16
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------------- the log

enum { LOG_MAX = 64, LOG_NAME = 40 };

static char log_names[LOG_MAX][LOG_NAME];
static size_t log_n;

// [DR-1.0.1 #163] The strip's observer (below) and what it saw last (CP_163 D-5).
static void observe(void);
#ifndef SPACE_START_EXITS
static bool strip_bowvw;
#endif

// ----------------------------------------------------------------------------- the set-up

typedef struct Fixture {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char sub[PATH_LEN];
    char current[PATH_LEN];
} Fixture;

static Fixture fx;
static World before;
static PARTY party_before;
static GADGET t_panel, t_nspace, t_combat;
static FONT *f_one;

// The identity font (gui.controls) for every font: a glyph's rows are its character's code.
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

// [DR-1.0.1 #163] The current target (the observer reads it).
static DRAWBUF *tgt;

// A 320 x 200 target, current.
static DRAWBUF *target_make(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (b == NULL) {
        exit(98);
    }
    drawbuf_select(b);
    tgt = b;
    return b;
}

// [DR-1.0.1 #163] The strip's crafted images (2 x 1 to 6 x 1 in 27h-2Bh), their colours and
// columns (CP_163 C-8, D-5).
enum {
    C_BOWVW = 0x27,
    C_CLEARVW = 0x2B,
    CLEARVW_X = 0x2C,
    BOWVW_X = 0x41,
    STRIP_END = 0x45,
    RAW_STRIP = 9 + 6
};
static uint8_t raw_strip[5][RAW_STRIP];

static void strip_images_set(void)
{
    for (int i = 0; i < 5; i++) {
        uint8_t *img = raw_strip[i];
        memset(img, 0, RAW_STRIP);
        img[4] = (uint8_t)(2 + i);
        img[6] = 1;
        memset(img + 9, C_BOWVW + i, (size_t)(2 + i));
        g_sf3.view_frame_images[i] = img;
    }
}

// [DR-1.0.1 #163] The strip as the log's entry "strip", bowvw beside it noted; then row 0 cleared
// (CP_163 D-5).
static void observe(void)
{
    if (tgt == NULL) {
        return;
    }
    uint8_t *row = tgt->bits;
    if (row[CLEARVW_X] != C_CLEARVW) {
        return;
    }
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", "strip");
        log_n++;
    }
#ifndef SPACE_START_EXITS
    strip_bowvw = row[BOWVW_X] == C_BOWVW;
#endif
    memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
}

// [DR-1.0.1 #191] The requester's observer (CP_191 D-8): "requester" logged at the open, open_fn
// called there, ESC a step (100 ms) later.
static bool req_opened, req_esc_done;
static uint64_t req_open_at;
static void (*open_fn)(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!req_opened && kbd_set_passthrough(-1) == 7) {
        req_opened = true;
        req_open_at = now;
        if (log_n < LOG_MAX) {
            snprintf(log_names[log_n], LOG_NAME, "%s", "requester");
            log_n++;
        }
        if (open_fn != NULL) {
            open_fn();
        }
    }
    if (req_opened && !req_esc_done && now >= req_open_at + 100000000ULL) {
        HostInput make = {HOST_KEY, 0x01, false, true, 0, 0, 0, 0};
        HostInput brk = {HOST_KEY, 0x01, false, false, 0, 0, 0, 0};
        req_esc_done = host_push_input(&make) && host_push_input(&brk);
    }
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

#ifndef SPACE_START_EXITS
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

// Every module the function touches at its program image, virtual time at 0 on the fixed clock
// ([DR-1.0.1 #191] with the requester's observer). [maintenance #389]
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL); // [DR-1.0.1 #191]
    req_opened = false;
    req_esc_done = false;
    open_fn = NULL;
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(gui_pause_box);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    log_n = 0;
    tgt = NULL; // [DR-1.0.1 #163]
#ifndef SPACE_START_EXITS
    strip_bowvw = false; // [DR-1.0.1 #163]
#endif
    rec_start(); // [DR-1.0.1 #375]
    return true;
}

// The crafted panel: t_panel the screen's buttons and the panel's last, chained to t_nspace;
// t_combat the combat buttons.
static void panel_crafted(void)
{
    memset(&t_panel, 0, sizeof t_panel);
    memset(&t_nspace, 0, sizeof t_nspace);
    memset(&t_combat, 0, sizeof t_combat);
    t_panel.id = 5;
    t_nspace.id = 0x14;
    t_combat.id = 0x14;
    t_panel.next = &t_nspace;
    g_screen_buttons = &t_panel;
    g_panel_last_button = &t_panel;
    g_sf3.nspace_buttons = &t_nspace;
    g_sf3.combat_buttons = &t_combat;
}

// [DR-1.0.1 #191] The requester's g_save_buffer (CP_191 §4).
static uint8_t save_block[24000];

// A case from nothing (CP_148 §4 setup): the places, the target, the font and colours, the panel,
// g_sprintf_buf all 'X', the four sentinels; before the World and the party as they then are.
// [DR-1.0.1 #191] sandbox: SJPORT_GAME_DIR the installation, lib_init(3) and shutdown_init before
// the target (CP_191 §4); g_save_buffer the static block.
static bool setup_in(const char *leaf, bool sandbox)
{
    if (!start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.sub, sizeof fx.sub, "%s/SUB", fx.save);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.sub) || !host_make_dirs(fx.current)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    // [DR-1.0.1 #191]
    if (sandbox) {
        const char *dir = getenv("SJPORT_GAME_DIR");
        if (dir == NULL || !content_set_installation(dir)) {
            return false;
        }
        lib_init(3);
        shutdown_init();
    }
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    (void)target_make();
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
    panel_crafted();
    strip_images_set(); // [DR-1.0.1 #163]
    memset(g_sprintf_buf, 'X', SPRINTF_SIZE);
    g_world.dgroup.dust_shift = DUST_SENTINEL;
    g_world.dgroup.turn_input = TURN_SENTINEL;
    g_world.dgroup.speed_input = SPEED_SENTINEL;
    g_world.dgroup.gui_event_pending = PENDING_SENTINEL;
    memcpy(&before, &g_world, sizeof before);
    memcpy(&party_before, &g_party, sizeof party_before);
    return true;
}

static bool setup(const char *leaf) { return setup_in(leaf, false); }

#ifndef SPACE_START_EXITS
// [DR-1.0.1 #339] C11's snapshot for the hand-off modes (CP_339 §4 SA-7): the current game's files
// save_game's .SFI build opens (counts 0, the rest empty of records), no enemy and no combat, then
// save_game("temp"); true when the hand-off store holds the entry. [DR-1.0.1 #340] Also
// board_result_apply's files (CP_340 D-7): BOARD.CRW of 10 zeroed records in the hand-off store and
// OPCREW.CRW of count 0 in the current game. [DR-1.0.1 #342] The enemy object's kind 6 at story
// stage 0 (CP_342 D-9).
static bool snapshot_put(void)
{
    static const char *const files[] = {"DEFAULT.CRW", "DEFAULT.CRG", "DEFAULT.PIM", "CREW.PIM",
                                        "PORT10.ROL",  "PORT20.ROL",  "PORT21.ROL",  "PORT30.ROL",
                                        "PORT60.ROL",  "PORT70.ROL"};
    static const uint8_t zero[2] = {0, 0};
    for (size_t i = 0; i < COUNT(files); i++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/%s", fx.current, files[i]);
        if (!host_save_file(path, zero, sizeof zero)) {
            return false;
        }
    }
    // [DR-1.0.1 #340] board_result_apply's files (CP_340 D-7).
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", fx.current, "OPCREW.CRW");
    if (!host_save_file(path, zero, sizeof zero)) {
        return false;
    }
    static const uint8_t officers[10 * CHARACTER_SIZE] = {0};
    FILEOBJ *board = file_open("board.crw", "w");
    if (board == NULL) {
        return false;
    }
    bool written = file_write(board, officers, sizeof officers) == sizeof officers;
    file_close(board);
    g_world.dgroup.enemy_present = 0;
    g_world.dgroup.combat_state = 0;
    // [DR-1.0.1 #342] The citadel's kind at story stage 0: mode 4's real loot goes straight to its
    // end, no box and no stub (CP_342 D-9).
    g_world.dgroup.enemy_obj.kind = 6;
    g_world.dgroup.story_stage = 0;
    char name[16] = "temp";
    return written && save_game(name) == 0 && files_access("temp.gsf", 0) == 0;
}
#endif

// [maintenance #389] apply_start_mode at mode, the log empty first.
static void run(int16_t mode)
{
    g_sf3.start_mode = mode;
    log_n = 0;
    apply_start_mode();
    observe(); // [DR-1.0.1 #163]
}

#ifdef SPACE_START_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

// X-1: GD:RL-4 (AD-8 (a)): no panel, mode 1: the fatal before load_game_dialog. [maintenance #389]
UTEST(start_exit, X_1_no_panel)
{
    (void)utest_result;
    if (!setup("x1")) {
        exit(98);
    }
    // [DR-1.0.1 #191] An empty scratch installation: the requester's FILEREQ.BTN is no file.
    char game[PATH_LEN];
    snprintf(game, sizeof game, "%s/game", fx.root);
    if (!host_make_dirs(game) || !content_set_installation(game)) {
        exit(98);
    }
    g_panel_last_button = NULL;
    run(1);
    exit(99);
}

// [DR-1.0.1 #339] X-2, C11's stub, went with it: space.handoff's HX-2 is mode 2 without a snapshot
// (CP_339 D-7).

#else

// ------------------------------------------------------------------------------------ helpers

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's saves");          \
        }                                                                                          \
    } while (0)

static bool is(const char *a, const char *b) { return strcmp(a, b) == 0; }

// [DR-1.0.1 #191] A case that reaches the requester: skipped without the sandbox, then set up on
// it (CP_191 §4).
#define REQUESTER_SETUP(leaf)                                                                      \
    do {                                                                                           \
        SANDBOX_CASE();                                                                            \
        ASSERT_TRUE(setup_in((leaf), true));                                                       \
    } while (0)

// The pattern P.
static uint8_t pat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_pattern(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = pat(x, y);
        }
    }
}

// The log equal to want's n names; the log on stderr if not.
static bool log_is(const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = is(log_names[i], want[i]);
    }
    if (!ok) {
        fprintf(stderr, "the log (%zu entries):\n", log_n);
        for (size_t i = 0; i < log_n; i++) {
            fprintf(stderr, "  %zu %s\n", i, log_names[i]);
        }
    }
    return ok;
}

static bool log_has(const char *name)
{
    for (size_t i = 0; i < log_n; i++) {
        if (is(log_names[i], name)) {
            return true;
        }
    }
    return false;
}

// V: the redraw's stub ([DR-1.0.1 #159] helm_idle ported: CP_159 D-13); D: the requester's stub,
// then V. [DR-1.0.1 #339] H, C11's stub, went with it (SA-7's own logs: CP_339 §4).
// [DR-1.0.1 #163] The redraw as the observer's "strip" (CP_163 D-5).
// [DR-1.0.1 #191] D: the real requester's open, then V (CP_191 §4).
static const char *const log_v[1] = {"strip"};
static const char *const log_d[2] = {"requester", "strip"};

// [DR-1.0.1 #191] What the requester's save_buffer_push and save_buffer_pop leave over
// g_sprintf_buf's first nine bytes (CP_191 R-6).
static const char req_temp[9] = "temp1.sf";

static bool temp_over_first(void)
{
    bool ok = memcmp(g_sprintf_buf, req_temp, sizeof req_temp) == 0;
    if (!ok) {
        fprintf(stderr, "g_sprintf_buf does not start with temp1.sf and its NUL\n");
    }
    return ok;
}

// [DR-1.0.1 #191] After the requester: its nine bytes, then 'X' as the set-up left them.
static bool sprintf_after_requester(void)
{
    if (!temp_over_first()) {
        return false;
    }
    for (size_t i = sizeof req_temp; i < SPRINTF_SIZE; i++) {
        if (g_sprintf_buf[i] != 'X') {
            fprintf(stderr, "g_sprintf_buf[%zu] is %02X\n", i, (unsigned)(uint8_t)g_sprintf_buf[i]);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #191] After the requester: its nine bytes, then name's bytes after its ninth and its
// NUL (name longer than nine).
static bool sprintf_name_after_requester(const char *name)
{
    size_t n = strlen(name);
    if (n < sizeof req_temp || !temp_over_first()) {
        return false;
    }
    bool ok = memcmp(g_sprintf_buf + sizeof req_temp, name + sizeof req_temp,
                     n + 1 - sizeof req_temp) == 0;
    if (!ok) {
        fprintf(stderr, "g_sprintf_buf's bytes after the ninth are not %s's\n", name);
    }
    return ok;
}

// g_sprintf_buf as the set-up left it: all 256 bytes 'X'.
static bool sprintf_untouched(void)
{
    for (size_t i = 0; i < SPRINTF_SIZE; i++) {
        if (g_sprintf_buf[i] != 'X') {
            fprintf(stderr, "g_sprintf_buf[%zu] is %02X\n", i, (unsigned)(uint8_t)g_sprintf_buf[i]);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #191] sprintf_is went with its last readers, which read the requester's nine bytes
// now (sprintf_name_after_requester).

static bool count_visit(const char *name, HostPathKind kind, void *ctx)
{
    (void)kind;
    fprintf(stderr, "  current holds %s\n", name);
    (*(int *)ctx)++;
    return true;
}

static bool current_empty(void)
{
    int n = 0;
    return host_list_folder(fx.current, count_visit, &n) && n == 0;
}

// Nothing loaded: the World as before but the four fields 0, the party as before, the current
// game empty.
static bool nothing_loaded(void)
{
    World want;
    memcpy(&want, &before, sizeof want);
    want.dgroup.dust_shift = 0;
    want.dgroup.turn_input = 0;
    want.dgroup.speed_input = 0;
    want.dgroup.gui_event_pending = 0;
    bool world = memcmp(&want, &g_world, sizeof want) == 0;
    bool party = memcmp(&party_before, &g_party, sizeof party_before) == 0;
    bool empty = current_empty();
    if (!world || !party || !empty) {
        fprintf(stderr, "nothing loaded: world %d, party %d, current empty %d\n", world, party,
                empty);
    }
    return world && party && empty;
}

// ----------------------------------------------------------------------------- the sandbox's saves

enum { S_GSF, S_PTY, S_SFI, S_FILES };
static const char *const exts[S_FILES] = {"GSF", "PTY", "SFI"};
static const size_t sizes[S_FILES] = {GSF_BYTES, PTY_BYTES, SFI_BYTES};

typedef struct Save {
    uint8_t *b[S_FILES];
    size_t n[S_FILES];
} Save;

static Save s3, s1;

static void save_free(Save *s)
{
    for (int i = 0; i < S_FILES; i++) {
        host_free(s->b[i]);
        s->b[i] = NULL;
        s->n[i] = 0;
    }
}

static bool save_load(Save *s, const char *base)
{
    save_free(s);
    for (int i = 0; i < S_FILES; i++) {
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/%s.%s", game_dir(), base, exts[i]);
        s->b[i] = host_load_file(path, &s->n[i]);
        if (s->b[i] == NULL || s->n[i] != sizes[i]) {
            fprintf(stderr, "%s: missing or %zu bytes, expected %zu\n", path, s->n[i], sizes[i]);
            return false;
        }
    }
    return true;
}

// Whether the .GSF byte at i is one of the four places apply_start_mode clears.
static bool cleared_place(size_t i)
{
    return i == GSF_DUST || i == GSF_DUST + 1 || i == GSF_TURN || i == GSF_SPEED ||
           i == GSF_PENDING;
}

// S3 and S1 read, of GSF.md's sizes, their .GSFs different outside the four places.
static bool saves_ready(void)
{
    if (!save_load(&s3, "S3") || !save_load(&s1, "S1")) {
        return false;
    }
    for (size_t i = 0; i < GSF_BYTES; i++) {
        if (!cleared_place(i) && s1.b[S_GSF][i] != s3.b[S_GSF][i]) {
            return true;
        }
    }
    fprintf(stderr, "S1.GSF and S3.GSF do not differ\n");
    return false;
}

// [DR-1.0.1 #184] s's three files as the port's one file under S3's name, dir/S3_save.sav
// (persist_file_build, every owner OWNER_NONE: CP_184 D-12); broken: its CRC's last byte changed,
// so that the file is unreadable.
static bool save_put(const Save *s, const char *dir, bool broken)
{
    static const int16_t zero_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0}; // [DR-1.0.1 #173]
    PersistSections in = {s->b[S_GSF],           s->b[S_PTY],           s->b[S_SFI],
                          (uint32_t)s->n[S_GSF], (uint32_t)s->n[S_PTY], (uint32_t)s->n[S_SFI]};
    WorldOwners none;
    memset(&none, 0, sizeof none);
    uint32_t n = 0;
    uint8_t *file = persist_file_build(&in, &none, zero_crew_hp, &n);
    if (file != NULL && broken) {
        file[n - 1] ^= 0x01u;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/S3_save.sav", dir);
    bool ok = file != NULL && host_save_file(path, file, n);
    free(file);
    return ok;
}

// S3 into s3_dir, the decoy into decoy_dir.
static bool saves_put(const char *s3_dir, const char *decoy_dir)
{
    return save_put(&s3, s3_dir, false) && save_put(&s1, decoy_dir, false);
}

// S3 loaded: the World's .GSF S3's with the four places 0 (the function's writes after the load;
// [DR-1.0.1 #159] and helm_idle's helm_frame, S3's frame_count), the party S3's .PTY, DEFAULT.CRW
// in the current game.
static bool s3_loaded(void)
{
    static uint8_t got[GSF_BYTES];
    static uint8_t want[GSF_BYTES];
    static uint8_t pty[PTY_BYTES];
    world_gsf_write(&g_world, got);
    memcpy(want, s3.b[S_GSF], GSF_BYTES);
    for (size_t i = 0; i < GSF_BYTES; i++) {
        if (cleared_place(i)) {
            want[i] = 0;
        }
    }
    memcpy(want + GSF_HELM_FRAME, want + GSF_FRAME_COUNT, 4);
    bool ok = true;
    for (size_t i = 0; i < GSF_BYTES && ok; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "the World's .GSF byte %zu is %02X, expected %02X\n", i, got[i],
                    want[i]);
            ok = false;
        }
    }
    world_party_write(&g_party, pty);
    if (memcmp(pty, s3.b[S_PTY], PTY_BYTES) != 0) {
        fprintf(stderr, "the party is not S3.PTY\n");
        ok = false;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", fx.current);
    if (host_path_kind(path, NULL) != HOST_PATH_FILE) {
        fprintf(stderr, "%s: missing\n", path);
        ok = false;
    }
    return ok;
}

// ----------------------------------------------------------------------------- DEFAULT.NAM

static bool nam_put(const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.NAM", fx.save);
    return host_save_file(path, bytes, n);
}

// The 60-byte record of name (fewer than 60 bytes): its bytes, the NUL, stale text.
static bool nam_record(const char *name)
{
    uint8_t rec[PERSIST_NAM_SIZE];
    size_t n = strlen(name);
    memset(rec, 0xA5, sizeof rec);
    memcpy(rec, name, n);
    rec[n] = 0;
    return nam_put(rec, sizeof rec);
}

// ---------------------------------------------------------------- SA: apply_start_mode's modes

// SA-1: mode 3 without DEFAULT.NAM: the current game goes on.
UTEST(start, SA_1_no_record)
{
    ASSERT_TRUE(setup("sa1"));
    run(3);
    EXPECT_TRUE(log_is(log_v, COUNT(log_v)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_untouched());
}

// SA-2: C:\SPELLJAM\S3 with stale text after it: S3 from the save folder's root, not the decoy in
// SUB.
UTEST(start, SA_2_record_loads)
{
    SANDBOX_CASE();
    ASSERT_TRUE(setup("sa2"));
    ASSERT_TRUE(saves_ready());
    ASSERT_TRUE(saves_put(fx.save, fx.sub));
    ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
    run(3);
    EXPECT_TRUE(log_is(log_v, COUNT(log_v)));
    EXPECT_TRUE(s3_loaded());
    EXPECT_FALSE(log_has("requester")); // [DR-1.0.1 #191]
}

// SA-3: GD:AC-14's records, each from fresh folders with the right save alternating: no prompt
// and no requester, S3 loaded each time. [DR-1.0.1 #182] A:\S3 moved to SA-3b.
UTEST(start, SA_3_ac14_records)
{
    SANDBOX_CASE();
    static const struct {
        const char *record;
        bool in_sub;
    } rows[3] = {
        {"C:\\SPELLJAM\\SUB\\S3", true}, {"sub\\S3", true}, {"c:\\spelljam\\sub\\s3", true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "sa3_%zu", i);
        ASSERT_TRUE(setup(leaf));
        ASSERT_TRUE(saves_ready());
        ASSERT_TRUE(rows[i].in_sub ? saves_put(fx.sub, fx.save) : saves_put(fx.save, fx.sub));
        ASSERT_TRUE(nam_record(rows[i].record));
        run(3);
        EXPECT_TRUE(log_is(log_v, COUNT(log_v)));
        EXPECT_TRUE(s3_loaded());
    }
}

// [DR-1.0.1 #182] SA-3b, SA-10 (TA-1.0.1.7 §4.4, GD-1.0.1 PD-9 as amended): a record naming a
// place outside the save folder names nothing, even with S3 in the save folder's root: the
// requester opens, nothing is loaded, g_sprintf_buf is untouched ([DR-1.0.1 #191] but for the
// requester's nine bytes).
static bool refused_records(const char *const *records, size_t n, const char *prefix)
{
    bool ok = n > 0;
    for (size_t i = 0; i < n; i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "%s_%zu", prefix, i);
        if (!setup_in(leaf, true) || !saves_ready() || !saves_put(fx.save, fx.sub) ||
            !nam_record(records[i])) {
            fprintf(stderr, "%s: set-up failed\n", records[i]);
            return false;
        }
        run(3);
        bool row = log_is(log_d, COUNT(log_d)) && nothing_loaded() && sprintf_after_requester();
        if (!row) {
            fprintf(stderr, "record %s was not refused\n", records[i]);
        }
        ok = ok && row;
    }
    return ok;
}

// SA-3b: another drive.
UTEST(start, SA_3b_other_drive)
{
    SANDBOX_CASE();
    static const char *const records[] = {"A:\\S3"};
    EXPECT_TRUE(refused_records(records, COUNT(records), "sa3b"));
}

// SA-10: FILES_ROOT and a resolution error.
UTEST(start, SA_10_outside_save)
{
    SANDBOX_CASE();
    static const char *const records[] = {"C:\\S3", "..\\S3", "C:\\SPELLJAM\\BADNAME12\\S3"};
    EXPECT_TRUE(refused_records(records, COUNT(records), "sa10"));
}

// SA-4: the save named is not there: (a) no S3 at all; (b) [DR-1.0.1 #184] an unreadable
// S3_save.sav. load_game gives 7, the requester opens, nothing changes.
UTEST(start, SA_4a_missing_save)
{
    REQUESTER_SETUP("sa4a"); // [DR-1.0.1 #191]
    ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_name_after_requester("C:\\SPELLJAM\\S3.gsf")); // [DR-1.0.1 #191]
}

UTEST(start, SA_4b_no_sfi)
{
    REQUESTER_SETUP("sa4b"); // [DR-1.0.1 #191]
    ASSERT_TRUE(saves_ready());
    ASSERT_TRUE(save_put(&s3, fx.save, true));
    ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_name_after_requester("C:\\SPELLJAM\\S3.gsf")); // [DR-1.0.1 #191]
}

// SA-5: GD:PD-66: (a) 60 bytes without a NUL: no name; (b) the NUL at byte 59 after 59 'A': no
// name ([DR-1.0.1 #182]); (c) a 61-byte file whose NUL is its 61st byte: the 60 bytes read hold
// none.
UTEST(start, SA_5_nul)
{
    uint8_t rec[PERSIST_NAM_SIZE + 1];
    memset(rec, 'A', sizeof rec);
    // (a) [DR-1.0.1 #191] On the sandbox, the requester's nine bytes in g_sprintf_buf.
    REQUESTER_SETUP("sa5a");
    ASSERT_TRUE(nam_put(rec, PERSIST_NAM_SIZE));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_after_requester());
    // (b)
    ASSERT_TRUE(setup_in("sa5b", true));
    rec[PERSIST_NAM_SIZE - 1] = 0;
    ASSERT_TRUE(nam_put(rec, PERSIST_NAM_SIZE));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    // [DR-1.0.1 #182] 59 'A' is no 8.3 name, so outside the save folder: no name.
    EXPECT_TRUE(sprintf_after_requester());
    // (c)
    ASSERT_TRUE(setup_in("sa5c", true));
    rec[PERSIST_NAM_SIZE - 1] = 'A';
    rec[PERSIST_NAM_SIZE] = 0;
    ASSERT_TRUE(nam_put(rec, PERSIST_NAM_SIZE + 1));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_after_requester()); // [DR-1.0.1 #191]
}

// [DR-1.0.1 #171] SA-5d: GD:PD-66: a record without a NUL names nothing, so load_game is not
// called whatever g_sprintf_buf holds: with S3 in the save folder and g_sprintf_buf already
// naming it, the requester opens and nothing is loaded (the audit's DROP-b1d790f0 loads it).
UTEST(start, SA_5d_no_name_no_load)
{
    REQUESTER_SETUP("sa5d"); // [DR-1.0.1 #191]
    ASSERT_TRUE(saves_ready());
    ASSERT_TRUE(saves_put(fx.save, fx.sub));
    uint8_t rec[PERSIST_NAM_SIZE];
    memset(rec, 'A', sizeof rec);
    ASSERT_TRUE(nam_put(rec, sizeof rec));
    snprintf(g_sprintf_buf, SPRINTF_SIZE, "%s", "C:\\SPELLJAM\\S3.gsf");
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_name_after_requester("C:\\SPELLJAM\\S3.gsf")); // [DR-1.0.1 #191]
}

// SA-6: every mode but 2-9, a record present: the requester, mode 3's path not taken.
UTEST(start, SA_6_requester_modes)
{
    SANDBOX_CASE(); // [DR-1.0.1 #191]
    static const int16_t modes[5] = {1, 0, 10, -1, 0x7FFF};
    for (size_t i = 0; i < COUNT(modes); i++) {
        ASSERT_TRUE(setup_in("sa6", true)); // [DR-1.0.1 #191]
        ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
        run(modes[i]);
        EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
        EXPECT_TRUE(sprintf_after_requester()); // [DR-1.0.1 #191]
        EXPECT_TRUE(nothing_loaded());
    }
}

// SA-7: modes 2 and 4-9 (9 last): C11's stub, no requester, mode 3's path not taken.
// [DR-1.0.1 #339] Each on C11's snapshot (snapshot_put): its load, board_result_apply's stub (mode
// 4: loot_enemy_ship's after it), then the redraw; the entry gone (CP_339 §4). g_sprintf_buf holds
// the load's .ROL names now, so its check went. [DR-1.0.1 #340] board_result_apply is ported: the
// redraw alone, mode 4 loot_enemy_ship's stub before it (CP_340 D-7). [DR-1.0.1 #342]
// loot_enemy_ship is ported: the redraw alone for every mode, mode 4's loot on the citadel's kind
// straight to its end (flags bit 0 set, clear for the others) over a mem_alloc'd 22,000-byte
// save_op_buffer (CP_342 D-9).
UTEST(start, SA_7_handoff_modes)
{
    static const int16_t modes[7] = {2, 4, 5, 6, 7, 8, 9};
    static const char *const log_b[1] = {"strip"};
    for (size_t i = 0; i < COUNT(modes); i++) {
        ASSERT_TRUE(setup("sa7"));
        ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
        ASSERT_TRUE(snapshot_put());
        if (modes[i] == 4) {
            g_sf3.save_op_buffer = mem_alloc("sa7 op", 22000); // [DR-1.0.1 #342]
            ASSERT_TRUE(g_sf3.save_op_buffer != NULL);
        }
        run(modes[i]);
        EXPECT_TRUE(log_is(log_b, COUNT(log_b))); // [DR-1.0.1 #342]
        EXPECT_EQ(N(modes[i] == 4 ? 1 : 0), N(g_world.game.flags & 0x01));
        EXPECT_FALSE(log_has("requester")); // [DR-1.0.1 #191]
        EXPECT_NE(N(0), N(files_access("temp.gsf", 0)));
    }
}

// [DR-1.0.1 #375] SA-12 (CP_375 SA-1, D-4 (d); TA-1.0.1.12 §4.10): SA-7's snapshot at song 2 or 1
// with OPCREW.CRW holding one living enemy (count 1, hp 5 at 08h), so board_result_apply keeps the
// song: mode 4 at song 2 "stop stop" (load_game's, then its own, song 1 after); mode 5 at song 2
// "stop" (load_game's alone, song 2 kept); mode 4 at song 1 none.
UTEST(start, SA_12_songs)
{
    static const struct {
        uint8_t song;
        int16_t mode;
        const char *calls;
        uint8_t song_after;
    } rows[3] = {{2, 4, "stop stop", 1}, {2, 5, "stop", 2}, {1, 4, "", 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(setup("sa12"));
        ASSERT_TRUE(nam_record("C:\\SPELLJAM\\S3"));
        g_world.dgroup.travel_song = rows[i].song;
        ASSERT_TRUE(snapshot_put());
        static uint8_t opcrew[2 + CHARACTER_SIZE];
        memset(opcrew, 0, sizeof opcrew);
        opcrew[0] = 1;
        opcrew[2 + 8] = 5;
        char path[PATH_LEN];
        snprintf(path, sizeof path, "%s/%s", fx.current, "OPCREW.CRW");
        ASSERT_TRUE(host_save_file(path, opcrew, sizeof opcrew));
        if (rows[i].mode == 4) {
            g_sf3.save_op_buffer = mem_alloc("sa12 op", 22000);
            ASSERT_TRUE(g_sf3.save_op_buffer != NULL);
        }
        g_world.dgroup.travel_song = rows[i].song;
        g_rec_n = 0;
        run(rows[i].mode);
        EXPECT_STREQ(rows[i].calls, rec_text());
        EXPECT_EQ(N(rows[i].song_after), N(g_world.dgroup.travel_song));
    }
}

// SA-8: AD-8 (f): a DEFAULT.NAM shorter than 60 bytes reads as its bytes, then NULs: (a) the two
// bytes S3 name C:\SPELLJAM\S3; (b) an empty one: [DR-1.0.1 #184] C:\SPELLJAM\.gsf has no base,
// so persist_nam_path names nothing and g_sprintf_buf stays (TA-1.0.1.7 §4.2, §4.4).
UTEST(start, SA_8a_short_record)
{
    SANDBOX_CASE();
    ASSERT_TRUE(setup("sa8a"));
    ASSERT_TRUE(saves_ready());
    ASSERT_TRUE(saves_put(fx.save, fx.sub));
    ASSERT_TRUE(nam_put("S3", 2));
    run(3);
    EXPECT_TRUE(log_is(log_v, COUNT(log_v)));
    EXPECT_TRUE(s3_loaded());
}

UTEST(start, SA_8b_empty_record)
{
    REQUESTER_SETUP("sa8b"); // [DR-1.0.1 #191]
    ASSERT_TRUE(nam_put("", 0));
    run(3);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(nothing_loaded());
    EXPECT_TRUE(sprintf_after_requester()); // [DR-1.0.1 #184] [DR-1.0.1 #191]
}

// SA-9: the panel's part. (a) Chained to the travel buttons: nothing redrawn, the chain kept. (b)
// On the sandbox, chained to the combat buttons: the panel and the travel buttons drawn, the travel
// buttons chained back before the requester. [DR-1.0.1 #163] Beside the text window, only the
// redraw's strip changes row 0. [DR-1.0.1 #191] (a) on the sandbox too: the requester's box gone
// after the run.
UTEST(start, SA_9a_travel_chain)
{
    REQUESTER_SETUP("sa9a"); // [DR-1.0.1 #191]
    DRAWBUF *target = g_drawbuf_current;
    ASSERT_TRUE(target != NULL);
    fill_pattern(target);
    run(1);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(t_panel.next == &t_nspace);
    bool kept = true;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            bool window = x >= TW_X1 && x <= TW_X2 && y >= TW_Y1 && y <= TW_Y2;
            // [DR-1.0.1 #163] The redraw's strip on row 0, which the observer cleared.
            bool strip = y == 0 && x >= CLEARVW_X && x < STRIP_END;
            kept = kept && (window || strip || target->bits[y * W + x] == pat(x, y));
        }
    }
    EXPECT_TRUE(kept);
}

// [DR-1.0.1 #191] The requester's box (TA-1.0.1.7 §4.5: 161 x 141 at (75, 16)) and its layer's
// rows in g_save_buffer (space.filereq OP-2).
enum { REQ_X = 75, REQ_Y = 16, REQ_W = 161, REQ_H = 141 };

static bool chained_at_dialog;
// [DR-1.0.1 #171] The target and OPSF.MSH's size SA-9b's observer reads; what it saw drawn at the
// requester. [DR-1.0.1 #191] At the requester's open: the picture under the box from its layer's
// rows in g_save_buffer, the rest from the target.
static const DRAWBUF *sa9_target;
static uint8_t sa9_pic[W * H];
static bool sa9_seen;

static void sa9_open(void)
{
    chained_at_dialog =
        g_panel_last_button != NULL && g_panel_last_button->next == g_sf3.nspace_buttons;
    if (sa9_target == NULL || g_save_buffer == NULL) {
        return;
    }
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            bool in_box = x >= REQ_X && x < REQ_X + REQ_W && y >= REQ_Y && y < REQ_Y + REQ_H;
            sa9_pic[y * W + x] = in_box ? g_save_buffer[(y - REQ_Y) * REQ_W + (x - REQ_X)]
                                        : sa9_target->bits[y * W + x];
        }
    }
    sa9_seen = true;
}

// Whether a pixel of the rectangle differs from the pattern.
static bool drawn_in(const DRAWBUF *b, int x0, int y0, int w, int h)
{
    for (int y = y0; y < y0 + h; y++) {
        for (int x = x0; x < x0 + w; x++) {
            if (b->bits[y * W + x] != pat(x, y)) {
                return true;
            }
        }
    }
    return false;
}

UTEST(start, SA_9b_combat_chain)
{
    REQUESTER_SETUP("sa9b"); // [DR-1.0.1 #191] the installation and lib_init(3) first
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/OPSF.MSH", game_dir());
    size_t n = 0;
    uint8_t *opsf = host_load_file(path, &n);
    ASSERT_TRUE(opsf != NULL);
    ASSERT_TRUE(n > 9);
    int opsf_w = opsf[4] | opsf[5] << 8;
    int opsf_h = opsf[6] | opsf[7] << 8;
    host_free(opsf);
    ASSERT_TRUE(opsf_w > 0 && opsf_h > 0 && OPSF_X + opsf_w <= W && OPSF_Y + opsf_h <= H);
    g_mouse_present = 0;
    sysmenu_load();
    ASSERT_TRUE(g_panel_last_button != NULL);
    ASSERT_TRUE(g_sf3.combat_buttons != NULL && g_sf3.nspace_buttons != NULL);
    g_panel_last_button->next = g_sf3.combat_buttons;
    DRAWBUF *target = target_make();
    fill_pattern(target);
    chained_at_dialog = false;
    // [DR-1.0.1 #171] At the requester the panel's picture is the panel redrawn and then the travel
    // buttons drawn, TA-1.0.1.6 §4.4's order: the OPSF rectangle as the picture seen there equals
    // the same two calls made again on the target after the run (the audit's DEL-724931b1 leaves
    // the pattern outside the buttons, DEL-0745983f the panel's own pixels under them; neither
    // shows after the run, whose view_frame_draw is beside the panel). [DR-1.0.1 #191] Seen at
    // the requester's open, under its box from its layer (CP_191 §4).
    sa9_target = target;
    sa9_seen = false;
    open_fn = sa9_open;
    run(1);
    sa9_target = NULL;
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    EXPECT_TRUE(chained_at_dialog);
    EXPECT_TRUE(g_panel_last_button->next == g_sf3.nspace_buttons);
    EXPECT_TRUE(drawn_in(target, OPSF_X, OPSF_Y, opsf_w, opsf_h));
    EXPECT_TRUE(drawn_in(target, B19_X, B19_Y, B19_W, B19_H));
    ASSERT_TRUE(sa9_seen);
    button_panel_redraw();
    gui_redraw_buttons(g_sf3.nspace_buttons);
    bool same = true;
    for (int y = OPSF_Y; y < OPSF_Y + opsf_h; y++) {
        same = same &&
               memcmp(sa9_pic + y * W + OPSF_X, target->bits + y * W + OPSF_X, (size_t)opsf_w) == 0;
    }
    EXPECT_TRUE(same);
}

// SA-10: the state around the modes and the redraw, mode 1, against what each step sets.
// [DR-1.0.1 #163] The redraw by the strip: bowvw drawn, the event no longer pending (CP_163 D-5,
// R-3). [DR-1.0.1 #191] At the requester's open, the state the requester leaves alone; its flush,
// hide and reset are SA-11's at mode 3 (CP_191 R-9).
typedef struct Sa10Seen {
    bool at_dialog;
    uint8_t pending_dialog;
    int16_t line, last_line;
    bool sentinels_dialog;
} Sa10Seen;

static Sa10Seen sa10;
static GADGET dummy_active;

static bool sentinels_kept(void)
{
    return g_world.dgroup.dust_shift == DUST_SENTINEL &&
           g_world.dgroup.turn_input == TURN_SENTINEL &&
           g_world.dgroup.speed_input == SPEED_SENTINEL;
}

static void key_queue(void)
{
    HostInput in;
    memset(&in, 0, sizeof in);
    in.kind = HOST_KEY;
    in.scan = 0x1E;
    in.down = true;
    (void)host_push_input(&in);
    (void)kbd_poll();
}

static void sa10_open(void)
{
    sa10.at_dialog = true;
    sa10.pending_dialog = g_world.dgroup.gui_event_pending;
    sa10.line = g_textwin_line;
    sa10.last_line = g_textwin_last_line;
    sa10.sentinels_dialog = sentinels_kept();
}

UTEST(start, SA_10_state)
{
    REQUESTER_SETUP("sa10"); // [DR-1.0.1 #191]
    g_textwin_line = 3;
    g_textwin_last_line = 2;
    memset(&sa10, 0, sizeof sa10);
    // [DR-1.0.1 #159] helm_idle's inputs (CP_159 C-9, D-13).
    g_world.dgroup.frame_count = 0x12345678u;
    g_world.game.helm_frame = 0;
    g_sf3.turn_rate = 7;
    open_fn = sa10_open; // [DR-1.0.1 #191]
    run(1);
    EXPECT_TRUE(log_is(log_d, COUNT(log_d)));
    ASSERT_TRUE(sa10.at_dialog);
    EXPECT_EQ(N(1), N(sa10.pending_dialog));
    EXPECT_EQ(N(0), N(sa10.line));
    EXPECT_EQ(N(6), N(sa10.last_line));
    EXPECT_TRUE(sa10.sentinels_dialog);
    EXPECT_TRUE(strip_bowvw);
    // After: the three fields and gui_event_pending 0; [DR-1.0.1 #159] helm_idle's helm_frame and
    // turn_rate (CP_159 C-9).
    EXPECT_EQ(N(0x12345678u), N(g_world.game.helm_frame));
    EXPECT_EQ(N(1), N(g_sf3.turn_rate));
    EXPECT_EQ(N(0), N(g_world.dgroup.dust_shift));
    EXPECT_EQ(N(0), N(g_world.dgroup.turn_input));
    EXPECT_EQ(N(0), N(g_world.dgroup.speed_input));
    EXPECT_EQ(N(0), N(g_world.dgroup.gui_event_pending));
}

// [DR-1.0.1 #191] SA-11: mode 3 with no record opens no requester: a key queued and g_gui_active
// set before the call, a hidden mouse's count 2: after, nothing queued (the flushes), g_gui_active
// NULL (the dispatcher's reset) and the count 2 (the redraw's hide and show) (CP_191 R-9).
UTEST(start, SA_11_redraw_state)
{
    ASSERT_TRUE(setup("sa11"));
    // A mouse that stays hidden throughout (its count never reaches 0, so no cursor is drawn).
    g_mouse_present = 0xFFFF;
    g_mouse_hide_count = 2;
    key_queue();
    ASSERT_EQ(N(1), N(g_input_count));
    g_gui_active = &dummy_active;
    run(3);
    EXPECT_TRUE(log_is(log_v, COUNT(log_v)));
    EXPECT_TRUE(g_gui_active == NULL);
    (void)kbd_poll();
    EXPECT_EQ(N(0), N(g_input_count));
    EXPECT_EQ(N(2), N(g_mouse_hide_count));
}
#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_start: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
