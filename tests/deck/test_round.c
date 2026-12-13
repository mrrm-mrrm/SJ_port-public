// [DR-1.0.1 #310] [DR-1.0.1 #321] deck.round (TA-1.0.1.10 §4.1, §4.2, §4.6, §4.11, §8, AD-4, AD-12,
// AD-13, AD-17; GD-1.0.1 RL-1, PD-34, PD-35, PD-63, PD-88; coding plan CP_310 §4): game/deck's
// round's end, combat_negotiate, combat_prefs_screen, combat_disengage_roll, combat_main_button,
// combat_walk_button, condition_times_out, char_combat_ac_update, crew_file_ac_update,
// crew_file_round_update, combat_figures_recount and combat_round_end (SJ_decomp src/otc/OVL03.c;
// docs/game/otc-fight.md "Part 3 (P5.63): the panels and the round's end", "Quirks (P5.63)"), and
// the walk's own round through combat_loop.
//
// Every case starts from the program images ([maintenance #389] no hook), in a scratch folder of
// the test's own: BOARD.CRW (40 records, record 0 "HERO", the others "M<k>", the player's) and
// OPCREW.CRW (its count word 40, then 40 records "E<k>", the computer's) in the hand-off store,
// opened 'c' as combat_init opens them; OPOH.MSH in the installation, and for the preferences
// PREF.BTN, SETDIF.BTN and CMBTDEL.BTN as test_prefs.c writes them (one more PREF button of another
// group); in virtual time on the fixed clock with combat_tick_handler and a time observer, which
// puts ring records or calls a case's function at set times; on a 320 x 200 buffer with no erase
// buffer, a 13 x 13 level of visible floor (level 1, deck 1, area 1), the identity font of
// test_panel.c, the figures' icon library, BWOOD, the main buttons (14h, 17h, 1Ah, 1Bh, 1Eh, 1Fh,
// 20h, group 100), the walk's ('W', 28h) and the parley's (14h-19h, 'P'-'U'). [DR-1.0.1 #314] The
// target panel's (TARGET.BTN's 14h-1Eh as deck.target builds them) too, for T-5.3's real ATTACK,
// VIEW, QUICK, HEAL and TURN UNDEAD. The message boxes are seen by their EV_MESSAGE_BOX events;
// [DR-1.0.1 #345] game_over's request to SJ is caught in a landing (test_ai.c's
// game_over_requested; CP_345 D-4), its case DR-20b on the sandbox (SJPORT_GAME_DIR: the fonts,
// NEBULA1.PCX, DEFOH0.MSH; skipped without it). The expected values come from the test's own
// models: the coding plan's arithmetic (CP_310 C-2), the original's tables (DGROUP 0672, 0678,
// 068B), Borland's generator (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh) and the test's own
// records through world_character_write; nothing expected is computed by src/game/deck. The rule
// functions run on a local OtcState and stream, g_otc's bytes and g_rand compared before and after.
// [DR-1.0.1 #313] combat_item_read is T-5.2's real read (CP_313 §4): the armour rows read a scratch
// ITEMS.ITM of RINGs (type 2) whose ac_base 1, 2, 4, ... tell which entries were read; with no
// ITEMS.ITM open (items_file NULL) every item reads as zeros, type 0; PD-35's both sides and the
// boots' and shield's rows are deck.items' (CP_310 Appendix A). [DR-1.0.1 #321] T-7.3's real parley
// handlers past combat_negotiate in DR-15, each key with its level sums, stream and answer (CP_321
// D-7).
//
// Built a second time with DECK_ROUND_EXITS as test_deck_round_exits, whose round_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] RO-1-RO-3 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376 §4,
// D-4): the call hook's record, set by start, holds every call Mel reports. With Mel down and the
// music on, the scene's combat_tick_handler replays g_otc.song at each tick, as the original, so
// these rows count calls: the won switch's stop and song 7 with the music on, none off (DR-21);
// the preferences' MUSIC toggles with no stop, as OVL03:0187 (DR-16, DR-17).
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #376]
#include "audio/audio.h"
#include "audio/audio_test.h"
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
#include "engine/util/util.h"
#include "game/deck/deck.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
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
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// The screen, the level, a tile, the time unit, the crew files, figures_max with no crew counts,
// the icon library, the view's place of cell (x, y), a deck map's slot table, header and cell.
enum {
    SW = 320,
    SH = 200,
    LW = 13,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    MS = 1000000,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 20,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    WALKER_ICON = 5,
    VIEW_X = 2,
    VIEW_Y = 2,
    DNG_TABLE = 256 * 4,
    DNG_HEADER = 22,
    DNG_CELL = 3
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ---------------------------------------------------------------------- the time observer

typedef enum { A_REC, A_CALL } ActionKind;

typedef struct Action {
    uint64_t at;
    void (*fn)(void);
    ActionKind kind;
    int16_t type, code, x, y;
    bool done;
} Action;

static Action acts[24];
static int acts_n;

// A ring record as the writers make it, g_mouse set for a mouse type (test_dialogs.c's).
static void ring_put(int16_t type, int16_t code, int16_t x, int16_t y)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    memset(ev, 0, sizeof *ev);
    ev->type = type;
    ev->code = code;
    ev->x = x;
    ev->y = y;
    if (type >= 2 && type <= 5) {
        g_mouse_x = x;
        g_mouse_y = y;
    }
    if (g_input_count < 49) {
        g_input_count++;
    }
    g_input_head = (int16_t)((g_input_head + 1) % 50);
}

// [DR-1.0.1 #313] each_fn runs at every observer call (CP_313 §4).
static void (*each_fn)(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    if (each_fn != NULL) {
        each_fn();
    }
    for (int i = 0; i < acts_n; i++) {
        Action *a = &acts[i];
        if (a->done || a->at > now) {
            continue;
        }
        a->done = true;
        if (a->kind == A_REC) {
            ring_put(a->type, a->code, a->x, a->y);
        } else {
            a->fn();
        }
    }
}

// ------------------------------------------------------------------------------ the fixture

static DRAWBUF *tgt;
static FONT *font;
static OML_LEVEL lvl;
static OML_CELL cells[LW * LW];
static uint8_t tiles[TILES * TILE];
static uint8_t bwood[9 + 16];
static uint8_t mask_shape[TILE];
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static uint8_t opoh[9 + 60];
static FIGURE *figs;
static COMBAT_ORDER *order;
static CHARACTER hero;

// The identity font: rows the code, the lower half shifted left by 4; height 6, advance 6, the
// space's 2 (test_panel.c's).
static FONT *font_make(void)
{
    enum { HEIGHT = 6 };
    uint8_t *b = calloc(98 + (size_t)96 * HEIGHT, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = HEIGHT;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = i == 0 ? 1 : 5;
        for (int r = 0; r < HEIGHT; r++) {
            b[98 + (size_t)i * HEIGHT + (size_t)r] =
                (uint8_t)(r < HEIGHT / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

// A type-0 MSH of w x h at p, pixel i base + i % 61.
static void msh_put(uint8_t *p, int w, int h, uint8_t base)
{
    memset(p, 0, 9);
    put_le16(p + 4, (uint16_t)w);
    put_le16(p + 6, (uint16_t)h);
    for (int i = 0; i < w * h; i++) {
        p[9 + i] = (uint8_t)(base + i % 61);
    }
}

// The icon library (LIB.md): slot k's u32 offset, its 4 bytes, then frames 0-3 of 24 x 24, type
// 0, base 40 * k + 10 * f + 1, so every pixel is nonzero and slot k's first pixel is that base.
static void icons_make(void)
{
    for (int k = 0; k < ICON_SLOTS; k++) {
        uint32_t off = ICON_SLOTS * 4 + (uint32_t)k * ICON_ENTRY;
        icons[k * 4] = (uint8_t)off;
        icons[k * 4 + 1] = (uint8_t)(off >> 8);
        icons[k * 4 + 2] = 0;
        icons[k * 4 + 3] = 0;
        memset(icons + off, 0, 4);
        for (int f = 0; f < 4; f++) {
            msh_put(icons + off + 4 + (size_t)f * TILE, PIX, PIX, (uint8_t)(40 * k + 10 * f + 1));
        }
    }
}

// [DR-1.0.1 #376] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_376 D-1, CP_375 D-1):
// every call Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start
// clears it and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown",
// "play <n>", "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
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

#ifndef DECK_ROUND_EXITS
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

// [DR-1.0.1 #376] The kept calls of kind with number (for a play or a sound; else 0), as
// tests/title/test_menu.c's; -1 when the record did not fit.
static int rec_count(AudioCallKind kind, int number)
{
    int n = 0;
    for (int i = 0; i < g_rec_n && i < REC_MAX; i++) {
        n += g_rec[i].kind == kind && g_rec[i].number == number;
    }
    return g_rec_n <= REC_MAX ? n : -1;
}
#endif

// [maintenance #389]
// Every module the functions touch at its program image; leaf's scratch folder
// with an empty installation, the save folder and the current game, the places set.
static bool start(const char *leaf)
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
    util_reset();
    deck_reset();
    rec_start(); // [DR-1.0.1 #376]
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(save_dir, sizeof save_dir, "%s/save", root);
    snprintf(current, sizeof current, "%s/current", root);
    if (!host_remove_tree(root) || !host_make_dirs(game) || !host_make_dirs(save_dir) ||
        !host_make_dirs(current)) {
        return false;
    }
    FilesPlaces places = {save_dir, current};
    files_set_places(&places);
    return content_set_installation(game);
}

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name HERO for 'M' 0, else "<p><k>";
// hp 10, hp_max 60, move 5, level 1, class 4, race 0; ai 1 for 'E'; no condition.
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    if (p == 'M' && k == 0) {
        snprintf(c->name, sizeof c->name, "HERO");
    } else {
        snprintf(c->name, sizeof c->name, "%c%d", p, k);
    }
    c->hp = 10;
    c->hp_max = 60;
    c->move = 5;
    c->level = 1;
    c->class_bits = 4;
    c->ai = (uint8_t)(p == 'E' ? 1 : 0);
}

// A crew file in the hand-off store: an optional count word, then CREW_N records.
static bool crew_file_make(const char *name, char p, bool count)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return false;
    }
    bool ok = true;
    if (count) {
        const uint8_t word[2] = {CREW_N & 0xFF, CREW_N >> 8};
        ok = file_write(f, word, 2) == 2;
    }
    uint8_t rec[REC];
    for (int k = 0; ok && k < CREW_N; k++) {
        CHARACTER c;
        record_make(p, k, &c);
        world_character_write(&c, rec);
        ok = file_write(f, rec, REC) == REC;
    }
    file_close(f);
    return ok;
}

// Record k of side's crew file rewritten in place.
static bool rec_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at = (int32_t)k * REC + (side == 0 ? 0 : 2);
    return f != NULL && file_seek(f, at, 0) == 0 && file_write(f, rec, REC) == REC;
}

// Record k of side's file as record_make made it, changed by the caller, then rec_put.
static CHARACTER rec_of(int side, int k)
{
    CHARACTER c;
    record_make(side == 0 ? 'M' : 'E', k, &c);
    return c;
}

// name in the scratch installation (content_set_installation again to see it).
static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, bytes, n);
}

// A chain of buttons: ids, group, hotkeys.
static GADGET *chain_make(const int16_t *ids, int n, int16_t group, const char *keys)
{
    GADGET *head = NULL;
    GADGET **tail = &head;
    for (int k = 0; k < n; k++) {
        char label[3] = {'^', keys[k], '\0'};
        GADGET *g = gui_button_create(ids[k], group, (int16_t)(190 + 20 * (k % 6)),
                                      (int16_t)(20 + 12 * (k / 6)), 18, 10, keys[k], label);
        *tail = g;
        tail = &g->next;
    }
    return head;
}

// Figure i: ours, its member record i, alive and able, 1 x 1 at (x, y) on level 1, deck 1, icon
// i % 5.
static void fig_put(int i, int x, int y)
{
    FIGURE *f = &figs[i];
    memset(f, 0, sizeof *f);
    f->first = (uint8_t)i;
    f->members = 1;
    f->alive = 1;
    f->able = 1;
    f->pos.deck = 1;
    f->pos.level = 1;
    f->pos.x = (int16_t)x;
    f->pos.y = (int16_t)y;
    f->pos.width = 1;
    f->pos.height = 1;
    f->pos.icon = (uint8_t)(i % 5);
}

#ifndef DECK_ROUND_EXITS
// The message boxes the cases see (gui_message_box's events), the last one's text.
static int box_n;
static char box_text[260];
// [DR-1.0.1 #326] The last box's OK button place (gui_message_box's dx, dy: 0, 0 at (144, 100)).
static int16_t box_x1, box_y1;

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX) {
        box_n++;
        snprintf(box_text, sizeof box_text, "%s", ev->text != NULL ? ev->text : "");
        box_x1 = g_gui_bounds_x1;
        box_y1 = g_gui_bounds_y1;
    }
}
#endif

// The scene: start(leaf); the target (no erase buffer) current and cleared; the font; the level of
// visible floor (tile 0, flags 4, area 1); the tile, icon and BWOOD images; the view; the crew
// files opened; OPOH.MSH; the three chains, the panel the main one; the figures' block zeroed and
// nfig figures (figure 0 at (5, 5), figure i > 0 at (1 + (i - 1) % 10, 10 + (i - 1) / 10)), the
// order entry i figure i, order_pos 0, the active figure 0's position with no active record; phase
// 1; the walker on (5, 5); g_party's records zeroed; combat_delay 0, no sound, music, bars or
// button animations; virtual time from 0 with the observer and combat_tick_handler.
static bool scene(const char *leaf, int nfig)
{
    if (!start(leaf)) {
        return false;
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(SW, SH, 0, 0x4B, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    memset(tgt->bits, 0, (size_t)SW * SH);
    g_otc.drawbuf = tgt;
    if (font == NULL) {
        font = font_make();
    }
    g_font = font;
    g_font_tiny = font;
    g_font_normal = font;
    g_font_large = font;
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = LW;
    lvl.h.height = LW;
    for (int i = 0; i < LW * LW; i++) {
        cells[i].tile = 0;
        cells[i].flags = 0x04;
        cells[i].area = 1;
    }
    lvl.cells = cells;
    for (int t = 0; t < TILES; t++) {
        msh_put(tiles + (size_t)t * TILE, PIX, PIX, (uint8_t)(200 + t));
    }
    msh_put(bwood, 4, 4, 0x60);
    icons_make();
    g_otc.map = &lvl;
    g_otc.tile_lib = tiles;
    g_otc.dress_lib = tiles;
    g_otc.tnm_lib = tiles;
    g_otc.icon_lib = icons;
    g_otc.mask_shape = mask_shape;
    g_otc.bwood = bwood;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    g_otc.view_cell = VIEW_Y * LW + VIEW_X;
    g_otc.view_row = 3;
    g_otc.view_col = 3;
    g_otc.margin = 2;
    g_otc.level = 1;
    g_otc.deck = 1;
    if (!crew_file_make("BOARD.CRW", 'M', false) || !crew_file_make("OPCREW.CRW", 'E', true)) {
        return false;
    }
    g_otc.board_file = file_open("board.crw", "c");
    g_otc.opcrew_file = file_open("opcrew.crw", "c");
    msh_put(opoh, 10, 6, 0x80);
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL ||
        !inst_put("OPOH.MSH", opoh, sizeof opoh) || !content_set_installation(game)) {
        return false;
    }
    static const int16_t main_ids[7] = {0x14, 0x17, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    static const int16_t walk_ids[1] = {0x28};
    static const int16_t parley_ids[6] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19};
    g_otc.main_buttons = chain_make(main_ids, 7, 100, "XKABCDE");
    g_otc.walk_buttons = chain_make(walk_ids, 1, 0x67, "W");
    g_otc.parley_buttons = chain_make(parley_ids, 6, 0x65, "PQRSTU");
    // [DR-1.0.1 #314] TARGET.BTN's chain as deck.target builds it (CP_314 §4).
    static const int16_t target_ids[12] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                           0x1A, 0x1B, 0x1C, 0x1D, 0x13, 0x1E};
    g_otc.target_buttons = chain_make(target_ids, 12, 100, "789456123XQZ");
    g_otc.panel = g_otc.main_buttons;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    memset(figs, 0, FMAX * sizeof(FIGURE));
    memset(order, 0, FMAX * sizeof(COMBAT_ORDER));
    for (int i = 0; i < nfig; i++) {
        fig_put(i, i == 0 ? 5 : 1 + (i - 1) % 10, i == 0 ? 5 : 10 + (i - 1) / 10);
        order[i].figure = (uint8_t)i;
    }
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = (int16_t)nfig;
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    g_otc.active = NULL;
    g_otc.phase = 1;
    g_otc.walker.deck = 1;
    g_otc.walker.level = 1;
    g_otc.walker.x = 5;
    g_otc.walker.y = 5;
    g_otc.walker.width = 1;
    g_otc.walker.height = 1;
    g_otc.walker.icon = WALKER_ICON;
    memset(g_party.crew, 0, sizeof g_party.crew);
    memset(&hero, 0, sizeof hero);
    snprintf(hero.name, sizeof hero.name, "HERO");
    hero.hp = 10;
    hero.hp_max = 60;
    hero.move = 5;
    hero.ac_bonus = 3;
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    acts_n = 0;
    each_fn = NULL; // [DR-1.0.1 #313]
#ifndef DECK_ROUND_EXITS
    box_n = 0;
    box_text[0] = '\0';
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
#endif
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
    timer_set_tick_handler(combat_tick_handler);
    return true;
}

// The crew update's item lists: none readied, for records with no item id.
static COMBAT_ITEM none_items[16];
static COMBAT_ITEM *none_list[4] = {none_items, none_items, none_items, none_items};

#ifdef DECK_ROUND_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// A record name of 26 bytes without a NUL.
static void name_unended(CHARACTER *c) { memset(c->name, 'A', sizeof c->name); }

// DRX-1: AD-12 (c): BOARD.CRW's record 0 with WIS 21, past the table's 21 entries.
UTEST(round_exit, DRX_1_wis_21)
{
    (void)utest_result;
    if (!scene("drx1", 1)) {
        exit(98);
    }
    CHARACTER c = rec_of(0, 0);
    c.abilities[2] = 21;
    if (!rec_put(0, 0, &c)) {
        exit(98);
    }
    marker("DRX-1");
    crew_file_round_update(&g_otc, g_otc.board_file, 0, none_list, 1);
    returned();
}

// DRX-2: DEFEND, the active record's name without a NUL.
UTEST(round_exit, DRX_2_defend_name)
{
    (void)utest_result;
    if (!scene("drx2", 1)) {
        exit(98);
    }
    name_unended(&hero);
    g_otc.active = &hero;
    GUI_RESULT r = {0x15, 100};
    marker("DRX-2");
    combat_main_button(&r);
    returned();
}

// DRX-3: GUARD, the active record's name without a NUL.
UTEST(round_exit, DRX_3_guard_name)
{
    (void)utest_result;
    if (!scene("drx3", 1)) {
        exit(98);
    }
    name_unended(&hero);
    g_otc.active = &hero;
    GUI_RESULT r = {0x20, 100};
    marker("DRX-3");
    combat_main_button(&r);
    returned();
}

// DRX-4: GUARD, the order's entry 0 with figure byte 20 (figures_max 20).
UTEST(round_exit, DRX_4_guard_figure_20)
{
    (void)utest_result;
    if (!scene("drx4", 1)) {
        exit(98);
    }
    g_otc.active = &hero;
    order[0].figure = 20;
    GUI_RESULT r = {0x20, 100};
    marker("DRX-4");
    combat_main_button(&r);
    returned();
}

// DRX-5: FLEE's roll with the active at (0, -1): the cell index -13.
UTEST(round_exit, DRX_5_cell_minus_13)
{
    (void)utest_result;
    if (!scene("drx5", 2)) {
        exit(98);
    }
    figs[1].side = 1;
    figs[0].pos.x = 0;
    figs[0].pos.y = -1;
    marker("DRX-5");
    (void)combat_disengage_roll(&g_otc, &g_rand);
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

static Action *act_at_ns(uint64_t at, ActionKind kind)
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

// A key (type 6, its code) at ms milliseconds of virtual time.
static void key_at(int ms, int16_t code)
{
    Action *a = act_at_ns((uint64_t)ms * MS, A_REC);
    a->type = 6;
    a->code = code;
}

// A key ms milliseconds after now.
static void key_in(int ms, int16_t code)
{
    Action *a = act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_REC);
    a->type = 6;
    a->code = code;
}

// A mouse record (press 3, release 2, right release 4) at (x, y) ms milliseconds after now.
static void mouse_in(int ms, int16_t type, int16_t x, int16_t y)
{
    Action *a = act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_REC);
    a->type = type;
    a->code = 1;
    a->x = x;
    a->y = y;
}

// fn at ms milliseconds of virtual time.
static void call_at(int ms, void (*fn)(void)) { act_at_ns((uint64_t)ms * MS, A_CALL)->fn = fn; }

// fn ms milliseconds after now.
static void call_in(int ms, void (*fn)(void))
{
    act_at_ns(host_time_ns() + (uint64_t)ms * MS, A_CALL)->fn = fn;
}

static void quit_now(void) { g_otc.quit = 1; }

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

static uint32_t m_after(uint32_t seed, int n)
{
    for (int i = 0; i < n; i++) {
        (void)m_draw(&seed);
    }
    return seed;
}

// A seed whose first draw x sides / 8000h is target.
static uint16_t seed_for(int target, int sides)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        if ((int32_t)m_draw(&m) * sides / 0x8000 == target) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// Condition slot k of c: code, duration.
static void cond_put(CHARACTER *c, int k, uint8_t code, uint8_t duration)
{
    c->conditions[k].code = code;
    c->conditions[k].duration = duration;
}

// The cell (x, y) of the level.
static OML_CELL *at(int x, int y) { return &cells[y * LW + x]; }

// Button id of the main chain enabled (1), disabled (0), missing (-1).
static int enabled(int16_t id)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            return (int)(g->state & 1);
        }
    }
    return -1;
}

static void enable_set(int16_t id, bool on)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            g->state = (uint16_t)(on ? g->state | 1 : g->state & ~1u);
        }
    }
}

// The message box's line k holds text in color: each pixel of the identity font's text at (11,
// 159 + 7k) is color (test_panel.c's font model), and the text has pixels.
static bool line_is(int k, const char *text, uint8_t color)
{
    int x = 11;
    int y = 159 + 7 * k;
    long pixels = 0;
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int c = 0; c < 8; c++) {
                if ((bits & (0x80 >> c)) == 0 || x + c >= SW) {
                    continue;
                }
                pixels++;
                if (tgt->bits[(y + r) * SW + x + c] != color) {
                    return false;
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    return pixels > 0;
}

// One of the box's five lines (msg_lines 4: lines 0-4) holds text in color.
static bool line_any(const char *text, uint8_t color)
{
    for (int k = 0; k < 5; k++) {
        if (line_is(k, text, color)) {
            return true;
        }
    }
    fprintf(stderr, "no line \"%s\" in %02X\n", text, color);
    return false;
}

// Record k of side's file through the open handle.
static CHARACTER rec_get(int side, int k)
{
    uint8_t rec[REC];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at_byte = (int32_t)k * REC + (side == 0 ? 0 : 2);
    if (file_seek(f, at_byte, 0) != 0 || file_read(f, rec, REC) != REC) {
        exit(98);
    }
    CHARACTER c;
    world_character_read(rec, &c);
    return c;
}

// The walk's scene: phase 32h, the walk's panel, the captain (the case's hero) the active one on
// the walker.
static void walk_scene(uint8_t move)
{
    g_otc.phase = 0x32;
    g_otc.panel = g_otc.walk_buttons;
    g_party.crew[0] = hero;
    g_party.crew[0].move = move;
    g_otc.active = &g_party.crew[0];
    g_otc.active_pos = &g_otc.walker;
}

// fn in a landing (test_ai.c's run_landed): true when it ended there with *code.
static bool run_landed(void (*fn)(void), int *code)
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        *code = proc_next()->exit_code;
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// [DR-1.0.1 #345] game_over's request around fn (CP_345 D-4): landed with MODULE_SJ, exit 0, no
// fatal.
static bool game_over_requested(void (*fn)(void))
{
    int code = -1;
    if (!run_landed(fn, &code) || code != 0) {
        fprintf(stderr, "not landed (code %d)\n", code);
        return false;
    }
    return proc_next()->module == MODULE_SJ && proc_last_fatal() == NULL;
}

// [DR-1.0.1 #345] The sandbox installation SJPORT_GAME_DIR, NULL when unset (CP_345 D-4).
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// ------------------------------------------------------------------------------ the models

// OTC DGROUP 0678 (SJ_decomp OVL03.c g_combat_dex_ac_adjust): the DEX entry, DEX 0-18; above 18
// the DEX-18 entry (GD-1.0.1 PD-63 as amended by #310).
static const int8_t dex_entry[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 4};

static int8_t dex_model(uint8_t dex) { return dex_entry[dex > 18 ? 18 : dex]; }

// OTC DGROUP 068B (g_wis_save_adjust): the spell save's bonus, WIS 0-20.
static const int8_t wis_entry[21] = {-6, -6, -4, -3, -2, -1, 0, 0, 0, 0, 0,
                                     0,  0,  1,  2,  3,  4,  4, 4, 5, 6};

// ------------------------------------------------------------------------------ the rule state

static OtcState ls;
static uint8_t g_before[sizeof(OtcState)];
static uint32_t rand_before;

// g_otc's bytes and g_rand kept for rule_kept; the log emptied.
static void rule_begin(void)
{
    memcpy(g_before, &g_otc, sizeof g_otc);
    rand_before = g_rand.seed;
}

static bool rule_kept(void)
{
    return memcmp(g_before, &g_otc, sizeof g_otc) == 0 && g_rand.seed == rand_before;
}

// n records at offset pre (its bytes ABh, CDh) of name in the hand-off store, opened 'c'.
static FILEOBJ *crw_open(const char *name, const CHARACTER *recs, int n, int pre)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return NULL;
    }
    static const uint8_t lead[2] = {0xAB, 0xCD};
    bool ok = pre == 0 || file_write(f, lead, (uint32_t)pre) == (uint16_t)pre;
    uint8_t rec[REC];
    for (int i = 0; ok && i < n; i++) {
        world_character_write(&recs[i], rec);
        ok = file_write(f, rec, REC) == REC;
    }
    file_close(f);
    return ok ? file_open(name, "c") : NULL;
}

// size bytes of f from 0.
static bool crw_bytes(FILEOBJ *f, uint8_t *b, uint32_t size)
{
    return file_seek(f, 0, 0) == 0 && file_read(f, b, size) == (uint16_t)size;
}

// c as record 0 of ONE.CRW, its round on ls at round r, read back into c.
static bool round_one(CHARACTER *c, int16_t r)
{
    FILEOBJ *f = crw_open("ONE.CRW", c, 1, 0);
    if (f == NULL) {
        return false;
    }
    ls.round = r;
    crew_file_round_update(&ls, f, 0, none_list, 1);
    uint8_t rec[REC];
    bool ok = file_seek(f, 0, 0) == 0 && file_read(f, rec, REC) == REC;
    file_close(f);
    world_character_read(rec, c);
    return ok;
}

// A plain record for the rule rows: hp 10 of 60, no item, no condition.
static CHARACTER plain(void)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    snprintf(c.name, sizeof c.name, "P");
    c.hp = 10;
    c.hp_max = 60;
    return c;
}

// [DR-1.0.1 #313] The armour rows' items (CP_313 §4): ITEMS.ITM, record j id j: 0-63 RINGs (type
// 2) with ac_base ring_ac(j) = 1 << (j % 7); then DA's: 64 a one-handed weapon (0Ah), 65 a
// two-handed one (traits 40h), 66 a shield (0Fh, 2 + 1), 67 boots of speed (type 2, effects[0]
// 0Eh with flag 40h), 68 an armour (9, 5 + 1), 69 a potion (0Eh, 9), 70 a second armour (9, 7),
// 71 a RING of 100, 72 one of 50 + 50; in the installation, opened as ls's items_file.
enum {
    RINGS_N = 64,
    TYPE_RING = 2,
    ID_W1 = 64,
    ID_W2,
    ID_SHIELD,
    ID_BOOTS,
    ID_ARMOUR,
    ID_POTION,
    ID_ARMOUR2,
    ID_RING100,
    ID_RING50,
    ITEMS_ALL
};

static int8_t ring_ac(int j) { return (int8_t)(1 << (j % 7)); }

static bool rings_open(void)
{
    static uint8_t b[ITEMS_ALL * ITEM_SIZE];
    for (int j = 0; j < ITEMS_ALL; j++) {
        ITEM it;
        memset(&it, 0, sizeof it);
        it.id = (int16_t)j;
        it.type = TYPE_RING;
        it.ac_base = j < RINGS_N ? ring_ac(j) : 0;
        if (j == ID_W1 || j == ID_W2) {
            it.type = 0x0A;
            it.traits = (uint8_t)(j == ID_W2 ? 0x40 : 0);
        } else if (j == ID_SHIELD) {
            it.type = 0x0F;
            it.ac_base = 2;
            it.ac_magic = 1;
        } else if (j == ID_BOOTS) {
            it.effects[0].effect = 0x0E;
            it.effects[0].flags = 0x40;
        } else if (j == ID_ARMOUR || j == ID_ARMOUR2) {
            it.type = 9;
            it.ac_base = (int8_t)(j == ID_ARMOUR ? 5 : 7);
            it.ac_magic = (int8_t)(j == ID_ARMOUR ? 1 : 0);
        } else if (j == ID_POTION) {
            it.type = 0x0E;
            it.ac_base = 9;
        } else if (j == ID_RING100) {
            it.ac_base = 100;
        } else if (j == ID_RING50) {
            it.ac_base = 50;
            it.ac_magic = 50;
        }
        world_item_write(&it, b + (size_t)j * ITEM_SIZE);
    }
    if (!inst_put("ITEMS.ITM", b, sizeof b) || !content_set_installation(game)) {
        return false;
    }
    ls.items_file = file_open("items.itm", "c");
    return ls.items_file != NULL;
}

static void rings_close(void)
{
    file_close(ls.items_file);
    ls.items_file = NULL;
}

// ------------------------------------------------------------------ DR-1-DR-10: the rule functions

// DR-1: the lasting codes (4, 5, 9, 35h, 3Bh, the table's last) give 0; any other, and 0 (the
// table's end, tested before each compare), 1.
UTEST(round, DR_1_lasting)
{
    const int16_t in[5] = {4, 5, 9, 0x35, 0x3B};
    for (int k = 0; k < 5; k++) {
        EXPECT_EQ(N(0), N(condition_times_out(in[k])));
    }
    const int16_t out[6] = {0, 3, 0x36, 0x3A, 0x3C, 0xFF};
    for (int k = 0; k < 6; k++) {
        EXPECT_EQ(N(1), N(condition_times_out(out[k])));
    }
}

static COMBAT_ITEM items_a[16];

// DR-2: ac_bonus 9 with no item id: kept, no read; a monster (race 6) with ids: kept, no read; race
// 5 with one id in slot 15 only, items[0] readied: the count's loop to slot 15, 1 entry, the DEX
// entry. [DR-1.0.1 #313] The reads seen by entry 0's RING (1) in the sum (CP_313 §4).
UTEST(round, DR_2_ac_count)
{
    ASSERT_TRUE(scene("dr2", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open()); // [DR-1.0.1 #313]
    memset(items_a, 0, sizeof items_a);
    items_a[0].flags = 0x40;
    CHARACTER c = plain();
    c.ac_bonus = 9;
    c.abilities[5] = 16;
    rule_begin();
    char_combat_ac_update(&ls, &c, items_a);
    EXPECT_EQ(N(9), N(c.ac_bonus));
    c.race = 6;
    c.item_ids[0] = 7;
    char_combat_ac_update(&ls, &c, items_a);
    EXPECT_EQ(N(9), N(c.ac_bonus));
    c.race = 5;
    c.item_ids[0] = 0;
    c.item_ids[15] = 7;
    char_combat_ac_update(&ls, &c, items_a);
    EXPECT_EQ(N(ring_ac(0) + dex_model(16)), N(c.ac_bonus));
    rings_close();
    EXPECT_TRUE(rule_kept());
}

// DR-3: ids in slots 0, 7 and 15 (count 3), items[0-3] flags 40h, 0, 40h, 40h: 2 readied entries
// below the count read (entry 2 = count - 1 read; entry 3 = count never). [DR-1.0.1 #313] Entry k
// holds RING k: the sum 1 + 4, entry 3's 8 absent (CP_313 §4).
UTEST(round, DR_3_ac_entries)
{
    ASSERT_TRUE(scene("dr3", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open()); // [DR-1.0.1 #313]
    memset(items_a, 0, sizeof items_a);
    items_a[0].flags = 0x40;
    items_a[2].flags = 0x40;
    items_a[3].flags = 0x40;
    for (int k = 0; k < 4; k++) {
        items_a[k].id = (int16_t)k;
    }
    CHARACTER c = plain();
    c.item_ids[0] = 3;
    c.item_ids[7] = 4;
    c.item_ids[15] = 5;
    c.abilities[5] = 17;
    rule_begin();
    char_combat_ac_update(&ls, &c, items_a);
    EXPECT_EQ(N(ring_ac(0) + ring_ac(2) + dex_model(17)), N(c.ac_bonus));
    rings_close();
    EXPECT_TRUE(rule_kept());
}

// DR-4: one readied item, ac_bonus 50: the DEX entry alone, DEX above 18 the DEX-18 entry (B-2).
UTEST(round, DR_4_dex)
{
    ASSERT_TRUE(scene("dr4", 0));
    memset(&ls, 0, sizeof ls);
    memset(items_a, 0, sizeof items_a);
    items_a[0].flags = 0x40;
    const uint8_t dex[11] = {0, 1, 6, 7, 13, 14, 17, 18, 19, 20, 255};
    const int want[11] = {0, -5, -1, 0, 0, 1, 4, 4, 4, 4, 4};
    rule_begin();
    for (int k = 0; k < 11; k++) {
        CHARACTER c = plain();
        c.item_ids[0] = 9;
        c.ac_bonus = 50;
        c.abilities[5] = dex[k];
        char_combat_ac_update(&ls, &c, items_a);
        EXPECT_EQ(N(want[k]), N(c.ac_bonus));
    }
    EXPECT_TRUE(rule_kept());
}

// [DR-1.0.1 #313] CP_310 Appendix A's rows (CP_313 §4): a plain record (DEX 0: entry 0) with ids in
// item_ids[0 .. n - 1] (the count n), its block's entries ids[k], readied, through
// char_combat_ac_update on ls with the scratch ITEMS.ITM; the armour class returned, c kept.
static int8_t da_run(CHARACTER *c, int n, const int16_t *ids, int entries)
{
    memset(items_a, 0, sizeof items_a);
    for (int k = 0; k < entries; k++) {
        items_a[k].id = ids[k];
        items_a[k].flags = 0x40;
    }
    for (int k = 0; k < n; k++) {
        c->item_ids[k] = (int16_t)(100 + k);
    }
    char_combat_ac_update(&ls, c, items_a);
    return c->ac_bonus;
}

static bool has_code(const CHARACTER *c, uint8_t code, uint8_t duration)
{
    for (int k = 0; k < 10; k++) {
        if (c->conditions[k].code == code && c->conditions[k].duration == duration) {
            return true;
        }
    }
    return false;
}

// DA-1, DA-2: GD-1.0.1 PD-35: a readied one-handed weapon in entry 0 and a readied shield in
// entry count - 1 (count 2): its 2 + 1 added once; the shield in entry count (count 1, the block's
// entries past it readied): not added (the original's 16-entry search would add it).
UTEST(round, DA_1_2_shield_count)
{
    ASSERT_TRUE(scene("da1", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open());
    rule_begin();
    const int16_t ids[2] = {ID_W1, ID_SHIELD};
    CHARACTER c = plain();
    EXPECT_EQ(N(3), N(da_run(&c, 2, ids, 2)));
    c = plain();
    EXPECT_EQ(N(0), N(da_run(&c, 1, ids, 2)));
    rings_close();
    EXPECT_TRUE(rule_kept());
}

// DA-3: GD §13's boots: boots of speed before the first armour: haste (1Dh) for 10 rounds, the
// armour's 6; after it: no haste; before it with slow (30h): 30h cleared, no haste.
UTEST(round, DA_3_boots)
{
    ASSERT_TRUE(scene("da3", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open());
    rule_begin();
    const int16_t before[2] = {ID_BOOTS, ID_ARMOUR};
    const int16_t after[2] = {ID_ARMOUR, ID_BOOTS};
    CHARACTER c = plain();
    EXPECT_EQ(N(6), N(da_run(&c, 2, before, 2)));
    EXPECT_TRUE(has_code(&c, 0x1D, 10));
    c = plain();
    EXPECT_EQ(N(6), N(da_run(&c, 2, after, 2)));
    EXPECT_FALSE(has_code(&c, 0x1D, 10));
    c = plain();
    cond_put(&c, 0, 0x30, 5);
    EXPECT_EQ(N(6), N(da_run(&c, 2, before, 2)));
    EXPECT_FALSE(has_code(&c, 0x30, 5));
    EXPECT_FALSE(has_code(&c, 0x1D, 10));
    rings_close();
    EXPECT_TRUE(rule_kept());
}

// DA-4: GD §13's shield: a two-handed weapon (traits 40h) with a shield: none; a shield with no
// weapon: none; pass 3 over an armour (6), a RING (2), a potion (0Eh, 9) and a second armour: 6 +
// the RING alone; RINGs of 100 and 50 + 50: the 8-bit wrap (200 as -56).
UTEST(round, DA_4_shield_pass3)
{
    ASSERT_TRUE(scene("da4", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open());
    rule_begin();
    const int16_t two[2] = {ID_W2, ID_SHIELD};
    const int16_t lone[1] = {ID_SHIELD};
    const int16_t mixed[4] = {ID_ARMOUR, 1, ID_POTION, ID_ARMOUR2};
    const int16_t wrap[2] = {ID_RING100, ID_RING50};
    CHARACTER c = plain();
    EXPECT_EQ(N(0), N(da_run(&c, 2, two, 2)));
    c = plain();
    EXPECT_EQ(N(0), N(da_run(&c, 1, lone, 1)));
    c = plain();
    EXPECT_EQ(N(6 + ring_ac(1)), N(da_run(&c, 4, mixed, 4)));
    c = plain();
    EXPECT_EQ(N(-56), N(da_run(&c, 2, wrap, 2)));
    rings_close();
    EXPECT_TRUE(rule_kept());
}

static CHARACTER recs64[64];
static COMBAT_ITEM lists64[64][1];
static COMBAT_ITEM *ptrs64[64];
static uint8_t bytes_a[64 * REC + 2];
static uint8_t bytes_b[64 * REC + 2];

// [DR-1.0.1 #313] DR-5's record i: its RING when readied, then the DEX entry, 8-bit.
static int8_t dr5_ac(int i)
{
    return (int8_t)((i % 3 == 1 ? 0 : ring_ac(i)) + dex_model((uint8_t)(i % 19)));
}

// DR-5: crew_file_ac_update: 64 records (DEX i % 19, one item id), count 64 at offset 0: each
// record's ac_bonus its DEX entry and every other byte kept, record 63 (byte 33012, past 7FFFh)
// written; [DR-1.0.1 #313] record i's entry holds RING i, readied (flag 40h) for i % 3 != 1, so
// its ring_ac(i) is in the sum (CP_313 §4). 5 records at offset 2, count 3: bytes 0-1 and records
// 3-4 unchanged, records 0-2 at 2 + i x 20Ch. Count 0: the file unchanged.
UTEST(round, DR_5_ac_files)
{
    ASSERT_TRUE(scene("dr5", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open()); // [DR-1.0.1 #313]
    for (int i = 0; i < 64; i++) {
        recs64[i] = plain();
        snprintf(recs64[i].name, sizeof recs64[i].name, "R%d", i);
        recs64[i].item_ids[3] = (int16_t)(100 + i);
        recs64[i].abilities[5] = (uint8_t)(i % 19);
        recs64[i].ac_bonus = 77;
        memset(lists64[i], 0, sizeof lists64[i]);
        lists64[i][0].flags = i % 3 == 1 ? 0 : 0x40;
        lists64[i][0].id = (int16_t)i;
        ptrs64[i] = lists64[i];
    }
    FILEOBJ *f = crw_open("AC64.CRW", recs64, 64, 0);
    ASSERT_TRUE(f != NULL);
    rule_begin();
    crew_file_ac_update(&ls, f, 64, ptrs64, 0);
    for (int i = 0; i < 64; i++) {
        uint8_t want[REC];
        uint8_t got[REC];
        CHARACTER m = recs64[i];
        m.ac_bonus = dr5_ac(i);
        world_character_write(&m, want);
        ASSERT_EQ(N(0), N(file_seek(f, (int32_t)i * REC, 0)));
        ASSERT_EQ(N(REC), N(file_read(f, got, REC)));
        EXPECT_EQ(0, memcmp(want, got, REC));
    }
    file_close(f);

    f = crw_open("AC5.CRW", recs64, 5, 2);
    ASSERT_TRUE(f != NULL);
    ASSERT_TRUE(crw_bytes(f, bytes_a, 5 * REC + 2));
    crew_file_ac_update(&ls, f, 3, ptrs64, 2);
    ASSERT_TRUE(crw_bytes(f, bytes_b, 5 * REC + 2));
    EXPECT_EQ(N(0xAB), N(bytes_b[0]));
    EXPECT_EQ(N(0xCD), N(bytes_b[1]));
    for (int i = 0; i < 3; i++) {
        uint8_t want[REC];
        CHARACTER m = recs64[i];
        m.ac_bonus = dr5_ac(i);
        world_character_write(&m, want);
        EXPECT_EQ(0, memcmp(want, bytes_b + 2 + i * REC, REC));
    }
    EXPECT_EQ(0, memcmp(bytes_a + 2 + 3 * REC, bytes_b + 2 + 3 * REC, 2 * REC));

    crew_file_ac_update(&ls, f, 0, ptrs64, 2);
    ASSERT_TRUE(crw_bytes(f, bytes_a, 5 * REC + 2));
    EXPECT_EQ(0, memcmp(bytes_a, bytes_b, 5 * REC + 2));
    file_close(f);
    rings_close();
    EXPECT_TRUE(rule_kept());
}

// DR-6: the regeneration, hp_max 60, hp 10, 33h at duration 0 (no bleeding): immunity/resistance
// 0/0 and 0/1 +0; immunity 8, 10h, 20h, 40h +1-+4, 78h +10, 8720h +3; capped at hp_max (58 with
// 40h: 60); none at hp 0 (with 8), at 1 +1; 59 to 60; 60 kept.
UTEST(round, DR_6_regeneration)
{
    ASSERT_TRUE(scene("dr6", 0));
    memset(&ls, 0, sizeof ls);
    typedef struct Row {
        uint16_t imm, res;
        int16_t hp, want;
    } Row;
    // [DR-1.0.1 #326] And 62 above hp_max kept (no regeneration from hp_max up).
    const Row rows[14] = {{0, 0, 10, 10},    {0, 1, 10, 10},      {8, 0, 10, 11},
                          {0x10, 0, 10, 12}, {0x20, 0, 10, 13},   {0x40, 0, 10, 14},
                          {0x78, 0, 10, 20}, {0x8720, 0, 10, 13}, {0x40, 0, 58, 60},
                          {8, 0, 0, 0},      {8, 0, 1, 2},        {8, 0, 59, 60},
                          {8, 0, 60, 60},    {8, 0, 62, 62}};
    rule_begin();
    for (size_t k = 0; k < COUNT(rows); k++) {
        CHARACTER c = plain();
        c.immunity = rows[k].imm;
        c.resistance = rows[k].res;
        c.hp = rows[k].hp;
        cond_put(&c, 0, 0x33, 0);
        ASSERT_TRUE(round_one(&c, 1));
        EXPECT_EQ(N(rows[k].want), N(c.hp));
    }
    EXPECT_TRUE(rule_kept());
}

// DR-7: the ten slots: (3, 2) -> (3, 1); (3, 1) -> cleared; (3, 0) kept; (4, 5) kept (lasting);
// (0, 3) -> (0, 2); slot 9 (3Ch, 1) -> cleared.
UTEST(round, DR_7_slots)
{
    ASSERT_TRUE(scene("dr7", 0));
    memset(&ls, 0, sizeof ls);
    CHARACTER c = plain();
    cond_put(&c, 0, 3, 2);
    cond_put(&c, 1, 3, 1);
    cond_put(&c, 2, 3, 0);
    cond_put(&c, 3, 4, 5);
    cond_put(&c, 4, 0, 3);
    cond_put(&c, 9, 0x3C, 1);
    rule_begin();
    ASSERT_TRUE(round_one(&c, 1));
    const uint8_t code[10] = {3, 0, 3, 4, 0, 0, 0, 0, 0, 0};
    const uint8_t dur[10] = {1, 0, 0, 5, 2, 0, 0, 0, 0, 0};
    for (int k = 0; k < 10; k++) {
        EXPECT_EQ(N(code[k]), N(c.conditions[k].code));
        EXPECT_EQ(N(dur[k]), N(c.conditions[k].duration));
    }
    EXPECT_TRUE(rule_kept());
}

// DR-8: poisoned (4) at hp -9: the duration taken once, at -10 never; with 23h at -9 once, halved;
// ill (5) at -9 on rounds 10, 9, 0, 65530 (-6 as a word): once, never, once, once; at -10 on round
// 10 never; the bleeding: hp 0 -> -1, 1 kept, -14 -> -15, -15 kept, 0 with 33h kept, 0 poisoned
// (the poison's 5, then -1). [DR-1.0.1 #313] char_condition_duration is real: the duration byte
// 5 of the lasting 4 and 5 (23h counts down to 4 first), so each row's hp is the model's: less 5
// (2 with 23h) when taken, then the bleeding (CP_313 §4).
UTEST(round, DR_8_poison_illness_bleeding)
{
    ASSERT_TRUE(scene("dr8", 0));
    memset(&ls, 0, sizeof ls);
    typedef struct Row {
        int taken;
        int16_t hp, round;
        uint8_t c0, c1;
    } Row;
    const Row rows[16] = {
        {1, -9, 1, 4, 0},   {0, -10, 1, 4, 0}, {1, -9, 1, 4, 0x23}, {1, -9, 10, 5, 0},
        {0, -9, 9, 5, 0},   {1, -9, 0, 5, 0},  {1, -9, -6, 5, 0},   {0, -10, 10, 5, 0},
        {0, 0, 1, 0, 0},    {0, 1, 1, 0, 0},   {0, -14, 1, 0, 0},   {0, -15, 1, 0, 0},
        {0, 0, 1, 0x33, 0}, {1, 0, 1, 4, 0},   {1, 5, 20, 5, 0},    {0, 5, 21, 5, 0}};
    rule_begin();
    for (size_t k = 0; k < COUNT(rows); k++) {
        CHARACTER c = plain();
        c.hp = rows[k].hp;
        cond_put(&c, 0, rows[k].c0, 5);
        cond_put(&c, 1, rows[k].c1, 5);
        ASSERT_TRUE(round_one(&c, rows[k].round));
        int16_t want = (int16_t)(rows[k].hp - (rows[k].taken == 0   ? 0
                                               : rows[k].c1 == 0x23 ? 2
                                                                    : 5));
        if (want < 1 && want > -15 && rows[k].c0 != 0x33) {
            want--;
        }
        EXPECT_EQ(N(want), N(c.hp));
    }
    EXPECT_TRUE(rule_kept());
}

// DR-9: 3 of 4 records (WIS 0, 13, 20; save_bonus 1-5; foe_bits FFFFh; one readied item, DEX 14):
// save_bonus {0, 0, 0, 0, the WIS entry}, foe_bits F7FFh, ac_bonus the DEX entry; record 3 (WIS 25,
// unread) unchanged; ls's round read, g_otc unchanged. [DR-1.0.1 #313] Record i's entry holds
// RING i, in its sum (CP_313 §4).
UTEST(round, DR_9_saves)
{
    ASSERT_TRUE(scene("dr9", 0));
    memset(&ls, 0, sizeof ls);
    ASSERT_TRUE(rings_open()); // [DR-1.0.1 #313]
    const uint8_t wis[4] = {0, 13, 20, 25};
    CHARACTER r[4];
    for (int i = 0; i < 4; i++) {
        r[i] = plain();
        r[i].abilities[2] = wis[i];
        r[i].abilities[5] = 14;
        r[i].item_ids[0] = 9;
        r[i].foe_bits = 0xFFFF;
        for (int k = 0; k < 5; k++) {
            r[i].save_bonus[k] = (uint8_t)(k + 1);
        }
        lists64[i][0].flags = 0x40;
        lists64[i][0].id = (int16_t)i;
        ptrs64[i] = lists64[i];
    }
    FILEOBJ *f = crw_open("SAVES.CRW", r, 4, 0);
    ASSERT_TRUE(f != NULL);
    ASSERT_TRUE(crw_bytes(f, bytes_a, 4 * REC));
    ls.round = 7;
    rule_begin();
    crew_file_round_update(&ls, f, 0, ptrs64, 3);
    ASSERT_TRUE(crw_bytes(f, bytes_b, 4 * REC));
    for (int i = 0; i < 3; i++) {
        CHARACTER c;
        world_character_read(bytes_b + i * REC, &c);
        for (int k = 0; k < 4; k++) {
            EXPECT_EQ(N(0), N(c.save_bonus[k]));
        }
        EXPECT_EQ(N((uint8_t)wis_entry[wis[i]]), N(c.save_bonus[4]));
        EXPECT_EQ(N(0xF7FF), N(c.foe_bits));
        EXPECT_EQ(N(ring_ac(i) + dex_model(14)), N(c.ac_bonus));
    }
    EXPECT_EQ(0, memcmp(bytes_a + 3 * REC, bytes_b + 3 * REC, REC));
    file_close(f);
    rings_close();
    EXPECT_TRUE(rule_kept());
}

static FIGURE lf[20];

// A local figure: side, (x, y) on level 1, able.
static void lfig(int i, uint8_t side, int x, int y, uint8_t able)
{
    memset(&lf[i], 0, sizeof lf[i]);
    lf[i].side = side;
    lf[i].able = able;
    lf[i].alive = 1;
    lf[i].members = 1;
    lf[i].pos.level = 1;
    lf[i].pos.deck = 1;
    lf[i].pos.x = (int16_t)x;
    lf[i].pos.y = (int16_t)y;
}

// DR-10: FLEE's roll on ls (the level's columns 7 on area 2): no enemy figure, or one not able:
// 1, no draw; ours 3 (2 here), theirs 2 (1 here; the last figure an enemy here): chance 56, the
// draw 55 gives 1 and 56 gives 0, one draw each; theirs 20 (all here), ours 0: 0; a figure of ours
// on level -1 in the area counted as here (chance 61, not 56): the draw 58 gives 1.
UTEST(round, DR_10_disengage)
{
    ASSERT_TRUE(scene("dr10", 0));
    for (int y = 0; y < LW; y++) {
        for (int x = 7; x < LW; x++) {
            at(x, y)->area = 2;
        }
    }
    memset(&ls, 0, sizeof ls);
    ls.map = &lvl;
    ls.figures = lf;
    ls.active_pos = &lf[0].pos;
    BorlandRand rng;
    rule_begin();

    lfig(0, 0, 5, 5, 1);
    lfig(1, 0, 4, 4, 1);
    ls.figure_count = 2;
    brand_srand(&rng, 1234);
    uint32_t s0 = rng.seed;
    EXPECT_EQ(N(1), N(combat_disengage_roll(&ls, &rng)));
    EXPECT_EQ(N(s0), N(rng.seed));
    lfig(1, 1, 4, 4, 0);
    EXPECT_EQ(N(1), N(combat_disengage_roll(&ls, &rng)));
    EXPECT_EQ(N(s0), N(rng.seed));

    lfig(0, 0, 5, 5, 1);
    lfig(1, 0, 4, 4, 1);
    lfig(2, 0, 9, 9, 1);
    lfig(3, 1, 10, 10, 1);
    lfig(4, 1, 6, 6, 1);
    ls.figure_count = 5;
    for (int d = 55; d <= 56; d++) {
        uint16_t seed = seed_for(d, 100);
        brand_srand(&rng, seed);
        EXPECT_EQ(N(d == 55 ? 1 : 0), N(combat_disengage_roll(&ls, &rng)));
        EXPECT_EQ(N(m_after(seed, 1)), N(rng.seed));
    }

    for (int i = 0; i < 20; i++) {
        lfig(i, 1, 5, 5, 1);
    }
    ls.figure_count = 20;
    brand_srand(&rng, seed_for(0, 100));
    EXPECT_EQ(N(0), N(combat_disengage_roll(&ls, &rng)));

    lfig(0, 0, 5, 5, 1);
    lfig(1, 0, 4, 4, 1);
    lf[1].pos.level = -1;
    lfig(2, 1, 10, 10, 1);
    ls.figure_count = 3;
    brand_srand(&rng, seed_for(58, 100));
    EXPECT_EQ(N(1), N(combat_disengage_roll(&ls, &rng)));
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------------------------ DR-11-DR-17: the panels

static int16_t colors_at_call[3];

static void colors_seen(void)
{
    colors_at_call[0] = g_gui_color_light;
    colors_at_call[1] = g_gui_color_face;
    colors_at_call[2] = g_gui_color_dark;
}

static void main_press(int16_t id)
{
    GUI_RESULT r = {id, 100};
    combat_main_button(&r);
}

// DR-11: the main panel's buttons with ai 0: each callee (ATTACK, DEFEND, VIEW, USE, CAST, TURN
// UNDEAD, HEAL) called in the box colours (B0h, B7h, BFh), DEFEND's phase 3 and "HERO DEFENDS."
// (0Fh), END's phase 5; the stubs' 0 keep phase 1; the colours 30h, 34h, 3Dh after. With ai 1:
// none, the phase kept. 13h, 22h, 24h: nothing. [DR-1.0.1 #313] combat_defend is real (no hook,
// its colours unseen): figure 0's member, record 0, has ac_bonus 0 + 4 in BOARD.CRW (CP_313 §4).
// [DR-1.0.1 #314] T-5.3's are real (CP_314 §4): ATTACK, VIEW and HEAL open the target panel, its
// colours seen by the observer during its wait, and ESC gives 0; TURN UNDEAD (HERO's record is
// class 4) shows "ONLY CLERICS CAN TURN UNDEAD.", its colours seen at its answer. [DR-1.0.1 #317]
// T-6.2's are real (CP_317 §4): USE with no item ids shows "YOU HAVE NO USABLE ITEMS.", its
// colours seen at its answer; CAST with HERO's class 4 finds no caster: nothing seen, phase 1.
UTEST(round, DR_11_main_buttons)
{
    const int16_t ids[8] = {0x14, 0x15, 0x18, 0x19, 0x1A, 0x1B, 0x1D, 0x23};
    // How each callee is seen: 1 the target panel, 2 the box, 0 not at all.
    const int seen[8] = {1, 0, 1, 2, 0, 2, 1, 0};
    for (int ai = 0; ai < 2; ai++) {
        for (int k = 0; k < 8; k++) {
            ASSERT_TRUE(scene("dr11", 2));
            hero.ai = (uint8_t)ai;
            g_otc.active = &hero;
            g_otc.crew_items = none_list;
            g_otc.crew_count = 1;
            memset(colors_at_call, 0, sizeof colors_at_call);
            bool acts_now = ai == 0;
            if (acts_now && seen[k] != 0) {
                call_in(100, colors_seen);
                key_in(150, seen[k] == 1 ? 0x1B : 0x0D);
            }
            main_press(ids[k]);
            if (acts_now && seen[k] != 0) {
                EXPECT_EQ(N(0xB0), N(colors_at_call[0]));
                EXPECT_EQ(N(0xB7), N(colors_at_call[1]));
                EXPECT_EQ(N(0xBF), N(colors_at_call[2]));
            }
            EXPECT_EQ(N(acts_now && seen[k] == 2 ? 1 : 0), N(box_n));
            if (acts_now && ids[k] == 0x1B) {
                EXPECT_STREQ("ONLY CLERICS CAN TURN UNDEAD.", box_text);
            }
            if (acts_now && ids[k] == 0x19) {
                EXPECT_STREQ("YOU HAVE NO USABLE ITEMS.", box_text);
            }
            int want = !acts_now ? 1 : ids[k] == 0x15 ? 3 : ids[k] == 0x23 ? 5 : 1;
            EXPECT_EQ(N(want), N(g_otc.phase));
            EXPECT_EQ(N(acts_now && ids[k] == 0x15 ? 1 : 0), N(g_otc.msg_line));
            if (acts_now && ids[k] == 0x15) {
                EXPECT_TRUE(line_is(0, "HERO DEFENDS.", 0x0F));
            }
            EXPECT_EQ(N(acts_now && ids[k] == 0x15 ? 4 : 0), N(rec_get(0, 0).ac_bonus));
            EXPECT_EQ(N(0x30), N(g_gui_color_light));
            EXPECT_EQ(N(0x34), N(g_gui_color_face));
            EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
        }
    }
    const int16_t none[3] = {0x13, 0x22, 0x24};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("dr11b", 2));
        g_otc.active = &hero;
        main_press(none[k]);
        EXPECT_EQ(N(1), N(g_otc.phase));
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_EQ(N(0x30), N(g_gui_color_light));
    }
}

// The order [a, b, c, d]: entry i figure i, initiative 10 + i.
static void order_abcd(void)
{
    for (int i = 0; i < 4; i++) {
        order[i].figure = (uint8_t)i;
        order[i].initiative = (uint8_t)(10 + i);
        order[i].flags = 0;
    }
}

static bool order_is(const uint8_t *fig, const uint8_t *flags)
{
    for (int i = 0; i < 4; i++) {
        if (order[i].figure != fig[i] || order[i].initiative != 10 + fig[i] ||
            order[i].flags != flags[i]) {
            return false;
        }
    }
    return true;
}

// The DNG map file of one 13 x 13 level, level 2 at slot 2: tile (x + y) % 4, flags 4, area 7.
static bool dng_level_2(void)
{
    static uint8_t b[DNG_TABLE + DNG_HEADER + LW * LW * DNG_CELL];
    memset(b, 0xFF, DNG_TABLE);
    put_le16(b + 2 * 4, (uint16_t)DNG_TABLE);
    b[2 * 4 + 2] = 0;
    b[2 * 4 + 3] = 0;
    uint8_t *p = b + DNG_TABLE;
    memset(p, 0, DNG_HEADER);
    p[5] = LW;
    p[6] = LW;
    for (int y = 0; y < LW; y++) {
        for (int x = 0; x < LW; x++) {
            uint8_t *q = p + DNG_HEADER + (size_t)(y * LW + x) * DNG_CELL;
            q[0] = (uint8_t)((x + y) % 4);
            q[1] = 0x04;
            q[2] = 7;
        }
    }
    return inst_put("DNG1.OML", b, sizeof b) && content_set_installation(game);
}

// DR-12: WAIT on [a, b, c, d]: order_pos 1 -> [a, c, d, b+1], phase 5, order_pos 0; order_pos 2 ->
// [a, b, d, c+1], order_pos 1; order_pos 3 (n 0) and b's bit 0 set: "YOU HAVE ALREADY WAITED.",
// the order kept. GUARD at order_pos 2: figure 2's flag 4, "HERO GUARDS." (0Fh), phase 3. BACK with
// the undo at (4, 4), moves 3, the same level: the figure there, moves 3, 1Eh off, no level read
// (no map file); another level (2): the level read (area 7), the shown level and the figure's 2.
UTEST(round, DR_12_wait_guard_back)
{
    const uint8_t f1[4] = {0, 2, 3, 1};
    const uint8_t g1[4] = {0, 0, 0, 1};
    const uint8_t f2[4] = {0, 1, 3, 2};
    const uint8_t abcd[4] = {0, 1, 2, 3};
    const uint8_t zero[4] = {0, 0, 0, 0};
    const uint8_t b_set[4] = {0, 1, 0, 0};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dr12", 4));
        g_otc.active = &hero;
        order_abcd();
        g_otc.order_pos = (int16_t)(k == 0 || k == 3 ? 1 : k == 1 ? 2 : 3);
        if (k == 3) {
            order[1].flags = 1;
        }
        if (k >= 2) {
            key_in(150, 0x0D);
        }
        main_press(0x1F);
        if (k == 0) {
            EXPECT_TRUE(order_is(f1, g1));
            EXPECT_EQ(N(5), N(g_otc.phase));
            EXPECT_EQ(N(0), N(g_otc.order_pos));
        } else if (k == 1) {
            EXPECT_TRUE(order_is(f2, g1));
            EXPECT_EQ(N(5), N(g_otc.phase));
            EXPECT_EQ(N(1), N(g_otc.order_pos));
        } else {
            EXPECT_TRUE(order_is(abcd, k == 2 ? zero : b_set));
            EXPECT_EQ(N(1), N(box_n));
            EXPECT_STREQ("YOU HAVE ALREADY WAITED.", box_text);
            EXPECT_EQ(N(1), N(g_otc.phase));
            EXPECT_EQ(N(k == 2 ? 3 : 1), N(g_otc.order_pos));
        }
    }

    ASSERT_TRUE(scene("dr12g", 4));
    g_otc.active = &hero;
    g_otc.order_pos = 2;
    figs[2].flags = 0x08;
    main_press(0x20);
    EXPECT_EQ(N(0x0C), N(figs[2].flags));
    EXPECT_EQ(N(0x00), N(figs[0].flags));
    EXPECT_EQ(N(3), N(g_otc.phase));
    EXPECT_TRUE(line_is(0, "HERO GUARDS.", 0x0F));

    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dr12b", 1));
        g_otc.active = &hero;
        g_otc.undo_x = 4;
        g_otc.undo_y = 4;
        g_otc.undo_moves = 3;
        g_otc.moves = 1;
        g_otc.undo_deck = 1;
        g_otc.undo_level = (int16_t)(k == 0 ? 1 : 2);
        if (k == 1) {
            ASSERT_TRUE(dng_level_2());
            g_otc.map_file = file_open("DNG1.OML", "r");
            ASSERT_TRUE(g_otc.map_file != NULL);
            g_otc.oml_cells_max = LW * LW * DNG_CELL;
        }
        enable_set(0x1E, true);
        main_press(0x1E);
        EXPECT_EQ(N(4), N(figs[0].pos.x));
        EXPECT_EQ(N(4), N(figs[0].pos.y));
        EXPECT_EQ(N(3), N(g_otc.moves));
        EXPECT_EQ(N(0), N(enabled(0x1E)));
        EXPECT_EQ(N(k == 0 ? 1 : 2), N(g_otc.level));
        EXPECT_EQ(N(k == 0 ? 1 : 2), N(figs[0].pos.level));
        EXPECT_EQ(N(k == 0 ? 1 : 7), N(cells[0].area));
        EXPECT_EQ(N(k == 0 ? 0 : 2), N(at(1, 1)->tile));
        if (k == 1) {
            file_close(g_otc.map_file);
            g_otc.map_file = NULL;
        }
    }
}

// The PREF.BTN, SETDIF.BTN and CMBTDEL.BTN of test_prefs.c (btn.py -v of the sandbox's files),
// written field by field; PREF.BTN with one more button of group 99 ('Y', 28 at (177, 129)).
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

typedef struct BtnRow {
    uint16_t id, x, y, w, h, state, nav[4], hotkey, group;
    const char *label;
} BtnRow;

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

static const BtnRow PREF[9] = {
    {20, 177, 33, 140, 8, 7, {24, 21, 20, 20}, 'M', 100, "^MUSIC OFF"},
    {21, 177, 45, 140, 8, 5, {20, 22, 21, 21}, 'E', 100, "SOUND ^EFFECTS OFF"},
    {22, 177, 57, 140, 8, 5, {21, 23, 22, 22}, 'L', 100, "SET DIFFICULTY ^LEVEL"},
    {23, 177, 69, 140, 8, 5, {22, 24, 23, 23}, 'D', 100, "SET COMBAT ^DELAYS"},
    {24, 177, 81, 140, 8, 5, {23, 25, 24, 24}, 'B', 100, "NUMBERS TO ^BARS"},
    {25, 177, 93, 140, 8, 5, {24, 26, 25, 25}, 'A', 100, "BUTTON ^ANIMS OFF"},
    {26, 177, 105, 140, 8, 5, {25, 27, 26, 26}, 'S', 100, "^SAVE PREFERENCES"},
    {27, 177, 117, 140, 8, 5, {26, 20, 27, 27}, 'X', 100, "E^XIT PREFERENCES MENU"},
    {28, 177, 129, 140, 8, 5, {27, 28, 28, 28}, 'Y', 99, "^Y OTHER"}};
static const BtnRow SETDIF[4] = {{20, 10, 30, 35, 20, 7, {20, 20, 23, 21}, 'E', 101, "^EASY"},
                                 {21, 49, 30, 35, 20, 5, {21, 21, 20, 22}, 'M', 101, "^MEDIUM"},
                                 {22, 88, 30, 35, 20, 5, {22, 22, 21, 23}, 'H', 101, "^HARD"},
                                 {23, 127, 30, 35, 20, 5, {23, 23, 22, 20}, 'X', 101, "E^XIT"}};
static const BtnRow CMBTDEL[3] = {{20, 30, 40, 35, 20, 7, {20, 20, 22, 21}, 'F', 100, "^FASTER"},
                                  {21, 69, 40, 35, 20, 5, {21, 21, 20, 22}, 'S', 100, "^SLOWER"},
                                  {22, 108, 40, 35, 20, 5, {22, 22, 21, 20}, 'X', 100, "E^XIT"}};

static bool btn_file(const char *file, const BtnRow *rows, size_t n)
{
    fb_n = 0;
    for (size_t i = 0; i < n; i++) {
        b_button(&rows[i]);
    }
    return inst_put(file, fb, fb_n);
}

static bool prefs_files(void)
{
    return btn_file("PREF.BTN", PREF, COUNT(PREF)) &&
           btn_file("SETDIF.BTN", SETDIF, COUNT(SETDIF)) &&
           btn_file("CMBTDEL.BTN", CMBTDEL, COUNT(CMBTDEL)) && content_set_installation(game);
}

// DR-13: with ai 1: FLEE (two figures, chance 50): the draw 50 (roll 0): "THE ENEMY PREVENTS YOU
// FROM DISENGAGING.", phase 3; the draw 49: "DISENGAGE?", Enter over 1, ESC over 0, one draw each.
// TALK with the enemy silent: negotiated 1, "NO RESPONSE.". QUICK with the order's figure ours:
// combat_view_control; theirs: none. [DR-1.0.1 #314] QUICK is real: "MAKE HERO UNDER YOUR CONTROL."
// answered No. The preferences (21h) then ESC: opened and closed, the live
// blocks back, the colours 30h/34h/3Dh.
// [DR-1.0.1 #314] The confirm box's text at the observer (confirm boxes send no event).
static char quick_text[64];

static void quick_seen(void) { snprintf(quick_text, sizeof quick_text, "%s", g_sprintf_buf); }

UTEST(round, DR_13_any_side)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dr13", 2));
        figs[1].side = 1;
        hero.ai = 1;
        g_otc.active = &hero;
        uint16_t seed = seed_for(k == 0 ? 50 : 49, 100);
        brand_srand(&g_rand, seed);
        if (k == 0 || k == 1 || k == 3) {
            key_in(150, 0x0D);
        } else {
            key_in(150, 0x1B);
        }
        main_press(0x16);
        EXPECT_EQ(N(m_after(seed, 1)), N(g_rand.seed));
        if (k == 0) {
            EXPECT_EQ(N(1), N(box_n));
            EXPECT_STREQ("THE ENEMY PREVENTS YOU FROM DISENGAGING.", box_text);
            EXPECT_EQ(N(144), N(box_x1)); // [DR-1.0.1 #326] the default place
            EXPECT_EQ(N(100), N(box_y1));
            EXPECT_EQ(N(3), N(g_otc.phase));
            EXPECT_EQ(N(0), N(g_otc.over));
        } else {
            EXPECT_EQ(N(0), N(box_n));
            EXPECT_EQ(N(1), N(g_otc.phase));
            EXPECT_EQ(N(k == 2 ? 0 : 1), N(g_otc.over));
        }
    }

    ASSERT_TRUE(scene("dr13t", 2));
    hero.ai = 1;
    g_otc.active = &hero;
    key_in(150, 0x0D);
    main_press(0x17);
    EXPECT_EQ(N(1), N(g_otc.negotiated));
    EXPECT_EQ(N(1), N(box_n));
    EXPECT_STREQ("NO RESPONSE.", box_text);

    // [DR-1.0.1 #314] QUICK on ours: the target panel, Enter on HERO's figure under the cursor,
    // "MAKE HERO UNDER YOUR CONTROL." (record 0's ai 1) seen at the observer during the confirm box
    // and answered No (ESC), the panel again and ESC; record 0 keeps ai 1. On theirs: nothing.
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dr13q", 2));
        hero.ai = 1;
        g_otc.active = &hero;
        figs[0].side = (uint8_t)k;
        CHARACTER r0 = rec_of(0, 0);
        r0.ai = 1;
        ASSERT_TRUE(rec_put(0, 0, &r0));
        quick_text[0] = '\0';
        if (k == 0) {
            key_in(150, 0x0D);
            call_in(250, quick_seen);
            key_in(300, 0x1B);
            key_in(450, 0x1B);
        }
        main_press(0x1C);
        EXPECT_STREQ(k == 0 ? "MAKE HERO UNDER YOUR CONTROL." : "", quick_text);
        EXPECT_EQ(N(1), N(rec_get(0, 0).ai));
        EXPECT_EQ(N(0), N(box_n));
        EXPECT_EQ(N(1), N(g_otc.phase));
    }

    ASSERT_TRUE(scene("dr13p", 2));
    ASSERT_TRUE(prefs_files());
    hero.ai = 1;
    g_otc.active = &hero;
    size_t live = mem_test_live();
    key_in(150, 0x1B);
    main_press(0x21);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0x30), N(g_gui_color_light));
    EXPECT_EQ(N(0x34), N(g_gui_color_face));
    EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
}

// DR-14: the walk's buttons: 14h over; 15h walk_render_aid; 16h over and loot; 28h nothing more;
// phase 33h in each. [DR-1.0.1 #314] walk_render_aid is real (CP_314 §4): crew_count 3, records hp
// 0, 10 and -9: 33h on records 0 and 2 only, "AID IS RENDERED UNTO ALL YOUR CREW." (0Fh), no hook.
static bool has_aid(const CHARACTER *c)
{
    for (size_t i = 0; i < COUNT(c->conditions); i++) {
        if (c->conditions[i].code == 0x33) {
            return true;
        }
    }
    return false;
}

UTEST(round, DR_14_walk_buttons)
{
    const int16_t ids[4] = {0x14, 0x15, 0x16, 0x28};
    const int16_t hp[3] = {0, 10, -9};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dr14", 0));
        walk_scene(3);
        g_otc.crew_count = 3;
        for (int j = 0; j < 3; j++) {
            CHARACTER c = rec_of(0, j);
            c.hp = hp[j];
            ASSERT_TRUE(rec_put(0, j, &c));
        }
        GUI_RESULT r = {ids[k], 0x67};
        combat_walk_button(&r);
        EXPECT_EQ(N(0x33), N(g_otc.phase));
        EXPECT_EQ(N(k == 0 || k == 2 ? 1 : 0), N(g_otc.over));
        EXPECT_EQ(N(k == 2 ? 1 : 0), N(g_otc.loot));
        for (int j = 0; j < 3; j++) {
            CHARACTER c = rec_get(0, j);
            EXPECT_EQ(N(k == 1 && j != 1 ? 1 : 0), N(has_aid(&c)));
        }
        if (k == 1) {
            EXPECT_TRUE(line_any("AID IS RENDERED UNTO ALL YOUR CREW.", 0x0F));
        }
    }
}

// DR-15: TALK: negotiated 1: "YOU HAVE ALREADY ATTEMPTED TO NEGOTIATE THIS TURN." only; the enemy
// silent: "NO RESPONSE.", negotiated 1 (both: 17h and the colours untouched); the enemy talking:
// each parley key its parley_*, EXIT (19h) none, ESC none, a right release none, each then 17h
// off, the colours 30h/34h/3Dh, the main panel drawn (OPOH at (182, 0)). [DR-1.0.1 #321] The real
// handlers (CP_321 D-7): 'P' (sums 1 / 21) the laugh, refusal 10, no draw, over 0; 'Q' (both 0:
// GD-1.0.1 PD-16's 21) a first draw below 60, 7, no box; 'R' (21 / 1) a second draw of 10 or more,
// "I ACCEPT YOUR OFFER TO WITHDRAW.", 5, two draws; 'S' (5 / 5) 9 and 'T' 8, no draw, no box; EXIT,
// ESC and the right release nothing; the hook never called.
static uint32_t dr15_seed(int k)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        int d0 = (int32_t)m_draw(&m) * 100 / 0x8000;
        int d1 = (int32_t)m_draw(&m) * 100 / 0x8000;
        if ((k == 1 && d0 < 60) || (k == 2 && d1 >= 10) || (k != 1 && k != 2)) {
            return s;
        }
    }
    exit(98);
}

UTEST(round, DR_15_negotiate)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dr15a", 2));
        g_otc.negotiated = (uint8_t)(k == 0 ? 1 : 0);
        g_otc.enemy_talks = 0;
        gui_set_colors(1, 2, 3);
        key_in(150, 0x0D);
        combat_negotiate();
        EXPECT_EQ(N(1), N(box_n));
        EXPECT_STREQ(k == 0 ? "YOU HAVE ALREADY ATTEMPTED TO NEGOTIATE THIS TURN." : "NO RESPONSE.",
                     box_text);
        EXPECT_EQ(N(1), N(g_otc.negotiated));
        EXPECT_EQ(N(1), N(enabled(0x17)));
        EXPECT_EQ(N(1), N(g_gui_color_light));
    }
    const int16_t keys[8] = {'P', 'Q', 'R', 'S', 'T', 'U', 0x1B, 0};
    // [DR-1.0.1 #321] Each key's sums, start mode, refusal, draws and box (CP_321 D-7).
    const int16_t crew[8] = {1, 0, 21, 5, 0, 0, 0, 0};
    const int16_t enemy[8] = {21, 0, 1, 5, 0, 0, 0, 0};
    const int result[8] = {0, 7, 5, 9, 8, 0, 0, 0};
    const int refusal[8] = {10, 0, 0, 0, 0, 0, 0, 0};
    const int draws[8] = {0, 1, 2, 0, 0, 0, 0, 0};
    const char *const box[8] = {"I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE YOURSELF!",
                                NULL,
                                "I ACCEPT YOUR OFFER TO WITHDRAW.",
                                NULL,
                                NULL,
                                NULL,
                                NULL,
                                NULL};
    for (int k = 0; k < 8; k++) {
        ASSERT_TRUE(scene("dr15b", 2));
        g_otc.enemy_talks = 1;
        g_otc.crew_levels = crew[k];
        g_otc.enemy_levels = enemy[k];
        uint32_t seed = dr15_seed(k);
        g_rand.seed = seed;
        if (k < 7) {
            key_in(150, keys[k]);
        } else {
            mouse_in(150, 4, 100, 100);
        }
        if (box[k] != NULL) {
            key_in(500, 0x0D);
        }
        tgt->bits[182] = 0;
        combat_negotiate();
        EXPECT_EQ(N(1), N(g_otc.negotiated));
        EXPECT_EQ(N(box[k] != NULL ? 1 : 0), N(box_n));
        EXPECT_STREQ(box[k] != NULL ? box[k] : "", box_text);
        EXPECT_EQ(N(result[k]), N(g_otc.talk_result));
        EXPECT_EQ(N(result[k] != 0 ? 1 : 0), N(g_otc.over));
        EXPECT_EQ(N(refusal[k]), N(g_otc.refusal));
        EXPECT_EQ(N(m_after(seed, draws[k])), N(g_rand.seed));
        EXPECT_EQ(N(0), N(enabled(0x17)));
        EXPECT_EQ(N(0x30), N(g_gui_color_light));
        EXPECT_EQ(N(0x34), N(g_gui_color_face));
        EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
        EXPECT_EQ(N(0x80), N(tgt->bits[182]));
    }
}

// DR-16: the preferences' buttons moved by (+21, -27) and narrowed by 34, the last one included,
// for each of (music, sound, anims, bars) = (0, 0, 0, 1), (1, 1, 1, 0), (1, 1, 1, 2): a click on
// MUSIC's new place (200, 8) toggles the music; one at (310, 36), inside its old place and past
// every new one's right edge, does nothing; one on EXIT's new place (200, 92) leaves.
// [DR-1.0.1 #376] RO-2: no stop, from either side of MUSIC.
UTEST(round, DR_16_prefs_moved)
{
    const uint8_t v[3][4] = {{0, 0, 0, 1}, {1, 1, 1, 0}, {1, 1, 1, 2}};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("dr16", 1));
        ASSERT_TRUE(prefs_files());
        g_prefs.music = v[k][0];
        g_prefs.sound = v[k][1];
        g_prefs.button_anims = v[k][2];
        g_prefs.hp_bars = v[k][3];
        size_t live = mem_test_live();
        mouse_in(150, 3, 200, 8);
        mouse_in(200, 2, 200, 8);
        mouse_in(300, 3, 310, 36);
        mouse_in(350, 2, 310, 36);
        mouse_in(450, 3, 200, 92);
        mouse_in(500, 2, 200, 92);
        combat_prefs_screen();
        EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0))); // [DR-1.0.1 #376] RO-2
        EXPECT_EQ(N(v[k][0] == 0 ? 1 : 0), N(g_prefs.music));
        EXPECT_EQ(N(v[k][1]), N(g_prefs.sound));
        EXPECT_EQ(N(v[k][2]), N(g_prefs.button_anims));
        EXPECT_EQ(N(v[k][3]), N(g_prefs.hp_bars));
        EXPECT_EQ(N(0), N(g_prefs.difficulty));
        EXPECT_EQ(N(live), N(mem_test_live()));
    }
}

// DR-17: MUSIC toggled with no stop (the song number kept); SOUND toggled; BARS from 0: 1, then
// its new hotkey 41h ('A', ANIMS's, BARS first in the chain) toggles BARS back to 0 and its
// hotkey back to 42h, so 'A' then reaches ANIMS; ANIMS; DIFFICULTY's dialog (HARD, EXIT): 2;
// DELAYS' dialog (EXIT); SAVE: PREFS.DAT's 8 bytes as world_prefs_write's; EXIT and the other
// group's button ('Y') leave. The live blocks back each time. [DR-1.0.1 #376] RO-3: no stop, the
// tick handler's replays of song 5 only.
UTEST(round, DR_17_prefs_cases)
{
    typedef struct Row {
        const char *keys;
        uint8_t music, sound, anims, bars;
        int16_t difficulty;
    } Row;
    const Row rows[9] = {{"M", 0, 0, 0, 0, 0}, {"E", 1, 1, 0, 0, 0},   {"BAA", 1, 0, 1, 0, 0},
                         {"A", 1, 0, 1, 0, 0}, {"LHX", 1, 0, 0, 0, 2}, {"DX", 1, 0, 0, 0, 0},
                         {"S", 1, 0, 0, 0, 0}, {"X", 1, 0, 0, 0, 0},   {"Y", 1, 0, 0, 0, 0}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        ASSERT_TRUE(scene("dr17", 1));
        ASSERT_TRUE(prefs_files());
        g_prefs.music = 1;
        g_otc.song = 5;
        size_t live = mem_test_live();
        int t = 150;
        for (const char *p = rows[k].keys; *p != '\0'; p++) {
            key_in(t, (int16_t)*p);
            t += 150;
        }
        bool leaves = k >= 7;
        if (!leaves) {
            key_in(t, 0x1B);
        }
        combat_prefs_screen();
        // [DR-1.0.1 #376] RO-3: no stop; every call, and there are some, the tick handler's replay
        // of song 5 (Mel down).
        EXPECT_EQ(N(0), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0)));
        EXPECT_EQ(N(g_rec_n), N(rec_count(AUDIO_CALL_MUSIC_PLAY, 5)));
        EXPECT_NE(N(0), N(g_rec_n));
        EXPECT_EQ(N(rows[k].music), N(g_prefs.music));
        EXPECT_EQ(N(rows[k].sound), N(g_prefs.sound));
        EXPECT_EQ(N(rows[k].anims), N(g_prefs.button_anims));
        EXPECT_EQ(N(rows[k].bars), N(g_prefs.hp_bars));
        EXPECT_EQ(N(rows[k].difficulty), N(g_prefs.difficulty));
        EXPECT_EQ(N(5), N(g_otc.song));
        EXPECT_EQ(N(live), N(mem_test_live()));
        if (k == 6) {
            FILEOBJ *f = file_open("prefs.dat", "r");
            ASSERT_TRUE(f != NULL);
            uint8_t got[PREFS_SIZE + 1];
            uint8_t want[PREFS_SIZE];
            EXPECT_EQ(N(PREFS_SIZE), N(file_read(f, got, PREFS_SIZE + 1)));
            file_close(f);
            world_prefs_write(&g_prefs, want);
            EXPECT_EQ(0, memcmp(want, got, PREFS_SIZE));
        }
    }
}

// [DR-1.0.1 #326] The identity font's text at (x, y) in the buffer: every set bit of its glyphs one
// colour, neither the face's nor the dark's; in rows 3-5 (the low nibble's, which no neighbour
// overlaps in columns 0-5) every clear bit of a letter's first six columns another colour, so a
// uniform area or a different letter does not match.
static bool label_at(int x, int y, const char *text)
{
    int color = -1;
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int k = 0; k < 8; k++) {
                if ((bits & (0x80 >> k)) == 0) {
                    continue;
                }
                if (x + k >= SW || y + r >= SH) {
                    return false;
                }
                uint8_t c = tgt->bits[(y + r) * SW + x + k];
                if (color < 0) {
                    color = c;
                }
                if (c != color || c == g_gui_color_face || c == g_gui_color_dark) {
                    return false;
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    if (color < 0) {
        return false;
    }
    int at = x;
    for (const char *s = text; *s != '\0'; s++) {
        at -= *s == ' ' ? 2 : 6;
    }
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        if (b != ' ') {
            uint8_t bits = (uint8_t)(b << 4);
            for (int r = 3; r < 6; r++) {
                for (int k = 0; k < 6; k++) {
                    if (at + k >= SW) {
                        return false;
                    }
                    if ((bits & (0x80 >> k)) == 0 && tgt->bits[(y + r) * SW + at + k] == color) {
                        return false;
                    }
                }
            }
        }
        at += b == ' ' ? 2 : 6;
    }
    return true;
}

static bool label_seen(const char *text)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            if (label_at(x, y, text)) {
                return true;
            }
        }
    }
    return false;
}

static bool dr27_anims_on;
static bool dr27_sound_on;

static int16_t dr27_bounds[2][4];
static bool dr27_active;

static void dr27_bounds_at(int i)
{
    dr27_bounds[i][0] = g_gui_bounds_x1;
    dr27_bounds[i][1] = g_gui_bounds_y1;
    dr27_bounds[i][2] = g_gui_bounds_x2;
    dr27_bounds[i][3] = g_gui_bounds_y2;
}

static void dr27_open(void)
{
    dr27_anims_on = label_seen("NIMS ON");
    dr27_bounds_at(0);
}

// The active control after the MUSIC click's release (the reset leaves none).
static void dr27_released(void) { dr27_active = g_gui_active != NULL; }

static void dr27_toggled(void)
{
    dr27_sound_on = label_seen("FFECTS ON");
    dr27_bounds_at(1);
    dr27_active = g_gui_active != NULL;
}

// DR-27: [DR-1.0.1 #326] anims 0 and sound 1: the panel drawn with ANIMS's label "BUTTON ^ANIMS
// ON"; 'E' turns the sound off and relabels SOUND "SOUND ^EFFECTS ON", and the dispatcher is reset
// after it (no active control, the chain's bounds as after the open); a present mouse hidden once
// is hidden once after. With the dispatcher's bounds left elsewhere ((0, 0)-(10, 10)), a click on
// MUSIC (200, 8) toggles the music: the screen's dispatch starts from its own bounds; after the
// click's release the dispatcher is reset again (the release leaves the button active; the reset
// clears it).
UTEST(round, DR_27_prefs_labels)
{
    ASSERT_TRUE(scene("dr27", 1));
    ASSERT_TRUE(prefs_files());
    g_prefs.music = 1;
    g_prefs.sound = 1;
    g_prefs.button_anims = 0;
    dr27_anims_on = false;
    dr27_sound_on = false;
    dr27_active = true;
    memset(dr27_bounds, 0, sizeof dr27_bounds);
    call_in(100, dr27_open);
    key_in(150, 'E');
    call_in(400, dr27_toggled);
    key_in(450, 0x1B);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    combat_prefs_screen();
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    EXPECT_TRUE(dr27_anims_on);
    EXPECT_TRUE(dr27_sound_on);
    EXPECT_EQ(N(0), N(g_prefs.sound));
    EXPECT_EQ(N(1), N(hidden));
    EXPECT_FALSE(dr27_active);
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(dr27_bounds[0][i]), N(dr27_bounds[1][i]));
    }

    ASSERT_TRUE(scene("dr27b", 1));
    ASSERT_TRUE(prefs_files());
    g_prefs.music = 1;
    g_gui_bounds_x1 = 0;
    g_gui_bounds_y1 = 0;
    g_gui_bounds_x2 = 10;
    g_gui_bounds_y2 = 10;
    dr27_active = true;
    mouse_in(150, 3, 200, 8);
    mouse_in(200, 2, 200, 8);
    call_in(300, dr27_released);
    key_in(400, 0x1B);
    combat_prefs_screen();
    EXPECT_EQ(N(0), N(g_prefs.music));
    EXPECT_FALSE(dr27_active);
}

// ------------------------------------------------------------------ DR-18-DR-23: the round's end

static COMBAT_EFFECT effects4[4];
static COMBAT_ITEM *two_lists[2] = {none_items, none_items};

// Records 0 and 1 of both files with foe_bits FFFFh.
static bool foes_set(int sides)
{
    for (int side = 0; side < sides; side++) {
        for (int k = 0; k < 2; k++) {
            CHARACTER c = rec_of(side, k);
            c.foe_bits = 0xFFFF;
            if (!rec_put(side, k, &c)) {
                return false;
            }
        }
    }
    return true;
}

// DR-18: phase 6, effects {2, 1, 0} (kinds 39h, 3Ah, 5) and a fourth past effect_count: the line
// "--- NEW ROUND ---" (0Eh), negotiated 0, 17h on; rounds {1, 0, 0}, kinds {39h, 0, 5}, the fourth
// unchanged; both files' records updated (foe_bits F7FFh); phase 32h: 17h untouched, OPCREW.CRW
// unchanged, BOARD.CRW updated.
UTEST(round, DR_18_round_end)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dr18", 2));
        figs[1].side = 1;
        g_otc.active = &hero;
        g_otc.phase = (uint8_t)(k == 0 ? 6 : 0x32);
        g_otc.negotiated = 1;
        enable_set(0x17, false);
        const uint8_t kind[4] = {0x21, 0x22, 5, 0x22};
        const uint8_t rounds[4] = {2, 1, 0, 1};
        for (int i = 0; i < 4; i++) {
            memset(&effects4[i], 0, sizeof effects4[i]);
            effects4[i].kind = kind[i];
            effects4[i].rounds = rounds[i];
        }
        g_otc.effects = effects4;
        g_otc.effect_count = 3;
        g_otc.crew_count = 2;
        g_otc.enemy_count = 2;
        g_otc.crew_items = two_lists;
        g_otc.enemy_items = two_lists;
        ASSERT_TRUE(foes_set(2));
        combat_round_end();
        EXPECT_TRUE(line_is(0, "--- NEW ROUND ---", 0x0E));
        EXPECT_EQ(N(0), N(g_otc.negotiated));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(enabled(0x17)));
        const uint8_t want_r[4] = {1, 0, 0, 1};
        const uint8_t want_k[4] = {0x21, 0, 5, 0x22};
        for (int i = 0; i < 4; i++) {
            EXPECT_EQ(N(want_r[i]), N(effects4[i].rounds));
            EXPECT_EQ(N(want_k[i]), N(effects4[i].kind));
        }
        for (int i = 0; i < 2; i++) {
            EXPECT_EQ(N(0xF7FF), N(rec_get(0, i).foe_bits));
            EXPECT_EQ(N(k == 0 ? 0xF7FF : 0xFFFF), N(rec_get(1, i).foe_bits));
        }
        EXPECT_EQ(N(k == 0 ? 6 : 0x32), N(g_otc.phase));
        EXPECT_TRUE(g_otc.panel == g_otc.main_buttons);
    }
}

// DR-19: the recount: figure 0 of five members (hp 5, 0, -9, -10, 5 with 08h; the first with 6):
// alive 2, unconscious 2, able 1, flags 1 (0Ch before cleared); figure 1 (19h): flags 2; the last,
// the enemy's (1Ah): flags 2, its own counts; no switch, the live blocks back.
UTEST(round, DR_19_recount)
{
    ASSERT_TRUE(scene("dr19", 3));
    figs[0].members = 5;
    figs[0].flags = 0x0C;
    figs[1].first = 5;
    figs[1].flags = 0x0C;
    figs[2].side = 1;
    figs[2].first = 0;
    const int16_t hp[5] = {5, 0, -9, -10, 5};
    for (int m = 0; m < 5; m++) {
        CHARACTER c = rec_of(0, m);
        c.hp = hp[m];
        if (m == 0) {
            cond_put(&c, 0, 6, 5);
        }
        if (m == 4) {
            cond_put(&c, 0, 0x08, 5);
        }
        ASSERT_TRUE(rec_put(0, m, &c));
    }
    CHARACTER c = rec_of(0, 5);
    cond_put(&c, 0, 0x19, 5);
    ASSERT_TRUE(rec_put(0, 5, &c));
    c = rec_of(1, 0);
    cond_put(&c, 0, 0x1A, 5);
    ASSERT_TRUE(rec_put(1, 0, &c));
    size_t live = mem_test_live();
    combat_figures_recount();
    EXPECT_EQ(N(2), N(figs[0].alive));
    EXPECT_EQ(N(2), N(figs[0].unconscious));
    EXPECT_EQ(N(1), N(figs[0].able));
    EXPECT_EQ(N(1), N(figs[0].flags));
    EXPECT_EQ(N(1), N(figs[1].alive));
    EXPECT_EQ(N(0), N(figs[1].unconscious));
    EXPECT_EQ(N(1), N(figs[1].able));
    EXPECT_EQ(N(2), N(figs[1].flags));
    EXPECT_EQ(N(1), N(figs[2].alive));
    EXPECT_EQ(N(1), N(figs[2].able));
    EXPECT_EQ(N(2), N(figs[2].flags));
    EXPECT_EQ(N(1), N(g_otc.phase));
    EXPECT_EQ(N(live), N(mem_test_live()));
}

static void recount(void) { combat_figures_recount(); }

// DR-20: phase 31h with the enemy able: no switch, the phase kept; phase 32h with no enemy able: no
// switch. [DR-1.0.1 #345] Ours unable with the enemy able is DR-20b (CP_345 D-4).
UTEST(round, DR_20_no_switch)
{
    ASSERT_TRUE(scene("dr20a", 2));
    figs[1].side = 1;
    g_otc.phase = 0x31;
    combat_figures_recount();
    EXPECT_EQ(N(0x31), N(g_otc.phase));
    EXPECT_TRUE(g_otc.panel == g_otc.main_buttons);

    ASSERT_TRUE(scene("dr20c", 2));
    figs[1].side = 1;
    CHARACTER c = rec_of(1, 1);
    c.hp = 0;
    ASSERT_TRUE(rec_put(1, 1, &c));
    g_otc.phase = 0x32;
    combat_figures_recount();
    EXPECT_EQ(N(0x32), N(g_otc.phase));
    EXPECT_TRUE(g_otc.panel == g_otc.main_buttons);
    EXPECT_TRUE(g_otc.active_pos == &figs[0].pos);
    EXPECT_EQ(N(0), N(figs[1].able));
}

// [DR-1.0.1 #345] DR-20b (sandbox; CP_345 D-4): ours unable with the enemy able: game_over(3)'s
// request to SJ. The sandbox the installation after the scene's loads, and a video mode (CP_345
// R-5).
UTEST(round, DR_20b_game_over)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: DR-20b needs SJ_decomp's sandbox");
    }
    ASSERT_TRUE(scene("dr20b", 2));
    figs[1].side = 1;
    CHARACTER c = rec_of(0, 0);
    c.hp = 0;
    ASSERT_TRUE(rec_put(0, 0, &c));
    video_init(3);
    ASSERT_TRUE(content_set_installation(game_dir()));
    EXPECT_TRUE(game_over_requested(recount));
}

// The won fight's scene: n figures of ours whose members (BOARD.CRW's record 30) are dead but for
// alive_from on, then one dead enemy (OPCREW.CRW's record 30); active a heap block on figure 0.
static void won_scene(int n, int alive_from)
{
    CHARACTER c = rec_of(0, 30);
    c.hp = 0;
    if (!rec_put(0, 30, &c)) {
        exit(98);
    }
    c = rec_of(1, 30);
    c.hp = 0;
    if (!rec_put(1, 30, &c)) {
        exit(98);
    }
    for (int i = 0; i < n; i++) {
        fig_put(i, i == 0 ? 5 : 1 + (i - 1) % 10, i == 0 ? 5 : 10 + (i - 1) / 10);
        figs[i].first = (uint8_t)(i < alive_from ? 30 : 15 + i);
    }
    fig_put(n, 9, 2);
    figs[n].side = 1;
    figs[n].first = 30;
    g_otc.figure_count = (int16_t)(n + 1);
    g_otc.active = mem_alloc("test block", sizeof(CHARACTER));
    if (g_otc.active == NULL) {
        exit(98);
    }
    *g_otc.active = hero;
    g_otc.active_pos = &figs[0].pos;
    g_otc.phase = 1;
}

// DR-21: the won fight's switch (active_pos a figure, active a heap block): the first able among
// figures 0-9 is figure 9: the block freed, the walker figure 0's place with figure 9's icon,
// active g_party.crew[9]; none in 0-9 (figure 10 ours, record 25): figure 10's icon and its
// member's record (a block), g_party unchanged; figure_count 3 (figure 10 zeroed): its record 0
// (HERO) and icon 0; each: phase 32h, the walk's panel, active_pos the walker; with the music on
// the song 0, off kept. [DR-1.0.1 #376] RO-1: with the music on, stop and play 7.
UTEST(round, DR_21_won_switch)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("dr21", 0));
        int n = k == 0 || k == 3 ? 10 : k == 1 ? 11 : 2;
        int alive_from = k == 0 || k == 3 ? 9 : k == 1 ? 10 : 99;
        won_scene(n, alive_from);
        figs[9].pos.icon = 4;
        if (n > 10) {
            figs[10].pos.icon = 3;
        }
        g_prefs.music = (uint8_t)(k == 3 ? 1 : 0);
        g_otc.song = 5;
        static PARTY before;
        memcpy(&before, &g_party, sizeof before);
        size_t live = mem_test_live();
        g_rec_n = 0; // [DR-1.0.1 #376]
        combat_figures_recount();
        // [DR-1.0.1 #376] RO-1: with the music on, stop and song 7 first, once each, any later call
        // the tick handler's song 0; off, no call.
        if (k == 3) {
            EXPECT_STREQ("stop play 7", rec_slice(0, 2));
            EXPECT_EQ(N(1), N(rec_count(AUDIO_CALL_MUSIC_STOP, 0)));
            EXPECT_EQ(N(1), N(rec_count(AUDIO_CALL_MUSIC_PLAY, 7)));
            EXPECT_EQ(N(g_rec_n - 2), N(rec_count(AUDIO_CALL_MUSIC_PLAY, 0)));
        } else {
            EXPECT_STREQ("", rec_text());
        }
        EXPECT_EQ(N(0x32), N(g_otc.phase));
        EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
        EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
        EXPECT_EQ(N(5), N(g_otc.walker.x));
        EXPECT_EQ(N(5), N(g_otc.walker.y));
        EXPECT_EQ(0, memcmp(&before, &g_party, sizeof before));
        EXPECT_EQ(N(k == 3 ? 0 : 5), N(g_otc.song));
        if (k == 0 || k == 3) {
            EXPECT_TRUE(g_otc.active == &g_party.crew[9]);
            EXPECT_EQ(N(4), N(g_otc.walker.icon));
            EXPECT_EQ(N(live - 1), N(mem_test_live()));
        } else {
            ASSERT_TRUE(g_otc.active != NULL);
            EXPECT_FALSE(g_otc.active >= &g_party.crew[0] && g_otc.active <= &g_party.crew[9]);
            EXPECT_STREQ(k == 1 ? "M25" : "HERO", g_otc.active->name);
            EXPECT_EQ(N(k == 1 ? 3 : 0), N(g_otc.walker.icon));
            EXPECT_EQ(N(live), N(mem_test_live()));
        }
    }
}

// DR-22, DR-23: the walk's own round (active_pos the walker): after a won fight (figure_count 6,
// figures_max 20), 15 rounds' ends from phase 6; after a start without an enemy crew
// (figure_count 0), 21: each nothing freed, g_party unchanged, the walker and active kept,
// order_pos figure_count, phase 32h, the walk's panel; round the loop's.
UTEST(round, DR_22_23_own_round)
{
    for (int k = 0; k < 2; k++) {
        int n = k == 0 ? 6 : 0;
        int tries = k == 0 ? 15 : 21;
        ASSERT_TRUE(scene("dr22", n));
        if (n > 0) {
            figs[5].side = 1;
            CHARACTER c = rec_of(1, 5);
            c.hp = 0;
            ASSERT_TRUE(rec_put(1, 5, &c));
            figs[5].able = 0;
        }
        walk_scene(3);
        g_otc.walker.x = 7;
        g_otc.walker.y = 6;
        static PARTY before;
        memcpy(&before, &g_party, sizeof before);
        size_t live = mem_test_live();
        for (int t = 0; t < tries; t++) {
            g_otc.phase = 6;
            g_otc.panel = g_otc.main_buttons;
            g_otc.order_pos = (int16_t)(n + 1); // an entry inside the block (R-5)
            combat_round_end();
            EXPECT_EQ(N(0x32), N(g_otc.phase));
            EXPECT_EQ(N(n), N(g_otc.order_pos));
            EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
            EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
            EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
            EXPECT_EQ(N(7), N(g_otc.walker.x));
            EXPECT_EQ(N(6), N(g_otc.walker.y));
            EXPECT_EQ(N(WALKER_ICON), N(g_otc.walker.icon));
        }
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(0, memcmp(&before, &g_party, sizeof before));
        EXPECT_EQ(N(5), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(4, "--- NEW ROUND ---", 0x0E));
    }
}

// ------------------------------------------------------------------ DR-24-DR-26: through the loop

// The thief walker (class 40h, STR 0, DEX 16) at (5, 5) north of a locked door (5, 4): 12h.
static void thief_at_door(uint8_t move)
{
    hero.class_bits = 0x40;
    hero.abilities[0] = 0;
    hero.abilities[5] = 16;
    walk_scene(move);
    at(5, 4)->flags = 0x12;
}

// DR-24: combat_loop, the thief walker north onto the locked door: SMASH failing (moves left);
// UNLOCK failing: phase 3 to 6, one round, the walk's own round (phase 32h, order_pos 0, the
// walker and the captain kept, the moves not refilled, never phase 0); UNLOCK picking with the
// last move: the lock open (10h off), the step taken, phase 33h: one round, no switch, the moves
// refilled (the captain's 1).
static bool dr24_phase_0;

static void dr24_tick(void)
{
    dr24_phase_0 = dr24_phase_0 || g_otc.phase == 0;
    combat_tick_handler();
}

// The door's draw, seeded while its box waits (the loop's passes draw before it): SMASH's 19 of
// 20 above STR 0; UNLOCK's 99 and 5 against the chance 10 (15 - 20 with ac_bonus, at least 10).
static int dr24_k;

static void dr24_seed(void)
{
    brand_srand(&g_rand, dr24_k == 0 ? seed_for(19, 20) : seed_for(dr24_k == 1 ? 99 : 5, 100));
}

UTEST(round, DR_24_door_round)
{
    const char key[3] = {'S', 'U', 'U'};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("dr24", 0));
        thief_at_door((uint8_t)(k == 2 ? 1 : 3));
        g_otc.round = 0;
        dr24_phase_0 = false;
        timer_set_tick_handler(dr24_tick);
        dr24_k = k;
        key_at(150, -0x48);
        call_at(300, dr24_seed);
        key_at(300, (int16_t)key[k]);
        call_at(1200, quit_now);
        combat_loop();
        EXPECT_EQ(N(1), N(g_otc.round));
        EXPECT_TRUE(line_any("--- NEW ROUND ---", 0x0E));
        EXPECT_EQ(N(0x32), N(g_otc.phase));
        EXPECT_EQ(N(0), N(g_otc.order_pos));
        EXPECT_FALSE(dr24_phase_0);
        EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
        EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
        EXPECT_EQ(N(5), N(g_otc.walker.x));
        EXPECT_EQ(N(k == 2 ? 4 : 5), N(g_otc.walker.y));
        EXPECT_EQ(N(k == 2 ? 1 : 3), N(g_otc.moves));
        EXPECT_EQ(N(k == 2 ? 0x00 : 0x10), N(at(5, 4)->flags & 0x10));
        EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
    }
}

// DR-25: a walk with an enemy asleep (03h, 1 round; figure 1 unable): the door's round (SMASH
// failing) counts OPCREW.CRW down (phase 6), so the enemy wakes: no switch, phase 0, the fight's
// turn: its record in a new "curr char" block, g_party byte for byte unchanged (GD-1.0.1 PD-88);
// the enemy then slain (hp 0, at the turn's start) and the round ended (phase 6): the won fight's
// switch frees that block (the live blocks back) and makes g_party.crew[0] the active record.
// [DR-1.0.1 #313] The turn's start seen at the observer's first call in the fight's phase 1 (the
// loop's wait after the pass that began it; whichever side's turn), as combat_weapon_get's hook
// saw it (CP_313 §4).
static PARTY dr25_party;
static size_t dr25_live;
static int dr25_turns;
static bool dr25_block_ok;

static void dr25_end_round(void) { g_otc.phase = 6; }

static void dr25_turn(void)
{
    if (g_otc.phase != 1) {
        return;
    }
    dr25_turns++;
    if (dr25_turns > 1) {
        return;
    }
    dr25_block_ok = g_otc.active != NULL && g_otc.active != &g_party.crew[0] &&
                    memcmp(&dr25_party, &g_party, sizeof dr25_party) == 0 &&
                    mem_test_live() == dr25_live + 1 && g_otc.active_pos != &g_otc.walker;
    CHARACTER c = rec_of(1, 1);
    c.hp = 0;
    if (!rec_put(1, 1, &c)) {
        exit(98);
    }
    call_in(200, dr25_end_round);
}

UTEST(round, DR_25_woken_enemy)
{
    ASSERT_TRUE(scene("dr25", 2));
    figs[1].side = 1;
    figs[1].able = 0;
    CHARACTER c = rec_of(1, 1);
    cond_put(&c, 0, 0x03, 1);
    ASSERT_TRUE(rec_put(1, 1, &c));
    thief_at_door(3);
    g_otc.crew_count = 1;
    g_otc.enemy_count = 2;
    g_otc.crew_items = two_lists;
    g_otc.enemy_items = two_lists;
    g_otc.round = 0;
    memcpy(&dr25_party, &g_party, sizeof dr25_party);
    dr25_live = mem_test_live();
    dr25_turns = 0;
    dr25_block_ok = false;
    each_fn = dr25_turn; // [DR-1.0.1 #313]
    dr24_k = 0;
    key_at(150, -0x48);
    call_at(300, dr24_seed);
    key_at(300, 'S');
    call_at(2500, quit_now);
    combat_loop();
    EXPECT_TRUE(dr25_turns >= 1);
    EXPECT_TRUE(dr25_block_ok);
    EXPECT_EQ(N(2), N(g_otc.round));
    EXPECT_EQ(N(0x32), N(g_otc.phase));
    EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
    EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
    EXPECT_EQ(N(dr25_live), N(mem_test_live()));
    EXPECT_EQ(0, memcmp(&dr25_party, &g_party, sizeof dr25_party));
}

// DR-26: after a won fight's last kill the walk began with active_pos left at a figure and active
// a heap block (phase 32h, the walk's panel): the walk's button (33h -> 32h, round + 1, no switch,
// active_pos still the figure), then the turn's end set by the observer (phase 3, the locked
// door's: R-4): with turns left (order_pos 1 of 3, entry 2 ours) the real turn, then at its end the
// won fight's switch; with none (order_pos 2) the won switch at once. The block freed, the active
// record g_party.crew[0], the walker on figure 0's cell. [DR-1.0.1 #313] The real turn seen by
// combat_turn_begin's writes (undo_x figure 1's 1, the weapon's name "NOT READIED": a player's
// combatant with nothing readied), the crew's two item lists (CP_313 §4).
static int dr26_phase;
static bool dr26_kept;

static void dr26_seen(void)
{
    dr26_phase = g_otc.phase;
    dr26_kept = g_otc.active_pos == &figs[0].pos && g_otc.round == 1;
}

static void dr26_done(void) { g_otc.phase = 3; }

UTEST(round, DR_26_left_at_figure)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("dr26", 3));
        figs[2].side = 1;
        figs[2].able = 0;
        figs[2].alive = 0;
        CHARACTER c = rec_of(1, 2);
        c.hp = 0;
        ASSERT_TRUE(rec_put(1, 2, &c));
        order[0].figure = 0;
        order[1].figure = 2;
        order[2].figure = 1;
        g_otc.phase = 0x32;
        g_otc.panel = g_otc.walk_buttons;
        g_party.crew[0] = hero;
        g_otc.active = mem_alloc("test block", sizeof(CHARACTER));
        ASSERT_TRUE(g_otc.active != NULL);
        *g_otc.active = hero;
        g_otc.active_pos = &figs[0].pos;
        g_otc.order_pos = (int16_t)(k == 0 ? 1 : 2);
        g_otc.round = 0;
        g_otc.crew_count = 2; // [DR-1.0.1 #313]
        g_otc.crew_items = two_lists;
        g_otc.undo_x = 77;
        memcpy(g_otc.weapon_name, "Z", 2);
        size_t live = mem_test_live();
        dr26_phase = 0;
        dr26_kept = false;
        key_at(150, 'W');
        call_at(300, dr26_seen);
        call_at(400, dr26_done);
        if (k == 0) {
            call_at(900, dr26_done);
        }
        call_at(1500, quit_now);
        combat_loop();
        EXPECT_EQ(N(0x32), N(dr26_phase));
        EXPECT_TRUE(dr26_kept);
        EXPECT_EQ(N(k == 0 ? 1 : 77), N(g_otc.undo_x)); // [DR-1.0.1 #313]
        EXPECT_STREQ(k == 0 ? "NOT READIED" : "Z", g_otc.weapon_name);
        EXPECT_EQ(N(2), N(g_otc.round));
        EXPECT_EQ(N(0x32), N(g_otc.phase));
        EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
        EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
        EXPECT_EQ(N(5), N(g_otc.walker.x));
        EXPECT_EQ(N(5), N(g_otc.walker.y));
        EXPECT_EQ(N(live - 1), N(mem_test_live()));
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_round: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
