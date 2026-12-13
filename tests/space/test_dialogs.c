// [DR-1.0.1 #233]
// [DR-1.0.1 #191] [DR-1.0.1 #225] space.dialogs (TA-1.0.1.7 §4.6, §4.7, §8, §11, AD-8, AD-9 (a);
// GD-1.0.1 PD-25, AC-28, RL-1, RL-4, RL-22; coding plan CP_191 §4): game/space's save_game_dialog
// and load_game_dialog in sf3_disk.c against SJ_decomp src/sf3/OVL01.c (OVL01:100B, OVL01:1170) and
// docs/game/sf3-disk.md "Saving", "Loading", "Quirks", as GD-1.0.1 PD-25 changes them.
//
// Every case runs on SJPORT_GAME_DIR, the installation (the requester's FILEREQ.BTN, the panel's
// buttons and the enemy's images), and skips without it. The engine runs lib_init(3)'s modules
// headless in virtual time on a fixed clock with the identity font for every font, a 320 x 200
// target with an erase buffer filled with a pattern, and g_save_buffer a static 24,000-byte block.
// SCRATCH/<case>/save and /current are the places; the save folder holds S1_save.sav and
// S3_save.sav, the port's files persist_file_build makes from the sandbox's S1 and S3 three files
// with every owner zero, and DEFAULT.NAM = R0 (C:\SPELLJAM\S1, NUL, A5h to 60 bytes). The state is
// load_game of C:\SPELLJAM\S1.gsf (asserted 0) with no DEFAULT.PTY in the current game; W0 and P0
// are g_world and g_party right before the call, C0 the current game's DEFAULT.CRW.
//
// The requester is reached through its own input: an observer of virtual time notes its open at
// its first sight of kbd_set_passthrough(-1) == 7 and then plays timed acts at 100-ms steps (keys,
// a set of the active field's text); a box the case expects is answered by Enter two steps after
// the key that leads to it, and late guard keys turn an unexpected modal into a failed case, never
// a hang. Each EV_MESSAGE_BOX is logged as "box: <text>" with g_timer_suspended at that moment
// ([maintenance #389] no hook). Every expected
// value is the sandbox's own bytes or the test's literal; nothing expected is computed by src/.
// TRC_1 exists only under SJPORT_TRACE.
//
// Built a second time with SPACE_DIALOGS_EXITS as test_space_dialogs_exits, whose dialogs_exit
// cases end the process in its own scratch folder; CTest runs each through
// tests/app/expect_exit.cmake and matches its stderr (without SJPORT_GAME_DIR each prints
// "SKIPPED:" and exits 0). main refuses to run without SDL's dummy video driver, which keeps every
// fatal's box on stderr.
//
// [DR-1.0.1 #225] combat_panel_setup is ported (TA-1.0.1.8 §4.4, §6 C7, AD-18; coding plan CP_225
// DL): it leaves no name, so the combat rows read its effects: the heading dot (E1h, 1Eh) from a
// sentinel, saving left 0 from 7, and the crafted icons run_engine gives (our ship's icon 0 a 2 x 2
// raw image in 5Ch, the enemy's in 5Dh) at (10Bh, 3Dh) and (10Bh, 43h); it reads RADAR.MSH from
// the installation and no timer. X-2's shutdown probe prints the dot it left.
//
// [DR-1.0.1 #233] save_game_dialog's open-entry move is sf3_caplog.c's caplog_entry_move now
// (TA-1.0.1.8 §4.8, §6 C7; coding plan CP_233 D-2, D-3), with the dialog's code 22Ch: SV-4, SV-5
// and X-1 are unchanged and stand as the moved function's evidence.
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
    // The log entry's bytes: L (GSF.md's line) and T.
    L_BYTES = 35,
    T_BYTES = 450,
    IMAGES = 9,
    PICTURE_CITADEL = 'b',
    // Set-1 make codes of the keys the cases press.
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_P = 0x19,
    K_F = 0x21,
    K_C = 0x2E,
    K_Q = 0x10,
    K_O = 0x18,
    // The guard keys' steps, after every case's own acts.
    GUARD_STEP = 30
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static const char L_TEXT[L_BYTES + 1] = "1st of JAN, 1992: DOCKED AT TORIL.\n";

static uint8_t t_bytes[T_BYTES];

// T: byte j = (7j + 3) mod 256.
static void t_make(void)
{
    for (int j = 0; j < T_BYTES; j++) {
        t_bytes[j] = (uint8_t)((7 * j + 3) & 0xFF);
    }
}

// ------------------------------------------------------------------------------ the fixture

typedef struct Fixture {
    char root[PATH_LEN];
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

// The helpers of the plain build's cases.
#ifndef SPACE_DIALOGS_EXITS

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

// The save folder as the set-up leaves it.
static const char *const SAVE_NAMES[] = {"S1_save.sav", "S3_save.sav", "DEFAULT.NAM"};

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

// s's three files as the port's one file dir/<name>_save.sav, every owner zero; broken: its CRC's
// last byte changed, so that the file is unreadable.
static bool save_put(const Save *s, const char *dir, const char *name, bool broken)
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
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", name);
    bool ok = file != NULL && put(dir, rel, file, n);
    free(file);
    return ok;
}

// The save folder's <name>_save.sav read back: its .GSF and .PTY sections s's, its .SFI s's fixed
// part, the log's u32 length log_n and log's bytes (log_n 0: s's .SFI whole), its owners zero.
static bool save_file_is(const char *name, const Save *s, const uint8_t *log, uint32_t log_n)
{
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", name);
    size_t n = 0;
    uint8_t *file = load(fx.save, rel, &n);
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners owners;
    memset(&owners, 0xFF, sizeof owners);
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173] scratch, not read
    if (file == NULL || n > UINT32_MAX ||
        !persist_file_sections(file, (uint32_t)n, &sec, &owners, crew)) {
        fprintf(stderr, "%s: no readable file\n", rel);
        host_free(file);
        return false;
    }
    WorldOwners none;
    memset(&none, 0, sizeof none);
    bool ok = memcmp(&owners, &none, sizeof none) == 0;
    ok = ok && sec.gsf_size == s->n[S_GSF] && memcmp(sec.gsf, s->b[S_GSF], s->n[S_GSF]) == 0;
    ok = ok && sec.pty_size == s->n[S_PTY] && memcmp(sec.pty, s->b[S_PTY], s->n[S_PTY]) == 0;
    if (log_n == 0) {
        ok = ok && sec.sfi_size == s->n[S_SFI] && memcmp(sec.sfi, s->b[S_SFI], s->n[S_SFI]) == 0;
    } else {
        uint8_t len[LOG_LEN_BYTES] = {(uint8_t)(log_n & 0xFF), (uint8_t)((log_n >> 8) & 0xFF),
                                      (uint8_t)((log_n >> 16) & 0xFF),
                                      (uint8_t)((log_n >> 24) & 0xFF)};
        ok = ok && sec.sfi_size == SFI_FIXED + LOG_LEN_BYTES + log_n &&
             memcmp(sec.sfi, s->b[S_SFI], SFI_FIXED) == 0 &&
             memcmp(sec.sfi + SFI_FIXED, len, LOG_LEN_BYTES) == 0 &&
             memcmp(sec.sfi + SFI_FIXED + LOG_LEN_BYTES, log, log_n) == 0;
    }
    if (!ok) {
        fprintf(stderr, "%s: sections %lu, %lu, %lu bytes, not the expected\n", rel,
                (unsigned long)sec.gsf_size, (unsigned long)sec.pty_size,
                (unsigned long)sec.sfi_size);
    }
    host_free(file);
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

// GD-1.0.1 PD-13: name's bytes, then zeros to 60.
static void nam_saved(uint8_t out[PERSIST_NAM_SIZE], const char *name)
{
    memset(out, 0, PERSIST_NAM_SIZE);
    memcpy(out, name, strlen(name));
}

static bool nam_is_r0(void)
{
    uint8_t want[PERSIST_NAM_SIZE];
    nam_r0(want);
    return file_is(fx.save, "DEFAULT.NAM", want, sizeof want);
}

static bool nam_is_saved(const char *name)
{
    uint8_t want[PERSIST_NAM_SIZE];
    nam_saved(want, name);
    return file_is(fx.save, "DEFAULT.NAM", want, sizeof want);
}

// ----------------------------------------------------------------------- the log entry

// CAPLOG.LOG in the current game, n bytes of data.
static bool log_put(const void *data, size_t n) { return put(fx.current, "CAPLOG.LOG", data, n); }

// CAPLOG.TMP equal to T.
static bool tmp_is_t(void)
{
    static uint8_t got[T_BYTES + 16];
    FILEOBJ *f = file_open("caplog.tmp", "r");
    if (f == NULL) {
        fprintf(stderr, "CAPLOG.TMP: no entry\n");
        return false;
    }
    uint16_t n = file_read(f, got, sizeof got);
    file_close(f);
    return n == T_BYTES && memcmp(got, t_bytes, T_BYTES) == 0;
}

static bool tmp_gone(void) { return files_access("caplog.tmp", 0) != 0; }

#endif

// CAPLOG.TMP as the captain's log leaves it: a hand-off entry written through the file layer.
static bool tmp_put(const uint8_t *data, size_t n)
{
    FILEOBJ *f = file_open("caplog.tmp", "w");
    if (f == NULL) {
        return false;
    }
    bool ok = n == 0 || file_write(f, data, (uint32_t)n) == n;
    file_close(f);
    return ok && files_access("caplog.tmp", 0) == 0;
}

// L + T.
static uint8_t lt_bytes[L_BYTES + T_BYTES];

static void lt_make(void)
{
    memcpy(lt_bytes, L_TEXT, L_BYTES);
    memcpy(lt_bytes + L_BYTES, t_bytes, T_BYTES);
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

// [DR-1.0.1 #225] The crafted icons (CP_225 DL): raw 2 x 2 images (MSH.md's header, then the
// pixels), our ship's icon 0 in 5Ch and the enemy's in 5Dh; the places combat_panel_setup draws
// them at; the dot's and saving's sentinels.
enum {
    C_ICON_OWN = 0x5C,
    C_ICON_ENEMY = 0x5D,
    ICON_RAW = 9 + 4,
    ICON_X = 0x10B,
    ICON_OWN_Y = 0x3D,
    ICON_ENEMY_Y = 0x43,
    DOT_SENTINEL = 0x7171,
    SAVING_SENTINEL = 7
};
static uint8_t icon_own[ICON_RAW], icon_enemy[ICON_RAW];

static uint8_t *icon_make(uint8_t *img, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = 2;
    img[6] = 2;
    memset(img + 9, c, 4);
    return img;
}

#ifndef SPACE_DIALOGS_EXITS
// [DR-1.0.1 #225] The dot's and saving's sentinels before a call (CP_225 DL).
static void panel_sentinels(void)
{
    g_world.heading_dot.x = DOT_SENTINEL;
    g_world.heading_dot.y = DOT_SENTINEL;
    g_drawbuf_erase_enabled = SAVING_SENTINEL;
}

// [DR-1.0.1 #225] combat_panel_setup's effects (CP_225 DL-1): the dot, saving 0, both icons'
// pixels, which the pattern does not hold there.
static bool panel_drawn(void)
{
    bool ok = g_world.heading_dot.x == 0xE1 && g_world.heading_dot.y == 0x1E &&
              g_drawbuf_erase_enabled == 0;
    for (int dy = 0; dy < 2; dy++) {
        for (int dx = 0; dx < 2; dx++) {
            ok = tgt->bits[(ICON_OWN_Y + dy) * W + ICON_X + dx] == C_ICON_OWN && ok;
            ok = tgt->bits[(ICON_ENEMY_Y + dy) * W + ICON_X + dx] == C_ICON_ENEMY && ok;
        }
    }
    if (!ok) {
        fprintf(stderr, "panel: dot (%d, %d), saving %d, icons %02X %02X\n", g_world.heading_dot.x,
                g_world.heading_dot.y, g_drawbuf_erase_enabled, tgt->bits[ICON_OWN_Y * W + ICON_X],
                tgt->bits[ICON_ENEMY_Y * W + ICON_X]);
    }
    return ok;
}

// The target holds the pattern.
static bool is_spat(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            if (tgt->bits[y * W + x] != spat(x, y)) {
                fprintf(stderr, "the picture differs at (%d, %d)\n", x, y);
                return false;
            }
        }
    }
    return true;
}
#endif

// ----------------------------------------------------------------- the enemy's images

// [DR-1.0.1 #225] What the hook saw at combat_panel_setup goes: the real function leaves no name
// (CP_225 DL-1).

static bool images_none(void)
{
    for (int i = 0; i < IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            return false;
        }
    }
    return true;
}

// ------------------------------------------------------------------ the log of the boxes

enum { BOX_MAX = 8, BOX_TEXT = 64 };
static char box_text[BOX_MAX][BOX_TEXT];
static uint8_t box_timer[BOX_MAX];
static int box_n;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL && box_n < BOX_MAX) {
        snprintf(box_text[box_n], BOX_TEXT, "box: %s", ev->text);
        box_timer[box_n] = g_timer_suspended;
        box_n++;
    }
}

// ----------------------------------------------------------------------------- timed acts

// [DR-1.0.1 #252] A_CALL: a call at its step.
typedef enum { A_PUSH, A_SET, A_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    const char *text;
    void (*fn)(void);
    ActKind kind;
    HostInput in;
    bool done;
} Act;

static Act acts[64];
static int acts_n;
static bool opened;
static uint64_t open_at;

// What the observer saw at the requester's open.
typedef struct OpenSeen {
    bool seen;
    uint8_t timer;
    bool images_none;
} OpenSeen;

static OpenSeen open_seen;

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

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (!opened && kbd_set_passthrough(-1) == 7) {
        opened = true;
        open_at = now;
        open_seen.seen = true;
        open_seen.timer = g_timer_suspended;
        open_seen.images_none = images_none();
    }
    if (!opened) {
        return;
    }
    for (int i = 0; i < acts_n; i++) {
        Act *a = &acts[i];
        if (a->done || now < open_at + a->at) {
            continue;
        }
        if (a->kind == A_PUSH) {
            a->done = host_push_input(&a->in);
        } else if (a->kind == A_CALL) {
            a->fn();
            a->done = true;
        } else {
            field_set(a->text);
            a->done = true;
        }
    }
}

static Act *act_new(int step, ActKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Act *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = STEP(step);
    a->kind = kind;
    return a;
}

static void key(int step, uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    act_new(step, A_PUSH)->in = make;
    act_new(step, A_PUSH)->in = brk;
}

#ifndef SPACE_DIALOGS_EXITS
static void set_text(int step, const char *text) { act_new(step, A_SET)->text = text; }

// [DR-1.0.1 #252] A call at the step, before the step's later acts.
static void call_at(int step, void (*fn)(void)) { act_new(step, A_CALL)->fn = fn; }

// FILE name from step 1 on: F, its text set, Enter; the next step returned.
static int file_set(const char *name)
{
    key(1, K_F);
    set_text(2, name);
    key(3, K_ENTER);
    return 4;
}
#endif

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
    opened = false;
    memset(&open_seen, 0, sizeof open_seen);
    t_make();
    lt_make();
    return true;
}

// The case's folders from nothing, the sandbox the installation, lib_init(3), the identity fonts,
// the target filled with the pattern, g_save_buffer the static block.
static bool run_engine(const char *name)
{
    if (!run_start()) {
        return false;
    }
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, name);
    join(fx.save, fx.root, "save");
    join(fx.current, fx.root, "current");
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current) ||
        !content_set_installation(game_dir())) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    lib_init(3);
    shutdown_init();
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
    // [DR-1.0.1 #225] The icons combat_panel_setup draws (CP_225 DL).
    g_sf3.icon_own_ship[0] = icon_make(icon_own, C_ICON_OWN);
    g_sf3.icon_enemy_ship[0] = icon_make(icon_enemy, C_ICON_ENEMY);
    return true;
}

// The panel of sysmenu_load chained to the travel buttons.
static bool panel_travel(void)
{
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.nspace_buttons == NULL ||
        g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_panel_last_button->next = g_sf3.nspace_buttons;
    return true;
}

#ifndef SPACE_DIALOGS_EXITS

static World w0;
static PARTY p0;
static uint8_t *c0;
static size_t c0_n;
static size_t live0;

// The run's state (§4's harness): the engine, the save folder's two saves and R0, S1 loaded, no
// DEFAULT.PTY, C0. [maintenance #389]
static bool run_setup(const char *name)
{
    if (!run_engine(name) || !save_read(&s1, "S1") || !save_read(&s3, "S3") ||
        !save_put(&s1, fx.save, "S1", false) || !save_put(&s3, fx.save, "S3", false)) {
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
    host_free(c0);
    c0 = load(fx.current, "DEFAULT.CRW", &c0_n);
    if (c0 == NULL || c0_n == 0 || !absent(fx.current, "DEFAULT.PTY")) {
        return false;
    }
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

// W0, P0 and the blocks taken right before a call (after the case's own changes).
static void snapshot(void)
{
    memcpy(&w0, &g_world, sizeof w0);
    memcpy(&p0, &g_party, sizeof p0);
    live0 = mem_test_live();
}

static bool world_kept(void)
{
    bool w = memcmp(&w0, &g_world, sizeof w0) == 0;
    bool p = memcmp(&p0, &g_party, sizeof p0) == 0;
    bool c = file_is(fx.current, "DEFAULT.CRW", c0, c0_n);
    if (!w || !p) {
        fprintf(stderr, "world kept %d, party kept %d\n", w, p);
    }
    return w && p && c;
}

// The guard keys: an unexpected box answered, an open requester quit.
static void guards(void)
{
    key(GUARD_STEP, K_ENTER);
    key(GUARD_STEP + 2, K_Q);
    key(GUARD_STEP + 4, K_ENTER);
}

// The acts dropped after a call, the input drained.
static void acts_end(void)
{
    acts_n = 0;
    opened = false;
    HostInput drop;
    while (host_next_input(&drop)) {
    }
}

// Whether the last run_save left the blocks as before it.
static bool live_kept;

static int16_t run_save(void)
{
    guards();
    opened = false;
    size_t live = mem_test_live();
    int16_t r = save_game_dialog();
    live_kept = mem_test_live() == live;
    if (!live_kept) {
        fprintf(stderr, "blocks: %zu before, %zu after\n", live, mem_test_live());
    }
    acts_end();
    return r;
}

static void run_load(void)
{
    guards();
    opened = false;
    load_game_dialog();
    acts_end();
}

// The images freed by the test after a case; the blocks then as before the call.
static bool images_release(void)
{
    for (int i = 0; i < IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
    size_t live = mem_test_live();
    if (live != live0) {
        fprintf(stderr, "blocks: %zu before, %zu after\n", live0, live);
    }
    return live == live0;
}

// A block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    return b;
}

// The sandbox's ART/<name>.MSH equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        fprintf(stderr, "%s: no block\n", name);
        return false;
    }
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "ART/%s.MSH", name);
    size_t n = 0;
    uint8_t *file = load(game_dir(), rel, &n);
    if (file == NULL || n == 0) {
        exit(98);
    }
    bool ok = memcmp(img, file, n) == 0;
    host_free(file);
    return ok;
}

// SHP0S0-SHP0S8 in [0]-[8].
static bool images_shp0(void)
{
    bool ok = true;
    for (int i = 0; i < IMAGES; i++) {
        char name[16];
        snprintf(name, sizeof name, "SHP0S%d", i);
        ok = image_is(g_sf3.enemy_ship_images[i], name) && ok;
    }
    return ok;
}

static bool chain_travel(void)
{
    return g_panel_last_button != NULL && g_sf3.nspace_buttons != NULL &&
           g_panel_last_button->next == g_sf3.nspace_buttons;
}

// ------------------------------------------------------------------------ SV: the saves

// SV-1: an open log entry; the requester quit by Q and by ESC: 0, nothing done.
UTEST(dialogs, SV_1_cancelled)
{
    static const uint8_t ends[] = {K_Q, K_ESC};
    for (size_t i = 0; i < COUNT(ends); i++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "sv1_%zu", i);
        RUN_CASE(leaf);
        g_world.game.log_depth = 1;
        ASSERT_TRUE(log_put(L_TEXT, L_BYTES));
        ASSERT_TRUE(tmp_put(t_bytes, T_BYTES));
        key(1, ends[i]);
        EXPECT_EQ(N(0), N(run_save()));
        EXPECT_TRUE(live_kept);
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_TRUE(absent(fx.current, "DEFAULT.PTY"));
        EXPECT_TRUE(nam_is_r0());
        EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
        EXPECT_TRUE(file_is(fx.current, "CAPLOG.LOG", (const uint8_t *)L_TEXT, L_BYTES));
        EXPECT_TRUE(tmp_is_t());
        EXPECT_EQ(N(0), N(g_timer_suspended));
    }
}

// SV-2: a typed name S9: 1, the save's file S1's three files, the record, DEFAULT.PTY S1.PTY, no
// TEMP1.SF left.
UTEST(dialogs, SV_2_saved)
{
    RUN_CASE("sv2");
    int s = file_set("S9");
    key(s, K_O);
    EXPECT_EQ(N(1), N(run_save()));
    EXPECT_TRUE(live_kept);
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_EQ(N(0), N(persist_test_refused()));
    EXPECT_TRUE(save_file_is("S9", &s1, NULL, 0));
    EXPECT_TRUE(nam_is_saved("C:\\SPELLJAM\\S9"));
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", s1.b[S_PTY], s1.n[S_PTY]));
    EXPECT_NE(N(0), N(files_access("temp1.sf", 0)));
    static const char *const names[] = {"S1_save.sav", "S3_save.sav", "S9_save.sav", "DEFAULT.NAM"};
    EXPECT_TRUE(folder_holds(fx.save, names, COUNT(names)));
    EXPECT_EQ(N(0), N(g_timer_suspended));
}

// SV-3: over S1 (the first file in FILE): OK at the question saves, ESC there and Q do not.
UTEST(dialogs, SV_3_overwrite)
{
    RUN_CASE("sv3a");
    key(1, K_O);
    key(2, K_ENTER);
    EXPECT_EQ(N(1), N(run_save()));
    EXPECT_TRUE(live_kept);
    EXPECT_EQ(N(0), N(persist_test_refused()));
    EXPECT_TRUE(nam_is_saved("C:\\SPELLJAM\\S1"));
    EXPECT_TRUE(save_file_is("S1", &s1, NULL, 0));
    EXPECT_TRUE(absent(fx.save, "S1_save.bak"));
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));

    RUN_CASE("sv3b");
    key(1, K_O);
    key(2, K_ESC);
    key(3, K_Q);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(absent(fx.current, "DEFAULT.PTY"));
    EXPECT_EQ(N(0), N(box_n));
}

// SV-4: an open log entry: CAPLOG.TMP's 450 bytes (three chunks, 200, 200, 50) after L in
// CAPLOG.LOG, CAPLOG.TMP gone, log_depth kept, the save's log L + T.
UTEST(dialogs, SV_4_log_entry)
{
    RUN_CASE("sv4");
    g_world.game.log_depth = 1;
    ASSERT_TRUE(log_put(L_TEXT, L_BYTES));
    ASSERT_TRUE(tmp_put(t_bytes, T_BYTES));
    int s = file_set("S9");
    key(s, K_O);
    EXPECT_EQ(N(1), N(run_save()));
    EXPECT_TRUE(live_kept);
    EXPECT_EQ(N(0), N(box_n));
    EXPECT_TRUE(file_is(fx.current, "CAPLOG.LOG", lt_bytes, sizeof lt_bytes));
    EXPECT_TRUE(tmp_gone());
    EXPECT_EQ(N(1), N(g_world.game.log_depth));
    // The save's .GSF holds log_depth 1, so only its .SFI is compared.
    size_t n = 0;
    uint8_t *file = load(fx.save, "S9_save.sav", &n);
    ASSERT_TRUE(file != NULL);
    PersistSections sec;
    WorldOwners owners;
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173] scratch, not read
    ASSERT_TRUE(persist_file_sections(file, (uint32_t)n, &sec, &owners, crew));
    ASSERT_EQ(N(SFI_FIXED + LOG_LEN_BYTES + sizeof lt_bytes), N(sec.sfi_size));
    const uint8_t *len = sec.sfi + SFI_FIXED;
    EXPECT_EQ(N(sizeof lt_bytes), N(len[0] | len[1] << 8 | len[2] << 16 | (uint32_t)len[3] << 24));
    EXPECT_EQ(0, memcmp(sec.sfi + SFI_FIXED + LOG_LEN_BYTES, lt_bytes, sizeof lt_bytes));
    host_free(file);
}

// SV-5: the move's other branches, each saved: CAPLOG.LOG missing (made by "w": T); T of 0 bytes
// (L, CAPLOG.TMP gone); no CAPLOG.TMP (L, no entry made); log_depth 0 (L, CAPLOG.TMP kept).
UTEST(dialogs, SV_5_log_branches)
{
    for (int k = 0; k < 4; k++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "sv5_%d", k);
        RUN_CASE(leaf);
        g_world.game.log_depth = k == 3 ? 0 : 1;
        if (k == 0) {
            char path[PATH_LEN];
            join(path, fx.current, "CAPLOG.LOG");
            ASSERT_TRUE(host_remove_tree(path));
            ASSERT_TRUE(absent(fx.current, "CAPLOG.LOG"));
        } else {
            ASSERT_TRUE(log_put(L_TEXT, L_BYTES));
        }
        if (k != 2) {
            ASSERT_TRUE(tmp_put(t_bytes, k == 1 ? 0 : T_BYTES));
        }
        int s = file_set("S9");
        key(s, K_O);
        EXPECT_EQ(N(1), N(run_save()));
        EXPECT_TRUE(live_kept);
        EXPECT_EQ(N(0), N(box_n));
        if (k == 0) {
            EXPECT_TRUE(file_is(fx.current, "CAPLOG.LOG", t_bytes, T_BYTES));
        } else {
            EXPECT_TRUE(file_is(fx.current, "CAPLOG.LOG", (const uint8_t *)L_TEXT, L_BYTES));
        }
        if (k == 3) {
            EXPECT_TRUE(tmp_is_t());
        } else {
            EXPECT_TRUE(tmp_gone());
        }
    }
}

// ------------------------------------------------------------------- SF: the failed saves

// SF-1: no file can be written (GD-1.0.1 AC-28): the box after the timer's resume, 0, no save, the
// record R0; DEFAULT.PTY and the log's move stay done.
UTEST(dialogs, SF_1_full_disk)
{
    RUN_CASE("sf1");
    g_world.game.log_depth = 1;
    ASSERT_TRUE(log_put(L_TEXT, L_BYTES));
    ASSERT_TRUE(tmp_put(t_bytes, T_BYTES));
    persist_test_fail_at(1, -100);
    int s = file_set("S9");
    key(s, K_O);
    key(s + 2, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_EQ(N(0), N(box_timer[0]));
    EXPECT_TRUE(absent(fx.save, "S9_save.sav"));
    EXPECT_TRUE(absent(fx.save, "S9_save.bak"));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", s1.b[S_PTY], s1.n[S_PTY]));
    EXPECT_TRUE(file_is(fx.current, "CAPLOG.LOG", lt_bytes, sizeof lt_bytes));
    EXPECT_TRUE(tmp_gone());
    EXPECT_EQ(N(0), N(g_timer_suspended));
}

// [DR-1.0.1 #252] SF-5 (GD-1.0.1 AC-28): SF-1's "SAVE FAILED." is centred unmoved: while it is
// open the dispatcher's bounds are its OK button at (144, 100), C3 gui_box_open's (159 - half +
// dx) + half - 0Fh and (99 - 16h + dy) + 17h for dx = dy = 0 (the audit's CONST-710c8fc2,
// CONST-8f8e5d0c, CONST-e7ff740a, CONST-f1e10eb5).
static int16_t sf5_bounds[2];
static void sf5_record(void)
{
    sf5_bounds[0] = g_gui_bounds_x1;
    sf5_bounds[1] = g_gui_bounds_y1;
}

UTEST(dialogs, SF_5_box_centred)
{
    RUN_CASE("sf5");
    persist_test_fail_at(1, -100);
    sf5_bounds[0] = sf5_bounds[1] = -1;
    int s = file_set("S9");
    key(s, K_O);
    call_at(s + 2, sf5_record);
    key(s + 2, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_EQ(N(144), N(sf5_bounds[0]));
    EXPECT_EQ(N(100), N(sf5_bounds[1]));
}

// SF-2: the third call of the commit fails, over S1: the box, 0, S1's file and the record as
// before, no backup left.
UTEST(dialogs, SF_2_commit_fails)
{
    RUN_CASE("sf2");
    size_t before_n = 0;
    uint8_t *before = load(fx.save, "S1_save.sav", &before_n);
    ASSERT_TRUE(before != NULL);
    persist_test_fail_at(3, 1);
    key(1, K_O);
    key(2, K_ENTER);
    key(4, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_TRUE(file_is(fx.save, "S1_save.sav", before, before_n));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    // R-2: a rename Windows refused right after a write is GD-1.0.1 PD-25's known limit.
    EXPECT_EQ(N(0), N(persist_test_refused()));
    host_free(before);
}

// SF-3: a save aimed at the root (C:\S1.gsf, GD-1.0.1 RL-20): the box, 0, nothing written.
UTEST(dialogs, SF_3_root)
{
    RUN_CASE("sf3");
    key(1, K_C);
    key(2, K_O);
    key(4, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_TRUE(nam_is_r0());
}

// SF-4: a name the namespace refuses (A;B): the box, 0, no new file.
UTEST(dialogs, SF_4_refused_name)
{
    RUN_CASE("sf4");
    int s = file_set("A;B");
    key(s, K_O);
    key(s + 2, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_TRUE(nam_is_r0());
}

// EN-1: ESC after a committed PATH entry gives the empty name (the kept quirk): the box, 0, no
// file; DEFAULT.PTY written before.
UTEST(dialogs, EN_1_empty_name)
{
    RUN_CASE("en1");
    key(1, K_P);
    key(2, K_ENTER);
    key(3, K_ESC);
    key(5, K_ENTER);
    EXPECT_EQ(N(0), N(run_save()));
    EXPECT_TRUE(live_kept);
    ASSERT_EQ(N(1), N(box_n));
    EXPECT_STREQ("box: SAVE FAILED.", box_text[0]);
    EXPECT_TRUE(folder_holds(fx.save, SAVE_NAMES, COUNT(SAVE_NAMES)));
    EXPECT_TRUE(absent(fx.save, "_save.sav"));
    EXPECT_TRUE(nam_is_r0());
    EXPECT_TRUE(file_is(fx.current, "DEFAULT.PTY", s1.b[S_PTY], s1.n[S_PTY]));
}

// ------------------------------------------------------------------------ LG: the loads

// LG-1: not docking, two blocks in [0] and [8], Q: at the open the timer suspended and the nine
// NULL; after, both freed (the kept quirk), the timer 0, nothing loaded, the picture as before.
// Docking: the two blocks kept in place and live.
UTEST(dialogs, LG_1_images_freed)
{
    RUN_CASE("lg1");
    g_world.dgroup.docking = 0;
    live0 = mem_test_live();
    g_sf3.enemy_ship_images[0] = block();
    g_sf3.enemy_ship_images[8] = block();
    memcpy(&w0, &g_world, sizeof w0);
    memcpy(&p0, &g_party, sizeof p0);
    key(1, K_Q);
    run_load();
    ASSERT_TRUE(open_seen.seen);
    EXPECT_EQ(N(1), N(open_seen.timer));
    EXPECT_TRUE(open_seen.images_none);
    EXPECT_TRUE(images_none());
    EXPECT_EQ(N(live0), N(mem_test_live()));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(world_kept());
    EXPECT_TRUE(is_spat());

    RUN_CASE("lg1b");
    g_world.dgroup.docking = 1;
    live0 = mem_test_live();
    uint8_t *b0 = block();
    uint8_t *b8 = block();
    g_sf3.enemy_ship_images[0] = b0;
    g_sf3.enemy_ship_images[8] = b8;
    key(1, K_Q);
    run_load();
    EXPECT_TRUE(g_sf3.enemy_ship_images[0] == b0);
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == b8);
    EXPECT_EQ(N(live0 + 2), N(mem_test_live()));
    EXPECT_TRUE(images_release());
}

// LG-2: S3 chosen: loaded (the World's .GSF and the party S3's); out of combat and in combat 1, no
// stub, the chain still the travel buttons.
UTEST(dialogs, LG_2_loaded)
{
    for (int k = 0; k < 2; k++) {
        RUN_CASE(k == 0 ? "lg2a" : "lg2b");
        ASSERT_TRUE(panel_travel());
        g_world.dgroup.combat_state = (uint8_t)k;
        snapshot();
        int s = file_set("S3");
        key(s, K_O);
        run_load();
        static uint8_t got[GSF_BYTES];
        static uint8_t pty[PTY_BYTES];
        world_gsf_write(&g_world, got);
        world_party_write(&g_party, pty);
        EXPECT_EQ(0, memcmp(got, s3.b[S_GSF], GSF_BYTES));
        EXPECT_EQ(0, memcmp(pty, s3.b[S_PTY], PTY_BYTES));
        EXPECT_TRUE(images_none());
        EXPECT_TRUE(chain_travel());
        EXPECT_EQ(N(0), N(g_timer_suspended));
        EXPECT_TRUE(images_release());
    }
}

// LG-3: cancelled in combat 1 not docking: the combat buttons chained, combat_panel_setup's
// effects, SHP0S0-SHP0S8 reloaded. Picture 'b': CITADEL in [0] alone. Docking: the panel's effects,
// the two blocks kept. Combat 2: no branch, the dot's sentinel kept. [DR-1.0.1 #225] The real
// combat_panel_setup leaves no name: its effects from the sentinels (CP_225 DL-1, DL-2).
UTEST(dialogs, LG_3_cancelled_in_combat)
{
    RUN_CASE("lg3a");
    ASSERT_TRUE(panel_travel());
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = 0;
    panel_sentinels();
    snapshot();
    key(1, K_Q);
    run_load();
    EXPECT_TRUE(panel_drawn());
    EXPECT_TRUE(g_panel_last_button->next == g_sf3.combat_buttons);
    EXPECT_TRUE(images_shp0());
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(images_release());

    RUN_CASE("lg3b");
    ASSERT_TRUE(panel_travel());
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = PICTURE_CITADEL;
    panel_sentinels();
    snapshot();
    key(1, K_Q);
    run_load();
    EXPECT_TRUE(panel_drawn());
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
    for (int i = 1; i < IMAGES; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    EXPECT_TRUE(images_release());

    RUN_CASE("lg3c");
    ASSERT_TRUE(panel_travel());
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 1;
    g_world.game.enemy.picture = 0;
    panel_sentinels();
    snapshot();
    uint8_t *b0 = block();
    uint8_t *b8 = block();
    g_sf3.enemy_ship_images[0] = b0;
    g_sf3.enemy_ship_images[8] = b8;
    key(1, K_Q);
    run_load();
    EXPECT_TRUE(panel_drawn());
    EXPECT_TRUE(g_panel_last_button->next == g_sf3.combat_buttons);
    EXPECT_TRUE(g_sf3.enemy_ship_images[0] == b0);
    EXPECT_TRUE(g_sf3.enemy_ship_images[8] == b8);
    for (int i = 1; i < IMAGES - 1; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    EXPECT_TRUE(images_release());

    RUN_CASE("lg3d");
    ASSERT_TRUE(panel_travel());
    g_world.dgroup.combat_state = 2;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = 0;
    panel_sentinels();
    snapshot();
    key(1, K_Q);
    run_load();
    EXPECT_EQ(N(DOT_SENTINEL), N(g_world.heading_dot.x));
    EXPECT_EQ(N(DOT_SENTINEL), N(g_world.heading_dot.y));
    EXPECT_TRUE(chain_travel());
    EXPECT_TRUE(images_none());
    EXPECT_TRUE(images_release());
}

// [DR-1.0.1 #252] Whether the dispatcher was left reset on the screen's chain: a reset now changes
// no bound, and nothing is active, held or defaulted (CP_191 D-4's reset with g_screen_buttons).
static bool reset_on_screen(void)
{
    int16_t b[4] = {g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2, g_gui_bounds_y2};
    GADGET *active = g_gui_active;
    uint16_t state = g_gui_state;
    int16_t def = g_gui_default_id;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    bool ok = b[0] == g_gui_bounds_x1 && b[1] == g_gui_bounds_y1 && b[2] == g_gui_bounds_x2 &&
              b[3] == g_gui_bounds_y2 && active == NULL && state == 0 && def == -1;
    if (!ok) {
        fprintf(stderr,
                "dispatcher: bounds (%d, %d, %d, %d), now (%d, %d, %d, %d), active %p, state %u, "
                "default %d\n",
                b[0], b[1], b[2], b[3], g_gui_bounds_x1, g_gui_bounds_y1, g_gui_bounds_x2,
                g_gui_bounds_y2, (void *)active, (unsigned)state, def);
    }
    return ok;
}

// [DR-1.0.1 #252] Whether the cancelled branch's draws, made again (the panel redrawn, the combat
// buttons drawn, combat_panel_setup), change no pixel: the branch drew each of them last.
static bool branch_drawn(void)
{
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    button_panel_redraw();
    gui_redraw_buttons(g_sf3.combat_buttons);
    combat_panel_setup();
    for (int at = 0; at < W * H; at++) {
        if (before[at] != tgt->bits[at]) {
            fprintf(stderr, "the branch again changes (%d, %d): %02Xh to %02Xh\n", at % W, at / W,
                    before[at], tgt->bits[at]);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #252] LG-5 (CP_191 D-4): LG-3's first row (Q in combat 1, not docking): the panel
// redrawn, the combat buttons drawn and combat_panel_setup, each drawn last (the audit's
// DEL-2f69aa35 leaves the requester's area under the panel, DEL-24cc7ddd the panel under the
// combat buttons), and the dispatcher reset on the screen's chain (DEL-20a4b1c1 leaves the
// requester's bounds).
UTEST(dialogs, LG_5_cancelled_branch_drawn)
{
    RUN_CASE("lg5");
    ASSERT_TRUE(panel_travel());
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = 0;
    panel_sentinels();
    snapshot();
    key(1, K_Q);
    run_load();
    EXPECT_TRUE(panel_drawn());
    EXPECT_TRUE(reset_on_screen());
    EXPECT_TRUE(branch_drawn());
    EXPECT_TRUE(images_release());
}

// LG-4: the failed loads take the cancelled branch (GD-1.0.1 PD-25): a folder X.GSF (no save
// file), U_save.sav unreadable, the empty name: nothing loaded, the picture as before. U in combat
// 1 not docking: combat_panel_setup and SHP0S0-SHP0S8 back. [DR-1.0.1 #225] The real
// combat_panel_setup's effects from the sentinels, its dot the one change to W0 (CP_225 DL-1).
UTEST(dialogs, LG_4_failed_loads)
{
    for (int k = 0; k < 4; k++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "lg4_%d", k);
        RUN_CASE(leaf);
        ASSERT_TRUE(panel_travel());
        if (k == 0) {
            char path[PATH_LEN];
            join(path, fx.save, "X.GSF");
            ASSERT_TRUE(host_make_dirs(path));
        } else if (k != 2) {
            ASSERT_TRUE(save_put(&s3, fx.save, "U", true));
        }
        if (k == 3) {
            g_world.dgroup.combat_state = 1;
            g_world.dgroup.docking = 0;
            g_world.game.enemy.picture = 0;
        }
        fill_spat(tgt);
        panel_sentinels();
        snapshot();
        if (k == 3) {
            w0.heading_dot.x = 0xE1;
            w0.heading_dot.y = 0x1E;
        }
        if (k == 2) {
            key(1, K_P);
            key(2, K_ENTER);
            key(3, K_ESC);
        } else {
            int s = file_set(k == 0 ? "X" : "U");
            key(s, K_O);
        }
        run_load();
        EXPECT_TRUE(world_kept());
        EXPECT_EQ(N(0), N(g_timer_suspended));
        EXPECT_EQ(N(0), N(box_n));
        if (k == 3) {
            EXPECT_TRUE(panel_drawn());
            EXPECT_TRUE(images_shp0());
        } else {
            EXPECT_TRUE(images_none());
            EXPECT_TRUE(chain_travel());
            EXPECT_TRUE(is_spat());
        }
        EXPECT_TRUE(images_release());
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

// TRC-1: SV-2's save, then LG-2's load: the six functions ranked in their order of first call,
// each with its count.
UTEST(dialogs, TRC_1_functions)
{
    RUN_CASE("trc1");
    char dir[PATH_LEN];
    join(dir, fx.root, "trace");
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SF3");
    int s = file_set("S9");
    key(s, K_O);
    EXPECT_EQ(N(1), N(run_save()));
    EXPECT_TRUE(live_kept);
    s = file_set("S3");
    key(s, K_O);
    run_load();
    ASSERT_TRUE(trace_finish());
    char path[PATH_LEN];
    join(path, dir, "functions.tsv");
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[] = {"save_game_dialog", "filereq_run",      "party_write",
                                        "save_game",        "load_game_dialog", "load_game"};
    static const long calls_want[] = {1, 2, 1, 1, 1, 1};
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

#ifdef SPACE_DIALOGS_EXITS

// Each case ends the process: CTest checks its exit code and its stderr (tests/CMakeLists.txt).
// 99 means the exit did not come; 98 a broken fixture; without SJPORT_GAME_DIR "SKIPPED:" and 0.
static void exit_engine(const char *leaf)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!run_engine(leaf)) {
        exit(98);
    }
}

// X-1: an empty save folder, an open log entry, a folder CAPLOG.LOG in the current game: neither
// "r" nor "w" opens it, error_exit(22Ch).
UTEST(dialogs_exit, X_1_caplog)
{
    (void)utest_result;
    exit_engine("x1");
    g_world.game.log_depth = 1;
    char path[PATH_LEN];
    join(path, fx.current, "CAPLOG.LOG");
    if (!host_make_dirs(path) || !tmp_put(t_bytes, T_BYTES)) {
        exit(98);
    }
    key(1, K_O);
    fprintf(stderr, "X-1 ok\n");
    (void)save_game_dialog();
    fprintf(stderr, "returned\n");
    exit(99);
}

// [DR-1.0.1 #225] X-2's probe: the dot combat_panel_setup left, at the exit's shutdown (CP_225
// DL-3).
static void x2_probe(void)
{
    fprintf(stderr, "dot %d %d\n", g_world.heading_dot.x, g_world.heading_dot.y);
}

// X-2: cancelled in combat 1 not docking with picture 200: SHP200S0 is no file (space.menus X-8),
// error_exit(27Fh) after combat_panel_setup ([DR-1.0.1 #225] the real one: its dot at the
// shutdown, CP_225 DL-3).
UTEST(dialogs_exit, X_2_picture_200)
{
    (void)utest_result;
    exit_engine("x2");
    if (!panel_travel()) {
        exit(98);
    }
    shutdown_register(x2_probe, "probe");
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = 200;
    key(1, K_ESC);
    fprintf(stderr, "X-2 ok\n");
    load_game_dialog();
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-3: as X-2 with no panel: GD-1.0.1 RL-4's FATAL_PORT before the write through it. [maintenance
// #389]
UTEST(dialogs_exit, X_3_no_panel)
{
    (void)utest_result;
    exit_engine("x3");
    if (!panel_travel()) {
        exit(98);
    }
    g_panel_last_button = NULL;
    g_world.dgroup.combat_state = 1;
    g_world.dgroup.docking = 0;
    g_world.game.enemy.picture = 200;
    key(1, K_ESC);
    fprintf(stderr, "X-3 ok\n");
    load_game_dialog();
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
        fprintf(stderr, "test_space_dialogs: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
