// [DR-1.0.1 #316] [DR-1.0.1 #320] deck.figures (TA-1.0.1.10 §4.1, §4.2, §4.8, §4.11, §8, AD-4,
// AD-11, AD-12, AD-13, AD-19; GD-1.0.1 RL-1, RL-6, PD-15, PD-90, PD-91, AC-30, AC-31, §13; coding
// plan CP_316 §4): game/deck's OVL07, OVL19, OVL22 and OVL23, figure_spell_damage,
// figure_hp_adjust, figure_condition_add, figure_condition_remove, char_alignment_name,
// projectile_anim_play, lightning_segment_draw, lightning_bounce, lightning_bolt, explosion_draw,
// explosion_anim_play, cone_trail_draw and cone_of_cold (SJ_decomp src/otc/OVL07.c, OVL19.c,
// OVL22.c, OVL23.c; docs/game/otc-spells.md), called directly: their callers stay T-6.2's stubs
// (CP_316 C-10).
//
// The fixture is deck.actions' scene, copied and cut: the program images ([maintenance #389] no
// hook), a scratch folder of the test's own with BOARD.CRW (40 records "M<k>") and
// OPCREW.CRW (its count word, then 40 records "E<k>"), each hp 10 of 10, level 1, FIGHTER, opened
// 'c' as combat_init opens them; a 320 x 200 buffer whose message lines the cases read through the
// identity font; a 40 x 30 level of visible floor (flags 4, area 1) with a wall border, the walls,
// doors (2) and stairs (8) of each row placed by the row; plain tiles (10h) and icons (20h); the
// synthetic SPELLANM.LIB of deck.target (entries 0-11 with the shipped frame counts and sizes,
// CP_316 C-6, frame f of entry e filled with 0A0h + 8e + f) and an ICESTRM.MSH of 32 x 26 in 70h (a
// 1 x 1 one for the trail's rows) in the installation; virtual time with a tick observer in
// combat_tick_handler's place, which records at each timer tick g_timer_ticks, g_otc.ticks,
// target_mode, the target cell, view_cell, the spell animation's frame, pause_until, g_rand's seed
// and the view's colour counts (the buffer as the previous pass presented it), each as the tick
// before left it (the observer runs before the tick's own step), and can pin g_timer_ticks to one
// tick a record from a given tick or set g_otc.ticks at one (the 16-bit waits' rows); the status
// panel's BWOOD a 4 x 4 image outside the view. [DR-1.0.1 #316] Review cycle 1: each record also
// holds the view's hash and its ice places, and virtual time's observer records at every wait the
// timer, target_mode, the target and view_cell (the lightning's segments, whose loop runs no tick
// handler) and, for a cone, the view at its last present; the flight model (the view, the cell,
// the scroll, the cone's loop and trail) gives each tick's expected cell, view and images.
// The expected values come
// from the test's own models: CP_316 C-2's damage, healing and condition rules with CP_314 AC-1's
// save table (save_n), the stepper's model (deck.lines'), C-4's and C-5's state machines over the
// observer's records (ticks, cells, draws), the lightning's list and the cone's flight and trail
// (with GD-1.0.1 PD-91) as C-4 and C-5 describe them, Borland's generator (s * 015A4E35h + 1, the
// draw (s >> 16) & 7FFFh, a die sides * draw / 8000h) with figure_target_member's draws by CP_313's
// rule, and engine/util's fix_sin and fix_cos; nothing expected is computed by src/game/deck.
//
// Built a second time with DECK_FIGURES_EXITS as test_deck_figures_exits, whose figures_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #320] GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22) at the projectile's and the lightning's waits
// (coding plan CP_320 D-16, §4): the tick observer gains a second pin (jump2_at, jump2_to), from
// whose record the timer is jump2_to, + 1 a record (PJ-8); the pass observer gains a pin list, the
// value the lightning's loop test reads after each pass with target_mode 1, set after the
// observer's own tick_update so that the wait's update adds nothing (LB-9).
//
// [DR-1.0.1 #376] BO-1-BO-3 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376 §4):
// the call hook's record, set by start, holds every call Mel reports. projectile_anim_play's hit
// sound, 30 + the arrival's draw's quotient of 4, at kinds 0 and 0Ch with the sound on, none off
// (the draw kept) or at the other kinds (PJ-1-PJ-3).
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

// The screen, the level, a tile, the crew files, the figures block, the icon library, the view's
// first cell, the colours: tiles, icons, the strokes, the lightning's first, ICESTRM, the anims'
// first.
enum {
    SW = 320,
    SH = 200,
    LW = 40,
    LH = 30,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 24,
    BIG_N = 100,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    VIEW_X = 2,
    VIEW_Y = 2,
    C_TILE = 0x10,
    C_ICON = 0x20,
    C_STROKE = 0x60,
    C_SHADOW = 0x5F,
    C_BOLT = 0x94,
    C_ICE = 0x70,
    C_ANIM = 0xA0
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ------------------------------------------------------------------------------ the tick observer

enum { OBS_MAX = 4096, ICE_MAX = 40 };

// [DR-1.0.1 #316] Review cycle 1: the view's FNV-1a hash and the places of its ice pixels (70h, in
// raster order, the first ICE_MAX of ice_n) for the cone's trail rows.
typedef struct Obs {
    uint16_t timer, ticks, pause;
    int16_t mode, tx, ty, vc;
    int8_t frame;
    uint32_t seed;
    uint16_t hist[256];
    int16_t bx0, by0, bx1, by1; // the anim colours' box, bx0 > bx1 when none
    int16_t sbox[2][4];         // [DR-1.0.1 #326] the stroke's and the shadow's boxes, as bx0-by1
    uint32_t hash;
    int16_t ice_n;
    int16_t ice[ICE_MAX][2];
} Obs;

static Obs obs[OBS_MAX];
static int obs_n;
static int jump_at = -1; // the record index from which g_timer_ticks is pinned
static uint16_t jump_to; // its value there, + 1 a record after
// [DR-1.0.1 #320] A second pin, over the first from its record on (PJ-8; CP_320 D-16).
static int jump2_at = -1;
static uint16_t jump2_to;
static int ticks_at = -1; // the record index at which g_otc.ticks is set
static uint16_t ticks_to; // its value
static DRAWBUF *tgt;

// The view of the buffer now into o's colour counts, anim box, hash and ice places.
static void scan_view(Obs *o)
{
    memset(o->hist, 0, sizeof o->hist);
    o->bx0 = SW;
    o->by0 = SH;
    o->bx1 = -1;
    o->by1 = -1;
    o->hash = 2166136261u;
    o->ice_n = 0;
    // [DR-1.0.1 #326] The stroke's and the shadow's boxes start empty.
    for (int k = 0; k < 2; k++) {
        o->sbox[k][0] = SW;
        o->sbox[k][1] = SH;
        o->sbox[k][2] = -1;
        o->sbox[k][3] = -1;
    }
    for (int y = 7; y <= 150; y++) {
        for (int x = 8; x <= 175; x++) {
            uint8_t c = tgt->bits[y * SW + x];
            o->hist[c]++;
            o->hash = (o->hash ^ c) * 16777619u;
            if (c == C_ICE) {
                if (o->ice_n < ICE_MAX) {
                    o->ice[o->ice_n][0] = (int16_t)x;
                    o->ice[o->ice_n][1] = (int16_t)y;
                }
                o->ice_n++;
            }
            // [DR-1.0.1 #326] The stroke's and the shadow's boxes.
            if (c == C_STROKE || c == C_SHADOW) {
                int16_t *b = o->sbox[c == C_STROKE ? 0 : 1];
                b[0] = (int16_t)(x < b[0] ? x : b[0]);
                b[1] = (int16_t)(y < b[1] ? y : b[1]);
                b[2] = (int16_t)(x > b[2] ? x : b[2]);
                b[3] = (int16_t)(y > b[3] ? y : b[3]);
            }
            if (c >= C_ANIM) {
                o->bx0 = (int16_t)(x < o->bx0 ? x : o->bx0);
                o->by0 = (int16_t)(y < o->by0 ? y : o->by0);
                o->bx1 = (int16_t)(x > o->bx1 ? x : o->bx1);
                o->by1 = (int16_t)(y > o->by1 ? y : o->by1);
            }
        }
    }
}

static void obs_tick(void)
{
    combat_tick_handler();
    if (jump2_at >= 0 && obs_n >= jump2_at) {
        g_timer_ticks = (uint16_t)(jump2_to + (obs_n - jump2_at)); // [DR-1.0.1 #320]
    } else if (jump_at >= 0 && obs_n >= jump_at) {
        g_timer_ticks = (uint16_t)(jump_to + (obs_n - jump_at));
    }
    if (obs_n == ticks_at) {
        g_otc.ticks = ticks_to;
    }
    if (obs_n < OBS_MAX) {
        Obs *o = &obs[obs_n];
        o->timer = g_timer_ticks;
        o->ticks = g_otc.ticks;
        o->pause = g_otc.pause_until;
        o->mode = g_otc.target_mode;
        o->tx = g_otc.target_x;
        o->ty = g_otc.target_y;
        o->vc = g_otc.view_cell;
        o->frame = g_otc.spell_anim.frame;
        o->seed = g_rand.seed;
        scan_view(o);
    }
    obs_n++;
}

#ifndef DECK_FIGURES_EXITS
static int obs_count(void) { return obs_n < 0 ? 0 : obs_n < OBS_MAX ? obs_n : OBS_MAX; }
#endif

// [DR-1.0.1 #316] Review cycle 1: the pass observer, virtual time's, which records at every wait
// (each present's retrace, each tick sleep) g_timer_ticks as the pass tested it (before the wait's
// own update), target_mode, the target cell and view_cell: the lightning's segments, whose strokes'
// loop runs no tick handler (LB-5).
enum { PASS_MAX = 2048 };

typedef struct Pass {
    uint16_t timer;
    int16_t mode, tx, ty, vc;
} Pass;

static Pass pass[PASS_MAX];
static int pass_n;
// [DR-1.0.1 #320] The pass pins (LB-9; CP_320 D-16): after the i-th pass with target_mode 1 (i
// below pass_pin_n), the value the loop's test then reads.
static uint16_t pass_pin[4];
static int pass_pin_n;
static int pass_mode1;
// With scan_on, the view at the last wait with target_mode 1: a cone's last present (its last
// tick's draw), which the reports after it may redraw.
static bool scan_on;
static Obs last_scan;

static void pass_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (scan_on && g_otc.target_mode == 1) {
        scan_view(&last_scan);
    }
    if (pass_n >= 0 && pass_n < PASS_MAX) {
        Pass *p = &pass[pass_n];
        p->timer = g_timer_ticks;
        p->mode = g_otc.target_mode;
        p->tx = g_otc.target_x;
        p->ty = g_otc.target_y;
        p->vc = g_otc.view_cell;
    }
    pass_n++;
    // [DR-1.0.1 #320] host_advance_to_ns set the new time before this call, and the wait's own
    // tick_update runs after it: the update made here leaves it nothing to add.
    if (pass_pin_n > 0 && g_otc.target_mode == 1) {
        if (pass_mode1 < pass_pin_n) {
            tick_update();
            g_timer_ticks = pass_pin[pass_mode1];
        }
        pass_mode1++;
    }
}

// ------------------------------------------------------------------------------ the fixture

static FONT *font;
static OML_LEVEL lvl;
static OML_CELL lv_cells[LW * LH];
static uint8_t tiles[TILES * TILE];
static uint8_t mask_shape[TILE];
static uint8_t bwood[9 + 16];
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static FIGURE figs[BIG_N];
static COMBAT_ORDER order[BIG_N];
static CHARACTER hero;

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

// A type-0 MSH of w x h at p, every pixel c.
static void msh_fill(uint8_t *p, int w, int h, uint8_t c)
{
    memset(p, 0, 9);
    put_le16(p + 4, (uint16_t)w);
    put_le16(p + 6, (uint16_t)h);
    memset(p + 9, c, (size_t)w * (size_t)h);
}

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
            msh_fill(icons + off + 4 + (size_t)f * TILE, PIX, PIX, C_ICON);
        }
    }
}

// deck.target's synthetic SPELLANM.LIB (CP_316 C-6).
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
            msh_fill(anm_lib + at, w, h, (uint8_t)(C_ANIM + 8 * e + f));
            at += 9 + (size_t)w * (size_t)h;
        }
    }
    return at;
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

#ifndef DECK_FIGURES_EXITS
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

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): "<p><k>", hp 10 of 10, move 5, level 1,
// FIGHTER (4), race 0, ai 1 for 'E'; no condition, no resistance.
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    snprintf(c->name, sizeof c->name, "%c%d", p, k);
    c->hp = 10;
    c->hp_max = 10;
    c->move = 5;
    c->level = 1;
    c->class_bits = 4;
    c->ai = (uint8_t)(p == 'E' ? 1 : 0);
}

// A crew file of n records in the hand-off store, with the count word first for 'E'.
static bool crew_file_make(const char *name, char p, int n)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return false;
    }
    bool ok = true;
    if (p == 'E') {
        const uint8_t word[2] = {(uint8_t)n, (uint8_t)(n >> 8)};
        ok = file_write(f, word, 2) == 2;
    }
    uint8_t rec[REC];
    for (int k = 0; ok && k < n; k++) {
        CHARACTER c;
        record_make(p, k, &c);
        world_character_write(&c, rec);
        ok = file_write(f, rec, REC) == REC;
    }
    file_close(f);
    return ok;
}

static bool rec_put(int side, int k, const CHARACTER *c)
{
    uint8_t rec[REC];
    world_character_write(c, rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at = (int32_t)k * REC + (side == 0 ? 0 : 2);
    return f != NULL && file_seek(f, at, 0) == 0 && file_write(f, rec, REC) == REC;
}

static CHARACTER rec_of(int side, int k)
{
    CHARACTER c;
    record_make(side == 0 ? 'M' : 'E', k, &c);
    return c;
}

static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, bytes, n) && content_set_installation(game);
}

// ICESTRM.MSH in the installation, w x h in 70h.
static bool icestrm_put(int w, int h)
{
    static uint8_t img[9 + 32 * 26];
    msh_fill(img, w, h, C_ICE);
    return inst_put("ICESTRM.MSH", img, 9 + (size_t)w * (size_t)h);
}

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

// Figure i: side, its first record, members (alive and able), 1 x 1 at (x, y) on level 1; the
// count raised to i + 1.
static void fig_at(int i, uint8_t side, int first, int members, int x, int y)
{
    FIGURE *f = &figs[i];
    memset(f, 0, sizeof *f);
    f->side = side;
    f->first = (uint8_t)first;
    f->members = (uint8_t)members;
    f->alive = (uint8_t)members;
    f->able = (uint8_t)members;
    f->pos.deck = 1;
    f->pos.level = 1;
    f->pos.x = (int16_t)x;
    f->pos.y = (int16_t)y;
    f->pos.width = 1;
    f->pos.height = 1;
    f->pos.icon = (uint8_t)(i % 5);
    if (g_otc.figure_count < i + 1) {
        g_otc.figure_count = (int16_t)(i + 1);
    }
}

// The level: w x h of visible floor, a wall border.
static void level_make(int w, int h)
{
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = (uint8_t)w;
    lvl.h.height = (uint8_t)h;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            OML_CELL *c = &lv_cells[y * w + x];
            c->tile = 0;
            c->flags = (uint8_t)(x == 0 || y == 0 || x == w - 1 || y == h - 1 ? 0x05 : 0x04);
            c->area = 1;
        }
    }
    lvl.cells = lv_cells;
}

static OML_CELL *at(int x, int y) { return &lv_cells[y * lvl.h.width + x]; }

// The scene: start(leaf); the target (no erase buffer) current and cleared; the font; the level;
// the images; the view (2, 2), row and col 3, margin 2; the crew files opened 'c'; SPELLANM.LIB
// opened 'c'; ICESTRM.MSH (32 x 26); the main and target chains; no figure; HERO (M0) the active
// record; crew_levels and enemy_levels 10; phase 1; no delay, sound, music, bars or button
// animations; g_rand at 1; virtual time from 0 with the tick observer, nothing recorded.
static bool scene(const char *leaf)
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
    level_make(LW, LH);
    for (int t = 0; t < TILES; t++) {
        msh_fill(tiles + (size_t)t * TILE, PIX, PIX, C_TILE);
    }
    icons_make();
    msh_fill(bwood, 4, 4, 0x30);
    g_otc.bwood = bwood;
    g_otc.map = &lvl;
    g_otc.tile_lib = tiles;
    g_otc.dress_lib = tiles;
    g_otc.tnm_lib = tiles;
    g_otc.icon_lib = icons;
    g_otc.mask_shape = mask_shape;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    g_otc.view_cell = VIEW_Y * LW + VIEW_X;
    g_otc.view_row = 3;
    g_otc.view_col = 3;
    g_otc.margin = 2;
    g_otc.level = 1;
    g_otc.deck = 1;
    if (!crew_file_make("BOARD.CRW", 'M', CREW_N) || !crew_file_make("OPCREW.CRW", 'E', CREW_N)) {
        return false;
    }
    g_otc.board_file = file_open("board.crw", "c");
    g_otc.opcrew_file = file_open("opcrew.crw", "c");
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL ||
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !icestrm_put(32, 26)) {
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
    memset(figs, 0, sizeof figs);
    memset(order, 0, sizeof order);
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = 0;
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    record_make('M', 0, &hero);
    g_otc.active = &hero;
    g_otc.crew_levels = 10;
    g_otc.enemy_levels = 10;
    g_otc.phase = 1;
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    brand_srand(&g_rand, 1);
    host_use_virtual_time(&clock_1993, pass_seen, NULL); // [DR-1.0.1 #316] the pass observer
    tick_reset();
    obs_n = 0;
    jump_at = -1;
    jump2_at = -1; // [DR-1.0.1 #320]
    ticks_at = -1;
    timer_set_tick_handler(obs_tick);
    pass_n = 0;
    pass_pin_n = 0; // [DR-1.0.1 #320]
    pass_mode1 = 0;
    scan_on = false;
    return true;
}

#ifdef DECK_FIGURES_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// FGX-1, FGX-2: figure_condition_add / figure_condition_remove on side 1 with OPCREW.CRW NULL.
UTEST(figures_exit, FGX_1_add_null)
{
    (void)utest_result;
    if (!scene("fgx1")) {
        exit(98);
    }
    fig_at(0, 1, 0, 1, 10, 10);
    g_otc.opcrew_file = NULL;
    marker("FGX-1");
    figure_condition_add(&g_otc, &figs[0], 0x22, 3);
    returned();
}

UTEST(figures_exit, FGX_2_remove_null)
{
    (void)utest_result;
    if (!scene("fgx2")) {
        exit(98);
    }
    fig_at(0, 1, 0, 1, 10, 10);
    g_otc.opcrew_file = NULL;
    marker("FGX-2");
    figure_condition_remove(&g_otc, &figs[0], 0x22);
    returned();
}

// FGX-3-FGX-6: figure_hp_adjust on member 0 named with 26 bytes and no NUL: healed (+5), unaffected
// (MR 255, -4), killed (hp 3, -4), damaged (hp 9, -4).
static void hp_name_exit(const char *leaf, const char *id, int16_t hp, uint8_t mr, int16_t amount)
{
    if (!scene(leaf)) {
        exit(98);
    }
    fig_at(0, 1, 0, 1, 10, 10);
    CHARACTER c = rec_of(1, 0);
    memset(c.name, 'A', sizeof c.name);
    c.hp = hp;
    c.magic_resistance = mr;
    if (!rec_put(1, 0, &c)) {
        exit(98);
    }
    marker(id);
    figure_hp_adjust(&figs[0], amount, 0);
    returned();
}

UTEST(figures_exit, FGX_3_healed_name)
{
    (void)utest_result;
    hp_name_exit("fgx3", "FGX-3", 3, 0, 5);
}

UTEST(figures_exit, FGX_4_unaffected_name)
{
    (void)utest_result;
    hp_name_exit("fgx4", "FGX-4", 9, 255, -4);
}

UTEST(figures_exit, FGX_5_killed_name)
{
    (void)utest_result;
    hp_name_exit("fgx5", "FGX-5", 3, 0, -4);
}

UTEST(figures_exit, FGX_6_damaged_name)
{
    (void)utest_result;
    hp_name_exit("fgx6", "FGX-6", 9, 0, -4);
}

// A map of width 0 for FGX-7-FGX-9, FGX-16-FGX-18.
static void width_0(const char *leaf)
{
    if (!scene(leaf)) {
        exit(98);
    }
    lvl.h.width = 0;
}

UTEST(figures_exit, FGX_7_projectile_width_0)
{
    (void)utest_result;
    width_0("fgx7");
    marker("FGX-7");
    (void)projectile_anim_play(8, 10, 12, 8, 0);
    returned();
}

UTEST(figures_exit, FGX_8_segment_width_0)
{
    (void)utest_result;
    width_0("fgx8");
    marker("FGX-8");
    lightning_segment_draw(3, 4, 6, 4, 0);
    returned();
}

UTEST(figures_exit, FGX_9_bolt_width_0)
{
    (void)utest_result;
    width_0("fgx9");
    marker("FGX-9");
    (void)lightning_bolt(5, 10, 8, 10, 4);
    returned();
}

// FGX-10: lightning_bolt at its own cell (10, 10) with its four neighbours walls.
UTEST(figures_exit, FGX_10_bolt_boxed)
{
    (void)utest_result;
    if (!scene("fgx10")) {
        exit(98);
    }
    at(10, 9)->flags = 0x05;
    at(10, 11)->flags = 0x05;
    at(9, 10)->flags = 0x05;
    at(11, 10)->flags = 0x05;
    marker("FGX-10");
    (void)lightning_bolt(10, 10, 10, 10, 4);
    returned();
}

// FGX-11: lightning_bolt at its own cell (0, 0): its neighbour (0, -1) through the accessor.
UTEST(figures_exit, FGX_11_bolt_corner)
{
    (void)utest_result;
    if (!scene("fgx11")) {
        exit(98);
    }
    brand_srand(&g_rand, 3);
    marker("FGX-11");
    (void)lightning_bolt(0, 0, 0, 0, 4);
    returned();
}

// FGX-12: lightning_bounce on a diagonal line with dir_x 1 at the wall (0, 0): the side cell
// (-1, 0) through the accessor.
UTEST(figures_exit, FGX_12_bounce_side)
{
    (void)utest_result;
    if (!scene("fgx12")) {
        exit(98);
    }
    LINE_STEP l;
    memset(&l, 0, sizeof l);
    l.x2 = 40;
    l.y2 = 30;
    l.speed = 1;
    line_step_init(&l);
    l.dir_x = 1;
    marker("FGX-12");
    lightning_bounce(&l, 0, 0, 1, 1);
    returned();
}

UTEST(figures_exit, FGX_13_spacing_0)
{
    (void)utest_result;
    if (!scene("fgx13")) {
        exit(98);
    }
    static uint8_t img[9 + 1];
    msh_fill(img, 1, 1, 0x71);
    marker("FGX-13");
    explosion_draw(80, 80, img, 40, 0);
    returned();
}

// FGX-14: radius 30, spacing 20: the second ring's k is 0.
UTEST(figures_exit, FGX_14_ring_k_0)
{
    (void)utest_result;
    if (!scene("fgx14")) {
        exit(98);
    }
    static uint8_t img[9 + 1];
    msh_fill(img, 1, 1, 0x71);
    marker("FGX-14");
    explosion_draw(80, 80, img, 30, 20);
    returned();
}

// FGX-15: an image 1 pixel wide: its step 1 - 0 - 1 = 0.
UTEST(figures_exit, FGX_15_blast_step_0)
{
    (void)utest_result;
    if (!scene("fgx15")) {
        exit(98);
    }
    static uint8_t img[9 + 4];
    msh_fill(img, 1, 4, 0x71);
    marker("FGX-15");
    (void)explosion_anim_play(10, 10, img, 2, 1);
    returned();
}

UTEST(figures_exit, FGX_16_blast_width_0)
{
    (void)utest_result;
    width_0("fgx16");
    static uint8_t img[9 + 26 * 22];
    msh_fill(img, 26, 22, 0x71);
    marker("FGX-16");
    (void)explosion_anim_play(10, 10, img, 2, 1);
    returned();
}

UTEST(figures_exit, FGX_17_trail_width_0)
{
    (void)utest_result;
    width_0("fgx17");
    static uint8_t img[9 + 1];
    msh_fill(img, 1, 1, C_ICE);
    marker("FGX-17");
    cone_trail_draw(240, 240, 300, 240, 0, 0, 0, 8, 0, img);
    returned();
}

UTEST(figures_exit, FGX_18_cone_width_0)
{
    (void)utest_result;
    width_0("fgx18");
    marker("FGX-18");
    (void)cone_of_cold(10, 10, 11, 10, 9, 3);
    returned();
}

// FGX-19: the list's allocation fails.
UTEST(figures_exit, FGX_19_cone_alloc)
{
    (void)utest_result;
    if (!scene("fgx19")) {
        exit(98);
    }
    mem_test_fail_alloc(1);
    marker("FGX-19");
    (void)cone_of_cold(10, 10, 11, 10, 9, 3);
    returned();
}

// FGX-20: no ICESTRM.MSH in the installation.
UTEST(figures_exit, FGX_20_cone_no_icestrm)
{
    (void)utest_result;
    if (!scene("fgx20")) {
        exit(98);
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ICESTRM.MSH", game);
    if (remove(path) != 0 || !content_set_installation(game)) {
        exit(98);
    }
    marker("FGX-20");
    (void)cone_of_cold(10, 10, 11, 10, 9, 3);
    returned();
}

// FGX-21: a 100 x 13 floor (the view needs 13 rows), the cone from (1, 2) through (2, 2) of length
// 120, 95 figures one per cell from (2, 2): the 91st listing finds the list full.
UTEST(figures_exit, FGX_21_cone_list_full)
{
    (void)utest_result;
    if (!scene("fgx21")) {
        exit(98);
    }
    static OML_CELL wide[100 * 13];
    for (int i = 0; i < 100 * 13; i++) {
        wide[i] = (OML_CELL){0};
        wide[i].flags = 0x04;
        wide[i].area = 1;
    }
    lvl.h.width = 100;
    lvl.h.height = 13;
    lvl.cells = wide;
    g_otc.view_cell = 0;
    for (int i = 0; i < 95; i++) {
        fig_at(i, 1, 0, 1, 2 + i, 2);
    }
    marker("FGX-21");
    (void)cone_of_cold(1, 2, 2, 2, 9, 120);
    returned();
}

// FGX-22: the cone from (0, -1) through (0, -2): the head's first cell (1, -1) (the view at column
// and row 2, C's truncation) through the accessor.
UTEST(figures_exit, FGX_22_cone_cell)
{
    (void)utest_result;
    if (!scene("fgx22")) {
        exit(98);
    }
    marker("FGX-22");
    (void)cone_of_cold(0, -1, 0, -2, 9, 3);
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

// Record i of the observer, a zeroed one outside the records (the analyzer's bound).
static const Obs *orec(int i)
{
    static const Obs none = {0};
    return i >= 0 && i < OBS_MAX ? &obs[i] : &none;
}

static CHARACTER rec_get(int side, int k)
{
    uint8_t rec[REC];
    memset(rec, 0, sizeof rec);
    FILEOBJ *f = side == 0 ? g_otc.board_file : g_otc.opcrew_file;
    int32_t at_byte = (int32_t)k * REC + (side == 0 ? 0 : 2);
    if (file_seek(f, at_byte, 0) != 0) {
        fprintf(stderr, "rec_get: no record %d of side %d\n", k, side);
        memset(&rec, 0, sizeof rec);
    } else {
        (void)file_read(f, rec, REC);
    }
    CHARACTER c;
    world_character_read(rec, &c);
    return c;
}

// Record k of side changed by fn's caller: hp and the rest record_make's.
static bool hp_put(int side, int k, int16_t hp)
{
    CHARACTER c = rec_of(side, k);
    c.hp = hp;
    return rec_put(side, k, &c);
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

// The draws from seed a to seed b, -1 past 100000.
static int draws_between(uint32_t a, uint32_t b)
{
    for (int n = 0; n <= 100000; n++) {
        if (a == b) {
            return n;
        }
        (void)m_draw(&a);
    }
    return -1;
}

typedef struct Q {
    int sides, lo, hi;
} Q;

#define ANY {1, 0, 0}

// A seed whose draws k < n meet q[k].
static uint16_t seed_q(const Q *q, int n)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        uint32_t m = s;
        bool ok = true;
        for (int k = 0; ok && k < n; k++) {
            int v = (int32_t)m_draw(&m) * q[k].sides / 0x8000;
            ok = v >= q[k].lo && v <= q[k].hi;
        }
        if (ok) {
            return (uint16_t)s;
        }
    }
    fprintf(stderr, "no seed\n");
    exit(98);
}

// The identity font's text at (x, y) in color, every pixel of it (test_panel.c's font model).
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

// The message box's line k holds text in color.
static bool line_is(int k, const char *text, uint8_t color)
{
    if (text_at(11, 159 + 7 * k, text, color)) {
        return true;
    }
    fprintf(stderr, "line %d is not \"%s\" in %02X\n", k, text, color);
    return false;
}

static void msg_reset(void)
{
    memset(tgt->bits + 159 * SW, 0, (size_t)(SH - 159) * SW);
    g_otc.msg_line = 0;
    g_otc.msg_lines = 4;
}

// ------------------------------------------------------------------------------ the save model

// CP_314 C-2's table (as deck.actions' save_table): {base, k}.
static const int save_table[4][5][2] = {
    {{14, 0xA5B}, {16, 0xA5B}, {15, 0xA5B}, {17, 0xC3D}, {17, 0xA5B}},
    {{14, 0x493}, {11, 0x618}, {13, 0x61A}, {15, 0x618}, {12, 0x618}},
    {{10, 0x6BC}, {14, 0x6BC}, {13, 0x6BC}, {16, 0x6BC}, {15, 0x6BC}},
    {{13, 0x3CF}, {14, 0x618}, {12, 0x618}, {16, 0x3CF}, {15, 0x618}},
};

static int floor4096(long v) { return (int)(v >= 0 ? v / 4096 : -((-v + 4095) / 4096)); }

static bool has_cond(const CHARACTER *c, int code)
{
    for (int i = 0; i < 10; i++) {
        if (c->conditions[i].code == code) {
            return true;
        }
    }
    return false;
}

// char_save_number as CP_314 C-2 states it: the class group, the table, the kind's modifiers,
// - save_bonus, the globe at category 4 below spell level 4.
static int save_n(const CHARACTER *c, int category, int kind, int spell_level)
{
    int g = 0;
    if (c->race != 6 && c->class_bits != 0) {
        g = c->class_bits == 1 || c->class_bits == 2 ? 2
            : c->class_bits == 0x20                  ? 1
            : c->class_bits == 0x40                  ? 3
                                                     : 0;
    }
    int n = (int16_t)(save_table[g][category][0] -
                      floor4096((long)c->level * save_table[g][category][1]));
    switch (kind) {
    case 0:
        n -= has_cond(c, 0x2C) ? 3 : 0;
        n -= has_cond(c, 0x19) ? 2 : 0;
        n = (c->immunity & 0x80) != 0 ? 0 : n;
        break;
    case 1:
        n = (c->immunity & 0x400) != 0 ? 0 : n;
        break;
    case 4:
        n = (c->immunity & 0x800) != 0 ? 0 : n;
        break;
    case 5:
        n -= has_cond(c, 0x2B) ? 3 : 0;
        n -= has_cond(c, 0x1A) ? 2 : 0;
        n = (c->immunity & 0x100) != 0 ? 0 : n;
        break;
    case 7:
        n = (c->immunity & 0x4000) != 0 ? 0 : n;
        break;
    default:
        break;
    }
    n = (int16_t)(n - c->save_bonus[category]);
    if (category == 4 && spell_level < 4 && has_cond(c, 0x20)) {
        n = 0;
    }
    return n;
}

// The save draw that fails (n - 1) or makes (n) the save of c.
static Q save_q(const CHARACTER *c, int category, int kind, int level, bool saved)
{
    int n = save_n(c, category, kind, level);
    int v = saved ? n : n - 1;
    return (Q){20, v, v};
}

// ------------------------------------------------------------------------------ the line model

// deck.lines' model of the stepper (lines_model.py's rules).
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

// The direction line_step_init gives (CP_316 C-3): +-8 on the major axis, (minor x +-8) / major
// truncated on the other; a straight line's +-8 on its axis.
static void lm_dir(const LModel *m, int *dx, int *dy)
{
    if (m->straight) {
        *dx = m->xmaj ? 8 * m->sx : 0;
        *dy = m->xmaj ? 0 : 8 * m->sy;
        return;
    }
    int minor = m->minor * 8 / m->major;
    *dx = m->xmaj ? 8 * m->sx : minor * m->sx;
    *dy = m->xmaj ? minor * m->sy : 8 * m->sy;
}

// The cell of a flight point (C-4): the view's column + (x - 24 col + 12) / 24, C's truncation.
static int cell_of(int p, int origin) { return origin + (p - PIX * origin + PIX / 2) / PIX; }

// ---------------------------------------------------------------------------- the anim model

// The record index of the first tick with target_mode 1 and the count of them from it; -1 when
// none.
static int mode_run(int *count)
{
    int first = -1;
    *count = 0;
    for (int i = 0; i < obs_count(); i++) {
        if (orec(i)->mode == 1) {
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

// C-4's ticks from first after flight ticks in flight: the arrival at the next; the frame loop
// from the tick after it until the first tick whose frame is last_frame (-1: that next tick
// itself, the miss's state 2 to 3), the pause of len set at the tick after, done at the first tick
// at or past it. -1 when the records end first.
static int anim_ticks(int first, int flight, int last_frame, int len)
{
    if (first < 0 || flight < 0) {
        return -1;
    }
    int i = first + flight + 1;
    if (last_frame >= 0) {
        while (i < obs_count() && orec(i)->frame != last_frame) {
            i++;
        }
    }
    int pause_at = i + 1;
    if (pause_at >= obs_count()) {
        return -1;
    }
    uint16_t until = (uint16_t)(orec(pause_at)->timer + len);
    int j = pause_at + 1;
    while (j < obs_count() && orec(j)->timer < until) {
        j++;
    }
    return j < obs_count() ? j - first + 1 : -1;
}

// The view's count of colours lo-hi in record i.
static int hist_of(int i, int lo, int hi)
{
    if (i < 0 || i >= OBS_MAX) {
        return 0;
    }
    int n = 0;
    for (int c = lo; c <= hi; c++) {
        n += orec(i)->hist[c];
    }
    return n;
}

// The buffer's view count of colours lo-hi now.
static int view_count(int lo, int hi)
{
    int n = 0;
    for (int y = 7; y <= 150; y++) {
        for (int x = 8; x <= 175; x++) {
            int c = tgt->bits[y * SW + x];
            n += c >= lo && c <= hi ? 1 : 0;
        }
    }
    return n;
}

// -------------------------------------------------------------------------- the flight model

// [DR-1.0.1 #316] Review cycle 1 (findings 1-3): the projectile's and the cone's flight, view and
// trail per tick, from CP_316 C-4 and C-5 (and CP_305 C-2's view), with GD-1.0.1 PD-91 at the
// trail; the cases compare the observer's records with them.

// combat_view_center's view (CP_305 C-2): kept when (x, y) lies strictly inside it (vx < x < vx +
// 6, vy < y < vy + 5) and the view within 2 to w - 11 and h - 11; else (x - 3, y - 3) brought into
// those limits.
static int vc_center(int vc, int x, int y)
{
    int w = lvl.h.width;
    int h = lvl.h.height;
    int vx = vc % w;
    int vy = vc / w;
    if (vx < x && x < vx + 6 && vy < y && y < vy + 5 && vx >= 2 && vx <= w - 11 && vy >= 2 &&
        vy <= h - 11) {
        return vc;
    }
    int cx = x - 3;
    int cy = y - 3;
    cx = cx < 2 ? 2 : cx > w - 11 ? w - 11 : cx;
    cy = cy < 2 ? 2 : cy > h - 11 ? h - 11 : cy;
    return cx + cy * w;
}

// A flight's view (C-4): the kept view's column and row, the view cell now, the scroll so far; a
// tick's point in the view (px, py, the origin (8, 7) added) and its cell (tx, ty).
typedef struct Fly {
    int col0, row0, vc, sx, sy, px, py, tx, ty;
} Fly;

static void fly_init(Fly *f, int vc0)
{
    memset(f, 0, sizeof *f);
    f->col0 = vc0 % lvl.h.width;
    f->row0 = vc0 / lvl.h.width;
    f->vc = vc0;
}

// The point (x, y) less the kept view's corner x 24, + 12 and the scroll; its cell the view's
// column and row + the quotient by 24 (C's truncation); then + 8, + 7.
static void fly_cell(Fly *f, int x, int y)
{
    int w = lvl.h.width;
    int vx = x - PIX * f->col0 + PIX / 2 + f->sx;
    int vy = y - PIX * f->row0 + PIX / 2 + f->sy;
    f->tx = f->vc % w + vx / PIX;
    f->ty = f->vc / w + vy / PIX;
    f->px = vx + 8;
    f->py = vy + 7;
}

// The scroll: px below 8 / above 175 moves the scroll by +72 / -72, the cell and the view by -3 /
// +3; py below 7 / above 150 likewise on y, the view by 3 rows.
static void fly_scroll(Fly *f)
{
    int w = lvl.h.width;
    if (f->px < 8) {
        f->sx += 72;
        f->tx -= 3;
        f->vc -= 3;
    } else if (f->px > 175) {
        f->sx -= 72;
        f->tx += 3;
        f->vc += 3;
    }
    if (f->py < 7) {
        f->sy += 72;
        f->ty -= 3;
        f->vc -= 3 * w;
    } else if (f->py > 150) {
        f->sy -= 72;
        f->ty += 3;
        f->vc += 3 * w;
    }
}

// (x, y) inside the view (8, 7)-(175, 150).
static bool in_view(int x, int y) { return x >= 8 && x <= 175 && y >= 7 && y <= 150; }

// A projectile's flight tick: the point's place in the view (the stroke's start) before the
// scroll, the cell and the view after it, the line's direction.
typedef struct PTick {
    int px, py, tx, ty, vc, dx, dy;
} PTick;

enum { PT_MAX = 64 };

// The flight from cell (x1, y1) to (x2, y2) with the view vc before the call: each tick the line
// stepped 8 (a failed step is the arrival); returns the ticks before the arrival.
static int proj_model(int vc, int x1, int y1, int x2, int y2, PTick *t)
{
    Fly f;
    fly_init(&f, vc_center(vc, x1, y1));
    LModel m;
    lm_init(&m, PIX * x1, PIX * y1, PIX * x2, PIX * y2);
    int dx = 0;
    int dy = 0;
    lm_dir(&m, &dx, &dy);
    int n = 0;
    while (n < PT_MAX && lm_call(&m, 8) == 0) {
        fly_cell(&f, m.x, m.y);
        PTick *p = &t[n];
        p->px = f.px;
        p->py = f.py;
        fly_scroll(&f);
        p->tx = f.tx;
        p->ty = f.ty;
        p->vc = f.vc;
        p->dx = dx;
        p->dy = dy;
        n++;
    }
    return n;
}

// The opaque test as oml_flags_opaque states it (1 without 10h, 2 without 20h, or 8).
static bool opaque_at(int x, int y)
{
    if (x < 0 || y < 0 || x >= lvl.h.width || y >= lvl.h.height) {
        return true;
    }
    uint8_t f = at(x, y)->flags;
    return ((f & 1) != 0 && (f & 0x10) == 0) || ((f & 2) != 0 && (f & 0x20) == 0) || (f & 8) != 0;
}

enum { CT_MAX = 160, CT_IMG = ICE_MAX, TRAIL_CAP = 400 };

// cone_trail_draw (C-5, D-11) for a 1 x 1 image: from the trail's start (x1, y1) and the head (hx,
// hy), map pixels taken into the flight's kept view (- 24 col0, + 12, + the scroll), steps of 2 x
// (sx, sy) while more than 8 pixels from the head on either axis, each image at its place when
// that lies in the view; with pd91 also no step once the trail lies more than 8 pixels past the
// head on the main axis (x when |sx| >= |sy|). The in-view places in img (raster order, up to
// CT_IMG) and their count returned; *cut when PD-91's test ended it, *endless past TRAIL_CAP
// images, *past the last place's distance past the head on the main axis.
static int trail_model(int x1, int y1, int hx, int hy, const Fly *f, int sx, int sy, bool pd91,
                       int16_t (*img)[2], bool *cut, bool *endless, int *past)
{
    int x = x1 - PIX * f->col0 + PIX / 2 + f->sx;
    int y = y1 - PIX * f->row0 + PIX / 2 + f->sy;
    int ex = hx - PIX * f->col0 + PIX / 2 + f->sx;
    int ey = hy - PIX * f->row0 + PIX / 2 + f->sy;
    bool xmain = abs(sx) >= abs(sy);
    int sign = xmain ? (sx > 0) - (sx < 0) : (sy > 0) - (sy < 0);
    int n = 0;
    int steps = 0;
    *cut = false;
    *endless = false;
    while (abs(ex - x) > 8 || abs(ey - y) > 8) {
        if (pd91 && (xmain ? x - ex : y - ey) * sign > 8) {
            *cut = true;
            break;
        }
        if (steps >= TRAIL_CAP) {
            *endless = true;
            break;
        }
        x += 2 * sx;
        y += 2 * sy;
        steps++;
        if (x >= 8 && x <= 175 && y >= 7 && y <= 150) {
            if (img != NULL && n < CT_IMG) {
                img[n][0] = (int16_t)x;
                img[n][1] = (int16_t)y;
            }
            n++;
        }
    }
    *past = (xmain ? x - ex : y - ey) * sign;
    // Raster order: y, then x.
    for (int i = 1; img != NULL && i < n && i < CT_IMG; i++) {
        for (int j = i; j > 0 && (img[j][1] < img[j - 1][1] ||
                                  (img[j][1] == img[j - 1][1] && img[j][0] < img[j - 1][0]));
             j--) {
            int16_t tx = img[j][0];
            int16_t ty = img[j][1];
            img[j][0] = img[j - 1][0];
            img[j][1] = img[j - 1][1];
            img[j - 1][0] = tx;
            img[j - 1][1] = ty;
        }
    }
    return n;
}

// A cone's tick as it leaves the target cell and the view; drawn (the map and the trail); the
// trail's in-view images (PD-91 on); PD-91's test met; the original's trail (without it) endless;
// the last image's distance past the head on the main axis.
typedef struct CTick {
    int tx, ty, vc;
    bool drawn, cut, endless;
    int n, past;
    int16_t img[CT_IMG][2];
} CTick;

typedef struct CModel {
    int ticks;  // the loop's ticks, -1 past CT_MAX
    bool broke; // ended at an edge, without the last tick's draw
    int vc0;
    int nl;
    int list[90];
    CTick t[CT_MAX];
} CModel;

// cone_of_cold's loop (C-5, D-11; GD-1.0.1 PD-91 at the trail, PD-15 at the pause) with the view
// vc and g_otc.ticks ticks0 before the call, the figures of the scene: line A's end length cell
// steps past the target; line B in pixels at speed 8 from the target's corner, not stepped on the
// first tick; each tick in flight the head's cell, an opaque one a stop, else the scroll; an edge
// cell (x <= 1, > w - 2, y < 2, > h - 2) the end without the draw; in flight and in the pause the
// trail; a new cell in flight lists the first figure alive there and counts length down; a stop
// starts the pause to the counter above stop + 4 (or below the stop when that is 65535).
static void cone_model(int x1, int y1, int x2, int y2, int length, int vc, uint16_t ticks0,
                       CModel *cm)
{
    memset(cm, 0, sizeof *cm);
    int w = lvl.h.width;
    int h = lvl.h.height;
    LModel a;
    lm_init(&a, x1, y1, x2, y2);
    a.x = x2;
    a.y = y2;
    for (int i = 0; i < length; i++) {
        lm_step(&a);
    }
    Fly f;
    cm->vc0 = vc_center(vc, x2, y2);
    fly_init(&f, cm->vc0);
    LModel b;
    lm_init(&b, PIX * x2, PIX * y2, PIX * a.x, PIX * a.y);
    int dx = 0;
    int dy = 0;
    lm_dir(&b, &dx, &dy);
    int state = -1;
    int remaining = length;
    int last_x = -1;
    int last_y = -1;
    int tx = x2;
    int ty = y2;
    uint16_t stop = 0;
    uint16_t end = 0;
    for (int t = 0; t < CT_MAX; t++) {
        uint16_t ticks = (uint16_t)(ticks0 + t + 1);
        CTick *c = &cm->t[t];
        if (state == 0 && lm_call(&b, 8) != 0) {
            state = 1;
        }
        if (state == -1) {
            state = 0;
        }
        if (state == 0) {
            fly_cell(&f, b.x, b.y);
            if (opaque_at(f.tx, f.ty)) {
                state = 1;
            } else {
                fly_scroll(&f);
            }
            tx = f.tx;
            ty = f.ty;
        }
        c->tx = tx;
        c->ty = ty;
        c->vc = f.vc;
        cm->ticks = t + 1;
        if (tx <= 1 || tx > w - 2 || ty < 2 || ty > h - 2) {
            cm->broke = true;
            return;
        }
        if (state == 0 || state == 0x32) {
            bool cut = false;
            bool endless = false;
            int past = 0;
            c->drawn = true;
            c->n = trail_model(PIX * x2, PIX * y2, b.x, b.y, &f, dx, dy, true, c->img, &c->cut,
                               &endless, &c->past);
            (void)trail_model(PIX * x2, PIX * y2, b.x, b.y, &f, dx, dy, false, NULL, &cut,
                              &c->endless, &past);
            if (state == 0 && (last_x != tx || last_y != ty)) {
                for (int j = 0; j < g_otc.figure_count; j++) {
                    if (figs[j].alive != 0 && figs[j].pos.x == tx && figs[j].pos.y == ty) {
                        if (cm->nl < 90) {
                            cm->list[cm->nl++] = j;
                        }
                        break;
                    }
                }
                remaining--;
                if (remaining == 0) {
                    state = 1;
                }
                last_x = tx;
                last_y = ty;
            }
        }
        if (state == 1) {
            state = 0x32;
            stop = ticks;
            end = (uint16_t)(stop + 4);
        }
        if (state == 0x32 && (ticks > end || (end == 0xFFFF && ticks < stop))) {
            return;
        }
    }
    cm->ticks = -1;
}

// Tick i of the model, a zeroed one outside its ticks (the analyzer's bound).
static const CTick *ctick(const CModel *cm, int i)
{
    static const CTick none = {0};
    return i >= 0 && i < CT_MAX && i < cm->ticks ? &cm->t[i] : &none;
}

// The trail images of a record (its ice places) are the model tick's.
static bool ice_is(const Obs *o, const CTick *c, const char *what, int i)
{
    int n = c == NULL ? 0 : c->n;
    bool ok = o->ice_n == n;
    for (int k = 0; ok && k < n && k < ICE_MAX; k++) {
        ok = o->ice[k][0] == c->img[k][0] && o->ice[k][1] == c->img[k][1];
    }
    if (!ok) {
        fprintf(stderr, "%s %d: %d ice pixels, the model %d", what, i, o->ice_n, n);
        if (o->ice_n > 0) {
            fprintf(stderr, ", first (%d, %d)", o->ice[0][0], o->ice[0][1]);
        }
        if (n > 0) {
            fprintf(stderr, ", the model's (%d, %d)", c->img[0][0], c->img[0][1]);
        }
        fprintf(stderr, "\n");
    }
    return ok;
}

// The figures' summed xp_value of the model's list, each figure once (hp 1: killed at its first
// listing, the later ones finding it dead).
static int32_t model_xp(const CModel *cm)
{
    uint32_t xp = 0;
    for (int i = 0; i < cm->nl; i++) {
        bool again = false;
        for (int k = 0; k < i; k++) {
            again = again || cm->list[k] == cm->list[i];
        }
        if (!again) {
            const FIGURE *fg = &figs[cm->list[i]];
            CHARACTER c;
            uint8_t rec[REC];
            memset(rec, 0, sizeof rec);
            FILEOBJ *fl = fg->side == 0 ? g_otc.board_file : g_otc.opcrew_file;
            if (file_seek(fl, (int32_t)fg->first * REC + (fg->side == 0 ? 0 : 2), 0) == 0) {
                (void)file_read(fl, rec, REC);
            }
            world_character_read(rec, &c);
            xp += c.xp_value;
        }
    }
    return (int32_t)xp;
}

// ======================================================================= OVL07: FG-1-FG-13

// A squad of members at first, side, at (10, 10): figure 0.
static void squad(uint8_t side, int first, int members)
{
    g_otc.figure_count = 0;
    fig_at(0, side, first, members, 10, 10);
}

// FG-1: figure_spell_damage(fig, 6, 4, 2, 0, 3) on a squad of 3 at first 4, side 0 then 1, hp 10,
// MR 0: the save draws at n - 1, n, n - 1 (n = save_n's 17): 6, 3, 6 off (hp 4, 7, 4); records 4,
// 5, 6 written (OPCREW at +2 for side 1), record 7 untouched; foe_bits 800h on each; the report's
// injured line with the total 15 (0Eh); 0 returned; three draws.
UTEST(figures, FG_1_damage)
{
    for (int side = 0; side < 2; side++) {
        ASSERT_TRUE(scene("fg1"));
        squad((uint8_t)side, 4, 3);
        msg_reset();
        CHARACTER c = rec_of(side, 4);
        const Q q[3] = {save_q(&c, 4, 2, 3, false), save_q(&c, 4, 2, 3, true),
                        save_q(&c, 4, 2, 3, false)};
        uint16_t s = seed_q(q, 3);
        brand_srand(&g_rand, s);
        size_t live = mem_test_live();
        EXPECT_EQ(N(0), N(figure_spell_damage(&figs[0], 6, 4, 2, 0, 3)));
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(s, 3)), N(g_rand.seed));
        static const int16_t want[3] = {4, 7, 4};
        for (int m = 0; m < 3; m++) {
            CHARACTER r = rec_get(side, 4 + m);
            EXPECT_EQ(N(want[m]), N(r.hp));
            EXPECT_EQ(N(0x800), N(r.foe_bits));
        }
        EXPECT_EQ(N(10), N(rec_get(side, 7).hp));
        EXPECT_EQ(N(0), N(rec_get(side, 7).foe_bits));
        EXPECT_EQ(N(3), N(figs[0].alive));
        EXPECT_TRUE(side == 0
                        ? line_is(0, " 3 of M6'S SQUAD ARE INJURED FOR A TOTAL OF 15 DAMAGE.", 0x0E)
                        : line_is(0, " 3 E6S ARE INJURED FOR A TOTAL OF 15 DAMAGE.", 0x0E));
    }
}

// FG-2: flags 1: figure_target_member's pick (CP_313: a draw x 3 / 8000h) on member 1, then its
// save: only record 5 written (hp 4), count 1; every member at hp 0: the 9 picks, none: 0, no
// report, no write.
UTEST(figures, FG_2_one_member)
{
    ASSERT_TRUE(scene("fg2"));
    squad(0, 4, 3);
    msg_reset();
    CHARACTER c = rec_of(0, 5);
    const Q q[2] = {{3, 1, 1}, save_q(&c, 4, 2, 3, false)};
    uint16_t s = seed_q(q, 2);
    brand_srand(&g_rand, s);
    EXPECT_EQ(N(0), N(figure_spell_damage(&figs[0], 6, 4, 2, 1, 3)));
    EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    EXPECT_EQ(N(10), N(rec_get(0, 4).hp));
    EXPECT_EQ(N(4), N(rec_get(0, 5).hp));
    EXPECT_EQ(N(10), N(rec_get(0, 6).hp));
    EXPECT_EQ(N(1), N(g_otc.msg_line));

    ASSERT_TRUE(scene("fg2b"));
    squad(0, 4, 3);
    msg_reset();
    for (int m = 0; m < 3; m++) {
        ASSERT_TRUE(hp_put(0, 4 + m, 0));
    }
    brand_srand(&g_rand, 5);
    size_t live = mem_test_live();
    EXPECT_EQ(N(0), N(figure_spell_damage(&figs[0], 6, 4, 2, 1, 3)));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(m_after(5, 9)), N(g_rand.seed));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    for (int m = 0; m < 3; m++) {
        EXPECT_EQ(N(0), N(rec_get(0, 4 + m).hp));
        EXPECT_EQ(N(0), N(rec_get(0, 4 + m).foe_bits));
    }
}

// FG-3: alive 0 at the call: the report at once ("M4'S SQUAD IS UNINJURED.", no draw, no write);
// alive 1 with M0 (hp 1) killed first: the loop stops after M0 (records 5 and 6 untouched), the
// report's death sound draws once.
UTEST(figures, FG_3_alive)
{
    ASSERT_TRUE(scene("fg3"));
    squad(0, 4, 3);
    figs[0].alive = 0;
    msg_reset();
    brand_srand(&g_rand, 7);
    EXPECT_EQ(N(0), N(figure_spell_damage(&figs[0], 6, 4, 2, 0, 3)));
    EXPECT_EQ(N(7), N(g_rand.seed));
    EXPECT_TRUE(line_is(0, "M4'S SQUAD IS UNINJURED.", 0x0F));
    EXPECT_EQ(N(0), N(rec_get(0, 4).foe_bits));

    ASSERT_TRUE(scene("fg3b"));
    squad(0, 4, 3);
    figs[0].alive = 1;
    ASSERT_TRUE(hp_put(0, 4, 1));
    CHARACTER c = rec_get(0, 4);
    const Q q[1] = {save_q(&c, 4, 2, 3, false)};
    uint16_t s = seed_q(q, 1);
    brand_srand(&g_rand, s);
    (void)figure_spell_damage(&figs[0], 6, 4, 2, 0, 3);
    EXPECT_EQ(N(0), N(figs[0].alive));
    EXPECT_EQ(N(-5), N(rec_get(0, 4).hp));
    EXPECT_EQ(N(10), N(rec_get(0, 5).hp));
    EXPECT_EQ(N(0), N(rec_get(0, 5).foe_bits));
    EXPECT_EQ(N(10), N(rec_get(0, 6).hp));
    EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
}

// FG-4: magic resistance: one member of MR 50 at the draws 49 (resisted: no write, "M4 IS
// UNEFFECTED.") and 50 (the save, hit); a squad of 3 whose M0 has MR 50, resisting twice: i reaches
// 3 on M0 (hit at the third try), records 5 and 6 untouched, four draws; MR 255 on each: always
// resisted, 3 draws, nothing written.
UTEST(figures, FG_4_resistance)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("fg4"));
        squad(0, 4, 1);
        msg_reset();
        CHARACTER c = rec_of(0, 4);
        c.magic_resistance = 50;
        ASSERT_TRUE(rec_put(0, 4, &c));
        const Q q[2] = {{100, 49 + k, 49 + k}, save_q(&c, 4, 2, 3, false)};
        uint16_t s = seed_q(q, 2);
        brand_srand(&g_rand, s);
        (void)figure_spell_damage(&figs[0], 6, 4, 2, 0, 3);
        EXPECT_EQ(N(m_after(s, k == 0 ? 1 : 2)), N(g_rand.seed));
        EXPECT_EQ(N(k == 0 ? 10 : 4), N(rec_get(0, 4).hp));
        EXPECT_EQ(N(k == 0 ? 0 : 0x800), N(rec_get(0, 4).foe_bits));
        if (k == 0) {
            EXPECT_TRUE(line_is(0, "M4 IS UNEFFECTED.", 0x0F));
        }
    }
    ASSERT_TRUE(scene("fg4b"));
    squad(0, 4, 3);
    CHARACTER c = rec_of(0, 4);
    c.magic_resistance = 50;
    ASSERT_TRUE(rec_put(0, 4, &c));
    const Q q[4] = {{100, 0, 49}, {100, 0, 49}, {100, 50, 99}, save_q(&c, 4, 2, 3, false)};
    uint16_t s = seed_q(q, 4);
    brand_srand(&g_rand, s);
    (void)figure_spell_damage(&figs[0], 6, 4, 2, 0, 3);
    EXPECT_EQ(N(m_after(s, 4)), N(g_rand.seed));
    EXPECT_EQ(N(4), N(rec_get(0, 4).hp));
    EXPECT_EQ(N(10), N(rec_get(0, 5).hp));
    EXPECT_EQ(N(0), N(rec_get(0, 5).foe_bits));
    EXPECT_EQ(N(10), N(rec_get(0, 6).hp));

    ASSERT_TRUE(scene("fg4c"));
    squad(0, 4, 3);
    for (int m = 0; m < 3; m++) {
        CHARACTER r = rec_of(0, 4 + m);
        r.magic_resistance = 255;
        ASSERT_TRUE(rec_put(0, 4 + m, &r));
    }
    brand_srand(&g_rand, 11);
    (void)figure_spell_damage(&figs[0], 6, 4, 2, 0, 3);
    EXPECT_EQ(N(m_after(11, 3)), N(g_rand.seed));
    for (int m = 0; m < 3; m++) {
        EXPECT_EQ(N(10), N(rec_get(0, 4 + m).hp));
        EXPECT_EQ(N(0), N(rec_get(0, 4 + m).foe_bits));
    }
}

// One member's damage: figure 0 (side 0, first 4, 1 member) with record c, figure_spell_damage(fig,
// damage, category, kind, flags, level) with its save draw failed or made (none with flags 2): the
// hp lost.
static int one_damage(CHARACTER c, int16_t damage, int16_t category, int16_t kind, uint16_t flags,
                      int16_t level, bool saved)
{
    if (!scene("fgone")) {
        exit(98);
    }
    squad(0, 4, 1);
    c.hp = 1000;
    if (!rec_put(0, 4, &c)) {
        exit(98);
    }
    uint16_t s = 3;
    if ((flags & 2) == 0) {
        const Q q[1] = {save_q(&c, category, kind, level, saved)};
        s = seed_q(q, 1);
    }
    brand_srand(&g_rand, s);
    (void)figure_spell_damage(&figs[0], damage, category, kind, flags, level);
    if (g_rand.seed != m_after(s, (flags & 2) == 0 ? 1 : 0)) {
        fprintf(stderr, "one_damage: the draws\n");
        return -99999;
    }
    return 1000 - rec_get(0, 4).hp;
}

static CHARACTER with_conds(int a, int b)
{
    CHARACTER c = rec_of(0, 4);
    c.conditions[0].code = (uint8_t)a;
    c.conditions[0].duration = (uint8_t)(a != 0 ? 5 : 0);
    c.conditions[1].code = (uint8_t)b;
    c.conditions[1].duration = (uint8_t)(b != 0 ? 5 : 0);
    return c;
}

// FG-5: flags 2 with every immunity bit and resistance FFFFh, kinds 0, 1, 4, 5, 7: the full 7, no
// save draw (line 572: no immunity without the save).
UTEST(figures, FG_5_no_save)
{
    static const int16_t kinds[5] = {0, 1, 4, 5, 7};
    for (int k = 0; k < 5; k++) {
        CHARACTER c = with_conds(0x2C, 0x2B);
        c.immunity = 0xFFFF;
        c.resistance = 0xFFFF;
        EXPECT_EQ(N(7), N(one_damage(c, 7, 4, kinds[k], 2, 5, false)));
    }
}

// FG-6: the kind rules (the save branch), damage 7 unless named. The rows: (conditions, immunity,
// resistance, kind, saved, damage) and the hp lost.
UTEST(figures, FG_6_kinds)
{
    typedef struct Row {
        int a, b;
        uint16_t imm, res;
        int16_t kind;
        bool saved;
        int16_t damage;
        int want;
    } Row;
    const Row rows[] = {
        {0x2C, 0, 0, 0, 0, false, 7, 3},          {0x1A, 0, 0, 0, 0, true, 7, 0},
        {0x19, 0, 0, 0, 0, false, 7, 14},         {0x2C, 0x19, 0, 0, 0, false, 7, 6},
        {0x19, 0, 0, 0, 0, false, 20000, -25536}, {0, 0, 0x80, 0, 0, true, 7, 0},
        {0, 0, 0x400, 0, 1, true, 7, 0},          {0, 0, 0x1F, 0, 1, false, 7, 7},
        {0, 0, 0x20, 0, 1, false, 7, 3},          {0, 0, 0, 0x200, 1, false, 7, 7},
        {0, 0, 0, 0x100, 1, false, 7, 3},         {0, 0, 0x800, 0, 4, true, 7, 0},
        {0x2B, 0, 0, 0, 5, false, 7, 3},          {0x1A, 0, 0, 0, 5, true, 7, 0},
        {0x19, 0, 0, 0, 5, false, 7, 14},         {0, 0, 0x100, 0, 5, true, 7, 0},
        {0, 0, 0x0F, 0, 5, false, 7, 7},          {0, 0, 0x10, 0, 5, false, 7, 3},
        {0, 0, 0, 0x100, 5, false, 7, 7},         {0, 0, 0, 0x80, 5, false, 7, 3},
        {0, 0, 0x4000, 0, 7, true, 7, 0},         {0x2C, 0x19, 0, 0, 1, false, 7, 7},
        {0x2B, 0x1A, 0, 0, 0, false, 7, 7},       {0x19, 0x2C, 0, 0, 5, false, 7, 14},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        CHARACTER c = with_conds(rows[i].a, rows[i].b);
        c.immunity = rows[i].imm;
        c.resistance = rows[i].res;
        int got = one_damage(c, rows[i].damage, 4, rows[i].kind, 0, 5, rows[i].saved);
        EXPECT_EQ(N(rows[i].want), N(got));
        if (got != rows[i].want) {
            fprintf(stderr, "row %zu\n", i);
        }
    }
    // Kinds 2, 3, 6, 8 and -1 with every bit: the plain damage.
    static const int16_t plain[5] = {2, 3, 6, 8, -1};
    for (int k = 0; k < 5; k++) {
        CHARACTER c = with_conds(0x2C, 0x19);
        c.conditions[2].code = 0x2B;
        c.conditions[3].code = 0x1A;
        c.immunity = 0xFFFF;
        c.resistance = 0xFFFF;
        EXPECT_EQ(N(7), N(one_damage(c, 7, 4, plain[k], 0, 5, false)));
    }
}

// FG-7: the minor globe (20h): spell level 3: 0; 4: the damage (7); -1: 0; with flags 2 at level 3:
// 0.
UTEST(figures, FG_7_globe)
{
    CHARACTER c = with_conds(0x20, 0);
    EXPECT_EQ(N(0), N(one_damage(c, 7, 4, 2, 0, 3, true)));
    EXPECT_EQ(N(7), N(one_damage(c, 7, 4, 2, 0, 4, false)));
    EXPECT_EQ(N(0), N(one_damage(c, 7, 4, 2, 0, -1, true)));
    EXPECT_EQ(N(0), N(one_damage(c, 7, 4, 2, 2, 3, false)));
}

// FG-8: the bookkeeping on unsaved members: hp 1 with 1: killed (alive and able - 1, unconscious +
// 1, the report's killed line); hp 2 with 1: injured; side 1 level 3 with enemy_levels 10: 7; side
// 0 with crew_levels: 7; xp_value FFFFh then 1 across two kills: 10000h (32-bit); able 0 before a
// kill: 255; hp to -9: unconscious + 1, to -10: not; damage -7 saved: -3 (C's division), hp + 3.
UTEST(figures, FG_8_bookkeeping)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("fg8"));
        squad(0, 4, 1);
        msg_reset();
        ASSERT_TRUE(hp_put(0, 4, (int16_t)(1 + k)));
        CHARACTER c = rec_get(0, 4);
        const Q q[1] = {save_q(&c, 4, 2, 3, false)};
        brand_srand(&g_rand, seed_q(q, 1));
        (void)figure_spell_damage(&figs[0], 1, 4, 2, 0, 3);
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(figs[0].alive));
        EXPECT_EQ(N(k == 0 ? 0 : 1), N(figs[0].able));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(figs[0].unconscious));
        EXPECT_TRUE(k == 0 ? line_is(0, " M4 IS KILLED.", 0xE0)
                           : line_is(0, " M4 IS INJURED FOR 1.", 0x0E));
    }
    for (int side = 0; side < 2; side++) {
        ASSERT_TRUE(scene("fg8l"));
        squad((uint8_t)side, 4, 2);
        figs[0].able = 0;
        for (int m = 0; m < 2; m++) {
            CHARACTER c = rec_of(side, 4 + m);
            c.level = 3;
            c.hp = (int16_t)(m == 0 ? 1 : 4);
            c.xp_value = m == 0 ? 0xFFFF : 1;
            ASSERT_TRUE(rec_put(side, 4 + m, &c));
        }
        CHARACTER c0 = rec_get(side, 4);
        CHARACTER c1 = rec_get(side, 5);
        const Q q[2] = {save_q(&c0, 4, 2, 3, false), save_q(&c1, 4, 2, 3, false)};
        brand_srand(&g_rand, seed_q(q, 2));
        // 10 damage: M4 to -9 (unconscious + 1), M5 from 4 to -6.
        EXPECT_EQ(N(0x10000), N(figure_spell_damage(&figs[0], 10, 4, 2, 0, 3)));
        EXPECT_EQ(N(4), N(side == 0 ? g_otc.crew_levels : g_otc.enemy_levels));
        EXPECT_EQ(N(10), N(side == 0 ? g_otc.enemy_levels : g_otc.crew_levels));
        EXPECT_EQ(N(0), N(figs[0].alive));
        EXPECT_EQ(N(254), N(figs[0].able));
        EXPECT_EQ(N(2), N(figs[0].unconscious));
    }
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("fg8u"));
        squad(1, 4, 1);
        ASSERT_TRUE(hp_put(1, 4, 1));
        CHARACTER c = rec_get(1, 4);
        const Q q[1] = {save_q(&c, 4, 2, 3, false)};
        brand_srand(&g_rand, seed_q(q, 1));
        (void)figure_spell_damage(&figs[0], (int16_t)(10 + k), 4, 2, 0, 3);
        EXPECT_EQ(N(-9 - k), N(rec_get(1, 4).hp));
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(figs[0].unconscious));
        EXPECT_EQ(N(9), N(g_otc.enemy_levels));
    }
    CHARACTER c = rec_of(0, 4);
    EXPECT_EQ(N(-3), N(one_damage(c, -7, 4, 2, 0, 3, true)));
}

// FG-9: records past 64 KB: a BOARD.CRW of 130 records, first 125, 2 members: record 126 at
// 101E8h written (hp 4); a BOARD.CRW of 126: the short read of record 126 gives zeros (hp 0:
// skipped; its write past the 'c' object's length takes nothing), record 125 hit.
UTEST(figures, FG_9_far_records)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("fg9"));
        file_close(g_otc.board_file);
        ASSERT_TRUE(crew_file_make("BOARD.CRW", 'M', k == 0 ? 130 : 126));
        g_otc.board_file = file_open("board.crw", "c");
        ASSERT_TRUE(g_otc.board_file != NULL);
        squad(0, 125, 2);
        CHARACTER c = rec_get(0, 125);
        const Q q[2] = {save_q(&c, 4, 2, 3, false), save_q(&c, 4, 2, 3, false)};
        uint16_t s = seed_q(q, 2);
        brand_srand(&g_rand, s);
        (void)figure_spell_damage(&figs[0], 6, 4, 2, 0, 3);
        EXPECT_EQ(N(4), N(rec_get(0, 125).hp));
        if (k == 0) {
            CHARACTER r = rec_get(0, 126);
            EXPECT_EQ(N(4), N(r.hp));
            EXPECT_STREQ("M126", r.name);
        } else {
            // The 'c' object takes no write past its length: record 126 stays absent.
            EXPECT_EQ(N(126 * REC), N(files_open_length(g_otc.board_file)));
            EXPECT_TRUE(file_seek(g_otc.board_file, 126 * REC, 0) != 0);
        }
        EXPECT_EQ(N(m_after(s, k == 0 ? 2 : 1)), N(g_rand.seed));
        EXPECT_EQ(N(0x101E8), N(126 * REC));
    }
}

// One healing or hurting of member 0 (side, first 0, 1 member) at hp (hp_max mx) with MR mr, by
// amount; the draws' seed s.
static void adjust_one(int side, int16_t hp, int16_t mx, uint8_t mr, int16_t amount, uint16_t s)
{
    if (!scene("fgadj")) {
        exit(98);
    }
    squad((uint8_t)side, 0, 1);
    msg_reset();
    CHARACTER c = rec_of(side, 0);
    c.hp = hp;
    c.hp_max = mx;
    c.magic_resistance = mr;
    if (!rec_put(side, 0, &c)) {
        exit(98);
    }
    if (hp < 1) {
        figs[0].alive = 0;
        figs[0].able = 0;
        figs[0].unconscious = 1;
    }
    brand_srand(&g_rand, s);
    figure_hp_adjust(&figs[0], amount, 0);
}

// FG-10: figure_hp_adjust(fig, 5, 0): hp 3: 8, "M0 IS HEALED FOR 5." (0Fh); 4 of 6: 6 (capped);
// 0: 5, then "M0 IS REVIVED.", alive and able + 1, unconscious - 1; -8: -3, healed, not revived;
// -9: skipped (no line) but written; -3: 2, revived; -5: 0, not revived. A squad of 3 with alive
// 0 at hp 1: all three healed (no alive test).
UTEST(figures, FG_10_heal)
{
    typedef struct Row {
        int16_t hp, mx, want;
        bool line, revived;
    } Row;
    const Row rows[] = {{3, 10, 8, true, false},    {4, 6, 6, true, false},
                        {0, 10, 5, true, true},     {-8, 10, -3, true, false},
                        {-9, 10, -9, false, false}, {-3, 10, 2, true, true},
                        {-5, 10, 0, true, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        adjust_one(0, rows[i].hp, rows[i].mx, 0, 5, 9);
        EXPECT_EQ(N(rows[i].want), N(rec_get(0, 0).hp));
        EXPECT_EQ(N(9), N(g_rand.seed));
        EXPECT_EQ(N((rows[i].line ? 1 : 0) + (rows[i].revived ? 1 : 0)), N(g_otc.msg_line));
        if (rows[i].line) {
            EXPECT_TRUE(line_is(0, "M0 IS HEALED FOR 5.", 0x0F));
        }
        if (rows[i].revived) {
            EXPECT_TRUE(line_is(1, "M0 IS REVIVED.", 0x0F));
        }
        bool down = rows[i].hp < 1;
        EXPECT_EQ(N(down && !rows[i].revived ? 0 : 1), N(figs[0].alive));
        EXPECT_EQ(N(down && !rows[i].revived ? 1 : 0), N(figs[0].unconscious));
    }
    ASSERT_TRUE(scene("fg10s"));
    squad(0, 0, 3);
    figs[0].alive = 0;
    for (int m = 0; m < 3; m++) {
        ASSERT_TRUE(hp_put(0, m, 1));
    }
    figure_hp_adjust(&figs[0], 5, 0);
    for (int m = 0; m < 3; m++) {
        EXPECT_EQ(N(6), N(rec_get(0, m).hp));
    }
}

// FG-11: figure_hp_adjust(fig, -4, 0): hp 5 on side 1 and side 0: "THE E0 IS DAMAGED FOR 4." /
// "M0 IS DAMAGED FOR 4.", hp 1; 3: the death sound (one draw), hp 0, the level off the side's sum,
// alive and able - 1, unconscious + 1, "THE E0 IS KILLED." / "M0 IS KILLED."; 4: hp 0, "DAMAGED
// FOR 4", still alive (line 574); 0: nothing, written. MR 50 at the draw 49: "THE M0 IS
// UNAFFECTED." and the next turn (one member: none), hp kept; at 50: damaged. Amount 0: "THE E0 IS
// DAMAGED FOR 0.".
UTEST(figures, FG_11_hurt)
{
    for (int side = 0; side < 2; side++) {
        const char *the = side == 1 ? "THE " : "";
        const char *who = side == 1 ? "E0" : "M0";
        char want[64];
        adjust_one(side, 5, 10, 0, -4, 9);
        EXPECT_EQ(N(1), N(rec_get(side, 0).hp));
        snprintf(want, sizeof want, "%s%s IS DAMAGED FOR 4.", the, who);
        EXPECT_TRUE(line_is(0, want, 0x0F));
        EXPECT_EQ(N(9), N(g_rand.seed));

        adjust_one(side, 3, 10, 0, -4, 9);
        EXPECT_EQ(N(0), N(rec_get(side, 0).hp));
        EXPECT_EQ(N(m_after(9, 1)), N(g_rand.seed));
        EXPECT_EQ(N(0), N(figs[0].alive));
        EXPECT_EQ(N(0), N(figs[0].able));
        EXPECT_EQ(N(1), N(figs[0].unconscious));
        EXPECT_EQ(N(9), N(side == 0 ? g_otc.crew_levels : g_otc.enemy_levels));
        snprintf(want, sizeof want, "%s%s IS KILLED.", the, who);
        EXPECT_TRUE(line_is(0, want, 0x0F));

        adjust_one(side, 4, 10, 0, -4, 9);
        EXPECT_EQ(N(0), N(rec_get(side, 0).hp));
        EXPECT_EQ(N(1), N(figs[0].alive));
        snprintf(want, sizeof want, "%s%s IS DAMAGED FOR 4.", the, who);
        EXPECT_TRUE(line_is(0, want, 0x0F));

        adjust_one(side, 0, 10, 0, -4, 9);
        EXPECT_EQ(N(0), N(rec_get(side, 0).hp));
        EXPECT_EQ(N(0), N(g_otc.msg_line));
    }
    for (int k = 0; k < 2; k++) {
        const Q q[1] = {{100, 49 + k, 49 + k}};
        uint16_t s = seed_q(q, 1);
        adjust_one(0, 9, 10, 50, -4, s);
        EXPECT_EQ(N(k == 0 ? 9 : 5), N(rec_get(0, 0).hp));
        EXPECT_TRUE(k == 0 ? line_is(0, "THE M0 IS UNAFFECTED.", 0x0F)
                           : line_is(0, "M0 IS DAMAGED FOR 4.", 0x0F));
        EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
    }
    adjust_one(1, 9, 10, 0, 0, 9);
    EXPECT_EQ(N(9), N(rec_get(1, 0).hp));
    EXPECT_TRUE(line_is(0, "THE E0 IS DAMAGED FOR 0.", 0x0F));
}

// FG-12: figure_condition_add(&g_otc, fig, 22h, 300) on a side-1 squad of 3 (M1 at hp -10, M2
// already holding 22h for 9): each gets 22h for 44 (the byte), M2 not renewed; the other records
// untouched; figure_condition_remove(..., 22h): all cleared, the last member's record asserted.
UTEST(figures, FG_12_conditions)
{
    ASSERT_TRUE(scene("fg12"));
    squad(1, 4, 3);
    ASSERT_TRUE(hp_put(1, 5, -10));
    CHARACTER c = rec_of(1, 6);
    c.conditions[0].code = 0x22;
    c.conditions[0].duration = 9;
    ASSERT_TRUE(rec_put(1, 6, &c));
    uint32_t seed = g_rand.seed;
    figure_condition_add(&g_otc, &figs[0], 0x22, 300);
    static const int dur[3] = {44, 44, 9};
    for (int m = 0; m < 3; m++) {
        CHARACTER r = rec_get(1, 4 + m);
        EXPECT_TRUE(has_cond(&r, 0x22));
        int d = -1;
        for (int i = 0; i < 10; i++) {
            if (r.conditions[i].code == 0x22) {
                d = r.conditions[i].duration;
            }
        }
        EXPECT_EQ(N(dur[m]), N(d));
    }
    EXPECT_EQ(N(-10), N(rec_get(1, 5).hp));
    CHARACTER r7 = rec_get(1, 7);
    EXPECT_FALSE(has_cond(&r7, 0x22));
    CHARACTER r4 = rec_get(0, 4);
    EXPECT_FALSE(has_cond(&r4, 0x22));
    figure_condition_remove(&g_otc, &figs[0], 0x22);
    for (int m = 0; m < 3; m++) {
        CHARACTER r = rec_get(1, 4 + m);
        EXPECT_FALSE(has_cond(&r, 0x22));
    }
    CHARACTER last = rec_get(1, 6);
    EXPECT_STREQ("E6", last.name);
    EXPECT_EQ(N(seed), N(g_rand.seed));
}

// FG-13: char_alignment_name: 9, 0Ah, 0Ch, 11h, 12h, 14h, 21h, 22h, 24h: the nine names, buf
// returned; 8, 0Bh, 25h, 0, 255: buf unchanged.
UTEST(figures, FG_13_alignment)
{
    static const uint8_t codes[9] = {9, 0x0A, 0x0C, 0x11, 0x12, 0x14, 0x21, 0x22, 0x24};
    static const char *const names[9] = {"LAWFUL GOOD",    "NEUTRAL GOOD", "CHAOTIC GOOD",
                                         "LAWFUL NEUTRAL", "TRUE NEUTRAL", "CHAOTIC NEUTRAL",
                                         "LAWFUL EVIL",    "NEUTRAL EVIL", "CHAOTIC EVIL"};
    CHARACTER c;
    memset(&c, 0, sizeof c);
    char buf[32];
    for (int k = 0; k < 9; k++) {
        memset(buf, 'x', sizeof buf);
        c.alignment = codes[k];
        EXPECT_TRUE(char_alignment_name(&c, buf) == buf);
        EXPECT_STREQ(names[k], buf);
    }
    static const uint8_t other[5] = {8, 0x0B, 0x25, 0, 255};
    for (int k = 0; k < 5; k++) {
        snprintf(buf, sizeof buf, "kept");
        c.alignment = other[k];
        EXPECT_TRUE(char_alignment_name(&c, buf) == buf);
        EXPECT_STREQ("kept", buf);
    }
}

// ======================================================================= OVL19: PJ-1-PJ-7

static uint8_t pj_sound; // PREFS.sound for proj_run

// One projectile from (x1, y1) to (x2, y2) of kind on a fresh scene, seed s: the ticks of
// target_mode 1, its first record in *first; 1 returned, nothing left allocated, the view and
// target_mode restored, no stub called (else -1).
static int proj_run(const char *leaf, int x1, int y1, int x2, int y2, uint16_t kind, uint16_t s,
                    int *first)
{
    if (!scene(leaf)) {
        exit(98);
    }
    g_prefs.sound = pj_sound;
    brand_srand(&g_rand, s);
    size_t live = mem_test_live();
    int16_t vc = g_otc.view_cell;
    int16_t r = projectile_anim_play((int16_t)x1, (int16_t)y1, (int16_t)x2, (int16_t)y2, kind);
    int count = 0;
    *first = mode_run(&count);
    bool ok = r == 1 && mem_test_live() == live && g_otc.view_cell == vc &&
              g_otc.target_mode == 0 && *first >= 0;
    if (!ok) {
        fprintf(stderr, "proj_run %s: r %d live %d view %d mode %d\n", leaf, r,
                (int)(mem_test_live() == live), (int)(g_otc.view_cell == vc), g_otc.target_mode);
        return -1;
    }
    return count;
}

// The flight's ticks: the major axis in pixels / 8.
static int flight_of(int x1, int y1, int x2, int y2)
{
    int dx = abs(x2 - x1) * PIX;
    int dy = abs(y2 - y1) * PIX;
    return (dx > dy ? dx : dy) / 8;
}

// Any record from a to b (inclusive) with a colour of lo-hi in the view.
static bool seen(int a, int b, int lo, int hi)
{
    for (int i = a; i <= b && i < obs_count(); i++) {
        if (hist_of(i, lo, hi) > 0) {
            return true;
        }
    }
    return false;
}

// PJ-1: kind 0 (hit), (8, 10) to (12, 8), sound off and on: the flight of 12 ticks with the
// strokes (60h, 5Fh) in the view, the target cell each tick the model's; the arrival's one draw;
// the splash (entry 3) to its last frame, then 40 ticks; run twice alike. [DR-1.0.1 #376] BO-1
// (CP_376 §4): the arrival's hit sound 30 + the quotient of 4 of seed 77's first draw (33) with the
// sound on, in both runs; none off, the draw kept.
UTEST(figures, PJ_1_hit)
{
    int first = 0;
    int flight = flight_of(8, 10, 12, 8);
    ASSERT_EQ(N(12), N(flight));
    ASSERT_TRUE(flight + 2 < OBS_MAX);
    for (int sound = 0; sound < 2; sound++) {
        uint32_t seeds[2];
        int counts[2];
        pj_sound = (uint8_t)sound;
        for (int run = 0; run < 2; run++) {
            int count = proj_run("pj1", 8, 10, 12, 8, 0, 77, &first);
            ASSERT_TRUE(first >= 0 && count > flight);
            counts[run] = count;
            seeds[run] = g_rand.seed;
            // [DR-1.0.1 #376] BO-1
            uint32_t hs = 77;
            char hit[16] = "";
            if (sound != 0) {
                snprintf(hit, sizeof hit, "sound %d", 30 + (int32_t)m_draw(&hs) * 4 / 0x8000);
            }
            EXPECT_STREQ(hit, rec_text());
            EXPECT_EQ(N(anim_ticks(first, flight, 4, 40)), N(count));
            EXPECT_EQ(N(1), N(draws_between(77, g_rand.seed)));
            EXPECT_TRUE(seen(first + 1, first + flight, C_STROKE, C_STROKE));
            EXPECT_TRUE(seen(first + 1, first + flight, C_SHADOW, C_SHADOW));
            EXPECT_TRUE(seen(first + flight + 1, first + count - 1, C_ANIM + 24, C_ANIM + 28));
            EXPECT_FALSE(seen(first, first + flight, C_ANIM, 0xFF));
            // The cells: the model's point after each tick's 8 steps, which the next tick's record
            // shows (the observer runs before the tick's step).
            LModel m;
            lm_init(&m, 8 * PIX, 10 * PIX, 12 * PIX, 8 * PIX);
            int col = orec(first)->vc % LW;
            int row = orec(first)->vc / LW;
            for (int t = 0; t < flight; t++) {
                (void)lm_call(&m, 8);
                if (orec(first + t + 1)->vc == orec(first)->vc) { // the scroll tick: PJ-6
                    EXPECT_EQ(N(cell_of(m.x, col)), N(orec(first + t + 1)->tx));
                    EXPECT_EQ(N(cell_of(m.y, row)), N(orec(first + t + 1)->ty));
                }
            }
            // [DR-1.0.1 #316] Review cycle 1, finding 1: the splash (P5.69, GD-1.0.1 §13, kept):
            // entry 3's 8 x 8 frames at the last stroke's start moved by the shadow's (-5, +6),
            // the arrival's (+5, -8) and less frame 0's half size (4, 4): the start + (-4, -6).
            // The flight ends on the target, so the start is the target's centre, and a splash
            // re-centred there would lie at the start + (-4, -4).
            PTick pt[PT_MAX];
            int n = proj_model(VIEW_Y * LW + VIEW_X, 8, 10, 12, 8, pt);
            ASSERT_EQ(N(flight), N(n));
            const PTick *lp = &pt[n - 1];
            // No clip moves the point: both strokes of the last tick lie inside the view.
            ASSERT_TRUE(in_view(lp->px, lp->py) && in_view(lp->px + lp->dx, lp->py + lp->dy) &&
                        in_view(lp->px - 5, lp->py + 6) &&
                        in_view(lp->px + lp->dx - 5, lp->py + lp->dy + 6));
            ASSERT_EQ(N(lp->vc), N(orec(first + flight)->vc));
            ASSERT_TRUE(in_view(lp->px - 4, lp->py - 6) && in_view(lp->px + 3, lp->py + 1));
            ASSERT_TRUE(first + flight + 2 < first + count);
            for (int i = first + flight + 2; i < first + count; i++) {
                EXPECT_EQ(N(lp->px - 4), N(orec(i)->bx0));
                EXPECT_EQ(N(lp->py - 6), N(orec(i)->by0));
                EXPECT_EQ(N(lp->px + 3), N(orec(i)->bx1));
                EXPECT_EQ(N(lp->py + 1), N(orec(i)->by1));
            }
        }
        EXPECT_EQ(N(seeds[0]), N(seeds[1]));
        EXPECT_EQ(N(counts[0]), N(counts[1]));
    }
    pj_sound = 0;
}

// PJ-2: kind 0Dh (miss) over PJ-1's line: the flight ends on the target's cell (12, 8), not past
// it; then 50 ticks; no draw; nothing drawn from SPELLANM. Over (8, 10) to (8, 10): no flight.
// [DR-1.0.1 #376] BO-3: the sound on, no sound.
UTEST(figures, PJ_2_miss)
{
    int first = 0;
    int flight = flight_of(8, 10, 12, 8);
    pj_sound = 1; // [DR-1.0.1 #376] BO-3
    int count = proj_run("pj2", 8, 10, 12, 8, 0x0D, 77, &first);
    pj_sound = 0;
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] BO-3
    EXPECT_EQ(N(anim_ticks(first, flight, -1, 50)), N(count));
    EXPECT_EQ(N(77), N(g_rand.seed));
    EXPECT_EQ(N(12), N(orec(first + flight)->tx));
    EXPECT_EQ(N(8), N(orec(first + flight)->ty));
    EXPECT_TRUE(seen(first + 1, first + flight, C_STROKE, C_STROKE));
    EXPECT_FALSE(seen(first, first + count - 1, C_ANIM, 0xFF));
    EXPECT_FALSE(seen(first + flight + 2, first + count - 1, C_STROKE, C_STROKE));

    count = proj_run("pj2b", 8, 10, 8, 10, 0x0D, 77, &first);
    EXPECT_EQ(N(anim_ticks(first, 0, -1, 50)), N(count));
    EXPECT_EQ(N(77), N(g_rand.seed));
}

// PJ-3: kinds 1-12 over (8, 10) to (11, 10): the entry (the frame's colour) and frame count; kinds
// 2, 3, 4 and 0Bh end at the arrival; 5-0Ah loop to frame 5, then 40 ticks; 1 and 0Ch to frame 4
// (the burst's entry 2, the splash's entry 3), then 40; 3 and 4 draw nothing and keep frame_count.
// [DR-1.0.1 #376] BO-2: the sound on, kinds 1-0Bh no sound; the hammer (0Ch) its hit sound 30 + the
// quotient of 4 of seed 5's first draw (30).
UTEST(figures, PJ_3_kinds)
{
    int flight = flight_of(8, 10, 11, 10);
    uint32_t hs = 5; // [DR-1.0.1 #376] BO-2
    char hit[16];
    snprintf(hit, sizeof hit, "sound %d", 30 + (int32_t)m_draw(&hs) * 4 / 0x8000);
    for (uint16_t kind = 1; kind <= 12; kind++) {
        int first = 0;
        pj_sound = 1; // [DR-1.0.1 #376] BO-2
        int count = proj_run("pj3", 8, 10, 11, 10, kind, 5, &first);
        pj_sound = 0;
        EXPECT_STREQ(kind == 12 ? hit : "", rec_text()); // [DR-1.0.1 #376] BO-2
        int want = 0;
        int entry = -1;
        int after = -1;
        switch (kind) {
        case 1:
            want = anim_ticks(first, flight, 4, 40);
            entry = 1;
            after = 2;
            break;
        case 2:
            want = flight + 1;
            entry = 0;
            break;
        case 3:
        case 4:
            want = flight + 1;
            break;
        case 5:
        case 10:
            want = anim_ticks(first, flight, 4, 40);
            entry = 0;
            after = 0;
            break;
        case 11:
            want = flight + 1;
            entry = 8;
            break;
        case 12:
            want = anim_ticks(first, flight, 4, 40);
            entry = 9;
            after = 3;
            break;
        default:
            want = anim_ticks(first, flight, 5, 40);
            entry = kind - 2;
            after = entry;
            break;
        }
        EXPECT_EQ(N(want), N(count));
        if (entry >= 0) {
            EXPECT_TRUE(
                seen(first + 1, first + flight, C_ANIM + 8 * entry, C_ANIM + 8 * entry + 7));
        } else {
            EXPECT_FALSE(seen(first, first + count - 1, C_ANIM, 0xFF));
        }
        if (after >= 0) {
            EXPECT_TRUE(seen(first + flight + 1, first + count - 1, C_ANIM + 8 * after,
                             C_ANIM + 8 * after + 7));
        }
        EXPECT_EQ(N(kind == 12 ? 1 : 0), N(draws_between(5, g_rand.seed)));
        if (count != want) {
            fprintf(stderr, "kind %u\n", kind);
        }
        if (kind == 12) {
            // [DR-1.0.1 #316] Review cycle 1, finding 1: the hammer's 8 x 7 frames centred on the
            // point (its last top left the point - (4, 3)); the splash (P5.69, kept) at that top
            // left less entry 3's frame-0 half size (4, 4), with no (+5, -8).
            PTick pt[PT_MAX];
            int n = proj_model(VIEW_Y * LW + VIEW_X, 8, 10, 11, 10, pt);
            ASSERT_EQ(N(flight), N(n));
            int hx = pt[n - 1].px - 4;
            int hy = pt[n - 1].py - 3;
            ASSERT_TRUE(in_view(hx - 4, hy - 4) && in_view(hx + 7, hy + 6));
            EXPECT_EQ(N(hx), N(orec(first + flight)->bx0));
            EXPECT_EQ(N(hy), N(orec(first + flight)->by0));
            EXPECT_EQ(N(hx + 7), N(orec(first + flight)->bx1));
            EXPECT_EQ(N(hy + 6), N(orec(first + flight)->by1));
            ASSERT_TRUE(first + flight + 2 < first + count);
            for (int i = first + flight + 2; i < first + count; i++) {
                EXPECT_EQ(N(hx - 4), N(orec(i)->bx0));
                EXPECT_EQ(N(hy - 4), N(orec(i)->by0));
                EXPECT_EQ(N(hx + 3), N(orec(i)->bx1));
                EXPECT_EQ(N(hy + 3), N(orec(i)->by1));
            }
        }
    }
    // Kinds 3 and 4 leave frame_count as it was.
    for (uint16_t kind = 3; kind <= 4; kind++) {
        ASSERT_TRUE(scene("pj3b"));
        g_otc.spell_anim.frame_count = 3;
        (void)projectile_anim_play(8, 10, 11, 10, kind);
        EXPECT_EQ(N(3), N(g_otc.spell_anim.frame_count));
    }
}

// PJ-9: [DR-1.0.1 #326] the places, over PJ-3's line (8, 10) to (11, 10), its last flight tick in
// the view. Kind 0: the stroke from the point P to P + the line's direction, the shadow the same
// moved by (-5, +6). Kind 1: the burst (entry 2, 16 x 12) centred on P from the arrival: P - (8, 6)
// to P + (7, 5). Kind 5: the frames drawn with the erase off, which stays off after the call.
UTEST(figures, PJ_9_places)
{
    int flight = flight_of(8, 10, 11, 10);
    PTick pt[PT_MAX];
    int n = proj_model(VIEW_Y * LW + VIEW_X, 8, 10, 11, 10, pt);
    ASSERT_EQ(N(flight), N(n));
    const PTick *lp = &pt[n - 1];
    int sx[2] = {lp->px, lp->px + lp->dx};
    int sy[2] = {lp->py, lp->py + lp->dy};
    ASSERT_TRUE(in_view(sx[0], sy[0]) && in_view(sx[1], sy[1]) && in_view(sx[0] - 5, sy[0] + 6) &&
                in_view(sx[1] - 5, sy[1] + 6));
    int first = 0;
    int count = proj_run("pj9", 8, 10, 11, 10, 0, 5, &first);
    ASSERT_TRUE(first >= 0 && count > flight);
    const Obs *o = orec(first + flight);
    ASSERT_EQ(N(lp->vc), N(o->vc));
    for (int k = 0; k < 2; k++) {
        int d = k == 0 ? 0 : 5;
        int e = k == 0 ? 0 : 6;
        EXPECT_EQ(N((sx[0] < sx[1] ? sx[0] : sx[1]) - d), N(o->sbox[k][0]));
        EXPECT_EQ(N((sy[0] < sy[1] ? sy[0] : sy[1]) + e), N(o->sbox[k][1]));
        EXPECT_EQ(N((sx[0] > sx[1] ? sx[0] : sx[1]) - d), N(o->sbox[k][2]));
        EXPECT_EQ(N((sy[0] > sy[1] ? sy[0] : sy[1]) + e), N(o->sbox[k][3]));
    }

    count = proj_run("pj9b", 8, 10, 11, 10, 1, 5, &first);
    ASSERT_TRUE(first >= 0 && first + flight + 2 < first + count);
    ASSERT_TRUE(in_view(lp->px - 8, lp->py - 6) && in_view(lp->px + 7, lp->py + 5));
    for (int i = first + flight + 2; i < first + count; i++) {
        EXPECT_EQ(N(lp->px - 8), N(orec(i)->bx0));
        EXPECT_EQ(N(lp->py - 6), N(orec(i)->by0));
        EXPECT_EQ(N(lp->px + 7), N(orec(i)->bx1));
        EXPECT_EQ(N(lp->py + 5), N(orec(i)->by1));
    }

    ASSERT_TRUE(scene("pj9c"));
    g_drawbuf_erase_enabled = 7;
    (void)projectile_anim_play(8, 10, 11, 10, 5);
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
}

// PJ-4: kinds 0FFFFh and 0Eh: no anim, done at the arrival, no draw, no stroke.
UTEST(figures, PJ_4_ends)
{
    int flight = flight_of(8, 10, 11, 10);
    static const uint16_t kinds[2] = {0xFFFF, 0x0E};
    for (int k = 0; k < 2; k++) {
        int first = 0;
        int count = proj_run("pj4", 8, 10, 11, 10, kinds[k], 5, &first);
        EXPECT_EQ(N(flight + 1), N(count));
        EXPECT_EQ(N(5), N(g_rand.seed));
        EXPECT_FALSE(seen(first, first + count - 1, C_ANIM, 0xFF));
        EXPECT_FALSE(seen(first, first + count - 1, C_STROKE, C_STROKE));
    }
}

// PJ-5: start = end, kind 6: the arrival after the first tick, the frame loop at the start cell.
UTEST(figures, PJ_5_still)
{
    int first = 0;
    int count = proj_run("pj5", 8, 10, 8, 10, 6, 5, &first);
    EXPECT_EQ(N(anim_ticks(first, 1, 5, 40)), N(count));
    for (int i = first; i < first + count; i++) {
        EXPECT_EQ(N(8), N(orec(i)->tx));
        EXPECT_EQ(N(10), N(orec(i)->ty));
    }
}

// PJ-6: the scroll (P5.69; GD-1.0.1 §13 line 509) of a kind-0 flight leaving the view left, then
// right: on the scroll tick view_cell - 3 / + 3 and the centre col + (x - 24 col + 12) / 24 (C's
// truncation) -/+ 3, the point's cell - 2 / + 3; the next tick back on the point's cell; a closed
// door at that centre, off the flight's cells, opened (20h) and left open.
UTEST(figures, PJ_6_scroll)
{
    static const int ends[2][4] = {{9, 6, 1, 10}, {9, 6, 17, 10}};
    for (int d = 0; d < 2; d++) {
        const int *e = ends[d];
        int first = 0;
        int count = proj_run("pj6", e[0], e[1], e[2], e[3], 0, 5, &first);
        ASSERT_TRUE(first >= 0 && count > 0);
        int flight = flight_of(e[0], e[1], e[2], e[3]);
        int vc0 = orec(first)->vc;
        int col = vc0 % LW;
        int row = vc0 / LW;
        LModel m;
        lm_init(&m, e[0] * PIX, e[1] * PIX, e[2] * PIX, e[3] * PIX);
        int at_tick = -1;
        int cx = 0;
        int cy = 0;
        int cells[64][2];
        int nc = 0;
        for (int t = 0; t < flight && t < 64; t++) {
            (void)lm_call(&m, 8);
            cells[nc][0] = cell_of(m.x, col);
            cells[nc][1] = cell_of(m.y, row);
            nc++;
            if (first + t + 1 >= OBS_MAX) {
                break;
            }
            const Obs *o = orec(first + t + 1);
            if (at_tick < 0 && o->vc != vc0) {
                at_tick = t;
                int tx = col + (m.x - PIX * col + PIX / 2) / PIX;
                EXPECT_EQ(N(vc0 + (d == 0 ? -3 : 3)), N(o->vc));
                EXPECT_EQ(N(tx + (d == 0 ? -3 : 3)), N(o->tx));
                EXPECT_EQ(N((m.x + PIX / 2) / PIX + (d == 0 ? -2 : 3)), N(o->tx));
                EXPECT_EQ(N(cell_of(m.y, row)), N(o->ty));
                cx = o->tx;
                cy = o->ty;
            }
        }
        ASSERT_TRUE(at_tick >= 0 && at_tick + 1 < flight);
        LModel m2;
        lm_init(&m2, e[0] * PIX, e[1] * PIX, e[2] * PIX, e[3] * PIX);
        for (int t = 0; t <= at_tick + 1; t++) {
            (void)lm_call(&m2, 8);
        }
        EXPECT_EQ(N((m2.x + PIX / 2) / PIX), N(orec(first + at_tick + 2)->tx));
        for (int i = 0; i < nc; i++) {
            ASSERT_FALSE(cells[i][0] == cx && cells[i][1] == cy);
        }
        // The door at the centre: closed before, open after.
        if (!scene("pj6d")) {
            exit(98);
        }
        at(cx, cy)->flags = 0x06;
        brand_srand(&g_rand, 5);
        (void)projectile_anim_play((int16_t)e[0], (int16_t)e[1], (int16_t)e[2], (int16_t)e[3], 0);
        EXPECT_EQ(N(0x26), N(at(cx, cy)->flags));
    }
}

// [DR-1.0.1 #316] Review cycle 1, finding 2: PJ-6's boundaries, every scroll way. Four kind-0
// flights whose minor axis moves one pixel a tick (8 cells to 1: one diagonal step in 8), from a
// view kept by combat_view_center: left from (10, 6) to (8, 22) in the view (9, 3), px 44 down to
// 8 (no scroll), then 7 (view_cell - 3); right from (15, 6) to (17, 22) in (10, 3), px 175, then
// 176 (+ 3); up from (6, 10) to (22, 8) in (3, 9), py 7, then 6 (- 3w); down from (6, 10) to (22,
// 12) in (3, 6), py 150, then 151 (+ 3w); the major axis scrolls on the way. Every flight tick's
// cell and view_cell the flight model's (the record after it), the boundary pair in it.
UTEST(figures, PJ_6_scroll_bounds)
{
    static const struct {
        int x1, y1, x2, y2, vx, vy;
        bool on_x;
        int a, b;
    } rows[4] = {{10, 6, 8, 22, 9, 3, true, 8, 7},
                 {15, 6, 17, 22, 10, 3, true, 175, 176},
                 {6, 10, 22, 8, 3, 9, false, 7, 6},
                 {6, 10, 22, 12, 3, 6, false, 150, 151}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("pj6b"));
        int vc = rows[k].vx + rows[k].vy * LW;
        g_otc.view_cell = (int16_t)vc;
        PTick pt[PT_MAX];
        int n = proj_model(vc, rows[k].x1, rows[k].y1, rows[k].x2, rows[k].y2, pt);
        ASSERT_EQ(N(vc), N(vc_center(vc, rows[k].x1, rows[k].y1)));
        ASSERT_EQ(N(48), N(n));
        int pair = -1;
        for (int t = 0; t + 1 < n; t++) {
            int p = rows[k].on_x ? pt[t].px : pt[t].py;
            int q = rows[k].on_x ? pt[t + 1].px : pt[t + 1].py;
            if (p == rows[k].a && q == rows[k].b) {
                pair = t;
            }
        }
        ASSERT_TRUE(pair > 0);
        int step = rows[k].on_x ? 3 : 3 * LW;
        int way = rows[k].b < rows[k].a ? -1 : 1;
        // The model's view: no scroll on this axis at the pair's first tick, one at its second.
        ASSERT_EQ(N(pt[pair + 1].vc - pt[pair].vc), N(way * step));
        brand_srand(&g_rand, 5);
        (void)projectile_anim_play((int16_t)rows[k].x1, (int16_t)rows[k].y1, (int16_t)rows[k].x2,
                                   (int16_t)rows[k].y2, 0);
        int count = 0;
        int first = mode_run(&count);
        ASSERT_TRUE(first >= 0 && count > n);
        for (int t = 0; t < n; t++) {
            const Obs *o = orec(first + t + 1);
            bool ok = o->tx == pt[t].tx && o->ty == pt[t].ty && o->vc == pt[t].vc;
            EXPECT_TRUE(ok);
            if (!ok) {
                fprintf(stderr, "flight %d tick %d: (%d, %d) view %d, the model (%d, %d) %d\n", k,
                        t, o->tx, o->ty, o->vc, pt[t].tx, pt[t].ty, pt[t].vc);
                break;
            }
        }
    }
}

// PJ-7: RL-6 (AD-11): kind 6's 40-tick pause set at g_timer_ticks 65495 (end 65535: the full
// wait) and 65496 (end 0: done at the next tick); kind 0Dh's 50 at 65485 / 65486. pause_until is
// left at the end. From the pause's tick the observer pins the timer to one tick a record (virtual
// time passes a frame's ticks a pass, which could step over 65535 and wait a whole wrap: RL-6).
// [DR-1.0.1 #320] Such a step now ends at the wrap (GD-1.0.1 PD-15, AD-22: PJ-8).
UTEST(figures, PJ_7_wrap)
{
    static const struct {
        uint16_t kind, at;
        int len;
    } rows[4] = {{6, 65495, 40}, {6, 65496, 40}, {0x0D, 65485, 50}, {0x0D, 65486, 50}};
    for (int k = 0; k < 4; k++) {
        int first = 0;
        int count = proj_run("pj7", 8, 10, 11, 10, rows[k].kind, 5, &first);
        ASSERT_TRUE(count > 0);
        // The iteration that sets the pause: its record (after the handler) is the one before the
        // first record showing pause_until = that iteration's timer + len.
        int set_at = -1;
        for (int i = first; i + 1 < first + count && set_at < 0; i++) {
            if (orec(i + 1)->pause == (uint16_t)(orec(i)->timer + rows[k].len) &&
                orec(i)->pause != orec(i + 1)->pause) {
                set_at = i;
            }
        }
        ASSERT_TRUE(set_at > first);
        if (!scene("pj7b")) {
            exit(98);
        }
        jump_at = set_at;
        jump_to = rows[k].at;
        brand_srand(&g_rand, 5);
        (void)projectile_anim_play(8, 10, 11, 10, rows[k].kind);
        int count2 = 0;
        int first2 = mode_run(&count2);
        uint16_t end = (uint16_t)(rows[k].at + rows[k].len);
        EXPECT_EQ(N(end), N(g_otc.pause_until));
        EXPECT_EQ(N(end == 0 ? 1 : rows[k].len), N(first2 + count2 - 1 - set_at));
    }
}

// PJ-8: [DR-1.0.1 #320] GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22), the projectile, §10's cases on PJ-7's
// flight, for kind 0Dh (n 50) and kind 6 (n 40), PJ-7's first run finding the record that sets the
// pause (CP_320 §4, D-16). (a) The pause stored at 65534 - n (end 65534, which did not wrap), the
// timer then one a record to 65533, then 0 (jump2): the test at 65533 does not end the call, the
// one at 0 does (the counter below the start); pause_until 65534 is left. (b) Stored at 65535 (end
// n - 1, which wrapped), the next record at 1 (jump2), then one a record: the tests at 1 to n - 2
// do not end it, the one at n - 1 does (the original's test alone); pause_until n - 1 is left. The
// records are counted as PJ-7 counts them: the ending record's index less the store's.
UTEST(figures, PJ_8_pause_wrap)
{
    static const struct {
        uint16_t kind;
        int len;
    } kinds[2] = {{0x0D, 50}, {6, 40}};
    for (int k = 0; k < 2; k++) {
        int first = 0;
        int count = proj_run("pj8", 8, 10, 11, 10, kinds[k].kind, 5, &first);
        ASSERT_TRUE(count > 0);
        int n = kinds[k].len;
        int set_at = -1;
        for (int i = first; i + 1 < first + count && set_at < 0; i++) {
            if (orec(i + 1)->pause == (uint16_t)(orec(i)->timer + n) &&
                orec(i)->pause != orec(i + 1)->pause) {
                set_at = i;
            }
        }
        ASSERT_TRUE(set_at > first);
        for (int c = 0; c < 2; c++) {
            if (!scene("pj8b")) {
                exit(98);
            }
            jump_at = set_at;
            jump_to = (uint16_t)(c == 0 ? 65534 - n : 65535);
            jump2_at = c == 0 ? set_at + n : set_at + 1;
            jump2_to = (uint16_t)(c == 0 ? 0 : 1);
            brand_srand(&g_rand, 5);
            (void)projectile_anim_play(8, 10, 11, 10, kinds[k].kind);
            int count2 = 0;
            int first2 = mode_run(&count2);
            ASSERT_TRUE(first2 >= 0);
            int last = first2 + count2 - 1;
            EXPECT_EQ(N(c == 0 ? 65534 : n - 1), N(g_otc.pause_until));
            EXPECT_EQ(N(c == 0 ? n : n - 1), N(last - set_at));
            EXPECT_EQ(N(c == 0 ? 0 : n - 1), N(orec(last)->timer));
            EXPECT_EQ(N(c == 0 ? 65533 : n - 2), N(orec(last - 1)->timer));
        }
    }
}

// ======================================================================= lightning: LB-1-LB-8

// LB-1: lightning_segment_draw((3, 4), (6, 4), the view (2, 2)): the model's strokes, 3 draws each,
// the first from (36, 60) in 94h + rand(12); (3, 4) to (3, 4): no stroke, no draw.
UTEST(figures, LB_1_segment)
{
    ASSERT_TRUE(scene("lb1"));
    brand_srand(&g_rand, 21);
    uint32_t s = 21;
    int ax = 36;
    int ay = 60;
    int ex = 4 * PIX + 12;
    int ey = 60;
    int strokes = 0;
    int first_color = -1;
    while (abs(ex - ax) > 8 || abs(ey - ay) > 8) {
        int nx = ax < ex ? ax + m_draw(&s) * 8 / 0x8000 : ax - m_draw(&s) * 8 / 0x8000;
        int ny = ay < ey ? ay + m_draw(&s) * 8 / 0x8000 : ay - m_draw(&s) * 8 / 0x8000;
        int color = 0x94 + m_draw(&s) * 12 / 0x8000;
        if (first_color < 0) {
            first_color = color;
        }
        ax = nx;
        ay = ny;
        strokes++;
    }
    lightning_segment_draw(3, 4, 6, 4, VIEW_Y * LW + VIEW_X);
    EXPECT_TRUE(strokes > 0);
    EXPECT_EQ(N(s), N(g_rand.seed));
    EXPECT_EQ(N(first_color), N(tgt->bits[60 * SW + 36]));
    EXPECT_TRUE(view_count(0x94, 0x9F) > 0);

    ASSERT_TRUE(scene("lb1b"));
    brand_srand(&g_rand, 21);
    lightning_segment_draw(3, 4, 3, 4, VIEW_Y * LW + VIEW_X);
    EXPECT_EQ(N(21), N(g_rand.seed));
    EXPECT_EQ(N(0), N(view_count(1, 0xFF)));
}

// One bounce: a line (x1, y1) to (x2, y2) at speed 1, its dir_x forced to fdx (99: kept), the wall
// (10, 10) with its side cell opaque or open, from (5, 6): the dir the rule leaves (want_dx,
// want_dy), the new line from (132, 156) to + 32 dir, initialised (the model's dir).
static bool bounce_is(int x1, int y1, int x2, int y2, int fdx, bool side_opaque, int want_dx,
                      int want_dy)
{
    if (!scene("lb2")) {
        exit(98);
    }
    LINE_STEP l;
    memset(&l, 0, sizeof l);
    l.x1 = (int16_t)x1;
    l.y1 = (int16_t)y1;
    l.x2 = (int16_t)x2;
    l.y2 = (int16_t)y2;
    l.speed = 1;
    line_step_init(&l);
    if (fdx != 99) {
        l.dir_x = (int16_t)fdx;
    }
    int side = l.dir_x < 1 ? 11 : 9;
    at(side, 10)->flags = (uint8_t)(side_opaque ? 0x05 : 0x04);
    lightning_bounce(&l, 10, 10, 5, 6);
    LModel m;
    lm_init(&m, 132, 156, 132 + 32 * want_dx, 156 + 32 * want_dy);
    int dx = 0;
    int dy = 0;
    lm_dir(&m, &dx, &dy);
    bool ok = l.x1 == 132 && l.y1 == 156 && l.x2 == 132 + 32 * want_dx &&
              l.y2 == 156 + 32 * want_dy && l.x == 132 && l.y == 156 && l.dir_x == dx &&
              l.dir_y == dy;
    if (!ok) {
        fprintf(stderr, "bounce: (%d, %d) to (%d, %d) dir (%d, %d)\n", l.x1, l.y1, l.x2, l.y2,
                l.dir_x, l.dir_y);
    }
    return ok;
}

// LB-2: horizontal: dir_x negated; vertical: dir_y negated; a diagonal (dir (8, 4)) with dir_x 0,
// 1, -1 (forced), its side cell (11, 10), (9, 10), (11, 10) opaque: dir_y negated, open: dir_x.
UTEST(figures, LB_2_bounce)
{
    EXPECT_TRUE(bounce_is(0, 0, 100, 0, 99, false, -8, 0));
    EXPECT_TRUE(bounce_is(0, 0, 0, 100, 99, false, 0, -8));
    static const int forced[3] = {0, 1, -1};
    for (int k = 0; k < 3; k++) {
        EXPECT_TRUE(bounce_is(0, 0, 100, 50, forced[k], true, forced[k], -4));
        EXPECT_TRUE(bounce_is(0, 0, 100, 50, forced[k], false, -forced[k], 4));
    }
}

// A one-member figure i at (x, y) on level, side, record first: hp, xp, class, level 3.
static void bolt_fig(int i, uint8_t side, int first, int x, int y, int level, int16_t hp,
                     uint32_t xp, uint8_t cls)
{
    fig_at(i, side, first, 1, x, y);
    figs[i].pos.level = (uint8_t)level;
    CHARACTER c = rec_of(side, first);
    c.hp = hp;
    c.xp_value = xp;
    c.class_bits = cls;
    c.level = 3;
    if (!rec_put(side, first, &c)) {
        exit(98);
    }
}

// LB-3: caster (5, 10), target (8, 10), damage 8 over an open row: the list (8, 10)-(16, 10); the
// figures there (both sides, hp 1) killed, their xp summed in 32 bits (70000 + 70000 + 5); (6, 10)
// (line 576), (10, 10) on level 2 and (17, 10) (a tenth cell) untouched; the view and target_mode
// restored after (the strokes' loop polls the counter only: no tick handler runs in it).
UTEST(figures, LB_3_bolt)
{
    ASSERT_TRUE(scene("lb3"));
    bolt_fig(0, 0, 0, 8, 10, 1, 1, 70000, 4);
    bolt_fig(1, 1, 0, 12, 10, 1, 1, 70000, 4);
    bolt_fig(2, 0, 1, 16, 10, 1, 1, 5, 4);
    bolt_fig(3, 1, 1, 6, 10, 1, 1, 9, 4);
    bolt_fig(4, 0, 2, 10, 10, 2, 1, 9, 4);
    bolt_fig(5, 1, 2, 17, 10, 1, 1, 9, 4);
    int16_t vc = g_otc.view_cell;
    brand_srand(&g_rand, 3);
    EXPECT_EQ(N(140005), N(lightning_bolt(5, 10, 8, 10, 8)));
    EXPECT_EQ(N(0), N(figs[0].alive));
    EXPECT_EQ(N(0), N(figs[1].alive));
    EXPECT_EQ(N(0), N(figs[2].alive));
    EXPECT_EQ(N(1), N(figs[3].alive));
    EXPECT_EQ(N(1), N(figs[4].alive));
    EXPECT_EQ(N(1), N(figs[5].alive));
    EXPECT_EQ(N(1), N(rec_get(1, 1).hp));
    EXPECT_EQ(N(1), N(rec_get(0, 2).hp));
    EXPECT_EQ(N(1), N(rec_get(1, 2).hp));
    EXPECT_EQ(N(vc), N(g_otc.view_cell));
    EXPECT_EQ(N(0), N(g_otc.target_mode));
}

// LB-4: a wall at (11, 10) across the row: the bolt from (8, 10) bounces back over the caster's
// figure (6, 10): the list 8, 9, 10, 10 (merged: the first zeroed), 9, 8, 7, 6, 5; every save made
// (save_bonus 255: 4 each): (9, 10) hit twice (8), (10, 10) once (4), the caster's (6, 10) once.
// Stairs (0Dh: opaque with 8) at (12, 10) on an open row: listed, its figure hit, no bounce: (14,
// 10) hit. The strokes skipped (LB-6's start).
UTEST(figures, LB_4_bounce_path)
{
    ASSERT_TRUE(scene("lb4"));
    at(11, 10)->flags = 0x05;
    bolt_fig(0, 0, 0, 6, 10, 1, 1000, 0, 4);
    bolt_fig(1, 1, 0, 9, 10, 1, 1000, 0, 4);
    bolt_fig(2, 0, 1, 10, 10, 1, 1000, 0, 4);
    for (int k = 0; k < 3; k++) {
        int side = k == 1 ? 1 : 0;
        int first = k == 2 ? 1 : 0;
        CHARACTER c = rec_get(side, first);
        memset(c.save_bonus, 255, sizeof c.save_bonus);
        ASSERT_TRUE(rec_put(side, first, &c));
    }
    g_timer_ticks = 65386;
    (void)lightning_bolt(6, 10, 8, 10, 8);
    EXPECT_EQ(N(996), N(rec_get(0, 0).hp));
    EXPECT_EQ(N(992), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(996), N(rec_get(0, 1).hp));

    ASSERT_TRUE(scene("lb4s"));
    at(12, 10)->flags = 0x0D;
    bolt_fig(0, 1, 0, 12, 10, 1, 1000, 0, 4);
    bolt_fig(1, 1, 1, 14, 10, 1, 1000, 0, 4);
    g_timer_ticks = 65386;
    (void)lightning_bolt(6, 10, 8, 10, 8);
    EXPECT_TRUE(rec_get(1, 0).hp < 1000);
    EXPECT_TRUE(rec_get(1, 1).hp < 1000);
}

// A one-member figure of side 1 that makes every save (save_bonus 255): 4 off a bolt of 8.
static void tough_fig(int i, int first, int x, int y)
{
    bolt_fig(i, 1, first, x, y, 1, 1000, 0, 4);
    CHARACTER c = rec_get(1, first);
    memset(c.save_bonus, 255, sizeof c.save_bonus);
    if (!rec_put(1, first, &c)) {
        exit(98);
    }
}

// LB-5: the guards on a 40 x 30 level, each bolt 8 cells long so that n < 9 is not what stops it.
// The guard tests the previous pass's cell (C-4; OVL19.c lines 681-686): the cell at 2 or w - 2
// (h - 2) is listed and the loop stops on the next pass (the plan row's "(the cell at 2 or w - 2
// not listed)" is wrong; the review's note 4 confirms the code's direction). [DR-1.0.1 #316]
// Review cycle 1, finding 2: every guard, each with the cell beyond it floor (the border's (39,
// 10) and (10, 29) opened) and a figure there: right, caster (30, 10), target (31, 10), the list
// 31-38; left, (11, 10) to (9, 10), 9-2; up, (10, 12) to (10, 9), 9-2; down, (10, 18) to (10,
// 21), 21-28. The guard cell's figure takes exactly 4 (996), the one beyond none (1000); the
// strokes skipped (LB-6's start).
UTEST(figures, LB_5_guard)
{
    static const struct {
        int x1, y1, x2, y2, gx, gy, bx, by;
    } rows[4] = {{30, 10, 31, 10, 38, 10, 39, 10},
                 {11, 10, 9, 10, 2, 10, 1, 10},
                 {10, 12, 10, 9, 10, 2, 10, 1},
                 {10, 18, 10, 21, 10, 28, 10, 29}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("lb5"));
        at(rows[k].bx, rows[k].by)->flags = 0x04;
        tough_fig(0, 0, rows[k].gx, rows[k].gy);
        tough_fig(1, 1, rows[k].bx, rows[k].by);
        g_timer_ticks = 65386;
        (void)lightning_bolt((int16_t)rows[k].x1, (int16_t)rows[k].y1, (int16_t)rows[k].x2,
                             (int16_t)rows[k].y2, 8);
        EXPECT_EQ(N(996), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(1000), N(rec_get(1, 1).hp));
    }
}

// LB-5, the segments ([DR-1.0.1 #316] review cycle 1, finding 2): caster (10, 10), target (12,
// 10), walls at (14, 10) and (8, 10): the list 12, 13; the bounce from (13, 10), 12, 11, 10, 9;
// the bounce from (9, 10), 9, 10, 11 (n 9). Three segments, (12, 10) to (13, 10), (13, 10) to (9,
// 10), (9, 10) to (11, 10), each with target_mode 1, the target its start and the view
// combat_view_center gives it (the model's: (9, 7), kept, (6, 7)), each its own run of 150 ticks:
// every pass of segment i tested below its start's timer + 150, the next wait after it (the next
// segment's first pass, or the reports' after the bolt) at that + 0 or + 1 (a present's retrace is
// 1 or 2 ticks), recorded by the pass observer (no tick handler runs in the strokes' loop). The
// cleaning merges the two (9, 10)s: (12, 10) hit twice (992), (13, 10) once, (11, 10) twice, (9,
// 10) once.
UTEST(figures, LB_5_segments)
{
    ASSERT_TRUE(scene("lb5s"));
    at(14, 10)->flags = 0x05;
    at(8, 10)->flags = 0x05;
    tough_fig(0, 0, 12, 10);
    tough_fig(1, 1, 13, 10);
    tough_fig(2, 2, 11, 10);
    tough_fig(3, 3, 9, 10);
    static const int starts[3][2] = {{12, 10}, {13, 10}, {9, 10}};
    int vc[3];
    int v = g_otc.view_cell;
    for (int i = 0; i < 3; i++) {
        v = vc_center(v, starts[i][0], starts[i][1]);
        vc[i] = v;
    }
    ASSERT_EQ(N(9 + 7 * LW), N(vc[0]));
    ASSERT_EQ(N(vc[0]), N(vc[1]));
    ASSERT_EQ(N(6 + 7 * LW), N(vc[2]));
    int16_t vc_before = g_otc.view_cell;
    (void)lightning_bolt(10, 10, 12, 10, 8);
    EXPECT_EQ(N(992), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(996), N(rec_get(1, 1).hp));
    EXPECT_EQ(N(992), N(rec_get(1, 2).hp));
    EXPECT_EQ(N(996), N(rec_get(1, 3).hp));
    ASSERT_TRUE(pass_n > 0 && pass_n < PASS_MAX);
    // The runs of passes with target_mode 1, by target.
    int seg = -1;
    int from[4] = {0, 0, 0, 0};
    int runs[4] = {0, 0, 0, 0};
    for (int p = 0; p < pass_n; p++) {
        const Pass *r = &pass[p];
        if (r->mode != 1) {
            continue;
        }
        if (seg < 0 || r->tx != pass[from[seg]].tx || r->ty != pass[from[seg]].ty) {
            seg++;
            ASSERT_TRUE(seg < 3);
            from[seg] = p;
        }
        runs[seg]++;
    }
    ASSERT_EQ(N(2), N(seg));
    for (int i = 0; i < 3; i++) {
        uint16_t t0 = pass[from[i]].timer;
        // After the last segment, the next wait's record (the reports' after the bolt) shows the
        // timer the last present left.
        int after = from[i] + runs[i];
        uint16_t next = after < pass_n && after < PASS_MAX ? pass[after].timer : g_timer_ticks;
        EXPECT_TRUE(runs[i] > 0);
        for (int p = from[i]; p < from[i] + runs[i]; p++) {
            EXPECT_EQ(N(starts[i][0]), N(pass[p].tx));
            EXPECT_EQ(N(starts[i][1]), N(pass[p].ty));
            EXPECT_EQ(N(vc[i]), N(pass[p].vc));
            EXPECT_TRUE(pass[p].timer < t0 + 150);
        }
        EXPECT_TRUE(next >= t0 + 150 && next <= t0 + 151);
    }
    EXPECT_EQ(N(vc_before), N(g_otc.view_cell));
    EXPECT_EQ(N(0), N(g_otc.target_mode));
}

// LB-6: RL-6 (AD-11): a segment from g_timer_ticks 65385 strokes until 65535 (their draws); from
// 65386 (end 0) skipped: no stroke, no draw but the save; the damage the same. [DR-1.0.1 #320]
// Those ends reach their count or wrap; GD-1.0.1 PD-15's are LB-9's.
UTEST(figures, LB_6_wrap)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("lb6"));
        bolt_fig(0, 1, 0, 9, 10, 1, 1000, 0, 4);
        g_timer_ticks = (uint16_t)(65385 + k);
        brand_srand(&g_rand, 3);
        (void)lightning_bolt(5, 10, 8, 10, 8);
        // The strokes draw 3 each; skipped, only the save draws.
        int draws = draws_between(3, g_rand.seed);
        EXPECT_TRUE(k == 0 ? draws > 1 : draws == 1);
        EXPECT_TRUE(rec_get(1, 0).hp < 1000);
    }
}

// [DR-1.0.1 #320] One frame's strokes in the model (LB-1's loop, four strokes): the segment from
// cell (x1, y1) to (x2, y2) in the view of view_cell, the draws on s.
static void m_frame(uint32_t *s, int x1, int y1, int x2, int y2, int vc)
{
    int col = vc % lvl.h.width;
    int row = vc / lvl.h.width;
    for (int k = 0; k < 4; k++) {
        int ax = (x1 - col) * PIX + 12;
        int ay = (y1 - row) * PIX + 12;
        int ex = (x2 - col) * PIX + 12;
        int ey = (y2 - row) * PIX + 12;
        while (abs(ex - ax) > 8 || abs(ey - ay) > 8) {
            int nx = ax < ex ? ax + m_draw(s) * 8 / 0x8000 : ax - m_draw(s) * 8 / 0x8000;
            int ny = ay < ey ? ay + m_draw(s) * 8 / 0x8000 : ay - m_draw(s) * 8 / 0x8000;
            (void)m_draw(s);
            ax = nx;
            ay = ny;
        }
    }
}

// LB-9: [DR-1.0.1 #320] GD-1.0.1 PD-15 (TA-1.0.1.10 AD-22), the lightning, §10's cases on LB-6's
// one-segment bolt (CP_320 §4, D-16; the segment (8, 10) to (16, 10), LB-3's list). (a) A segment
// started at 65384 (end 65534, which did not wrap), its later tests pinned to 65533 and then 0: the
// frames at 65384 and 65533 drawn, none at 0; the passes record those two timers with target_mode
// 1; the strokes' draws are two frames' worth (m_frame), then the save's; target_mode 0 and the
// damage taken after. (b) One started at 65400 (end 14, which wrapped): no frame, only the save's
// draw (the original's, as LB-6's 65386); the damage taken.
UTEST(figures, LB_9_pause_wrap)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("lb9"));
        bolt_fig(0, 1, 0, 9, 10, 1, 1000, 0, 4);
        g_timer_ticks = (uint16_t)(k == 0 ? 65384 : 65400);
        pass_pin[0] = 65533;
        pass_pin[1] = 0;
        pass_pin_n = k == 0 ? 2 : 0;
        brand_srand(&g_rand, 3);
        (void)lightning_bolt(5, 10, 8, 10, 8);
        int frames = 0;
        int vc = -1;
        uint16_t timers[3] = {0, 0, 0};
        for (int p = 0; p < pass_n && p < PASS_MAX; p++) {
            if (pass[p].mode == 1) {
                if (frames < 3) {
                    timers[frames] = pass[p].timer;
                }
                vc = frames == 0 ? pass[p].vc : vc;
                frames++;
            }
        }
        EXPECT_EQ(N(k == 0 ? 2 : 0), N(frames));
        uint32_t m = 3;
        if (k == 0) {
            EXPECT_EQ(N(65384), N(timers[0]));
            EXPECT_EQ(N(65533), N(timers[1]));
            m_frame(&m, 8, 10, 16, 10, vc);
            m_frame(&m, 8, 10, 16, 10, vc);
        }
        (void)m_draw(&m);
        EXPECT_EQ(N(m), N(g_rand.seed));
        EXPECT_EQ(N(0), N(g_otc.target_mode));
        EXPECT_TRUE(rec_get(1, 0).hp < 1000);
    }
}

// LB-10: [DR-1.0.1 #326] (a) the own cell (10, 10) walled up, down and left, its right open:
// rand(4) 3 aims right, a figure at (12, 10) hit. (b) caster (14, 10), target (12, 10), a wall at
// (11, 10): a cell's centre is its first pixel, so the bounce back from 11 lists 12 again: the
// list 12, 12, 13, ...; merged, the first zeroed: (12, 10) hit once.
// (c) LB-9's one segment from (6, 10) to (7, 10): the list 7-15, the segment (7, 10) to (15, 10),
// its two frames' strokes, then the save's draw.
UTEST(figures, LB_10_ends)
{
    ASSERT_TRUE(scene("lb10a"));
    at(10, 9)->flags = 0x05;
    at(10, 11)->flags = 0x05;
    at(9, 10)->flags = 0x05;
    bolt_fig(0, 1, 0, 12, 10, 1, 1000, 0, 4);
    CHARACTER c = rec_get(1, 0);
    const Q q[2] = {{4, 3, 3}, save_q(&c, 1, 1, 3, false)};
    uint16_t s = seed_q(q, 2);
    brand_srand(&g_rand, s);
    g_timer_ticks = 65386;
    (void)lightning_bolt(10, 10, 10, 10, 8);
    EXPECT_EQ(N(992), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));

    ASSERT_TRUE(scene("lb10b"));
    at(11, 10)->flags = 0x05;
    tough_fig(0, 0, 12, 10);
    g_timer_ticks = 65386;
    (void)lightning_bolt(14, 10, 12, 10, 8);
    EXPECT_EQ(N(996), N(rec_get(1, 0).hp));

    ASSERT_TRUE(scene("lb10c"));
    bolt_fig(0, 1, 0, 9, 10, 1, 1000, 0, 4);
    g_timer_ticks = 65384;
    pass_pin[0] = 65533;
    pass_pin[1] = 0;
    pass_pin_n = 2;
    brand_srand(&g_rand, 3);
    (void)lightning_bolt(6, 10, 7, 10, 8);
    int frames = 0;
    int vc = -1;
    for (int p = 0; p < pass_n && p < PASS_MAX; p++) {
        if (pass[p].mode == 1) {
            vc = frames == 0 ? pass[p].vc : vc;
            frames++;
        }
    }
    EXPECT_EQ(N(2), N(frames));
    uint32_t m = 3;
    m_frame(&m, 7, 10, 15, 10, vc);
    m_frame(&m, 7, 10, 15, 10, vc);
    (void)m_draw(&m);
    EXPECT_EQ(N(m), N(g_rand.seed));
    EXPECT_TRUE(rec_get(1, 0).hp < 1000);
}

// LB-7: UB-1 (GD-1.0.1 PD-90, AC-31): a fighter, a mage, a cleric and a thief of level 3, each on
// (9, 10) of side 0 or 1 in a bolt of its own: n = 15, 10, 13, 13 (char_save_number(m, 1, 1, 3) by
// AC-1's model); the save draw at n - 1: 8 off; at n: 4; each run twice alike.
UTEST(figures, LB_7_saves)
{
    static const uint8_t cls[4] = {4, 0x20, 1, 0x40};
    static const int want_n[4] = {15, 10, 13, 13};
    for (int k = 0; k < 4; k++) {
        for (int saved = 0; saved < 2; saved++) {
            for (int run = 0; run < 2; run++) {
                ASSERT_TRUE(scene("lb7"));
                bolt_fig(0, (uint8_t)(k & 1), 0, 9, 10, 1, 1000, 0, cls[k]);
                CHARACTER c = rec_get(k & 1, 0);
                EXPECT_EQ(N(want_n[k]), N(save_n(&c, 1, 1, 3)));
                const Q q[1] = {save_q(&c, 1, 1, 3, saved != 0)};
                uint16_t s = seed_q(q, 1);
                brand_srand(&g_rand, s);
                g_timer_ticks = 65386;
                (void)lightning_bolt(5, 10, 8, 10, 8);
                EXPECT_EQ(N(saved != 0 ? 996 : 992), N(rec_get(k & 1, 0).hp));
                EXPECT_EQ(N(m_after(s, 1)), N(g_rand.seed));
            }
        }
    }
}

// LB-8: the own cell (10, 10): rand(4) 0-3 aim up, down, left, right (a figure 2 cells on that way
// hit); with up a wall, the draws 0 then 1: down.
UTEST(figures, LB_8_own_cell)
{
    static const int way[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
    for (int d = 0; d < 4; d++) {
        ASSERT_TRUE(scene("lb8"));
        bolt_fig(0, 1, 0, 10 + 2 * way[d][0], 10 + 2 * way[d][1], 1, 1000, 0, 4);
        CHARACTER c = rec_get(1, 0);
        const Q q[2] = {{4, d, d}, save_q(&c, 1, 1, 3, false)};
        uint16_t s = seed_q(q, 2);
        brand_srand(&g_rand, s);
        g_timer_ticks = 65386;
        (void)lightning_bolt(10, 10, 10, 10, 8);
        EXPECT_EQ(N(992), N(rec_get(1, 0).hp));
        EXPECT_EQ(N(m_after(s, 2)), N(g_rand.seed));
    }
    ASSERT_TRUE(scene("lb8w"));
    at(10, 9)->flags = 0x05;
    bolt_fig(0, 1, 0, 10, 12, 1, 1000, 0, 4);
    CHARACTER c = rec_get(1, 0);
    const Q q[3] = {{4, 0, 0}, {4, 1, 1}, save_q(&c, 1, 1, 3, false)};
    uint16_t s = seed_q(q, 3);
    brand_srand(&g_rand, s);
    g_timer_ticks = 65386;
    (void)lightning_bolt(10, 10, 10, 10, 8);
    EXPECT_EQ(N(992), N(rec_get(1, 0).hp));
    EXPECT_EQ(N(m_after(s, 3)), N(g_rand.seed));
}

// ======================================================================= explosions: EX-1-EX-3

// explosion_draw's model (CP_316 C-5) for a 1 x 1 image of 71h at (x, y): each copy checked in the
// buffer when inside the view, the draws taken from *s. Returns the copies, -1 on a missing pixel.
static int ex_model(int x, int y, int radius, int spacing, uint32_t *s)
{
    if (spacing < 1) {
        return -1;
    }
    int copies = 0;
    int k = radius / spacing;
    k = k == 0 ? 1 : k;
    for (int r = radius; r > 0; r -= spacing) {
        if (k < 1) {
            return -1; // explosion_draw's FATAL_PORT (FGX-14)
        }
        int step = 1024 / (k * 7);
        step = step < 10 ? 10 : step;
        for (int a = 0; a < 1024; a += step) {
            long sn = fix_sin((int16_t)a);
            long cs = fix_cos((int16_t)a);
            int jx =
                m_draw(s) * 100 / 0x8000 < 50 ? -(m_draw(s) * 3 / 0x8000) : m_draw(s) * 3 / 0x8000;
            int jy =
                m_draw(s) * 100 / 0x8000 < 50 ? -(m_draw(s) * 3 / 0x8000) : m_draw(s) * 3 / 0x8000;
            int px = x + floor4096(r * sn) + jx;
            int py = y + floor4096(r * cs) + jy;
            copies++;
            if (px >= 8 && px <= 175 && py >= 7 && py <= 150 && tgt->bits[py * SW + px] != 0x71) {
                fprintf(stderr, "copy %d at (%d, %d) missing\n", copies, px, py);
                return -1;
            }
        }
        k--;
    }
    return copies;
}

// EX-1: explosion_draw at (80, 80): r 40 s 20: 15 + 8 copies, 4 draws each, then the centre; r 0:
// the centre only; r 10 s 20: one ring of 8; r 28 s 2 and r 30 s 2 (k 14 and 15: the step 10); the
// places floored (the model's floor4096, not truncation).
UTEST(figures, EX_1_draw)
{
    static uint8_t img[9 + 1];
    msh_fill(img, 1, 1, 0x71);
    static const int rows[5][3] = {{40, 20, 23}, {0, 20, 0}, {10, 20, 8}, {28, 2, -1}, {30, 2, -1}};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("ex1"));
        brand_srand(&g_rand, 13);
        explosion_draw(80, 80, img, (int16_t)rows[k][0], (int16_t)rows[k][1]);
        uint32_t s = 13;
        int copies = ex_model(80, 80, rows[k][0], rows[k][1], &s);
        EXPECT_TRUE(copies >= 0);
        if (rows[k][2] >= 0) {
            EXPECT_EQ(N(rows[k][2]), N(copies));
        }
        EXPECT_EQ(N(s), N(g_rand.seed));
        EXPECT_EQ(N(0x71), N(tgt->bits[80 * SW + 80]));
    }
}

// explosion_anim_play's radius per tick (C-5, one timer tick an iteration): r grows by s from 0
// until a drawn r exceeds 24 x radius - 24, then shrinks to 0, each r after the first held for a
// second tick. Fills r_of; returns the ticks.
static int ex2_model(int s, int radius, int *r_of, int max)
{
    int widest = 24 * radius - 24;
    int r = 0;
    int held = 0;
    int phase = 0;
    int n = 0;
    for (;;) {
        if (n < max) {
            r_of[n] = r;
        }
        n++;
        if (phase == 0) {
            held += r == 0 ? 0 : 1;
            phase += widest < r ? 1 : 0;
        } else {
            phase += r < 1 ? 1 : 0;
            held++;
        }
        held = held == 1 ? 2 : 0;
        if (held == 0) {
            r = phase == 0 ? r + s : r - s;
        }
        if (held == 0 && phase > 1) {
            return n;
        }
    }
}

// The copies explosion_draw makes at radius r, spacing s (r 0: the image alone, none).
static int ex_copies(int r, int s)
{
    if (r < 1) {
        return 0;
    }
    int copies = 0;
    int k = r / s;
    k = k == 0 ? 1 : k;
    for (int rr = r; rr > 0; rr -= s) {
        if (k < 1) {
            return -1; // explosion_draw's FATAL_PORT (FGX-14)
        }
        int step = 1024 / (k * 7);
        step = step < 10 ? 10 : step;
        copies += 1023 / step + 1;
        k--;
    }
    return copies;
}

// EX-2: explosion_anim_play at (10, 10): an image 26 wide (s 20), radius 2, delay 1: r per tick 0,
// 20, 20, 40, 40, 20, 20, 0, 0 (the draws of each tick name r: 4 per copy); 25 wide (s 19) at
// radius 4 delay 0 and radius 1 delay 1, button_anims 1: the model's ticks and draws; the image at
// (24 (x - vx) + 20 - w / 2, 24 (y - vy) + 19 - h / 2) at the end; 1, the view and target_mode
// restored.
UTEST(figures, EX_2_anim)
{
    static const int seq[9] = {0, 20, 20, 40, 40, 20, 20, 0, 0};
    int r_of[64];
    ASSERT_EQ(N(9), N(ex2_model(20, 2, r_of, 64)));
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(N(seq[i]), N(r_of[i]));
    }
    static uint8_t img[9 + 26 * 22];
    static const int rows[3][4] = {{26, 2, 1, 0}, {25, 4, 0, 1}, {25, 1, 1, 1}};
    for (int k = 0; k < 3; k++) {
        int w = rows[k][0];
        int s = w - w / 5 - 1;
        msh_fill(img, w, 22, 0x71);
        ASSERT_TRUE(scene("ex2"));
        g_prefs.button_anims = (uint8_t)rows[k][3];
        int16_t vc = g_otc.view_cell;
        brand_srand(&g_rand, 13);
        EXPECT_EQ(N(1),
                  N(explosion_anim_play(10, 10, img, (int16_t)rows[k][1], (int16_t)rows[k][2])));
        int count = 0;
        int first = mode_run(&count);
        ASSERT_TRUE(first >= 0);
        int n = ex2_model(s, rows[k][1], r_of, 64);
        EXPECT_EQ(N(n), N(count));
        for (int i = 0; i < count && i < n && i < 64; i++) {
            uint32_t next = i + 1 < count ? orec(first + i + 1)->seed : g_rand.seed;
            EXPECT_EQ(N(4 * ex_copies(r_of[i], s)), N(draws_between(orec(first + i)->seed, next)));
        }
        int vx = orec(first)->vc % LW;
        int vy = orec(first)->vc / LW;
        int px = 24 * (10 - vx) + 20 - w / 2;
        int py = 24 * (10 - vy) + 19 - 11;
        EXPECT_EQ(N(0x71), N(tgt->bits[py * SW + px]));
        EXPECT_EQ(N(0), N(tgt->bits[py * SW + px - 1] == 0x71));
        EXPECT_EQ(N(w * 22), N(view_count(0x71, 0x71)));
        EXPECT_EQ(N(vc), N(g_otc.view_cell));
        EXPECT_EQ(N(0), N(g_otc.target_mode));
    }
}

// EX-3: RL-6: delay 1 set at g_timer_ticks 65534 (end 65535) and 65535 (end 0): the usual 9 ticks.
UTEST(figures, EX_3_wrap)
{
    static uint8_t img[9 + 26 * 22];
    msh_fill(img, 26, 22, 0x71);
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("ex3"));
        jump_at = 1;
        jump_to = (uint16_t)(65534 + k);
        (void)explosion_anim_play(10, 10, img, 2, 1);
        int count = 0;
        (void)mode_run(&count);
        EXPECT_EQ(N(9), N(count));
    }
}

// ======================================================================= the cone: CN-1-CN-8

// One cone on the scene, damage 9, seed 3: the experience; the ticks of target_mode 1 in *count
// (-1 when nothing was restored), the first record in *first.
static int32_t cone_run(int x1, int y1, int x2, int y2, int length, int *first, int *count)
{
    brand_srand(&g_rand, 3);
    size_t live = mem_test_live();
    int16_t vc = g_otc.view_cell;
    int32_t xp =
        cone_of_cold((int16_t)x1, (int16_t)y1, (int16_t)x2, (int16_t)y2, 9, (int16_t)length);
    *first = mode_run(count);
    if (mem_test_live() != live || g_otc.view_cell != vc || g_otc.target_mode != 0) {
        fprintf(stderr, "cone_run: not restored\n");
        *count = -1;
    }
    return xp;
}

static CModel cmodel;

// [DR-1.0.1 #316] Review cycle 1 (findings 2, 3): one cone on the scene with a 1 x 1 ICESTRM.MSH,
// against cone_model run first on the scene's figures: the loop's ticks; the first record the
// target and the kept view; each later record the cell and view_cell the tick before left and the
// ice places of the last tick drawn before it (the observer sees the buffer the previous pass
// presented); at the last wait of the loop (the pass observer's last_scan: the damage's reports
// after the loop may redraw the view), those of the last tick drawn; a cone ended at an edge
// leaves the buffer there as its last record saw it (no draw that tick); the experience, in *xp,
// the model's listed figures' (each of hp 1). False (with a line on stderr) on any difference.
static bool cone_check(int x1, int y1, int x2, int y2, int length, CModel *cm, int32_t *xp)
{
    if (!icestrm_put(1, 1)) {
        exit(98);
    }
    cone_model(x1, y1, x2, y2, length, g_otc.view_cell, g_otc.ticks, cm);
    int first = 0;
    int count = 0;
    memset(&last_scan, 0, sizeof last_scan);
    scan_on = true;
    *xp = cone_run(x1, y1, x2, y2, length, &first, &count);
    scan_on = false;
    if (cm->ticks <= 0 || count != cm->ticks || first < 0 || first + count > OBS_MAX) {
        fprintf(stderr, "cone (%d, %d)-(%d, %d) %d: %d ticks, the model %d\n", x1, y1, x2, y2,
                length, count, cm->ticks);
        return false;
    }
    const Obs *o0 = orec(first);
    if (o0->tx != x2 || o0->ty != y2 || o0->vc != cm->vc0) {
        fprintf(stderr, "cone: first record (%d, %d) %d\n", o0->tx, o0->ty, o0->vc);
        return false;
    }
    int drawn = -1;
    for (int t = 1; t < count; t++) {
        const CTick *c = ctick(cm, t - 1);
        const Obs *o = orec(first + t);
        if (o->tx != c->tx || o->ty != c->ty || o->vc != c->vc) {
            fprintf(stderr, "cone record %d: (%d, %d) %d, the model (%d, %d) %d\n", t, o->tx, o->ty,
                    o->vc, c->tx, c->ty, c->vc);
            return false;
        }
        drawn = c->drawn ? t - 1 : drawn;
        if (!ice_is(o, drawn < 0 ? NULL : ctick(cm, drawn), "cone record", t)) {
            return false;
        }
    }
    const Obs *now = &last_scan;
    const CTick *last = ctick(cm, count - 1);
    drawn = last->drawn ? count - 1 : drawn;
    if (!ice_is(now, drawn < 0 ? NULL : ctick(cm, drawn), "cone after", count)) {
        return false;
    }
    if (*xp != model_xp(cm)) {
        fprintf(stderr, "cone: xp %ld, the model's list %ld\n", (long)*xp, (long)model_xp(cm));
        return false;
    }
    if (cm->broke && (last->drawn || now->hash != orec(first + count - 1)->hash)) {
        fprintf(stderr, "cone: drawn on its edge tick\n");
        return false;
    }
    return true;
}

// The model's drawn ticks with PD-91's test met or the original's trail endless.
static int trail_changed(const CModel *cm)
{
    int n = 0;
    for (int t = 0; t < cm->ticks && t < CT_MAX; t++) {
        const CTick *c = ctick(cm, t);
        n += c->drawn && (c->cut || c->endless) ? 1 : 0;
    }
    return n;
}

// CN-1: cone_of_cold((10, 10), (11, 10), 9, 3): the head on (11, 10) at the first tick (no step),
// (12, 10) from the third, (13, 10) at the sixth (the stop); E0, M0, E1 listed (killed: xp 70000 +
// 70000 + 5), E2 on (14, 10) not; the trail (70h) drawn in flight; done 5 ticks after the stop (end
// = stop + 4); ICESTRM and the list freed.
UTEST(figures, CN_1_cone)
{
    ASSERT_TRUE(scene("cn1"));
    bolt_fig(0, 1, 0, 11, 10, 1, 1, 70000, 4);
    bolt_fig(1, 0, 0, 12, 10, 1, 1, 70000, 4);
    bolt_fig(2, 1, 1, 13, 10, 1, 1, 5, 4);
    bolt_fig(3, 1, 2, 14, 10, 1, 1, 9, 4);
    int first = 0;
    int count = 0;
    EXPECT_EQ(N(140005), N(cone_run(10, 10, 11, 10, 3, &first, &count)));
    ASSERT_TRUE(first >= 0 && count > 6);
    // Each record shows the cell the tick before it left (the observer runs before its step).
    static const int cells[7] = {11, 11, 11, 12, 12, 12, 13};
    for (int t = 0; t < 7; t++) {
        EXPECT_EQ(N(cells[t]), N(orec(first + t)->tx));
        EXPECT_EQ(N(10), N(orec(first + t)->ty));
    }
    EXPECT_EQ(N(6 + 5), N(count));
    EXPECT_TRUE(seen(first + 1, first + 6, C_ICE, C_ICE));
    EXPECT_EQ(N(1), N(figs[3].alive));
    EXPECT_EQ(N(0), N(figs[0].alive));
    EXPECT_EQ(N(0), N(figs[1].alive));
    EXPECT_EQ(N(0), N(figs[2].alive));

    // [DR-1.0.1 #316] Review cycle 1, finding 3: the same cone with a 1 x 1 ICESTRM: the trail
    // drawn each tick from (264, 240) by 2 x dir towards the head, its images at every tick the
    // flight model's (count and places), PD-91's test never met.
    ASSERT_TRUE(scene("cn1t"));
    bolt_fig(0, 1, 0, 11, 10, 1, 1, 70000, 4);
    bolt_fig(1, 0, 0, 12, 10, 1, 1, 70000, 4);
    bolt_fig(2, 1, 1, 13, 10, 1, 1, 5, 4);
    bolt_fig(3, 1, 2, 14, 10, 1, 1, 9, 4);
    int32_t xp = 0;
    EXPECT_TRUE(cone_check(10, 10, 11, 10, 3, &cmodel, &xp));
    EXPECT_EQ(N(140005), N(xp));
    EXPECT_EQ(N(0), N(trail_changed(&cmodel)));
    int images = 0;
    for (int t = 0; t < cmodel.ticks; t++) {
        images += ctick(&cmodel, t)->n;
    }
    EXPECT_TRUE(images > 0);
}

// CN-2: length 1: only (11, 10); 2: (12, 10) too; the diagonal (11, 11) at 2: (11, 11) and (12,
// 12), not (13, 13).
UTEST(figures, CN_2_length)
{
    int first = 0;
    int count = 0;
    for (int len = 1; len <= 2; len++) {
        ASSERT_TRUE(scene("cn2"));
        bolt_fig(0, 1, 0, 11, 10, 1, 1, 1, 4);
        bolt_fig(1, 1, 1, 12, 10, 1, 1, 2, 4);
        EXPECT_EQ(N(len == 1 ? 1 : 3), N(cone_run(10, 10, 11, 10, len, &first, &count)));
    }
    ASSERT_TRUE(scene("cn2d"));
    bolt_fig(0, 1, 0, 11, 11, 1, 1, 1, 4);
    bolt_fig(1, 1, 1, 12, 12, 1, 1, 2, 4);
    bolt_fig(2, 1, 2, 13, 13, 1, 1, 4, 4);
    EXPECT_EQ(N(3), N(cone_run(10, 10, 11, 11, 2, &first, &count)));
}

// CN-3: two figures on (12, 10), ours first: only it listed; a figure on level 2 on (13, 10) hit
// (line 575).
UTEST(figures, CN_3_first_figure)
{
    ASSERT_TRUE(scene("cn3"));
    bolt_fig(0, 0, 0, 12, 10, 1, 1, 1, 4);
    bolt_fig(1, 1, 0, 12, 10, 1, 1, 2, 4);
    bolt_fig(2, 1, 1, 13, 10, 2, 1, 4, 4);
    int first = 0;
    int count = 0;
    EXPECT_EQ(N(5), N(cone_run(10, 10, 11, 10, 3, &first, &count)));
    EXPECT_EQ(N(1), N(figs[1].alive));
}

// CN-4: a wall at (13, 10): the head stops before it, (14, 10)'s figure not hit; leftward from (4,
// 10) through (3, 10): (2, 10) hit, the head's (1, 10) ends it at once, its figure not hit.
UTEST(figures, CN_4_stops)
{
    ASSERT_TRUE(scene("cn4"));
    at(13, 10)->flags = 0x05;
    bolt_fig(0, 1, 0, 12, 10, 1, 1, 1, 4);
    bolt_fig(1, 1, 1, 14, 10, 1, 1, 2, 4);
    int first = 0;
    int count = 0;
    EXPECT_EQ(N(1), N(cone_run(10, 10, 11, 10, 5, &first, &count)));

    ASSERT_TRUE(scene("cn4l"));
    bolt_fig(0, 1, 0, 2, 10, 1, 1, 1, 4);
    bolt_fig(1, 1, 1, 1, 10, 1, 1, 2, 4);
    EXPECT_EQ(N(1), N(cone_run(4, 10, 3, 10, 5, &first, &count)));
    EXPECT_TRUE(count > 0);
    EXPECT_EQ(N(1), N(figs[1].alive));
}

// [DR-1.0.1 #316] Review cycle 1, finding 2: CN-4's edges, every side, on the 40 x 30 level. The
// view keeps the head 3 cells from its edge (its limits 2 and w - 11, h - 11), so the head meets
// the edge cells on a scroll tick, whose centre lies 3 cells beyond the head's (P5.69, kept): from
// a view whose column (row) puts that centre on the last cell kept or the first that ends it.
// Right: (30, 10) to (31, 10), view column 28, centre 38 (w - 2): listed, length 5 ends there;
// (31, 10) to (32, 10), column 29, centre 39 (w - 1): done at once. Left: (9, 10) to (8, 10),
// centre 2; (8, 10) to (7, 10), centre 1. Up: (10, 9) to (10, 8), row 5, centre 2; (10, 8) to
// (10, 7), row 4, centre 1. Down: the first scroll's centre is the row + 9, at most h - 2 (row 19:
// (10, 21) to (10, 22), length 4: 28 listed); h - 1 comes on the second scroll from row 17 ((10,
// 19) to (10, 20), length 8: 29 ends it), whose row 16 ((10, 18) to (10, 19)) lists 28. One
// figure (hp 1, xp 1) on the edge cell: hit when kept, not when it ends the cone; each run against
// the flight model tick by tick (cells, views, trail), the ended ones with no draw on their last
// tick and no closing pause.
UTEST(figures, CN_4_edges)
{
    static const struct {
        int x1, y1, x2, y2, len, ex, ey;
        bool ends;
    } rows[] = {
        {30, 10, 31, 10, 5, 38, 10, false}, {31, 10, 32, 10, 8, 39, 10, true},
        {9, 10, 8, 10, 5, 2, 10, false},    {8, 10, 7, 10, 8, 1, 10, true},
        {10, 9, 10, 8, 5, 10, 2, false},    {10, 8, 10, 7, 8, 10, 1, true},
        {10, 21, 10, 22, 4, 10, 28, false}, {10, 18, 10, 19, 8, 10, 28, false},
        {10, 19, 10, 20, 8, 10, 29, true},
    };
    for (size_t k = 0; k < COUNT(rows); k++) {
        ASSERT_TRUE(scene("cn4e"));
        bolt_fig(0, 1, 0, rows[k].ex, rows[k].ey, 1, 1, 1, 4);
        int32_t xp = 0;
        bool ok =
            cone_check(rows[k].x1, rows[k].y1, rows[k].x2, rows[k].y2, rows[k].len, &cmodel, &xp);
        EXPECT_TRUE(ok);
        EXPECT_EQ(N(rows[k].ends), N(cmodel.broke));
        EXPECT_EQ(N(rows[k].ends ? 0 : 1), N(xp));
        EXPECT_EQ(N(rows[k].ends ? 1 : 0), N(figs[0].alive));
        // The edge cell is the head's last cell; an ended cone has no closing pause.
        const CTick *last = ctick(&cmodel, cmodel.ticks - 1);
        if (rows[k].ends) {
            EXPECT_EQ(N(rows[k].ex), N(last->tx));
            EXPECT_EQ(N(rows[k].ey), N(last->ty));
        } else {
            int t = cmodel.ticks - 6;
            EXPECT_TRUE(t >= 0 && ctick(&cmodel, t)->tx == rows[k].ex &&
                        ctick(&cmodel, t)->ty == rows[k].ey);
        }
        if (!ok) {
            fprintf(stderr, "edge row %zu\n", k);
        }
    }
}

// CN-5: the scroll tick of a cone leaving the view left: its misplaced centre (2 cells ahead) is a
// new cell; with the length ending on that tick, a figure there is listed, the head never on it.
UTEST(figures, CN_5_scroll)
{
    ASSERT_TRUE(scene("cn5"));
    int first = 0;
    int count = 0;
    (void)cone_run(12, 10, 11, 10, 9, &first, &count);
    ASSERT_TRUE(count > 0);
    int changes = 0;
    int last = -1;
    int cx = -1;
    for (int i = first; i < first + count; i++) {
        if (orec(i)->tx != last) {
            changes++;
            last = orec(i)->tx;
        }
        if (i > first && orec(i)->vc != orec(i - 1)->vc) {
            cx = orec(i)->tx;
            EXPECT_EQ(N(cx + 2), N(orec(i + 1)->tx));
            break;
        }
    }
    ASSERT_TRUE(cx > 1);
    ASSERT_TRUE(scene("cn5b"));
    bolt_fig(0, 1, 0, cx, 10, 1, 1, 77, 4);
    EXPECT_EQ(N(77), N(cone_run(12, 10, 11, 10, changes, &first, &count)));
}

// CN-6: GD-1.0.1 PD-15 at the closing pause (AD-19): CN-1's cone with g_otc.ticks set at the stop's
// tick: 65530: done 5 ticks on (at 65535); 65531: 5 ticks on, at the wrap to 0; 65532 and 65535: at
// once; 100: 5 ticks on (105).
UTEST(figures, CN_6_wrap)
{
    static const struct {
        uint16_t stop;
        int extra;
    } rows[5] = {{65530, 5}, {65531, 5}, {65532, 0}, {65535, 0}, {100, 5}};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("cn6"));
        ticks_at = 5;
        ticks_to = rows[k].stop;
        int first = 0;
        int count = 0;
        (void)cone_run(10, 10, 11, 10, 3, &first, &count);
        EXPECT_EQ(N(0), N(first));
        EXPECT_EQ(N(6 + rows[k].extra), N(count));
    }
}

// CN-7: GD-1.0.1 PD-91 (AC-30) at the cone: the WAND OF FROST shape the original never ends,
// (20, 20) through (23, 21), length 6, damage 9: it ends, the figures on its first two cells hit,
// the xp summed, twice alike; length 5 alike; the eight neighbours at lengths 1-8 all end.
// [DR-1.0.1 #316] Review cycle 1: the shape's runs start from the view (21, 19), which
// combat_view_center keeps: the head's 14 ticks to its stop at (+112, +37) (CP_316 B-1) end on
// its first scroll tick, as in the plan's flight model. From the scene's view (2, 2) the view
// recentres on (20, 18), the head scrolls on its eleventh tick, the scroll's centre counts as a
// cell and the cone stops at +96, which the original ends.
enum { CN7_VIEW = 21 + 19 * LW };

UTEST(figures, CN_7_endless)
{
    for (int len = 5; len <= 6; len++) {
        ASSERT_TRUE(scene("cn7"));
        g_otc.view_cell = CN7_VIEW;
        int first = 0;
        int count = 0;
        (void)cone_run(20, 20, 23, 21, len, &first, &count);
        ASSERT_TRUE(count > 0);
        int cells[2][2] = {{orec(first)->tx, orec(first)->ty}, {-1, -1}};
        for (int i = first; i < first + count; i++) {
            if (orec(i)->tx != cells[0][0] || orec(i)->ty != cells[0][1]) {
                cells[1][0] = orec(i)->tx;
                cells[1][1] = orec(i)->ty;
                break;
            }
        }
        ASSERT_TRUE(cells[1][0] >= 0);
        int32_t xp[2];
        for (int run = 0; run < 2; run++) {
            ASSERT_TRUE(scene("cn7b"));
            g_otc.view_cell = CN7_VIEW;
            bolt_fig(0, 1, 0, cells[0][0], cells[0][1], 1, 1, 70000, 4);
            bolt_fig(1, 0, 0, cells[1][0], cells[1][1], 1, 1, 3, 4);
            xp[run] = cone_run(20, 20, 23, 21, len, &first, &count);
            EXPECT_TRUE(count > 0);
        }
        EXPECT_EQ(N(70003), N(xp[0]));
        EXPECT_EQ(N(xp[0]), N(xp[1]));

        // [DR-1.0.1 #316] Review cycle 1, finding 3: the trail at the cone level, 1 x 1 ICESTRM,
        // every tick against the flight model. Length 6: on the ticks whose trail the original
        // never ends (the closing pause's at least, the head stopped), PD-91 ends it with one
        // image past the head (the first more than 8 pixels past it on the main axis, so at most
        // 24), and only there; length 5: the original's images at every tick, the test never met.
        ASSERT_TRUE(scene("cn7t"));
        g_otc.view_cell = CN7_VIEW;
        bolt_fig(0, 1, 0, cells[0][0], cells[0][1], 1, 1, 70000, 4);
        bolt_fig(1, 0, 0, cells[1][0], cells[1][1], 1, 1, 3, 4);
        int32_t xpt = 0;
        EXPECT_TRUE(cone_check(20, 20, 23, 21, len, &cmodel, &xpt));
        EXPECT_EQ(N(70003), N(xpt));
        ASSERT_TRUE(cmodel.ticks > 0 && !cmodel.broke);
        const CTick *last = ctick(&cmodel, cmodel.ticks - 1);
        EXPECT_TRUE(last->drawn);
        for (int t = 0; t < cmodel.ticks; t++) {
            const CTick *c = ctick(&cmodel, t);
            EXPECT_EQ(N(c->endless), N(c->cut));
            if (c->cut) {
                EXPECT_TRUE(c->past > 8 && c->past <= 24);
            }
        }
        EXPECT_EQ(N(len == 6 ? 1 : 0), N(last->endless ? 1 : 0));
        if (len == 5) {
            EXPECT_EQ(N(0), N(trail_changed(&cmodel)));
        }
    }
    // The adjacent cones in all 8 directions at lengths 1-8: each ends, its trail the original's
    // at every tick (the model's images, PD-91's test never met).
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            for (int len = 1; len <= 8 && (dx != 0 || dy != 0); len++) {
                ASSERT_TRUE(scene("cn7n"));
                int32_t xp = 0;
                bool ok = cone_check(20, 20, 20 + dx, 20 + dy, len, &cmodel, &xp);
                EXPECT_TRUE(ok);
                EXPECT_EQ(N(0), N(trail_changed(&cmodel)));
                if (!ok) {
                    fprintf(stderr, "adjacent (%d, %d) length %d\n", dx, dy, len);
                }
            }
        }
    }
    // One length-7 shape the original never ends (no user reaches it: GD-1.0.1 RL-4), the first
    // the model finds from (14, 14) within 12 cells that meets no edge: it ends the same way.
    ASSERT_TRUE(scene("cn7s"));
    int found[2] = {0, 0};
    for (int dy = -12; dy <= 12 && found[0] == 0; dy++) {
        for (int dx = 1; dx <= 12 && found[0] == 0; dx++) {
            cone_model(14, 14, 14 + dx, 14 + dy, 7, g_otc.view_cell, g_otc.ticks, &cmodel);
            if (cmodel.ticks > 0 && !cmodel.broke && ctick(&cmodel, cmodel.ticks - 1)->endless) {
                found[0] = dx;
                found[1] = dy;
            }
        }
    }
    ASSERT_TRUE(found[0] != 0);
    ASSERT_TRUE(scene("cn7s"));
    int32_t xp7 = 0;
    EXPECT_TRUE(cone_check(14, 14, 14 + found[0], 14 + found[1], 7, &cmodel, &xp7));
    EXPECT_TRUE(ctick(&cmodel, cmodel.ticks - 1)->cut);
}

// The trail's images (1 x 1, 70h) at n places from (x, y) by 2 step, nothing else in the view.
static bool trail_is(int x, int y, int sx, int sy, int n)
{
    for (int k = 1; k <= n; k++) {
        int px = x + 2 * sx * k;
        int py = y + 2 * sy * k;
        if (tgt->bits[py * SW + px] != C_ICE) {
            fprintf(stderr, "trail image %d at (%d, %d) missing\n", k, px, py);
            return false;
        }
    }
    if (view_count(C_ICE, C_ICE) != n) {
        fprintf(stderr, "trail: %d images, not %d\n", view_count(C_ICE, C_ICE), n);
        return false;
    }
    return true;
}

// CN-8: cone_trail_draw in the view (2, 2) (map = view + 36) at both sides of PD-91's test, the
// minor axis far from the head: step (8, 2) from (20, 30), the fourth image at x 84: the head at 76
// (8 past: one more image, 5) and 75 (9 past: 4); step (-8, 2) from (160, 30), mirrored (the head
// 104, 105); step (2, 8) from (20, 20) on y (the head's y 76, 75); step (8, -8) from (20, 140): x
// the main axis (the tie); step (8, 0) to a head at (100, 30): the original's end, 5 images.
UTEST(figures, CN_8_trail)
{
    static uint8_t img[9 + 1];
    msh_fill(img, 1, 1, C_ICE);
    typedef struct Row {
        int x, y, hx, hy, sx, sy, n;
    } Row;
    static const Row rows[] = {
        {20, 30, 76, 130, 8, 2, 5},    {20, 30, 75, 130, 8, 2, 4},  {160, 30, 104, 130, -8, 2, 5},
        {160, 30, 105, 130, -8, 2, 4}, {20, 20, 120, 76, 2, 8, 5},  {20, 20, 120, 75, 2, 8, 4},
        {20, 140, 76, 20, 8, -8, 5},   {20, 140, 75, 20, 8, -8, 4}, {20, 30, 100, 30, 8, 0, 5},
    };
    for (size_t i = 0; i < COUNT(rows); i++) {
        ASSERT_TRUE(scene("cn8"));
        const Row *r = &rows[i];
        cone_trail_draw((int16_t)(r->x + 36), (int16_t)(r->y + 36), (int16_t)(r->hx + 36),
                        (int16_t)(r->hy + 36), VIEW_Y * LW + VIEW_X, 0, 0, (int16_t)r->sx,
                        (int16_t)r->sy, img);
        bool ok = trail_is(r->x, r->y, r->sx, r->sy, r->n);
        EXPECT_TRUE(ok);
        if (!ok) {
            fprintf(stderr, "row %zu\n", i);
        }
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_figures: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
