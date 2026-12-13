// [DR-1.0.1 #319] deck.ai_move (TA-1.0.1.10 §4.1, §4.2, §4.9, §4.11, §8, AD-4, AD-5, AD-12, AD-21;
// GD-1.0.1 RL-1, RL-4, RL-5, RL-8, PD-33, PD-92, PD-93, AC-31, AC-32, §13; coding plan CP_319 §4,
// D-12): game/deck's OVL26, the computer's goals, paths, steps, facing and casting
// (ai_path_step, char_badly_hurt, ai_goal_scatter, ai_goal_find, ai_cloud_at, ai_path_build,
// char_has_disabling_attack, ai_move_plan, ai_target_at, ai_face_goal, ai_spell_cast; SJ_decomp
// src/otc/OVL26.c; docs/game/otc-fight.md "Moving and casting: OVL26 (P5.68)", "Globals, quirks
// and evidence of the movement (P5.68)"), on fixed maps and fixed streams.
//
// The fixture is deck.cast's scene, cut down: the program images ([maintenance #389] no hook), a
// scratch folder with BOARD.CRW and OPCREW.CRW (40 records each, every one unhurt), virtual time
// with combat_tick_handler, a 320 x 200 buffer read through the identity font, the icon library and
// tiles, deck.target's synthetic SPELLANM.LIB and a 4 x 4 PRAYSTRM.MSH; a level of visible floor
// (flags 4, area 1) in one block of exactly width x height cells, so that AddressSanitizer sees
// any read outside it: 40 x 40 with the active figure, an enemy one (OPCREW.CRW record 0, "E0"),
// at (20, 20), so that the 18 rings stay inside; or 16 x 16 for GD-1.0.1 PD-93's rows. The map
// effects' list holds 2000 entries, so no case grows it. The expected values come from the test's
// own models (the ring walk, the free-field path, Borland's generator: s x 015A4E35h + 1, the draw
// (s >> 16) & 7FFFh); nothing expected is computed by src/game/deck.
//
// Built a second time with DECK_AI_MOVE_EXITS as test_deck_ai_move_exits, whose ai_move_exit
// cases end the process; CTest runs each through tests/app/expect_exit.cmake and matches its
// stderr. Each writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a
// broken fixture). main refuses to run without SDL's dummy video driver, which keeps every fatal's
// box on stderr.
//
// [DR-1.0.1 #376] SP-1, SP-2 (TA-1.0.1.12 §4.10, §10 T-3.4; GD-1.0.1 RL-14; coding plan CP_376
// §4): the call hook's record, set by start, holds every call Mel reports. ai_spell_cast's sound
// 26 after its message with the sound on, none off or out of range (SC-1, SC-3).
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

// The screen, the big level and the active figure's cell on it, a tile, the crew files, the figures
// block, the icon library, the map effects' list.
enum {
    SW = 320,
    SH = 200,
    BIG = 40,
    SMALL = 16,
    AX = 20,
    AY = 20,
    TILE = 0x249,
    TILES = 4,
    PIX = 24,
    REC = CHARACTER_SIZE,
    CREW_N = 40,
    FMAX = 24,
    ICON_SLOTS = 6,
    ICON_ENTRY = 4 + 4 * TILE,
    EFFECTS_MAX = 2000
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// ------------------------------------------------------------------------------ the fixture

static DRAWBUF *tgt;
static FONT *font;
static OML_LEVEL lvl;
static uint8_t tiles[TILES * TILE];
static uint8_t bwood[9 + 16];
static uint8_t mask_shape[TILE];
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static FIGURE *figs;
static COMBAT_ORDER *order;
static COMBAT_EFFECT effects_block[EFFECTS_MAX];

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

// The icon library: slot k's u32 offset, its 4 bytes, then frames 0-3 of 24 x 24.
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

#ifndef DECK_AI_MOVE_EXITS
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

// Every module the functions touch at its program image; leaf's scratch folder
// with an empty installation, the save folder and the current game. [maintenance #389]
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

// Crew record k of a file ('M' BOARD.CRW, 'E' OPCREW.CRW): name "<p><k>"; hp 60 of 60 (unhurt),
// move 5, level 1, class 4, STR 10, race 0; ai 1 for 'E'; no condition; one attack slot (chance
// 100, a weapon's).
static void record_make(char p, int k, CHARACTER *c)
{
    memset(c, 0, sizeof *c);
    snprintf(c->name, sizeof c->name, "%c%d", p, k);
    c->hp = 60;
    c->hp_max = 60;
    c->move = 5;
    c->level = 1;
    c->class_bits = 4;
    c->abilities[0] = 10;
    c->ai = (uint8_t)(p == 'E' ? 1 : 0);
    c->attack_count = 1;
    c->attacks[0].chance = 100;
    c->attacks[0].flags_a = 1;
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

// Record k of side's file as record_make made it.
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

// Figure i: side, its first record first, members (alive and able), 1 x 1 at (x, y) on level 1,
// deck 1.
static FIGURE *fig_set(int i, uint8_t side, uint8_t first, uint8_t members, int x, int y)
{
    FIGURE *f = &figs[i];
    memset(f, 0, sizeof *f);
    f->side = side;
    f->first = first;
    f->members = members;
    f->alive = members;
    f->able = members;
    f->pos.deck = 1;
    f->pos.level = 1;
    f->pos.x = (int16_t)x;
    f->pos.y = (int16_t)y;
    f->pos.width = 1;
    f->pos.height = 1;
    f->pos.icon = (uint8_t)(i % 5);
    if (g_otc.figure_count <= i) {
        g_otc.figure_count = (int16_t)(i + 1);
    }
    return f;
}

// deck.target's synthetic SPELLANM.LIB (CP_316 C-6): 12 offsets, then entry e: its frame count
// n, then n frames of a size word s and a type-0 MSH of w x h (s = 9 + w h), every pixel of frame f
// 0A0h + 8e + f.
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

// A 4 x 4 MSH (an explosion's step needs 3 pixels or more).
static bool msh_file(const char *name, uint8_t first)
{
    uint8_t b[9 + 16];
    memset(b, 0, sizeof b);
    b[4] = 4;
    b[6] = 4;
    for (int i = 0; i < 16; i++) {
        b[9 + i] = (uint8_t)(first + i);
    }
    return inst_put(name, b, sizeof b);
}

// The level of w x h visible floor (flags 4, area 1) in one block of exactly its cells, the last
// call's block freed.
static void level_make(int w, int h)
{
    free(lvl.cells);
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = (uint8_t)w;
    lvl.h.height = (uint8_t)h;
    lvl.cells = malloc((size_t)w * (size_t)h * sizeof(OML_CELL));
    if (lvl.cells == NULL) {
        exit(98);
    }
    for (int i = 0; i < w * h; i++) {
        lvl.cells[i].tile = 0;
        lvl.cells[i].flags = 0x04;
        lvl.cells[i].area = 1;
    }
}

#ifndef DECK_AI_MOVE_EXITS
// The cell (x, y) of the level.
static OML_CELL *cell(int x, int y) { return &lvl.cells[y * lvl.h.width + x]; }
#endif

// [DR-1.0.1 #316] The tick observer: combat_tick_handler.
static void obs_tick(void) { combat_tick_handler(); }

// The scene: start(leaf); the buffer, the font, the images; the level of w x h; the view's corner
// three cells up and left of (ax, ay) (or (2, 2)), margin 2, shown level 1, deck 1; the crew files
// opened; SPELLANM.LIB opened 'c' as spellanm_file; PRAYSTRM.MSH; the map effects' list empty;
// crew_count, enemy_count and officer_count 10; the figures' block zeroed, figure 0 the enemy's
// (OPCREW.CRW record 0, "E0") at (ax, ay), the order entry 0 figure 0, order_pos 0, active_pos
// figure 0's, the active read from it; phase 2 (a fight, past its first round), undo_moves 6, no
// sound, music, bars or button animations, combat_delay 0; ai_item zeroed; virtual time from 0
// with the tick observer.
static bool scene(const char *leaf, int w, int h, int ax, int ay)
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
    level_make(w, h);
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
    int vx = ax - 3 >= 0 ? ax - 3 : 2;
    int vy = ay - 3 >= 0 ? ay - 3 : 2;
    g_otc.view_cell = (int16_t)(vy * w + vx);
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
    if (g_otc.board_file == NULL || g_otc.opcrew_file == NULL ||
        !inst_put("SPELLANM.LIB", anm_lib, anm_make()) || !msh_file("PRAYSTRM.MSH", 0x91) ||
        !content_set_installation(game)) {
        return false;
    }
    g_otc.spellanm_file = file_open("spellanm.lib", "c");
    if (g_otc.spellanm_file == NULL) {
        return false;
    }
    memset(effects_block, 0, sizeof effects_block);
    g_otc.effects = effects_block;
    g_otc.effect_count = 0;
    g_otc.effect_max = EFFECTS_MAX;
    g_otc.crew_count = 10;
    g_otc.enemy_count = 10;
    g_otc.officer_count = 10;
    figs = mem_alloc("test figures", FMAX * sizeof(FIGURE));
    order = mem_alloc("test order", FMAX * sizeof(COMBAT_ORDER));
    if (figs == NULL || order == NULL) {
        return false;
    }
    memset(figs, 0, FMAX * sizeof(FIGURE));
    memset(order, 0, FMAX * sizeof(COMBAT_ORDER));
    g_otc.figures = figs;
    g_otc.init_order = order;
    g_otc.figure_count = 0;
    (void)fig_set(0, 1, 0, 1, ax, ay);
    g_otc.order_pos = 0;
    g_otc.active_pos = &figs[0].pos;
    g_otc.active = NULL;
    (void)combat_active_read(&g_otc, &figs[0]);
    g_otc.phase = 2;
    g_otc.round = 0;
    g_otc.undo_moves = 6;
    g_otc.moves = 6;
    memset(&g_otc.ai_item, 0, sizeof g_otc.ai_item);
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.music = 0;
    g_prefs.hp_bars = 0;
    g_prefs.button_anims = 0;
    host_use_virtual_time(&clock_1993, NULL, NULL);
    tick_reset();
    timer_set_tick_handler(obs_tick);
    return true;
}

// The 40 x 40 scene with the active figure at (20, 20).
static bool big(const char *leaf) { return scene(leaf, BIG, BIG, AX, AY); }

#ifndef DECK_AI_MOVE_EXITS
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
#endif

// The caster for ai_spell_cast's rows: figure 0's member 0 (E0) of class cls with the slot of the
// by-name reading set to count (the record written), read back as a block the case frees; the
// target figure 1, ours (BOARD.CRW record 1) at (23, 20); adjacent (23, 20); ai_item range 3,
// ship_hit index, name "SPELL X".
static CHARACTER *caster_make(uint8_t cls, int index, uint8_t count)
{
    CHARACTER e = rec_of(1, 0);
    e.class_bits = cls;
    if (cls == 0x20) {
        if (index == 69) {
            e.cleric_memorized[0] = count;
        } else if (index >= 0 && index < 69) {
            e.mage_memorized[index] = count;
        }
    } else if (index == 37) {
        e.mage_spellbook[0] = count;
    } else if (index >= 0 && index < 37) {
        e.cleric_memorized[index] = count;
    }
    if (!rec_put(1, 0, &e)) {
        exit(98);
    }
    (void)fig_set(1, 0, 1, 1, AX + 3, AY);
    g_otc.adjacent_x = AX + 3;
    g_otc.adjacent_y = AY;
    g_otc.ai_item.range[0] = 3;
    g_otc.ai_item.ship_hit = (int8_t)index;
    snprintf(g_otc.ai_item.name, sizeof g_otc.ai_item.name, "SPELL X");
    return figure_member_read(&g_otc, &figs[0], 0);
}

#ifdef DECK_AI_MOVE_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// AMX-1, AMX-2: ai_goal_scatter with door_side 0 and 5, outside 1-4: proc_fatal(FATAL_PORT, 0,
// "ai_goal_scatter") before the table's read (CP_319 C-5).
static void amx_scatter(const char *leaf, const char *id, int16_t side)
{
    if (!big(leaf)) {
        exit(98);
    }
    int16_t x = AX;
    int16_t y = AY;
    BorlandRand r;
    brand_srand(&r, 1);
    marker(id);
    ai_goal_scatter(&g_otc, &x, &y, side, &r);
    returned();
}

UTEST(ai_move_exit, AMX_1_scatter_side_0)
{
    (void)utest_result;
    amx_scatter("amx1", "AMX-1", 0);
}

UTEST(ai_move_exit, AMX_2_scatter_side_5)
{
    (void)utest_result;
    amx_scatter("amx2", "AMX-2", 5);
}

// AMX-3 to AMX-5: GD-1.0.1 PD-92's bounds (TA-1.0.1.10 §4.9; CP_319 C-5): class 1 with index 38,
// class 20h with 70, and ship_hit FFh (-1): proc_fatal(FATAL_PORT, 0, "ai_spell_cast") before the
// decrement.
static void amx_slot(const char *leaf, const char *id, uint8_t cls, int index)
{
    if (!big(leaf)) {
        exit(98);
    }
    CHARACTER *c = caster_make(cls, index, 5);
    marker(id);
    ai_spell_cast(c, &figs[1], &figs[0], 0);
    returned();
}

UTEST(ai_move_exit, AMX_3_cleric_38)
{
    (void)utest_result;
    amx_slot("amx3", "AMX-3", 1, 38);
}

UTEST(ai_move_exit, AMX_4_mage_70)
{
    (void)utest_result;
    amx_slot("amx4", "AMX-4", 0x20, 70);
}

UTEST(ai_move_exit, AMX_5_index_minus_1)
{
    (void)utest_result;
    amx_slot("amx5", "AMX-5", 0x20, -1);
}

// AMX-6, AMX-7: the active's name (26 bytes) and the spell's (31) without a NUL:
// proc_fatal(FATAL_PORT, 0, "ai_spell_cast") before the format (CP_306 D-7's rule).
static void amx_name(const char *leaf, const char *id, bool active)
{
    if (!big(leaf)) {
        exit(98);
    }
    CHARACTER *c = caster_make(0x20, 6, 5);
    if (active) {
        memset(g_otc.active->name, 'A', sizeof g_otc.active->name);
    } else {
        memset(g_otc.ai_item.name, 'A', sizeof g_otc.ai_item.name);
    }
    marker(id);
    ai_spell_cast(c, &figs[1], &figs[0], 0);
    returned();
}

UTEST(ai_move_exit, AMX_6_active_name)
{
    (void)utest_result;
    amx_name("amx6", "AMX-6", true);
}

UTEST(ai_move_exit, AMX_7_spell_name)
{
    (void)utest_result;
    amx_name("amx7", "AMX-7", false);
}

// AMX-8: ai_path_step on code 8, past the eight directions: error_exit(5Dh), kept (CP_319 C-5).
UTEST(ai_move_exit, AMX_8_path_code_8)
{
    (void)utest_result;
    if (!big("amx8")) {
        exit(98);
    }
    g_otc.ai_path[0] = 8;
    g_otc.ai_path_len = 1;
    g_otc.ai_path_step = 0;
    marker("AMX-8");
    ai_path_step();
    returned();
}

#else

// ------------------------------------------------------------------------------ the helpers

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

// One draw's constraint: its quotient draw x sides / 8000h within [lo, hi].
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
    exit(98);
}

// Draw k of seed as its quotient by sides.
static int q_at(uint32_t seed, int k, int sides)
{
    uint32_t m = seed;
    for (int i = 0; i < k; i++) {
        (void)m_draw(&m);
    }
    return (int32_t)m_draw(&m) * sides / 0x8000;
}

// The identity font's text at (x, y) all in one colour (not 0); color returned through *c.
static bool text_at(int x, int y, const char *text, uint8_t *c)
{
    long pixels = 0;
    uint8_t want = 0;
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
                uint8_t p = tgt->bits[(y + r) * SW + x + k];
                if (pixels == 0) {
                    want = p;
                }
                if (p == 0 || p != want) {
                    return false;
                }
                pixels++;
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    if (c != NULL) {
        *c = want;
    }
    return pixels > 0;
}

// One of the message box's five lines holds text in color (test_round.c's line_is).
static bool line_any(const char *text, uint8_t color)
{
    for (int k = 0; k < 5; k++) {
        uint8_t c = 0;
        if (text_at(11, 159 + 7 * k, text, &c) && c == color) {
            return true;
        }
    }
    return false;
}

// The message box's area (rows 158 to 195, columns 8 to 175) all 0: nothing was shown.
static bool box_empty(void)
{
    for (int y = 158; y < 196; y++) {
        for (int x = 8; x < 176; x++) {
            if (tgt->bits[y * SW + x] != 0) {
                return false;
            }
        }
    }
    return true;
}

// Condition code's duration in c, or -1 when c lacks it.
static int dur_of(const CHARACTER *c, uint8_t code)
{
    for (size_t i = 0; i < COUNT(c->conditions); i++) {
        if (c->conditions[i].code == code) {
            return c->conditions[i].duration;
        }
    }
    return -1;
}

// A cloud of kind at (x, y) on level (combat_effect_add on that shown level).
static void cloud(int x, int y, uint8_t kind, int level)
{
    int16_t keep = g_otc.level;
    g_otc.level = (int16_t)level;
    combat_effect_add(&g_otc, (int16_t)x, (int16_t)y, kind, 5);
    g_otc.level = keep;
}

// The ring walk's cells (the test's model of ai_goal_find's rings): ring c around (ax, ay), 4 (2c
// + 1) cells: the top row left to right from (ax - c, ay - c), the right column down from (ax + c +
// 1, ay - c), the bottom row right to left from (ax + c + 1, ay + c + 1), the left column up from
// (ax - c, ay + c + 1).
static int ring_walk(int c, int ax, int ay, int xy[][2])
{
    int len = 2 * c + 1;
    int n = 0;
    for (int k = 0; k < len; k++, n++) {
        xy[n][0] = ax - c + k;
        xy[n][1] = ay - c;
    }
    for (int k = 0; k < len; k++, n++) {
        xy[n][0] = ax + c + 1;
        xy[n][1] = ay - c + k;
    }
    for (int k = 0; k < len; k++, n++) {
        xy[n][0] = ax + c + 1 - k;
        xy[n][1] = ay + c + 1;
    }
    for (int k = 0; k < len; k++, n++) {
        xy[n][0] = ax - c;
        xy[n][1] = ay + c + 1 - k;
    }
    return n;
}

// Each path code's step: N0 S1 W2 E3 NE4 NW5 SE6 SW7.
static const int code_step[8][2] = {{0, -1}, {0, 1},   {-1, 0}, {1, 0},
                                    {1, -1}, {-1, -1}, {1, 1},  {-1, 1}};

// The free-field path (the test's model of ai_path_build with every first option open and
// ai_door_side 0): from (cx, cy) toward the goal (gx, gy), mirrored through (cx, cy) in mode 0;
// before each step the range test on the goal (mode 0: either axis at range or more; else both
// within it); the step the branch's first option (the straight direction on an axis, else the
// diagonal); the end at the aim, at undo steps or at 24.
static int path_model(int cx, int cy, int gx, int gy, int mode, int range, int undo,
                      uint8_t codes[24])
{
    int ax = mode == 0 ? 2 * cx - gx : gx;
    int ay = mode == 0 ? 2 * cy - gy : gy;
    int n = 0;
    for (;;) {
        int rx = abs(gx - cx);
        int ry = abs(gy - cy);
        bool done = mode == 0 ? (range <= rx || range <= ry) : (rx <= range && ry <= range);
        if (done) {
            return n;
        }
        int dx = ax - cx;
        int dy = ay - cy;
        int code = 0;
        if (dx == 0) {
            code = dy < 0 ? 0 : 1;
        } else if (dy == 0) {
            code = dx < 0 ? 2 : 3;
        } else if (dx < 0) {
            code = dy < 0 ? 5 : 7;
        } else {
            code = dy < 0 ? 4 : 6;
        }
        cx += code_step[code][0];
        cy += code_step[code][1];
        codes[n++] = (uint8_t)code;
        if ((cx == ax && cy == ay) || n == undo || n == 24) {
            return n;
        }
    }
}

// g_otc's path equals the model's n codes, its step 0.
static bool path_is(const uint8_t *codes, int n)
{
    if (g_otc.ai_path_len != n || g_otc.ai_path_step != 0) {
        fprintf(stderr, "path len %d step %d, want %d\n", g_otc.ai_path_len, g_otc.ai_path_step, n);
        return false;
    }
    for (int i = 0; i < n; i++) {
        if (g_otc.ai_path[i] != codes[i]) {
            fprintf(stderr, "path[%d] %d, want %d\n", i, g_otc.ai_path[i], codes[i]);
            return false;
        }
    }
    return true;
}

// The cell the path's codes lead to from (x, y).
static void path_end_cell(int x, int y, int *ex, int *ey)
{
    for (int i = 0; i < g_otc.ai_path_len; i++) {
        x += code_step[g_otc.ai_path[i]][0];
        y += code_step[g_otc.ai_path[i]][1];
    }
    *ex = x;
    *ey = y;
}

// ai_goal_find(mode) on g_otc: *x, *y through gx, gy (y preset 77), ai_door_side preset 200; the
// stream and the live blocks unchanged.
static void find(int16_t mode, int16_t *gx, int16_t *gy, int *ok)
{
    *gx = 55;
    *gy = 77;
    g_otc.ai_door_side = 200;
    brand_srand(&g_rand, 4321);
    size_t live = mem_test_live();
    ai_goal_find(&g_otc, gx, gy, mode);
    *ok = live == mem_test_live() && g_rand.seed == 4321u;
}

// ------------------------------------------------------------------------------ CB, CD: the rules

// CB-1: char_badly_hurt: hp_max 30 with hp 22 and 21 (d 8 and 9: d > 8); hp_max 12 with hp 8 and 7
// (12 / 3 = 4 < d 4 and 5); 14 with 10 and 9 (14 / 3 truncated 4); hp above hp_max: 0, 1, 0, 1, 0,
// 1, 0.
UTEST(ai_move, CB_1_badly_hurt)
{
    static const int rows[7][3] = {{30, 22, 0}, {30, 21, 1}, {12, 8, 0}, {12, 7, 1},
                                   {14, 10, 0}, {14, 9, 1},  {30, 40, 0}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.hp_max = (int16_t)rows[k][0];
        c.hp = (int16_t)rows[k][1];
        EXPECT_EQ(N(rows[k][2]), N(char_badly_hurt(&c)));
    }
}

// CD-1: char_has_disabling_attack: flags_b 1, flags_a 20h, flags_c 40h, flags_c 2000h alone: 1;
// none: 0; the neighbouring bits (flags_b 2, flags_a 10h, flags_c 20h and 1000h) and the second
// slot's bits: 0.
UTEST(ai_move, CD_1_disabling)
{
    for (int k = 0; k < 10; k++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        ATTACK *a = &c.attacks[0];
        switch (k) {
        case 0:
            a->flags_b = 1;
            break;
        case 1:
            a->flags_a = 0x20;
            break;
        case 2:
            a->flags_c = 0x40;
            break;
        case 3:
            a->flags_c = 0x2000;
            break;
        case 4:
            break;
        case 5:
            a->flags_b = 2;
            break;
        case 6:
            a->flags_a = 0x10;
            break;
        case 7:
            a->flags_c = 0x20;
            break;
        case 8:
            a->flags_c = 0x1000;
            break;
        default:
            c.attacks[1].flags_b = 1;
            c.attacks[1].flags_c = 0x2040;
            break;
        }
        EXPECT_EQ(N(k < 4 ? 1 : 0), N(char_has_disabling_attack(&c)));
    }
}

// CC-1: ai_cloud_at at the active figure's cell: none 0; 39h there 1; 3Ah only 1; 39h one cell
// over 0; 39h there on level 2: 0.
UTEST(ai_move, CC_1_cloud)
{
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("cc1"));
        if (k == 1) {
            cloud(AX, AY, 0x39, 1);
        } else if (k == 2) {
            cloud(AX, AY, 0x3A, 1);
        } else if (k == 3) {
            cloud(AX + 1, AY, 0x39, 1);
        } else if (k == 4) {
            cloud(AX, AY, 0x39, 2);
        }
        FIGURE_POS p = figs[0].pos;
        EXPECT_EQ(N(k == 1 || k == 2 ? 1 : 0), N(ai_cloud_at(&g_otc, &p)));
    }
}

// --------------------------------------------------------------------------- GS: the scatter

// GS-1: ai_goal_scatter on a local stream from seeds 0-199 for each door_side 1-4: the model's
// draws (rand(8) until none of the side's three, g_ai_door_exclude {0,1,2}, {4,5,6}, {2,3,4},
// {0,7,6}) and offset; the local stream after that many draws; g_rand untouched. Across the rows
// every offset met, and a call taking three draws or more.
UTEST(ai_move, GS_1_scatter)
{
    static const int excluded[4][3] = {{0, 1, 2}, {4, 5, 6}, {2, 3, 4}, {0, 7, 6}};
    static const int offset[8][2] = {{-8, -8}, {0, -8}, {8, -8}, {8, 0},
                                     {8, 8},   {0, 8},  {-8, 8}, {-8, 0}};
    ASSERT_TRUE(big("gs1"));
    bool met[8] = {false};
    int most = 0;
    brand_srand(&g_rand, 999);
    for (int side = 1; side <= 4; side++) {
        for (uint32_t seed = 0; seed < 200; seed++) {
            uint32_t m = seed;
            int draws = 0;
            int d = 0;
            do {
                d = (int32_t)m_draw(&m) * 8 / 0x8000;
                draws++;
            } while (d == excluded[side - 1][0] || d == excluded[side - 1][1] ||
                     d == excluded[side - 1][2]);
            BorlandRand r;
            brand_srand(&r, (uint16_t)seed);
            int16_t x = 30;
            int16_t y = 31;
            ai_goal_scatter(&g_otc, &x, &y, (int16_t)side, &r);
            EXPECT_EQ(N(30 + offset[d][0]), N(x));
            EXPECT_EQ(N(31 + offset[d][1]), N(y));
            EXPECT_EQ(N(m_after(seed, draws)), N(r.seed));
            met[d] = true;
            most = draws > most ? draws : most;
        }
    }
    for (int d = 0; d < 8; d++) {
        EXPECT_TRUE(met[d]);
    }
    EXPECT_TRUE(most >= 3);
    EXPECT_EQ(N(999), N(g_rand.seed));
}

// ------------------------------------------------------------------- GF: ai_goal_find's search

// GF-1: mode 0 from (20, 20) (side 1): enemies (side 0) at 5, 3 and 4 cells in figure order, then
// a closer invisible one, a closer one on level 2 and a closer one of side 1: the distance-3 one,
// (20, 23). Then two at equal distance, (23, 20) and (20, 17): the first (strict <); and the last
// figure the closest: it. ai_door_side 0, no draw, nothing left allocated.
UTEST(ai_move, GF_1_nearest)
{
    int ok = 0;
    int16_t gx = 0;
    int16_t gy = 0;
    ASSERT_TRUE(big("gf1"));
    (void)fig_set(1, 0, 1, 1, 25, 20);
    (void)fig_set(2, 0, 2, 1, 20, 23);
    (void)fig_set(3, 0, 3, 1, 16, 20);
    fig_set(4, 0, 4, 1, 21, 20)->flags = 1;
    fig_set(5, 0, 5, 1, 20, 21)->pos.level = 2;
    (void)fig_set(6, 1, 6, 1, 19, 20);
    find(0, &gx, &gy, &ok);
    EXPECT_EQ(N(20), N(gx));
    EXPECT_EQ(N(23), N(gy));
    EXPECT_EQ(N(0), N(g_otc.ai_door_side));
    EXPECT_TRUE(ok);

    ASSERT_TRUE(big("gf1"));
    (void)fig_set(1, 0, 1, 1, 23, 20);
    (void)fig_set(2, 0, 2, 1, 20, 17);
    find(0, &gx, &gy, &ok);
    EXPECT_EQ(N(23), N(gx));
    EXPECT_EQ(N(20), N(gy));
    EXPECT_TRUE(ok);
    (void)fig_set(3, 0, 3, 1, 22, 21);
    find(0, &gx, &gy, &ok);
    EXPECT_EQ(N(22), N(gx));
    EXPECT_EQ(N(21), N(gy));
    EXPECT_TRUE(ok);
}

// GF-2: mode 0 with an enemy at (23, 20) in area 2 (own area 1): cells[2] (cell (2, 0)) with flag
// 4: taken; cleared while the enemy's own cell keeps flag 4: skipped (GD-1.0.1 §13, kept).
UTEST(ai_move, GF_2_area)
{
    for (int k = 0; k < 2; k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf2"));
        (void)fig_set(1, 0, 1, 1, 23, 20);
        cell(23, 20)->area = 2;
        if (k == 1) {
            cell(2, 0)->flags = 0;
        }
        find(0, &gx, &gy, &ok);
        EXPECT_EQ(N(k == 0 ? 23 : -1), N(gx));
        EXPECT_EQ(N(k == 0 ? 20 : 0), N(gy));
        EXPECT_TRUE(ok);
    }
}

// GF-3: a nearer enemy at (22, 20) alive 1, able 0, a farther one at (26, 20): mode 4 the farther,
// mode 0 the nearer.
UTEST(ai_move, GF_3_able)
{
    for (int16_t mode = 0; mode <= 4; mode = (int16_t)(mode + 4)) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf3"));
        fig_set(1, 0, 1, 1, 22, 20)->able = 0;
        (void)fig_set(2, 0, 2, 1, 26, 20);
        find(mode, &gx, &gy, &ok);
        EXPECT_EQ(N(mode == 4 ? 26 : 22), N(gx));
        EXPECT_TRUE(ok);
    }
}

// GF-4: mode 3 (side 1): figure 1 (E1) unhurt at (24, 20); figure 2 of three members (E2-E4) at
// (26, 20) whose last alone is hurt (hp 10 of 60); an enemy figure hurt at (21, 20); the active
// E0 hurt: the active figure itself, (20, 20); E0 unhurt: (26, 20). Every member copy freed.
UTEST(ai_move, GF_4_hurt)
{
    for (int k = 0; k < 2; k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf4"));
        CHARACTER c = rec_of(1, 4);
        c.hp = 10;
        ASSERT_TRUE(rec_put(1, 4, &c));
        c = rec_of(0, 9);
        c.hp = 10;
        ASSERT_TRUE(rec_put(0, 9, &c));
        if (k == 0) {
            c = rec_of(1, 0);
            c.hp = 10;
            ASSERT_TRUE(rec_put(1, 0, &c));
        }
        (void)fig_set(1, 1, 1, 1, 24, 20);
        (void)fig_set(2, 1, 2, 3, 26, 20);
        (void)fig_set(3, 0, 9, 1, 21, 20);
        find(3, &gx, &gy, &ok);
        EXPECT_EQ(N(k == 0 ? 20 : 26), N(gx));
        EXPECT_EQ(N(20), N(gy));
        EXPECT_TRUE(ok);
    }
}

// GF-5: each mode with nothing to find (no other figure, no door, every cell of the 18 rings
// clouded with 39h): x -1, y 0 (AD-12 (d), #331's line), ai_door_side 0 from 200.
UTEST(ai_move, GF_5_none)
{
    ASSERT_TRUE(big("gf5"));
    int n = 0;
    for (int y = AY - 18; y <= AY + 19; y++) {
        for (int x = AX - 18; x <= AX + 19; x++) {
            effects_block[n] = (COMBAT_EFFECT){(int16_t)x, (int16_t)y, 0x39, 5, 1};
            n++;
        }
    }
    g_otc.effect_count = (int16_t)n;
    for (int16_t mode = 0; mode <= 4; mode++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        find(mode, &gx, &gy, &ok);
        EXPECT_EQ(N(-1), N(gx));
        EXPECT_EQ(N(0), N(gy));
        EXPECT_EQ(N(0), N(g_otc.ai_door_side));
        EXPECT_TRUE(ok);
    }
}

// GF-6: mode 1 around (20, 20): a door on ring 1 above (20, 19), right (22, 20), below (21, 22),
// left (19, 21): one beyond it, outward, side 2, 4, 1, 3; at (21, 19), the top row's last: (21,
// 18), 2; at (22, 19), one past the corner, the right column's first: (23, 19), 4; two doors on
// ring 1, (21, 22) and (22, 20): the first walked, (23, 20), 4; a door on ring 18 only, (30, 2):
// (30, 1), 2; on ring 19 only, (30, 1): none; at the last cell walked, (19, 20): (18, 20), 3.
UTEST(ai_move, GF_6_doors)
{
    typedef struct Row {
        int dx, dy, dx2, dy2, gx, gy, side;
    } Row;
    static const Row rows[10] = {{20, 19, -1, -1, 20, 18, 2}, {22, 20, -1, -1, 23, 20, 4},
                                 {21, 22, -1, -1, 21, 23, 1}, {19, 21, -1, -1, 18, 21, 3},
                                 {21, 19, -1, -1, 21, 18, 2}, {22, 19, -1, -1, 23, 19, 4},
                                 {21, 22, 22, 20, 23, 20, 4}, {30, 2, -1, -1, 30, 1, 2},
                                 {30, 1, -1, -1, -1, 0, 0},   {19, 20, -1, -1, 18, 20, 3}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf6"));
        cell(rows[k].dx, rows[k].dy)->flags = 0x06;
        if (rows[k].dx2 >= 0) {
            cell(rows[k].dx2, rows[k].dy2)->flags = 0x06;
        }
        find(1, &gx, &gy, &ok);
        EXPECT_EQ(N(rows[k].gx), N(gx));
        EXPECT_EQ(N(rows[k].gy), N(gy));
        EXPECT_EQ(N(rows[k].side), N(g_otc.ai_door_side));
        EXPECT_TRUE(ok);
    }
}

// GF-7: mode 2 around (20, 20): ring 1 clouded (39h, level 1) but one cell: (20, 19) on the top
// row: (20, 11); (22, 20), the right column's second (k 1): x 22 + 8 x (3 - 1), (38, 20); (21,
// 22) on the bottom row: (21, 30); (19, 21) on the left column: (11, 21); (22, 19), the right
// column's first (k 0): (46, 19). Every cell of the 18 rings clouded: -1. The clouds on level 2
// while the shown level is 1: the first cell, (19, 11); the shown level 2 with ring 1 clouded on 2
// but (20, 19), and level 1 all clouded: (20, 11) (s->level, not the figure's: GD-1.0.1 §13).
UTEST(ai_move, GF_7_clear)
{
    static const int free_cell[5][4] = {
        {20, 19, 20, 11}, {22, 20, 38, 20}, {21, 22, 21, 30}, {19, 21, 11, 21}, {22, 19, 46, 19}};
    int ring[12][2];
    int n = ring_walk(1, AX, AY, ring);
    ASSERT_EQ(12, n);
    for (int k = 0; k < 5; k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf7"));
        for (int i = 0; i < n; i++) {
            if (ring[i][0] != free_cell[k][0] || ring[i][1] != free_cell[k][1]) {
                cloud(ring[i][0], ring[i][1], i % 2 == 0 ? 0x39 : 0x3A, 1);
            }
        }
        find(2, &gx, &gy, &ok);
        EXPECT_EQ(N(free_cell[k][2]), N(gx));
        EXPECT_EQ(N(free_cell[k][3]), N(gy));
        EXPECT_TRUE(ok);
    }
    for (int k = 0; k < 2; k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(big("gf7"));
        for (int i = 0; i < n; i++) {
            cloud(ring[i][0], ring[i][1], 0x39, k == 0 ? 2 : 1);
            if (k == 1 && (ring[i][0] != 20 || ring[i][1] != 19)) {
                cloud(ring[i][0], ring[i][1], 0x39, 2);
            }
        }
        g_otc.level = (int16_t)(k == 0 ? 1 : 2);
        find(2, &gx, &gy, &ok);
        EXPECT_EQ(N(k == 0 ? 19 : 20), N(gx));
        EXPECT_EQ(N(11), N(gy));
        EXPECT_TRUE(ok);
    }
}

// GF-7 (b): every cell of the 18 rings clouded (3Ah): -1, 0.
UTEST(ai_move, GF_7_all_clouded)
{
    ASSERT_TRUE(big("gf7b"));
    int n = 0;
    for (int y = AY - 18; y <= AY + 19; y++) {
        for (int x = AX - 18; x <= AX + 19; x++) {
            effects_block[n] = (COMBAT_EFFECT){(int16_t)x, (int16_t)y, 0x3A, 5, 1};
            n++;
        }
    }
    g_otc.effect_count = (int16_t)n;
    int ok = 0;
    int16_t gx = 0;
    int16_t gy = 0;
    find(2, &gx, &gy, &ok);
    EXPECT_EQ(N(-1), N(gx));
    EXPECT_EQ(N(0), N(gy));
    EXPECT_TRUE(ok);
}

// GF-8: GD-1.0.1 PD-93 (AC-31): mode 1 on a door-less 16 x 16 level, the figure at (8, 5), five
// cells from the top: the rings leave the cells from ring 6; x -1 after 18 rings, no fatal, no
// read outside the block (AddressSanitizer), ai_door_side 0, no draw; twice alike.
UTEST(ai_move, GF_8_pd93_none)
{
    for (int run = 0; run < 2; run++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(scene("gf8", SMALL, SMALL, 8, 5));
        find(1, &gx, &gy, &ok);
        EXPECT_EQ(N(-1), N(gx));
        EXPECT_EQ(N(0), N(gy));
        EXPECT_EQ(N(0), N(g_otc.ai_door_side));
        EXPECT_TRUE(ok);
    }
}

// GF-9: GD-1.0.1 PD-93: the 16 x 16 level, the figure at (8, 5), one door at (10, 12), on ring
// 6's bottom row: ring 6's top row (y -1) and the right column's first cell (15, -1) lie outside
// the cells and read as no door; the walk goes on to the door: (10, 13), side 1, no fatal.
UTEST(ai_move, GF_9_pd93_after_outside)
{
    int ring[52][2];
    int n = ring_walk(6, 8, 5, ring);
    int outside = 0;
    int door_at = -1;
    for (int i = 0; i < n; i++) {
        long idx = ring[i][0] + 16L * ring[i][1];
        if (idx < 0 || idx >= 256) {
            outside += door_at < 0 ? 1 : 0;
        }
        if (ring[i][0] == 10 && ring[i][1] == 12 && door_at < 0) {
            door_at = i;
        }
    }
    ASSERT_TRUE(door_at > 0);
    ASSERT_TRUE(outside >= 13);
    int ok = 0;
    int16_t gx = 0;
    int16_t gy = 0;
    ASSERT_TRUE(scene("gf9", SMALL, SMALL, 8, 5));
    cell(10, 12)->flags = 0x06;
    find(1, &gx, &gy, &ok);
    EXPECT_EQ(N(10), N(gx));
    EXPECT_EQ(N(13), N(gy));
    EXPECT_EQ(N(1), N(g_otc.ai_door_side));
    EXPECT_TRUE(ok);
}

// GF-10: GD-1.0.1 PD-93 at the index's bounds on the 16 x 16 level. The figure at (1, 9): ring 9's
// top row walks (-1, 0), index -1, not read, then (0, 0), index 0, a door: (0, -1), side 2. The
// figure at (10, 9): ring 5's bottom row walks (16, 15), index 256, not read, then (15, 15), index
// 255, a door: (15, 16), side 1. The figure at (5, 8), a door at (15, 9), the right end of row 9:
// ring 6's left column (x -1) wraps onto it from (-1, 10), index 159, read as the original's: the
// goal from the ring's own x - 1, (-2, 10), side 3. None fatal, no read outside the block.
UTEST(ai_move, GF_10_pd93_bounds)
{
    static const int rows[3][7] = {
        {1, 9, 0, 0, 0, -1, 2}, {10, 9, 15, 15, 15, 16, 1}, {5, 8, 15, 9, -2, 10, 3}};
    for (int k = 0; k < 3; k++) {
        int ok = 0;
        int16_t gx = 0;
        int16_t gy = 0;
        ASSERT_TRUE(scene("gf10", SMALL, SMALL, rows[k][0], rows[k][1]));
        cell(rows[k][2], rows[k][3])->flags = 0x06;
        find(1, &gx, &gy, &ok);
        EXPECT_EQ(N(rows[k][4]), N(gx));
        EXPECT_EQ(N(rows[k][5]), N(gy));
        EXPECT_EQ(N(rows[k][6]), N(g_otc.ai_door_side));
        EXPECT_TRUE(ok);
    }
}

// ------------------------------------------------------------------ PB: ai_path_build's paths

// Path build on g_otc (range, undo, ai_door_side preset), no draw expected unless draws given:
// the stream after draws draws from 4321; the active figure's position and facing unchanged;
// moves = undo after; ai_door_side 0; nothing left allocated.
static bool build(int16_t gx, int16_t gy, int16_t mode, int draws)
{
    FIGURE_POS before = *g_otc.active_pos;
    brand_srand(&g_rand, 4321);
    size_t live = mem_test_live();
    ai_path_build(gx, gy, mode);
    bool ok = live == mem_test_live() && g_rand.seed == m_after(4321, draws) &&
              memcmp(&before, g_otc.active_pos, sizeof before) == 0 &&
              g_otc.moves == g_otc.undo_moves && g_otc.ai_door_side == 0;
    if (!ok) {
        fprintf(stderr, "build kept: seed %u moves %d door %d\n", (unsigned)g_rand.seed,
                g_otc.moves, g_otc.ai_door_side);
    }
    return ok;
}

// PB-1: mode 1, range 0, undo 0 on the free field, goals in the eight classes and on the axes, and
// a goal two classes apart (NE, then E): the model's codes (each branch's first: N0 S1 W2 E3 NE4
// NW5 SE6 SW7), ending at the goal.
UTEST(ai_move, PB_1_free)
{
    static const int goals[9][2] = {{20, 16}, {20, 23}, {17, 20}, {23, 20}, {22, 18},
                                    {18, 18}, {22, 22}, {18, 22}, {23, 18}};
    for (size_t k = 0; k < COUNT(goals); k++) {
        ASSERT_TRUE(big("pb1"));
        g_otc.undo_moves = 0;
        uint8_t codes[24];
        int n = path_model(AX, AY, goals[k][0], goals[k][1], 1, 0, 0, codes);
        ASSERT_TRUE(n > 0);
        EXPECT_TRUE(build((int16_t)goals[k][0], (int16_t)goals[k][1], 1, 0));
        EXPECT_TRUE(path_is(codes, n));
        int ex = 0;
        int ey = 0;
        path_end_cell(AX, AY, &ex, &ey);
        EXPECT_EQ(N(goals[k][0]), N(ex));
        EXPECT_EQ(N(goals[k][1]), N(ey));
    }
}

// PB-2: the NW branch toward (17, 17), undo 1: the NW cell (19, 19) a wall: N (0); NW and N walls:
// W (2); all three: length 0. A figure of side 1 (our own), then of side 0 (an enemy), on (19,
// 19): N each (the step check's 1 and 2).
UTEST(ai_move, PB_2_refused)
{
    static const int walls[3][2] = {{19, 19}, {20, 19}, {19, 20}};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("pb2"));
        g_otc.undo_moves = 1;
        if (k < 3) {
            for (int w = 0; w <= k; w++) {
                cell(walls[w][0], walls[w][1])->flags = 0x05;
            }
        } else {
            (void)fig_set(1, (uint8_t)(k == 3 ? 1 : 0), 1, 1, 19, 19);
        }
        EXPECT_TRUE(build(17, 17, 1, 0));
        const uint8_t want[5] = {0, 2, 0, 0, 0};
        EXPECT_EQ(N(k == 2 ? 0 : 1), N(g_otc.ai_path_len));
        if (k != 2) {
            EXPECT_EQ(N(want[k]), N(g_otc.ai_path[0]));
        }
    }
}

// PB-3: clouds, undo 1. Toward (20, 15) with a cloud on N's cell (20, 19): ai bit 1 clear: NW (5);
// set: N (0). The NE branch toward (23, 17) with NE's (21, 19) and E's (21, 20) cells walls, N the
// only open step: a cloud at (20, 19), N's own cell: N taken (0); at (22, 19), where the N option
// tests: refused, length 0 (GD-1.0.1 §13, kept).
UTEST(ai_move, PB_3_clouds)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(big("pb3"));
        g_otc.undo_moves = 1;
        if (k < 2) {
            cloud(20, 19, 0x39, 1);
            if (k == 1) {
                g_otc.active->ai = (uint8_t)(g_otc.active->ai | 2);
            }
            EXPECT_TRUE(build(20, 15, 1, 0));
            EXPECT_EQ(N(1), N(g_otc.ai_path_len));
            EXPECT_EQ(N(k == 0 ? 5 : 0), N(g_otc.ai_path[0]));
        } else {
            cell(21, 19)->flags = 0x05;
            cell(21, 20)->flags = 0x05;
            cloud(k == 2 ? 20 : 22, 19, 0x3A, 1);
            EXPECT_TRUE(build(23, 17, 1, 0));
            EXPECT_EQ(N(k == 2 ? 1 : 0), N(g_otc.ai_path_len));
            if (k == 2) {
                EXPECT_EQ(N(0), N(g_otc.ai_path[0]));
            }
        }
    }
}

// PB-4: the length's limits on a long free field, the figure at (3, 20) toward (40, 20) (E): undo
// 3, 23, 24, 25 and 0: 3, 23, 24, 24, 24, moves = undo after. Phase 1 with moves 2 and undo 6:
// each step check costs a move, so the third finds none: 2, moves 6 after.
UTEST(ai_move, PB_4_lengths)
{
    static const int undo[5] = {3, 23, 24, 25, 0};
    static const int want[5] = {3, 23, 24, 24, 24};
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(scene("pb4", BIG, BIG, 3, 20));
        g_otc.undo_moves = (int16_t)(k < 5 ? undo[k] : 6);
        if (k == 5) {
            g_otc.phase = 1;
            g_otc.moves = 2;
        }
        EXPECT_TRUE(build(40, 20, 1, 0));
        EXPECT_EQ(N(k < 5 ? want[k] : 2), N(g_otc.ai_path_len));
        for (int i = 0; i < g_otc.ai_path_len; i++) {
            EXPECT_EQ(N(3), N(g_otc.ai_path[i]));
        }
    }
}

// PB-5: the range test, ai_door_side 0, undo 0. Mode 1 toward (25, 20): range 5 (|dx| = range):
// length 0; range 4: steps to within 4, one E. Mode 0 (keep away) from (22, 20): range 3 (2 =
// range - 1): steps away (W) to 3 off, one; range 2 (|dx| = range): length 0.
UTEST(ai_move, PB_5_range)
{
    static const int rows[4][4] = {{25, 1, 5, 0}, {25, 1, 4, 1}, {22, 0, 3, 1}, {22, 0, 2, 0}};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(big("pb5"));
        g_otc.undo_moves = 0;
        g_otc.ai_item.range[0] = (int16_t)rows[k][2];
        uint8_t codes[24];
        int n = path_model(AX, AY, rows[k][0], AY, rows[k][1], rows[k][2], 0, codes);
        EXPECT_EQ(N(rows[k][3]), N(n));
        EXPECT_TRUE(build((int16_t)rows[k][0], AY, (int16_t)rows[k][1], 0));
        EXPECT_TRUE(path_is(codes, n));
        if (n == 1) {
            EXPECT_EQ(N(rows[k][1] == 1 ? 3 : 2), N(codes[0]));
        }
    }
}

// PB-6: ai_door_side, range 0, undo 0. Side 2 toward (20, 18), two cells up: no range test; a
// step N, then within a cell: ai_goal_scatter's draws (the model's rand(8) outside {4, 5, 6}), the
// aim moved by its offset, side 200, the path on to it; side 0 after. Toward (20, 19), within a
// cell at once: the scatter first, then the path to the moved aim. Side 200 toward (20, 19): no
// scatter, no draw, one step N to the aim.
UTEST(ai_move, PB_6_door_side)
{
    static const int offset[8][2] = {{-8, -8}, {0, -8}, {8, -8}, {8, 0},
                                     {8, 8},   {0, 8},  {-8, 8}, {-8, 0}};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(big("pb6"));
        g_otc.undo_moves = 0;
        g_otc.ai_door_side = (int16_t)(k < 2 ? 2 : 200);
        int aim_y = k == 0 ? 18 : 19;
        uint32_t m = 4321;
        int draws = 0;
        int d = 0;
        if (k < 2) {
            do {
                d = (int32_t)m_draw(&m) * 8 / 0x8000;
                draws++;
            } while (d == 4 || d == 5 || d == 6);
        }
        FIGURE_POS before = *g_otc.active_pos;
        brand_srand(&g_rand, 4321);
        size_t live = mem_test_live();
        ai_path_build(20, (int16_t)aim_y, 1);
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(m_after(4321, draws)), N(g_rand.seed));
        EXPECT_EQ(0, memcmp(&before, g_otc.active_pos, sizeof before));
        EXPECT_EQ(N(0), N(g_otc.ai_door_side));
        int want_x = k < 2 ? 20 + offset[d][0] : 20;
        int want_y = k < 2 ? aim_y + offset[d][1] : 19;
        int ex = 0;
        int ey = 0;
        path_end_cell(AX, AY, &ex, &ey);
        EXPECT_EQ(N(want_x), N(ex));
        EXPECT_EQ(N(want_y), N(ey));
        if (k == 0) {
            EXPECT_EQ(N(0), N(g_otc.ai_path[0]));
        }
        int dist_x = abs(want_x - AX);
        int dist_y = abs(want_y - AY);
        int steps = dist_x > dist_y ? dist_x : dist_y;
        EXPECT_EQ(N(k == 2 ? 1 : steps), N(g_otc.ai_path_len));
    }
}

// PB-7: [DR-1.0.1 #326] (a) mode 0 (keep away) from (20, 23), range 6, undo 0: the aim the
// mirror (20, 17), the model's steps N. (b) ai_door_side 99 (DOOR_SIDE_LIMIT, not below it) toward
// (20, 19): no scatter, no draw, one step N to the aim. (c) PB-6's second row on a seed whose
// scatter draws 1 first: the aim moved by (0, -8) to (20, 11), every step N.
UTEST(ai_move, PB_7_ends)
{
    ASSERT_TRUE(big("pb7a"));
    g_otc.undo_moves = 0;
    g_otc.ai_item.range[0] = 6;
    uint8_t codes[24];
    int n = path_model(AX, AY, AX, AY + 3, 0, 6, 0, codes);
    EXPECT_EQ(N(3), N(n));
    EXPECT_TRUE(build(AX, AY + 3, 0, 0));
    EXPECT_TRUE(path_is(codes, n));
    for (int i = 0; i < n; i++) {
        EXPECT_EQ(N(0), N(codes[i]));
    }

    ASSERT_TRUE(big("pb7b"));
    g_otc.undo_moves = 0;
    g_otc.ai_door_side = 99;
    EXPECT_TRUE(build(20, 19, 1, 0));
    EXPECT_EQ(N(1), N(g_otc.ai_path_len));
    EXPECT_EQ(N(0), N(g_otc.ai_path[0]));

    uint16_t seed = 0;
    for (uint16_t k = 1; k < 2000 && seed == 0; k++) {
        uint32_t m = k;
        int d = 0;
        do {
            d = (int32_t)m_draw(&m) * 8 / 0x8000;
        } while (d == 4 || d == 5 || d == 6);
        seed = d == 1 ? k : 0;
    }
    ASSERT_TRUE(seed != 0);
    ASSERT_TRUE(big("pb7c"));
    g_otc.undo_moves = 0;
    g_otc.ai_door_side = 2;
    brand_srand(&g_rand, seed);
    ai_path_build(20, 19, 1);
    EXPECT_EQ(N(9), N(g_otc.ai_path_len));
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(N(0), N(g_otc.ai_path[i]));
    }
    EXPECT_EQ(N(0), N(g_otc.ai_door_side));
}

// ------------------------------------------------------------------ PS: ai_path_step's steps

// PS-1: a path N, SE, W, E, NE, NW, SW from (20, 20), one call each: the position by the code's
// step, the facing 0, 1, 2, 3, 0, 0, 1, the step + 1 and moves - 1; no stub, no draw.
UTEST(ai_move, PS_1_steps)
{
    static const uint8_t path[7] = {0, 6, 2, 3, 4, 5, 7};
    static const uint8_t facing[7] = {0, 1, 2, 3, 0, 0, 1};
    ASSERT_TRUE(big("ps1"));
    memcpy(g_otc.ai_path, path, sizeof path);
    g_otc.ai_path_len = 7;
    g_otc.ai_path_step = 0;
    g_otc.moves = 10;
    brand_srand(&g_rand, 4321);
    int x = AX;
    int y = AY;
    for (int i = 0; i < 7; i++) {
        size_t live = mem_test_live();
        ai_path_step();
        x += code_step[path[i]][0];
        y += code_step[path[i]][1];
        EXPECT_EQ(N(x), N(g_otc.active_pos->x));
        EXPECT_EQ(N(y), N(g_otc.active_pos->y));
        EXPECT_EQ(N(facing[i]), N(g_otc.active_pos->facing));
        EXPECT_EQ(N(i + 1), N(g_otc.ai_path_step));
        EXPECT_EQ(N(10 - i - 1), N(g_otc.moves));
        EXPECT_EQ(N(live), N(mem_test_live()));
    }
    ai_path_step();
    EXPECT_EQ(N(x), N(g_otc.active_pos->x));
    EXPECT_EQ(N(7), N(g_otc.ai_path_step));
    EXPECT_EQ(N(3), N(g_otc.moves));
    EXPECT_EQ(N(4321), N(g_rand.seed));
}

// PS-2: a path E, E (length 2): step 1: a step; step 2: none. Step 3 of length 2 with stairs (8)
// under the figure: no step, step = length 2 (the stairs test runs always). From step 0 with an
// enemy (side 0) at (22, 20), adjacent after the step: ai bit 2: step 2 (the path ends),
// adjacent_x/_y (22, 20); tactic 3: the same; ai bit 2 without the enemy: step 1.
UTEST(ai_move, PS_2_ends)
{
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(big("ps2"));
        g_otc.ai_path[0] = 3;
        g_otc.ai_path[1] = 3;
        g_otc.ai_path_len = 2;
        g_otc.ai_path_step = (uint8_t)(k == 0 ? 1 : k == 1 ? 2 : k == 2 ? 3 : 0);
        if (k == 2) {
            cell(AX, AY)->flags = 0x0C;
        }
        if (k == 3 || k == 5) {
            g_otc.active->ai = (uint8_t)(g_otc.active->ai | 4);
        }
        if (k == 4) {
            g_otc.ai_tactic = 3;
        }
        if (k == 3 || k == 4) {
            (void)fig_set(1, 0, 1, 1, AX + 2, AY);
        }
        ai_path_step();
        static const int want_step[6] = {2, 2, 2, 2, 2, 1};
        static const int want_x[6] = {AX + 1, AX, AX, AX + 1, AX + 1, AX + 1};
        EXPECT_EQ(N(want_step[k]), N(g_otc.ai_path_step));
        EXPECT_EQ(N(want_x[k]), N(g_otc.active_pos->x));
        if (k == 3 || k == 4) {
            EXPECT_EQ(N(AX + 2), N(g_otc.adjacent_x));
            EXPECT_EQ(N(AY), N(g_otc.adjacent_y));
        }
    }
}

// ------------------------------------------------------------------ MP: ai_move_plan's goals

// MP-1: GD-1.0.1 PD-33 (AC-31): ai bit 1 clear on a 39h cloud at (20, 20), then a 3Ah one; the
// condition 0, 8 and 0Dh; range 3 and 30; undo 6; an enemy at (24, 20) and an action of 4 that
// would draw: mode 2's goal dropped, tactic 3, ai_state 4, adjacent (condition, 0), the path in
// mode 0 from it: length 0 at range 3, the model's path away at 30; no draw; each twice alike.
UTEST(ai_move, MP_1_pd33)
{
    static const uint8_t conds[3] = {0, 8, 0x0D};
    for (int kind = 0; kind < 2; kind++) {
        for (int c = 0; c < 3; c++) {
            for (int range = 3; range <= 30; range += 27) {
                uint8_t first[24];
                int first_len = -1;
                for (int run = 0; run < 2; run++) {
                    ASSERT_TRUE(big("mp1"));
                    // [DR-1.0.1 #326] A door side left over: mode 2's search clears it, so the
                    // range test holds.
                    g_otc.ai_door_side = 200;
                    cloud(AX, AY, (uint8_t)(kind == 0 ? 0x39 : 0x3A), 1);
                    (void)fig_set(1, 0, 1, 1, 24, 20);
                    g_otc.ai_action = 4;
                    g_otc.ai_item.range[0] = (int16_t)range;
                    brand_srand(&g_rand, 4321);
                    size_t live = mem_test_live();
                    ai_move_plan(conds[c]);
                    EXPECT_EQ(N(live), N(mem_test_live()));
                    EXPECT_EQ(N(4321), N(g_rand.seed));
                    EXPECT_EQ(N(3), N(g_otc.ai_tactic));
                    EXPECT_EQ(N(4), N(g_otc.ai_state));
                    EXPECT_EQ(N(conds[c]), N(g_otc.adjacent_x));
                    EXPECT_EQ(N(0), N(g_otc.adjacent_y));
                    uint8_t codes[24];
                    int n = path_model(AX, AY, conds[c], 0, 0, range, 6, codes);
                    EXPECT_EQ(N(range == 3 ? 0 : 6), N(n));
                    EXPECT_TRUE(path_is(codes, n));
                    if (run == 0) {
                        first_len = g_otc.ai_path_len;
                        memcpy(first, g_otc.ai_path, sizeof first);
                    } else {
                        EXPECT_EQ(N(first_len), N(g_otc.ai_path_len));
                        EXPECT_EQ(0, memcmp(first, g_otc.ai_path, sizeof first));
                    }
                }
            }
        }
    }
}

// MP-2: the other side of PD-33's condition: ai bit 1 set on a 39h cloud, and no cloud: mode 0's
// search, adjacent the enemy at (24, 20), tactic and ai_state untouched, the path toward it (mode
// 1, range 1, undo 6): three steps E.
UTEST(ai_move, MP_2_no_flight)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(big("mp2"));
        if (k == 0) {
            cloud(AX, AY, 0x39, 1);
            g_otc.active->ai = (uint8_t)(g_otc.active->ai | 2);
        }
        (void)fig_set(1, 0, 1, 1, 24, 20);
        g_otc.ai_item.range[0] = 1;
        brand_srand(&g_rand, 4321);
        ai_move_plan(0);
        EXPECT_EQ(N(4321), N(g_rand.seed));
        EXPECT_EQ(N(24), N(g_otc.adjacent_x));
        EXPECT_EQ(N(20), N(g_otc.adjacent_y));
        EXPECT_EQ(N(0), N(g_otc.ai_tactic));
        EXPECT_EQ(N(0), N(g_otc.ai_state));
        uint8_t codes[24];
        int n = path_model(AX, AY, 24, 20, 1, 1, 6, codes);
        EXPECT_EQ(N(3), N(n));
        EXPECT_TRUE(path_is(codes, n));
    }
}

// MP-3: the search's mode, an ally (E1) hurt at (24, 20), an enemy unable (alive 1, able 0) at
// (22, 20) and an able one at (26, 20): action 3: mode 3, (24, 20), no draw; action 4 with a draw
// of rand(100) 49: mode 3, one draw; 50: mode 0, the unable enemy (22, 20), one draw; action 0 with
// flags_c 40h in the active's first attack: mode 4, (26, 20); without: mode 0, (22, 20).
UTEST(ai_move, MP_3_modes)
{
    static const Q q49[1] = {{100, 49, 49}};
    static const Q q50[1] = {{100, 50, 50}};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("mp3"));
        CHARACTER c = rec_of(1, 1);
        c.hp = 10;
        ASSERT_TRUE(rec_put(1, 1, &c));
        (void)fig_set(1, 1, 1, 1, 24, 20);
        fig_set(2, 0, 2, 1, 22, 20)->able = 0;
        (void)fig_set(3, 0, 3, 1, 26, 20);
        g_otc.ai_item.range[0] = 1;
        uint16_t seed = 4321;
        int draws = 0;
        g_otc.ai_action = (uint8_t)(k == 0 ? 3 : k <= 2 ? 4 : 0);
        if (k == 1 || k == 2) {
            seed = seed_q(k == 1 ? q49 : q50, 1);
            draws = 1;
        }
        if (k == 3) {
            g_otc.active->attacks[0].flags_c = 0x40;
        }
        brand_srand(&g_rand, seed);
        ai_move_plan(0);
        static const int want_x[5] = {24, 24, 22, 26, 22};
        EXPECT_EQ(N(want_x[k]), N(g_otc.adjacent_x));
        EXPECT_EQ(N(20), N(g_otc.adjacent_y));
        EXPECT_EQ(N(m_after(seed, draws)), N(g_rand.seed));
    }
}

// MP-4: the goal's distance, an enemy at (23, 24) (isqrt(3^2 + 4^2) = 5), undo 6: range 5: mode 1
// (5 < 5 fails), within range at once: length 0; range 6: mode 0, away to 6 off on an axis: NW,
// NW; action 8 with range 5: mode 0: NW.
UTEST(ai_move, MP_4_distance)
{
    static const int rows[3][3] = {{5, 0, 0}, {6, 0, 2}, {5, 8, 1}};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(big("mp4"));
        (void)fig_set(1, 0, 1, 1, 23, 24);
        g_otc.ai_item.range[0] = (int16_t)rows[k][0];
        g_otc.ai_action = (uint8_t)rows[k][1];
        ai_move_plan(0);
        EXPECT_EQ(N(23), N(g_otc.adjacent_x));
        EXPECT_EQ(N(24), N(g_otc.adjacent_y));
        EXPECT_EQ(N(rows[k][2]), N(g_otc.ai_path_len));
        for (int i = 0; i < rows[k][2]; i++) {
            EXPECT_EQ(N(5), N(g_otc.ai_path[i]));
        }
    }
}

// MP-5: no enemy. A door at (20, 17), on ring 3, range 10, undo 2: tactic 3, ai_state 4, adjacent
// (20, 16), the path in mode 1 with ai_door_side set (no range test, though the goal lies within
// 10): N, N, no draw. No door, undo 6, the draws' signs 49 and 50: adjacent (20 + m, 20 - m')
// with m and m' rand(6), four draws; undo 0: (20, 20), four draws, length 0.
UTEST(ai_move, MP_5_door_and_random)
{
    ASSERT_TRUE(big("mp5"));
    cell(20, 17)->flags = 0x06;
    g_otc.ai_item.range[0] = 10;
    g_otc.undo_moves = 2;
    brand_srand(&g_rand, 4321);
    ai_move_plan(0);
    EXPECT_EQ(N(3), N(g_otc.ai_tactic));
    EXPECT_EQ(N(4), N(g_otc.ai_state));
    EXPECT_EQ(N(20), N(g_otc.adjacent_x));
    EXPECT_EQ(N(16), N(g_otc.adjacent_y));
    EXPECT_EQ(N(2), N(g_otc.ai_path_len));
    EXPECT_EQ(N(0), N(g_otc.ai_path[0]));
    EXPECT_EQ(N(0), N(g_otc.ai_path[1]));
    EXPECT_EQ(N(0), N(g_otc.ai_door_side));
    EXPECT_EQ(N(4321), N(g_rand.seed));

    static const Q q[4] = {{100, 49, 49}, {6, 1, 5}, {100, 50, 50}, {6, 1, 5}};
    uint16_t seed = seed_q(q, 4);
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(big("mp5"));
        g_otc.undo_moves = (int16_t)(k == 0 ? 6 : 0);
        brand_srand(&g_rand, seed);
        ai_move_plan(0);
        int m = k == 0 ? q_at(seed, 1, 6) : 0;
        int m2 = k == 0 ? q_at(seed, 3, 6) : 0;
        EXPECT_EQ(N(20 + m), N(g_otc.adjacent_x));
        EXPECT_EQ(N(20 - m2), N(g_otc.adjacent_y));
        EXPECT_EQ(N(m_after(seed, 4)), N(g_rand.seed));
        EXPECT_EQ(N(3), N(g_otc.ai_tactic));
        EXPECT_EQ(N(4), N(g_otc.ai_state));
        if (k == 1) {
            EXPECT_EQ(N(0), N(g_otc.ai_path_len));
        }
    }
}

// MP-6: GD-1.0.1 PD-93 (AC-31): ai_move_plan on GF-8's door-less 16 x 16 level, the figure at (8,
// 5), no enemy, undo 6: no fatal; mode 1's -1, then the random goal from four draws, the
// original's: adjacent (8 +- m, 5 +- m'); twice alike.
UTEST(ai_move, MP_6_pd93)
{
    int16_t first[2] = {0, 0};
    for (int run = 0; run < 2; run++) {
        ASSERT_TRUE(scene("mp6", SMALL, SMALL, 8, 5));
        brand_srand(&g_rand, 77);
        size_t live = mem_test_live();
        ai_move_plan(0);
        EXPECT_EQ(N(live), N(mem_test_live()));
        int sx = q_at(77, 0, 100) < 50 ? 1 : -1;
        int sy = q_at(77, 2, 100) < 50 ? 1 : -1;
        EXPECT_EQ(N(8 + sx * q_at(77, 1, 6)), N(g_otc.adjacent_x));
        EXPECT_EQ(N(5 + sy * q_at(77, 3, 6)), N(g_otc.adjacent_y));
        EXPECT_EQ(N(m_after(77, 4)), N(g_rand.seed));
        EXPECT_EQ(N(3), N(g_otc.ai_tactic));
        if (run == 0) {
            first[0] = g_otc.adjacent_x;
            first[1] = g_otc.adjacent_y;
        } else {
            EXPECT_EQ(N(first[0]), N(g_otc.adjacent_x));
            EXPECT_EQ(N(first[1]), N(g_otc.adjacent_y));
        }
    }
}

// ------------------------------------------------------------------ TT, FG: target and facing

// TT-1: ai_target_at (23, 20) from (20, 20): a wall (5) at (22, 20) between: 0, the target
// untouched; clear with no figure: 0; an enemy (BOARD.CRW record 1): 1, member 0's record ("M1")
// and its figure; a figure of the active's own side (E1): 1 (GD-1.0.1 §13, kept); an unconscious
// one (alive 0): 0. g_otc unchanged, no draw.
UTEST(ai_move, TT_1_target)
{
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("tt1"));
        if (k == 0) {
            cell(22, 20)->flags = 0x05;
        }
        if (k != 1) {
            FIGURE *f = fig_set(1, (uint8_t)(k == 3 ? 1 : 0), 1, 1, 23, 20);
            if (k == 4) {
                f->alive = 0;
                f->unconscious = 1;
            }
        }
        CHARACTER mark;
        CHARACTER *t = &mark;
        FIGURE *tf = NULL;
        brand_srand(&g_rand, 4321);
        size_t live = mem_test_live();
        int16_t r = ai_target_at(&g_otc, 23, 20, &t, &tf);
        EXPECT_EQ(N(k == 2 || k == 3 ? 1 : 0), N(r));
        if (r != 0) {
            ASSERT_TRUE(t != NULL && t != &mark);
            EXPECT_STREQ(k == 2 ? "M1" : "E1", t->name);
            EXPECT_TRUE(tf == &figs[1]);
            mem_free(t, NULL);
        } else {
            EXPECT_TRUE(t == &mark);
            EXPECT_TRUE(tf == NULL);
        }
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(4321), N(g_rand.seed));
    }
}

// The pixel (i % 24, i / 24) of icon slot 0's frame facing (the library's bytes, as deck.map's
// icon model reads them).
static uint8_t frame_pixel(int facing, int i)
{
    uint32_t off = (uint32_t)icons[0] | (uint32_t)icons[1] << 8;
    return icons[off + 4 + (size_t)facing * TILE + 9 + (size_t)i];
}

// FG-1: ai_face_goal toward N, S, W, E, NE, SE, SW, NW and the own cell: facings 0, 1, 2, 3, 0, 1,
// 1, 0, 1; the view redrawn from a cleared buffer with the active figure (icon slot 0, view (17,
// 17): its cell at (8 + 72, 7 + 72)) in its new facing's frame at the cell's middle pixel.
UTEST(ai_move, FG_1_face)
{
    static const int goal[9][2] = {{0, -3}, {0, 2},  {-4, 0},  {1, 0}, {2, -1},
                                   {1, 1},  {-1, 3}, {-2, -2}, {0, 0}};
    static const int facing[9] = {0, 1, 2, 3, 0, 1, 1, 0, 1};
    for (int k = 0; k < 9; k++) {
        ASSERT_TRUE(big("fg1"));
        g_otc.adjacent_x = (int16_t)(AX + goal[k][0]);
        g_otc.adjacent_y = (int16_t)(AY + goal[k][1]);
        memset(tgt->bits, 0, (size_t)SW * SH);
        size_t live = mem_test_live();
        ai_face_goal();
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(facing[k]), N(g_otc.active_pos->facing));
        int px = 8 + 3 * PIX + 12;
        int py = 7 + 3 * PIX + 12;
        EXPECT_EQ(N(frame_pixel(facing[k], 12 * PIX + 12)), N(tgt->bits[py * SW + px]));
    }
}

// ------------------------------------------------------------------ SC: ai_spell_cast

// SC-1: the cast's range, range 3, the caster a mage (20h) with slot 6 at 3: adjacent (23, 23)
// (|dx| = |dy| = range): a cast, slot 6 at 2 in E0's record, the message; (24, 23) and (23, 24),
// range + 1 on x, then on y: nothing (the record as it was, no message, no draw). [DR-1.0.1 #376]
// SP-1 (CP_376 §4): the sound on: the cast's sound 26; out of range none.
UTEST(ai_move, SC_1_range)
{
    static const int at[3][2] = {{23, 23}, {24, 23}, {23, 24}};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(big("sc1"));
        CHARACTER *c = caster_make(0x20, 6, 3);
        g_otc.adjacent_x = (int16_t)at[k][0];
        g_otc.adjacent_y = (int16_t)at[k][1];
        brand_srand(&g_rand, 4321);
        size_t live = mem_test_live();
        g_prefs.sound = 1; // [DR-1.0.1 #376] SP-1
        g_rec_n = 0;
        ai_spell_cast(c, &figs[1], &figs[0], 0);
        EXPECT_STREQ(k == 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] SP-1
        EXPECT_EQ(N(live), N(mem_test_live()));
        EXPECT_EQ(N(4321), N(g_rand.seed));
        CHARACTER e = rec_get(1, 0);
        EXPECT_EQ(N(k == 0 ? 2 : 3), N(e.mage_memorized[6]));
        EXPECT_EQ(N(k == 0 ? 2 : 3), N(c->mage_memorized[6]));
        if (k == 0) {
            EXPECT_TRUE(line_any("E0 CASTS A SPELL X", 0x0F));
        } else {
            EXPECT_TRUE(box_empty());
        }
        mem_free(c, NULL);
    }
}

// SC-2: GD-1.0.1 PD-92 (AC-32): ship_hit 6 with slot 0 at 5: class 20h: mage_memorized[6] 3 to 2,
// slot 0 still 5; class 1 and class 4: cleric_memorized[6] 3 to 2, slot 0 still 5; a count of 0:
// 255 (GD-1.0.1 §13); the caster as member 1 of a figure of two: E1's record written, E0's not.
UTEST(ai_move, SC_2_pd92_slot)
{
    static const uint8_t cls[5] = {0x20, 1, 4, 0x20, 1};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("sc2"));
        uint8_t count = (uint8_t)(k == 3 ? 0 : 3);
        CHARACTER *c = NULL;
        int rec = 0;
        if (k < 4) {
            c = caster_make(cls[k], 6, count);
            if (cls[k] == 0x20) {
                c->mage_memorized[0] = 5;
            } else {
                c->cleric_memorized[0] = 5;
            }
        } else {
            CHARACTER *m0 = caster_make(1, 6, 3);
            mem_free(m0, NULL);
            figs[0].members = 2;
            figs[0].alive = 2;
            figs[0].able = 2;
            CHARACTER e1 = rec_of(1, 1);
            e1.class_bits = 1;
            e1.cleric_memorized[6] = 3;
            e1.cleric_memorized[0] = 5;
            ASSERT_TRUE(rec_put(1, 1, &e1));
            c = figure_member_read(&g_otc, &figs[0], 1);
            rec = 1;
        }
        ai_spell_cast(c, &figs[1], &figs[0], (int16_t)rec);
        CHARACTER e = rec_get(1, rec);
        uint8_t want = (uint8_t)(count - 1);
        if (cls[k] == 0x20) {
            EXPECT_EQ(N(want), N(e.mage_memorized[6]));
            EXPECT_EQ(N(5), N(e.mage_memorized[0]));
        } else {
            EXPECT_EQ(N(want), N(e.cleric_memorized[6]));
            EXPECT_EQ(N(5), N(e.cleric_memorized[0]));
        }
        if (k == 4) {
            CHARACTER e0 = rec_get(1, 0);
            EXPECT_EQ(N(3), N(e0.cleric_memorized[6]));
        }
        mem_free(c, NULL);
    }
}

// SC-3: the caster member 1 of a figure of two (E1), the active E0: "E0 CASTS A SPELL X" in 0Fh,
// the active's name (GD-1.0.1 §13, kept); with the sound off and on, no draw. [DR-1.0.1 #376] SP-2
// (CP_376 §4, D-7): the sound 26 with the sound on, none off; the rest asserted alike.
UTEST(ai_move, SC_3_message)
{
    for (int sound = 0; sound < 2; sound++) {
        ASSERT_TRUE(big("sc3"));
        CHARACTER *m0 = caster_make(0x20, 6, 3);
        mem_free(m0, NULL);
        figs[0].members = 2;
        figs[0].alive = 2;
        figs[0].able = 2;
        CHARACTER e1 = rec_of(1, 1);
        e1.class_bits = 0x20;
        e1.mage_memorized[6] = 3;
        ASSERT_TRUE(rec_put(1, 1, &e1));
        CHARACTER *c = figure_member_read(&g_otc, &figs[0], 1);
        g_prefs.sound = (uint8_t)sound;
        brand_srand(&g_rand, 4321);
        g_rec_n = 0; // [DR-1.0.1 #376]
        ai_spell_cast(c, &figs[1], &figs[0], 1);
        EXPECT_STREQ(sound != 0 ? "sound 26" : "", rec_text()); // [DR-1.0.1 #376] SP-2
        EXPECT_TRUE(line_any("E0 CASTS A SPELL X", 0x0F));
        EXPECT_FALSE(line_any("E1 CASTS A SPELL X", 0x0F));
        EXPECT_EQ(N(4321), N(g_rand.seed));
        mem_free(c, NULL);
    }
}

// SC-4: on the caster's own figure (range 0, adjacent its cell): HASTE (0Eh): 1Dh on E0's record
// after the call (figure_condition_add's write, which no later write of c overwrites: CP_317
// UA-3), the slot spent beside it; BLUR (79h), whose only change is to c in memory (0Ch for level +
// 3): 0Ch on c, absent from E0's record (c is not written after item_effects_apply: GD-1.0.1 §13,
// kept).
UTEST(ai_move, SC_4_own_figure)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(big("sc4"));
        CHARACTER *c = caster_make(0x20, 6, 3);
        g_otc.adjacent_x = AX;
        g_otc.adjacent_y = AY;
        g_otc.ai_item.range[0] = 0;
        g_otc.ai_item.effects[0].effect = (uint8_t)(k == 0 ? 0x0E : 0x79);
        size_t live = mem_test_live();
        ai_spell_cast(c, &figs[0], &figs[0], 0);
        EXPECT_EQ(N(live), N(mem_test_live()));
        CHARACTER e = rec_get(1, 0);
        EXPECT_EQ(N(2), N(e.mage_memorized[6]));
        if (k == 0) {
            EXPECT_EQ(N(1), N(dur_of(&e, 0x1D)));
        } else {
            EXPECT_EQ(N(4), N(dur_of(c, 0x0C)));
            EXPECT_EQ(N(-1), N(dur_of(&e, 0x0C)));
        }
        mem_free(c, NULL);
    }
}

// SC-5: PRAYER (58h) cast by the enemy's E0 (level 1) on our figure at (21, 21), range 3, with the
// enemy E0 at (20, 20) in the view: side 0 passed (GD-1.0.1 §13, kept; CP_317 UA-2): 29h (ours)
// on M1's record, 24h (the other side) on E0's.
UTEST(ai_move, SC_5_prayer)
{
    ASSERT_TRUE(big("sc5"));
    CHARACTER *c = caster_make(1, 6, 3);
    (void)fig_set(1, 0, 1, 1, 21, 21);
    g_otc.adjacent_x = 21;
    g_otc.adjacent_y = 21;
    g_otc.ai_item.effects[0].effect = 0x58;
    ai_spell_cast(c, &figs[1], &figs[0], 0);
    CHARACTER m1 = rec_get(0, 1);
    CHARACTER e0 = rec_get(1, 0);
    EXPECT_EQ(N(1), N(dur_of(&m1, 0x29)));
    EXPECT_EQ(N(-1), N(dur_of(&m1, 0x24)));
    EXPECT_EQ(N(1), N(dur_of(&e0, 0x24)));
    EXPECT_EQ(N(-1), N(dur_of(&e0, 0x29)));
    mem_free(c, NULL);
}

// SC-6: GD-1.0.1 PD-92's bounds, each slot at 5: class 20h with 0, 68 and 69: mage_memorized[0],
// mage_memorized[68], cleric_memorized[0] (by name, GD-1.0.1 RL-5); class 1 with 36 and 37:
// cleric_memorized[36], mage_spellbook[0] (by name); each 4 in E0's record.
UTEST(ai_move, SC_6_bounds)
{
    static const int rows[5][2] = {{0x20, 0}, {0x20, 68}, {0x20, 69}, {1, 36}, {1, 37}};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(big("sc6"));
        CHARACTER *c = caster_make((uint8_t)rows[k][0], rows[k][1], 5);
        ai_spell_cast(c, &figs[1], &figs[0], 0);
        CHARACTER e = rec_get(1, 0);
        uint8_t got = 0;
        switch (k) {
        case 0:
            got = e.mage_memorized[0];
            break;
        case 1:
            got = e.mage_memorized[68];
            break;
        case 2:
            got = e.cleric_memorized[0];
            break;
        case 3:
            got = e.cleric_memorized[36];
            break;
        default:
            got = e.mage_spellbook[0];
            break;
        }
        EXPECT_EQ(N(4), N(got));
        mem_free(c, NULL);
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr,
                "%s: run with SDL_VIDEO_DRIVER=dummy, so that no real message box opens "
                "(tests/CMakeLists.txt)\n",
                argv[0]);
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
