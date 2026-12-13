// [DR-1.0.1 #132] space.round_trip (TA-1.0.1.5 §8, AD-9, AD-11; GD-1.0.1 AC-25, PD-13; TA-1.0.1
// §13 Table A, AD-23; coding plan CP_132 §4, D-1-D-5): the original's saves that hold no enemy
// through game/space's load_game and save_game (SJ_decomp src/sf3/OVL01.c, docs/formats/GSF.md
// "Runtime diff (P4.11 run)", "Runtime diff (P7.04 runs)", "Quirks").
//
// Each save is its own case under SCRATCH/<BASE>: a save folder and an empty current game, handed
// to files_set_places. The set-up copies the save's three files into the save folder under their
// own names, beside a last-save record of an earlier save (the test's 60 bytes, stale text); the
// port loads C:\SPELLJAM\<BASE>.gsf and saves C:\SPELLJAM\RT.gsf, both from a dialog's 90-byte
// buffer (AD-8). The expected files are the save's own bytes (AC-25, AD-11) and PD-13's record is
// the test's literal: nothing expected is computed by src/. Nothing is deleted after a case:
// tools.round_trip_check (tests/round_trip_check.cmake) runs SJ_decomp's save.py --check on the
// four files each case's save wrote and the eleven state files its load wrote.
//
// Sources: the sandbox's S1-S7 (SJPORT_GAME_DIR, read at run time; skipped without it) and P7.04's
// six saves (SJ_decomp's traces/p704, gitignored; skipped without it). TA-1.0.1.5 §8's rule holds:
// the one file a save's first step meets that the set-up wrote moments before, DEFAULT.NAM, is
// renamed away and back first, each rename tried up to ten times 100 ms apart (TA-1.0.1.2 AD-18).
// Real time only. main refuses to run without SDL's dummy video driver, which keeps a fatal's box
// on stderr.
//
// [DR-1.0.1 #184] On the port's files (TA-1.0.1.7 §4.3, §4.7, §8; coding plan CP_184 §4, D-12):
// the set-up puts the save as the one file <BASE>_save.sav that persist_file_build makes from its
// three files with every owner OWNER_NONE; the save RT is the file RT_save.sav, whose three
// sections must be the save's three files byte for byte and are written out as <case>/out/RT.GSF,
// RT.PTY and RT.SFI for tools.round_trip_check.
//
// [DR-1.0.1 #173] The source file is built from a zero enemy crew table, so every RT_save.sav's
// ECHP holds 24 zero entries, read into a sentinel scratch table whose entries 0-119 stay
// (TA-1.0.1.7 §4.3, §8; coding plan CP_173 §4).
//
// [DR-1.0.1 #226] A save with an enemy in combat (TA-1.0.1.8 §4.8, §8, §12 seam 6; GD-1.0.1 AC-25,
// RL-1; coding plan CP_226 §4): P7.01's at_otc snapshot (SJ_decomp's traces/p701/grapple_loot,
// TEMP.*) is put as the save OTC and loaded on SJPORT_GAME_DIR's installation, with sysmenu_load's
// panel and the crafted icons; both cases skip without either. The original's load rebuilds the
// enemy from the shipped files, so RT_save.sav's .GSF is the source with the enemy and its items
// as the test's own model gives them from the sandbox's SHIPS.SHI and ITEMS.ITM (GSF.md "Quirks"),
// the save's weapons bytes kept (CP_226 D-3), and combat_panel_setup's heading dot; its .PTY and
// .SFI stay the source's. AT_OTC_ECHP gives all 144 enemy crew entries distinct values, 0-119 in
// the .GSF copy and 120-143 through ECHP, which the load and the save must carry.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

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

#ifndef SJ_DECOMP_DIR
#error "SJ_DECOMP_DIR names SJ_decomp's folder (tests/CMakeLists.txt)"
#endif
#define P704 SJ_DECOMP_DIR "/traces/p704"
#define AT_OTC SJ_DECOMP_DIR "/traces/p701/grapple_loot/at_otc" // [DR-1.0.1 #226]

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define PATH_LEN 1024
#define REL_LEN 64
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum {
    W = 320,
    H = 200,
    N_UPDATE = 50,
    B90_SIZE = 90, /* a dialog's buffer */
    TRIES = 10,
    TRY_NS = 100000000, /* 100 ms */
    LISTING_MAX = 32,

    // GSF.md: every save's sizes; the .SFI's fixed part, then the log's uint32_t length and bytes.
    GSF_BYTES = 13329,
    PTY_BYTES = 5290,
    SFI_FIXED = 103297,
    SAILORS = 30,
    LOG_LEN_BYTES = 4,

    // [DR-1.0.1 #226] GSF.md's offsets the enemy's load reads or writes: the DGROUP image's
    // enemy_ship_type, the game block's enemy_hull, enemy crew table, enemy SHIP, enemy items,
    // enemy_speed and enemy_maneuver, the heading dot; SHI.md's and ITM.md's offsets in a record.
    GSF_ENEMY_SHIP_TYPE = 0x203A,
    GSF_GAME = 0x203F,
    GSF_ENEMY_HULL = GSF_GAME + 0x0A,
    GSF_ENEMY_CREW_HP = GSF_GAME + 0x2E2,
    GSF_ENEMY = GSF_GAME + 0x922,
    GSF_ENEMY_ITEMS = GSF_GAME + 0xAC0,
    GSF_ENEMY_SPEED = GSF_GAME + 0x13A2,
    GSF_ENEMY_MANEUVER = GSF_GAME + 0x13A3,
    GSF_HEADING_DOT = 0x33EF,
    SR_HULL = 0xD2,
    SR_SLOTS = 0xD6,
    SR_SLOT_SIZE = 14,
    SR_MANEUVER_BASE = 0x164,
    SR_WEAPONS = 0x16C,
    SR_MANEUVER = 0x194,
    SR_SPEED = 0x195,
    IT_FLAGS = 0x26,
    IT_ID = 0x28,
    IT_FIRED_SEC = 0x3B,
    IT_FIRED_MIN = 0x3C,
    IT_AC_MAGIC = 0x46,
    IT_DURABILITY = 0x47,
    WEAPON_SLOTS = 10,
    IMAGES = 9,
    // The crafted icons (space.dialogs, CP_225 DL): raw 2 x 2 images in 5Ch and 5Dh.
    C_ICON_OWN = 0x5C,
    C_ICON_ENEMY = 0x5D,
    ICON_RAW = 9 + 4
};

// [DR-1.0.1 #226] at_otc's enemy weapons bytes, the running program's address of its items.
#define ENEMY_WEAPONS_OTC 0x68860AC4u

// AD-9: the far pointers' bytes every one of these saves holds.
#define SHIP_PARTY 0x36E28B43u
#define WEAPONS_SANDBOX 0x68A003D6u
#define WEAPONS_P704 0x688603D6u

// ------------------------------------------------------------------------------------- helpers

static void join(char out[PATH_LEN], const char *dir, const char *rel)
{
    snprintf(out, PATH_LEN, "%s/%s", dir, rel);
    for (char *p = out; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }
}

// Whether got equals want, the first difference on stderr.
static bool same(const char *what, const uint8_t *got, const uint8_t *want, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (got[i] != want[i]) {
            fprintf(stderr, "%s: byte %zu is %02X, expected %02X\n", what, i, got[i], want[i]);
            return false;
        }
    }
    return true;
}

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    return host_save_file(path, data, n);
}

// A file of dir equal to want's n bytes.
static bool file_is(const char *dir, const char *rel, const uint8_t *want, size_t n)
{
    char path[PATH_LEN];
    join(path, dir, rel);
    size_t got_n = 0;
    uint8_t *got = host_load_file(path, &got_n);
    if (got == NULL) {
        fprintf(stderr, "%s: missing\n", path);
        return false;
    }
    bool ok = got_n == n;
    if (!ok) {
        fprintf(stderr, "%s: %zu bytes, expected %zu\n", path, got_n, n);
    } else {
        ok = same(path, got, want, n);
    }
    host_free(got);
    return ok;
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

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static bool folder_exists(const char *path)
{
    return host_path_kind(path, NULL) == HOST_PATH_FOLDER;
}

// ------------------------------------------------------------------------- one folder's listing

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

// dir holds exactly want's n entries (case-insensitive, files and folders alike): no backup name,
// nothing more.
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

// ---------------------------------------------------------------------- TA-1.0.1.5 §8's rule

static bool rename_retried(const char *from, const char *to)
{
    for (int t = 0; t < TRIES; t++) {
        if (t > 0) {
            host_sleep_until_ns(host_time_ns() + TRY_NS);
        }
        if (host_rename(from, to)) {
            return true;
        }
    }
    fprintf(stderr, "settle: %s stays held\n", from);
    return false;
}

// A file the set-up wrote moments before renamed away and back.
static bool settle(const char *dir, const char *rel)
{
    char path[PATH_LEN];
    char away[PATH_LEN];
    join(path, dir, rel);
    snprintf(away, sizeof away, "%s~", path);
    return rename_retried(path, away) && rename_retried(away, path);
}

// --------------------------------------------------------------------------- screen and start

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

static FONT *f_one;

// A 320 x 200 target, current, so that the status boxes draw; the font, the GUI colours, no mouse.
static bool screen(void)
{
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    DRAWBUF *tgt = drawbuf_create(W, H, 0, N_UPDATE, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    g_mouse_present = 0;
    return true;
}

// Every module the functions touch at its program image, in real time.
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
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
    space_reset();
    util_reset();
    persist_test_fail_at(0, 0);
    return screen();
}

// ------------------------------------------------------------------------------- the round trip

// The state files a load writes into the empty current game: no OPCREW.CRW, since every save's
// opcrew count is 0 and keeps the old file, of which there is none (GSF.md "Quirks").
static const char *const state_files[] = {"DEFAULT.CRW", "DEFAULT.CRG", "DEFAULT.PIM", "CREW.PIM",
                                          "PORT10.ROL",  "PORT20.ROL",  "PORT21.ROL",  "PORT30.ROL",
                                          "PORT60.ROL",  "PORT70.ROL",  "CAPLOG.LOG"};

static const char *const exts[3] = {"GSF", "PTY", "SFI"};

// An earlier save's last-save record: stale text, as the sandbox's own record holds.
static void old_nam(uint8_t out[PERSIST_NAM_SIZE])
{
    static const char text[] = "C:\\SPELLJAM\\OLD";
    memset(out, 0xA5, PERSIST_NAM_SIZE);
    memcpy(out, text, sizeof text);
}

// GD-1.0.1 PD-13: the cut name's 14 bytes, then zeros to 60.
static void rt_nam(uint8_t out[PERSIST_NAM_SIZE])
{
    static const char text[] = "C:\\SPELLJAM\\RT";
    memset(out, 0, PERSIST_NAM_SIZE);
    memcpy(out, text, sizeof text - 1);
}

typedef struct Source {
    uint8_t *b[3];
    size_t n[3];
} Source;

static void source_free(Source *s)
{
    for (int i = 0; i < 3; i++) {
        host_free(s->b[i]);
        s->b[i] = NULL;
    }
}

// [DR-1.0.1 #173] The zero enemy crew table.
static const int16_t zero_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0};

// [DR-1.0.1 #184] The save's one file, built from the three source files with every owner
// OWNER_NONE (TA-1.0.1.7 §4.7), [DR-1.0.1 #173] every enemy crew entry 0 ([DR-1.0.1 #226] ECHP
// crew's entries 120-143 when crew is given), written as <base>_save.sav and read back equal.
static bool file_put(const char *save, const char *base, const Source *src, const int16_t *crew)
{
    PersistSections in = {src->b[0],           src->b[1],           src->b[2],
                          (uint32_t)src->n[0], (uint32_t)src->n[1], (uint32_t)src->n[2]};
    WorldOwners none;
    memset(&none, 0, sizeof none);
    uint32_t n = 0;
    uint8_t *file = persist_file_build(&in, &none, crew != NULL ? crew : zero_crew_hp, &n);
    char rel[REL_LEN];
    snprintf(rel, sizeof rel, "%s_save.sav", base);
    bool ok = file != NULL && put(save, rel, file, n) && file_is(save, rel, file, n);
    if (file == NULL) {
        fprintf(stderr, "%s: persist_file_build refused the save\n", base);
    }
    free(file);
    return ok;
}

// [DR-1.0.1 #184] RT_save.sav's three sections equal to the source's files and its owners all
// OWNER_NONE, [DR-1.0.1 #173] its ECHP entries all 0, each section then written out as
// out/RT.<ext>. [DR-1.0.1 #226] The .GSF section gsf's bytes when given (the source's size), the
// ECHP entries crew's 120-143 when given.
static bool rt_file_is(const char *save, const char *out, const Source *src, const uint8_t *gsf,
                       const int16_t *crew_want)
{
    const int16_t *crew_hp = crew_want != NULL ? crew_want : zero_crew_hp;
    char path[PATH_LEN];
    join(path, save, "RT_save.sav");
    size_t n = 0;
    uint8_t *file = host_load_file(path, &n);
    PersistSections sec;
    memset(&sec, 0, sizeof sec);
    WorldOwners owners;
    memset(&owners, 0xFF, sizeof owners);
    int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS]; // [DR-1.0.1 #173]
    memset(crew, 0x5A, sizeof crew);
    bool ok = file != NULL && n <= UINT32_MAX &&
              persist_file_sections(file, (uint32_t)n, &sec, &owners, crew);
    if (!ok) {
        fprintf(stderr, "%s: no readable RT_save.sav\n", save);
        host_free(file);
        return false;
    }
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        int16_t want = i < WORLD_GSF_ENEMY_CREW_HP ? (int16_t)0x5A5A : crew_hp[i];
        if (crew[i] != want) {
            fprintf(stderr, "RT_save.sav: ECHP entry %d is %04X, expected %04X\n", i,
                    (unsigned)(uint16_t)crew[i], (unsigned)(uint16_t)want);
            ok = false;
            break;
        }
    }
    WorldOwners none;
    memset(&none, 0, sizeof none);
    if (memcmp(&owners, &none, sizeof none) != 0) {
        fprintf(stderr, "RT_save.sav: an owner is not OWNER_NONE\n");
        ok = false;
    }
    const uint8_t *spans[3] = {sec.gsf, sec.pty, sec.sfi};
    const uint32_t sizes[3] = {sec.gsf_size, sec.pty_size, sec.sfi_size};
    const uint8_t *wants[3] = {gsf != NULL ? gsf : src->b[0], src->b[1], src->b[2]};
    for (int i = 0; i < 3; i++) {
        char rel[REL_LEN];
        snprintf(rel, sizeof rel, "RT.%s", exts[i]);
        if (sizes[i] != src->n[i]) {
            fprintf(stderr, "RT_save.sav: section %s of %lu bytes, expected %zu\n", exts[i],
                    (unsigned long)sizes[i], src->n[i]);
            ok = false;
            continue;
        }
        ok = same(rel, spans[i], wants[i], src->n[i]) && put(out, rel, spans[i], sizes[i]) &&
             file_is(out, rel, wants[i], src->n[i]) && ok;
    }
    host_free(file);
    return ok;
}

// (a) The case's folders from nothing; the save's three files (their sizes GSF.md's) read and
// [DR-1.0.1 #184] put as its one file; the old DEFAULT.NAM; the current game empty; no RT_save.sav
// yet, and an empty out folder. [DR-1.0.1 #226] The case's folder SCRATCH/<name>, the source's
// files <src_base>.*, the save <save_base>_save.sav; with crew, its entries 0-119 patched into the
// .GSF copy (GSF.md: game +02E2) and 120-143 its ECHP.
static bool set_up(const char *src_dir, const char *name, const char *src_base,
                   const char *save_base, size_t log, const int16_t *crew, Source *src, char *save,
                   char *current)
{
    char root[PATH_LEN];
    char out[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, name);
    join(save, root, "save");
    join(current, root, "current");
    join(out, root, "out");
    if (!host_remove_tree(root) || !host_make_dirs(save) || !host_make_dirs(current) ||
        !host_make_dirs(out)) {
        fprintf(stderr, "%s: the case's folders cannot be made\n", root);
        return false;
    }
    FilesPlaces places = {save, current};
    files_set_places(&places);
    const size_t sizes[3] = {GSF_BYTES, PTY_BYTES, SFI_FIXED + LOG_LEN_BYTES + log};
    bool ok = true;
    for (int i = 0; i < 3 && ok; i++) {
        char rel[REL_LEN];
        char path[PATH_LEN];
        snprintf(rel, sizeof rel, "%s.%s", src_base, exts[i]);
        join(path, src_dir, rel);
        src->b[i] = host_load_file(path, &src->n[i]);
        if (src->b[i] == NULL || src->n[i] != sizes[i]) {
            fprintf(stderr, "%s: missing or %zu bytes, expected %zu\n", path, src->n[i], sizes[i]);
            return false;
        }
    }
    for (int i = 0; crew != NULL && i < WORLD_GSF_ENEMY_CREW_HP; i++) { // [DR-1.0.1 #226]
        uint16_t v = (uint16_t)crew[i];
        src->b[0][GSF_ENEMY_CREW_HP + 2 * i] = (uint8_t)(v & 0xFFu);
        src->b[0][GSF_ENEMY_CREW_HP + 2 * i + 1] = (uint8_t)(v >> 8);
    }
    ok = file_put(save, save_base, src, crew); // [DR-1.0.1 #184]
    uint8_t nam[PERSIST_NAM_SIZE];
    old_nam(nam);
    ok = ok && put(save, "DEFAULT.NAM", nam, sizeof nam) &&
         file_is(save, "DEFAULT.NAM", nam, sizeof nam);
    ok = ok && folder_holds(current, NULL, 0);
    return ok && absent(save, "RT_save.sav") && folder_holds(out, NULL, 0);
}

// ------------------------------------------------------------- a save with an enemy (#226)

// [DR-1.0.1 #226] A raw 2 x 2 image of colour c (MSH.md's header, then the pixels).
static uint8_t *icon_make(uint8_t *img, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = 2;
    img[6] = 2;
    memset(img + 9, c, 4);
    return img;
}

static uint8_t icon_own[ICON_RAW];
static uint8_t icon_enemy[ICON_RAW];

// [DR-1.0.1 #226] The enemy's case on top of set_up (CP_226 §4): the sandbox the installation,
// sysmenu_load's panel chained to the travel buttons, the crafted icons combat_panel_setup draws.
static bool enemy_ready(void)
{
    if (!content_set_installation(game_dir())) {
        return false;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL || g_sf3.nspace_buttons == NULL ||
        g_sf3.combat_buttons == NULL) {
        return false;
    }
    g_panel_last_button->next = g_sf3.nspace_buttons;
    g_sf3.icon_own_ship[0] = icon_make(icon_own, C_ICON_OWN);
    g_sf3.icon_enemy_ship[0] = icon_make(icon_enemy, C_ICON_ENEMY);
    return true;
}

// [DR-1.0.1 #226] The sandbox's ART/<name>, host's block of *n bytes (NULL when absent).
static uint8_t *art_load(const char *name, size_t *n)
{
    char rel[REL_LEN];
    char path[PATH_LEN];
    snprintf(rel, sizeof rel, "ART/%s", name);
    join(path, game_dir(), rel);
    uint8_t *b = host_load_file(path, n);
    if (b == NULL || *n == 0) {
        fprintf(stderr, "%s: missing\n", path);
        host_free(b);
        return NULL;
    }
    return b;
}

static int le16(const uint8_t *p) { return (int16_t)(uint16_t)(p[0] | p[1] << 8); }

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)((unsigned)v & 0xFFu);
    p[1] = (uint8_t)((unsigned)v >> 8 & 0xFFu);
}

// [DR-1.0.1 #226] The .GSF gsf as the original's load and save leave it (CP_226 F-6, D-3; GSF.md
// "Quirks"; TA-1.0.1.4 §4.3), in place: the enemy SHIPS.SHI[enemy_ship_type]'s bytes, each slot
// with an item its ITEMS.ITM record with both fired counters -10, flags | 40h and ac_magic the
// durability byte, an empty slot id 0 and the save's other bytes; weapons the save's bytes; speed,
// maneuver, hull and maneuver_base from the game block's copies; the heading dot (E1h, 1Eh).
static bool enemy_model(uint8_t *gsf)
{
    size_t shi_n = 0;
    size_t itm_n = 0;
    uint8_t *shi = art_load("SHIPS.SHI", &shi_n);
    uint8_t *itm = art_load("ITEMS.ITM", &itm_n);
    size_t type = gsf[GSF_ENEMY_SHIP_TYPE];
    bool ok = shi != NULL && itm != NULL && (type + 1) * SHIP_SIZE <= shi_n;
    uint8_t *rec = gsf + GSF_ENEMY;
    uint8_t weapons[4];
    memcpy(weapons, rec + SR_WEAPONS, sizeof weapons);
    if (ok) {
        memcpy(rec, shi + type * SHIP_SIZE, SHIP_SIZE);
    }
    for (int s = 0; ok && s < WEAPON_SLOTS; s++) {
        int item = le16(rec + SR_SLOTS + s * SR_SLOT_SIZE);
        uint8_t *it = gsf + GSF_ENEMY_ITEMS + (size_t)s * ITEM_SIZE;
        if (item == 0) {
            put16(it + IT_ID, 0);
            continue;
        }
        ok = item > 0 && (size_t)(item + 1) * ITEM_SIZE <= itm_n;
        if (ok) {
            memcpy(it, itm + (size_t)item * ITEM_SIZE, ITEM_SIZE);
            it[IT_FIRED_SEC] = 0xF6;
            it[IT_FIRED_MIN] = 0xF6;
            it[IT_FLAGS] = (uint8_t)(it[IT_FLAGS] | 0x40u);
            it[IT_AC_MAGIC] = it[IT_DURABILITY];
        }
    }
    memcpy(rec + SR_WEAPONS, weapons, sizeof weapons);
    rec[SR_SPEED] = gsf[GSF_ENEMY_SPEED];
    rec[SR_MANEUVER] = gsf[GSF_ENEMY_MANEUVER];
    memcpy(rec + SR_HULL, gsf + GSF_ENEMY_HULL, 2);
    rec[SR_MANEUVER_BASE] = gsf[GSF_ENEMY_MANEUVER];
    put16(gsf + GSF_HEADING_DOT, 0xE1);
    put16(gsf + GSF_HEADING_DOT + 2, 0x1E);
    host_free(shi);
    host_free(itm);
    if (!ok) {
        fprintf(stderr, "the enemy's model: SHIPS.SHI or ITEMS.ITM lacks a record\n");
    }
    return ok;
}

// [DR-1.0.1 #226] The sandbox's ART/<name>.MSH equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    char file[REL_LEN];
    snprintf(file, sizeof file, "%s.MSH", name);
    size_t n = 0;
    uint8_t *b = art_load(file, &n);
    bool ok = img != NULL && b != NULL && memcmp(img, b, n) == 0;
    if (!ok) {
        fprintf(stderr, "%s: no block or the block differs\n", name);
    }
    host_free(b);
    return ok;
}

// [DR-1.0.1 #226] at_otc's load (CP_226 §4 RT-14; GD-1.0.1 AC-25): the enemy's hull 15, speed 3,
// maneuver and maneuver_base 5, weapons its save's bytes and weapons_items its items; [0]-[8]
// SHP5S0-SHP5S8; the combat buttons after the panel; the dot (225, 30); with crew, all 144 enemy
// crew entries crew's.
static bool enemy_loaded(const int16_t *crew)
{
    const SHIP *e = &g_world.game.enemy;
    bool ok = e->hull == 15 && e->speed == 3 && e->maneuver == 5 && e->maneuver_base == 5 &&
              e->weapons == ENEMY_WEAPONS_OTC && e->weapons_items == g_world.game.enemy_weapons;
    if (!ok) {
        fprintf(stderr, "the enemy: hull %d, speed %d, maneuver %d/%d, weapons %08X\n", e->hull,
                e->speed, e->maneuver, e->maneuver_base, (unsigned)e->weapons);
    }
    for (int i = 0; i < IMAGES; i++) {
        char name[16];
        snprintf(name, sizeof name, "SHP5S%d", i);
        ok = image_is(g_sf3.enemy_ship_images[i], name) && ok;
    }
    if (g_panel_last_button == NULL || g_panel_last_button->next != g_sf3.combat_buttons ||
        g_world.heading_dot.x != 225 || g_world.heading_dot.y != 30) {
        fprintf(stderr, "the panel: chain or dot (%d, %d)\n", g_world.heading_dot.x,
                g_world.heading_dot.y);
        ok = false;
    }
    for (int i = 0; crew != NULL && i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        if (g_world.enemy_crew_hp[i] != crew[i]) {
            fprintf(stderr, "enemy crew entry %d is %d, expected %d\n", i, g_world.enemy_crew_hp[i],
                    crew[i]);
            ok = false;
            break;
        }
    }
    return ok;
}

// RT (a)-(g) for the save base in src_dir: L log bytes, ship.weapons the bytes weapons.
// [DR-1.0.1 #226] The case's folder name, the source's files src_base.*, the save save_base; enemy:
// on the installation with the panel (enemy_ready), the load checked by enemy_loaded and the save's
// .GSF expected as enemy_model gives it; crew as set_up's.
static bool round_trip(const char *src_dir, const char *name, const char *src_base,
                       const char *save_base, size_t log, uint32_t weapons, bool enemy,
                       const int16_t *crew)
{
    const char *base = name;
    char save[PATH_LEN];
    char current[PATH_LEN];
    Source src;
    memset(&src, 0, sizeof src);
    if (!start()) {
        fprintf(stderr, "%s: the modules cannot start\n", base);
        return false;
    }
    if (!set_up(src_dir, name, src_base, save_base, log, crew, &src, save, current) ||
        (enemy && !enemy_ready())) {
        source_free(&src);
        return false;
    }
    // [DR-1.0.1 #226] The expected .GSF of the save RT.
    static uint8_t gsf_want[GSF_BYTES];
    memcpy(gsf_want, src.b[0], GSF_BYTES);
    if (enemy && !enemy_model(gsf_want)) {
        source_free(&src);
        return false;
    }

    // (b) The load, from a dialog's buffer, over world_reset's zeros.
    char b90[B90_SIZE];
    memset(b90, 0, sizeof b90);
    snprintf(b90, sizeof b90, "C:\\SPELLJAM\\%s.gsf", save_base);
    int16_t r = load_game(b90);
    if (r != 0) {
        fprintf(stderr, "%s: load_game gave %d\n", base, r);
        source_free(&src);
        return false;
    }
    bool ok = !enemy || enemy_loaded(crew); // [DR-1.0.1 #226]
    if (g_world.game.ship.party != SHIP_PARTY || g_world.game.ship.weapons != weapons) {
        fprintf(stderr, "%s: ship.party %08X, ship.weapons %08X; expected %08X, %08X\n", base,
                (unsigned)g_world.game.ship.party, (unsigned)g_world.game.ship.weapons,
                (unsigned)SHIP_PARTY, (unsigned)weapons);
        ok = false;
    }
    if (g_world.game.ship.weapons_items != g_world.game.weapons) {
        fprintf(stderr, "%s: ship.weapons_items is not the game block's weapons\n", base);
        ok = false;
    }
    if (g_party.sailor_count != SAILORS) {
        fprintf(stderr, "%s: sailor_count %d, expected %d\n", base, g_party.sailor_count, SAILORS);
        ok = false;
    }

    // (c) The current game: exactly the eleven state files, CAPLOG.LOG of L bytes.
    ok = folder_holds(current, state_files, COUNT(state_files)) && ok;
    char path[PATH_LEN];
    uint64_t log_n = 0;
    join(path, current, "CAPLOG.LOG");
    if (host_path_kind(path, &log_n) != HOST_PATH_FILE || log_n != log) {
        fprintf(stderr, "%s: CAPLOG.LOG missing or %llu bytes, expected %zu\n", base,
                (unsigned long long)log_n, log);
        ok = false;
    }

    // (d) The save under another name, DEFAULT.NAM settled first (§8's rule).
    if (!settle(save, "DEFAULT.NAM")) {
        source_free(&src);
        return false;
    }
    memset(b90, 0, sizeof b90);
    snprintf(b90, sizeof b90, "C:\\SPELLJAM\\RT.gsf");
    r = save_game(b90);
    if (r != 0) {
        fprintf(stderr, "%s: save_game gave %d\n", base, r);
        ok = false;
    }
    if (persist_test_refused() != 0) {
        fprintf(stderr, "%s: %d refused calls\n", base, persist_test_refused());
        ok = false;
    }

    // (e) AC-25, AD-11: the three files back byte for byte, [DR-1.0.1 #184] as RT_save.sav's
    // sections, then written out for tools.round_trip_check; [DR-1.0.1 #226] the .GSF gsf_want.
    char out[PATH_LEN];
    char case_root[PATH_LEN];
    snprintf(case_root, sizeof case_root, "%s/%s", SCRATCH, name);
    join(out, case_root, "out");
    ok = rt_file_is(save, out, &src, gsf_want, crew) && ok;

    // (f) PD-13.
    uint8_t nam[PERSIST_NAM_SIZE];
    rt_nam(nam);
    ok = file_is(save, "DEFAULT.NAM", nam, sizeof nam) && ok;

    // (g) The save folder: [DR-1.0.1 #184] the source's file, RT's and DEFAULT.NAM, nothing more.
    char file[REL_LEN];
    snprintf(file, sizeof file, "%s_save.sav", save_base);
    const char *const want[3] = {file, "RT_save.sav", "DEFAULT.NAM"};
    ok = folder_holds(save, want, COUNT(want)) && ok;
    source_free(&src);
    return ok;
}
// ------------------------------------------------------------------------------------ the cases

#define SANDBOX(base, log)                                                                         \
    UTEST(round_trip, base)                                                                        \
    {                                                                                              \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the sandbox's saves are missing");             \
        }                                                                                          \
        EXPECT_TRUE(                                                                               \
            round_trip(game_dir(), #base, #base, #base, log, WEAPONS_SANDBOX, false, NULL));       \
    }

// As persist.codec's TRACES_NEEDED("p704").
#define P7(run, base, log)                                                                         \
    UTEST(round_trip, base)                                                                        \
    {                                                                                              \
        if (!folder_exists(P704)) {                                                                \
            UTEST_SKIP("SJ_decomp's p704 is missing: the oracle cases need the original's "        \
                       "runs (gitignored scratch of SJ_decomp)");                                  \
        }                                                                                          \
        EXPECT_TRUE(round_trip(P704 "/" run "/after", #base, #base, #base, log, WEAPONS_P704,      \
                               false, NULL));                                                      \
    }

// RT-1-RT-7: the sandbox's saves (S7: P4.11's save made after loading S3); the logs of S5 and S6
// hold 35 bytes. tests/round_trip_check.cmake lists these thirteen cases too.
SANDBOX(S1, 0)
SANDBOX(S2, 0)
SANDBOX(S3, 0)
SANDBOX(S4, 0)
SANDBOX(S5, 35)
SANDBOX(S6, 35)
SANDBOX(S7, 0)

// RT-8-RT-13: P7.04's saves; P704BB's log holds 35 bytes.
P7("p704_buy", P704BA, 0)
P7("p704_buy", P704BB, 35)
P7("p704_crew", P704CA, 0)
P7("p704_crew", P704CB, 0)
P7("p704_travel", P704TA, 0)
P7("p704_travel", P704TB, 0)

// [DR-1.0.1 #226] RT-14 and RT-15: P7.01's at_otc snapshot (in a fight with an enemy ship of type
// 6, not docking; its log empty; ship.weapons P7's bytes) as the save OTC, each skipped without the
// installation or the snapshot. tests/round_trip_check.cmake lists AT_OTC, not AT_OTC_ECHP.
#define OTC_NEEDED()                                                                               \
    do {                                                                                           \
        if (game_dir() == NULL || !folder_exists(AT_OTC)) {                                        \
            UTEST_SKIP("SJPORT_GAME_DIR or SJ_decomp's traces/p701/grapple_loot/at_otc is "        \
                       "missing: the case needs the sandbox's files and the original's snapshot"); \
        }                                                                                          \
    } while (0)

UTEST(round_trip, AT_OTC)
{
    OTC_NEEDED();
    EXPECT_TRUE(round_trip(AT_OTC, "AT_OTC", "TEMP", "OTC", 0, WEAPONS_P704, true, NULL));
}

// RT-15: all 144 enemy crew entries distinct (TA-1.0.1.7 §4.3; seam 6): 0-119 in the .GSF copy at
// game +02E2 (the last, 119, negative), 120-143 through ECHP.
UTEST(round_trip, AT_OTC_ECHP)
{
    OTC_NEEDED();
    static int16_t crew[WORLD_ENEMY_CREW_HP_SLOTS];
    for (int i = 0; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        crew[i] = (int16_t)(0x0100 + i);
    }
    crew[WORLD_GSF_ENEMY_CREW_HP - 1] = -2;
    EXPECT_TRUE(round_trip(AT_OTC, "AT_OTC_ECHP", "TEMP", "OTC", 0, WEAPONS_P704, true, crew));
}

UTEST_STATE();

// A real box waits for OK: a fatal path needs SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_round_trip: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
