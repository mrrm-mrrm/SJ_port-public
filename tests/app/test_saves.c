// [DR-1.0.1 #194] app.saves (TA-1.0.1.7 §8's row, §4.2, §4.4, §4.6, §4.8, §6 C2, C4, C6; GD-1.0.1
// AC-3, AC-14, AC-23, AC-31, AC-32, RL-19, PD-9, PD-60, PD-66, PD-70; coding plan CP_194 §4): the
// first start, PLAY GAME's last save and the saves' names, over the code as #192 left it, all of it
// together on the sandbox: app's start-up and app_first_start, SF3's current game (game_new),
// apply_start_mode's modes 3 and 1, the real SAVE GAME and LOAD GAME dialogs and requester, and
// game/title's captain_create. The task ports no function and adds no fatal path.
//
// Every case needs SJPORT_GAME_DIR (the installation's buttons, images, current game and saves) and
// skips without it; the sandbox is asserted to hold DEFAULT.NAM, S1.GSF and DEFAULT.PTY first, so
// their absence from a save folder means something. A process start is app_startup with a test
// environment (D-2): the data folder SCRATCH/<case>/data, find_gog giving SJPORT_GAME_DIR, no
// folder dialog (a failed check is CANCELLED, which every case asserts against), messages logged;
// on a fresh data folder it is the first start, on the same one again a later start. An SF3 entry
// (D-3) is what app_dispatch and sf3_main do before the first apply_start_mode, less the frame and
// the tick handler: every module's reset, the places (set again for an entry in the same process),
// lib_init(3), the identity fonts, a 320 x 200 target with an erase buffer filled with a pattern,
// g_save_buffer a static 24,000-byte block, the seed fixed, game_new, sysmenu_load and crafted
// strip images; W_new, P_new and CRW_new are taken then. PLAY GAME is start mode 3 and the DISK
// menu's LOAD mode 1, each followed by start_mode 0 as game_loop does. An SJ entry (D-4) runs
// captain_create with title.captain SBX-1's keys (E F 1 H M, Ctrl+X, "tracer", Enter).
//
// Input goes through the programs' own loops (D-5): an observer of virtual time plays timed acts
// (a key's make and break, a set of the active field's text, a probe of the active field), R acts
// at 100-ms steps from the requester's first open in the call (its first sight of
// kbd_set_passthrough(-1) == 7, which only the requester sets; every rise to 7 is counted as an
// open), C acts at 200-ms steps from virtual time right before the call. Guard keys after every
// call's own acts (R 30, 32, 34: Enter, Q, Enter; C 60: ESC) turn an unexpected modal into a failed
// case, never a hang. No tick handler is installed. Each EV_MESSAGE_BOX is logged per call; no case
// expects one. [maintenance #389]
//
// Before the k-th save of a case its markers are set (D-6): travel_days 101, 202, 303 and the
// captain's name ALPHA, BRAVO, CHARLIE; W_k, P_k and CRW_k are taken right before the dialog. A
// load of k is the World's .GSF image that of W_k with apply_start_mode's writes (the four cleared
// fields, helm_idle's helm_frame = frame_count), the owners W_k's, the party image P_k's and the
// current game's DEFAULT.CRW CRW_k (D-7); "the current game" is the same against W_new, P_new and
// CRW_new. The player's own file work (folders, a removed or unreadable save) is done through host
// (D-9). Every expected value is a snapshot the test took, the sandbox's own bytes or the test's
// literal; nothing expected is computed by src/. main refuses to run without SDL's dummy video
// driver, as the other suites do.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/startup.h"
#include "engine/anim/anim.h"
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
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
#include "game/title/title.h"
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
#define R_STEP(k) ((uint64_t)(k) * 100ULL * MS)
#define C_STEP(k) ((uint64_t)(k) * 200ULL * MS)
#define LETTER_NS (20ULL * MS)

// The folders PL-4 saves into: 56 characters, so that a FILE of two characters makes a record of
// 59 and one of three a record of 60 (GD-1.0.1 PD-66).
#define DEEP "C:\\SPELLJAM\\DIR00001\\DIR00002\\DIR00003\\DIR00004\\DIR00005"
_Static_assert(sizeof DEEP - 1 == 56, "PL-4's PATH holds 56 characters");

enum {
    W = 320,
    H = 200,
    SAVE_BYTES = 24000,
    SEED = 12345,
    // The requester's listing: 150 rows at most; its FILE field's id.
    ROWS_MAX = 150,
    ID_FILE = 0x3EC,
    // Set-1 make codes of the keys the cases press.
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_CTRL = 0x1D,
    K_X = 0x2D,
    K_P = 0x19,
    K_F = 0x21,
    K_Q = 0x10,
    K_O = 0x18,
    // The guard keys' steps, after every call's own acts.
    R_GUARD = 30,
    C_GUARD = 60
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the fixture

typedef struct Fixture {
    char root[PATH_LEN];
    char data[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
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

static bool is_file(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    if (host_path_kind(path, NULL) != HOST_PATH_FILE) {
        fprintf(stderr, "%s: no file\n", path);
        return false;
    }
    return true;
}

// dir/rel equal to want's n bytes (n > 0); the first difference on stderr.
static bool file_is(const char *dir, const char *rel, const uint8_t *want, size_t n)
{
    if (want == NULL || n == 0) {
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

// D-9: the player's folders, made in the save folder.
static bool make_dir(const char *rel)
{
    char path[PATH_LEN];
    join(path, fx.save, rel);
    return host_make_dirs(path);
}

// D-9: a save removed by the player.
static bool remove_file(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_remove(path);
}

// D-9: a save made unreadable, its last byte (the CRC's) flipped.
static bool flip_last(const char *dir, const char *rel)
{
    size_t n = 0;
    uint8_t *b = load(dir, rel, &n);
    if (b == NULL || n == 0) {
        host_free(b);
        return false;
    }
    b[n - 1] ^= 0x01u;
    char path[PATH_LEN];
    join(path, dir, rel);
    bool ok = host_save_file(path, b, n);
    host_free(b);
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

// dir a folder holding exactly want's n entries (letter case ignored); n 0: an empty folder.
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

static bool folder_empty(const char *dir) { return folder_holds(dir, NULL, 0); }

// ------------------------------------------------------------------------- DEFAULT.NAM

// GD-1.0.1 PD-13: name's bytes (at most 60), then zeros to 60.
static void nam_bytes(uint8_t out[PERSIST_NAM_SIZE], const char *name)
{
    size_t n = strlen(name);
    memset(out, 0, PERSIST_NAM_SIZE);
    memcpy(out, name, n < PERSIST_NAM_SIZE ? n : PERSIST_NAM_SIZE);
}

static bool nam_is(const char *name)
{
    uint8_t want[PERSIST_NAM_SIZE];
    nam_bytes(want, name);
    return file_is(fx.save, "DEFAULT.NAM", want, sizeof want);
}

// ------------------------------------------------------------------------- start-up's env

enum { MSG_MAX = 4, MSG_TEXT = 512 };
static char msg_text[MSG_MAX][MSG_TEXT];
static int msg_n;

// D-2: SJPORT_GAME_DIR is the folder the lookup finds.
static bool fake_find_gog(char *out, size_t size)
{
    snprintf(out, size, "%s", game_dir());
    return true;
}

static void fake_message(const char *text)
{
    if (msg_n < MSG_MAX) {
        snprintf(msg_text[msg_n], MSG_TEXT, "%s", text);
    }
    msg_n++;
    fprintf(stderr, "message: %s\n", text);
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
        fprintf(stderr, "box: %s\n", ev->text);
    }
}

// ----------------------------------------------------------------------------- timed acts

typedef enum { A_KEY, A_SET, A_PROBE } ActKind;

typedef struct Act {
    uint64_t at;
    const char *text;
    ActKind kind;
    HostInput in;
    bool r_phase; /* from the requester's first open, else from the call */
    bool done;
} Act;

static Act acts[96];
static int acts_n;
static bool opened, last_pt7;
static int opens;
static uint64_t open_at, call_at;

// What the probe saw: the active field's id and text.
typedef struct Probe {
    bool seen;
    int16_t id;
    char text[32];
} Probe;

static Probe probe;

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

static void field_probe(void)
{
    probe.seen = true;
    if (g_gui_active == NULL || g_gui_active->type != 3) {
        probe.id = -1;
        probe.text[0] = '\0';
        return;
    }
    const GUI_INPUT *rec = g_gui_active->data;
    probe.id = g_gui_active->id;
    snprintf(probe.text, sizeof probe.text, "%s", rec->buf);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    bool pt7 = kbd_set_passthrough(-1) == 7;
    if (pt7 && !last_pt7) {
        opens++;
        if (!opened) {
            opened = true;
            open_at = now;
        }
    }
    last_pt7 = pt7;
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || (a->r_phase && !opened)) {
            continue;
        }
        uint64_t base = a->r_phase ? open_at : call_at;
        if (now < base + a->at) {
            continue;
        }
        if (a->kind == A_KEY) {
            a->done = host_push_input(&a->in);
        } else if (a->kind == A_SET) {
            field_set(a->text);
            a->done = true;
        } else {
            field_probe();
            a->done = true;
        }
    }
}

static Act *act_new(uint64_t at, bool r_phase, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = at;
    a->r_phase = r_phase;
    a->kind = kind;
    return a;
}

static void push(uint64_t at, bool r_phase, HostInput in) { act_new(at, r_phase, A_KEY)->in = in; }

// A key's make and break.
static void key_at(uint64_t at, bool r_phase, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    push(at, r_phase, make);
    push(at, r_phase, brk);
}

static void rkey(int step, uint8_t scan) { key_at(R_STEP(step), true, scan); }
static void rset(int step, const char *text) { act_new(R_STEP(step), true, A_SET)->text = text; }
static void rprobe(int step) { (void)act_new(R_STEP(step), true, A_PROBE); }

// The scan code of a letter or digit (set 1; title.captain's).
static uint8_t scan_of(char c)
{
    static const char *const rows[3] = {"qwertyuiop", "asdfghjkl", "zxcvbnm"};
    static const uint8_t first[3] = {0x10, 0x1E, 0x2C};
    if (c >= '1' && c <= '9') {
        return (uint8_t)(0x02 + (c - '1'));
    }
    if (c >= 'A' && c <= 'Z') {
        c = (char)(c - 'A' + 'a');
    }
    for (int r = 0; r < 3; r++) {
        const char *p = strchr(rows[r], c);
        if (p != NULL && c != '\0') {
            return (uint8_t)(first[r] + (p - rows[r]));
        }
    }
    exit(98);
}

// Ctrl+X at t from the call (title.captain's).
static void ctrl_x(uint64_t t)
{
    HostInput make = {HOST_KEY, K_CTRL, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, K_CTRL, false, false, 0, 0, 0, 0};
    push(t, false, make);
    key_at(t, false, K_X);
    push(t, false, brk);
}

// The guard keys, then the call's start: the opens, the probe and the box log cleared, its time.
static void call_begin(void)
{
    rkey(R_GUARD, K_ENTER);
    rkey(R_GUARD + 2, K_Q);
    rkey(R_GUARD + 4, K_ENTER);
    key_at(C_STEP(C_GUARD), false, K_ESC);
    opened = false;
    last_pt7 = false;
    opens = 0;
    box_n = 0;
    memset(&probe, 0, sizeof probe);
    call_at = host_time_ns();
}

// The acts dropped after a call, the input drained.
static void call_end(void)
{
    acts_n = 0;
    opened = false;
    HostInput drop;
    while (host_next_input(&drop)) {
    }
}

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

// Every font the identity font.
static void fonts_identity(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
}

static uint8_t save_block[SAVE_BYTES];

static uint8_t spat(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

// A 320 x 200 target, current, filled with the pattern; with an erase buffer for SF3's.
static bool target_make(bool erase)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *b = erase ? drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin)
                       : drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (b == NULL) {
        return false;
    }
    drawbuf_select(b);
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            b->bits[y * W + x] = spat(x, y);
        }
    }
    for (int i = 0; i < b->n_update; i++) {
        b->update[i].flag = 0;
    }
    return true;
}

// space.start's crafted raw images of the frame strip (2 x 1 to 6 x 1 in 27h-2Bh).
enum { RAW_STRIP = 9 + 6 };
static uint8_t raw_strip[5][RAW_STRIP];

static void strip_images_set(void)
{
    for (int i = 0; i < 5; i++) {
        uint8_t *img = raw_strip[i];
        memset(img, 0, RAW_STRIP);
        img[4] = (uint8_t)(2 + i);
        img[6] = 1;
        memset(img + 9, 0x27 + i, (size_t)(2 + i));
        g_sf3.view_frame_images[i] = img;
    }
}

// ------------------------------------------------------------------------------ the starts

// Every module at its program image (app_start's order), virtual time at 0 with the observer, the
// boxes' log subscribed, no act. [maintenance #389]
static bool run_start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    call_end();
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(NULL);
    draw_reset();
    draw_test_fail_alloc(0);
    util_reset();
    files_reset();
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    title_reset();
    space_reset();
    persist_test_fail_at(0, 0);
    events_subscribe(on_event, NULL);
    return true;
}

// D-2: a process start, app_startup with the test's environment, from no places.
static AppStartupResult proc_start(void)
{
    if (!run_start()) {
        return APP_STARTUP_FAILED;
    }
    files_set_places(NULL);
    msg_n = 0;
    AppStartupEnv env = {fx.data, fake_find_gog, NULL, fake_message};
    return app_startup(&env);
}

// The places set again to the same folders, for an entry in the same process.
static void places_again(void)
{
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
}

// ------------------------------------------------------------------- the snapshots (D-6, D-7)

typedef struct Mark {
    World w;
    PARTY p;
    uint8_t *crw;
    size_t crw_n;
} Mark;

// mk_new: the SF3 entry's current game; mk[1]-mk[3]: the saves A, B, C.
static Mark mk_new, mk[4];

static void mark_take(Mark *m)
{
    memcpy(&m->w, &g_world, sizeof m->w);
    memcpy(&m->p, &g_party, sizeof m->p);
    host_free(m->crw);
    m->crw = load(fx.current, "DEFAULT.CRW", &m->crw_n);
}

static const char *const CAPTAINS[4] = {"", "ALPHA", "BRAVO", "CHARLIE"};

// The k-th save's markers set, then W_k, P_k and CRW_k taken.
static void marker(int k)
{
    g_world.game.travel_days = (int16_t)(101 * k);
    snprintf(g_party.crew[0].name, sizeof g_party.crew[0].name, "%s", CAPTAINS[k]);
    mark_take(&mk[k]);
}

static uint8_t img_got[WORLD_GSF_SIZE], img_want[WORLD_GSF_SIZE];
static uint8_t pty_got[PARTY_SIZE], pty_want[PARTY_SIZE];
static World w_prime;

// The state of m as apply_start_mode leaves it (D-7): the World's .GSF image W' (the four cleared
// fields 0, helm_idle's helm_frame = frame_count), the owners, the party image and DEFAULT.CRW.
static bool state_is(const Mark *m, const char *what)
{
    memcpy(&w_prime, &m->w, sizeof w_prime);
    w_prime.dgroup.dust_shift = 0;
    w_prime.dgroup.turn_input = 0;
    w_prime.dgroup.speed_input = 0;
    w_prime.dgroup.gui_event_pending = 0;
    w_prime.game.helm_frame = w_prime.dgroup.frame_count;
    world_gsf_write(&w_prime, img_want);
    world_gsf_write(&g_world, img_got);
    bool ok = true;
    for (size_t i = 0; i < WORLD_GSF_SIZE && ok; i++) {
        if (img_got[i] != img_want[i]) {
            fprintf(stderr, "%s: the World's .GSF byte %zu is %02X, expected %02X\n", what, i,
                    img_got[i], img_want[i]);
            ok = false;
        }
    }
    if (memcmp(&g_world.owners, &m->w.owners, sizeof m->w.owners) != 0) {
        fprintf(stderr, "%s: the owners differ\n", what);
        ok = false;
    }
    world_party_write(&m->p, pty_want);
    world_party_write(&g_party, pty_got);
    if (memcmp(pty_got, pty_want, PARTY_SIZE) != 0) {
        fprintf(stderr, "%s: the party differs\n", what);
        ok = false;
    }
    if (!file_is(fx.current, "DEFAULT.CRW", m->crw, m->crw_n)) {
        fprintf(stderr, "%s: DEFAULT.CRW differs\n", what);
        ok = false;
    }
    return ok;
}

static bool loaded(int k) { return state_is(&mk[k], CAPTAINS[k]); }
static bool current_game(void) { return state_is(&mk_new, "the current game"); }

// A party's image (the codec's), for the files that hold one.
static void party_image(const PARTY *p, uint8_t out[PARTY_SIZE]) { world_party_write(p, out); }

// ------------------------------------------------------------------------------ the entries

// D-3: an SF3 entry up to the first apply_start_mode; W_new, P_new and CRW_new taken.
static bool sf3_entry(bool same_process)
{
    if (!run_start()) {
        return false;
    }
    if (same_process) {
        places_again();
    }
    lib_init(3);
    shutdown_init();
    fonts_identity();
    if (!target_make(true)) {
        return false;
    }
    memset(save_block, 0xEE, sizeof save_block);
    g_save_buffer = save_block;
    g_rand.seed = SEED;
    game_new();
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.nspace_buttons == NULL ||
        g_panel_last_button->next != g_sf3.nspace_buttons) {
        fprintf(stderr, "sysmenu_load left no travel chain\n");
        return false;
    }
    strip_images_set();
    mark_take(&mk_new);
    return mk_new.crw != NULL && mk_new.crw_n > 0;
}

// apply_start_mode at mode as game_loop calls it, start_mode 0 after; the case's acts played.
static void mode_run(int16_t mode)
{
    call_begin();
    g_sf3.start_mode = mode;
    apply_start_mode();
    g_sf3.start_mode = 0;
    call_end();
}

// D-10: the real SAVE GAME dialog, FILE name typed (after PATH folder when not NULL), OK.
static int16_t save_in(const char *folder, const char *name)
{
    int s = 1;
    if (folder != NULL) {
        rkey(1, K_P);
        rset(2, folder);
        rkey(3, K_ENTER);
        s = 4;
    }
    rkey(s, K_F);
    rset(s + 1, name);
    rkey(s + 2, K_ENTER);
    rkey(s + 3, K_O);
    call_begin();
    int16_t r = save_game_dialog();
    call_end();
    return r;
}

// D-7 "saved": 1, the requester opened once, no box, DEFAULT.NAM the literal record.
static bool saved(int16_t r, const char *record)
{
    bool ok = r == 1 && opens == 1 && box_n == 0;
    if (!ok) {
        fprintf(stderr, "save as %s: %d, requester x%d, %d boxes\n", record, r, opens, box_n);
    }
    return nam_is(record) && ok;
}

// D-10: LOAD's requester, FILE name typed, OK (after a probe of FILE when probe_first).
static void load_named(const char *name, bool probe_first)
{
    int s = 1;
    rkey(s++, K_F);
    if (probe_first) {
        rprobe(s++);
    }
    rset(s++, name);
    rkey(s++, K_ENTER);
    rkey(s, K_O);
    mode_run(1);
}

// D-4: an SJ entry, CREATE CAPTAIN with title.captain SBX-1's keys (STD, "tracer"); its result.
static int16_t sj_captain(void)
{
    if (!run_start()) {
        return -1;
    }
    tick_set_pause_box(gui_pause_box);
    places_again();
    fonts_identity();
    if (!target_make(false)) {
        return -1;
    }
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    g_mouse_x = 300;
    g_mouse_y = 190;
    static const char screens[] = "ef1hm";
    int step = 0;
    for (const char *p = screens; *p != '\0'; p++) {
        key_at(C_STEP(++step), false, scan_of(*p));
    }
    uint64_t t = C_STEP(++step);
    ctrl_x(t);
    for (const char *p = "tracer"; *p != '\0'; p++) {
        t += LETTER_NS;
        key_at(t, false, scan_of(*p));
    }
    key_at(t + C_STEP(1), false, K_ENTER);
    g_rand.seed = SEED;
    call_begin();
    int16_t r = captain_create();
    call_end();
    return r;
}

// ------------------------------------------------------------------- the requester's listing

typedef struct Rows {
    int16_t n;
    char name[8][16];
    uint8_t kind[8];
} Rows;

static char *row_names[ROWS_MAX];
static uint8_t row_kinds[ROWS_MAX];

// D-8: filereq_list_dir("") on the save folder, its first eight rows kept, every row freed.
static void list_save(Rows *out)
{
    memset(out, 0, sizeof *out);
    char path[FILEREQ_PATH_SIZE] = "";
    out->n = filereq_list_dir(path, row_names, row_kinds, "*.gsf");
    for (int16_t i = 0; i < out->n; i++) {
        if (i < 8 && row_names[i] != NULL) {
            snprintf(out->name[i], sizeof out->name[i], "%s", row_names[i]);
            out->kind[i] = row_kinds[i];
        }
        mem_free(row_names[i], NULL);
    }
}

// --------------------------------------------------------------------------------- a case

// A case from nothing: its folders gone. [maintenance #389]
static bool case_begin(const char *leaf)
{
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    join(fx.data, fx.root, "data");
    join(fx.save, fx.data, "save");
    join(fx.current, fx.data, "current");
    return host_remove_tree(fx.root);
}

// The sandbox holds what the cases rely on the save folder's not holding.
static bool sandbox_holds(void)
{
    static const char *const names[] = {"DEFAULT.NAM", "S1.GSF", "DEFAULT.PTY"};
    bool ok = true;
    for (size_t i = 0; i < COUNT(names); i++) {
        ok = is_file(game_dir(), names[i]) && ok;
    }
    return ok;
}

#define RUN_CASE(leaf)                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(sandbox_holds());                                                              \
        ASSERT_TRUE(case_begin(leaf));                                                             \
    } while (0)

// The captain's name in the sandbox's DEFAULT.PTY.
static bool sandbox_captain(char *out, size_t size)
{
    size_t n = 0;
    uint8_t *b = load(game_dir(), "DEFAULT.PTY", &n);
    if (b == NULL || n != PARTY_SIZE) {
        host_free(b);
        return false;
    }
    static PARTY p;
    world_party_read(b, &p);
    host_free(b);
    snprintf(out, size, "%s", p.crew[0].name);
    return out[0] != '\0';
}

// The captain's name in the current game's DEFAULT.PTY.
static bool current_captain_is(const char *want)
{
    size_t n = 0;
    uint8_t *b = load(fx.current, "DEFAULT.PTY", &n);
    if (b == NULL || n != PARTY_SIZE) {
        host_free(b);
        fprintf(stderr, "DEFAULT.PTY: missing or %zu bytes\n", n);
        return false;
    }
    static PARTY p;
    world_party_read(b, &p);
    host_free(b);
    bool ok = strcmp(p.crew[0].name, want) == 0;
    if (!ok) {
        fprintf(stderr, "DEFAULT.PTY's captain is %s, expected %s\n", p.crew[0].name, want);
    }
    return ok;
}

// ------------------------------------------------------------------- FS: the first start

// FS-1 (GD-1.0.1 AC-3, RL-19): a first start takes no save and no record; PLAY GAME goes on with
// the current game, its captain the sandbox's; the requester lists no save and shows NEW.
UTEST(saves, FS_1_first_start)
{
    RUN_CASE("fs1");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    EXPECT_EQ(N(0), N(msg_n));
    EXPECT_TRUE(folder_empty(fx.save));
    EXPECT_TRUE(is_file(fx.current, "DEFAULT.PTY"));
    ASSERT_TRUE(sf3_entry(false));
    char want[32];
    ASSERT_TRUE(sandbox_captain(want, sizeof want));
    EXPECT_STREQ(want, g_party.crew[0].name);

    mode_run(3);
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(current_game());
    EXPECT_TRUE(folder_empty(fx.save));

    rkey(1, K_F);
    rprobe(2);
    rkey(3, K_ENTER);
    rkey(4, K_Q);
    mode_run(1);
    EXPECT_EQ(N(1), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    ASSERT_TRUE(probe.seen);
    EXPECT_EQ(N(ID_FILE), N(probe.id));
    EXPECT_STREQ("NEW", probe.text);
    EXPECT_TRUE(current_game());

    Rows rows;
    list_save(&rows);
    ASSERT_EQ(N(1), N(rows.n));
    EXPECT_STREQ("..PARENT", rows.name[0]);
    EXPECT_EQ(N(0), N(rows.kind[0]));
}

// FS-2 (GD-1.0.1 AC-3's second clause): a first start that cannot make its save folder (a file in
// its place) shows the message and fails with nothing left; the next start is again a first start.
UTEST(saves, FS_2_create_fails)
{
    RUN_CASE("fs2");
    ASSERT_TRUE(host_make_dirs(fx.data));
    ASSERT_TRUE(host_save_file(fx.save, "x", 1));
    EXPECT_EQ(N(APP_STARTUP_FAILED), N(proc_start()));
    ASSERT_EQ(N(1), N(msg_n));
    static const char head[] = "Spelljammer cannot create ";
    static const char tail[] = "save.\nThe next start tries again.";
    const char *text = msg_text[0];
    size_t len = strlen(text);
    EXPECT_EQ(0, strncmp(text, head, sizeof head - 1));
    EXPECT_TRUE(strstr(text, fx.data) != NULL);
    EXPECT_TRUE(len >= sizeof tail - 1 && strcmp(text + len - (sizeof tail - 1), tail) == 0);
    EXPECT_TRUE(absent(fx.data, "current"));
    EXPECT_TRUE(absent(fx.data, "save.new"));
    EXPECT_TRUE(absent(fx.data, "current.new"));
    EXPECT_EQ(N(HOST_PATH_FILE), N(host_path_kind(fx.save, NULL)));

    ASSERT_TRUE(host_remove(fx.save));
    EXPECT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    EXPECT_EQ(N(0), N(msg_n));
    EXPECT_TRUE(folder_empty(fx.save));
    EXPECT_TRUE(is_file(fx.current, "DEFAULT.PTY"));
}

// ------------------------------------------------------------------- PL: PLAY GAME's last save

// PL-1 (GD-1.0.1 AC-14, PD-9): S9 into SUB (the decoy), then S9 at the root; after a restart, a
// later start, PLAY GAME loads the root's save with no prompt.
UTEST(saves, PL_1_root_after_restart)
{
    RUN_CASE("pl1");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    ASSERT_TRUE(make_dir("SUB"));
    marker(1);
    EXPECT_TRUE(saved(save_in("C:\\SPELLJAM\\SUB", "S9"), "C:\\SPELLJAM\\SUB\\S9"));
    marker(2);
    EXPECT_TRUE(saved(save_in(NULL, "S9"), "C:\\SPELLJAM\\S9"));
    static const char *const names[] = {"S9_save.sav", "DEFAULT.NAM", "SUB"};
    static const char *const sub_names[] = {"S9_save.sav"};
    char sub[PATH_LEN];
    join(sub, fx.save, "SUB");
    EXPECT_TRUE(folder_holds(fx.save, names, COUNT(names)));
    EXPECT_TRUE(folder_holds(sub, sub_names, COUNT(sub_names)));

    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    EXPECT_EQ(N(0), N(msg_n));
    EXPECT_TRUE(folder_holds(fx.save, names, COUNT(names)));
    EXPECT_TRUE(folder_holds(sub, sub_names, COUNT(sub_names)));
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\S9"));
    ASSERT_TRUE(sf3_entry(false));
    mode_run(3);
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(loaded(2));
}

// PL-2 (GD-1.0.1 AC-14, PD-9): S9 at the root (the decoy), then S9 into SUB; in the same session
// PLAY GAME loads SUB's save with no prompt.
UTEST(saves, PL_2_folder_same_session)
{
    RUN_CASE("pl2");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    ASSERT_TRUE(make_dir("SUB"));
    marker(1);
    EXPECT_TRUE(saved(save_in(NULL, "S9"), "C:\\SPELLJAM\\S9"));
    marker(2);
    EXPECT_TRUE(saved(save_in("C:\\SPELLJAM\\SUB", "S9"), "C:\\SPELLJAM\\SUB\\S9"));
    ASSERT_TRUE(sf3_entry(true));
    mode_run(3);
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\SUB\\S9"));
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(loaded(2));
}

// PL-3 (GD-1.0.1 AC-14): the named save (a) removed and (b) unreadable: the requester, which
// cancelled leaves the current game; the record kept.
UTEST(saves, PL_3_missing_and_unreadable)
{
    RUN_CASE("pl3");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    marker(1);
    EXPECT_TRUE(saved(save_in(NULL, "S9"), "C:\\SPELLJAM\\S9"));
    // (a)
    ASSERT_TRUE(remove_file(fx.save, "S9_save.sav"));
    ASSERT_TRUE(sf3_entry(true));
    rkey(1, K_Q);
    mode_run(3);
    EXPECT_EQ(N(1), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(current_game());
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\S9"));
    // (b)
    marker(1);
    EXPECT_TRUE(saved(save_in(NULL, "S9"), "C:\\SPELLJAM\\S9"));
    ASSERT_TRUE(flip_last(fx.save, "S9_save.sav"));
    ASSERT_TRUE(sf3_entry(true));
    rkey(1, K_Q);
    mode_run(3);
    EXPECT_EQ(N(1), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(current_game());
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\S9"));
}

// PL-4's run (b): what GD-1.0.1 AC-31 compares between the two runs.
typedef struct Pd66Run {
    uint8_t gsf[WORLD_GSF_SIZE];
    uint8_t pty[PARTY_SIZE];
    uint8_t nam[PERSIST_NAM_SIZE];
    int opens;
    int boxes;
} Pd66Run;

static Pd66Run pd66[2];

static bool deep_dirs(void) { return make_dir("DIR00001/DIR00002/DIR00003/DIR00004/DIR00005"); }

// PL-4 (GD-1.0.1 PD-66, AC-31): (a) a record of 59 characters (its NUL at byte 59) loads with no
// prompt; (b) one of 60 (no NUL) names nothing: the requester, cancelled to the current game, twice
// alike from fresh data folders.
UTEST(saves, PL_4_record_length)
{
    RUN_CASE("pl4a");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    ASSERT_TRUE(deep_dirs());
    marker(1);
    EXPECT_TRUE(saved(save_in(DEEP, "S9"), DEEP "\\S9"));
    size_t n = 0;
    uint8_t *rec = load(fx.save, "DEFAULT.NAM", &n);
    ASSERT_TRUE(rec != NULL);
    ASSERT_EQ(N(PERSIST_NAM_SIZE), N(n));
    EXPECT_NE(N(0), N(rec[58]));
    EXPECT_EQ(N(0), N(rec[59]));
    host_free(rec);
    ASSERT_TRUE(sf3_entry(true));
    mode_run(3);
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(loaded(1));

    for (int run = 0; run < 2; run++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "pd66_%d", run + 1);
        ASSERT_TRUE(case_begin(leaf));
        ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
        ASSERT_TRUE(sf3_entry(false));
        ASSERT_TRUE(deep_dirs());
        marker(1);
        EXPECT_TRUE(saved(save_in(DEEP, "S99"), DEEP "\\S99"));
        EXPECT_TRUE(is_file(fx.save, "DIR00001/DIR00002/DIR00003/DIR00004/DIR00005/S99_save.sav"));
        rec = load(fx.save, "DEFAULT.NAM", &n);
        ASSERT_TRUE(rec != NULL);
        ASSERT_EQ(N(PERSIST_NAM_SIZE), N(n));
        EXPECT_TRUE(memchr(rec, 0, n) == NULL);
        memcpy(pd66[run].nam, rec, PERSIST_NAM_SIZE);
        host_free(rec);
        ASSERT_TRUE(sf3_entry(true));
        rkey(1, K_Q);
        mode_run(3);
        EXPECT_EQ(N(1), N(opens));
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_TRUE(current_game());
        world_gsf_write(&g_world, pd66[run].gsf);
        world_party_write(&g_party, pd66[run].pty);
        pd66[run].opens = opens;
        pd66[run].boxes = box_n;
    }
    EXPECT_EQ(0, memcmp(pd66[0].gsf, pd66[1].gsf, WORLD_GSF_SIZE));
    EXPECT_EQ(0, memcmp(pd66[0].pty, pd66[1].pty, PARTY_SIZE));
    EXPECT_EQ(0, memcmp(pd66[0].nam, pd66[1].nam, PERSIST_NAM_SIZE));
    EXPECT_EQ(N(pd66[0].opens), N(pd66[1].opens));
    EXPECT_EQ(N(pd66[0].boxes), N(pd66[1].boxes));
}

// PL-5 (GD-1.0.1 PD-60, AC-32, AC-14): a save named DEFAULT keeps its file through a SAVE of
// another name and through CREATE CAPTAIN, and the current game's DEFAULT.PTY keeps its own; after
// CREATE CAPTAIN no record: PLAY GAME is the new captain's game, LOAD of DEFAULT still loads A.
UTEST(saves, PL_5_default_and_create_captain)
{
    RUN_CASE("pl5");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    marker(1);
    EXPECT_TRUE(saved(save_in(NULL, "DEFAULT"), "C:\\SPELLJAM\\DEFAULT"));
    static const char *const names_a[] = {"DEFAULT_save.sav", "DEFAULT.NAM"};
    EXPECT_TRUE(folder_holds(fx.save, names_a, COUNT(names_a)));
    static uint8_t pty_a[PARTY_SIZE], pty_b[PARTY_SIZE];
    party_image(&mk[1].p, pty_a);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", pty_a, PARTY_SIZE));
    EXPECT_TRUE(absent(fx.current, "DEFAULT.GSF"));
    EXPECT_TRUE(absent(fx.current, "DEFAULT.SFI"));
    size_t d_n = 0;
    uint8_t *d = load(fx.save, "DEFAULT_save.sav", &d_n);
    ASSERT_TRUE(d != NULL);
    ASSERT_NE(N(0), N(d_n));

    marker(2);
    EXPECT_TRUE(saved(save_in(NULL, "S9"), "C:\\SPELLJAM\\S9"));
    EXPECT_TRUE(file_is(fx.save, "DEFAULT_save.sav", d, d_n));
    party_image(&mk[2].p, pty_b);
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", pty_b, PARTY_SIZE));
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners owners;
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173] scratch, not read
    ASSERT_TRUE(persist_file_sections(d, (uint32_t)d_n, &sec, &owners, crew));
    ASSERT_EQ(N(PARTY_SIZE), N(sec.pty_size));
    EXPECT_EQ(0, memcmp(sec.pty, pty_a, PARTY_SIZE));
    EXPECT_NE(0, memcmp(pty_a, pty_b, PARTY_SIZE));
    size_t s_n = 0;
    uint8_t *s9 = load(fx.save, "S9_save.sav", &s_n);
    ASSERT_TRUE(s9 != NULL);
    ASSERT_NE(N(0), N(s_n));

    EXPECT_EQ(N(1), N(sj_captain()));
    EXPECT_TRUE(absent(fx.save, "DEFAULT.NAM"));
    EXPECT_TRUE(file_is(fx.save, "DEFAULT_save.sav", d, d_n));
    EXPECT_TRUE(file_is(fx.save, "S9_save.sav", s9, s_n));
    EXPECT_TRUE(current_captain_is("TRACER"));

    ASSERT_TRUE(sf3_entry(true));
    EXPECT_STREQ("TRACER", g_party.crew[0].name);
    mode_run(3);
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(current_game());
    // captain_create's DEFAULT.CRW is not A's, so the load below shows in it.
    EXPECT_FALSE(mk_new.crw_n == mk[1].crw_n && memcmp(mk_new.crw, mk[1].crw, mk_new.crw_n) == 0);
    load_named("DEFAULT", false);
    EXPECT_EQ(N(1), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(loaded(1));
    host_free(d);
    host_free(s9);
}

// PL-6 (GD-1.0.1 AC-23, PD-70): saves named P701, COM5 and CON are their files, listed as their
// names with .GSF in order; after a restart PLAY GAME loads the last (CON), and LOAD each in turn.
UTEST(saves, PL_6_device_names)
{
    RUN_CASE("pl6");
    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    ASSERT_TRUE(sf3_entry(false));
    marker(1);
    EXPECT_TRUE(saved(save_in(NULL, "P701"), "C:\\SPELLJAM\\P701"));
    marker(2);
    EXPECT_TRUE(saved(save_in(NULL, "COM5"), "C:\\SPELLJAM\\COM5"));
    marker(3);
    EXPECT_TRUE(saved(save_in(NULL, "CON"), "C:\\SPELLJAM\\CON"));
    static const char *const names[] = {"P701_save.sav", "COM5_save.sav", "CON_save.sav",
                                        "DEFAULT.NAM"};
    EXPECT_TRUE(folder_holds(fx.save, names, COUNT(names)));
    Rows rows;
    list_save(&rows);
    ASSERT_EQ(N(4), N(rows.n));
    static const char *const listed[4] = {"..PARENT", "COM5.GSF", "CON.GSF", "P701.GSF"};
    for (int i = 0; i < 4; i++) {
        EXPECT_STREQ(listed[i], rows.name[i]);
        EXPECT_EQ(N(i == 0 ? 0 : 1), N(rows.kind[i]));
    }

    ASSERT_EQ(N(APP_STARTUP_READY), N(proc_start()));
    EXPECT_EQ(N(0), N(msg_n));
    EXPECT_TRUE(nam_is("C:\\SPELLJAM\\CON"));
    ASSERT_TRUE(sf3_entry(false));
    mode_run(3);
    EXPECT_EQ(N(0), N(opens));
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(loaded(3));
    static const char *const order[3] = {"COM5", "CON", "P701"};
    static const int which[3] = {2, 3, 1};
    for (int i = 0; i < 3; i++) {
        load_named(order[i], true);
        ASSERT_TRUE(probe.seen);
        EXPECT_EQ(N(ID_FILE), N(probe.id));
        EXPECT_STREQ("COM5.GSF", probe.text);
        EXPECT_EQ(N(1), N(opens));
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_TRUE(loaded(which[i]));
    }
}

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_app_saves: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
