// [DR-1.0.1 #312] deck.target (TA-1.0.1.10 §4.1, §4.2, §4.7, §4.11, §8, AD-4, AD-12, AD-13;
// GD-1.0.1 RL-1, RL-4, PD-64, §13; coding plan CP_312 §4): game/deck's targeting, OVL14's fifteen
// (the click's cell, the facing, the figure at a cell, the line of sight, the target's panel, the
// cursors, combat_target_select, attack_result_report) and OVL15's search, ten
// (target_figure_present, target_search, the eight step checks) (SJ_decomp src/otc/OVL14.c,
// OVL15.c; docs/game/otc-attacks.md).
//
// Every case starts from the program images ([maintenance #389] no hook), in a scratch folder of
// the test's own: BOARD.CRW (40 records, record 0 "HERO", the others "M<k>") and OPCREW.CRW (its
// count word 40, then 40 records "E<k>") in the hand-off store, opened 'c' as combat_init opens
// them; OPOH.MSH in the installation; in virtual time on the fixed clock with combat_tick_handler
// and a time observer, which puts ring records or calls a case's function at set times; on a 320 x
// 200 buffer with no erase buffer, a 16 x 20 level of visible floor (flags 4, area 1) whose cell C0
// = (1, 1) is a wall, the identity font of test_panel.c, the figures' icon library, BWOOD, the main
// buttons and the target panel's: TARGET.BTN's ten (14h-1Dh, '7', '8', '9', '4', '5', '6', '1',
// '2', '3', 'X', group 100) and two more of its group, 13h 'Q' and 1Eh 'Z'. Figure 0, A, ours,
// stands at (8, 8), the order's figure. The width differs from the height, so the south guard's
// quirk shows. The expected values come from the test's own models: the coding plan's arithmetic
// (CP_312 C-2, C-3), test_panel.c's identity font, MSH blit and bar model, test_round.c's message
// lines, Borland's generator (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh); nothing expected is
// computed by src/game/deck. The rule functions run on a local OtcState with maps of their own
// (each one block of exactly width x height cells, so AddressSanitizer sees any read outside them),
// g_otc's bytes and g_rand compared before and after.
//
// [DR-1.0.1 #316] T-6.1 ports the line stepper and the projectile (coding plan CP_316 §4, C-10):
// the lines now run on real cells, so C0, which stood where the zeroed LINE_STEP's point fell under
// the stubs (CP_312 C-6), lies off every line the cases draw, and each line's blocked or clear
// cells come from the test's line model (CP_316 C-3: Bresenham's steps, equal distances x-major;
// each point's cell col + (x - 24 col + 12) / 24 with C's truncation). The scene gains a synthetic
// SPELLANM.LIB (entries 0-11 with the shipped frame counts and sizes, CP_316 C-6) and a tick
// observer in combat_tick_handler's place, which records g_timer_ticks, target_mode, the target
// cell and the spell animation's frame at each timer tick; the stubs' log checks of line_step_init,
// line_step and projectile_anim_play become the model's cells and the observer's ticks (DA-1-DA-6,
// TG-9, TG-10, TG-15, TG-20, TG-25).
//
// [DR-1.0.1 #319] TG-26 (coding plan CP_319 D-9, D12): combat_line_of_sight reads no cell outside
// the level and counts it as see-through; ai_target_at toward a goal past the top edge returns 0.
//
// Built a second time with DECK_TARGET_EXITS as test_deck_target_exits, whose target_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] TR-1, TR-2 (TA-1.0.1.12 §4.10, §6's C10 line, §10 T-3.4; TA-1.0.1.10 §4.5;
// GD-1.0.1 RL-14; coding plan CP_376 §4): the call hook's record, set by start, holds every call
// Mel reports. attack_result_report's sounds 28, 29 and 30 + the draw's quotient of 4 under
// animate, damage, the damage dice and the missile bit with the sound on, none off; the
// projectile's own hit sound after a missile's 28; the target's cry at a kill (TG-20, TG-22).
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
// the icon library, the view's first cell, the active figure's cell.
enum {
    SW = 320,
    SH = 200,
    LW = 16,
    LH = 20,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    MS = 1000000,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 20,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    VIEW_X = 2,
    VIEW_Y = 2,
    AX = 8,
    AY = 8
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

static Action acts[32];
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

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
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
static OML_CELL cells[LW * LH];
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
// 0, base 40 * k + 10 * f + 1.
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

#ifndef DECK_TARGET_EXITS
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
// hp 10, hp_max 60, move 5, level 1, class 4 (FIGHTER), race 0; no condition.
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

// A chain of buttons: ids, group, hotkeys; button k at (190 + 20 (k % 6), 20 + 12 (k / 6)), 18 x
// 10.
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

// Figure i of the block b: side, its member record first, alive and able, 1 x 1 at (x, y) on
// level 1, deck 1, icon i % 5.
static void fig_set(FIGURE *b, int i, uint8_t side, int first, int x, int y)
{
    FIGURE *f = &b[i];
    memset(f, 0, sizeof *f);
    f->side = side;
    f->first = (uint8_t)first;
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

#ifndef DECK_TARGET_EXITS
// The message boxes the cases see (gui_message_box's events), the last one's text.
static int box_n;
static char box_text[260];

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind == EV_MESSAGE_BOX) {
        box_n++;
        snprintf(box_text, sizeof box_text, "%s", ev->text != NULL ? ev->text : "");
    }
}
#endif

// [DR-1.0.1 #316] The synthetic SPELLANM.LIB (CP_316 C-6): 12 offsets, then entry e: its frame
// count n, then n frames of a size word s and a type-0 MSH of w x h (s = 9 + w h), every pixel of
// frame f 0A0h + 8e + f. Entries 0-9 as the shipped library's, 10 and 11 as entry 3.
enum { ANM_ENTRIES = 12 };
static const uint8_t anm_shape[ANM_ENTRIES][3] = {
    {5, 20, 16}, {5, 8, 8},   {5, 16, 12}, {5, 8, 8}, {6, 24, 24}, {6, 24, 24},
    {6, 24, 24}, {6, 24, 24}, {5, 20, 16}, {8, 8, 7}, {5, 8, 8},   {5, 8, 8}};
static uint8_t anm_lib[ANM_ENTRIES * 4 + 12 * 2 + 8 * (2 + 9 + 24 * 24) * ANM_ENTRIES];

static size_t anm_make(void)
{
    size_t at = ANM_ENTRIES * 4;
    for (int e = 0; e < ANM_ENTRIES; e++) {
        int n = anm_shape[e][0];
        int w = anm_shape[e][1];
        int h = anm_shape[e][2];
        anm_lib[e * 4] = (uint8_t)at;
        anm_lib[e * 4 + 1] = (uint8_t)(at >> 8);
        anm_lib[e * 4 + 2] = (uint8_t)(at >> 16);
        anm_lib[e * 4 + 3] = 0;
        put_le16(anm_lib + at, (uint16_t)n);
        at += 2;
        for (int f = 0; f < n; f++) {
            put_le16(anm_lib + at, (uint16_t)(9 + w * h));
            at += 2;
            memset(anm_lib + at, 0, 9);
            put_le16(anm_lib + at + 4, (uint16_t)w);
            put_le16(anm_lib + at + 6, (uint16_t)h);
            memset(anm_lib + at + 9, 0xA0 + 8 * e + f, (size_t)w * (size_t)h);
            at += 9 + (size_t)w * (size_t)h;
        }
    }
    return at;
}

// [DR-1.0.1 #316] The tick observer (CP_316 §4): combat_tick_handler, then the tick's
// g_timer_ticks, target_mode, target cell and the spell animation's frame.
enum { OBS_MAX = 1024 };

typedef struct Obs {
    uint16_t timer;
    int16_t mode, tx, ty;
    int8_t frame;
} Obs;

static Obs obs[OBS_MAX];
static int obs_n;

static void obs_tick(void)
{
    combat_tick_handler();
    if (obs_n < OBS_MAX) {
        obs[obs_n] = (Obs){g_timer_ticks, g_otc.target_mode, g_otc.target_x, g_otc.target_y,
                           g_otc.spell_anim.frame};
    }
    obs_n++;
}

// The scene: start(leaf); the target (no erase buffer) current and cleared; the font; the level of
// visible floor (tile 0, flags 4, area 1), C0 (1, 1) a wall (5); the tile, icon and BWOOD images;
// the view (2, 2), row and col 3, margin 2; the crew files opened; OPOH.MSH; SPELLANM.LIB opened
// 'c' as spellanm_file (#316); the main chain and the
// target chain, the panel the main one; the figures' block zeroed and nfig figures: A (ours,
// record 0, facing 0) at (8, 8), figure i > 0 ours, record i, at (1 + i, 16); the order entry i
// figure i, order_pos 0, A the active one with a copy of record 0 as the active record (the
// message lines' status panel draws it); phase 1; combat_delay 0, no sound, bars or button
// animations; the weapon "SWORD"; virtual time from 0 with the observer and the tick observer
// (combat_tick_handler, then the record: #316).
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
    lvl.h.height = LH;
    for (int i = 0; i < LW * LH; i++) {
        cells[i].tile = 0;
        cells[i].flags = 0x04;
        cells[i].area = 1;
    }
    cells[1 * LW + 1].flags = 0x05;
    lvl.cells = cells;
    for (int t = 0; t < TILES; t++) {
        msh_put(tiles + (size_t)t * TILE, PIX, PIX, (uint8_t)(100 + t));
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
        !inst_put("OPOH.MSH", opoh, sizeof opoh) ||
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !content_set_installation(game)) {
        return false;
    }
    g_otc.spellanm_file = file_open("spellanm.lib", "c");
    if (g_otc.spellanm_file == NULL) {
        return false;
    }
    static const int16_t main_ids[7] = {0x14, 0x17, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    static const int16_t target_ids[12] = {0x14, 0x15, 0x16, 0x17, 0x18, 0x19,
                                           0x1A, 0x1B, 0x1C, 0x1D, 0x13, 0x1E};
    g_otc.main_buttons = chain_make(main_ids, 7, 100, "XKABCDE");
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
        fig_set(figs, i, 0, i, i == 0 ? AX : 1 + i, i == 0 ? AY : 16);
        order[i].figure = (uint8_t)i;
    }
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = (int16_t)nfig;
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    record_make('M', 0, &hero);
    g_otc.active = &hero;
    g_otc.phase = 1;
    snprintf(g_otc.weapon_name, sizeof g_otc.weapon_name, "SWORD");
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    acts_n = 0;
#ifndef DECK_TARGET_EXITS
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
    obs_n = 0;
    timer_set_tick_handler(obs_tick);
    return true;
}

// ------------------------------------------------------------------------------ the rule state

static OtcState ls;
static FIGURE lf[FMAX];
static COMBAT_ORDER lorder[FMAX];
static OML_LEVEL lmap;

// lmap a level of w x h visible floor (flags 4, area 1) in one block of exactly w x h cells, C0
// (1, 1) a wall when it lies inside; the block of the last call freed.
static void lmap_make(int w, int h)
{
    free(lmap.cells);
    memset(&lmap, 0, sizeof lmap);
    lmap.h.width = (uint8_t)w;
    lmap.h.height = (uint8_t)h;
    size_t n = (size_t)w * (size_t)h;
    lmap.cells = malloc(n == 0 ? 1 : n * sizeof(OML_CELL));
    if (lmap.cells == NULL) {
        exit(98);
    }
    for (size_t i = 0; i < n; i++) {
        lmap.cells[i].tile = 0;
        lmap.cells[i].flags = 0x04;
        lmap.cells[i].area = 1;
    }
    if (w > 1 && h > 1) {
        lmap.cells[1 * w + 1].flags = 0x05;
    }
}

// ls on lmap (w x h): margin 2, the view (2, 2), the crew files of g_otc, figure 0 (A, ours, record
// 0) at (8, 8) facing 0, the order's figure, figure_count 1.
static void ls_make(int w, int h)
{
    lmap_make(w, h);
    memset(&ls, 0, sizeof ls);
    memset(lf, 0, sizeof lf);
    memset(lorder, 0, sizeof lorder);
    ls.map = &lmap;
    ls.margin = 2;
    ls.view_cell = (int16_t)(VIEW_Y * w + VIEW_X);
    ls.view_row = 3;
    ls.view_col = 3;
    ls.board_file = g_otc.board_file;
    ls.opcrew_file = g_otc.opcrew_file;
    ls.figures = lf;
    ls.init_order = lorder;
    fig_set(lf, 0, 0, 0, AX, AY);
    ls.figure_count = 1;
    ls.order_pos = 0;
    ls.active_pos = &lf[0].pos;
}

#ifdef DECK_TARGET_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// A record name of 26 bytes without a NUL.
static void name_unended(CHARACTER *c) { memset(c->name, 'A', sizeof c->name); }

// TGX-1: AD-12 (c): the south step on a 16 x 12 map from row 11, the new cell past the cells.
UTEST(target_exit, TGX_1_step_s_row_12)
{
    (void)utest_result;
    if (!scene("tgx1", 1)) {
        exit(98);
    }
    ls_make(16, 12);
    marker("TGX-1");
    (void)target_step_ok_s(&ls, 8, 11, 20);
    returned();
}

// TGX-2: AD-12 (b): the line of sight past neighbours on a map of width 0.
UTEST(target_exit, TGX_2_sight_width_0)
{
    (void)utest_result;
    if (!scene("tgx2", 1)) {
        exit(98);
    }
    ls_make(0, 0);
    marker("TGX-2");
    (void)combat_line_of_sight(&ls, 5, 5, 7, 5);
    returned();
}

// TGX-3: AD-12 (b): a click inside the view on a map of width 0.
UTEST(target_exit, TGX_3_click_width_0)
{
    (void)utest_result;
    if (!scene("tgx3", 1)) {
        exit(98);
    }
    ls_make(0, 0);
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    ev.type = 3;
    ev.x = 40;
    ev.y = 40;
    int16_t x = 0;
    int16_t y = 0;
    marker("TGX-3");
    target_click_to_cell(&ls, &x, &y, &ev, 3);
    returned();
}

// The cursor on figure 1 (ours, record 1 as c) at (9, 8).
static void panel_figure(const CHARACTER *c)
{
    fig_set(figs, 1, 0, 1, 9, 8);
    g_otc.figure_count = 2;
    g_otc.target_x = 9;
    g_otc.target_y = 8;
    if (!rec_put(0, 1, c)) {
        exit(98);
    }
}

// TGX-4: AD-12 (c): our record of race 7, past the seven names.
UTEST(target_exit, TGX_4_race_7)
{
    (void)utest_result;
    if (!scene("tgx4", 1)) {
        exit(98);
    }
    CHARACTER c = rec_of(0, 1);
    c.race = 7;
    panel_figure(&c);
    marker("TGX-4");
    target_info_draw(3);
    returned();
}

// TGX-5: AD-12 (c): the panel's name without a NUL.
UTEST(target_exit, TGX_5_panel_name)
{
    (void)utest_result;
    if (!scene("tgx5", 1)) {
        exit(98);
    }
    CHARACTER c = rec_of(0, 1);
    name_unended(&c);
    panel_figure(&c);
    marker("TGX-5");
    target_info_draw(3);
    returned();
}

// The report's figures: A attacks figure 1 (the enemy's, record 1) at (8, 7) with a hit.
static void report_scene(ATTACK_RESULT *r, ITEM *w)
{
    fig_set(figs, 1, 1, 1, 8, 7);
    g_otc.figure_count = 2;
    memset(r, 0, sizeof *r);
    memset(w, 0, sizeof *w);
    r->report = 1;
    r->damage = 5;
    r->hits = 1;
    r->killed = 1;
    snprintf(r->verb, sizeof r->verb, "HITS");
}

// TGX-6: AD-12 (c): the attacker's name without a NUL.
UTEST(target_exit, TGX_6_attacker_name)
{
    (void)utest_result;
    if (!scene("tgx6", 1)) {
        exit(98);
    }
    ATTACK_RESULT r;
    ITEM w;
    report_scene(&r, &w);
    CHARACTER c = rec_of(0, 0);
    name_unended(&c);
    if (!rec_put(0, 0, &c)) {
        exit(98);
    }
    marker("TGX-6");
    attack_result_report(&r, &w, &figs[0], &figs[1]);
    returned();
}

// TGX-7: AD-12 (c): the target's name without a NUL, killed 1.
UTEST(target_exit, TGX_7_target_name)
{
    (void)utest_result;
    if (!scene("tgx7", 1)) {
        exit(98);
    }
    ATTACK_RESULT r;
    ITEM w;
    report_scene(&r, &w);
    CHARACTER c = rec_of(1, 1);
    name_unended(&c);
    if (!rec_put(1, 1, &c)) {
        exit(98);
    }
    marker("TGX-7");
    attack_result_report(&r, &w, &figs[0], &figs[1]);
    returned();
}

// TGX-8: AD-12 (c): order_pos at figures_max (20).
UTEST(target_exit, TGX_8_order_pos_20)
{
    (void)utest_result;
    if (!scene("tgx8", 1)) {
        exit(98);
    }
    ls_make(LW, LH);
    ls.order_pos = FMAX;
    FIGURE *f = NULL;
    marker("TGX-8");
    (void)target_figure_at(&ls, &f, AX, AY, 1);
    returned();
}

// TGX-9: AD-12 (c): the order's figure byte at figures_max.
UTEST(target_exit, TGX_9_figure_20)
{
    (void)utest_result;
    if (!scene("tgx9", 1)) {
        exit(98);
    }
    ls_make(LW, LH);
    lorder[0].figure = FMAX;
    marker("TGX-9");
    (void)target_figure_present(&ls, 1, AX, AY);
    returned();
}

// TGX-10: the same order through target_search.
UTEST(target_exit, TGX_10_search_figure_20)
{
    (void)utest_result;
    if (!scene("tgx10", 1)) {
        exit(98);
    }
    ls_make(LW, LH);
    lorder[0].figure = FMAX;
    int16_t x = AX;
    int16_t y = AY;
    marker("TGX-10");
    (void)target_search(&ls, 2, &x, &y, 0, 3, 1);
    returned();
}

// TGX-11: AD-12 (c): the search from (0, -1), its start cell before the cells.
UTEST(target_exit, TGX_11_search_row_minus_1)
{
    (void)utest_result;
    if (!scene("tgx11", 1)) {
        exit(98);
    }
    ls_make(LW, LH);
    int16_t x = 0;
    int16_t y = -1;
    marker("TGX-11");
    (void)target_search(&ls, 2, &x, &y, 0, 3, 1);
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

// The outputs' marks, which a call that writes none leaves.
static FIGURE fig_mark;
static CHARACTER char_mark;

// The cell (x, y) of lmap.
static OML_CELL *lat(int x, int y) { return &lmap.cells[y * lmap.h.width + x]; }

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

// A mouse record (press 3, release 2) at (x, y) at ms milliseconds of virtual time.
static void mouse_at(int ms, int16_t type, int16_t x, int16_t y)
{
    Action *a = act_at_ns((uint64_t)ms * MS, A_REC);
    a->type = type;
    a->code = 1;
    a->x = x;
    a->y = y;
}

// fn at ms milliseconds of virtual time.
static void call_at(int ms, void (*fn)(void)) { act_at_ns((uint64_t)ms * MS, A_CALL)->fn = fn; }

// ESC at 4 s and after, so that a choice the case does not end still ends (its result then
// fails the case's checks).
static void safety_escs(void)
{
    for (int k = 0; k < 4; k++) {
        key_at(4000 + 300 * k, 0x1B);
    }
}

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

// The identity font's text at (x, y) is color: each of its pixels (test_panel.c's font model),
// and the text has pixels.
static bool text_at(int x, int y, const char *text, uint8_t color)
{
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

// The message box's line k holds text in color (test_round.c's).
static bool line_is(int k, const char *text, uint8_t color)
{
    if (text_at(11, 159 + 7 * k, text, color)) {
        return true;
    }
    // The first pixel of the line's model that differs, its place and colour.
    int x = 11;
    int y = 159 + 7 * k;
    for (const char *s = text; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int c = 0; c < 8; c++) {
                if ((bits & (0x80 >> c)) != 0 && x + c < SW &&
                    tgt->bits[(y + r) * SW + x + c] != color) {
                    fprintf(stderr, "line %d is not \"%s\" in %02X: at '%c' (%d, %d) %02X\n", k,
                            text, color, *s, x + c, y + r, tgt->bits[(y + r) * SW + x + c]);
                    return false;
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    fprintf(stderr, "line %d is not \"%s\" in %02X\n", k, text, color);
    return false;
}

// The message box empty: rows 159-199 of the target 0, msg_line 0, msg_lines 4.
static void msg_reset(void)
{
    memset(tgt->bits + 159 * SW, 0, (size_t)(SH - 159) * SW);
    g_otc.msg_line = 0;
    g_otc.msg_lines = 4;
}

// ------------------------------------------------------------------------------ the panel model

static uint8_t want[SW * SH];

static void m_put(long off, uint8_t c)
{
    if (off >= 0 && off < (long)SW * SH) {
        want[off] = c;
    }
}

// The identity font's text at (x, y) in color, at the bitmap offset as font_draw_char writes it.
static void m_text(int x, int y, uint8_t color, const char *s)
{
    for (; *s != '\0'; s++) {
        uint8_t b = (uint8_t)*s;
        if (b < 0x20 || b > 0x7F) {
            continue;
        }
        for (int r = 0; r < 6; r++) {
            uint8_t bits = r < 3 ? b : (uint8_t)(b << 4);
            for (int c = 0; c < 8; c++) {
                if ((bits & (0x80 >> c)) != 0) {
                    m_put((long)(y + r) * SW + x + c, color);
                }
            }
        }
        x += b == ' ' ? 2 : 6;
    }
}

static void m_shadow(int x, int y, uint8_t color, uint8_t dark, const char *s)
{
    m_text(x, y, dark, s);
    m_text(x - 1, y - 1, color, s);
}

// A type-0 MSH at (x, y).
static void m_blit(const uint8_t *img, int x, int y)
{
    int w = img[4] | img[5] << 8;
    int h = img[6] | img[7] << 8;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            m_put((long)(y + j) * SW + x + i, img[9 + j * w + i]);
        }
    }
}

static void m_rect(int x1, int y1, int x2, int y2, uint8_t c)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            m_put((long)y * SW + x, c);
        }
    }
}

// gui_draw_bar: the face, the dark top and right, the light bottom and left, the fill.
static void m_bar(int x, int y, uint8_t color, int width, int fill, uint8_t light, uint8_t face,
                  uint8_t dark)
{
    m_rect(x, y - 1, x + width, y + 4, face);
    m_rect(x, y - 1, x + width, y - 1, dark);
    m_rect(x + width, y - 1, x + width, y + 4, dark);
    m_rect(x, y + 4, x + width, y + 4, light);
    m_rect(x, y - 1, x, y + 4, light);
    if (fill > 0) {
        m_rect(x + 1, y, x + fill - 1, y + 3, color);
    }
}

// The original's ((value x width) << 12) / divisor >> 12: the product wrapped to 32 bits, the
// quotient truncated, the shift a floor (test_panel.c's arithmetic).
static long long m_value(int value, int width, int divisor)
{
    uint32_t p = (uint32_t)((long long)value * width * 4096);
    long long ps = p >= 0x80000000u ? (long long)p - 0x100000000LL : (long long)p;
    long long q = ps / divisor;
    long long qs = (long long)(int32_t)(uint32_t)((unsigned long long)q & 0xFFFFFFFFu);
    long long v = qs / 4096;
    if (qs < 0 && qs % 4096 != 0) {
        v--;
    }
    return v;
}

static uint8_t m_color(long long v) { return v > 30 ? 2 : v > 15 ? 0x0E : 4; }

static int m_fill(long long v)
{
    uint16_t low = (uint16_t)((unsigned long long)v & 0xFFFFu);
    return low < 0x8000u ? low : (int)low - 0x10000;
}

// The first pixel where the target differs from want, -1 when none; it on stderr.
static long first_diff(void)
{
    for (long i = 0; i < (long)SW * SH; i++) {
        if (tgt->bits[i] != want[i]) {
            fprintf(stderr, "pixel (%ld, %ld) is %02X, want %02X\n", i % SW, i / SW, tgt->bits[i],
                    want[i]);
            return i;
        }
    }
    return -1;
}

// The test's reference of target_info_draw's calls (CP_312 C-2) for the record c of a figure of
// side, the condition line cond, in the box colours B0h/B7h/BFh; c NULL: BWOOD only. The bar of a
// maximum of 0 is GD-1.0.1 PD-64's (full green while hp > 0, else empty red).
static void m_target(const CHARACTER *c, int side, const char *cond)
{
    const uint8_t light = 0xB0;
    const uint8_t face = 0xB7;
    const uint8_t dark = 0xBF;
    static const char *const races[7] = {"HUMAN", "HALFLING", "HALF ELF", "GNOME",
                                         "ELF",   "DWARF",    ""};
    char buf[64];
    memset(want, 0, sizeof want);
    m_blit(bwood, 184, 106);
    if (c == NULL) {
        return;
    }
    m_shadow(188, 109, 0x0B, dark, c->name);
    if (side == 0) {
        snprintf(buf, sizeof buf, "%s %s", races[c->race], class_name(c->class_bits));
        m_shadow(188, 116, 0x0F, dark, buf);
        snprintf(buf, sizeof buf, "AC: %d", 10 - c->ac_bonus);
        m_shadow(273, 116, 0x0F, dark, buf);
    }
    m_shadow(188, 123, 0x0F, dark, "HIT POINTS:");
    if (g_prefs.hp_bars == 0 && side == 0) {
        m_shadow(251, 123, 0x0F, dark, "/");
        snprintf(buf, sizeof buf, "%d", c->hp);
        m_shadow(238, 123, 0x0F, dark, buf);
        snprintf(buf, sizeof buf, "%d", c->hp_max);
        m_shadow(260, 123, 0x0F, dark, buf);
    } else if (c->hp_max == 0) {
        m_bar(243, 123, c->hp > 0 ? 2 : 4, 70, c->hp > 0 ? 70 : 0, light, face, dark);
    } else {
        long long v = m_value(c->hp, 70, c->hp_max);
        m_bar(243, 123, m_color(v), 70, m_fill(v), light, face, dark);
    }
    m_shadow(188, 130, 0x0F, dark, "MOVE LEFT:");
    if (g_otc.moves == 0) {
        m_shadow(243, 130, 0x0F, dark, "NONE");
    } else if (g_prefs.hp_bars == 0 && side == 0) {
        m_shadow(247, 130, 0x0F, dark, "/");
        snprintf(buf, sizeof buf, "%d", c->move);
        m_shadow(234, 130, 0x0F, dark, buf);
        m_shadow(256, 130, 0x0F, dark, buf);
    } else {
        m_bar(243, 130, 2, 70, 70, light, face, dark);
    }
    m_shadow(188, 137, 0x0F, dark, "WEAPON:");
    m_shadow(226, 137, 0x11, dark, g_otc.weapon_name);
    if (cond[0] != '\0') {
        m_shadow(188, 144, 0x0A, dark, cond);
    }
}

// The cursor on figure 1 (side, record 1 of that side's file as c) at (9, 8); the order's figure
// A (ours).
static bool panel_figure(int side, const CHARACTER *c)
{
    fig_set(figs, 1, (uint8_t)side, 1, 9, 8);
    g_otc.figure_count = 2;
    g_otc.target_x = 9;
    g_otc.target_y = 8;
    return rec_put(side, 1, c);
}

// target_info_draw(mode) on a clear screen in the box colours equals m_target(c, side, cond), the
// record freed.
static bool panel_is(int16_t mode, const CHARACTER *c, int side, const char *cond)
{
    memset(tgt->bits, 0, (size_t)SW * SH);
    gui_set_colors(0xB0, 0xB7, 0xBF);
    size_t live = mem_test_live();
    target_info_draw(mode);
    m_target(c, side, cond);
    return first_diff() == -1 && mem_test_live() == live;
}

// ------------------------------------------------------------------ TG-1-TG-4: the step checks

typedef int16_t (*StepFn)(const OtcState *s, int16_t x, int16_t y, int16_t range);

// The eight in the order NE, NW, SE, SW, N, S, W, E, with their steps.
static const StepFn steps[8] = {target_step_ok_ne, target_step_ok_nw, target_step_ok_se,
                                target_step_ok_sw, target_step_ok_n,  target_step_ok_s,
                                target_step_ok_w,  target_step_ok_e};
static const int step_dx[8] = {1, -1, 1, -1, 0, 0, -1, 1};
static const int step_dy[8] = {-1, -1, 1, 1, -1, 1, 0, 0};

// TG-1: the straight guards, lim = 16 - 2 = 14: N refuses y 2 and takes 3; S refuses 14 (the row
// test against the width, not the 20 rows) and takes 13; W refuses x 2, takes 3; E refuses 14,
// takes 13.
UTEST(target, TG_1_straight_guards)
{
    ASSERT_TRUE(scene("tg1", 1));
    ls_make(LW, LH);
    rule_begin();
    EXPECT_EQ(N(0), N(target_step_ok_n(&ls, 8, 2, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_n(&ls, 8, 3, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_s(&ls, 8, 14, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_s(&ls, 8, 13, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_w(&ls, 2, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_w(&ls, 3, 8, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_e(&ls, 14, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_e(&ls, 13, 8, 20)));
    EXPECT_TRUE(rule_kept());
}

// TG-2: the diagonal guards, each with the other passing: NE y 2/3, x 13/12; NW y 2/3, x 2/3; SE
// y 13/12, x 13/12; SW y 13/12, x 2/3.
UTEST(target, TG_2_diagonal_guards)
{
    ASSERT_TRUE(scene("tg2", 1));
    ls_make(LW, LH);
    rule_begin();
    EXPECT_EQ(N(0), N(target_step_ok_ne(&ls, 8, 2, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_ne(&ls, 8, 3, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_ne(&ls, 13, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_ne(&ls, 12, 8, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_nw(&ls, 8, 2, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_nw(&ls, 8, 3, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_nw(&ls, 2, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_nw(&ls, 3, 8, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_se(&ls, 8, 13, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_se(&ls, 8, 12, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_se(&ls, 13, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_se(&ls, 12, 8, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_sw(&ls, 8, 13, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_sw(&ls, 8, 12, 20)));
    EXPECT_EQ(N(0), N(target_step_ok_sw(&ls, 2, 8, 20)));
    EXPECT_EQ(N(1), N(target_step_ok_sw(&ls, 3, 8, 20)));
    EXPECT_TRUE(rule_kept());
}

// TG-3: each of the eight from (8, 8), the new cell's flags 1; 2; 2|10h; 2|20h; 2|10h|20h; 10h; 8;
// 0 (not visible): 0, 0, 0, 1, 1, 1, 1, 1.
UTEST(target, TG_3_new_cell)
{
    static const uint8_t flags[8] = {0x01, 0x02, 0x12, 0x22, 0x32, 0x10, 0x08, 0x00};
    static const int want_ok[8] = {0, 0, 0, 1, 1, 1, 1, 1};
    ASSERT_TRUE(scene("tg3", 1));
    ls_make(LW, LH);
    rule_begin();
    for (int d = 0; d < 8; d++) {
        for (int k = 0; k < 8; k++) {
            OML_CELL *c = lat(AX + step_dx[d], AY + step_dy[d]);
            c->flags = flags[k];
            EXPECT_EQ(N(want_ok[k]), N(steps[d](&ls, AX, AY, 20)));
            c->flags = 0x04;
        }
    }
    EXPECT_TRUE(rule_kept());
}

// The step d whose new cell lies (a, b) cells from A along the step's own signs, range r.
static int16_t step_to(int d, int a, int b, int16_t r)
{
    int nx = AX + (step_dx[d] != 0 ? step_dx[d] : 1) * a;
    int ny = AY + (step_dy[d] != 0 ? step_dy[d] : 1) * b;
    return steps[d](&ls, (int16_t)(nx - step_dx[d]), (int16_t)(ny - step_dy[d]), r);
}

// TG-4: the range from A at (8, 8), R 2: each diagonal to cells (2, 3), (3, 2) and (2, 2) columns
// and rows away: 0, 0, 1; N and S 2 rows away with the column 6 off: 1, 3 rows: 0; W and E 2
// columns away with the row 5 off: 1, 3 columns: 0; then R 0 one cell away in every direction: 0.
UTEST(target, TG_4_range)
{
    ASSERT_TRUE(scene("tg4", 1));
    ls_make(LW, LH);
    rule_begin();
    for (int d = 0; d < 4; d++) {
        EXPECT_EQ(N(0), N(step_to(d, 2, 3, 2)));
        EXPECT_EQ(N(0), N(step_to(d, 3, 2, 2)));
        EXPECT_EQ(N(1), N(step_to(d, 2, 2, 2)));
    }
    for (int d = 4; d < 6; d++) {
        EXPECT_EQ(N(1), N(step_to(d, 6, 2, 2)));
        EXPECT_EQ(N(0), N(step_to(d, 0, 3, 2)));
    }
    for (int d = 6; d < 8; d++) {
        EXPECT_EQ(N(1), N(step_to(d, 2, 5, 2)));
        EXPECT_EQ(N(0), N(step_to(d, 3, 0, 2)));
    }
    for (int d = 0; d < 8; d++) {
        EXPECT_EQ(N(0), N(steps[d](&ls, AX, AY, 0)));
    }
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------------------------ TG-5: the cursors

static void view_set(int16_t cell, int16_t row, int16_t col)
{
    g_otc.view_cell = cell;
    g_otc.view_row = row;
    g_otc.view_col = col;
}

static bool view_is(int16_t cell, int16_t row, int16_t col)
{
    bool ok = g_otc.view_cell == cell && g_otc.view_row == row && g_otc.view_col == col;
    if (!ok) {
        fprintf(stderr, "view %d %d %d, want %d %d %d\n", g_otc.view_cell, g_otc.view_row,
                g_otc.view_col, cell, row, col);
    }
    return ok;
}

// TG-5: on g_otc (width 16): N at view_row 2 -> row 1, at 1 -> view_cell - 16; S at 3 -> 4, at 4
// -> + 16; W at view_col 2 -> col 1, at 1 -> - 1; E at 4 -> 5, at 5 -> + 1; the diagonals both
// parts; N at row 1 with view_cell 5 -> -11 (no clamp); the coordinates and returns +/- 1.
UTEST(target, TG_5_cursors)
{
    ASSERT_TRUE(scene("tg5", 1));
    view_set(50, 2, 3);
    EXPECT_EQ(N(7), N(target_cursor_n(8)));
    EXPECT_TRUE(view_is(50, 1, 3));
    view_set(50, 1, 3);
    EXPECT_EQ(N(7), N(target_cursor_n(8)));
    EXPECT_TRUE(view_is(34, 1, 3));
    view_set(50, 3, 3);
    EXPECT_EQ(N(9), N(target_cursor_s(8)));
    EXPECT_TRUE(view_is(50, 4, 3));
    view_set(50, 4, 3);
    EXPECT_EQ(N(9), N(target_cursor_s(8)));
    EXPECT_TRUE(view_is(66, 4, 3));
    view_set(50, 3, 2);
    EXPECT_EQ(N(7), N(target_cursor_w(8)));
    EXPECT_TRUE(view_is(50, 3, 1));
    view_set(50, 3, 1);
    EXPECT_EQ(N(7), N(target_cursor_w(8)));
    EXPECT_TRUE(view_is(49, 3, 1));
    view_set(50, 3, 4);
    EXPECT_EQ(N(9), N(target_cursor_e(8)));
    EXPECT_TRUE(view_is(50, 3, 5));
    view_set(50, 3, 5);
    EXPECT_EQ(N(9), N(target_cursor_e(8)));
    EXPECT_TRUE(view_is(51, 3, 5));
    int16_t x = 8;
    int16_t y = 8;
    view_set(50, 2, 4);
    target_cursor_ne(&x, &y);
    EXPECT_TRUE(view_is(50, 1, 5));
    EXPECT_EQ(N(9), N(x));
    EXPECT_EQ(N(7), N(y));
    view_set(50, 1, 5);
    target_cursor_ne(&x, &y);
    EXPECT_TRUE(view_is(35, 1, 5));
    view_set(50, 2, 2);
    target_cursor_nw(&x, &y);
    EXPECT_TRUE(view_is(50, 1, 1));
    EXPECT_EQ(N(9), N(x));
    EXPECT_EQ(N(5), N(y));
    view_set(50, 1, 1);
    target_cursor_nw(&x, &y);
    EXPECT_TRUE(view_is(33, 1, 1));
    view_set(50, 3, 4);
    target_cursor_se(&x, &y);
    EXPECT_TRUE(view_is(50, 4, 5));
    EXPECT_EQ(N(9), N(x));
    EXPECT_EQ(N(5), N(y));
    view_set(50, 4, 5);
    target_cursor_se(&x, &y);
    EXPECT_TRUE(view_is(67, 4, 5));
    view_set(50, 3, 2);
    target_cursor_sw(&x, &y);
    EXPECT_TRUE(view_is(50, 4, 1));
    EXPECT_EQ(N(9), N(x));
    EXPECT_EQ(N(7), N(y));
    view_set(50, 4, 1);
    target_cursor_sw(&x, &y);
    EXPECT_TRUE(view_is(65, 4, 1));
    view_set(5, 1, 3);
    EXPECT_EQ(N(-1), N(target_cursor_n(0)));
    EXPECT_TRUE(view_is(-11, 1, 3));
}

// ------------------------------------------------------------------ TG-6: the facing

// TG-6: from (8, 8) to (8, 8), (9, 9), (9, 10), (10, 6), (9, 6), (5, 8), (5, 7), (7, 7), (5, 9),
// (8, 7), (8, 9): 3, 3, 1, 3, 0, 1, 0, 0, 1, 0, 1, never 2; only the facing written.
UTEST(target, TG_6_facing)
{
    static const int to[11][2] = {{8, 8}, {9, 9}, {9, 10}, {10, 6}, {9, 6}, {5, 8},
                                  {5, 7}, {7, 7}, {5, 9},  {8, 7},  {8, 9}};
    static const int facing[11] = {3, 3, 1, 3, 0, 1, 0, 0, 1, 0, 1};
    ASSERT_TRUE(scene("tg6", 1));
    ls_make(LW, LH);
    rule_begin();
    for (int k = 0; k < 11; k++) {
        lf[0].pos.facing = 2;
        OtcState before = ls;
        FIGURE fig_before = lf[0];
        active_face_cell(&ls, (int16_t)to[k][0], (int16_t)to[k][1]);
        EXPECT_EQ(N(facing[k]), N(lf[0].pos.facing));
        fig_before.pos.facing = lf[0].pos.facing;
        EXPECT_EQ(0, memcmp(&fig_before, &lf[0], sizeof fig_before));
        EXPECT_EQ(0, memcmp(&before, &ls, sizeof before));
    }
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------------------------ TG-7: the figure at a cell

// The figure at (x, y) in mode, and present alike: want the figure index (its record's name) or
// -1; *fig untouched with none; the record freed.
static bool at_is(int16_t mode, int x, int y, int fig_i, const char *name)
{
    FIGURE *f = &fig_mark;
    size_t live = mem_test_live();
    CHARACTER *c = target_figure_at(&ls, &f, (int16_t)x, (int16_t)y, mode);
    int16_t present = target_figure_present(&ls, mode, (int16_t)x, (int16_t)y);
    bool ok;
    if (fig_i < 0) {
        ok = c == NULL && f == &fig_mark && present == 0;
    } else {
        ok = c != NULL && f == &lf[fig_i] && strcmp(c->name, name) == 0 && present == 1;
    }
    if (c != NULL) {
        mem_free(c, NULL);
    }
    ok = ok && mem_test_live() == live;
    if (!ok) {
        fprintf(stderr, "mode %d at (%d, %d): want %d\n", mode, x, y, fig_i);
    }
    return ok;
}

// TG-7: A ours (5, 5), the order's; B enemy (6, 5); C ours (7, 5), unconscious only; D enemy
// (8, 5) on level 2; E enemy (6, 5); F enemy (9, 5), the last below figure_count, deck 2; G enemy
// (10, 5) at figure_count. Mode 2 at (6, 5): B (record E2, not E's E3), at (5, 5): none; 3 at
// (5, 5): A, (6, 5): none; 5 at (7, 5): C; 3 at (7, 5): none; 1 at (8, 5): none, (9, 5): F,
// (10, 5): none; 0 and 4 at (6, 5): B.
UTEST(target, TG_7_figure_at)
{
    ASSERT_TRUE(scene("tg7", 1));
    ls_make(LW, LH);
    fig_set(lf, 0, 0, 0, 5, 5);
    fig_set(lf, 1, 1, 2, 6, 5);
    fig_set(lf, 2, 0, 1, 7, 5);
    lf[2].alive = 0;
    lf[2].unconscious = 1;
    fig_set(lf, 3, 1, 4, 8, 5);
    lf[3].pos.level = 2;
    fig_set(lf, 4, 1, 3, 6, 5);
    fig_set(lf, 5, 1, 5, 9, 5);
    lf[5].pos.deck = 2;
    fig_set(lf, 6, 1, 6, 10, 5);
    ls.figure_count = 6;
    rule_begin();
    EXPECT_TRUE(at_is(2, 6, 5, 1, "E2"));
    EXPECT_TRUE(at_is(2, 5, 5, -1, NULL));
    EXPECT_TRUE(at_is(3, 5, 5, 0, "HERO"));
    EXPECT_TRUE(at_is(3, 6, 5, -1, NULL));
    EXPECT_TRUE(at_is(5, 7, 5, 2, "M1"));
    EXPECT_TRUE(at_is(3, 7, 5, -1, NULL));
    EXPECT_TRUE(at_is(1, 8, 5, -1, NULL));
    EXPECT_TRUE(at_is(1, 9, 5, 5, "E5"));
    EXPECT_TRUE(at_is(1, 10, 5, -1, NULL));
    EXPECT_TRUE(at_is(0, 6, 5, 1, "E2"));
    EXPECT_TRUE(at_is(4, 6, 5, 1, "E2"));
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------------------------ TG-8-TG-11: the line of sight

// TG-8: neighbours, all four cells walls: 1, nothing logged.
UTEST(target, TG_8_neighbours)
{
    ASSERT_TRUE(scene("tg8", 1));
    ls_make(LW, LH);
    lat(5, 5)->flags = 1;
    lat(6, 6)->flags = 1;
    lat(4, 5)->flags = 1;
    lat(5, 4)->flags = 1;
    rule_begin();
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 6, 6)));
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 5, 5)));
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 4, 5, 5, 4)));
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------- [DR-1.0.1 #316] the line model (CP_316 C-3)

// The stepper as the test models it (lines_model.py's rules): Bresenham's error 2 minor - major,
// a diagonal step at an error of 0 or more, equal distances x-major, a line with equal x vertical;
// the end test on the major coordinate only (not short of the end), a straight line's on equality.
typedef struct LModel {
    int x, y, x2, y2, sx, sy, minor, major, err;
    bool xmaj, straight;
} LModel;

static void lm_init(LModel *m, int x1, int y1, int x2, int y2)
{
    int dx = abs(x2 - x1);
    int dy = abs(y2 - y1);
    m->x = x1;
    m->y = y1;
    m->x2 = x2;
    m->y2 = y2;
    m->sx = x2 > x1 ? 1 : -1;
    m->sy = y2 > y1 ? 1 : -1;
    m->xmaj = dx != 0 && dx >= dy;
    m->straight = dx == 0 || dy == 0;
    m->major = m->xmaj ? dx : dy;
    m->minor = m->xmaj ? dy : dx;
    m->err = 2 * m->minor - m->major;
}

// One step past any end (line_step_unbounded's at speed 1).
static void lm_step(LModel *m)
{
    if (!m->straight) {
        if (m->err < 0) {
            m->err += 2 * m->minor;
        } else {
            if (m->xmaj) {
                m->y += m->sy;
            } else {
                m->x += m->sx;
            }
            m->err += 2 * (m->minor - m->major);
        }
    }
    if (m->xmaj) {
        m->x += m->sx;
    } else {
        m->y += m->sy;
    }
}

// The end reached: the major coordinate no longer short of the end's.
static bool lm_end(const LModel *m)
{
    if (m->straight) {
        return m->xmaj ? m->x == m->x2 : m->y == m->y2;
    }
    if (m->xmaj) {
        return m->sx > 0 ? m->x >= m->x2 : m->x <= m->x2;
    }
    return m->sy > 0 ? m->y >= m->y2 : m->y <= m->y2;
}

// line_step at speed: 1 when the end test fails before a step (nothing moved by that step).
static int lm_call(LModel *m, int speed)
{
    for (int i = 0; i < speed; i++) {
        if (lm_end(m)) {
            return 1;
        }
        lm_step(m);
    }
    return 0;
}

// The cell of a point in the view of vc on a map w wide: col + (x - 24 col + 12) / 24, likewise
// on y, with C's truncation (CP_312 C-2; GD-1.0.1 §13 line 511).
static int cell_of(int p, int origin) { return origin + (p - PIX * origin + PIX / 2) / PIX; }

enum { SIGHT_MAX = 64 };
static int sight_n;
static int sight_xy[SIGHT_MAX][2];
static int sight_pts[SIGHT_MAX];

// The cells combat_line_of_sight reads from (x1, y1) to (x2, y2), in order, with their points'
// counts: each point after a speed-1 step, to the end, in the view of vc on a map w wide.
static void sight_model(int x1, int y1, int x2, int y2, int vc, int w)
{
    LModel m;
    lm_init(&m, PIX * x1, PIX * y1, PIX * x2, PIX * y2);
    sight_n = 0;
    while (lm_call(&m, 1) == 0) {
        int cx = cell_of(m.x, vc % w);
        int cy = cell_of(m.y, vc / w);
        if (sight_n > 0 && sight_xy[sight_n - 1][0] == cx && sight_xy[sight_n - 1][1] == cy) {
            sight_pts[sight_n - 1]++;
        } else if (sight_n < SIGHT_MAX) {
            sight_xy[sight_n][0] = cx;
            sight_xy[sight_n][1] = cy;
            sight_pts[sight_n] = 1;
            sight_n++;
        }
    }
}

// A wall (5) on the middle cell of the modelled line from (x1, y1) to (x2, y2) in ls, neither end;
// false when the line has no such cell.
static bool wall_on_line(int x1, int y1, int x2, int y2)
{
    sight_model(x1, y1, x2, y2, ls.view_cell, ls.map->h.width);
    int k = sight_n / 2;
    if (sight_n < 3 || (sight_xy[k][0] == x1 && sight_xy[k][1] == y1) ||
        (sight_xy[k][0] == x2 && sight_xy[k][1] == y2)) {
        return false;
    }
    lat(sight_xy[k][0], sight_xy[k][1])->flags = 0x05;
    return true;
}

// TG-9 (#316: the stubs' counts gone): (5, 5)-(7, 5) with a wall (5), then a closed door (6), on
// (6, 5), and (5, 5)-(5, 3) with each on (5, 4): 0, no stub called.
UTEST(target, TG_9_blocked)
{
    static const uint8_t blocks[2] = {0x05, 0x06};
    ASSERT_TRUE(scene("tg9", 1));
    ls_make(LW, LH);
    for (int k = 0; k < 2; k++) {
        for (int j = 0; j < 2; j++) {
            OML_CELL *c = j == 0 ? lat(6, 5) : lat(5, 4);
            c->flags = blocks[k];
            rule_begin();
            EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 5, 5, j == 0 ? 7 : 5, j == 0 ? 5 : 3)));
            EXPECT_TRUE(rule_kept());
            c->flags = 0x04;
        }
    }
}

// TG-10 (#316): on (6, 5) of (5, 5)-(7, 5) an open door (2|20h), floor, stairs (8), wall and
// stairs (9), and 1|10h (seen through): 1 each.
UTEST(target, TG_10_clear_kinds)
{
    static const uint8_t clear[5] = {0x26, 0x04, 0x0C, 0x0D, 0x15};
    ASSERT_TRUE(scene("tg10", 1));
    ls_make(LW, LH);
    for (int k = 0; k < 5; k++) {
        lat(6, 5)->flags = clear[k];
        rule_begin();
        EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 7, 5)));
        EXPECT_TRUE(rule_kept());
    }
}

// DA-1 (CP_312 Appendix A, on real lines): over floor (5, 5)-(8, 5): 1; a wall at (7, 5): 0; the
// end cell (8, 5) a wall: 0, and the start cell (5, 5) one: 0 (every point after a step is tested,
// the end cells included); a wall and stairs (9) at (7, 5): 1. (5, 5)-(8, 7) with a wall on the
// cell of the model's that the line crosses with the fewest points (fewer than 8: speed 1 tests
// every pixel point, DA-3): 0; with it on a cell beside the line: 1.
UTEST(target, DA_1_sight)
{
    ASSERT_TRUE(scene("da1", 1));
    ls_make(LW, LH);
    rule_begin();
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 8, 5)));
    static const int at[3][2] = {{7, 5}, {8, 5}, {5, 5}};
    for (int k = 0; k < 3; k++) {
        lat(at[k][0], at[k][1])->flags = 0x05;
        EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 5, 5, 8, 5)));
        lat(at[k][0], at[k][1])->flags = 0x04;
    }
    lat(7, 5)->flags = 0x0D;
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 8, 5)));
    lat(7, 5)->flags = 0x04;
    sight_model(5, 5, 8, 7, ls.view_cell, LW);
    int fewest = 0;
    for (int i = 1; i < sight_n; i++) {
        if (sight_pts[i] < sight_pts[fewest]) {
            fewest = i;
        }
    }
    ASSERT_TRUE(sight_n > 3);
    EXPECT_TRUE(sight_pts[fewest] < 8);
    int fx = sight_xy[fewest][0];
    int fy = sight_xy[fewest][1];
    lat(fx, fy)->flags = 0x05;
    EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 5, 5, 8, 7)));
    lat(fx, fy)->flags = 0x04;
    lat(8, 5)->flags = 0x05;
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 5, 8, 7)));
    EXPECT_TRUE(rule_kept());
}

// DA-2 (TG-11's place; GD-1.0.1 §13 line 511, kept): view (6, 6), (2, 8)-(2, 11): every point of
// column 2 lies left of the view and counts in column 3 (the model's cells all at x 3); a wall at
// (3, 9): 0; the wall at (2, 9) instead: 1.
UTEST(target, DA_2_truncation)
{
    ASSERT_TRUE(scene("da2", 1));
    ls_make(LW, LH);
    ls.view_cell = 6 * LW + 6;
    sight_model(2, 8, 2, 11, ls.view_cell, LW);
    ASSERT_TRUE(sight_n > 0);
    for (int i = 0; i < sight_n; i++) {
        EXPECT_EQ(N(3), N(sight_xy[i][0]));
    }
    rule_begin();
    lat(3, 9)->flags = 0x05;
    EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 2, 8, 2, 11)));
    lat(3, 9)->flags = 0x04;
    lat(2, 9)->flags = 0x05;
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 2, 8, 2, 11)));
    EXPECT_TRUE(rule_kept());
}

// [DR-1.0.1 #319] TG-26 (coding plan CP_319 D-9, D12; TA-1.0.1.10 AD-12's #331 line): on a 16 x 16
// level of see-through floor in one block of exactly its cells, figure 0 at (5, 2), view (2, 2):
// the line to (5, -3), three cells past the top edge, steps on cells whose index lies below 0 (the
// model's); ai_target_at toward it: 0, the outputs untouched, no fatal, no read outside the block
// (AddressSanitizer); combat_line_of_sight to it: 1 (the outside cells see-through); a wall at (5,
// 1), inside before the edge: 0. The row-wrapped line (2, 8)-(-3, 8): its cells left of column 0
// lie inside the block (index cx + 16 cy, at the end of row 7) and are read as the original's: a
// wall at the model's first such cell: 0; without it: 1.
UTEST(target, TG_26_outside_cells)
{
    ASSERT_TRUE(scene("tg26", 1));
    ls_make(16, 16);
    fig_set(lf, 0, 0, 0, 5, 2);
    sight_model(5, 2, 5, -3, ls.view_cell, 16);
    int outside = 0;
    for (int i = 0; i < sight_n; i++) {
        outside += sight_xy[i][0] + 16 * sight_xy[i][1] < 0 ? 1 : 0;
    }
    ASSERT_TRUE(outside > 0);
    rule_begin();
    CHARACTER *t = &char_mark;
    FIGURE *tf = &fig_mark;
    EXPECT_EQ(N(0), N(ai_target_at(&ls, 5, -3, &t, &tf)));
    EXPECT_TRUE(t == &char_mark);
    EXPECT_TRUE(tf == &fig_mark);
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 5, 2, 5, -3)));
    lat(5, 1)->flags = 0x05;
    EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 5, 2, 5, -3)));
    lat(5, 1)->flags = 0x04;
    sight_model(2, 8, -3, 8, ls.view_cell, 16);
    int wrapped = -1;
    for (int i = 0; i < sight_n && wrapped < 0; i++) {
        if (sight_xy[i][0] < 0) {
            wrapped = sight_xy[i][0] + 16 * sight_xy[i][1];
        }
    }
    ASSERT_TRUE(wrapped >= 0 && wrapped < 256);
    lmap.cells[wrapped].flags = 0x05;
    EXPECT_EQ(N(0), N(combat_line_of_sight(&ls, 2, 8, -3, 8)));
    lmap.cells[wrapped].flags = 0x04;
    EXPECT_EQ(N(1), N(combat_line_of_sight(&ls, 2, 8, -3, 8)));
    EXPECT_TRUE(rule_kept());
}
// ------------------------------------------------------------------ TG-12-TG-15: the search

// The search from (sx, sy) in mode, facing, range on level 1: want_r and (want_x, want_y).
static bool search_is(int16_t mode, int sx, int sy, int16_t facing, int16_t range, int want_r,
                      int want_x, int want_y)
{
    int16_t x = (int16_t)sx;
    int16_t y = (int16_t)sy;
    int16_t r = target_search(&ls, mode, &x, &y, facing, range, 1);
    bool ok = r == want_r && x == want_x && y == want_y;
    if (!ok) {
        fprintf(stderr, "search: %d at (%d, %d), want %d at (%d, %d)\n", r, x, y, want_r, want_x,
                want_y);
    }
    return ok;
}

// TG-12: from (8, 8), side 0, mode 2: R 0: 0, unchanged; R 3, an enemy one cell ahead with facing
// 0, 1, 2, 3: 1 at it, nothing logged; mode 0 with a friend ahead (facing 0) and an enemy at
// (7, 7): (7, 7).
UTEST(target, TG_12_ahead)
{
    static const int ahead[4][2] = {{8, 7}, {8, 9}, {7, 8}, {9, 8}};
    ASSERT_TRUE(scene("tg12", 1));
    ls_make(LW, LH);
    fig_set(lf, 1, 1, 1, 8, 7);
    ls.figure_count = 2;
    rule_begin();
    EXPECT_TRUE(search_is(2, 8, 8, 0, 0, 0, 8, 8));
    for (int f = 0; f < 4; f++) {
        fig_set(lf, 1, 1, 1, ahead[f][0], ahead[f][1]);
        EXPECT_TRUE(search_is(2, 8, 8, (int16_t)f, 3, 1, ahead[f][0], ahead[f][1]));
    }
    fig_set(lf, 1, 0, 1, 8, 7);
    fig_set(lf, 2, 1, 2, 7, 7);
    ls.figure_count = 3;
    EXPECT_TRUE(search_is(0, 8, 8, 0, 3, 1, 7, 7));
    EXPECT_TRUE(rule_kept());
}

// TG-13: ring 1's order (R 1, facing 0, nothing ahead): enemies at (7, 7) and (9, 8): (7, 7); at
// (7, 8) only (the ring's last cell): (7, 8); at (7, 9) and (7, 8): (7, 9).
UTEST(target, TG_13_ring_order)
{
    ASSERT_TRUE(scene("tg13", 1));
    ls_make(LW, LH);
    rule_begin();
    fig_set(lf, 1, 1, 1, 9, 8);
    fig_set(lf, 2, 1, 2, 7, 7);
    ls.figure_count = 3;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 1, 1, 7, 7));
    fig_set(lf, 1, 1, 1, 7, 8);
    ls.figure_count = 2;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 1, 1, 7, 8));
    fig_set(lf, 2, 1, 2, 7, 9);
    ls.figure_count = 3;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 1, 1, 7, 9));
    EXPECT_TRUE(rule_kept());
}

// TG-14: GD-1.0.1 §13 line 518: an enemy at (9, 7) and another at (7, 8): (9, 7) invisible
// (flags 1), on level 2, alive 0 and unconscious 1 (mode 2), its cell of area 2: (7, 8) each. Then
// (9, 7) ours (the enemy at (7, 8) kept): unconscious with mode 5, alive with mode 3 and mode 1:
// (9, 7) each.
UTEST(target, TG_14_rules)
{
    ASSERT_TRUE(scene("tg14", 1));
    ls_make(LW, LH);
    fig_set(lf, 2, 1, 2, 7, 8);
    ls.figure_count = 3;
    rule_begin();
    for (int k = 0; k < 4; k++) {
        fig_set(lf, 1, 1, 1, 9, 7);
        lat(9, 7)->area = 1;
        if (k == 0) {
            lf[1].flags = 1;
        } else if (k == 1) {
            lf[1].pos.level = 2;
        } else if (k == 2) {
            lf[1].alive = 0;
            lf[1].unconscious = 1;
        } else {
            lat(9, 7)->area = 2;
        }
        EXPECT_TRUE(search_is(2, 8, 8, 0, 1, 1, 7, 8));
    }
    lat(9, 7)->area = 1;
    fig_set(lf, 1, 0, 1, 9, 7);
    lf[1].alive = 0;
    lf[1].unconscious = 1;
    EXPECT_TRUE(search_is(5, 8, 8, 0, 1, 1, 9, 7));
    fig_set(lf, 1, 0, 1, 9, 7);
    EXPECT_TRUE(search_is(3, 8, 8, 0, 1, 1, 9, 7));
    EXPECT_TRUE(search_is(1, 8, 8, 0, 1, 1, 9, 7));
    EXPECT_TRUE(rule_kept());
}

// TG-15 (#316: each refusal from a wall the line model places on that line; the order asserted by
// the result): ring 2, none in ring 1: enemies at (6, 6), (10, 7) and (6, 7) (its top row's first,
// its right column, its left column's last), each line walled: 0; (6, 7)'s area 2: 0; an enemy at
// (7, 8) too: 1 at (7, 8). On a fresh map, ahead at 2 (R 2, facing 3, an enemy at (10, 8), (9, 8) a
// wall): 0 (ahead, then ring 2, both refused). Facing 4, mode 3, R 2: 1 at (8, 8) (no step: the
// start cell, A itself). Then the order's figure an enemy, mode 2, ours at (7, 7): (7, 7).
UTEST(target, TG_15_ring_2)
{
    ASSERT_TRUE(scene("tg15", 1));
    ls_make(LW, LH);
    fig_set(lf, 1, 1, 1, 6, 6);
    fig_set(lf, 2, 1, 2, 10, 7);
    fig_set(lf, 3, 1, 3, 6, 7);
    ls.figure_count = 4;
    ASSERT_TRUE(wall_on_line(AX, AY, 6, 6));
    ASSERT_TRUE(wall_on_line(AX, AY, 10, 7));
    ASSERT_TRUE(wall_on_line(AX, AY, 6, 7));
    rule_begin();
    EXPECT_TRUE(search_is(2, 8, 8, 0, 2, 0, 8, 8));
    lat(6, 7)->area = 2;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 2, 0, 8, 8));
    fig_set(lf, 4, 1, 4, 7, 8);
    ls.figure_count = 5;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 2, 1, 7, 8));
    EXPECT_TRUE(rule_kept());
    ls_make(LW, LH);
    fig_set(lf, 1, 1, 1, 10, 8);
    ls.figure_count = 2;
    lat(9, 8)->flags = 0x05;
    rule_begin();
    EXPECT_TRUE(search_is(2, 8, 8, 3, 2, 0, 8, 8));
    EXPECT_TRUE(search_is(3, 8, 8, 4, 2, 1, 8, 8));
    fig_set(lf, 1, 1, 1, 12, 12);
    fig_set(lf, 2, 0, 2, 7, 7);
    ls.figure_count = 3;
    lorder[0].figure = 1;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 1, 1, 7, 7));
    EXPECT_TRUE(rule_kept());
}

// TG-15's edges (CP_312 D-4) on a 13 x 13 map, nothing read outside its cells (AddressSanitizer):
// start (3, 3), R 4, facing 0, no figure: 0 (ahead's (3, -1) and ring 4's top row unread); an enemy
// at (7, 7) with a wall on its line (#316: the model's): 0 (the walk reached ring 4's bottom row
// past them); start (3, 9), R 4, facing 1, an enemy at (2, 8): 1 at (2, 8) (ahead's (3, 13)
// unread); no figure: 0 (ring 4's bottom row unread, its left column's row-wrapped cells read).
UTEST(target, TG_15_edges)
{
    ASSERT_TRUE(scene("tg15e", 1));
    ls_make(13, 13);
    fig_set(lf, 0, 0, 0, 3, 3);
    rule_begin();
    EXPECT_TRUE(search_is(2, 3, 3, 0, 4, 0, 3, 3));
    fig_set(lf, 1, 1, 1, 7, 7);
    ls.figure_count = 2;
    ASSERT_TRUE(wall_on_line(3, 3, 7, 7));
    EXPECT_TRUE(search_is(2, 3, 3, 0, 4, 0, 3, 3));
    fig_set(lf, 0, 0, 0, 3, 9);
    fig_set(lf, 1, 1, 1, 2, 8);
    EXPECT_TRUE(search_is(2, 3, 9, 1, 4, 1, 2, 8));
    ls.figure_count = 1;
    EXPECT_TRUE(search_is(2, 3, 9, 1, 4, 0, 3, 9));
}

// DA-4 (CP_312 Appendix A, on real lines): past ring 1 over floor, enemies at (6, 6) (ring 2's top
// row's first) and (10, 7) (its right column), both in sight: (6, 6); then one ahead at 2 ((8, 6),
// facing 0, also in ring 2's top row after (6, 6)) with ring 1 empty: (8, 6), the one ahead before
// the rings.
UTEST(target, DA_4_search)
{
    ASSERT_TRUE(scene("da4", 1));
    ls_make(LW, LH);
    fig_set(lf, 1, 1, 1, 10, 7);
    fig_set(lf, 2, 1, 2, 6, 6);
    ls.figure_count = 3;
    rule_begin();
    EXPECT_TRUE(search_is(2, 8, 8, 0, 2, 1, 6, 6));
    fig_set(lf, 3, 1, 3, 8, 6);
    ls.figure_count = 4;
    EXPECT_TRUE(search_is(2, 8, 8, 0, 2, 1, 8, 6));
    EXPECT_TRUE(rule_kept());
}
// ------------------------------------------------------------------ TG-16: the click

// The click at (ex, ey) with range r: want (wx, wy), or (-7, -7) for none (the outputs kept).
static bool click_is(int ex, int ey, int16_t r, int wx, int wy)
{
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    ev.type = 3;
    ev.x = (int16_t)ex;
    ev.y = (int16_t)ey;
    int16_t x = -7;
    int16_t y = -7;
    target_click_to_cell(&ls, &x, &y, &ev, r);
    bool ok = x == wx && y == wy;
    if (!ok) {
        fprintf(stderr, "click (%d, %d): (%d, %d), want (%d, %d)\n", ex, ey, x, y, wx, wy);
    }
    return ok;
}

// TG-16: view (3, 3), A at (6, 6), R 3: ev (8, 8) (3, 3); (7, 8) none; (175, 8) (9, 3); (176, 8)
// none; (8, 7) (3, 3) (row (-1)/24 = 0: the kept row); (8, 6) none; (8, 150) (3, 8); (8, 151)
// none; (31, 8) (3, 3); (32, 8) (4, 3). R 2 at (8, 8): none. A at (3, 7): (8, 8) none (rows 4
// apart), (8, 32) (3, 4). View (2, 3), A (6, 6): (8, 8) none (x 2: the left margin), (32, 8)
// (3, 3). View (3, 3), ev (32, 32), the cell (4, 4) with flags 1; 2|10h; 2|10h|20h; 2; 10h; none
// of 4: none, none, (4, 4), (4, 4), (4, 4), none.
UTEST(target, TG_16_click)
{
    static const uint8_t flags[6] = {0x05, 0x16, 0x36, 0x06, 0x14, 0x00};
    static const bool taken[6] = {false, false, true, true, true, false};
    ASSERT_TRUE(scene("tg16", 1));
    ls_make(LW, LH);
    ls.view_cell = 3 * LW + 3;
    lf[0].pos.x = 6;
    lf[0].pos.y = 6;
    rule_begin();
    EXPECT_TRUE(click_is(8, 8, 3, 3, 3));
    EXPECT_TRUE(click_is(7, 8, 3, -7, -7));
    EXPECT_TRUE(click_is(175, 8, 3, 9, 3));
    EXPECT_TRUE(click_is(176, 8, 3, -7, -7));
    EXPECT_TRUE(click_is(8, 7, 3, 3, 3));
    EXPECT_TRUE(click_is(8, 6, 3, -7, -7));
    EXPECT_TRUE(click_is(8, 150, 3, 3, 8));
    EXPECT_TRUE(click_is(8, 151, 3, -7, -7));
    EXPECT_TRUE(click_is(31, 8, 3, 3, 3));
    EXPECT_TRUE(click_is(32, 8, 3, 4, 3));
    EXPECT_TRUE(click_is(8, 8, 2, -7, -7));
    lf[0].pos.x = 3;
    lf[0].pos.y = 7;
    EXPECT_TRUE(click_is(8, 8, 3, -7, -7));
    EXPECT_TRUE(click_is(8, 32, 3, 3, 4));
    lf[0].pos.x = 6;
    lf[0].pos.y = 6;
    ls.view_cell = 3 * LW + 2;
    EXPECT_TRUE(click_is(8, 8, 3, -7, -7));
    EXPECT_TRUE(click_is(32, 8, 3, 3, 3));
    ls.view_cell = 3 * LW + 3;
    for (int k = 0; k < 6; k++) {
        lat(4, 4)->flags = flags[k];
        EXPECT_TRUE(click_is(32, 32, 3, taken[k] ? 4 : -7, taken[k] ? 4 : -7));
    }
    EXPECT_TRUE(rule_kept());
}

// ------------------------------------------------------------------ TG-17-TG-19: the panel

// TG-17: no fitting figure at the cursor: BWOOD only. Ours (side 0, hp_bars 0), races 0-6 (4
// "ELF" and 6 "", the original's tails), FIGHTER, ac_bonus -3, 0 and 12 (AC 13, 10, -2), hp 7 of
// 9, moves 0 and 2 (the target's move 6 twice: the active's moves, the target's move, P5.63), the
// weapon (the active's), a status line and none; each record freed.
UTEST(target, TG_17_panel)
{
    static const int8_t ac[3] = {-3, 0, 12};
    ASSERT_TRUE(scene("tg17", 1));
    g_otc.target_x = 9;
    g_otc.target_y = 8;
    EXPECT_TRUE(panel_is(3, NULL, 0, ""));
    for (int race = 0; race < 7; race++) {
        for (int a = 0; a < 3; a++) {
            for (int moves = 0; moves <= 2; moves += 2) {
                for (int st = 0; st < 2; st++) {
                    CHARACTER c = rec_of(0, 1);
                    c.race = (uint8_t)race;
                    c.ac_bonus = ac[a];
                    c.hp = 7;
                    c.hp_max = 9;
                    c.move = 6;
                    if (st == 1) {
                        c.conditions[2].code = 4;
                    }
                    ASSERT_TRUE(panel_figure(0, &c));
                    g_otc.moves = (int16_t)moves;
                    EXPECT_TRUE(panel_is(3, &c, 0, st == 1 ? "POIS " : ""));
                }
            }
        }
    }
}

// TG-18: bars: ours with hp_bars 1 (mode 3) and an enemy with hp_bars 0 (mode 2), hp_max 70: hp
// 31, 30, 16, 15, -5 (green, yellow, yellow, red, red with the low word as the fill). B-1
// (GD-1.0.1 PD-64's OTC copy): hp_max 0 with hp 0: (4, 0), with hp 1: (2, 70); hp_max 1 with hp
// 0 and 1 alike. The enemy's without race, class or AC; moves 2: the full move bar.
UTEST(target, TG_18_bars)
{
    static const int16_t hp[5] = {31, 30, 16, 15, -5};
    static const int16_t pd64[4][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 1}};
    for (int side = 0; side < 2; side++) {
        ASSERT_TRUE(scene("tg18", 1));
        g_prefs.hp_bars = (uint8_t)(side == 0 ? 1 : 0);
        g_otc.moves = 2;
        int16_t mode = (int16_t)(side == 0 ? 3 : 2);
        for (int k = 0; k < 5; k++) {
            CHARACTER c = rec_of(side, 1);
            c.hp = hp[k];
            c.hp_max = 70;
            ASSERT_TRUE(panel_figure(side, &c));
            EXPECT_TRUE(panel_is(mode, &c, side, ""));
        }
        for (int k = 0; k < 4; k++) {
            CHARACTER c = rec_of(side, 1);
            c.hp = pd64[k][0];
            c.hp_max = pd64[k][1];
            ASSERT_TRUE(panel_figure(side, &c));
            EXPECT_TRUE(panel_is(mode, &c, side, ""));
            uint8_t fill = tgt->bits[123 * SW + 244];
            EXPECT_EQ(N(c.hp > 0 ? 2 : 0xB7), N(fill));
            EXPECT_EQ(N(c.hp > 0 ? 2 : 0xB7), N(tgt->bits[123 * SW + 243 + 69]));
        }
    }
}

// TG-19: mode 5 on our unconscious officer (alive 0, unconscious 1, hp -3): his panel; mode 2 on
// him: BWOOD only.
UTEST(target, TG_19_unconscious)
{
    ASSERT_TRUE(scene("tg19", 1));
    CHARACTER c = rec_of(0, 1);
    c.hp = -3;
    c.hp_max = 9;
    ASSERT_TRUE(panel_figure(0, &c));
    figs[1].alive = 0;
    figs[1].unconscious = 1;
    EXPECT_TRUE(panel_is(5, &c, 0, ""));
    EXPECT_TRUE(panel_is(2, NULL, 0, ""));
}

// ------------------------------------------------------------------ TG-20-TG-22: the report

static ATTACK_RESULT rr;
static ITEM weapon;

// The report's figures: figure 1 at (8, 7), side, record 1, members; rr cleared with verb "HITS"
// and report 1; the weapon cleared; the message box empty, the view (5, 5).
static bool report_scene(const char *leaf, int side1, int members1)
{
    if (!scene(leaf, 2)) {
        return false;
    }
    fig_set(figs, 1, (uint8_t)side1, 1, 8, 7);
    figs[1].members = (uint8_t)members1;
    figs[1].alive = (uint8_t)members1;
    figs[1].able = (uint8_t)members1;
    memset(&rr, 0, sizeof rr);
    memset(&weapon, 0, sizeof weapon);
    snprintf(rr.verb, sizeof rr.verb, "HITS");
    rr.report = 1;
    msg_reset();
    // The view (5, 5), so that the active figure's frame, which each message line's wait draws,
    // stays inside it, away from the message box.
    g_otc.view_cell = 5 * LW + 5;
    return true;
}

// The record k of side named name.
static bool named(int side, int k, const char *name)
{
    CHARACTER c = rec_of(side, k);
    snprintf(c.name, sizeof c.name, "%s", name);
    return rec_put(side, k, &c);
}

// The projectile's ticks (CP_316 C-4) as the model counts them in the observer's records from
// first, its first tick, after flight ticks in flight: the arrival at the next tick; a miss (0Dh)
// state 2 there, 3 at the next tick and the pause set at the one after (its g_timer_ticks + 50); a
// hit (kind 0) the splash from the tick after the arrival, state 3 at the first tick whose frame is
// 4, the pause (+ 40) at the next; done at the first tick at or past the pause. -1 when the
// records end first.
static int proj_model(int first, int flight, bool miss)
{
    int arrive = first + flight;
    int pause_at = arrive + 2;
    if (!miss) {
        int i = arrive + 1;
        while (i < obs_n && i < OBS_MAX && obs[i].frame != 4) {
            i++;
        }
        pause_at = i + 1;
    }
    if (pause_at >= obs_n || pause_at >= OBS_MAX) {
        return -1;
    }
    uint16_t until = (uint16_t)(obs[pause_at].timer + (miss ? 50 : 40));
    int i = pause_at + 1;
    while (i < obs_n && i < OBS_MAX && obs[i].timer < until) {
        i++;
    }
    return i < obs_n && i < OBS_MAX ? i - first + 1 : -1;
}

// The observer's first record with target_mode 1, and the count of them from it on (the
// projectile's ticks); -1 and 0 when none.
static int proj_first(int *count)
{
    int first = -1;
    *count = 0;
    for (int i = 0; i < obs_n && i < OBS_MAX; i++) {
        if (obs[i].mode == 1) {
            if (first < 0) {
                first = i;
            }
            (*count)++;
        } else if (first >= 0) {
            break;
        }
    }
    return first;
}

// TG-20: the clamps to alive 2: each count 3, 2, 1, -1 gives 2, 2, 1, -1; the verb "", "AB",
// "HIT": "ATTACKS", "ATTACKS", "HIT". animate 0: no draw; animate 1: damage 0 with no damage dice:
// nothing; damage 0 with dice, melee: no draw; missile: the projectile flies (#316: the real one,
// 0Dh: target_mode 1 for the model's ticks, no draw); damage 5 melee, sound on and off: one draw
// each (the draw made with the sound off: kept); damage 5 missile, sound on and off: the
// projectile (kind 0), its arrival's one draw each. No stub is called. [DR-1.0.1 #376] TR-1, BO-1
// (CP_376 §4): the whole record of each row: with the sound on, a melee miss sound 29, a missile's
// miss 28, then 29 (the 0Dh projectile none); a melee hit 30 + the draw's quotient of 4 (seed 4321:
// 32); a missile's hit 28, then the projectile's own hit sound; none with animate 0, without damage
// dice or with the sound off (two more rows: the misses with it off).
UTEST(target, TG_20_clamps_and_sounds)
{
    static const int16_t counts[4] = {3, 2, 1, -1};
    static const int16_t clamped[4] = {2, 2, 1, -1};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(report_scene("tg20", 1, 2));
        rr.report = 0;
        rr.killed = counts[k];
        rr.injured = counts[k];
        rr.unaffected = counts[k];
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_EQ(N(clamped[k]), N(rr.killed));
        EXPECT_EQ(N(clamped[k]), N(rr.injured));
        EXPECT_EQ(N(clamped[k]), N(rr.unaffected));
    }
    static const char *const verbs[3] = {"", "AB", "HIT"};
    static const char *const want_verbs[3] = {"ATTACKS", "ATTACKS", "HIT"};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(report_scene("tg20v", 1, 1));
        rr.report = 0;
        snprintf(rr.verb, sizeof rr.verb, "%s", verbs[k]);
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_STREQ(want_verbs[k], rr.verb);
    }
    // animate, damage, dice count, missile, sound: the projectile (1) and the draws.
    static const int rows[10][7] = {
        {0, 5, 1, 0, 1, 0, 0}, {1, 0, 0, 0, 1, 0, 0}, {1, 0, 1, 0, 1, 0, 0}, {1, 0, 1, 1, 1, 1, 0},
        {1, 5, 1, 0, 1, 0, 1}, {1, 5, 1, 0, 0, 0, 1}, {1, 5, 1, 1, 1, 1, 1}, {1, 5, 0, 1, 0, 1, 1},
        {1, 0, 1, 0, 0, 0, 0}, {1, 0, 1, 1, 0, 1, 0}}; // [DR-1.0.1 #376] the last two
    // [DR-1.0.1 #376] TR-1: the hit sound 30 + the quotient of 4 of seed 4321's first draw.
    uint32_t hs = 4321;
    char hit[16];
    snprintf(hit, sizeof hit, "sound %d", 30 + (int32_t)m_draw(&hs) * 4 / 0x8000);
    char missile_hit[32];
    snprintf(missile_hit, sizeof missile_hit, "sound 28 %s", hit);
    const char *const sounds[10] = {"", "", "sound 29", "sound 28 sound 29", hit, "", missile_hit,
                                    "", "", ""};
    for (int k = 0; k < 10; k++) {
        ASSERT_TRUE(report_scene("tg20a", 1, 1));
        rr.report = 0;
        rr.animate = (int16_t)rows[k][0];
        rr.damage = (int16_t)rows[k][1];
        rr.hits = 1;
        weapon.damage_sm.count = (uint8_t)rows[k][2];
        weapon.use = (uint8_t)rows[k][3];
        g_prefs.sound = (uint8_t)rows[k][4];
        brand_srand(&g_rand, 4321);
        uint32_t seed = g_rand.seed;
        obs_n = 0;
        g_rec_n = 0; // [DR-1.0.1 #376]
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_STREQ(sounds[k], rec_text()); // [DR-1.0.1 #376] TR-1
        int count = 0;
        int first = proj_first(&count);
        EXPECT_EQ(N(rows[k][5] != 0), N(first >= 0));
        if (rows[k][5] != 0) {
            // A (8, 8) to figure 1 (8, 7): 24 pixels at speed 8, three ticks in flight.
            EXPECT_EQ(N(proj_model(first, 3, rr.damage == 0)), N(count));
        }
        EXPECT_EQ(N(0), N(g_otc.target_mode));
        EXPECT_EQ(N(m_after(seed, rows[k][6])), N(g_rand.seed));
        EXPECT_EQ(N(0), N(g_otc.msg_line));
    }
}

// DA-6 (CP_312 Appendix A, CP_316 C-10): attack_result_report with animate, a missile (use 1),
// A at (8, 8) and figure 1 moved to (11, 6): a hit (damage 5): the projectile (kind 0) from A's
// cell to the target's, the observer's cell at each flight tick the model's point's (the line from
// (192, 192) to (264, 144) at speed 8, 9 ticks), the model's tick count, one draw (the arrival's);
// a miss with damage dice (damage 0): kind 0Dh, the flight's cells on the extension's error term
// (24 unbounded steps past the target, then from A again), the model's ticks, no draw. The view and
// target_mode restored.
UTEST(target, DA_6_missile)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(report_scene("da6", 1, 1));
        fig_set(figs, 1, 1, 1, 11, 6);
        rr.report = 0;
        rr.animate = 1;
        rr.damage = (int16_t)(k == 0 ? 5 : 0);
        rr.hits = 1;
        weapon.damage_sm.count = 1;
        weapon.use = 1;
        int16_t vc = g_otc.view_cell;
        brand_srand(&g_rand, 99);
        uint32_t seed = g_rand.seed;
        obs_n = 0;
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        LModel m;
        lm_init(&m, PIX * AX, PIX * AY, PIX * 11, PIX * 6);
        if (k == 1) {
            LModel e = m;
            e.x = e.x2;
            e.y = e.y2;
            for (int i = 0; i < 24; i++) {
                lm_step(&e);
            }
            m.err = e.err;
        }
        int count = 0;
        int first = proj_first(&count);
        ASSERT_TRUE(first >= 0);
        int flight = 0;
        while (lm_call(&m, 8) == 0) {
            flight++;
            ASSERT_TRUE(first + flight < obs_n);
            EXPECT_EQ(N((m.x + 12) / PIX), N(obs[first + flight].tx));
            EXPECT_EQ(N((m.y + 12) / PIX), N(obs[first + flight].ty));
        }
        EXPECT_EQ(N(9), N(flight));
        EXPECT_EQ(N(proj_model(first, flight, k == 1)), N(count));
        EXPECT_EQ(N(m_after(seed, k == 0 ? 1 : 0)), N(g_rand.seed));
        EXPECT_EQ(N(0), N(g_otc.target_mode));
        EXPECT_EQ(N(vc), N(g_otc.view_cell));
    }
}

// TG-21: our attacker (HERO) on a single ORC: report 0: no line; a miss: "HERO ATTACKS AND
// MISSES." (0Fh); with unaffected 1: then " THE ORC IS UNAFFECTED." (0Eh); hits 1: "HERO ATTACKS 1
// TIME FOR 5 DAMAGE."; a squad attacker, hits 2: "HERO'S SQUAD ATTACKS 2 TIMES FOR 5 DAMAGE.";
// killed 1 with injured 1: " THE ORC IS KILLED." (E0h) and no injured line; injured 1: " THE ORC
// IS INJURED." (0Eh). A squad ORC (members 3): killed 2: " 2 OF THE ORC ARE KILLED."; injured 2: "
// 2 of THE ORCS ARE INJURED."; unaffected 1 with injured 2: then " 2 of THE ORCS ARE UNAFFECTED."
// (the injured count printed: kept).
UTEST(target, TG_21_our_report)
{
    ASSERT_TRUE(report_scene("tg21", 1, 1));
    ASSERT_TRUE(named(1, 1, "ORC"));
    rr.report = 0;
    snprintf(rr.verb, sizeof rr.verb, "ATTACKS");
    attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
    EXPECT_EQ(N(0), N(g_otc.msg_line));

    for (int u = 0; u < 2; u++) {
        ASSERT_TRUE(report_scene("tg21m", 1, 1));
        ASSERT_TRUE(named(1, 1, "ORC"));
        snprintf(rr.verb, sizeof rr.verb, "ATTACKS");
        rr.unaffected = (int16_t)u;
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_EQ(N(1 + u), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(0, "HERO ATTACKS AND MISSES.", 0x0F));
        if (u == 1) {
            EXPECT_TRUE(line_is(1, " THE ORC IS UNAFFECTED.", 0x0E));
        }
    }

    for (int sq = 0; sq < 2; sq++) {
        ASSERT_TRUE(report_scene("tg21h", 1, 1));
        ASSERT_TRUE(named(1, 1, "ORC"));
        figs[0].members = (uint8_t)(sq == 0 ? 1 : 2);
        snprintf(rr.verb, sizeof rr.verb, "ATTACKS");
        rr.damage = 5;
        rr.hits = (int16_t)(sq == 0 ? 1 : 2);
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_EQ(N(1), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(0,
                            sq == 0 ? "HERO ATTACKS 1 TIME FOR 5 DAMAGE."
                                    : "HERO'S SQUAD ATTACKS 2 TIMES FOR 5 DAMAGE.",
                            0x0F));
    }

    for (int kill = 0; kill < 2; kill++) {
        ASSERT_TRUE(report_scene("tg21k", 1, 1));
        ASSERT_TRUE(named(1, 1, "ORC"));
        rr.damage = 5;
        rr.hits = 1;
        rr.killed = (int16_t)kill;
        rr.injured = 1;
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_EQ(N(2), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(0, "HERO HITS 1 TIME FOR 5 DAMAGE.", 0x0F));
        EXPECT_TRUE(kill == 1 ? line_is(1, " THE ORC IS KILLED.", 0xE0)
                              : line_is(1, " THE ORC IS INJURED.", 0x0E));
    }

    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(report_scene("tg21s", 1, 3));
        ASSERT_TRUE(named(1, 1, "ORC"));
        rr.damage = 5;
        rr.hits = 1;
        rr.killed = (int16_t)(k == 0 ? 2 : 0);
        rr.injured = (int16_t)(k == 0 ? 0 : 2);
        rr.unaffected = (int16_t)(k == 2 ? 1 : 0);
        attack_result_report(&rr, &weapon, &figs[0], &figs[1]);
        EXPECT_EQ(N(k == 2 ? 3 : 2), N(g_otc.msg_line));
        EXPECT_TRUE(k == 0 ? line_is(1, " 2 OF THE ORC ARE KILLED.", 0xE0)
                           : line_is(1, " 2 of THE ORCS ARE INJURED.", 0x0E));
        if (k == 2) {
            EXPECT_TRUE(line_is(2, " 2 of THE ORCS ARE UNAFFECTED.", 0x0E));
        }
    }
}

// TG-22: the enemy's attacker ORC (figure 1), single and squad, on HERO and on a squad of ours
// (members 3): a miss with unaffected 1: "THE ORC ATTACKS AND MISSES." / "THE ORCS ATTACKS AND
// MISSES." and no unaffected line; a hit with killed 1 (2 on the squad): " HERO GOES DOWN." / " 2
// OF HERO'S SQUAD GOES DOWN." (E0h) and one more draw (the death sound); injured 1 (2): " HERO IS
// INJURED." / " 2 OF HERO'S SQUAD ARE INJURED."; unaffected 1 with injured 1 (2): then " HERO IS
// UNAFFECTED." / " 2 OF HERO'S SQUAD ARE UNAFFECTED."; killed 3 with alive 0: killed 0, no line,
// no draw. [DR-1.0.1 #376] TR-2 (CP_376 §4): the kill on HERO with the sound on cries 11 + the
// quotient of 6 of seed 99's first draw (11); the squad's kill with it off none, the draw kept; the
// injured rows and the clamped kill, the sound on, none.
UTEST(target, TG_22_their_report)
{
    for (int sq = 0; sq < 2; sq++) {
        ASSERT_TRUE(report_scene("tg22m", 1, sq == 0 ? 1 : 2));
        ASSERT_TRUE(named(1, 1, "ORC"));
        snprintf(rr.verb, sizeof rr.verb, "ATTACKS");
        rr.unaffected = 1;
        attack_result_report(&rr, &weapon, &figs[1], &figs[0]);
        EXPECT_EQ(N(1), N(g_otc.msg_line));
        EXPECT_TRUE(line_is(
            0, sq == 0 ? "THE ORC ATTACKS AND MISSES." : "THE ORCS ATTACKS AND MISSES.", 0x0F));
    }
    for (int tq = 0; tq < 2; tq++) {
        for (int k = 0; k < 3; k++) {
            ASSERT_TRUE(report_scene("tg22h", 1, 1));
            ASSERT_TRUE(named(1, 1, "ORC"));
            figs[0].members = (uint8_t)(tq == 0 ? 1 : 3);
            figs[0].alive = figs[0].members;
            int16_t n = (int16_t)(tq == 0 ? 1 : 2);
            rr.damage = 5;
            rr.hits = 1;
            rr.killed = (int16_t)(k == 0 ? n : 0);
            rr.injured = (int16_t)(k == 0 ? 0 : n);
            rr.unaffected = (int16_t)(k == 2 ? 1 : 0);
            brand_srand(&g_rand, 99);
            uint32_t seed = g_rand.seed;
            g_prefs.sound = (uint8_t)(tq == 1 && k == 0 ? 0 : 1); // [DR-1.0.1 #376] TR-2
            g_rec_n = 0;
            attack_result_report(&rr, &weapon, &figs[1], &figs[0]);
            // [DR-1.0.1 #376] TR-2: the cry only at the kill with the sound on.
            char cry[16] = "";
            uint32_t cs = seed;
            if (tq == 0 && k == 0) {
                snprintf(cry, sizeof cry, "sound %d", 11 + (int32_t)m_draw(&cs) * 6 / 0x8000);
            }
            EXPECT_STREQ(cry, rec_text());
            EXPECT_EQ(N(m_after(seed, k == 0 ? 1 : 0)), N(g_rand.seed));
            EXPECT_EQ(N(k == 2 ? 3 : 2), N(g_otc.msg_line));
            EXPECT_TRUE(line_is(0, "THE ORC HITS 1 TIME FOR 5 DAMAGE.", 0x0F));
            if (k == 0) {
                EXPECT_TRUE(line_is(
                    1, tq == 0 ? " HERO GOES DOWN." : " 2 OF HERO'S SQUAD GOES DOWN.", 0xE0));
            } else {
                EXPECT_TRUE(line_is(
                    1, tq == 0 ? " HERO IS INJURED." : " 2 OF HERO'S SQUAD ARE INJURED.", 0x0E));
            }
            if (k == 2) {
                EXPECT_TRUE(line_is(
                    2, tq == 0 ? " HERO IS UNAFFECTED." : " 2 OF HERO'S SQUAD ARE UNAFFECTED.",
                    0x0E));
            }
        }
    }
    ASSERT_TRUE(report_scene("tg22d", 1, 1));
    figs[0].alive = 0;
    rr.damage = 5;
    rr.hits = 1;
    rr.killed = 3;
    brand_srand(&g_rand, 99);
    uint32_t seed = g_rand.seed;
    g_prefs.sound = 1; // [DR-1.0.1 #376] TR-2
    g_rec_n = 0;
    attack_result_report(&rr, &weapon, &figs[1], &figs[0]);
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] TR-2: killed clamped to 0, no cry
    EXPECT_EQ(N(0), N(rr.killed));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    EXPECT_EQ(N(1), N(g_otc.msg_line));
}

// TG-22's recount: a figure of ours of five members (records 10-14) with hp 5, 0, -10, -9 and 5
// with a disabling condition (03h): unconscious 2, alive 2, able 1; every record freed.
UTEST(target, TG_22_recount)
{
    static const int16_t hp[5] = {5, 0, -10, -9, 5};
    ASSERT_TRUE(report_scene("tg22r", 1, 1));
    fig_set(figs, 2, 0, 10, 8, 9);
    figs[2].members = 5;
    figs[2].alive = 5;
    figs[2].able = 5;
    for (int m = 0; m < 5; m++) {
        CHARACTER c = rec_of(0, 10 + m);
        c.hp = hp[m];
        if (m == 4) {
            c.conditions[0].code = 0x03;
            c.conditions[0].duration = 5;
        }
        ASSERT_TRUE(rec_put(0, 10 + m, &c));
    }
    rr.report = 0;
    size_t live = mem_test_live();
    attack_result_report(&rr, &weapon, &figs[1], &figs[2]);
    EXPECT_EQ(N(2), N(figs[2].unconscious));
    EXPECT_EQ(N(2), N(figs[2].alive));
    EXPECT_EQ(N(1), N(figs[2].able));
    EXPECT_EQ(N(live), N(mem_test_live()));
    // [DR-1.0.1 #326] hp 5, 1, 5 with 03h, 0 and -9: hp 1 is up, not unconscious (2); alive 3;
    // able the two up without the condition.
    static const int16_t hp2[5] = {5, 1, 5, 0, -9};
    for (int m = 0; m < 5; m++) {
        CHARACTER c = rec_of(0, 10 + m);
        c.hp = hp2[m];
        memset(c.conditions, 0, sizeof c.conditions);
        if (m == 2) {
            c.conditions[0].code = 0x03;
            c.conditions[0].duration = 5;
        }
        ASSERT_TRUE(rec_put(0, 10 + m, &c));
    }
    attack_result_report(&rr, &weapon, &figs[1], &figs[2]);
    EXPECT_EQ(N(2), N(figs[2].unconscious));
    EXPECT_EQ(N(3), N(figs[2].alive));
    EXPECT_EQ(N(2), N(figs[2].able));
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// ------------------------------------------------------------------ TG-23-TG-25: the choice

// What a case's capture saw during the choice.
static struct {
    int16_t tx, ty, mode, light, face, dark;
    bool name_ok, mark_ok;
    int16_t view_cell, view_row, view_col;
    int n;
    int16_t views[8][3];
} cap;

static const char *cap_name;

// The cursor, the mode, the colours and the view; the name drawn in the panel (0Bh at (187, 108));
// the F0h mark over the cursor's cell (map_draw_target_mark's strokes at (px + 14, py + 19) and
// (px + 20, py + 25), px and py the cell's place in the view).
static void capture(void)
{
    if (cap.n < (int)COUNT(cap.views)) {
        cap.views[cap.n][0] = g_otc.view_cell;
        cap.views[cap.n][1] = g_otc.view_row;
        cap.views[cap.n][2] = g_otc.view_col;
    }
    cap.n++;
    cap.tx = g_otc.target_x;
    cap.ty = g_otc.target_y;
    cap.mode = g_otc.target_mode;
    cap.light = g_gui_color_light;
    cap.face = g_gui_color_face;
    cap.dark = g_gui_color_dark;
    cap.view_cell = g_otc.view_cell;
    cap.view_row = g_otc.view_row;
    cap.view_col = g_otc.view_col;
    cap.name_ok = cap_name != NULL && text_at(187, 108, cap_name, 0x0B);
    int px = (g_otc.target_x - g_otc.view_cell % LW) * PIX;
    int py = (g_otc.target_y - g_otc.view_cell / LW) * PIX;
    cap.mark_ok = px >= 0 && py >= 0 && px + 20 < SW && py + 25 < SH &&
                  tgt->bits[(py + 19) * SW + px + 14] == 0xF0 &&
                  tgt->bits[(py + 25) * SW + px + 20] == 0xF0;
}

static void cap_reset(void)
{
    memset(&cap, 0, sizeof cap);
    cap_name = NULL;
}

// The choice's run: its result, *target and *figure, the virtual time it returned at (ms).
static int16_t sel_r;
static CHARACTER *sel_t;
static FIGURE *sel_f;
static int sel_ms;

static void select_run(int16_t mode, int16_t range)
{
    sel_t = &char_mark;
    sel_f = &fig_mark;
    sel_r = combat_target_select(mode, range, &sel_t, &sel_f);
    sel_ms = (int)(host_time_ns() / MS);
}

// The view, target_mode and the main panel's colours as at the entry (2, 2), 3, 3.
static bool after_ok(void)
{
    return view_is(VIEW_Y * LW + VIEW_X, 3, 3) && g_otc.target_mode == 0 &&
           g_gui_color_light == 0x30 && g_gui_color_face == 0x34 && g_gui_color_dark == 0x3D;
}

static void sel_free(void)
{
    if (sel_t != NULL && sel_t != &char_mark) {
        mem_free(sel_t, NULL);
    }
}

// TG-23 (range 0): with A alive: 1, A's member 0 (HERO) and A, no tick waited, the main panel's
// colours; A not alive: 1, NULL, NULL.
UTEST(target, TG_23_range_0)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("tg23z", 1));
        figs[0].alive = (uint8_t)(k == 0 ? 1 : 0);
        gui_set_colors(0xB0, 0xB7, 0xBF);
        uint16_t ticks = g_otc.ticks;
        select_run(2, 0);
        EXPECT_EQ(N(1), N(sel_r));
        EXPECT_EQ(N(ticks), N(g_otc.ticks));
        if (k == 0) {
            ASSERT_TRUE(sel_t != NULL);
            EXPECT_STREQ("HERO", sel_t->name);
            EXPECT_TRUE(sel_f == &figs[0]);
        } else {
            EXPECT_TRUE(sel_t == NULL);
            EXPECT_TRUE(sel_f == NULL);
        }
        EXPECT_TRUE(after_ok());
        sel_free();
    }
}

// TG-23: range 3, mode 2, A facing 1, an enemy (record 1, "E1") at (8, 7), found by ring 1:
// during the choice target_mode 1, B0h/B7h/BFh, the cursor and the F0h mark on him, his name in
// the panel; Enter: 1, his record and figure, A facing him (0); after it the view, row and col as
// at entry, target_mode 0, 30h/34h/3Dh. Mode 4 with Enter: no search (the cursor on A), 1 with A
// itself, facing 3. ESC, 'X' and the EXIT button clicked (pressed, then released): 0, NULL, NULL,
// the facing unchanged, after the search had found him (its result unused). 'Q' and 'Z' (13h and
// 1Eh, outside the table) then ESC: no move and no end at them, then 0.
UTEST(target, TG_23_choice)
{
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(scene("tg23", 2));
        fig_set(figs, 1, 1, 1, 8, 7);
        figs[0].pos.facing = 1;
        cap_reset();
        cap_name = "E1";
        call_at(100, capture);
        if (k == 0 || k == 1) {
            key_at(150, 0x0D);
        } else if (k == 2) {
            key_at(150, 0x1B);
        } else if (k == 3) {
            key_at(150, 'X');
        } else if (k == 4) {
            mouse_at(150, 3, 255, 36);
            mouse_at(250, 2, 255, 36);
        } else {
            key_at(150, 'Q');
            key_at(300, 'Z');
            call_at(450, capture);
            key_at(500, 0x1B);
        }
        safety_escs();
        select_run((int16_t)(k == 1 ? 4 : 2), 3);
        EXPECT_TRUE(after_ok());
        EXPECT_TRUE(sel_ms < 1000);
        EXPECT_EQ(N(1), N(cap.mode));
        EXPECT_EQ(N(0xB0), N(cap.light));
        EXPECT_EQ(N(0xB7), N(cap.face));
        EXPECT_EQ(N(0xBF), N(cap.dark));
        EXPECT_EQ(N(8), N(cap.tx));
        EXPECT_EQ(N(k == 1 ? 8 : 7), N(cap.ty));
        EXPECT_TRUE(cap.mark_ok);
        if (k == 0) {
            EXPECT_TRUE(cap.name_ok);
            EXPECT_EQ(N(1), N(sel_r));
            ASSERT_TRUE(sel_t != NULL && sel_t != &char_mark);
            EXPECT_STREQ("E1", sel_t->name);
            EXPECT_TRUE(sel_f == &figs[1]);
            EXPECT_EQ(N(0), N(figs[0].pos.facing));
        } else if (k == 1) {
            EXPECT_EQ(N(1), N(sel_r));
            ASSERT_TRUE(sel_t != NULL && sel_t != &char_mark);
            EXPECT_STREQ("HERO", sel_t->name);
            EXPECT_TRUE(sel_f == &figs[0]);
            EXPECT_EQ(N(3), N(figs[0].pos.facing));
        } else {
            EXPECT_EQ(N(0), N(sel_r));
            EXPECT_TRUE(sel_t == NULL);
            EXPECT_TRUE(sel_f == NULL);
            EXPECT_EQ(N(1), N(figs[0].pos.facing));
        }
        if (k == 5) {
            EXPECT_EQ(N(2), N(cap.n));
            EXPECT_EQ(N(8), N(cap.tx));
            EXPECT_EQ(N(7), N(cap.ty));
            EXPECT_TRUE(sel_ms >= 500);
        }
        sel_free();
    }
}

// One TG-24 case: mode 4, R 3 (or r), keys at 150 (and 300, 450 when given), the cursor captured
// at 600, ESC at 650.
typedef struct MoveCase {
    int16_t keys[3];
    int16_t range;
    int wx, wy;
} MoveCase;

// TG-24: mode 4 (the cursor on A), R 3, from (8, 8): '8' (8, 7); Up (8, 7); '2' (8, 9); '4'
// (7, 8); '6' (9, 8); Down (8, 9); Left (7, 8); Right (9, 8); Home (7, 7); End (7, 9); PgUp (9, 7);
// PgDn (9, 9); -4Ch, -4Eh, -4Ah no move; '7' (6, 6), twice (its button, then its key: CP_312 C-3);
// '1' (6, 10), '3' (10, 10), '9' (10, 6); '7' with R 1: (7, 7); '7' with (6, 6) a wall: (7, 7).
UTEST(target, TG_24_keys)
{
    static const MoveCase cases[] = {{{'8'}, 3, 8, 7},   {{-0x48}, 3, 8, 7}, {{'2'}, 3, 8, 9},
                                     {{'4'}, 3, 7, 8},   {{'6'}, 3, 9, 8},   {{-0x50}, 3, 8, 9},
                                     {{-0x4B}, 3, 7, 8}, {{-0x4D}, 3, 9, 8}, {{-0x47}, 3, 7, 7},
                                     {{-0x4F}, 3, 7, 9}, {{-0x49}, 3, 9, 7}, {{-0x51}, 3, 9, 9},
                                     {{-0x4C}, 3, 8, 8}, {{-0x4E}, 3, 8, 8}, {{-0x4A}, 3, 8, 8},
                                     {{'7'}, 3, 6, 6},   {{'1'}, 3, 6, 10},  {{'3'}, 3, 10, 10},
                                     {{'9'}, 3, 10, 6},  {{'7'}, 1, 7, 7},   {{'7'}, 3, 7, 7}};
    for (size_t k = 0; k < COUNT(cases); k++) {
        ASSERT_TRUE(scene("tg24", 1));
        if (k == COUNT(cases) - 1) {
            lvl.cells[6 * LW + 6].flags = 0x05;
        }
        cap_reset();
        for (int j = 0; j < 3 && cases[k].keys[j] != 0; j++) {
            key_at(150 + 150 * j, cases[k].keys[j]);
        }
        call_at(600, capture);
        key_at(650, 0x1B);
        safety_escs();
        select_run(4, cases[k].range);
        EXPECT_EQ(N(cases[k].wx), N(cap.tx));
        EXPECT_EQ(N(cases[k].wy), N(cap.ty));
        EXPECT_EQ(N(0), N(sel_r));
        EXPECT_TRUE(after_ok());
        if (cap.tx != cases[k].wx || cap.ty != cases[k].wy) {
            fprintf(stderr, "case %zu\n", k);
        }
    }
}

// The click on the view at cell (9, 9), placed from the view at the time: a left press there.
static void click_99(void)
{
    int16_t x = (int16_t)(8 + (9 - g_otc.view_cell % LW) * PIX + 12);
    int16_t y = (int16_t)(8 + (9 - g_otc.view_cell / LW) * PIX + 12);
    ring_put(3, 1, x, y);
}

static void view_col_3(void) { g_otc.view_col = 3; }

// TG-24's mouse: a click in the view on (9, 9): the cursor there, the view centred on it (the
// cell inside the view, view_row and view_col its place, as combat_view_center leaves them); a
// click outside the view (100, 180): none; the NW button (14h at (195, 24)) pressed and released:
// (7, 7).
UTEST(target, TG_24_mouse)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("tg24m", 1));
        cap_reset();
        if (k == 0) {
            call_at(150, click_99);
        } else if (k == 1) {
            mouse_at(150, 3, 100, 180);
            mouse_at(200, 2, 100, 180);
        } else {
            mouse_at(150, 3, 195, 24);
            mouse_at(250, 2, 195, 24);
        }
        call_at(600, capture);
        key_at(650, 0x1B);
        safety_escs();
        select_run(4, 3);
        EXPECT_EQ(N(0), N(sel_r));
        EXPECT_TRUE(after_ok());
        int wx = k == 0 ? 9 : k == 1 ? 8 : 7;
        EXPECT_EQ(N(wx), N(cap.tx));
        EXPECT_EQ(N(wx), N(cap.ty));
        if (k == 0) {
            int16_t vc = cap.view_cell;
            EXPECT_TRUE(9 - vc % LW >= 1 && 9 - vc % LW <= 5 && 9 - vc / LW >= 1 &&
                        9 - vc / LW <= 4);
            EXPECT_EQ(N(9 - vc % LW), N(cap.view_col));
            EXPECT_EQ(N(9 - vc / LW), N(cap.view_row));
        }
    }
}

// TG-24's view: Right three times from view_col 3 (set while the choice runs): col 4, col 5, then
// view_cell + 1 with col 5 (the cursor (9, 8), (10, 8), (11, 8)); the view, row and col as at
// entry after it.
UTEST(target, TG_24_view)
{
    ASSERT_TRUE(scene("tg24v", 1));
    cap_reset();
    call_at(100, view_col_3);
    call_at(120, capture);
    key_at(150, -0x4D);
    call_at(250, capture);
    key_at(300, -0x4D);
    call_at(400, capture);
    key_at(450, -0x4D);
    call_at(600, capture);
    key_at(650, 0x1B);
    safety_escs();
    select_run(4, 3);
    ASSERT_EQ(N(4), N(cap.n));
    int16_t vc = cap.views[0][0];
    int16_t row = cap.views[0][1];
    EXPECT_EQ(N(3), N(cap.views[0][2]));
    for (int k = 1; k < 4; k++) {
        EXPECT_EQ(N(k == 3 ? vc + 1 : vc), N(cap.views[k][0]));
        EXPECT_EQ(N(row), N(cap.views[k][1]));
        EXPECT_EQ(N(k == 1 ? 4 : 5), N(cap.views[k][2]));
    }
    EXPECT_EQ(N(11), N(cap.tx));
    EXPECT_EQ(N(8), N(cap.ty));
    EXPECT_TRUE(after_ok());
}

// TG-25: select on an empty cell (mode 2, no enemy; A facing 0): Enter, the box "NO TARGET
// SELECTED, DONE?"; 'N' (no): the choice goes on, NULL, the facing turned (3), then ESC: 0; 'O'
// (^OK: yes): 0 at once, the facing turned, also with button_anims 1. Mode 0 on an empty cell: 1 at
// once, no box, NULL. Select at distance 2, (8, 7) a wall (#316: a real wall on the line; the
// cursor cannot step onto it, so mode 4 goes PgUp to (9, 7), then Home to (8, 6), at the old keys'
// times): "NO LINE OF SIGHT." (its event), closed by Enter, then ESC: 0, the facing unchanged.
UTEST(target, TG_25_boxes)
{
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("tg25", 1));
        figs[0].pos.facing = 0;
        g_prefs.button_anims = (uint8_t)(k == 2 ? 1 : 0);
        int16_t mode = 2;
        if (k == 0) {
            key_at(150, 0x0D);
            key_at(300, 'N');
            key_at(450, 0x1B);
        } else if (k == 1 || k == 2) {
            key_at(150, 0x0D);
            key_at(300, 'O');
        } else if (k == 3) {
            mode = 0;
            key_at(150, 0x0D);
        } else {
            mode = 4;
            lvl.cells[7 * LW + 8].flags = 0x05;
            key_at(150, -0x49);
            key_at(300, -0x47);
            key_at(450, 0x0D);
            key_at(700, 0x0D);
            key_at(900, 0x1B);
        }
        safety_escs();
        select_run(mode, 3);
        EXPECT_TRUE(after_ok());
        EXPECT_TRUE(sel_t == NULL);
        if (k == 0) {
            EXPECT_EQ(N(0), N(sel_r));
            EXPECT_TRUE(sel_ms >= 450 && sel_ms < 1000);
            EXPECT_EQ(N(3), N(figs[0].pos.facing));
            EXPECT_EQ(N(0), N(box_n));
        } else if (k == 1 || k == 2) {
            EXPECT_EQ(N(0), N(sel_r));
            EXPECT_TRUE(sel_ms >= 300 && sel_ms < 450);
            EXPECT_EQ(N(3), N(figs[0].pos.facing));
            EXPECT_TRUE(sel_f == NULL);
        } else if (k == 3) {
            EXPECT_EQ(N(1), N(sel_r));
            EXPECT_TRUE(sel_ms < 300);
            EXPECT_EQ(N(0), N(box_n));
            EXPECT_EQ(N(3), N(figs[0].pos.facing));
        } else {
            EXPECT_EQ(N(0), N(sel_r));
            EXPECT_EQ(N(1), N(box_n));
            EXPECT_STREQ("NO LINE OF SIGHT.", box_text);
            EXPECT_TRUE(sel_ms >= 900 && sel_ms < 1200);
            EXPECT_EQ(N(0), N(figs[0].pos.facing));
        }
    }
}

// DA-5 (CP_312 Appendix A, on real lines): combat_target_select, mode 2, R 3, A facing 1, an enemy
// (record 1, "E1") at (8, 5), three north over floor: the search finds him (ring 3), Enter: 1, his
// record and figure, A facing him (0); the view and colours as at entry.
UTEST(target, DA_5_select)
{
    ASSERT_TRUE(scene("da5", 2));
    fig_set(figs, 1, 1, 1, 8, 5);
    figs[0].pos.facing = 1;
    cap_reset();
    call_at(100, capture);
    key_at(150, 0x0D);
    safety_escs();
    select_run(2, 3);
    EXPECT_EQ(N(8), N(cap.tx));
    EXPECT_EQ(N(5), N(cap.ty));
    EXPECT_EQ(N(1), N(sel_r));
    ASSERT_TRUE(sel_t != NULL && sel_t != &char_mark);
    EXPECT_STREQ("E1", sel_t->name);
    EXPECT_TRUE(sel_f == &figs[1]);
    EXPECT_EQ(N(0), N(figs[0].pos.facing));
    EXPECT_TRUE(after_ok());
    sel_free();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_target: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
