// [DR-1.0.1 #306] deck.panel (TA-1.0.1.10 §4.5, §4.11, §8, AD-6, AD-11, AD-12, AD-13; GD-1.0.1
// PD-15, RL-1; coding plan CP_306 §4): game/deck's panel and messages, combat_death_sound,
// combat_message_line and its wait, combat_message's split, the panel's forwarder, the locked
// door's box, char_status_text, combat_status_draw, combat_buttons_update, combat_click_to_key and
// OVL12's enemy_figure_info, squad_status_screen and spell_result_report (SJ_decomp
// src/otc/CODE_04E2.c, OVL12.c; docs/game/otc-fight.md "Messages", "The status panel (P5.62)",
// "Quirks (part 1)"; docs/game/otc-attacks.md "The spell damage report (P5.65)"). [DR-1.0.1 #308]
// PB-2 reaches the ported combat_enemy_adjacent (coding plan CP_308 §4, DM-25).
//
// Every case runs in virtual time on the fixed clock, with combat_tick_handler installed, on a
// 320 x 200 buffer of its own with no erase buffer (OTC's), a 13 x 13 level of floor and the
// test's identity font: a glyph's rows are its character's code, the lower half shifted left by 4,
// height 6, every advance 6 but the space's 2 (so 300 and 302 pixels, 90 and 96, are reachable).
// The expected pixels come from the test's own model of that font, its own MSH blit and bar, and
// the original's calls as the coding plan lists them; the expected text from the test's own split
// and formats. Boxes are answered by ring records the time observer puts at set times after the
// box's input_flush, as tests/gui/test_dialogs.c's; a box that never closes fails by CTest's
// timeout. BOARD.CRW and OPOH.MSH are scratch files of the test's own.
//
// Built a second time with DECK_PANEL_EXITS as test_deck_panel_exits, whose panel_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture).
// main refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] PA-1-PA-6 (TA-1.0.1.12 §4.10, §6's C10 line, §10 T-3.4; TA-1.0.1.10 §4.5;
// GD-1.0.1 RL-14; coding plan CP_376 §4): the call hook's record, set by start, holds every call
// Mel reports; the scene's music is off, so the tick handler calls none. combat_death_sound's cry
// (11 + the draw's quotient of 6, 17 for the undead) with the sound on, none off, its draw kept
// either way (PZ-1); the door's sounds 20 (picked), 21 (bounced) and 22 (smashed) on their
// outcomes with the sound on, none off or where no outcome is drawn (PD-1, PD-3-PD-6).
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

// game/deck's forwarder (TA-1.0.1.10 AD-6) is private to the module (deck_internal.h); the tests
// include only public headers, so it is declared here, as defined in otc_panel.c.
void deck_combat_panel_draw(GADGET *buttons);

enum { SW = 320, SH = 200, LW = 13, TILE = 0x249, PIX = 24, MS = 1000000 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];
static char save_dir[PATH_LEN];
static char current[PATH_LEN];

// -------------------------------------------------------------------------------------- the events

// The events the cases see; the exits build's cases end before any.
#ifndef DECK_PANEL_EXITS
static int ev_n;
static DomainEventKind ev_kind;
static char ev_text[260];

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    ev_n++;
    ev_kind = ev->kind;
    snprintf(ev_text, sizeof ev_text, "%s", ev->text != NULL ? ev->text : "");
}
#endif

// ---------------------------------------------------------------------- the time observer

typedef enum { A_REC, A_SNAP } ActionKind;

typedef struct Action {
    uint64_t at;
    ActionKind kind;
    int16_t type, code, x, y;
    bool done;
} Action;

static Action acts[16];
static int acts_n;
#ifndef DECK_PANEL_EXITS
static uint8_t snap_bits[SW * SH];
static bool snap_taken;
#endif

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
        if (a->kind == A_REC) {
            ring_put(a->type, a->code, a->x, a->y);
        }
#ifndef DECK_PANEL_EXITS
        if (a->kind == A_SNAP) {
            memcpy(snap_bits, g_drawbuf_current->bits, sizeof snap_bits);
            snap_taken = true;
        }
#endif
        a->done = true;
    }
}

static Action *act_new(uint64_t at, ActionKind kind)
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
    Action *a = act_new((uint64_t)ms * MS, A_REC);
    a->type = 6;
    a->code = code;
}

// ------------------------------------------------------------------------------ the fixture

static DRAWBUF *tgt;
static FONT *font;
static OML_LEVEL lvl;
static OML_CELL cells[LW * LW];
static uint8_t tiles[TILE];
static uint8_t bwood[9 + 16];
static FIGURE figs[2];
static COMBAT_ORDER order[2];
static CHARACTER hero;
static FIGURE_POS hero_pos;

// The identity font: rows the code, the lower half shifted left by 4; height 6, advance 6, the
// space's 2.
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

#ifndef DECK_PANEL_EXITS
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

// start(leaf), then OTC's target (no erase buffer) current and cleared to 0; the fonts; the level,
// the tile, bwood, the active combatant (HERO, ours, able, at (5, 5)), the view (2, 2), level and
// deck 1, the walker on level 2; combat_delay 0; virtual time from 0 with the observer and
// combat_tick_handler.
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
    memset(&lvl, 0, sizeof lvl);
    lvl.h.width = LW;
    lvl.h.height = LW;
    for (int i = 0; i < LW * LW; i++) {
        cells[i].tile = 0;
        cells[i].flags = 0;
        cells[i].area = 0;
    }
    lvl.cells = cells;
    msh_put(tiles, PIX, PIX, 1);
    msh_put(bwood, 4, 4, 0x60);
    g_otc.map = &lvl;
    g_otc.tile_lib = tiles;
    g_otc.view_cell = 2 * LW + 2;
    g_otc.level = 1;
    g_otc.deck = 1;
    memset(&hero_pos, 0, sizeof hero_pos);
    hero_pos.deck = 1;
    hero_pos.level = 1;
    hero_pos.x = 5;
    hero_pos.y = 5;
    hero_pos.width = 1;
    hero_pos.height = 1;
    g_otc.active_pos = &hero_pos;
    memset(&hero, 0, sizeof hero);
    snprintf(hero.name, sizeof hero.name, "HERO");
    hero.class_bits = 4;
    hero.hp = 7;
    hero.hp_max = 12;
    hero.move = 6;
    g_otc.active = &hero;
    memset(figs, 0, sizeof figs);
    figs[0].able = 1;
    g_otc.figures = figs;
    g_otc.figure_count = 0;
    memset(order, 0, sizeof order);
    g_otc.init_order = order;
    g_otc.walker.level = 2;
    g_otc.bwood = bwood;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    snprintf(g_otc.weapon_name, sizeof g_otc.weapon_name, "SWORD");
    g_otc.moves = 3;
    g_prefs.combat_delay = 0;
    g_prefs.sound = 0;
    g_prefs.hp_bars = 0;
    acts_n = 0;
#ifndef DECK_PANEL_EXITS
    snap_taken = false;
    ev_n = 0;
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

// A seed whose first draw x sides / 8000h is target (a search on a copy).
static uint16_t seed_for(int target, int sides)
{
    for (uint32_t s = 0; s < 0x10000u; s++) {
        BorlandRand r;
        brand_srand(&r, (uint16_t)s);
        if ((int32_t)brand_rand(&r) * sides / 0x8000 == target) {
            return (uint16_t)s;
        }
    }
    exit(98);
}

// BOARD.CRW of 202 records in the hand-off store: record k "M<k>", ac_bonus k % 7 - 3, hp 10 + k %
// 50, hp_max 60 + k % 30.
static bool board_make(void)
{
    FILEOBJ *f = file_open("BOARD.CRW", "w");
    if (f == NULL) {
        return false;
    }
    uint8_t rec[CHARACTER_SIZE];
    for (int k = 0; k < 202; k++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        snprintf(c.name, sizeof c.name, "M%d", k);
        c.ac_bonus = (int8_t)(k % 7 - 3);
        c.hp = (int16_t)(10 + k % 50);
        c.hp_max = (int16_t)(60 + k % 30);
        world_character_write(&c, rec);
        if (file_write(f, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
            file_close(f);
            return false;
        }
    }
    file_close(f);
    g_otc.board_file = file_open("board.crw", "c");
    return g_otc.board_file != NULL;
}

// A record of BOARD.CRW rewritten in place.
static bool board_set(int k, const CHARACTER *c)
{
    uint8_t rec[CHARACTER_SIZE];
    world_character_write(c, rec);
    return file_seek(g_otc.board_file, (int32_t)k * CHARACTER_SIZE, 0) == 0 &&
           file_write(g_otc.board_file, rec, CHARACTER_SIZE) == CHARACTER_SIZE;
}

#ifdef DECK_PANEL_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// PX-1: AD-12 (c): 51 letters without a space: the search reaches the text's start.
UTEST(panel_exit, PX_1_no_space)
{
    (void)utest_result;
    if (!scene("px1")) {
        exit(98);
    }
    static char text[52];
    memset(text, 'A', 51);
    marker("PX-1");
    combat_message(text, 2);
    returned();
}

// PX-2: hp_bars 1 and hp_max 0.
UTEST(panel_exit, PX_2_hp_max_0)
{
    (void)utest_result;
    if (!scene("px2")) {
        exit(98);
    }
    g_prefs.hp_bars = 1;
    hero.hp_max = 0;
    marker("PX-2");
    combat_status_draw();
    returned();
}

// PX-3: ours with race 7.
UTEST(panel_exit, PX_3_race_7)
{
    (void)utest_result;
    if (!scene("px3")) {
        exit(98);
    }
    hero.race = 7;
    marker("PX-3");
    combat_status_draw();
    returned();
}

// PX-4: a name of 26 letters.
UTEST(panel_exit, PX_4_name)
{
    (void)utest_result;
    if (!scene("px4")) {
        exit(98);
    }
    memset(hero.name, 'A', sizeof hero.name);
    marker("PX-4");
    combat_status_draw();
    returned();
}

// PX-5: enemy_figure_info on a name of 26 letters.
UTEST(panel_exit, PX_5_enemy_name)
{
    (void)utest_result;
    if (!scene("px5")) {
        exit(98);
    }
    static CHARACTER c;
    memset(c.name, 'A', sizeof c.name);
    FIGURE f = {0};
    f.alive = 1;
    marker("PX-5");
    enemy_figure_info(&c, &f);
    returned();
}

// PX-6: the squad's bar on a member's hp_max 0.
UTEST(panel_exit, PX_6_squad_hp_max_0)
{
    (void)utest_result;
    if (!scene("px6") || !board_make()) {
        exit(98);
    }
    CHARACTER c;
    memset(&c, 0, sizeof c);
    snprintf(c.name, sizeof c.name, "ZERO");
    if (!board_set(3, &c)) {
        exit(98);
    }
    g_prefs.hp_bars = 1;
    FIGURE f = {0};
    f.first = 2;
    f.members = 2;
    marker("PX-6");
    squad_status_screen(&f);
    returned();
}

// PX-7: a member's name of 26 letters.
UTEST(panel_exit, PX_7_squad_name)
{
    (void)utest_result;
    if (!scene("px7") || !board_make()) {
        exit(98);
    }
    CHARACTER c;
    memset(&c, 0, sizeof c);
    memset(c.name, 'B', sizeof c.name);
    c.hp_max = 5;
    if (!board_set(4, &c)) {
        exit(98);
    }
    FIGURE f = {0};
    f.first = 4;
    f.members = 1;
    marker("PX-7");
    squad_status_screen(&f);
    returned();
}

// PX-8: spell_result_report on a name of 26 letters.
UTEST(panel_exit, PX_8_report_name)
{
    (void)utest_result;
    if (!scene("px8")) {
        exit(98);
    }
    static CHARACTER c;
    memset(c.name, 'A', sizeof c.name);
    FIGURE f = {0};
    f.side = 1;
    marker("PX-8");
    spell_result_report(0, 0, 1, 0, &c, &f);
    returned();
}

// PX-9: a click in the view on a map of width 0.
UTEST(panel_exit, PX_9_width_0)
{
    (void)utest_result;
    if (!scene("px9")) {
        exit(98);
    }
    OtcState s;
    memset(&s, 0, sizeof s);
    OML_LEVEL m;
    memset(&m, 0, sizeof m);
    s.map = &m;
    s.active_pos = &hero_pos;
    INPUT_EVENT ev = {0};
    ev.x = 80;
    ev.y = 80;
    marker("PX-9");
    combat_click_to_key(&s, &ev);
    returned();
}

// PX-10: UNLOCK succeeding on cell width x height.
UTEST(panel_exit, PX_10_door_cell)
{
    (void)utest_result;
    if (!scene("px10")) {
        exit(98);
    }
    hero.class_bits = 0x40;
    hero.abilities[5] = 10;
    brand_srand(&g_rand, seed_for(0, 100));
    key_at(100, 'U');
    marker("PX-10");
    (void)door_locked_dialog(LW * LW);
    returned();
}

// PX-11: the panel without OPOH.MSH: C2's FATAL_FILE before the original's 242h.
UTEST(panel_exit, PX_11_no_opoh)
{
    (void)utest_result;
    if (!scene("px11")) {
        exit(98);
    }
    marker("PX-11");
    deck_combat_panel_draw(NULL);
    returned();
}

#else

// ------------------------------------------------------------------------------- the model

// A right release (type 4) at ms.
static void right_at(int ms)
{
    Action *a = act_new((uint64_t)ms * MS, A_REC);
    a->type = 4;
    a->code = 1;
    a->x = 10;
    a->y = 10;
}

static void snap_at(int ms)
{
    snap_taken = false;
    (void)act_new((uint64_t)ms * MS, A_SNAP);
}

// name in the scratch installation (content_set_installation again to see it).
static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, bytes, n);
}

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

// The model's text width.
static int m_width(const char *s)
{
    int w = 0;
    for (; *s != '\0'; s++) {
        w += *s == ' ' ? 2 : 6;
    }
    return w;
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
// quotient truncated, the shift a floor (the test's own arithmetic).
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

static void m_clear(void) { memset(want, 0, sizeof want); }

// The first pixel of rows y1..y2 where the target differs from want, -1 when none; it on stderr.
static long diff_rows(const uint8_t *bits, int y1, int y2)
{
    for (long i = (long)y1 * SW; i < (long)(y2 + 1) * SW; i++) {
        if (bits[i] != want[i]) {
            fprintf(stderr, "pixel (%ld, %ld) is %02X, want %02X\n", i % SW, i / SW, bits[i],
                    want[i]);
            return i;
        }
    }
    return -1;
}

static long first_diff(void) { return diff_rows(tgt->bits, 0, SH - 1); }

// Message box rows (159-199) of the model cleared, then lines[k] at line k in colors[k].
static void m_lines(const char *const *lines, const uint8_t *colors, int n)
{
    memset(want + 159 * SW, 0, (size_t)(SH - 159) * SW);
    for (int k = 0; k < n; k++) {
        m_text(11, 159 + 7 * k, colors[k], lines[k]);
    }
}

static long msg_diff(void) { return diff_rows(tgt->bits, 159, SH - 1); }

// The message box empty: rows 159-199 of the target 0, msg_line 0, msg_lines 4.
static void msg_reset(void)
{
    memset(tgt->bits + 159 * SW, 0, (size_t)(SH - 159) * SW);
    g_otc.msg_line = 0;
    g_otc.msg_lines = 4;
}

// The test's own split of a message: the longest head of at most 300 pixels, then back from the
// first character past it to a space. Returns false when no split is needed.
static bool m_split(const char *text, char *head, char *tail)
{
    if (m_width(text) <= 300) {
        return false;
    }
    size_t n = strlen(text);
    size_t p = n - 1;
    char buf[300];
    snprintf(buf, sizeof buf, "%s", text);
    for (;;) {
        char saved = buf[p];
        buf[p] = '\0';
        int w = m_width(buf);
        buf[p] = saved;
        if (w <= 300) {
            break;
        }
        p--;
    }
    while (buf[p] != ' ') {
        p--;
    }
    memcpy(head, text, p);
    head[p] = '\0';
    snprintf(tail, 300, "%s", text + p + 1);
    return true;
}

// ---------------------------------------------------------------------------- PZ: the sound

// PZ-1: one draw from g_rand on each path, the sound on or off. [DR-1.0.1 #376] PA-1, PA-2
// (CP_376 §4): the cry 11 + the draw's quotient of 6 (seed 4321h: 3), 17 for the undead, with the
// sound on; none off, the draw kept; the range's ends 11 and 16.
UTEST(panel, PZ_1_death_sound)
{
    ASSERT_TRUE(scene("pz1"));
    for (int undead = 0; undead < 2; undead++) {
        for (int sound = 0; sound < 2; sound++) {
            CHARACTER c;
            memset(&c, 0, sizeof c);
            c.creature_bits = undead != 0 ? 0x200 : 0;
            g_prefs.sound = (uint8_t)sound;
            brand_srand(&g_rand, 0x4321);
            BorlandRand copy = g_rand;
            int16_t draw = brand_rand(&copy); // [DR-1.0.1 #376]
            g_rec_n = 0;                      // [DR-1.0.1 #376]
            combat_death_sound(&c);
            EXPECT_EQ(N(copy.seed), N(g_rand.seed));
            // [DR-1.0.1 #376] PA-1
            char cry[16] = "";
            if (sound != 0) {
                snprintf(cry, sizeof cry, "sound %d",
                         undead != 0 ? 17 : 11 + (int32_t)draw * 6 / 0x8000);
            }
            EXPECT_STREQ(cry, rec_text());
        }
    }
    // [DR-1.0.1 #376] PA-2: the cry's range ends, the sound on, not undead.
    for (int q = 0; q < 6; q += 5) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        g_prefs.sound = 1;
        brand_srand(&g_rand, seed_for(q, 6));
        g_rec_n = 0;
        combat_death_sound(&c);
        EXPECT_STREQ(q == 0 ? "sound 11" : "sound 16", rec_text());
    }
}

// ----------------------------------------------------------------- PM: the line and its wait

// PM-1: NULL clears the box (8, 160)-(311, 192) to 0, its edges outside kept.
UTEST(panel, PM_1_clear)
{
    ASSERT_TRUE(scene("pm1"));
    memset(tgt->bits + 150 * SW, 0x55, (size_t)50 * SW);
    g_otc.msg_line = 3;
    combat_message_line(NULL, 3);
    uint8_t *b = tgt->bits;
    EXPECT_EQ(N(0), N(b[160 * SW + 8]));
    EXPECT_EQ(N(0), N(b[192 * SW + 311]));
    EXPECT_EQ(N(0x55), N(b[159 * SW + 8]));
    EXPECT_EQ(N(0x55), N(b[160 * SW + 7]));
    EXPECT_EQ(N(0x55), N(b[160 * SW + 312]));
    EXPECT_EQ(N(0x55), N(b[193 * SW + 8]));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_EQ(N(3), N(g_otc.msg_lines));
    EXPECT_EQ(N(0), N(ev_n));
}

static char line_a[] = "A", line_b[] = "B", line_c[] = "C", line_d[] = "D", line_e[] = "E",
            line_f[] = "F";

// PM-2: five lines under msg_lines 4, no scroll; PM-3: the sixth scrolls the box up by 7 (C3's
// gfx_scroll_area clearing rows 185-192), lines 0-3 B-E, line 4 F.
UTEST(panel, PM_2_3_lines_and_scroll)
{
    ASSERT_TRUE(scene("pm2"));
    char *lines[5] = {line_a, line_b, line_c, line_d, line_e};
    const uint8_t colors[6] = {1, 2, 3, 4, 5, 6};
    for (int k = 0; k < 5; k++) {
        combat_message_line(lines[k], colors[k]);
    }
    const char *const text[5] = {"A", "B", "C", "D", "E"};
    m_lines(text, colors, 5);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(5), N(g_otc.msg_line));

    combat_message_line(line_f, 6);
    // The model's scroll: rows 159-185 from 166-192, then rows 185-192 cleared.
    for (int y = 159; y <= 185; y++) {
        memcpy(want + y * SW + 8, want + (y + 7) * SW + 8, 304);
    }
    for (int y = 185; y <= 192; y++) {
        memset(want + y * SW + 8, 0, 304);
    }
    m_text(11, 159 + 28, 6, "F");
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(5), N(g_otc.msg_line));
    EXPECT_EQ(N(0), N(ev_n));
}

// PM-4: combat_delay 90 at ticks 100: 10 ticks, the end 110.
UTEST(panel, PM_4_wait)
{
    ASSERT_TRUE(scene("pm4"));
    g_prefs.combat_delay = 90;
    g_otc.ticks = 100;
    combat_message_line(line_a, 1);
    EXPECT_EQ(N(110), N(g_otc.ticks));
    EXPECT_EQ(N(110), N(g_otc.msg_until));
    EXPECT_EQ(N(0), N(ev_n));
}

// PM-5: GD-1.0.1 PD-15: the same across the wrap, ticks 65530: back at 4 after 10 ticks; the end
// 65540 (10004h), the original's.
UTEST(panel, PM_5_wrap)
{
    ASSERT_TRUE(scene("pm5"));
    g_prefs.combat_delay = 90;
    g_otc.ticks = 65530;
    combat_message_line(line_a, 1);
    EXPECT_EQ(N(4), N(g_otc.ticks));
    EXPECT_EQ(N(65540), N(g_otc.msg_until));
    EXPECT_EQ(N(0), N(ev_n));
}

// PM-6: delays 8, 9, 17, 18 (lengths 0, 1, 1, 2) at ticks 100; a negative delay one pass.
UTEST(panel, PM_6_lengths)
{
    const int16_t delays[5] = {8, 9, 17, 18, -90};
    const int ends[5] = {101, 101, 101, 102, 101};
    const int untils[5] = {100, 101, 101, 102, 90};
    for (int k = 0; k < 5; k++) {
        ASSERT_TRUE(scene("pm6"));
        g_prefs.combat_delay = delays[k];
        g_otc.ticks = 100;
        combat_message_line(line_a, 1);
        EXPECT_EQ(N(ends[k]), N(g_otc.ticks));
        EXPECT_EQ(N(untils[k]), N(g_otc.msg_until));
    }
}

// PM-8: phase 31h draws the figures and the active frame (F0h round (5, 5)'s cell from (80, 79)
// to (104, 103));
// 32h the walker instead (another level: nothing); bwood at (184, 106) both.
UTEST(panel, PM_8_phase)
{
    const uint8_t phases[2] = {0x31, 0x32};
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("pm8"));
        g_otc.phase = phases[k];
        combat_message_line(line_a, 1);
        EXPECT_EQ(N(k == 0 ? 0xF0 : tiles[9]), N(tgt->bits[79 * SW + 80]));
        EXPECT_EQ(N(k == 0 ? 0xF0 : tiles[9 + 11 * PIX]), N(tgt->bits[90 * SW + 104]));
        EXPECT_EQ(N(bwood[9]), N(tgt->bits[106 * SW + 184]));
    }
}

// --------------------------------------------------------------------------- PW: the split

// n letters A-Z repeating into s from index at.
static void letters(char *s, int at, int n)
{
    for (int i = 0; i < n; i++) {
        s[at + i] = (char)('A' + (at + i) % 26);
    }
}

// PW-1: 50 letters, 300 pixels: one line, the text untouched.
UTEST(panel, PW_1_fits)
{
    ASSERT_TRUE(scene("pw1"));
    char text[51] = {0};
    letters(text, 0, 50);
    char copy[51];
    memcpy(copy, text, sizeof copy);
    combat_message(text, 2);
    const char *const lines[1] = {copy};
    const uint8_t colors[1] = {2};
    m_lines(lines, colors, 1);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(1), N(g_otc.msg_line));
    EXPECT_EQ(N(0), N(memcmp(text, copy, sizeof copy)));
    EXPECT_EQ(N(0), N(ev_n));
}

// PW-2: 50 letters and a trailing space, 302 pixels: the first cut character is the space, so
// line 0 the 50 letters, line 1 empty, the NUL kept at 50.
UTEST(panel, PW_2_trailing_space)
{
    ASSERT_TRUE(scene("pw2"));
    char text[52] = {0};
    letters(text, 0, 50);
    text[50] = ' ';
    char head[51] = {0};
    memcpy(head, text, 50);
    combat_message(text, 3);
    const char *const lines[2] = {head, ""};
    const uint8_t colors[2] = {3, 3};
    m_lines(lines, colors, 2);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(0), N(text[50]));
    EXPECT_EQ(N(2), N(g_otc.msg_line));
    EXPECT_EQ(N(0), N(ev_n));
}

// PW-3: 62 characters, spaces at 20 and 45 (the head 51 characters, 298 pixels): split at 45.
UTEST(panel, PW_3_split)
{
    ASSERT_TRUE(scene("pw3"));
    char text[63] = {0};
    letters(text, 0, 62);
    text[20] = ' ';
    text[45] = ' ';
    char copy[63];
    memcpy(copy, text, sizeof copy);
    char head[64];
    char tail[300];
    ASSERT_TRUE(m_split(copy, head, tail));
    EXPECT_EQ(N(45), N(strlen(head)));
    combat_message(text, 4);
    const char *const lines[2] = {head, tail};
    const uint8_t colors[2] = {4, 4};
    m_lines(lines, colors, 2);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(0), N(text[45]));
    EXPECT_EQ(N(' '), N(text[20]));
    EXPECT_EQ(N(0), N(memcmp(text + 46, copy + 46, 17)));
    EXPECT_EQ(N(0), N(ev_n));
}

// PW-4: " " then 60 letters: the space at 0 ends the search there, no fatal: line 0 empty, line 1
// the 60 letters (one line, past the box).
UTEST(panel, PW_4_space_at_0)
{
    ASSERT_TRUE(scene("pw4"));
    char text[62] = {0};
    text[0] = ' ';
    letters(text, 1, 60);
    char tail[61];
    memcpy(tail, text + 1, sizeof tail);
    combat_message(text, 5);
    const char *const lines[2] = {"", tail};
    const uint8_t colors[2] = {5, 5};
    m_lines(lines, colors, 2);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(2), N(g_otc.msg_line));
}

// PW-5: a space at 40, then 80 letters: the tail is one line, not split again.
UTEST(panel, PW_5_tail_not_split)
{
    ASSERT_TRUE(scene("pw5"));
    char text[122] = {0};
    letters(text, 0, 40);
    text[40] = ' ';
    letters(text, 41, 80);
    char head[41];
    memcpy(head, text, 40);
    head[40] = '\0';
    char tail[81];
    memcpy(tail, text + 41, sizeof tail);
    combat_message(text, 6);
    const char *const lines[2] = {head, tail};
    const uint8_t colors[2] = {6, 6};
    m_lines(lines, colors, 2);
    EXPECT_EQ(N(-1), N(msg_diff()));
    EXPECT_EQ(N(2), N(g_otc.msg_line));
}

static const uint8_t ten_codes[10] = {4, 5, 0x1E, 0x0A, 0x30, 0x0B, 6, 0x1D, 0x19, 0x3B};

// PW-6: CP_306 C-3: PW-3's text in g_sprintf_buf, the active an enemy (no race, numbers or AC
// formatted): with no condition the second line is the tail; with all ten, char_status_text in
// the first line's wait leaves byte 46 a NUL, so the second line draws nothing.
UTEST(panel, PW_6_sprintf_buf)
{
    for (int all = 0; all < 2; all++) {
        ASSERT_TRUE(scene("pw6"));
        figs[0].side = 1;
        if (all != 0) {
            for (int k = 0; k < 10; k++) {
                hero.conditions[k].code = ten_codes[k];
            }
        }
        memset(g_sprintf_buf, 0, sizeof g_sprintf_buf);
        letters(g_sprintf_buf, 0, 62);
        g_sprintf_buf[20] = ' ';
        g_sprintf_buf[45] = ' ';
        char head[64];
        char tail[300];
        ASSERT_TRUE(m_split(g_sprintf_buf, head, tail));
        combat_message(g_sprintf_buf, 7);
        const char *const lines[2] = {head, all != 0 ? "" : tail};
        const uint8_t colors[2] = {7, 7};
        m_lines(lines, colors, 2);
        EXPECT_EQ(N(-1), N(msg_diff()));
        if (all != 0) {
            EXPECT_STREQ("POIS ILL HELD SLE", g_sprintf_buf);
        }
    }
}

// PW-7: NULL: PM-1's clear with msg_lines 2.
UTEST(panel, PW_7_null)
{
    ASSERT_TRUE(scene("pw7"));
    memset(tgt->bits + 150 * SW, 0x55, (size_t)50 * SW);
    g_otc.msg_line = 3;
    combat_message(NULL, 2);
    EXPECT_EQ(N(0), N(tgt->bits[160 * SW + 8]));
    EXPECT_EQ(N(0x55), N(tgt->bits[159 * SW + 8]));
    EXPECT_EQ(N(0), N(g_otc.msg_line));
    EXPECT_EQ(N(2), N(g_otc.msg_lines));
    EXPECT_EQ(N(0), N(ev_n));
}

// ------------------------------------------------------------------------------ PO: the panel

static uint8_t opoh[9 + 60];

static bool opoh_put(void)
{
    msh_put(opoh, 10, 6, 0x80);
    return inst_put("OPOH.MSH", opoh, sizeof opoh) && content_set_installation(game);
}

// Some pixel of the w x h rectangle at (x, y) other than base.
static bool drawn_in(const uint8_t *bits, int x, int y, int w, int h, uint8_t base)
{
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            if (bits[(y + j) * SW + x + i] != base) {
                return true;
            }
        }
    }
    return false;
}

// PO-1: OPOH at (182, 0), the erase buffer off, the image freed; flag 1 on each of three
// image-style buttons (flags 0 before: a button draws its label only with flag 1), so each
// label drawn at its place and nothing else.
UTEST(panel, PO_1_panel)
{
    ASSERT_TRUE(scene("po1") && opoh_put());
    static uint8_t label[9 + 12];
    msh_put(label, 4, 3, 0x40);
    GADGET *b = gui_button_create(1, 2, 200, 20, 30, 15, 'A', "^AA");
    b->next = gui_button_create(2, 2, 200, 40, 30, 15, 'B', "^BB");
    b->next->next = gui_button_create(3, 2, 200, 60, 30, 15, 'C', "^CC");
    void *texts[3];
    int n = 0;
    for (GADGET *g = b; g != NULL; g = g->next) {
        GUI_BUTTON *rec = g->data;
        texts[n++] = rec->label;
        rec->label = label;
        g->flags = 0;
    }
    g_drawbuf_erase_enabled = 1;
    size_t live = mem_test_live();
    deck_combat_panel_draw(b);
    m_clear();
    m_blit(opoh, 182, 0);
    for (GADGET *g = b; g != NULL; g = g->next) {
        m_blit(label, g->x, g->y);
    }
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(live), N(mem_test_live()));
    n = 0;
    for (GADGET *g = b; g != NULL; g = g->next) {
        ((GUI_BUTTON *)g->data)->label = texts[n++];
        g->flags = 2; // text style again, so that gui_controls_free frees the text
    }
    gui_controls_free(b);
}

// PO-2: no buttons: OPOH drawn, nothing else.
UTEST(panel, PO_2_no_buttons)
{
    ASSERT_TRUE(scene("po2") && opoh_put());
    deck_combat_panel_draw(NULL);
    m_clear();
    m_blit(opoh, 182, 0);
    EXPECT_EQ(N(-1), N(first_diff()));
}

// ------------------------------------------------------------------------------ PD: the door

enum { DOOR_CELL = 11 * LW + 11, BOX_X1 = 104, BOX_Y1 = 77, BOX_X2 = 215, BOX_Y2 = 122 };

static uint8_t before[SW * SH];

// The door scene: the locked door (12h) at (11, 11), outside the drawn window; ours, class
// 40h.
static bool door_scene(const char *leaf)
{
    if (!scene(leaf)) {
        return false;
    }
    cells[DOOR_CELL].flags = 0x12;
    hero.class_bits = 0x40;
    hero.abilities[0] = 10;
    hero.abilities[5] = 16;
    return true;
}

// The box rectangle as it was before the call, and the ring empty (PD-7).
static bool box_restored(void)
{
    for (int y = BOX_Y1; y <= BOX_Y2; y++) {
        if (memcmp(tgt->bits + y * SW + BOX_X1, before + y * SW + BOX_X1,
                   (size_t)(BOX_X2 - BOX_X1 + 1)) != 0) {
            fprintf(stderr, "box row %d differs\n", y);
            return false;
        }
    }
    return g_input_count == 0;
}

// The door's call after key at 100 ms, the screen kept in before.
static int16_t door_run(int16_t code)
{
    if (code != 0) {
        key_at(100, code);
    }
    memcpy(before, tgt->bits, sizeof before);
    return door_locked_dialog(DOOR_CELL);
}

// The message box holds text alone on line 0 in 0Fh.
static long one_line(const char *text)
{
    const char *const lines[1] = {text};
    const uint8_t colors[1] = {0x0F};
    m_lines(lines, colors, 1);
    return msg_diff();
}

// PD-1: a computer-controlled combatant: 0 at once, nothing drawn, the queued key kept, no draw.
UTEST(panel, PD_1_ai)
{
    ASSERT_TRUE(door_scene("pd1"));
    hero.ai = 1;
    g_prefs.sound = 1; // [DR-1.0.1 #376] PA-6
    ring_put(6, 'L', 0, 0);
    memcpy(before, tgt->bits, sizeof before);
    BorlandRand r = g_rand;
    EXPECT_EQ(N(0), N(door_locked_dialog(DOOR_CELL)));
    EXPECT_EQ(N(0), N(memcmp(before, tgt->bits, sizeof before)));
    EXPECT_EQ(N(1), N(g_input_count));
    EXPECT_EQ(N(r.seed), N(g_rand.seed));
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] PA-6
}

// PD-2: the box a tick in: "DOOR IS LOCKED!" in B0h at (123, 86) over its shadow at (124, 87);
// the three buttons drawn at y 100; closed by LEAVE.
UTEST(panel, PD_2_box)
{
    ASSERT_TRUE(door_scene("pd2"));
    snap_at(60);
    EXPECT_EQ(N(0), N(door_run('L')));
    ASSERT_TRUE(snap_taken);
    m_clear();
    m_text(BOX_X1 + 20, BOX_Y1 + 10, 0x01, "DOOR IS LOCKED!");
    m_text(BOX_X1 + 19, BOX_Y1 + 9, 0x02, "DOOR IS LOCKED!");
    long shadow = 0;
    for (long i = 0; i < (long)SW * SH; i++) {
        if (want[i] == 0x02) {
            EXPECT_EQ(N(0xB0), N(snap_bits[i]));
        } else if (want[i] == 0x01) {
            EXPECT_EQ(N(g_gui_color_dark), N(snap_bits[i]));
            shadow++;
        }
    }
    EXPECT_TRUE(shadow > 0);
    uint8_t fill = snap_bits[117 * SW + 107];
    const int bx[3] = {BOX_X1 + 6, BOX_X1 + 40, BOX_X1 + 74};
    for (int k = 0; k < 3; k++) {
        EXPECT_TRUE(drawn_in(snap_bits, bx[k], BOX_Y1 + 23, 30, 15, fill));
    }
    EXPECT_FALSE(drawn_in(snap_bits, BOX_X1 + 3, BOX_Y1 + 40, 100, 3, fill));
    EXPECT_TRUE(box_restored());
}

// PD-3: UNLOCK, DEX 16, ac_bonus 0: chance 20; roll 19 picks it (1, flag 10h cleared, phase 5),
// roll 20 does not (0, phase 3).
UTEST(panel, PD_3_unlock)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(door_scene("pd3"));
        g_prefs.sound = 1; // [DR-1.0.1 #376] PA-3
        brand_srand(&g_rand, seed_for(19 + k, 100));
        int16_t r = door_run('U');
        EXPECT_STREQ(k == 0 ? "sound 20" : "", rec_text()); // [DR-1.0.1 #376] PA-3
        EXPECT_EQ(N(k == 0 ? 1 : 0), N(r));
        EXPECT_EQ(N(k == 0 ? 0x02 : 0x12), N(cells[DOOR_CELL].flags));
        EXPECT_EQ(N(k == 0 ? 5 : 3), N(g_otc.phase));
        EXPECT_EQ(N(-1),
                  N(one_line(k == 0 ? "YOU PICK THE LOCK!" : "YOU ARE UNABLE TO PICK THE LOCK.")));
        EXPECT_TRUE(box_restored());
    }
}

// PD-4: DEX 17 (chance 25): rolls 24 and 25; DEX 18 and 19 with ac_bonus 1 (5 and 10, both 10):
// rolls 9 and 10.
UTEST(panel, PD_4_chances)
{
    const uint8_t dex[6] = {17, 17, 18, 18, 19, 19};
    const int8_t ac[6] = {0, 0, 1, 1, 1, 1};
    const int roll[6] = {24, 25, 9, 10, 9, 10};
    for (int k = 0; k < 6; k++) {
        ASSERT_TRUE(door_scene("pd4"));
        hero.abilities[5] = dex[k];
        hero.ac_bonus = ac[k];
        brand_srand(&g_rand, seed_for(roll[k], 100));
        EXPECT_EQ(N(k % 2 == 0 ? 1 : 0), N(door_run('U')));
        EXPECT_EQ(N(k % 2 == 0 ? 0x02 : 0x12), N(cells[DOOR_CELL].flags));
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] PA-4: the sound off
    }
}

// PD-5: SMASH, STR 10, phase 7: roll 10 opens it (phase kept), roll 11 bounces (phase 3).
// [DR-1.0.1 #376] PA-5: sounds 22 and 21 with the sound on; a third row, roll 10 with it off.
UTEST(panel, PD_5_smash)
{
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(door_scene("pd5"));
        g_otc.phase = 7;
        g_prefs.sound = (uint8_t)(k < 2 ? 1 : 0); // [DR-1.0.1 #376]
        bool opens = k != 1;                      // [DR-1.0.1 #376]
        brand_srand(&g_rand, seed_for(opens ? 10 : 11, 20));
        EXPECT_EQ(N(opens ? 1 : 0), N(door_run('S')));
        EXPECT_STREQ(k == 0 ? "sound 22" : k == 1 ? "sound 21" : "", rec_text()); // [DR-1.0.1 #376]
        EXPECT_EQ(N(opens ? 0x02 : 0x12), N(cells[DOOR_CELL].flags));
        EXPECT_EQ(N(opens ? 7 : 3), N(g_otc.phase));
        EXPECT_EQ(N(-1),
                  N(one_line(opens ? "YOU SMASH OPEN THE DOOR!" : "YOU BOUNCE OFF THE DOOR!")));
        EXPECT_TRUE(box_restored());
    }
}

// PD-6: LEAVE, ESC and a right click: 0, no change, no message, no draw; class 04h: UNLOCK
// disabled, so 'U' does nothing and LEAVE closes.
UTEST(panel, PD_6_leave)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(door_scene("pd6"));
        g_otc.phase = 9;
        g_prefs.sound = 1; // [DR-1.0.1 #376] PA-6
        brand_srand(&g_rand, 0x777);
        uint32_t seed = g_rand.seed;
        int16_t r = 0;
        if (k == 0) {
            r = door_run('L');
        } else if (k == 1) {
            r = door_run(0x1B);
        } else if (k == 2) {
            right_at(100);
            r = door_run(0);
        } else {
            hero.class_bits = 0x04;
            key_at(80, 'U');
            r = door_run('L');
        }
        EXPECT_EQ(N(0), N(r));
        EXPECT_EQ(N(9), N(g_otc.phase));
        EXPECT_EQ(N(0x12), N(cells[DOOR_CELL].flags));
        EXPECT_EQ(N(0), N(g_otc.msg_line));
        EXPECT_EQ(N(seed), N(g_rand.seed));
        EXPECT_TRUE(box_restored());
        EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] PA-6: no sound
    }
}

// ---------------------------------------------------------------------- PS: the status text

// PS-1: hp -9 lists the conditions, -10 is "DEAD".
UTEST(panel, PS_1_dead)
{
    ASSERT_TRUE(scene("ps1"));
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.conditions[0].code = 4;
    char buf[100];
    c.hp = -9;
    EXPECT_TRUE(char_status_text(&c, buf) == buf);
    EXPECT_STREQ("POIS ", buf);
    c.hp = -10;
    EXPECT_STREQ("DEAD", char_status_text(&c, buf));
}

// PS-2: each condition alone; BLESSED by 0Bh or 29h, F-SHIELD by 19h or 1Ah; none: "".
UTEST(panel, PS_2_words)
{
    ASSERT_TRUE(scene("ps2"));
    const uint8_t codes[12] = {4, 5, 0x1E, 0x0A, 0x30, 0x0B, 0x29, 6, 0x1D, 0x19, 0x1A, 0x3B};
    const char *const words[12] = {"POIS ",   "ILL ",      "HELD ",     "SLEPT ",
                                   "SLOWED ", "BLESSED ",  "BLESSED ",  "INVIS ",
                                   "HASTED ", "F-SHIELD ", "F-SHIELD ", "MR IMG "};
    char buf[100];
    for (int k = 0; k < 12; k++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.conditions[9].code = codes[k];
        EXPECT_STREQ(words[k], char_status_text(&c, buf));
    }
    CHARACTER c;
    memset(&c, 0, sizeof c);
    snprintf(buf, sizeof buf, "XYZ");
    EXPECT_STREQ("", char_status_text(&c, buf));
    EXPECT_EQ(N(0), N(buf[0]));
}

// PS-3: 90 pixels kept; 96 cut by two characters at once; all ten cut to 90 pixels, bytes 17-62
// NUL, 63 the space, 64 the NUL.
UTEST(panel, PS_3_cut)
{
    ASSERT_TRUE(scene("ps3"));
    char buf[100];
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.conditions[0].code = 4;
    c.conditions[1].code = 5;
    c.conditions[2].code = 0x0B;
    EXPECT_STREQ("POIS ILL BLESSED ", char_status_text(&c, buf));
    c.conditions[1].code = 0x1E;
    EXPECT_STREQ("POIS HELD BLESSE", char_status_text(&c, buf));
    for (int k = 0; k < 10; k++) {
        c.conditions[k].code = ten_codes[k];
    }
    memset(buf, 0x5A, sizeof buf);
    EXPECT_STREQ("POIS ILL HELD SLE", char_status_text(&c, buf));
    for (int i = 17; i <= 62; i++) {
        EXPECT_EQ(N(0), N(buf[i]));
    }
    EXPECT_EQ(N(' '), N(buf[63]));
    EXPECT_EQ(N(0), N(buf[64]));
}

// ------------------------------------------------------------------- PP: the status panel

// The test's reference of combat_status_draw's calls (CP_306 C-2) for the scene's active
// combatant, side and the condition line cond.
static void m_status(int side, const char *cond)
{
    const CHARACTER *a = &hero;
    const uint8_t light = 0xB0;
    const uint8_t face = 0xB7;
    const uint8_t dark = 0xBF;
    static const char *const races[7] = {"HUMAN", "HALFLING", "HALF ELF", "GNOME",
                                         "ELF",   "DWARF",    ""};
    char buf[64];
    m_blit(bwood, 184, 106);
    m_shadow(188, 109, 0x0B, dark, a->name);
    if (side == 0) {
        snprintf(buf, sizeof buf, "%s %s", races[a->race], class_name(a->class_bits));
        m_shadow(188, 116, 0x0F, dark, buf);
        snprintf(buf, sizeof buf, "AC: %d", 10 - a->ac_bonus);
        m_shadow(273, 116, 0x0F, dark, buf);
    }
    m_shadow(188, 123, 0x0F, dark, "HIT POINTS:");
    if (g_prefs.hp_bars == 0 && side == 0) {
        m_shadow(251, 123, 0x0F, dark, "/");
        snprintf(buf, sizeof buf, "%d", a->hp);
        m_shadow(238, 123, 0x0F, dark, buf);
        snprintf(buf, sizeof buf, "%d", a->hp_max);
        m_shadow(260, 123, 0x0F, dark, buf);
    } else {
        long long v = m_value(a->hp, 70, a->hp_max);
        m_bar(243, 123, m_color(v), 70, m_fill(v), light, face, dark);
    }
    m_shadow(188, 130, 0x0F, dark, "MOVE LEFT:");
    if (g_otc.moves == 0) {
        m_shadow(243, 130, 0x0F, dark, "NONE");
    } else if (g_prefs.hp_bars == 0 && side == 0) {
        m_shadow(247, 130, 0x0F, dark, "/");
        snprintf(buf, sizeof buf, "%d", g_otc.moves);
        m_shadow(234, 130, 0x0F, dark, buf);
        snprintf(buf, sizeof buf, "%d", a->move);
        m_shadow(256, 130, 0x0F, dark, buf);
    } else {
        long long v = a->move != 0 ? m_value(g_otc.moves, 70, a->move) : 0;
        m_bar(243, 130, 2, 70, m_fill(v), light, face, dark);
    }
    m_shadow(188, 137, 0x0F, dark, "WEAPON:");
    m_shadow(226, 137, 0x11, dark, g_otc.weapon_name);
    if (cond[0] != '\0') {
        m_shadow(188, 144, 0x0A, dark, cond);
    }
}

// The panel drawn on a clear screen equals the reference; the GUI colours restored.
static void status_check(int side, const char *cond, int *utest_result)
{
    memset(tgt->bits, 0, (size_t)SW * SH);
    combat_status_draw();
    m_clear();
    m_status(side, cond);
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(0x30), N(g_gui_color_light));
    EXPECT_EQ(N(0x34), N(g_gui_color_face));
    EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
}

// PP-1: ours in numbers: race, class, AC 13, 7/12, 3/6, the weapon, "POIS ".
UTEST(panel, PP_1_numbers)
{
    ASSERT_TRUE(scene("pp1"));
    hero.ac_bonus = -3;
    hero.conditions[2].code = 4;
    status_check(0, "POIS ", utest_result);
    EXPECT_STREQ("POIS ", g_sprintf_buf);
}

// PP-2: race 4 "ELF" and race 6 "", the original's shared tails.
UTEST(panel, PP_2_races)
{
    for (int k = 0; k < 2; k++) {
        ASSERT_TRUE(scene("pp2"));
        hero.race = (uint8_t)(k == 0 ? 4 : 6);
        status_check(0, "", utest_result);
    }
}

// PP-3: hp_bars 1, hp_max 70: 31, 30, 16, 15 give green, yellow, yellow, red; the move bar 35.
UTEST(panel, PP_3_bars)
{
    const int16_t hp[4] = {31, 30, 16, 15};
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("pp3"));
        g_prefs.hp_bars = 1;
        hero.hp = hp[k];
        hero.hp_max = 70;
        status_check(0, "", utest_result);
        uint8_t c = tgt->bits[123 * SW + 244];
        EXPECT_EQ(N(k == 0 ? 2 : k < 3 ? 0x0E : 4), N(c));
        EXPECT_EQ(N(c), N(tgt->bits[123 * SW + 243 + hp[k] - 1]));
        EXPECT_NE(N(c), N(tgt->bits[123 * SW + 243 + hp[k]]));
    }
}

// PP-4: hp -1/3 (a negative value: red, no fill); 32767/3930 (the 32-bit wrap: fill 50, not 583);
// 32767/1 (fill FFBAh, negative: none).
UTEST(panel, PP_4_arithmetic)
{
    const int16_t hp[3] = {-1, 32767, 32767};
    const int16_t max[3] = {3, 3930, 1};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("pp4"));
        g_prefs.hp_bars = 1;
        hero.hp = hp[k];
        hero.hp_max = max[k];
        status_check(0, "", utest_result);
        if (k == 1) {
            EXPECT_EQ(N(2), N(tgt->bits[123 * SW + 243 + 49]));
            EXPECT_EQ(N(0xB7), N(tgt->bits[123 * SW + 243 + 50]));
        } else {
            EXPECT_EQ(N(0xB7), N(tgt->bits[123 * SW + 244]));
        }
    }
    EXPECT_EQ(N(50), N(m_value(32767, 70, 3930)));
    EXPECT_EQ(N(-24), N(m_value(-1, 70, 3))); // the floor: -23 truncated, the same pixels
    EXPECT_EQ(N(-70), N(m_fill(m_value(32767, 70, 1))));
}

// PP-5: an enemy without hp_bars: no race, class or AC; both bars. Ours with hp_max 0 in numbers
// draws "0" (no division).
UTEST(panel, PP_5_enemy)
{
    ASSERT_TRUE(scene("pp5"));
    figs[0].side = 1;
    status_check(1, "", utest_result);
    ASSERT_TRUE(scene("pp5"));
    hero.hp_max = 0;
    status_check(0, "", utest_result);
}

// PP-6: moves 0 "NONE"; moves 2 with move 0 in bars: fill 0; moves 3/6 in bars: fill 35.
UTEST(panel, PP_6_moves)
{
    ASSERT_TRUE(scene("pp6"));
    g_otc.moves = 0;
    status_check(0, "", utest_result);
    ASSERT_TRUE(scene("pp6"));
    g_prefs.hp_bars = 1;
    g_otc.moves = 2;
    hero.move = 0;
    status_check(0, "", utest_result);
    ASSERT_TRUE(scene("pp6"));
    g_prefs.hp_bars = 1;
    status_check(0, "", utest_result);
    EXPECT_EQ(N(2), N(tgt->bits[130 * SW + 243 + 34]));
    EXPECT_NE(N(2), N(tgt->bits[130 * SW + 243 + 35]));
}

// --------------------------------------------------------------------------- PB: the buttons

static GADGET *main_make(bool on)
{
    const int16_t ids[6] = {0x14, 0x1A, 0x1B, 0x1E, 0x1F, 0x20};
    GADGET *head = NULL;
    GADGET **tail = &head;
    for (int k = 0; k < 6; k++) {
        GADGET *g = gui_button_create(ids[k], 1, (int16_t)(200 + 2 * k), 10, 20, 10, 'X', "^X");
        g->state = (uint16_t)(on ? g->state | 1 : g->state & ~1u);
        *tail = g;
        tail = &g->next;
    }
    return head;
}

static int enabled(int16_t id)
{
    for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
        if (g->id == id) {
            return (int)(g->state & 1);
        }
    }
    return -1;
}

// PB-1: by class: spells for 1 and 20h; turn undead for 1 and 8 above level 2; undo off; delay
// and guard on; can_delay 1.
UTEST(panel, PB_1_classes)
{
    const uint8_t cls[5] = {1, 0x20, 8, 8, 4};
    const uint8_t lvl_of[5] = {1, 1, 2, 3, 9};
    const int spells[5] = {1, 1, 0, 0, 0};
    const int turn[5] = {1, 0, 0, 1, 0};
    for (int k = 0; k < 5; k++) {
        for (int pre = 0; pre < 2; pre++) {
            ASSERT_TRUE(scene("pb1"));
            g_otc.main_buttons = main_make(pre == 0 ? spells[k] == 0 : spells[k] != 0);
            for (GADGET *g = g_otc.main_buttons; g != NULL; g = g->next) {
                if (g->id == 0x1B) {
                    g->state = (uint16_t)(turn[k] != 0 ? g->state & ~1u : g->state | 1);
                }
            }
            hero.class_bits = cls[k];
            hero.level = lvl_of[k];
            combat_buttons_update();
            EXPECT_EQ(N(spells[k]), N(enabled(0x1A)));
            EXPECT_EQ(N(turn[k]), N(enabled(0x1B)));
            EXPECT_EQ(N(0), N(enabled(0x1E)));
            EXPECT_EQ(N(1), N(enabled(0x1F)));
            EXPECT_EQ(N(1), N(enabled(0x20)));
            EXPECT_EQ(N(1), N(enabled(0x14)));
            EXPECT_EQ(N(1), N(g_otc.can_delay));
            EXPECT_EQ(N(1), N(g_otc.can_attack));
            gui_controls_free(g_otc.main_buttons);
        }
    }
}

// PB-2: [DR-1.0.1 #308] combat_enemy_adjacent ported (coding plan CP_308 DM-25): a missile weapon
// with an enemy on the faced cell disables ATTACK (can_attack 0); without one ATTACK is on; a
// melee weapon does not ask (adjacent_x/_y kept at 77) and ATTACK is on. No stub reached.
UTEST(panel, PB_2_missile)
{
    const uint8_t missile[3] = {1, 1, 0};
    const bool enemy[3] = {true, false, true};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(scene("pb2"));
        g_otc.main_buttons = main_make(false);
        g_otc.weapon_missile = missile[k];
        g_otc.adjacent_x = 77;
        g_otc.adjacent_y = 77;
        g_otc.figure_count = 2;
        figs[0].alive = 1;
        figs[0].pos = hero_pos;
        if (enemy[k]) {
            figs[1].side = 1;
            figs[1].alive = 1;
            figs[1].pos = hero_pos;
            figs[1].pos.y = 4; // the faced cell: facing 0, up from (5, 5)
        }
        combat_buttons_update();
        int on = k == 0 ? 0 : 1;
        EXPECT_EQ(N(on), N(enabled(0x14)));
        EXPECT_EQ(N(on), N(g_otc.can_attack));
        EXPECT_EQ(N(k == 0 ? 5 : 77), N(g_otc.adjacent_x));
        EXPECT_EQ(N(k == 0 ? 4 : 77), N(g_otc.adjacent_y));
        gui_controls_free(g_otc.main_buttons);
    }
}

// ---------------------------------------------------------------------------- PK: the click

static OtcState ks;
static OML_LEVEL kmap;
static FIGURE_POS kpos;

// A local state: width 24, view_cell 74 (column 2, row 3), the active at (ax, ay); g_otc's view
// elsewhere.
static void click_state(int16_t ax, int16_t ay)
{
    memset(&ks, 0, sizeof ks);
    memset(&kmap, 0, sizeof kmap);
    kmap.h.width = 24;
    kmap.h.height = 30;
    ks.map = &kmap;
    ks.view_cell = 74;
    memset(&kpos, 0, sizeof kpos);
    kpos.x = ax;
    kpos.y = ay;
    ks.active_pos = &kpos;
}

// The event after a click at (x, y), type 3 and code 99 before.
static INPUT_EVENT click(int16_t x, int16_t y)
{
    INPUT_EVENT ev = {0};
    ev.x = x;
    ev.y = y;
    ev.type = 3;
    ev.code = 99;
    combat_click_to_key(&ks, &ev);
    return ev;
}

// PK-1: the view's bounds: x 8-175, y 7-150.
UTEST(panel, PK_1_bounds)
{
    ASSERT_TRUE(scene("pk1"));
    click_state(5, 6);
    const int16_t xs[8] = {7, 8, 175, 176, 80, 80, 80, 80};
    const int16_t ys[8] = {80, 80, 80, 80, 6, 7, 150, 151};
    const int16_t codes[8] = {99, -0x4B, -0x4D, 99, 99, -0x48, -0x50, 99};
    for (int k = 0; k < 8; k++) {
        INPUT_EVENT ev = click(xs[k], ys[k]);
        EXPECT_EQ(N(codes[k]), N(ev.code));
        EXPECT_EQ(N(codes[k] == 99 ? 3 : 6), N(ev.type));
    }
}

// PK-2: the cell's edges: 31 and 32 per axis; y 7 truncates to the view's first row.
UTEST(panel, PK_2_cells)
{
    ASSERT_TRUE(scene("pk2"));
    click_state(2, 3);
    EXPECT_EQ(N(99), N(click(31, 7).code));
    EXPECT_EQ(N(99), N(click(31, 31).code));
    EXPECT_EQ(N(-0x4D), N(click(32, 31).code));
    EXPECT_EQ(N(-0x50), N(click(31, 32).code));
}

// PK-3: the eight directions and the active's own cell. PK-4: all on the state passed, not g_otc.
UTEST(panel, PK_3_directions)
{
    ASSERT_TRUE(scene("pk3"));
    click_state(5, 6);
    const int dx[9] = {0, 1, -1, 0, 0, 1, -1, -1, 1};
    const int dy[9] = {0, 0, 0, 1, -1, 1, 1, -1, -1};
    const int16_t codes[9] = {99, -0x4D, -0x4B, -0x50, -0x48, -0x51, -0x4F, -0x47, -0x49};
    for (int k = 0; k < 9; k++) {
        int16_t x = (int16_t)(8 + (5 + dx[k] - 2) * 24 + 12);
        int16_t y = (int16_t)(8 + (6 + dy[k] - 3) * 24 + 12);
        INPUT_EVENT ev = click(x, y);
        EXPECT_EQ(N(codes[k]), N(ev.code));
        EXPECT_EQ(N(k == 0 ? 3 : 6), N(ev.type));
    }
}

// ------------------------------------------------------------------- PE: the enemy's line

// PE-1: the message box's text by the viewer's conditions and class and the target's bits; one
// EV_MESSAGE_BOX each, closed by ESC.
UTEST(panel, PE_1_enemy)
{
    const uint8_t view_cond[7] = {0x15, 0x15, 0x12, 0, 0, 0x12, 0x15};
    const uint8_t view_cls[7] = {4, 4, 4, 8, 9, 4, 8};
    const uint16_t undead[7] = {0x200, 0, 0, 0, 0, 0, 0};
    const uint8_t align[7] = {0, 0x20, 0x20, 0x20, 0x20, 0, 0x20};
    const char *const want_text[7] = {"3 ORC, UNDEAD", "3 ORC", "3 ORC, EVIL", "3 ORC, EVIL",
                                      "3 ORC",         "3 ORC", "3 ORC"};
    for (int k = 0; k < 7; k++) {
        ASSERT_TRUE(scene("pe1"));
        hero.conditions[4].code = view_cond[k];
        hero.class_bits = view_cls[k];
        CHARACTER c;
        memset(&c, 0, sizeof c);
        snprintf(c.name, sizeof c.name, "ORC");
        c.creature_bits = undead[k];
        c.alignment = align[k];
        FIGURE f = {0};
        f.alive = 3;
        f.side = 1;
        key_at(100, 0x1B);
        enemy_figure_info(&c, &f);
        EXPECT_EQ(N(1), N(ev_n));
        EXPECT_EQ(N(EV_MESSAGE_BOX), N(ev_kind));
        EXPECT_STREQ(want_text[k], ev_text);
    }
}

// [DR-1.0.1 #326] A mouse press (type 3) or release (type 2) of the left button at (x, y), ms.
static void button_at(int ms, int16_t type, int16_t x, int16_t y)
{
    Action *a = act_new((uint64_t)ms * MS, A_REC);
    a->type = type;
    a->code = 1;
    a->x = x;
    a->y = y;
}

// PD-7: [DR-1.0.1 #326] the box a tick in: its panel's face across row 117 inside the border; the
// SMASH button (x 144) drawn whole, its label inside; the hide count back where it was. With the
// dispatcher's bounds left elsewhere (the side panel's, from x 182) a click on SMASH (159, 107)
// smashes: the box's dispatch starts from its own bounds.
UTEST(panel, PD_7_box_state)
{
    ASSERT_TRUE(door_scene("pd7"));
    snap_at(60);
    g_mouse_present = 1;
    g_mouse_hide_count = 1;
    EXPECT_EQ(N(0), N(door_run('L')));
    int16_t hidden = g_mouse_hide_count;
    g_mouse_present = 0;
    g_mouse_hide_count = 0;
    ASSERT_TRUE(snap_taken);
    uint8_t face = (uint8_t)g_gui_color_face;
    for (int x = BOX_X1 + 3; x <= BOX_X2 - 4; x++) {
        EXPECT_EQ(N(face), N(snap_bits[(BOX_Y1 + 40) * SW + x]));
    }
    EXPECT_TRUE(drawn_in(snap_bits, BOX_X1 + 40 + 3, BOX_Y1 + 23 + 3, 24, 9, face));
    EXPECT_EQ(N(1), N(hidden)); // a present mouse hidden once is hidden once after

    ASSERT_TRUE(door_scene("pd7b"));
    g_otc.phase = 7;
    g_gui_bounds_x1 = 182;
    g_gui_bounds_y1 = 0;
    g_gui_bounds_x2 = 319;
    g_gui_bounds_y2 = 199;
    brand_srand(&g_rand, seed_for(10, 20));
    button_at(100, 3, BOX_X1 + 55, BOX_Y1 + 30);
    button_at(150, 2, BOX_X1 + 55, BOX_Y1 + 30);
    key_at(600, 0x1B);
    EXPECT_EQ(N(1), N(door_run(0)));
    EXPECT_EQ(N(0x02), N(cells[DOOR_CELL].flags));
}

// --------------------------------------------------------------------- PQ: the squad screen

enum { SQ_X = 183, SQ_Y = 0 };

// Every pixel of text's top layer at (x - 1, y - 1) is color in bits (the dark layer below it is
// not checked: later text may cover it).
static bool text_top_is(const uint8_t *bits, int x, int y, uint8_t color, const char *text)
{
    m_clear();
    m_text(x - 1, y - 1, 1, text);
    long n = 0;
    for (long i = 0; i < (long)SW * SH; i++) {
        if (want[i] == 1) {
            n++;
            if (bits[i] != color) {
                fprintf(stderr, "\"%s\": pixel (%ld, %ld) is %02X, want %02X\n", text, i % SW,
                        i / SW, bits[i], color);
                return false;
            }
        }
    }
    return n > 0;
}

// Member i's entry of record k drawn in bits (numbers).
static bool entry_is(const uint8_t *bits, int i, int k)
{
    char buf[32];
    int y = SQ_Y + 10 + 4 + 16 * i;
    snprintf(buf, sizeof buf, "M%d", k);
    bool ok = text_top_is(bits, SQ_X + 5, y, 0x0B, buf);
    snprintf(buf, sizeof buf, "%d", 10 - (k % 7 - 3));
    ok = ok && text_top_is(bits, SQ_X + 30, y + 8, 0x0F, buf);
    snprintf(buf, sizeof buf, "%d", 10 + k % 50);
    ok = ok && text_top_is(bits, SQ_X + 71, y + 8, 0x0F, buf);
    snprintf(buf, sizeof buf, "%d", 60 + k % 30);
    return ok && text_top_is(bits, SQ_X + 99, y + 8, 0x0F, buf);
}

static FIGURE squad(uint8_t first, uint8_t members)
{
    FIGURE f = {0};
    f.first = first;
    f.members = members;
    return f;
}

// PQ-1: first 2, members 3: records 2-4, the third's values at y 46/54; "AC:" and "HP:" in B0h;
// closed by ESC; the file left at record 5.
UTEST(panel, PQ_1_squad)
{
    ASSERT_TRUE(scene("pq1") && board_make());
    FIGURE f = squad(2, 3);
    snap_at(60);
    key_at(100, 0x1B);
    squad_status_screen(&f);
    ASSERT_TRUE(snap_taken);
    for (int i = 0; i < 3; i++) {
        EXPECT_TRUE(entry_is(snap_bits, i, 2 + i));
    }
    EXPECT_TRUE(text_top_is(snap_bits, SQ_X + 10, 54, 0xB0, "AC:"));
    EXPECT_TRUE(text_top_is(snap_bits, SQ_X + 87, 54, 0xB0, "/"));
    EXPECT_TRUE(drawn_in(snap_bits, SQ_X + 53, SQ_Y + 99, 30, 15, snap_bits[110 * SW + 190]));
    EXPECT_EQ(N(5 * CHARACTER_SIZE), N(file_tell(g_otc.board_file)));
}

// PQ-2: OK and a right click close it too; the box stays drawn (no layer); members 0 draws no
// entry; record 200, past 64 KB.
UTEST(panel, PQ_2_close_and_far)
{
    for (int k = 0; k < 4; k++) {
        ASSERT_TRUE(scene("pq2") && board_make());
        FIGURE f = squad(k == 3 ? 200 : 2, k == 2 ? 0 : 1);
        if (k == 1) {
            right_at(100);
        } else {
            key_at(100, k == 0 ? 'O' : 0x1B);
        }
        squad_status_screen(&f);
        if (k == 2) {
            EXPECT_FALSE(text_top_is(tgt->bits, SQ_X + 5, 14, 0x0B, "M2"));
            EXPECT_EQ(N(2 * CHARACTER_SIZE), N(file_tell(g_otc.board_file)));
        } else {
            EXPECT_TRUE(entry_is(tgt->bits, 0, k == 3 ? 200 : 2));
        }
    }
}

// PQ-3: hp_bars 1: 60-pixel bars at (254, y + 8), 31/60 green, 30/60 yellow, 15/60 red.
UTEST(panel, PQ_3_bars)
{
    ASSERT_TRUE(scene("pq3") && board_make());
    const int16_t hp[3] = {31, 30, 15};
    for (int i = 0; i < 3; i++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        snprintf(c.name, sizeof c.name, "B%d", i);
        c.hp = hp[i];
        c.hp_max = 60;
        ASSERT_TRUE(board_set(10 + i, &c));
    }
    g_prefs.hp_bars = 1;
    FIGURE f = squad(10, 3);
    key_at(100, 0x1B);
    squad_status_screen(&f);
    const uint8_t colors[3] = {2, 0x0E, 4};
    for (int i = 0; i < 3; i++) {
        int y = SQ_Y + 10 + 12 + 16 * i;
        EXPECT_EQ(N(colors[i]), N(tgt->bits[y * SW + SQ_X + 72]));
        EXPECT_EQ(N(colors[i]), N(tgt->bits[y * SW + SQ_X + 71 + hp[i] - 1]));
        EXPECT_NE(N(colors[i]), N(tgt->bits[y * SW + SQ_X + 71 + hp[i]]));
    }
}

// PQ-4: first 201, members 2: the second read is short, so its entry repeats the first's.
UTEST(panel, PQ_4_short_read)
{
    ASSERT_TRUE(scene("pq4") && board_make());
    FIGURE f = squad(201, 2);
    key_at(100, 0x1B);
    squad_status_screen(&f);
    EXPECT_TRUE(entry_is(tgt->bits, 0, 201));
    EXPECT_TRUE(entry_is(tgt->bits, 1, 201));
}

// PQ-5: [DR-1.0.1 #326] the file left at its end, then first 202, past it: the seek fails, the read
// is short and leaves the zeroed record, so the entry is a nameless one of AC 10 and HP 0/0. First
// 2, members 1, a tick in: the panel (136 x 120 at (183, 0), the face inside a 2-pixel border)
// filled across its row 60 through row 117, its frame on row 118; the OK button at x 236, its frame
// on x 235; the title's left line (CP_77: from x 187 on row 3, room = (132 - the title's width - 5)
// / 2 - 1 pixels) dark, the face after it; nothing left allocated.
UTEST(panel, PQ_5_box)
{
    ASSERT_TRUE(scene("pq5") && board_make());
    uint8_t last[CHARACTER_SIZE];
    ASSERT_EQ(0, file_seek(g_otc.board_file, 201L * CHARACTER_SIZE, 0));
    ASSERT_EQ(N(CHARACTER_SIZE), N(file_read(g_otc.board_file, last, CHARACTER_SIZE)));
    FIGURE f = squad(202, 1);
    snap_at(60);
    key_at(100, 0x1B);
    squad_status_screen(&f);
    ASSERT_TRUE(snap_taken);
    EXPECT_FALSE(text_top_is(snap_bits, SQ_X + 5, SQ_Y + 14, 0x0B, "M0"));
    EXPECT_FALSE(text_top_is(snap_bits, SQ_X + 5, SQ_Y + 14, 0x0B, "M201"));
    EXPECT_TRUE(text_top_is(snap_bits, SQ_X + 30, SQ_Y + 22, 0x0F, "10"));
    EXPECT_TRUE(text_top_is(snap_bits, SQ_X + 71, SQ_Y + 22, 0x0F, "0"));
    EXPECT_TRUE(text_top_is(snap_bits, SQ_X + 99, SQ_Y + 22, 0x0F, "0"));

    ASSERT_TRUE(scene("pq5b") && board_make());
    f = squad(2, 1);
    size_t live = mem_test_live();
    snap_at(60);
    key_at(100, 0x1B);
    squad_status_screen(&f);
    ASSERT_TRUE(snap_taken);
    uint8_t face = (uint8_t)g_gui_color_face;
    for (int x = SQ_X + 3; x <= SQ_X + 132; x++) {
        EXPECT_EQ(N(face), N(snap_bits[(SQ_Y + 60) * SW + x]));
    }
    EXPECT_NE(N(face), N(snap_bits[(SQ_Y + 118) * SW + SQ_X + 10]));
    EXPECT_EQ(N(face), N(snap_bits[(SQ_Y + 117) * SW + SQ_X + 10]));
    EXPECT_NE(N(face), N(snap_bits[(SQ_Y + 106) * SW + SQ_X + 52]));
    EXPECT_EQ(N(face), N(snap_bits[(SQ_Y + 106) * SW + SQ_X + 53]));
    int room = (132 - text_width("SQUAD STATUS") - 5) >> 1;
    ASSERT_TRUE(room > 2);
    for (int x = SQ_X + 4; x <= SQ_X + 4 + room - 2; x++) {
        EXPECT_EQ(N(g_gui_color_dark), N(snap_bits[(SQ_Y + 3) * SW + x]));
    }
    EXPECT_EQ(N(face), N(snap_bits[(SQ_Y + 3) * SW + SQ_X + 4 + room - 1]));
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// ---------------------------------------------------------------------- PR: the spell report

static CHARACTER orc, bob, bart;

static void report_scene(const char *leaf)
{
    (void)scene(leaf);
    memset(&orc, 0, sizeof orc);
    snprintf(orc.name, sizeof orc.name, "ORC");
    memset(&bob, 0, sizeof bob);
    snprintf(bob.name, sizeof bob.name, "BOB");
    memset(&bart, 0, sizeof bart);
    snprintf(bart.name, sizeof bart.name, "BARTHOLOMEW");
}

// The message box holds texts, each split by the test's model, in colors.
static long lines_are(const char *const *texts, const uint8_t *colors, int n)
{
    static char parts[8][300];
    const char *lines[8];
    uint8_t cols[8];
    int m = 0;
    for (int k = 0; k < n; k++) {
        char head[300];
        char tail[300];
        if (m_split(texts[k], head, tail)) {
            snprintf(parts[m], sizeof parts[0], "%s", head);
            lines[m] = parts[m];
            cols[m++] = colors[k];
            snprintf(parts[m], sizeof parts[0], "%s", tail);
        } else {
            snprintf(parts[m], sizeof parts[0], "%s", texts[k]);
        }
        lines[m] = parts[m];
        cols[m++] = colors[k];
    }
    m_lines(lines, cols, m);
    return msg_diff();
}

static long report(int16_t killed, int16_t injured, int16_t resisted, int16_t damage, CHARACTER *c,
                   uint8_t side, uint8_t members)
{
    msg_reset();
    FIGURE f = {0};
    f.side = side;
    f.members = members;
    spell_result_report(killed, injured, resisted, damage, c, &f);
    return g_otc.msg_line;
}

// PR-1: the resisted: the enemy's 1 and 2; ours alone; ours 2.
UTEST(panel, PR_1_resisted)
{
    report_scene("pr1");
    const uint8_t col[1] = {0x0F};
    EXPECT_EQ(N(1), N(report(0, 0, 1, 0, &orc, 1, 1)));
    const char *const t1[1] = {"1 ORC IS NOT EFFECTED!"};
    EXPECT_EQ(N(-1), N(lines_are(t1, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 2, 0, &orc, 1, 3)));
    const char *const t2[1] = {"2 ORCS ARE NOT EFFECTED!"};
    EXPECT_EQ(N(-1), N(lines_are(t2, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 1, 0, &bob, 0, 1)));
    const char *const t3[1] = {"BOB IS UNEFFECTED."};
    EXPECT_EQ(N(-1), N(lines_are(t3, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 2, 0, &bob, 0, 3)));
    const char *const t4[1] = {"2 of SQUAD BOB ARE UNEFFECTED!"};
    EXPECT_EQ(N(-1), N(lines_are(t4, col, 1)));
    EXPECT_EQ(N(0), N(ev_n));
}

// PR-2: no damage, none resisted: the four uninjured forms by side and members (the "UNIJURED"
// kept); with one resisted only its line.
UTEST(panel, PR_2_uninjured)
{
    report_scene("pr2");
    const uint8_t col[1] = {0x0F};
    EXPECT_EQ(N(1), N(report(0, 0, 0, 0, &orc, 1, 1)));
    const char *const t1[1] = {"THE ORCS ARE UNINJURED."};
    EXPECT_EQ(N(-1), N(lines_are(t1, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 0, 0, &orc, 1, 0)));
    const char *const t2[1] = {"THE ORC IS UNIJURED."};
    EXPECT_EQ(N(-1), N(lines_are(t2, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 0, 0, &bob, 0, 1)));
    const char *const t3[1] = {"BOB'S SQUAD IS UNINJURED."};
    EXPECT_EQ(N(-1), N(lines_are(t3, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 0, 0, &bob, 0, 0)));
    const char *const t4[1] = {"BOB IS UNINJURED."};
    EXPECT_EQ(N(-1), N(lines_are(t4, col, 1)));
    EXPECT_EQ(N(1), N(report(0, 0, 1, 0, &orc, 1, 1)));
}

// PR-3: the killed in E0h, one draw from g_rand each (the death sound).
UTEST(panel, PR_3_killed)
{
    report_scene("pr3");
    const uint8_t col[1] = {0xE0};
    struct {
        CHARACTER *c;
        const char *text;
        int16_t killed;
        uint8_t side, members;
    } rows[4] = {{&orc, " 1 ORC IS KILLED!", 1, 1, 1},
                 {&orc, " 2 ORCS ARE KILLED!", 2, 1, 1},
                 {&bob, " 1 of BOB'S SQUAD IS KILLED!", 1, 0, 2},
                 {&bob, " BOB IS KILLED.", 1, 0, 1}};
    for (int k = 0; k < 4; k++) {
        brand_srand(&g_rand, 0x99);
        BorlandRand copy = g_rand;
        (void)brand_rand(&copy);
        EXPECT_EQ(N(1),
                  N(report(rows[k].killed, 0, 0, 5, rows[k].c, rows[k].side, rows[k].members)));
        const char *const t[1] = {rows[k].text};
        EXPECT_EQ(N(-1), N(lines_are(t, col, 1)));
        EXPECT_EQ(N(copy.seed), N(g_rand.seed));
    }
}

// PR-4: the injured in 0Eh with the damage (the disassembly's argument); the squad's form split
// past 300 pixels.
UTEST(panel, PR_4_injured)
{
    report_scene("pr4");
    const uint8_t col[1] = {0x0E};
    struct {
        CHARACTER *c;
        const char *text;
        int16_t injured;
        uint8_t side, members;
    } rows[4] = {{&orc, " 1 ORC IS INJURED FOR A TOTAL OF 7 DAMAGE.", 1, 1, 1},
                 {&orc, " 2 ORCS ARE INJURED FOR A TOTAL OF 7 DAMAGE.", 2, 1, 1},
                 {&bart, " 2 of BARTHOLOMEW'S SQUAD ARE INJURED FOR A TOTAL OF 7 DAMAGE.", 2, 0, 2},
                 {&bob, " BOB IS INJURED FOR 7.", 1, 0, 1}};
    for (int k = 0; k < 4; k++) {
        (void)report(0, rows[k].injured, 0, 7, rows[k].c, rows[k].side, rows[k].members);
        const char *const t[1] = {rows[k].text};
        EXPECT_EQ(N(-1), N(lines_are(t, col, 1)));
    }
    char head[300];
    char tail[300];
    EXPECT_TRUE(m_split(rows[2].text, head, tail));
}

// PR-5: resisted, killed and injured in that order, the last with the damage 4; damage 3 with
// none: nothing.
UTEST(panel, PR_5_all)
{
    report_scene("pr5");
    EXPECT_EQ(N(3), N(report(1, 1, 1, 4, &orc, 1, 1)));
    const char *const t[3] = {"1 ORC IS NOT EFFECTED!", " 1 ORC IS KILLED!",
                              " 1 ORC IS INJURED FOR A TOTAL OF 4 DAMAGE."};
    const uint8_t col[3] = {0x0F, 0xE0, 0x0E};
    EXPECT_EQ(N(-1), N(lines_are(t, col, 3)));
    EXPECT_EQ(N(0), N(report(0, 0, 0, 3, &orc, 1, 1)));
    EXPECT_EQ(N(-1), N(lines_are(t, col, 0)));
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_panel: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
