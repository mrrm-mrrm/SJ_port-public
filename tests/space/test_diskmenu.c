// [DR-1.0.1 #192] space.diskmenu (TA-1.0.1.7 §4.6, §4.7, §8, §11, AD-8, AD-9 (a); GD-1.0.1 PD-25,
// AC-10, AC-28, RL-1, RL-4, RL-22; coding plan CP_192 §4): game/space's disk_menu in sf3_disk.c
// against SJ_decomp src/sf3/OVL01.c (OVL01:1323, read through the curated decompile) and
// docs/game/sf3-disk.md "The DISK menu", "Quirks", as GD-1.0.1 PD-25 changes them.
//
// Every case runs on SJPORT_GAME_DIR, the installation (DISK.BTN, the panel's buttons, the
// requester's FILEREQ.BTN), and skips without it. The harness is space.dialogs': lib_init(3)'s
// modules headless in virtual time on a fixed clock, the identity font for every font, a 320 x 200
// target with an erase buffer filled with a pattern, g_save_buffer a static 24,000-byte block;
// SCRATCH/<case>/save and /current are the places; the save folder holds S1_save.sav and
// S3_save.sav (the sandbox's S1 and S3 three files as the port's one file, owners zero) and
// DEFAULT.NAM = R0 (C:\SPELLJAM\S1, NUL, A5h to 60 bytes); the state is load_game of S1 (asserted
// 0) with no DEFAULT.PTY and no PREFS.DAT in the current game. Then the panel of sysmenu_load with
// its next NULL and saving 0, as sysmenu_run leaves both before the menu; g_prefs = {music 0, sound
// 22h, button_anims 0, hp_bars 44h, difficulty 0655h, combat_delay 0877h}, so that PREFS.DAT's
// expected bytes are 00 22 00 44 55 06 77 08.
//
// The menu and the requester are driven through their own input: an observer of virtual time plays
// timed acts at 100-ms steps, each counted from its phase's open: M from the first sight of a
// control of id 20 right after the panel's last button (DISK chained), R from the first sight of
// kbd_set_passthrough(-1) == 7 (the requester), C from the first observation after the call. Guard
// ESCs late in each phase (safe in the menu, the requester, the confirm and the message box) turn a
// menu that never opens or never ends into a failed case, never a hang; a row that a guard ends
// fails too (run_end), so every row's 0 shows its own act leaving the menu. At the M open the
// observer keeps the picture and the ids of the chain after the panel. Each EV_MESSAGE_BOX is
// logged as "box: <text>" ([maintenance #389] no hook). Every expected value is the sandbox's own
// bytes or the test's literal; nothing expected is computed by src/. TRC_1 exists only under
// SJPORT_TRACE.
//
// Built a second time with SPACE_DISKMENU_EXITS as test_space_diskmenu_exits, whose diskmenu_exit
// cases end the process in its own scratch folder; CTest runs each through
// tests/app/expect_exit.cmake and matches its stderr (X-1 without SJPORT_GAME_DIR prints
// "SKIPPED:" and exits 0). main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/anim/anim.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/events/events.h"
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
#include "game/space/space.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"
#include "persist/persist_test.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define REL_LEN 64
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

enum {
    W = 320,
    H = 200,
    SAVE_BYTES = 24000,
    // GSF.md: the sandbox saves' sizes; S1's and S3's logs are empty.
    GSF_BYTES = 13329,
    PTY_BYTES = 5290,
    SFI_FIXED = 103297,
    LOG_LEN_BYTES = 4,
    PREFS_BYTES = 8,
    // DISK.BTN (tools/fmt/btn.py -v): five controls, ids 20-24.
    DISK_FIRST = 20,
    DISK_COUNT = 5,
    // Set-1 make codes of the keys the cases press.
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_F = 0x21,
    K_O = 0x18,
    K_Q = 0x10,
    K_L = 0x26,
    K_S = 0x1F,
    K_N = 0x31,
    K_X = 0x2D,
    K_Y = 0x15,
    K_Z = 0x2C,
    K_F1 = 0x3B,
    K_F2 = 0x3C
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    char game[PATH_LEN];
} Fixture;

static Fixture fx;

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// The helpers of the plain build's cases.
#ifndef SPACE_DISKMENU_EXITS

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

// dir/rel's bytes (host's block), *n its size; NULL when absent.
static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

static bool absent(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    if (host_path_kind(path, NULL) != HOST_PATH_NONE) {
        fprintf(stderr, "%s: there, expected absent\n", path);
        return false;
    }
    return true;
}

// dir/rel equal to want's n bytes (n > 0); the first difference on stderr.
static bool file_is(const char *dir, const char *rel, const uint8_t *want, size_t n)
{
    if (n == 0) {
        fprintf(stderr, "%s: an empty expectation\n", rel);
        return false;
    }
    size_t got_n = 0;
    uint8_t *got = load(dir, rel, &got_n);
    if (got == NULL) {
        fprintf(stderr, "%s/%s: missing\n", dir, rel);
        return false;
    }
    bool ok = got_n == n;
    if (!ok) {
        fprintf(stderr, "%s/%s: %zu bytes, expected %zu\n", dir, rel, got_n, n);
    }
    for (size_t i = 0; ok && i < n; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s/%s: byte %zu is %02X, expected %02X\n", dir, rel, i, got[i],
                    want[i]);
            ok = false;
        }
    }
    host_free(got);
    return ok;
}

// ------------------------------------------------------------------- one folder's listing

enum { LISTING_MAX = 32 };

typedef struct Listing {
    char name[LISTING_MAX][REL_LEN];
    int n;
    bool full;
} Listing;

static bool list_visit(const char *name, HostPathKind kind, void *ctx)
{
    Listing *ls = ctx;
    (void)kind;
    if (ls->n >= LISTING_MAX) {
        ls->full = true;
        return false;
    }
    snprintf(ls->name[ls->n], REL_LEN, "%s", name);
    ls->n++;
    return true;
}

static bool same_name(const char *a, const char *b)
{
    for (; *a != '\0' && *b != '\0'; a++, b++) {
        char x = *a >= 'a' && *a <= 'z' ? (char)(*a - 32) : *a;
        char y = *b >= 'a' && *b <= 'z' ? (char)(*b - 32) : *b;
        if (x != y) {
            return false;
        }
    }
    return *a == *b;
}

// dir holds exactly want's n entries (letter case ignored): no backup, nothing more.
static bool folder_holds(const char *dir, const char *const *want, size_t n)
{
    Listing ls;
    ls.n = 0;
    ls.full = false;
    if (!host_list_folder(dir, list_visit, &ls) || ls.full) {
        fprintf(stderr, "%s cannot be listed\n", dir);
        return false;
    }
    bool ok = true;
    for (int i = 0; i < ls.n; i++) {
        bool wanted = false;
        for (size_t k = 0; k < n && !wanted; k++) {
            wanted = same_name(ls.name[i], want[k]);
        }
        if (!wanted) {
            fprintf(stderr, "%s: %s is there, unexpected\n", dir, ls.name[i]);
            ok = false;
        }
    }
    for (size_t k = 0; k < n; k++) {
        bool found = false;
        for (int i = 0; i < ls.n && !found; i++) {
            found = same_name(ls.name[i], want[k]);
        }
        if (!found) {
            fprintf(stderr, "%s: %s is missing\n", dir, want[k]);
            ok = false;
        }
    }
    return ok;
}

// The save folder as the set-up leaves it, and with S9's save.
static const char *const SAVE_NAMES[] = {"S1_save.sav", "S3_save.sav", "DEFAULT.NAM"};
static const char *const SAVE_NAMES_S9[] = {"S1_save.sav", "S3_save.sav", "S9_save.sav",
                                            "DEFAULT.NAM"};

// ----------------------------------------------------------------------- the sandbox's saves

enum { S_GSF, S_PTY, S_SFI, S_FILES };
static const char *const exts[S_FILES] = {"GSF", "PTY", "SFI"};

typedef struct Save {
    uint8_t *b[S_FILES];
    size_t n[S_FILES];
} Save;

static Save s1, s3;

static void save_free(Save *s)
{
    for (int i = 0; i < S_FILES; i++) {
        host_free(s->b[i]);
        s->b[i] = NULL;
        s->n[i] = 0;
    }
}

// The sandbox's base.GSF, .PTY and .SFI, of GSF.md's sizes.
static bool save_read(Save *s, const char *base)
{
    static const size_t sizes[S_FILES] = {GSF_BYTES, PTY_BYTES, SFI_FIXED + LOG_LEN_BYTES};
    save_free(s);
    for (int i = 0; i < S_FILES; i++) {
        char rel[REL_LEN];
        snprintf(rel, sizeof rel, "%s.%s", base, exts[i]);
        s->b[i] = load(game_dir(), rel, &s->n[i]);
        if (s->b[i] == NULL || s->n[i] != sizes[i]) {
            fprintf(stderr, "%s: missing or %zu bytes, expected %zu\n", rel, s->n[i], sizes[i]);
            return false;
        }
    }
    return true;
}

// s's three files as the port's one file dir/<name>_save.sav, every owner zero.
static bool save_put(const Save *s, const char *dir, const char *name)
{
    static const int16_t zero_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0}; // [DR-1.0.1 #173]
    PersistSections in = {s->b[S_GSF],           s->b[S_PTY],           s->b[S_SFI],
                          (uint32_t)s->n[S_GSF], (uint32_t)s->n[S_PTY], (uint32_t)s->n[S_SFI]};
    WorldOwners none;
    memset(&none, 0, sizeof none);
    uint32_t n = 0;
    uint8_t *file = persist_file_build(&in, &none, zero_crew_hp, &n);
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", name);
    bool ok = file != NULL && put(dir, rel, file, n);
    free(file);
    return ok;
}

// ------------------------------------------------------------------------- DEFAULT.NAM

// R0: C:\SPELLJAM\S1, its NUL, A5h to 60 bytes.
static void nam_r0(uint8_t out[PERSIST_NAM_SIZE])
{
    static const char text[] = "C:\\SPELLJAM\\S1";
    memset(out, 0xA5, PERSIST_NAM_SIZE);
    memcpy(out, text, sizeof text);
}

static bool nam_is_r0(void)
{
    uint8_t want[PERSIST_NAM_SIZE];
    nam_r0(want);
    return file_is(fx.save, "DEFAULT.NAM", want, sizeof want);
}

// "S9 saved": S9_save.sav readable, its .PTY S1.PTY's bytes; DEFAULT.NAM C:\SPELLJAM\S9, NUL,
// zeros (GD-1.0.1 PD-13); the save folder the set-up's and S9's.
static bool s9_saved(void)
{
    size_t n = 0;
    uint8_t *file = load(fx.save, "S9_save.sav", &n);
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners owners;
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173] scratch, not read
    bool ok = file != NULL && n <= UINT32_MAX &&
              persist_file_sections(file, (uint32_t)n, &sec, &owners, crew);
    if (!ok) {
        fprintf(stderr, "S9_save.sav: no readable file\n");
    }
    ok = ok && sec.pty_size == s1.n[S_PTY] && memcmp(sec.pty, s1.b[S_PTY], s1.n[S_PTY]) == 0;
    host_free(file);
    uint8_t nam[PERSIST_NAM_SIZE];
    memset(nam, 0, sizeof nam);
    memcpy(nam, "C:\\SPELLJAM\\S9", 14);
    bool nam_ok = file_is(fx.save, "DEFAULT.NAM", nam, sizeof nam);
    bool folder = folder_holds(fx.save, SAVE_NAMES_S9, COUNT(SAVE_NAMES_S9));
    return ok && nam_ok && folder;
}

// DEFAULT.PTY in the current game equal to S1.PTY.
static bool pty_written(void) { return file_is(fx.current, "DEFAULT.PTY", s1.b[S_PTY], PTY_BYTES); }

// PREFS.DAT in the current game equal to the set-up's g_prefs' 8 bytes.
static bool prefs_written(void)
{
    static const uint8_t want[PREFS_BYTES] = {0x00, 0x22, 0x00, 0x44, 0x55, 0x06, 0x77, 0x08};
    return file_is(fx.current, "PREFS.DAT", want, sizeof want);
}

// "Nothing written": no DEFAULT.PTY, no PREFS.DAT, DEFAULT.NAM R0, the save folder as set up.
static bool nothing_written(void)
{
    bool pty = absent(fx.current, "DEFAULT.PTY");
    bool prefs = absent(fx.current, "PREFS.DAT");
    bool nam = nam_is_r0();
    bool folder = folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES));
    return pty && prefs && nam && folder;
}

#endif

// ----------------------------------------------------------------------- fonts and target

static FONT *f_one;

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

// Every font the identity font (height 6, advance 4).
static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 4);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

static DRAWBUF *tgt;
static uint8_t save_block[SAVE_BYTES];

static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_spat(DRAWBUF *b)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = spat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
}

// ------------------------------------------------------------------ the log of the boxes

enum { BOX_MAX = 8, BOX_TEXT = 64 };
static char box_text[BOX_MAX][BOX_TEXT];
static int box_n;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        if (box_n < BOX_MAX) {
            snprintf(box_text[box_n], BOX_TEXT, "box: %s", ev->text);
        }
        box_n++;
    }
}

// ----------------------------------------------------------------------------- timed acts

typedef enum { PH_M, PH_R, PH_C, PHASES } Phase;
typedef enum { A_PUSH, A_SET, A_CALL } ActKind;

// Fields widest first (the analyzer's padding check).
typedef struct Act {
    uint64_t at;
    const char *text;
    void (*fn)(void);
    Phase ph;
    ActKind kind;
    HostInput in;
    bool done;
    bool guard; // one of guards(): a row that needs one to end fails (run_end)
} Act;

static Act acts[64];
static int acts_n;
static bool calling;            // disk_menu is running (the C phase's start)
static bool ph_open[PHASES];    // each phase seen open
static uint64_t ph_at[PHASES];  // and when
static uint8_t open_pic[W * H]; // the picture at the M open

// The ids of the chain after the panel at the M open, and its length.
enum { IDS_MAX = 8 };
static int16_t open_ids[IDS_MAX];
static int open_len;

// The active field's text set (within its maxlen), its cursor at the end.
static void field_set(const char *text)
{
    if (g_gui_active == NULL || g_gui_active->type != 3) {
        fprintf(stderr, "field_set: no field holds the keyboard\n");
        return;
    }
    GUI_INPUT *rec = g_gui_active->data;
    snprintf(rec->buf, (size_t)rec->maxlen + 1, "%s", text);
    rec->cursor = (int16_t)strlen(rec->buf);
    rec->scroll = 0;
}

// The M open: the picture and the chain after the panel.
static void m_record(void)
{
    memcpy(open_pic, tgt->bits, sizeof open_pic);
    open_len = 0;
    for (const GADGET *g = g_panel_last_button->next; g != NULL; g = g->next) {
        if (open_len < IDS_MAX) {
            open_ids[open_len] = g->id;
        }
        open_len++;
    }
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (calling && !ph_open[PH_C]) {
        ph_open[PH_C] = true;
        ph_at[PH_C] = now;
    }
    if (calling && !ph_open[PH_M] && g_panel_last_button != NULL &&
        g_panel_last_button->next != NULL && g_panel_last_button->next->id == DISK_FIRST) {
        ph_open[PH_M] = true;
        ph_at[PH_M] = now;
        m_record();
    }
    if (calling && !ph_open[PH_R] && kbd_set_passthrough(-1) == 7) {
        ph_open[PH_R] = true;
        ph_at[PH_R] = now;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || !ph_open[a->ph] || now < ph_at[a->ph] + a->at) {
            continue;
        }
        if (a->kind == A_PUSH) {
            a->done = host_push_input(&a->in);
        } else if (a->kind == A_SET) {
            field_set(a->text);
            a->done = true;
        } else {
            a->fn();
            a->done = true;
        }
    }
}

// ------------------------------------------------------------------------------ the start

// Every module at its program image, virtual time at 0 with the observer. [maintenance #389]
static bool run_start(void)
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
    persist_test_fail_at(0, 0);
    events_subscribe(on_event, NULL);
    box_n = 0;
    acts_n = 0;
    calling = false;
    memset(ph_open, 0, sizeof ph_open);
    open_len = 0;
    return true;
}

// The case's folders from nothing (game, when installation is NULL, an empty installation), the
// installation, lib_init(3) (not on an empty one), the identity fonts, the target filled with the
// pattern, g_save_buffer the static block.
static bool run_engine(const char *name, const char *installation)
{
    if (!run_start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    join(fx.game, fx.root, "game");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current) ||
        !host_make_dirs(fx.game) ||
        !content_set_installation(installation != NULL ? installation : fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    // An empty installation has no font for lib_init (X-2 needs no engine past btn_load's open).
    if (installation != NULL) {
        lib_init(3);
        shutdown_init();
    }
    fonts_identity();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    fill_spat(tgt);
    g_gui_color_light = 0x11;
    g_gui_color_face = 0x22;
    g_gui_color_dark = 0x33;
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    return true;
}

// The panel of sysmenu_load with its next NULL and saving 0, as sysmenu_run leaves them.
static bool panel_bare(void)
{
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    g_panel_last_button->next = NULL;
    g_drawbuf_erase_enabled = 0;
    return true;
}

#ifndef SPACE_DISKMENU_EXITS

static Act *act_new(Phase ph, int step, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->ph = ph;
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void key(Phase ph, int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    act_new(ph, step, A_PUSH)->in = make;
    act_new(ph, step, A_PUSH)->in = brk;
}

static void mouse(Phase ph, int step, uint8_t button, bool down, int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, button, x, y, 0};
    act_new(ph, step, A_PUSH)->in = in;
}

static void call_at(Phase ph, int step, void (*fn)(void)) { act_new(ph, step, A_CALL)->fn = fn; }

// "FILE name": F, its text set, Enter at R 1-3; the next step returned.
static int file_set(const char *name)
{
    key(PH_R, 1, K_F);
    act_new(PH_R, 2, A_SET)->text = name;
    key(PH_R, 3, K_ENTER);
    return 4;
}

// ------------------------------------------------------------------------------ the set-up

static size_t live_before; // the blocks right before the last run
static bool live_kept;     // and after it, as before
static int guards_fired;   // [DR-1.0.1 #192] the guard acts played in the last run

// The run's state (the header's harness): the engine, the save folder's two saves and R0, S1
// loaded, no DEFAULT.PTY nor PREFS.DAT, the bare panel, g_prefs; the logs empty again.
static bool run_setup(const char *name)
{
    if (!run_engine(name, game_dir())) {
        return false;
    }
    if ((s1.b[S_GSF] == NULL && !save_read(&s1, "S1")) ||
        (s3.b[S_GSF] == NULL && !save_read(&s3, "S3")) || !save_put(&s1, fx.save, "S1") ||
        !save_put(&s3, fx.save, "S3")) {
        return false;
    }
    uint8_t r0[PERSIST_NAM_SIZE];
    nam_r0(r0);
    if (!put(fx.save, "DEFAULT.NAM", r0, sizeof r0)) {
        return false;
    }
    char b[FILEREQ_PATH_SIZE] = "C:\\SPELLJAM\\S1.gsf";
    if (load_game(b) != 0) {
        fprintf(stderr, "the set-up's load_game of S1 failed\n");
        return false;
    }
    (void)files_unlink("default.pty");
    if (!absent(fx.current, "DEFAULT.PTY") || !absent(fx.current, "PREFS.DAT") || !panel_bare()) {
        return false;
    }
    PREFS prefs = {0x00, 0x22, 0x00, 0x44, 0x0655, 0x0877};
    g_prefs = prefs;
    fill_spat(tgt);
    box_n = 0;
    return true;
}

#define RUN_CASE(name)                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(run_setup(name));                                                              \
    } while (0)

// [DR-1.0.1 #192] One guard ESC, its make and break marked as guards (review cycle 1).
static void guard_key(Phase ph, int step)
{
    int first = acts_n;
    key(ph, step, K_ESC);
    for (int i = first; i < acts_n; i++) {
        acts[i].guard = true;
    }
}

// The guard ESCs: late in each phase, after every case's own acts.
static void guards(void)
{
    for (int k = 30; k <= 36; k += 2) {
        guard_key(PH_M, k);
        guard_key(PH_R, k);
        guard_key(PH_C, 30 + k);
    }
}

// disk_menu with the case's acts and the guards; the acts dropped after, the input drained; the
// blocks before and after compared.
static int16_t run_menu(void)
{
    guards();
    memset(ph_open, 0, sizeof ph_open);
    open_len = 0;
    live_before = mem_test_live();
    calling = true;
    int16_t r = disk_menu();
    calling = false;
    live_kept = mem_test_live() == live_before;
    if (!live_kept) {
        fprintf(stderr, "blocks: %zu before, %zu after\n", live_before, mem_test_live());
    }
    // [DR-1.0.1 #192] The guards played (review cycle 1).
    guards_fired = 0;
    for (int i = 0; i < acts_n; i++) {
        if (acts[i].guard && acts[i].done) {
            guards_fired++;
        }
    }
    if (guards_fired != 0) {
        fprintf(stderr, "%d guard acts played: the menu did not leave by the row's own act\n",
                guards_fired);
    }
    acts_n = 0;
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    return r;
}

// What every row checks after its run: the menu opened, no stub, the blocks kept, the panel's next
// NULL; [DR-1.0.1 #192] and no guard played, so the row's own act ended the menu (review cycle 1:
// a guard's ESC gives the same 0 and "nothing written" as a button that leaves).
static void run_end(int *utest_result)
{
    EXPECT_TRUE(ph_open[PH_M]);
    EXPECT_EQ(N(0), N(guards_fired));
    EXPECT_TRUE(live_kept);
    EXPECT_TRUE(g_panel_last_button != NULL && g_panel_last_button->next == NULL);
}

#define RUN_END() run_end(utest_result)

// The first differing pixel of two pictures on stderr; true when they are equal.
static bool pictures_equal(const char *what, const uint8_t *got, const uint8_t *want)
{
    for (int i = 0; i < W * H; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, i % W, i / W, got[i],
                    want[i]);
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------------- DM: the menu

// DM-1: ESC: 0. At the open the chain after the panel DISK's five (20-24, then NULL) and the
// picture the one before with a fresh DISK.BTN drawn by gui_redraw_buttons (on ref); after, the
// panel's next NULL and the picture that reference with button_panel_redraw of the unchained
// panel. Nothing written, start 0, quit 0, no box.
UTEST(diskmenu, DM_1_esc)
{
    RUN_CASE("dm1");
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    key(PH_M, 1, K_ESC);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    ASSERT_EQ(N(DISK_COUNT), N(open_len));
    for (int i = 0; i < DISK_COUNT; i++) {
        EXPECT_EQ(N(DISK_FIRST + i), N(open_ids[i]));
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    ASSERT_TRUE(ref != NULL);
    static uint8_t after[W * H];
    memcpy(after, tgt->bits, sizeof after);
    memcpy(ref->bits, before, sizeof before);
    drawbuf_select(ref);
    GADGET *disk = btn_load("disk");
    ASSERT_TRUE(disk != NULL);
    gui_redraw_buttons(disk);
    gui_controls_free(disk);
    EXPECT_TRUE(pictures_equal("at the open", open_pic, ref->bits));
    EXPECT_NE(0, memcmp(open_pic, before, sizeof before)); // DISK was drawn
    button_panel_redraw();
    drawbuf_select(tgt);
    EXPECT_TRUE(pictures_equal("after", after, ref->bits));
    EXPECT_TRUE(nothing_written());
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_EQ(N(0), N(box_n));
}

// DM-2: a right release leaves (0); a left press and release off every control does not, F2 then
// returns 2. Nothing written either way.
UTEST(diskmenu, DM_2_mouse)
{
    RUN_CASE("dm2a");
    mouse(PH_M, 1, 1, false, 10, 10);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(nothing_written());

    RUN_CASE("dm2b");
    mouse(PH_M, 1, 0, true, 10, 190);
    mouse(PH_M, 1, 0, false, 10, 190);
    key(PH_M, 3, K_F2);
    EXPECT_EQ(N(2), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(nothing_written());
}

// DM-3: EXIT (X): 0, nothing written, the chain freed.
UTEST(diskmenu, DM_3_exit)
{
    RUN_CASE("dm3");
    key(PH_M, 1, K_X);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(nothing_written());
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
}

// DM-4: LOAD (L): 0, start mode 1, no requester (game_loop opens the dialog), nothing written.
UTEST(diskmenu, DM_4_load)
{
    RUN_CASE("dm4");
    key(PH_M, 1, K_L);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    EXPECT_EQ(N(1), N(g_sf3.start_mode));
    EXPECT_FALSE(ph_open[PH_R]);
    EXPECT_TRUE(nothing_written());
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
}

// DM-5: SAVE (S), FILE S9, OK: 0, S9 saved, DEFAULT.PTY S1.PTY, PREFS.DAT the 8 bytes, no quit.
UTEST(diskmenu, DM_5_save)
{
    RUN_CASE("dm5");
    key(PH_M, 1, K_S);
    int s = file_set("S9");
    key(PH_R, s, K_O);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(ph_open[PH_R]);
    EXPECT_TRUE(s9_saved());
    EXPECT_TRUE(pty_written());
    EXPECT_TRUE(prefs_written());
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_EQ(N(0), N(g_sf3.start_mode));
    EXPECT_EQ(N(0), N(box_n));
}

// DM-6: (3, 3); SAVE, the requester quit (Q): 0, no new save, DEFAULT.NAM R0; DEFAULT.PTY and
// PREFS.DAT written all the same (the kept quirk); (3, 3) kept; no quit.
UTEST(diskmenu, DM_6_save_cancelled)
{
    RUN_CASE("dm6");
    g_world.game.ram_order = 3;
    g_world.game.enemy_intent = 3;
    key(PH_M, 1, K_S);
    key(PH_R, 1, K_Q);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(ph_open[PH_R]);
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(pty_written());
    EXPECT_TRUE(prefs_written());
    EXPECT_EQ(N(3), N(g_world.game.ram_order));
    EXPECT_EQ(N(3), N(g_world.game.enemy_intent));
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_EQ(N(0), N(box_n));
}

// DM-7: SAVE, FILE A;B (refused), OK, Enter at the box: 0, "SAVE FAILED." once, no new file, R0;
// DEFAULT.PTY and PREFS.DAT written; no quit.
UTEST(diskmenu, DM_7_save_failed)
{
    RUN_CASE("dm7");
    key(PH_M, 1, K_S);
    int s = file_set("A;B");
    key(PH_R, s, K_O);
    key(PH_R, s + 2, K_ENTER);
    EXPECT_EQ(N(0), N(run_menu()));
    RUN_END();
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(pty_written());
    EXPECT_TRUE(prefs_written());
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
}

// DM-8: QUIT (Q) answered OK (Enter): 0, quit 7, nothing written; ram_order and enemy_intent both
// cleared when either is 3, each alone: (3, 5) and (5, 3) to (0, 0), (2, 4) and (4, 2) kept.
UTEST(diskmenu, DM_8_quit)
{
    static const struct {
        uint8_t ram, enemy, ram_after, enemy_after;
    } rows[4] = {{3, 5, 0, 0}, {5, 3, 0, 0}, {2, 4, 2, 4}, {4, 2, 4, 2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "dm8_%zu", i);
        RUN_CASE(leaf);
        g_world.game.ram_order = rows[i].ram;
        g_world.game.enemy_intent = rows[i].enemy;
        key(PH_M, 1, K_Q);
        key(PH_M, 3, K_ENTER);
        EXPECT_EQ(N(0), N(run_menu()));
        RUN_END();
        EXPECT_EQ(N(7), N(g_sf3.quit_to_dos));
        EXPECT_EQ(N(rows[i].ram_after), N(g_world.game.ram_order));
        EXPECT_EQ(N(rows[i].enemy_after), N(g_world.game.enemy_intent));
        EXPECT_TRUE(nothing_written());
        EXPECT_EQ(N(0), N(g_sf3.start_mode));
    }
}

// DM-9: (3, 3); QUIT answered NO (ESC): the menu stays, F2 then returns 2; no quit, (3, 3),
// nothing written.
UTEST(diskmenu, DM_9_quit_no)
{
    RUN_CASE("dm9");
    g_world.game.ram_order = 3;
    g_world.game.enemy_intent = 3;
    key(PH_M, 1, K_Q);
    key(PH_M, 3, K_ESC);
    key(PH_M, 6, K_F2);
    EXPECT_EQ(N(2), N(run_menu()));
    RUN_END();
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_EQ(N(3), N(g_world.game.ram_order));
    EXPECT_EQ(N(3), N(g_world.game.enemy_intent));
    EXPECT_TRUE(nothing_written());
}

// DM-10: SAVE AND QUIT (N), FILE S9, OK (GD-1.0.1 AC-10): 0, quit 7, S9 saved, DEFAULT.PTY S1.PTY,
// PREFS.DAT the 8 bytes; (3, 5) cleared, (4, 2) kept.
UTEST(diskmenu, DM_10_save_and_quit)
{
    static const struct {
        uint8_t ram, enemy, ram_after, enemy_after;
    } rows[2] = {{3, 5, 0, 0}, {4, 2, 4, 2}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "dm10_%zu", i);
        RUN_CASE(leaf);
        g_world.game.ram_order = rows[i].ram;
        g_world.game.enemy_intent = rows[i].enemy;
        key(PH_M, 1, K_N);
        int s = file_set("S9");
        key(PH_R, s, K_O);
        EXPECT_EQ(N(0), N(run_menu()));
        RUN_END();
        EXPECT_EQ(N(7), N(g_sf3.quit_to_dos));
        EXPECT_TRUE(s9_saved());
        EXPECT_TRUE(pty_written());
        EXPECT_TRUE(prefs_written());
        EXPECT_EQ(N(rows[i].ram_after), N(g_world.game.ram_order));
        EXPECT_EQ(N(rows[i].enemy_after), N(g_world.game.enemy_intent));
        EXPECT_EQ(N(0), N(box_n));
    }
}

// DM-11: (3, 3); SAVE AND QUIT, the requester quit: the menu stays (F2: 2); no quit, nothing
// written (the dialog wrote nothing, SAVE AND QUIT writes only on its 1), (3, 3).
UTEST(diskmenu, DM_11_save_and_quit_cancelled)
{
    RUN_CASE("dm11");
    g_world.game.ram_order = 3;
    g_world.game.enemy_intent = 3;
    key(PH_M, 1, K_N);
    key(PH_R, 1, K_Q);
    key(PH_M, 14, K_F2);
    EXPECT_EQ(N(2), N(run_menu()));
    RUN_END();
    EXPECT_TRUE(ph_open[PH_R]);
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_TRUE(nothing_written());
    EXPECT_EQ(N(3), N(g_world.game.ram_order));
    EXPECT_EQ(N(3), N(g_world.game.enemy_intent));
}

// DM-12: (3, 3); SAVE AND QUIT, FILE A;B, OK, Enter at the box: the box once, the menu stays (F2:
// 2); no quit; DEFAULT.PTY S1.PTY (the dialog's), no PREFS.DAT, R0, no new file, (3, 3) (GD-1.0.1
// PD-25, AC-28, Q-26).
UTEST(diskmenu, DM_12_save_and_quit_failed)
{
    RUN_CASE("dm12");
    g_world.game.ram_order = 3;
    g_world.game.enemy_intent = 3;
    key(PH_M, 1, K_N);
    int s = file_set("A;B");
    key(PH_R, s, K_O);
    key(PH_R, s + 2, K_ENTER);
    key(PH_M, 14, K_F2);
    EXPECT_EQ(N(2), N(run_menu()));
    RUN_END();
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    EXPECT_TRUE(pty_written());
    EXPECT_TRUE(absent(fx.current, "PREFS.DAT"));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_EQ(N(3), N(g_world.game.ram_order));
    EXPECT_EQ(N(3), N(g_world.game.enemy_intent));
}

// DM-13: a panel button (group 99) ends the menu and is returned: F2 2, F1 1; nothing written.
UTEST(diskmenu, DM_13_panel_button)
{
    static const struct {
        uint8_t scan;
        int16_t want;
    } rows[2] = {{K_F2, 2}, {K_F1, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "dm13_%zu", i);
        RUN_CASE(leaf);
        key(PH_M, 1, rows[i].scan);
        EXPECT_EQ(N(rows[i].want), N(run_menu()));
        RUN_END();
        EXPECT_TRUE(nothing_written());
        EXPECT_EQ(N(0), N(g_sf3.start_mode));
        EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
    }
}

// DM-14's control: group 100, of id and hotkey, appended after DISK at the M open (space.menus'
// chain_append), freed with DISK's chain.
static int16_t append_id, append_key;

static void chain_append(void)
{
    GADGET *last = g_panel_last_button->next;
    while (last->next != NULL) {
        last = last->next;
    }
    GADGET *g = gui_control_alloc(1);
    if (g == NULL) {
        exit(98);
    }
    GUI_BUTTON *rec = g->data;
    g->id = append_id;
    g->type = 1;
    g->x = 20;
    g->y = 20;
    g->w = 6;
    g->h = 5;
    g->flags = 0x80;
    g->state = 1;
    rec->group = 100;
    rec->hotkey = append_key;
    last->next = g;
}

// DM-14: a group-100 id outside DISK's five (25: offset 5; 19: offset FFFFh) does nothing: the menu
// stays (F2: 2), no start, no quit, no requester, no box, nothing written, the control freed.
UTEST(diskmenu, DM_14_foreign_id)
{
    static const struct {
        int16_t id, hotkey;
        uint8_t scan;
    } rows[2] = {{25, 'Z', K_Z}, {19, 'Y', K_Y}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "dm14_%zu", i);
        RUN_CASE(leaf);
        append_id = rows[i].id;
        append_key = rows[i].hotkey;
        call_at(PH_M, 0, chain_append);
        key(PH_M, 1, rows[i].scan);
        key(PH_M, 3, K_F2);
        EXPECT_EQ(N(2), N(run_menu()));
        RUN_END();
        EXPECT_EQ(N(0), N(g_sf3.start_mode));
        EXPECT_EQ(N(0), N(g_sf3.quit_to_dos));
        EXPECT_FALSE(ph_open[PH_R]);
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_TRUE(nothing_written());
    }
}

// DM-15: space.menus SR-9's animated control (test_mda.c's F-A, flags C0h, group 63h, id 7Eh,
// frame 0) first in g_screen_buttons; its frame read at M 2, then ESC: with button_anims 1 it has
// advanced in the menu's passes, with 0 it is still 0 (the panel's redraw on leaving draws it, so
// the frame after the call is not the loop's).
static const uint8_t dm15_fa[46] = {
    'T',  'W',  'D',  'L',  3,    0,    2,    0,    4,    0,    5,    0,    0x1C, 0,    0,    0,
    0x21, 0,    0,    0,    0x27, 0,    0,    0,    0x28, 0,    0,    0,    0x01, 0x02, 0x03, 0xC3,
    0x07, 0x03, 0x00, 0x00, 0x01, 0x11, 0xFF, 0xFF, 0x02, 0x01, 0x01, 0x01, 0x44, 0xFF};
static uint8_t dm15_data[sizeof dm15_fa];
static MDA_ANIM dm15_anim;
static GADGET dm15_ctl;
static GUI_BUTTON dm15_rec;
static int16_t dm15_frame_m2;

static void dm15_read_m2(void) { dm15_frame_m2 = dm15_anim.frame; }

UTEST(diskmenu, DM_15_anims)
{
    for (int anims = 1; anims >= 0; anims--) {
        RUN_CASE(anims != 0 ? "dm15a" : "dm15b");
        g_prefs.button_anims = (uint8_t)anims;
        memcpy(dm15_data, dm15_fa, sizeof dm15_data);
        memset(&dm15_anim, 0, sizeof dm15_anim);
        dm15_anim.data = dm15_data;
        dm15_anim.x = 0xC0;
        dm15_anim.y = 0x40;
        memset(&dm15_ctl, 0, sizeof dm15_ctl);
        memset(&dm15_rec, 0, sizeof dm15_rec);
        dm15_ctl.id = 0x7E;
        dm15_ctl.type = 1;
        dm15_ctl.flags = 0xC0;
        dm15_ctl.data = &dm15_rec;
        dm15_rec.label = &dm15_anim;
        dm15_rec.group = 0x63;
        GADGET *screen = g_screen_buttons;
        dm15_ctl.next = screen;
        g_screen_buttons = &dm15_ctl;
        dm15_frame_m2 = -1;
        call_at(PH_M, 2, dm15_read_m2);
        key(PH_M, 2, K_ESC);
        int16_t r = run_menu();
        g_screen_buttons = screen;
        EXPECT_EQ(N(0), N(r));
        RUN_END();
        if (anims != 0) {
            EXPECT_GE(N(dm15_frame_m2), N(1));
        } else {
            EXPECT_EQ(N(0), N(dm15_frame_m2));
        }
    }
}

#ifdef SJPORT_TRACE

// Run 0's row of the function: its calls and rank (false when absent).
static bool trace_row(const char *text, const char *name, long *calls, long *rank)
{
    char head[96];
    snprintf(head, sizeof head, "0\tSF3\t%s\t", name);
    for (const char *at = strstr(text, head); at != NULL; at = strstr(at + 1, head)) {
        if (at == text || at[-1] == '\n') {
            return sscanf(at + strlen(head), "%ld\t%ld", calls, rank) == 2;
        }
    }
    return false;
}

// TRC-1: DM-5's save: the six functions ranked in their order of first call, each with its count.
UTEST(diskmenu, TRC_1_functions)
{
    RUN_CASE("trc1");
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    key(PH_M, 1, K_S);
    int s = file_set("S9");
    key(PH_R, s, K_O);
    EXPECT_EQ(N(0), N(run_menu()));
    EXPECT_EQ(N(0), N(guards_fired)); // [DR-1.0.1 #192] review cycle 1
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[] = {"disk_menu",   "save_game_dialog", "filereq_run",
                                        "party_write", "save_game",        "prefs_save"};
    static const long calls_want[] = {1, 1, 1, 2, 1, 1};
    long prev = 0;
    for (size_t i = 0; i < COUNT(order); i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_EQ(N(calls_want[i]), N(calls));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
    }
    host_free(text);
}

#endif

#endif

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef SPACE_DISKMENU_EXITS

// Each case ends the process: CTest checks its exit code and its stderr (tests/CMakeLists.txt).
// 99 means the exit did not come; 98 a broken fixture.

// X-1 (sandbox): the panel, then no panel: GD-1.0.1 RL-4's FATAL_PORT before the write through it.
// [maintenance #389]
UTEST(diskmenu_exit, X_1_no_panel)
{
    (void)utest_result;
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!run_engine("x1", game_dir()) || !panel_bare()) {
        exit(98);
    }
    g_panel_last_button = NULL;
    fprintf(stderr, "X-1 ok\n");
    (void)disk_menu();
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-2: an empty installation, the places set: DISK.BTN missing is C2's FATAL_FILE inside btn_load,
// before error_exit(296h) could be reached.
UTEST(diskmenu_exit, X_2_no_disk_btn)
{
    (void)utest_result;
    if (!run_engine("x2", NULL)) {
        exit(98);
    }
    fprintf(stderr, "X-2 ok\n");
    (void)disk_menu();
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
        fprintf(stderr, "test_space_diskmenu: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
