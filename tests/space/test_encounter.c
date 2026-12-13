// [DR-1.0.1 #225] space.encounter (TA-1.0.1.8 §4.1, §4.2, §4.3, §4.4, §8, AD-4, AD-9, AD-17,
// AD-18; GD-1.0.1 RL-1, RL-4, RL-5, PD-52, PD-68, AC-32, §13; coding plan CP_225 §4): game/space's
// citadel_ship_load, encounter_generate, combat_crew_hp_load, encounter_start (sf3_encounter.c)
// and combat_panel_setup (sf3_panels.c) against SJ_decomp docs/game/sf3-encounters.md
// "Encounters" and its Quirks, docs/game/sf3-navigation.md "Combat instruments" and CP_225 F-1 to
// F-13's readings of the disassembly, written into the doc_ model below.
//
// Every case starts from the program image of every module the five touch (begin), in virtual
// time on a fixed clock with an observer, with the identity font for every font and a 320 x 200
// target holding an erase buffer, its bitmap filled with a pattern. SCRATCH/<leaf>/game is a
// synthetic installation: ART/SHIPS.SHI (13 records, record r: tonnage 60 + 10r, crew 4 + r to
// 8 + r, hull_max 100 + 10r, maneuver 2, picture 0 for odd r and 11 for even, party and weapons
// far pointers nonzero, slots holding items 50-59), ART/OFFSET.DAT and ART/YOFFSET.DAT,
// ART/ITEMS.ITM (60 records, record i: id i, durability 100 + i), MINENC.MNC (SMALL.md's table with
// level_range 1), ART/MONSTERS.CHR (31 records as space.enemy_crew's), ART/CARGO.CRG (180 records,
// price 100, no market refused) and crafted raw images SHP0S0-8, SHP11S0-8 (w = 1 + view, h 1,
// colours 40h + view and 50h + view), CITADEL (3 x 1, 70h), RADAR (4 x 2, 90h-97h) and OPSF (2 x 2,
// 33h). SCRATCH/<leaf>/current is the current game: DEFAULT.CRW (a count word and crafted records)
// and DEFAULT.PIM (the captain's 16 items, the sceptre on demand); CAPLOG.TMP comes fresh in the
// hand-off store. The base: deep space (no planet), our ship at sys (1000, -700), cell (12, -34),
// x, y (12345, -6789), heading 0, hull 100, picture 11 (the hostility table's zero row); the
// officers ids 1-10, the helmsman 1; no lookout; crafted panel, combat and travel buttons; our
// ship's and the enemy's icon 0 and the frame strip as crafted raw images of their own colours.
//
// The log holds, in order, "line: <text>" with its colour for each EV_TEXT_LINE, "log begin",
// "log end" and "log: <text>" for the captain's log's events, "strip" when view_frame_draw's
// clearvw pixel shows at (2Ch, 0) (the row then cleared). [maintenance #389]
//
// The model (doc_*), from the docs and F-1 to F-13 and independent of src/, holds its own copies
// of the hostility table (OVL02.c's bytes, row 11 zero as SF3.bin has it), the bearings and the
// class names. The callees' results (crew, helm, cargo, options) are T-2.1's and T-2.2's, proven
// in space.enemy and space.enemy_crew; the model reads them from the World after the call.
// encounter_generate's own draws are located from the stream's end: the end seed gives the
// draw count N (the test's own Borland generator), and the suffix is, last first, the mission's
// draw (a lookout and a mission), the placement's 4, the helm-0 speed's (helm 0), the switch's
// (0 or 1) and the hostility's; for personality 6 from the head, the air's draw is the 4th
// (personality 2, ship 1, no crew, helm or cargo draw). The crew kind comes from the head's draws
// by sf3-encounters.md's tables. A row that needs a morale or a hostility runs its seed once, sets
// our hull or picture (read by the morale and the table alone, so the draws stay) and runs again.
//
// Built a second time with SPACE_ENCOUNTER_EXITS as test_space_encounter_exits, whose
// encounter_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. Each
// case writes its marker "<ID> ok" to stderr before its fatal call, and "returned" and exit 99
// after it. main refuses to run without SDL's dummy video driver, which keeps every fatal's box on
// stderr.
//
// [DR-1.0.1 #375] EN-1 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375 §4):
// the call hook's record, set by begin, holds every call Mel reports. encounter_start stops the
// music when the song before was not the combat song 2, and only then (ES_5_songs).
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes, and with it the checks that no log line
// carries its "hook: " prefix; the log stays with its other writers. The paragraphs above that name
// the hook or a stub describe the file before #389.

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

enum { W = 320, H = 200 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 96, LOG_NAME = 160, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;

static DRAWBUF *tgt;

static void log_push(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// The strip's clearvw colour and place (view_frame_draw's (2Ch, 0)); the row cleared once seen.
enum { C_CLEARVW = 0x2B, CLEARVW_X = 0x2C, STRIP_END = 0x45 };

static void observe(void)
{
    if (tgt == NULL) {
        return;
    }
    uint8_t *row = tgt->bits;
    if (row[CLEARVW_X] == C_CLEARVW) {
        log_push("strip", NO_COLOR);
        memset(row + CLEARVW_X, 0, STRIP_END - CLEARVW_X);
    }
}

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    observe();
    if (ev->kind == EV_LOG_BEGIN || ev->kind == EV_LOG_END) {
        log_push(ev->kind == EV_LOG_BEGIN ? "log begin" : "log end", NO_COLOR);
    } else if (ev->kind == EV_LOG_APPEND) {
        snprintf(line, sizeof line, "log: %s", ev->text != NULL ? ev->text : "(NULL)");
        log_push(line, NO_COLOR);
    } else if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_push(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_push(line, NO_COLOR);
    }
}

#ifndef SPACE_ENCOUNTER_EXITS
// The index of the first entry text, or log_n.
static size_t log_find(const char *text)
{
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        if (strcmp(log_names[i], text) == 0) {
            return i;
        }
    }
    return log_n;
}

static int log_lines(void)
{
    int c = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        c += strncmp(log_names[i], "line: ", 6) == 0 ? 1 : 0;
    }
    return c;
}

static void log_dump(void)
{
    fprintf(stderr, "the log (%zu entries):\n", log_n);
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "  %zu %s (%d)\n", i, log_names[i], log_colors[i]);
    }
}
#endif

// The time observer's per-case callback (NULL: none).
static void (*time_cb)(void);

static void time_seen(uint64_t now, void *ctx)
{
    (void)now;
    (void)ctx;
    if (time_cb != NULL) {
        time_cb();
    }
}

// ----------------------------------------------------------------- the synthetic installation

enum {
    SHIP_RECS = 13,
    ITEM_RECS = 60,
    MNC_RECS = 30,
    MNC_REC = 35,
    CHR_RECS = 31,
    CRG_RECS = 180,
    OFF_BYTES = 16 * 16,
    IMG_MAX = 9 + 16,
    SLOTS = 144,
    SENTINEL = 0x5555
};

static void put16(uint8_t *p, int v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)((unsigned)v >> 8);
}

static void put32(uint8_t *p, long v)
{
    for (int i = 0; i < 4; i++) {
        p[i] = (uint8_t)((unsigned long)v >> (8 * i));
    }
}

// SMALL.md's table (space.enemy_crew's copy) with level_range 1.
typedef struct DocKind {
    const char *name;
    int ac, level, archer, unused;
} DocKind;

static const DocKind doc_kinds[MNC_RECS] = {
    {"human", 8, 2, 75, 0},    {"halfling", 8, 1, 75, 0},    {"gnome", 8, 1, 75, 0},
    {"elf", 8, 2, 75, 0},      {"dwarve", 8, 2, 75, 0},      {"aarakocra", 7, 2, 75, 0},
    {"lizard", 7, 2, 75, 0},   {"goblin", 6, 1, 75, 0},      {"hobgoblin", 5, 2, 75, 0},
    {"kobolds", 8, 1, 75, 0},  {"orges", 6, 4, 75, 0},       {"orc", 9, 1, 75, 0},
    {"illithid", 5, 8, 75, 0}, {"beholder", 0, 8, 0, 0},     {"umber", 0, 8, 0, 0},
    {"neogi", 3, 5, 75, 0},    {"neog-master", 5, 20, 0, 0}, {"skeleton", 7, 1, 0, 0},
    {"zombie", 8, 2, 0, 0},    {"ghoul", 6, 2, 0, 0},        {"shadow", 7, 3, 0, 1},
    {"wight", 5, 4, 0, 1},     {"ghast", 4, 4, 0, 0},        {"wraith", 4, 5, 0, 1},
    {"mummy", 3, 6, 0, 1},     {"spectre", 2, 7, 0, 1},      {"vampire", 1, 9, 75, 1},
    {"ghost", 0, 10, 0, 5},    {"lich", 0, 11, 75, 1},       {"lich", 0, 11, 75, 1}};

static SHIP fx_ships[SHIP_RECS];
static uint8_t fx_shi[SHIP_RECS * SHIP_SIZE];
static uint8_t fx_items[ITEM_RECS * ITEM_SIZE];
static uint8_t fx_mnc[MNC_RECS * MNC_REC];
static uint8_t fx_chr[CHR_RECS * CHARACTER_SIZE];
static uint8_t fx_crg[CRG_RECS * CARGO_SIZE];
static uint8_t fx_off[OFF_BYTES], fx_yoff[OFF_BYTES];
static uint8_t fx_shp[2][9][IMG_MAX];
static uint8_t fx_citadel[IMG_MAX], fx_radar[IMG_MAX], fx_opsf[IMG_MAX];
static bool fx_no_citadel, fx_no_radar;

// A raw image of w x h in img's room (MSH.md's header, then w x h pixels of colour c).
static uint8_t *raw_make(uint8_t *img, uint16_t w, uint16_t h, uint8_t c)
{
    memset(img, 0, 9);
    img[4] = (uint8_t)w;
    img[5] = (uint8_t)(w >> 8);
    img[6] = (uint8_t)h;
    img[7] = (uint8_t)(h >> 8);
    memset(img + 9, c, (size_t)w * h);
    return img;
}

static size_t raw_len(const uint8_t *img) { return 9 + (size_t)img[4] * img[6]; }

// The default installation (the header paragraph); a case changes fx_ships before begin.
static void fx_default(void)
{
    for (int r = 0; r < SHIP_RECS; r++) {
        SHIP *s = &fx_ships[r];
        memset(s, 0, sizeof *s);
        s->tonnage = (int16_t)(60 + 10 * r);
        s->crew_min = (uint8_t)(4 + r);
        s->crew_max = (uint8_t)(8 + r);
        s->hull_max = (int16_t)(100 + 10 * r);
        s->hull = 1;
        s->cargo_capacity = (int16_t)(40 + r);
        s->maneuver = 2;
        s->speed = 5;
        s->helm = 4;
        s->picture = (uint8_t)(r % 2 != 0 ? 0 : 11);
        s->party = 0x11223344u;
        s->weapons = 0x55667788u;
        s->type = (uint8_t)r;
        for (int i = 0; i < 10; i++) {
            s->slots[i].item = (int16_t)(50 + i);
            s->slots[i].crew = 1;
        }
        snprintf(s->name, sizeof s->name, "SHIP%d", r);
    }
    for (int i = 0; i < ITEM_RECS; i++) {
        ITEM it;
        memset(&it, 0, sizeof it);
        it.id = (int16_t)i;
        it.durability = (uint8_t)(100 + i);
        snprintf(it.name, sizeof it.name, "ITEM%d", i);
        world_item_write(&it, &fx_items[(size_t)i * ITEM_SIZE]);
    }
    memset(fx_mnc, ' ', sizeof fx_mnc);
    for (int k = 0; k < MNC_RECS; k++) {
        uint8_t *p = &fx_mnc[(size_t)k * MNC_REC];
        memcpy(p, doc_kinds[k].name, strlen(doc_kinds[k].name));
        p[30] = (uint8_t)doc_kinds[k].ac;
        p[31] = (uint8_t)doc_kinds[k].level;
        p[32] = (uint8_t)doc_kinds[k].archer;
        p[33] = (uint8_t)doc_kinds[k].unused;
        p[34] = 1;
    }
    for (int r = 0; r < CHR_RECS; r++) {
        CHARACTER c;
        memset(&c, 0, sizeof c);
        c.id = (int16_t)r;
        c.race = 6;
        c.class_bits = 0x20;
        c.fixed_hp = (int16_t)(1000 + r);
        c.gender = (uint8_t)(r % 3);
        snprintf(c.name, sizeof c.name, "MON%d", r);
        world_character_write(&c, &fx_chr[(size_t)r * CHARACTER_SIZE]);
    }
    memset(fx_crg, 0, sizeof fx_crg);
    for (int r = 0; r < CRG_RECS; r++) {
        uint8_t *p = &fx_crg[(size_t)r * CARGO_SIZE];
        put16(p + 0x00, r);
        put16(p + 0x02, r);
        put32(p + 0x08, 100);
        snprintf((char *)p + 0x1E, 31, "CARGO%d", r);
    }
    for (int i = 0; i < OFF_BYTES; i++) {
        fx_off[i] = (uint8_t)(i % 7);
        fx_yoff[i] = (uint8_t)(i % 5);
    }
    for (int p = 0; p < 2; p++) {
        for (int v = 0; v < 9; v++) {
            raw_make(fx_shp[p][v], (uint16_t)(1 + v), 1, (uint8_t)((p == 0 ? 0x40 : 0x50) + v));
        }
    }
    raw_make(fx_citadel, 3, 1, 0x70);
    raw_make(fx_radar, 4, 2, 0);
    for (int i = 0; i < 8; i++) {
        fx_radar[9 + i] = (uint8_t)(0x90 + i);
    }
    raw_make(fx_opsf, 2, 2, 0x33);
    fx_no_citadel = false;
    fx_no_radar = false;
}

static bool save(const char *dir, const char *name, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    return host_save_file(path, data, n);
}

static bool fx_write(const char *game, const char *art)
{
    for (int r = 0; r < SHIP_RECS; r++) {
        world_ship_write(&fx_ships[r], &fx_shi[(size_t)r * SHIP_SIZE]);
    }
    bool ok = save(art, "SHIPS.SHI", fx_shi, sizeof fx_shi) &&
              save(art, "ITEMS.ITM", fx_items, sizeof fx_items) &&
              save(game, "MINENC.MNC", fx_mnc, sizeof fx_mnc) &&
              save(art, "MONSTERS.CHR", fx_chr, sizeof fx_chr) &&
              save(art, "CARGO.CRG", fx_crg, sizeof fx_crg) &&
              save(art, "OFFSET.DAT", fx_off, sizeof fx_off) &&
              save(art, "YOFFSET.DAT", fx_yoff, sizeof fx_yoff) &&
              save(art, "OPSF.MSH", fx_opsf, raw_len(fx_opsf));
    if (!fx_no_citadel) {
        ok = ok && save(art, "CITADEL.MSH", fx_citadel, raw_len(fx_citadel));
    }
    if (!fx_no_radar) {
        ok = ok && save(art, "RADAR.MSH", fx_radar, raw_len(fx_radar));
    }
    for (int p = 0; p < 2; p++) {
        for (int v = 0; v < 9; v++) {
            char name[32];
            snprintf(name, sizeof name, "SHP%dS%d.MSH", p == 0 ? 0 : 11, v);
            ok = ok && save(art, name, fx_shp[p][v], raw_len(fx_shp[p][v]));
        }
    }
    return ok;
}

// ------------------------------------------------------------------------ the current game

enum { CRW_MAX = 125 };
static CHARACTER cur_sailors[CRW_MAX];
static int cur_count;    // the records written
static int16_t cur_word; // the count word written (cur_word_len bytes of it)
static int cur_word_len;
static ITEM cur_pim[16];

static void cur_default(void)
{
    memset(cur_sailors, 0, sizeof cur_sailors);
    for (int i = 0; i < CRW_MAX; i++) {
        CHARACTER *c = &cur_sailors[i];
        c->id = (int16_t)(200 + i);
        c->hp = (int16_t)(5 + i);
        c->hp_max = 400;
        c->conditions[0].code = (uint8_t)(1 + i % 7);
        c->conditions[9].duration = 9;
        snprintf(c->name, sizeof c->name, "SAILOR%d", i);
    }
    cur_count = 3;
    cur_word = 3;
    cur_word_len = 2;
    memset(cur_pim, 0, sizeof cur_pim);
    for (int i = 0; i < 16; i++) {
        cur_pim[i].id = (int16_t)(1 + i);
    }
}

static uint8_t crw_buf[2 + CRW_MAX * CHARACTER_SIZE];
static size_t crw_len;

static bool cur_write(const char *cur)
{
    put16(crw_buf, cur_word);
    for (int i = 0; i < cur_count; i++) {
        world_character_write(&cur_sailors[i], &crw_buf[2 + (size_t)i * CHARACTER_SIZE]);
    }
    crw_len = cur_count > 0 ? 2 + (size_t)cur_count * CHARACTER_SIZE : (size_t)cur_word_len;
    uint8_t pim[16 * ITEM_SIZE];
    for (int i = 0; i < 16; i++) {
        world_item_write(&cur_pim[i], &pim[(size_t)i * ITEM_SIZE]);
    }
    return save(cur, "DEFAULT.CRW", crw_buf, crw_len) && save(cur, "DEFAULT.PIM", pim, sizeof pim);
}

// ------------------------------------------------------------------------- the crafted state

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

// The crafted buttons: the panel's one (the screen's and the panel's last), the combat and travel
// panels' one each, hidden and enabled.
static GADGET b_panel, b_combat, b_nspace;
static GUI_BUTTON b_panel_rec, b_combat_rec, b_nspace_rec;

static void button_make(GADGET *g, GUI_BUTTON *rec, int16_t id, int16_t x, int16_t group)
{
    memset(g, 0, sizeof *g);
    memset(rec, 0, sizeof *rec);
    g->id = id;
    g->type = 1;
    g->x = x;
    g->y = 150;
    g->w = 20;
    g->h = 16;
    g->flags = 0x80;
    g->state = 0x01;
    g->data = rec;
    rec->group = group;
}

// The icons' and the strip's raw images (2 x 2 in 5Ch and 5Dh; the strip's five 2 x 1 to 6 x 1 in
// 27h-2Bh, clearvw 2Bh).
enum { C_ICON_OWN = 0x5C, C_ICON_ENEMY = 0x5D, RAW_SMALL = 9 + 8 };
static uint8_t raw_icon_own[RAW_SMALL], raw_icon_enemy[RAW_SMALL], raw_strip[5][RAW_SMALL];

static uint8_t pattern(int x, int y) { return (uint8_t)((x * 7 + y * 13) & 0xFF); }

static void fill_pattern(void)
{
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            tgt->bits[y * W + x] = pattern(x, y);
        }
    }
    // The strip's row free of clearvw's colour, so the observer sees only a real draw.
    for (int x = CLEARVW_X; x < STRIP_END; x++) {
        tgt->bits[x] = 0;
    }
}

static char root[PATH_LEN], game[PATH_LEN], art[PATH_LEN], cur[PATH_LEN];

// The base state (the header paragraph).
static void base(void)
{
    g_prefs.difficulty = 1;
    WorldDgroup *d = &g_world.dgroup;
    d->planet_count = 8; // none of the 8 images loaded: the deep-space table

    d->ship_obj.pos.sys_x = 1000;
    d->ship_obj.pos.sys_y = -700;
    d->ship_obj.pos.cell_x = 12;
    d->ship_obj.pos.cell_y = -34;
    d->ship_obj.pos.x = 12345;
    d->ship_obj.pos.y = -6789;
    d->ship_obj.speed = 7;
    d->enemy_obj.alt = 9;
    d->enemy_obj.view = 3;
    d->enemy_obj.spelljamming = 1;
    d->autopilot = 1;
    SF3_GAME *g = &g_world.game;
    g->ship.hull = 100;
    g->ship.hull_max = 100;
    g->ship.picture = 11;
    g->ship.speed = 6;
    g->enemy_helm = 0x7777;
    g->enemy_weapon_count = 0xEE;
    g->crew_attack = 2;
    g->crew_ac = 4;
    g->mission.ship_type = 0xFF;
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &g_party.crew[i];
        c->id = (int16_t)(1 + i);
        c->hp = (int16_t)(101 + i);
        c->hp_max = 400;
        snprintf(c->name, sizeof c->name, "OFF%d", i);
    }
    g_party.crew_positions[2] = 1;
    g_party.crew_alive = 3;
    g_party.avg_level = 5;
    button_make(&b_panel, &b_panel_rec, 0x30, 200, 0x63);
    button_make(&b_combat, &b_combat_rec, 0x40, 200, 0x62);
    button_make(&b_nspace, &b_nspace_rec, 0x41, 230, 0x64);
    b_panel.next = &b_nspace;
    g_screen_buttons = &b_panel;
    g_panel_last_button = &b_panel;
    g_sf3.combat_buttons = &b_combat;
    g_sf3.nspace_buttons = &b_nspace;
    g_sf3.icon_own_ship[0] = raw_make(raw_icon_own, 2, 2, C_ICON_OWN);
    g_sf3.icon_enemy_ship[0] = raw_make(raw_icon_enemy, 2, 2, C_ICON_ENEMY);
    for (int i = 0; i < 5; i++) {
        g_sf3.view_frame_images[i] =
            raw_make(raw_strip[i], (uint16_t)(2 + i), 1, (uint8_t)(0x27 + i));
    }
    g_rand.seed = 1;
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

#ifndef SPACE_ENCOUNTER_EXITS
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

// Every module at its program image, virtual time at 0 with the observer, SCRATCH/<leaf> fresh
// with installation (NULL: the synthetic one) and the current game, the fonts, the target, the
// subscriber, the base state. [maintenance #389]
static void begin_with(const char *leaf, const char *installation)
{
    if (!host_init(true)) {
        exit(98);
    }
    time_cb = NULL;
    host_use_virtual_time(&clock_1993, time_seen, NULL);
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
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    shutdown_init();
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    snprintf(art, sizeof art, "%s/ART", game);
    snprintf(cur, sizeof cur, "%s/current", root);
    if (!host_remove_tree(root) || !host_make_dirs(art) || !host_make_dirs(cur) ||
        !fx_write(game, art) || !cur_write(cur) ||
        !content_set_installation(installation != NULL ? installation : game)) {
        exit(98);
    }
    FilesPlaces places = {NULL, cur};
    files_set_places(&places);
    (void)files_unlink("caplog.tmp");
    if (f_one == NULL) {
        f_one = font_make(6, 5);
    }
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    fill_pattern();
    gui_set_colors(0xB0, 0xB5, 0xBA);
    events_subscribe(on_event, NULL);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    base();
    rec_start(); // [DR-1.0.1 #375]
}

static void begin(const char *leaf) { begin_with(leaf, NULL); }

// The default installation and current game, then begin.
#define BEGIN(leaf)                                                                                \
    do {                                                                                           \
        fx_default();                                                                              \
        cur_default();                                                                             \
        begin(leaf);                                                                               \
    } while (0)

#ifndef SPACE_ENCOUNTER_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}
#endif

// A mission encounter: mission_encounter 1, the flags, the ship type (FFh none).
static void mission_set(uint8_t flags, int ship_type)
{
    g_world.game.mission_encounter = 1;
    g_world.game.mission.flags = flags;
    g_world.game.mission.ship_type = (int16_t)ship_type;
}

#ifndef SPACE_ENCOUNTER_EXITS

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own: the seed after n draws, the i-th draw (1-based) and its
// roll by k.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

static uint32_t seed_after(uint32_t s, long n)
{
    for (long i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t draw_at(uint32_t seed, long i)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF);
}

static int32_t roll_at(uint32_t seed, long i, int32_t k) { return draw_at(seed, i) * k / 0x8000; }

// The draws from seed to end (-1 beyond a million).
static long draws_between(uint32_t seed, uint32_t end)
{
    for (long n = 0; n < 1000000; n++) {
        if (seed == end) {
            return n;
        }
        seed = lcg(seed);
    }
    return -1;
}

// A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    long i;
    int32_t k, lo, hi;
} Roll;

// The first seed from start whose draws give every roll; 0 when none below the bound.
static uint32_t seed_for(uint32_t start, const Roll *want, size_t n)
{
    for (uint32_t s = start; s < start + 20000000u; s++) {
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            int32_t r = roll_at(s, want[j].i, want[j].k);
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

static int w16(long v)
{
    long u = v & 0xFFFF;
    return (int)(u >= 0x8000 ? u - 0x10000 : u);
}

static int s8(uint8_t v) { return v >= 0x80 ? (int)v - 0x100 : (int)v; }

// ------------------------------------------------------------------------------ the model

// OVL02.c's g_hostility_table (12E6), our ship's picture by 29 crew kinds; row 11 zero (SF3.bin).
static const signed char doc_table[348] = {
    -45, -35, -35, -30, -30, -20, -10, 30,  30,  30,  30,  30, 10,  20,  55,  65,  60,  60,  60,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  20,  20, 20,  20,  20,  20,  20,  0,   0,
    0,   0,   0,   -45, 10,  20,  55,  60,  60,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  -50, -35, -35, -35, -30, -30, -30, 60,  60,  60,  60, 60,  -10, 10,  35,  55,  60,  60,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  65, 65,  65,  90,  65,  65,  65,  65,
    65,  65,  65,  60,  0,   30,  -30, -30, 60,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  -45, -35, -35, -30, -30, -20, -10, 55,  55,  55, 55,  50,  30,  20,  35,  75,  80,
    60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, -25, -25, -25, -20, -20, -20, -10,
    35,  35,  35,  35,  30,  10,  20,  30,  45,  60,  60,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  75,  75,  75,  70,  70,  70,  40,  45,  45, 45,  45,  30,  0,   20,  -50, -55,
    -60, 60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  0,   0,   0,   0,   0,   0,
    0,   45,  45,  45,  45,  30,  0,   20,  45,  65,  70,  60, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  60,  -45, -35, -35, -30, -30, -20, -10, 30, 30,  30,  30,  30,  10,  20,  55,
    65,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  60,  -45, -35, -35, -30, -30,
    -20, -10, 55,  55,  55,  55,  50,  30,  20,  35,  75,  80, 60,  60,  60,  60,  60,  60,  60,
    60,  60,  60,  60,  60,  85,  85,  85,  90,  90,  90,  90, 95,  95,  95,  95,  30,  0,   20,
    -50, -55, -60, 60,  60,  60,  60,  60,  60,  60,  60,  60, 60,  60,  60};

static const char *const doc_bearings[8] = {
    "BOW",   "STARBOARD BOW", "STARBOARD", "STARBOARD STERN",
    "STERN", "PORT STERN",    "PORT",      "PORT BOW"};

static const char *const doc_classes[12] = {
    "GALLEON",     "NAUTILOID",  "MAN-O-WAR",  "MIND SPIDER", "TRADESMAN",    "HAMMERSHIP",
    "DEATHSPIDER", "SQUID-SHIP", "WAR GALLEY", "DRAGONFLY",   "QUEEN SPIDER", "SHO LUNG TRADER"};

// sf3-encounters.md's deep-space personality table.
static int doc_band(int d)
{
    return d <= 5 ? 11 : d <= 15 ? 6 : d <= 20 ? 5 : d <= 45 ? 3 : d <= 75 ? 4 : d <= 85 ? 2 : 1;
}

// Personality 5's undead by a d100.
static int doc_undead(int d)
{
    return d <= 2    ? 19
           : d <= 5  ? 20
           : d <= 15 ? 21
           : d <= 20 ? 22
           : d <= 30 ? 23
           : d <= 50 ? 24
           : d <= 70 ? 25
                     : 26;
}

// The crew kind of personality p from draw *i on (sf3-encounters.md's ship-and-kind table).
static int doc_case_kind(uint32_t s, long *i, int p)
{
    for (;;) {
        switch (p) {
        case 2:
        case 10:
            return 3;
        case 6:
        case 8:
            return 0;
        case 3: {
            int d = roll_at(s, (*i)++, 100);
            if (d < 6) {
                return roll_at(s, (*i)++, 12);
            }
            return d < 11 ? 6 : d < 26 ? 0 : d < 56 ? 15 : 12;
        }
        case 4: {
            int d = roll_at(s, (*i)++, 100);
            if (d > 60) {
                return 0;
            }
            if (d > 40) {
                return 12;
            }
            if (d > 25) {
                return 6;
            }
            if (d > 15) {
                return roll_at(s, (*i)++, 11);
            }
            if (d > 5) {
                return 15;
            }
            p = 5;
            break;
        }
        case 5:
            return doc_undead(roll_at(s, (*i)++, 100));
        case 7:
        case 9: {
            int d = roll_at(s, (*i)++, 100);
            if (d > 50) {
                p = 4;
            } else if (d > 30) {
                p = 3;
            } else if (d > 10) {
                return 15;
            } else {
                p = 5;
            }
            break;
        }
        default:
            (*i)++;
            return roll_at(s, (*i)++, 5);
        }
    }
}

// The crew kind of a generate from seed s on the World as set (deep space; the mission's and the
// story's overrides).
static int doc_kind(uint32_t s)
{
    const WorldDgroup *d = &g_world.dgroup;
    const SF3_GAME *g = &g_world.game;
    if (d->story_stage == 3 && d->story_arg != 0) {
        return 28;
    }
    long i = 1;
    int p = doc_band(roll_at(s, i++, 100));
    if (d->in_asteroid_field != 0) {
        p = 4;
    }
    if (g->mission_encounter != 0) {
        p = (g->mission.flags & 0x80) != 0 ? 5 : (g->mission.flags & 0x60) != 0 ? 3 : 4;
    }
    if (d->story_stage == 1 && d->story_trigger != 0) {
        p = 4;
    }
    if (p == 6 || p == 7 || p == 9) {
        int r = roll_at(s, i++, 100);
        p = r < 16 ? 7 : r < 56 ? 6 : 9;
    }
    i++; // the random type
    int k = doc_case_kind(s, &i, p);
    if (g->mission_encounter != 0 && (g->mission.flags & 0x20) != 0) {
        k = 15;
    }
    if (d->story_stage == 1 && d->story_trigger != 0) {
        k = 0;
    }
    if ((d->story_stage == 5 && d->story_count != 0) ||
        (d->story_stage == 6 && d->story_arg != 0) || (d->story_stage == 7 && d->story_arg != 0)) {
        k = 15;
    }
    if (d->story_stage == 9) {
        k = 3;
    }
    return k;
}

// The morale (step 6 of sf3-encounters.md; F-5's widths) from the World after the call.
static int doc_morale(void)
{
    const SF3_GAME *g = &g_world.game;
    long m = (long)g->enemy.hull - g->ship.hull;
    m += (long)g_world.enemy_crew.enemy_crew_alive - g_party.crew_alive;
    m += (long)s8(g->enemy_avg_level) - g_party.avg_level;
    m += 2L * ((long)g->crew_attack - g->enemy_crew_attack);
    m += (long)g->crew_ac - g->enemy_crew_ac;
    return w16(m);
}

static bool doc_citadel(void)
{
    return g_world.dgroup.story_stage == 3 && g_world.dgroup.story_arg != 0;
}

// The size of a tonnage (step 4).
static int doc_size(int t)
{
    if (t > 40) {
        int s = w16(1500 + w16((long)t * 33) - 1320);
        return s > 3500 ? 3500 : s;
    }
    int s = t < 40 ? w16(1500 - w16((40L - t) * 33)) : 1500;
    return s < 1100 ? 1100 : s;
}

// The air of a record (step 3; F-4: the 16-bit shift, the signed division).
static int doc_air(int t, int cmin, int cmax)
{
    int half = (cmin + cmax) >> 1;
    return w16((long)(uint16_t)t << 6) / half;
}

// The expected own results of one generate.
typedef struct DocEg {
    bool ok;
    int hostility, hostility_start, tactic, speed, heading;
    long x, y;
    long hidx;  // the hostility's draw
    long first; // the placement's first draw
    char line[64];
    char kind_line[64];
} DocEg;

// The starting tactic and the switch (step 7; F-5), the switch's draw r (when needs is set: one
// is needed). Returns the tactic.
static int doc_switch(int pers, int morale, int host, uint32_t s, long ri, bool *needs)
{
    int t = host < 31 ? 3 : host < 67 ? 2 : 0;
    *needs = false;
    if (pers > 11) {
        return t;
    }
    switch (pers) {
    case 2:
    case 10:
        if (morale < -30 && t == 0) {
            t = 4;
        }
        break;
    case 3:
        if (morale < -5 && t == 0) {
            t = 4;
        }
        if (morale > 20) {
            t = 1;
        }
        if (t == 2 || t == 3) {
            *needs = true;
            if (roll_at(s, ri, 100) < 90) {
                t = 5;
            }
        }
        break;
    case 4:
        if (morale > 20) {
            *needs = true;
            t = roll_at(s, ri, 100) < 50 ? 0 : 1;
        }
        if (g_world.dgroup.story_stage == 1) {
            t = 3;
        }
        break;
    case 5: {
        *needs = true;
        int d = roll_at(s, ri, 100);
        t = d > 35 ? 0 : d > 20 ? 5 : 1;
        break;
    }
    case 6:
    case 7:
    case 8:
        t = 6;
        break;
    case 9:
        t = 1;
        break;
    case 11:
        break;
    default:
        if (morale < 0 && t == 0) {
            t = 4;
        }
        break;
    }
    return t;
}

// The hostility (step 7; F-2, F-5) from the draw at hi.
static int doc_hostility(int pers, int kind, int morale, uint32_t s, long hi)
{
    int32_t r = draw_at(s, hi);
    long h = (pers == 0 || pers == 1) ? r * 75L / 0x8000 : r * 85L / 0x8000 + 15;
    h += doc_table[g_world.game.ship.picture * 29 + kind];
    if (kind > 11) {
        h += morale / 3;
    }
    return w16(h);
}

// The heading toward our ship at (0, 0) from (x, y) (F-8, util's fix_asin and dist_approx).
static int doc_heading(long x, long y)
{
    int32_t dx = (int32_t)-x;
    int32_t dy = (int32_t)-y;
    int32_t dist = dist_approx(dx, dy);
    int32_t q = dx * 4096 / dist;
    uint16_t w = (uint16_t)((uint32_t)q & 0xFFFFu);
    int a = w >= 0x8000u ? -fix_asin((uint16_t)(0x10000u - w)) : fix_asin(w);
    if (dx <= 0 && dy < 0) {
        a = 0x200 - a;
    } else if (dx < 0 && dy >= 0) {
        a = a + 0x400;
    } else if (dx > 0 && dy < 0) {
        a = 0x200 - a;
    }
    return a & 0x3FF;
}

// The model's results for a generate from seed to end with crew kind kind; sceptre: the captain
// carries it; known: the hostility's draw when a probe gave it (0: located from the end, which
// personality 3 can leave two ways: its switch draws only for tactics 2 and 3).
static DocEg doc_eg(uint32_t seed, uint32_t end, int kind, bool sceptre, long known)
{
    DocEg e;
    memset(&e, 0, sizeof e);
    const SF3_GAME *g = &g_world.game;
    long n = draws_between(seed, end);
    int lookout = g_party.crew_positions[5] != 0;
    int m = lookout && g->mission_encounter != 0 ? 1 : 0;
    int h0 = g->enemy.helm == 0 ? 1 : 0;
    int pers = g->enemy_type;
    int morale = doc_morale();
    int found = 0;
    for (int t = 0; t <= 1; t++) {
        long hi = n - m - 4 - h0 - t;
        if (hi < 1 || (known != 0 && hi != known)) {
            continue;
        }
        int host = doc_hostility(pers, kind, morale, seed, hi);
        bool needs = false;
        int tac = doc_switch(pers, morale, host, seed, hi + 1, &needs);
        if (needs == (t == 1)) {
            found++;
            e.hostility = host;
            e.hostility_start = host;
            if (pers == 4 && g_world.dgroup.story_stage == 1) {
                e.hostility = 5;
            }
            e.tactic = tac;
            e.hidx = hi;
        }
    }
    e.ok = found == 1;
    if (!e.ok) {
        fprintf(stderr, "doc_eg: %d consistent readings of the suffix (n %ld)\n", found, n);
    }
    int st = g_world.dgroup.enemy_ship_type;
    if ((st == 4 || st == 7) && sceptre) {
        e.tactic = 3;
        e.hostility = 20;
    }
    if (g_world.dgroup.story_stage == 9) {
        e.tactic = 3;
        e.hostility = 20;
    }
    e.speed = s8(g->enemy.speed);
    if (h0 != 0) {
        e.speed = roll_at(seed, n - m - 4, 3) + 1;
    }
    if (doc_citadel()) {
        e.speed = 0;
    }
    e.first = n - m - 3;
    long v[2];
    for (int k = 0; k < 2; k++) {
        int sign = roll_at(seed, e.first + 2 * k, 100);
        int mag = roll_at(seed, e.first + 2 * k + 1, 2000);
        v[k] = sign < 50 ? mag + 2000 : -2000 - mag;
    }
    e.x = v[0];
    e.y = v[1];
    e.heading = doc_heading(e.x, e.y);
    if (lookout) {
        int rel =
            (((((e.heading + 0x20) & 0x3FF) + 0x200 - (uint16_t)g_world.dgroup.ship_obj.heading)) &
             0x3FF) >>
            7;
        snprintf(e.line, sizeof e.line, "line: CAPTAIN! SHIP OFF THE %s.", doc_bearings[rel]);
        if (m != 0) {
            e.tactic = roll_at(seed, n, 100) < 50 ? 0 : 1;
            uint8_t f = g->mission.flags;
            if ((f & 0x80) != 0) {
                snprintf(e.kind_line, sizeof e.kind_line, "line: ITS AN EVIL UNDEAD GHOST SHIP!");
            } else {
                snprintf(e.kind_line, sizeof e.kind_line, "line: ITS A %s!",
                         (f & 0x20) != 0   ? " NEOGI"
                         : (f & 0x40) != 0 ? " SLAVER"
                                           : " PIRATE");
            }
        }
    }
    return e;
}

#define CHECK(cond, ...)                                                                           \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            fprintf(stderr, "check failed: %s: ", #cond);                                          \
            fprintf(stderr, __VA_ARGS__);                                                          \
            fprintf(stderr, "\n");                                                                 \
            ok = false;                                                                            \
        }                                                                                          \
    } while (0)

static long morale_without_hull(void);

// One generate run: the seed, the end seed.
typedef struct Eg {
    uint32_t seed, end;
    int kind;
    bool sceptre;
    DocEg doc;
} Eg;

// The World's view before a run that the checks need: our sys and cell.
static SPACE_POS pos_before;

static Eg eg_go_known(uint32_t seed, bool sceptre, long known)
{
    Eg e;
    memset(&e, 0, sizeof e);
    e.seed = seed;
    e.sceptre = sceptre;
    e.kind = doc_kind(seed);
    pos_before = g_world.dgroup.ship_obj.pos;
    g_rand.seed = seed;
    encounter_generate();
    e.end = g_rand.seed;
    e.doc = doc_eg(seed, e.end, e.kind, sceptre, known);
    return e;
}

static Eg eg_go(uint32_t seed, bool sceptre) { return eg_go_known(seed, sceptre, 0); }

// A probe of seed (our hull -20000: the morale above 20, so the switch draws for personalities 4
// and 5 only, and personality 3's tactic is 1): the hostility's draw, located without doubt, and
// the morale without our hull in *base.
static long eg_probe(uint32_t seed, long *base)
{
    g_world.game.ship.hull = -20000;
    Eg e = eg_go(seed, false);
    *base = morale_without_hull();
    const SF3_GAME *g = &g_world.game;
    long n = draws_between(e.seed, e.end);
    int m = g_party.crew_positions[5] != 0 && g->mission_encounter != 0 ? 1 : 0;
    int h0 = g->enemy.helm == 0 ? 1 : 0;
    int t = g->enemy_type == 4 || g->enemy_type == 5 ? 1 : 0;
    return n - m - 4 - h0 - t;
}

// Every own result of the run against the model and the fixture (the header paragraph).
static bool eg_check(const Eg *e)
{
    bool ok = e->doc.ok;
    const WorldDgroup *d = &g_world.dgroup;
    const SF3_GAME *g = &g_world.game;
    const DocEg *x = &e->doc;
    CHECK(g->hostility == x->hostility, "hostility %d, want %d", g->hostility, x->hostility);
    CHECK(g->hostility_start == x->hostility_start, "start %d, want %d", g->hostility_start,
          x->hostility_start);
    CHECK(g->enemy_tactic == x->tactic, "tactic %d, want %d", g->enemy_tactic, x->tactic);
    CHECK(g->enemy_morale == doc_morale(), "morale %d, want %d", g->enemy_morale, doc_morale());
    CHECK(d->enemy_obj.speed == x->speed, "speed %d, want %d", d->enemy_obj.speed, x->speed);
    CHECK(d->enemy_obj.pos.x == x->x && d->enemy_obj.pos.y == x->y,
          "at (%ld, %ld), want (%ld, %ld)", (long)d->enemy_obj.pos.x, (long)d->enemy_obj.pos.y,
          x->x, x->y);
    CHECK(d->enemy_obj.heading == x->heading, "heading %d, want %d", d->enemy_obj.heading,
          x->heading);
    CHECK(d->ship_obj.pos.x == 0 && d->ship_obj.pos.y == 0, "our x, y not 0");
    CHECK(d->enemy_obj.pos.sys_x == pos_before.sys_x &&
              d->enemy_obj.pos.sys_y == pos_before.sys_y &&
              d->enemy_obj.pos.cell_x == pos_before.cell_x &&
              d->enemy_obj.pos.cell_y == pos_before.cell_y,
          "the enemy's square or cell");
    CHECK(d->enemy_obj.alt == 0 && d->enemy_obj.view == 0 && d->enemy_obj.spelljamming == 0,
          "alt, view, spelljamming");
    CHECK(d->autopilot == 0, "autopilot");
    CHECK(g->enemy_helm == 0, "enemy_helm %d", g->enemy_helm);
    CHECK(d->enemy_present == 1, "enemy_present");
    CHECK(g->enemy.party == 0, "enemy.party");
    if (g->enemy_type == 6) {
        CHECK(g->enemy_weapon_count == 0, "enemy_weapon_count %d", g->enemy_weapon_count);
    }
    int st = d->enemy_ship_type;
    if (doc_citadel()) {
        CHECK(st == 0, "enemy_ship_type %d", st);
        CHECK(g->enemy.air == 170 && g->enemy.air_quality == 0, "the citadel's air %d",
              g->enemy.air);
        CHECK(d->enemy_obj.size == doc_size(200), "size %d", d->enemy_obj.size);
        CHECK(g->enemy_type == 8, "personality %d", g->enemy_type);
        CHECK(d->enemy_obj.kind == 6, "kind %d", d->enemy_obj.kind);
    } else {
        CHECK(st >= 1 && st < SHIP_RECS, "enemy_ship_type %d", st);
        if (st >= 1 && st < SHIP_RECS) {
            const SHIP *r = &fx_ships[st];
            int air = doc_air(r->tonnage, r->crew_min, r->crew_max);
            if (g->enemy_type == 6 && g->enemy.air_quality == 3) {
                CHECK(g->enemy.air == 0, "the ghost's air %d", g->enemy.air);
            } else {
                CHECK(g->enemy.air == air && g->enemy.air_quality == 0, "air %d (%d), want %d",
                      g->enemy.air, g->enemy.air_quality, air);
            }
            CHECK(d->enemy_obj.size == doc_size(r->tonnage), "size %d, want %d", d->enemy_obj.size,
                  doc_size(r->tonnage));
            CHECK(d->enemy_obj.kind == 0, "kind %d", d->enemy_obj.kind);
        }
        CHECK(s8(g->enemy.speed) >= 3, "speed byte %d", s8(g->enemy.speed));
        CHECK(s8(g->enemy.maneuver) <= 5, "maneuver %d", s8(g->enemy.maneuver));
        CHECK(g->enemy_speed == g->enemy.speed && g->enemy_maneuver == g->enemy.maneuver,
              "the copies");
    }
    // The lines: the lookout's, the kind's, the citadel's; none without a lookout.
    int want_lines = x->line[0] != 0 ? 1 : 0;
    if (x->line[0] != 0) {
        size_t at = log_find(x->line);
        CHECK(at < log_n && log_colors[at] == 4, "no %s in colour 4", x->line);
    }
    if (x->kind_line[0] != 0) {
        want_lines++;
        size_t at = log_find(x->kind_line);
        CHECK(at < log_n && log_colors[at] == 4, "no %s", x->kind_line);
    }
    if (x->line[0] != 0 && doc_citadel()) {
        want_lines++;
        size_t at = log_find("line: ITS A DWARVEN CITADEL!!");
        CHECK(at < log_n && log_colors[at] == 0x0F, "no citadel line");
    }
    CHECK(log_lines() == want_lines, "%d lines, want %d", log_lines(), want_lines);
    if (!ok) {
        fprintf(stderr, "seed %lu: personality %d, kind %d, draws %ld, hostility draw %ld\n",
                (unsigned long)e->seed, g->enemy_type, e->kind, draws_between(e->seed, e->end),
                x->hidx);
        log_dump();
    }
    return ok;
}

// A run's hostility draw value and the base of the morale without our hull (for a second run).
static long morale_without_hull(void) { return doc_morale() + (long)g_world.game.ship.hull; }

// --------------------------------------------------------------------- CS: citadel_ship_load

// A 16-byte block for an image slot.
static uint8_t *block(void)
{
    uint8_t *b = mem_alloc("image", 16);
    if (b == NULL) {
        exit(98);
    }
    memset(b, 0xAB, 16);
    return b;
}

static bool image_is(const uint8_t *img, const uint8_t *want)
{
    return img != NULL && memcmp(img, want, raw_len(want)) == 0;
}

// CS-1: a local SHIP of 5Ah bytes, ITEM[10] (ids 1-10), [0] and [1] blocks, enemy_ship_type 5:
// the ship zero but hull and hull_max 2000 and weapons_items; the ids 0, [9]'s name kept; [0]
// CITADEL's bytes ([0]'s block freed), [1] kept; type 0, kind 6; g_world's enemy 'b', 200, 0, 70,
// 80, 63h (the local ship's those 0).
UTEST(encounter, CS_1_citadel)
{
    BEGIN("cs1");
    static SHIP s;
    memset(&s, 0x5A, sizeof s);
    static ITEM wpn[10];
    memset(wpn, 0x33, sizeof wpn);
    for (int i = 0; i < 10; i++) {
        wpn[i].id = (int16_t)(1 + i);
        snprintf(wpn[i].name, sizeof wpn[i].name, "W%d", i);
    }
    uint8_t *b1 = block();
    g_sf3.enemy_ship_images[0] = block();
    g_sf3.enemy_ship_images[1] = b1;
    g_world.dgroup.enemy_ship_type = 5;
    size_t live = mem_test_live();
    citadel_ship_load(&s, wpn);
    static SHIP want;
    memset(&want, 0, sizeof want);
    want.hull = 2000;
    want.hull_max = 2000;
    want.weapons_items = wpn;
    EXPECT_EQ(0, memcmp(&want, &s, sizeof s));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(wpn[i].id));
        EXPECT_EQ(N(0x3333), N(wpn[i].weight));
    }
    EXPECT_STREQ("W9", wpn[9].name);
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], fx_citadel));
    EXPECT_TRUE(g_sf3.enemy_ship_images[1] == b1);
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_ship_type));
    EXPECT_EQ(N(6), N(g_world.dgroup.enemy_obj.kind));
    const SHIP *e = &g_world.game.enemy;
    EXPECT_EQ(N('b'), N(e->picture));
    EXPECT_EQ(N(200), N(e->tonnage));
    EXPECT_EQ(N(0), N(e->speed));
    EXPECT_EQ(N(70), N(e->crew_min));
    EXPECT_EQ(N(80), N(e->crew_max));
    EXPECT_EQ(N(0x63), N(e->type));
}

// CS-2: weapons NULL, [0] NULL, ship = &enemy (5Ah): weapons_items NULL, no free (one block more,
// CITADEL's), both effects on the one record.
UTEST(encounter, CS_2_citadel_on_enemy)
{
    BEGIN("cs2");
    SHIP *e = &g_world.game.enemy;
    memset(e, 0x5A, sizeof *e);
    size_t live = mem_test_live();
    citadel_ship_load(e, NULL);
    EXPECT_TRUE(e->weapons_items == NULL);
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], fx_citadel));
    EXPECT_EQ(N(2000), N(e->hull));
    EXPECT_EQ(N(2000), N(e->hull_max));
    EXPECT_EQ(N('b'), N(e->picture));
    EXPECT_EQ(N(200), N(e->tonnage));
    EXPECT_EQ(N(70), N(e->crew_min));
    EXPECT_EQ(N(80), N(e->crew_max));
    EXPECT_EQ(N(0x63), N(e->type));
    EXPECT_EQ(N(0), N(e->weapons));
    EXPECT_EQ(N(0), N(e->cargo_capacity));
}

// ------------------------------------------------------------------- EG: encounter_generate

// EG-1: [0] and [8] blocks, [4] NULL, the others blocks: all freed and cleared, then
// SHP<picture>S0-8 loaded ([8] its own bytes); the object's kind 0 (from 7).
UTEST(encounter, EG_1_images)
{
    BEGIN("eg1");
    mission_set(0, 0);
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = i == 4 ? NULL : block();
    }
    g_world.dgroup.enemy_obj.kind = 7;
    size_t live = mem_test_live();
    Eg e = eg_go(1, false);
    EXPECT_TRUE(eg_check(&e));
    int p = fx_ships[1].picture == 0 ? 0 : 1;
    for (int i = 0; i < 9; i++) {
        EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[i], fx_shp[p][i]));
    }
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.kind));
}

// EG-2: missions of ship types 0 and 11: records 1 and 12 as ship_load gives them (the name, the
// hull at hull_max, the weapons' items 50-59 with flags 40h); enemy_present 1; enemy_ship_type 1,
// 12; enemy.party 0; air_quality 0; enemy_helm 0 (from 7777h); the copies.
UTEST(encounter, EG_2_mission_ships)
{
    static const int types[2] = {0, 11};
    for (int t = 0; t < 2; t++) {
        BEGIN("eg2");
        mission_set(0, types[t]);
        Eg e = eg_go(77, false);
        EXPECT_TRUE(eg_check(&e));
        const SHIP *s = &g_world.game.enemy;
        const SHIP *r = &fx_ships[types[t] + 1];
        EXPECT_EQ(N(types[t] + 1), N(g_world.dgroup.enemy_ship_type));
        EXPECT_STREQ(r->name, s->name);
        EXPECT_EQ(N(r->hull_max), N(s->hull));
        EXPECT_EQ(N(r->tonnage), N(s->tonnage));
        EXPECT_TRUE(s->weapons_items == g_world.game.enemy_weapons);
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(50 + i), N(g_world.game.enemy_weapons[i].id));
        }
        EXPECT_EQ(N(0x40), N(g_world.game.enemy_weapons[9].flags & 0x40));
    }
}

// EG-3: the air: tonnage 75 with 37 + 38 129; 512 with 37 + 38 -885 (the shift's wrap); 75 with
// 1 + 1 4800 (the half-sum 1).
UTEST(encounter, EG_3_air)
{
    static const struct {
        int tons, cmin, cmax, air;
    } rows[3] = {{75, 37, 38, 129}, {512, 37, 38, -885}, {75, 1, 1, 4800}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        fx_default();
        cur_default();
        fx_ships[3].tonnage = (int16_t)rows[i].tons;
        fx_ships[3].crew_min = (uint8_t)rows[i].cmin;
        fx_ships[3].crew_max = (uint8_t)rows[i].cmax;
        begin("eg3");
        mission_set(0, 2);
        Eg e = eg_go(5, false);
        EXPECT_TRUE(eg_check(&e));
        EXPECT_EQ(N(rows[i].air), N(g_world.game.enemy.air));
        EXPECT_EQ(N(0), N(g_world.game.enemy.air_quality));
    }
}

// EG-4: personality 6 from deep space (draws 1 in 6-15, 2 in 16-55), the air's draw the 4th: 39
// air 0 with quality 3; 40 the record's air with 0. enemy_weapon_count 0; tactic 6; the ten flags
// and slot items 0 ([0], [9]); helm 0.
UTEST(encounter, EG_4_ghost_air)
{
    for (int r = 39; r <= 40; r++) {
        Roll want[3] = {{1, 100, 6, 15}, {2, 100, 16, 55}, {4, 100, r, r}};
        uint32_t seed = seed_for(1, want, 3);
        ASSERT_NE(N(0), N(seed));
        BEGIN("eg4");
        Eg e = eg_go(seed, false);
        EXPECT_TRUE(eg_check(&e));
        const SF3_GAME *g = &g_world.game;
        EXPECT_EQ(N(6), N(g->enemy_type));
        if (r == 39) {
            EXPECT_EQ(N(0), N(g->enemy.air));
            EXPECT_EQ(N(3), N(g->enemy.air_quality));
        } else {
            int st = g_world.dgroup.enemy_ship_type;
            EXPECT_EQ(
                N(doc_air(fx_ships[st].tonnage, fx_ships[st].crew_min, fx_ships[st].crew_max)),
                N(g->enemy.air));
            EXPECT_EQ(N(0), N(g->enemy.air_quality));
        }
        EXPECT_EQ(N(6), N(g->enemy_tactic));
        for (int i = 0; i < 10; i++) {
            EXPECT_EQ(N(0), N(g->enemy_weapons[i].flags));
            EXPECT_EQ(N(0), N(g->enemy.slots[i].item));
        }
        EXPECT_EQ(N(0), N(g->enemy.helm));
    }
}

// EG-5: the size by tonnage 27, 28, 39, 40, 41, 100, 101: 1100, 1104, 1467, 1500, 1533, 3480,
// 3500.
UTEST(encounter, EG_5_size)
{
    static const int rows[7][2] = {{27, 1100}, {28, 1104},  {39, 1467}, {40, 1500},
                                   {41, 1533}, {100, 3480}, {101, 3500}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        fx_default();
        cur_default();
        fx_ships[4].tonnage = (int16_t)rows[i][0];
        begin("eg5");
        mission_set(0, 3);
        Eg e = eg_go(11, false);
        EXPECT_TRUE(eg_check(&e));
        EXPECT_EQ(N(rows[i][1]), N(g_world.dgroup.enemy_obj.size));
    }
}

// EG-6: personality 6 (sailing crew 0, no option bit set): crew_min 0, 1, 2, 3, 4 adds 0, 1, 2,
// 2, 3 to maneuver 0; maneuver 3 with crew_min 4 is capped at 5 from 6; the speed 0 of no helm
// raised to 3. The clamp's both sides: a mission of personality 4 with humans (kind 0, head draw 3
// above 60) whose MINENC.MNC level is 4, 6, 8 (level_range 1: the enemy's level), the major helm
// (4) of a hull_max of 50 or more giving level / 2: 2 raised to 3, 3 kept, 4 kept. [DR-1.0.1 #252]
// Level 7: 3 (7 / 2, truncating; the audit's OFF-211b02f6: level 8 gives 4).
UTEST(encounter, EG_6_maneuver)
{
    static const int speeds[4][2] = {{4, 3}, {6, 3}, {8, 4}, {7, 3}};
    Roll humans[1] = {{3, 100, 61, 99}};
    uint32_t hseed = seed_for(1, humans, 1);
    ASSERT_NE(N(0), N(hseed));
    for (size_t i = 0; i < COUNT(speeds); i++) {
        fx_default();
        cur_default();
        fx_mnc[0 * MNC_REC + 31] = (uint8_t)speeds[i][0];
        begin("eg6s");
        mission_set(0, 2);
        Eg e = eg_go(hseed, false);
        EXPECT_EQ(N(0), N(e.kind));
        EXPECT_EQ(N(speeds[i][0]), N(g_world.enemy_crew.enemy_level));
        EXPECT_EQ(N(4), N(g_world.game.enemy.helm));
        EXPECT_TRUE(eg_check(&e));
        EXPECT_EQ(N(speeds[i][1]), N(g_world.game.enemy.speed));
        EXPECT_EQ(N(speeds[i][1]), N(g_world.game.enemy_speed));
        EXPECT_EQ(N(speeds[i][1]), N(g_world.dgroup.enemy_obj.speed));
    }
    static const int rows[6][3] = {{0, 0, 0}, {1, 0, 1}, {2, 0, 2},
                                   {3, 0, 2}, {4, 0, 3}, {4, 3, 5}};
    int checked = 0;
    for (size_t i = 0; i < COUNT(rows); i++) {
        uint32_t start = 1;
        for (int tries = 0; tries < 40; tries++) {
            Roll want[2] = {{1, 100, 6, 15}, {2, 100, 16, 55}};
            uint32_t seed = seed_for(start, want, 2);
            ASSERT_NE(N(0), N(seed));
            start = seed + 1;
            fx_default();
            cur_default();
            for (int r = 0; r < SHIP_RECS; r++) {
                fx_ships[r].crew_min = (uint8_t)rows[i][0];
                fx_ships[r].maneuver = (uint8_t)rows[i][1];
            }
            begin("eg6");
            Eg e = eg_go(seed, false);
            if (g_world.game.enemy.options != 0) {
                continue; // an option moved the maneuver: another seed
            }
            EXPECT_TRUE(eg_check(&e));
            EXPECT_EQ(N(rows[i][2]), N(g_world.game.enemy.maneuver));
            EXPECT_EQ(N(3), N(g_world.game.enemy.speed));
            checked++;
            break;
        }
    }
    EXPECT_EQ(N(COUNT(rows)), N(checked));
}

// EG-7: the morale's terms: our avg_level 200 (zero-extended: -200 + the enemy's), crew_attack -5,
// crew_ac -3, our hull 30: the 16-bit sum by the model.
UTEST(encounter, EG_7_morale)
{
    BEGIN("eg7");
    mission_set(0, 4);
    g_party.avg_level = 200;
    g_world.game.crew_attack = -5;
    g_world.game.crew_ac = -3;
    g_world.game.ship.hull = 30;
    Eg e = eg_go(21, false);
    EXPECT_TRUE(eg_check(&e));
    long m = (long)g_world.game.enemy.hull - 30 + ((long)g_world.enemy_crew.enemy_crew_alive - 3) +
             ((long)s8(g_world.game.enemy_avg_level) - 200) +
             2L * (-5 - (long)g_world.game.enemy_crew_attack) +
             (-3 - (long)g_world.game.enemy_crew_ac);
    EXPECT_EQ(N(w16(m)), N(g_world.game.enemy_morale));
}

// EG-8: the table and the kind: our picture 0 against a human crew reads row 0's -45 (kind 0);
// the citadel (kind 28) with our picture 10 reads 60 (index 318) and with 11 index 347's 0
// (SF3.bin; the plan's 60 is index 318's); illithids (kind 12) at morale -7 add -2, humans (kind
// 0) and orcs (kind 11, the comparison's other side) at the same morale nothing.
UTEST(encounter, EG_8_table)
{
    // Picture 0, a mission of personality 4 with humans (head draw 3 above 60).
    Roll humans[1] = {{3, 100, 61, 99}};
    uint32_t seed = seed_for(1, humans, 1);
    BEGIN("eg8a");
    mission_set(0, 2);
    g_world.game.ship.picture = 0;
    Eg e = eg_go(seed, false);
    EXPECT_EQ(N(0), N(e.kind));
    EXPECT_TRUE(eg_check(&e));
    // The citadel with our picture 10 and 11.
    static const int pics[2] = {10, 11};
    for (int p = 0; p < 2; p++) {
        BEGIN("eg8b");
        g_world.dgroup.story_stage = 3;
        g_world.dgroup.story_arg = 1;
        g_world.game.ship.picture = (uint8_t)pics[p];
        e = eg_go(33, false);
        EXPECT_EQ(N(28), N(e.kind));
        EXPECT_TRUE(eg_check(&e));
        int base =
            doc_hostility(8, 28, doc_morale(), e.seed, e.doc.hidx) - doc_table[pics[p] * 29 + 28];
        EXPECT_EQ(N(base + (p == 0 ? 60 : 0)), N(g_world.game.hostility_start));
    }
    // Kind 12 and kind 0 at morale -7 (our hull set by a first run).
    Roll kinds[2][1] = {{{3, 100, 41, 60}}, {{3, 100, 61, 99}}};
    for (int k = 0; k < 2; k++) {
        seed = seed_for(1, kinds[k], 1);
        BEGIN("eg8c");
        mission_set(0, 2);
        e = eg_go(seed, false);
        long base = morale_without_hull();
        BEGIN("eg8c");
        mission_set(0, 2);
        g_world.game.ship.hull = (int16_t)(base + 7);
        e = eg_go(seed, false);
        EXPECT_EQ(N(-7), N(g_world.game.enemy_morale));
        EXPECT_EQ(N(k == 0 ? 12 : 0), N(e.kind));
        EXPECT_TRUE(eg_check(&e));
        int32_t r = draw_at(seed, e.doc.hidx);
        EXPECT_EQ(N(r * 85L / 0x8000 + 15 + (k == 0 ? -2 : 0)), N(g_world.game.hostility_start));
    }
    // Kind 11 (orcs) at morale -7, the boundary's other side: a slaver mission (flags 40h) gives
    // personality 3, whose d100 below 6 (draw 3) takes the kind from a d12 (draw 4). Personality
    // 3's suffix reads two ways, so a probe (morale above 20: tactic 1, no switch draw) locates the
    // hostility's draw first.
    Roll orcs[2] = {{3, 100, 0, 5}, {4, 12, 11, 11}};
    seed = seed_for(1, orcs, 2);
    ASSERT_NE(N(0), N(seed));
    BEGIN("eg8d");
    mission_set(0x40, 2);
    long base = 0;
    long hi = eg_probe(seed, &base);
    EXPECT_EQ(N(3), N(g_world.game.enemy_type));
    BEGIN("eg8d");
    mission_set(0x40, 2);
    g_world.game.ship.hull = (int16_t)(base + 7);
    e = eg_go_known(seed, false, hi);
    EXPECT_EQ(N(-7), N(g_world.game.enemy_morale));
    EXPECT_EQ(N(11), N(e.kind));
    EXPECT_EQ(N(3), N(g_world.game.enemy_type));
    EXPECT_TRUE(eg_check(&e));
    int32_t r = draw_at(seed, hi);
    EXPECT_EQ(N(r * 85L / 0x8000 + 15 + doc_table[g_world.game.ship.picture * 29 + 11]),
              N(g_world.game.hostility_start));
}

// EG-9: the tactic's thresholds: hostility 30, 31, 66, 67 (illithids of personality 4 at our
// picture 11, the morale 3 x (target - drawn)): tactic 3, 2, 2, 0.
UTEST(encounter, EG_9_thresholds)
{
    static const int rows[4][2] = {{30, 3}, {31, 2}, {66, 2}, {67, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        uint32_t start = 1;
        bool done = false;
        for (int tries = 0; tries < 40 && !done; tries++) {
            Roll want[2] = {{1, 100, 46, 75}, {3, 100, 41, 60}};
            uint32_t seed = seed_for(start, want, 2);
            ASSERT_NE(N(0), N(seed));
            start = seed + 1;
            BEGIN("eg9");
            Eg e = eg_go(seed, false);
            if (!e.doc.ok || g_world.game.enemy_type != 4) {
                continue;
            }
            int drawn = draw_at(seed, e.doc.hidx) * 85 / 0x8000 + 15;
            int morale = 3 * (rows[i][0] - drawn);
            if (morale > 20) {
                continue;
            }
            long base = morale_without_hull();
            BEGIN("eg9");
            g_world.game.ship.hull = (int16_t)(base - morale);
            e = eg_go(seed, false);
            EXPECT_EQ(N(morale), N(g_world.game.enemy_morale));
            EXPECT_TRUE(eg_check(&e));
            EXPECT_EQ(N(rows[i][0]), N(g_world.game.hostility));
            EXPECT_EQ(N(rows[i][1]), N(g_world.game.enemy_tactic));
            done = true;
        }
        EXPECT_TRUE(done);
    }
}

// EG-10's state between runs: the World, the scene state, the blocks and the text window back to
// their image and the base, the installation and the current game kept (a run rewrites only
// OPCREW.CRW and OP.CRG, made anew each time); the fonts and the colours begin set (the lookout's
// lines print).
static void rebase(void)
{
    world_reset();
    space_reset();
    mem_reset();
    text_reset();
    g_font = f_one;
    g_font_tiny = f_one;
    g_font_normal = f_one;
    g_font_large = f_one;
    gui_set_colors(0xB0, 0xB5, 0xBA);
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    fill_pattern();
    base();
}

// A probed seed: the hostility's draw, the morale without our hull, the personality and kind.
typedef struct Probe {
    uint32_t seed;
    long hi, base;
    int pers, kind;
} Probe;

enum { PROBES = 1500 };
static Probe probes[PROBES];
static int probes_n;

// The head's rolls that give personality p from deep space (sf3-encounters.md's table and the
// re-roll of 6, 7 and 9).
static size_t pers_rolls(int p, Roll *r)
{
    static const int band[12][2] = {{-1, -1}, {86, 99}, {76, 85}, {21, 45}, {46, 75}, {16, 20},
                                    {6, 15},  {6, 15},  {-1, -1}, {6, 15},  {-1, -1}, {0, 5}};
    r[0].i = 1;
    r[0].k = 100;
    r[0].lo = band[p][0];
    r[0].hi = band[p][1];
    if (p != 6 && p != 7 && p != 9) {
        return 1;
    }
    r[1].i = 2;
    r[1].k = 100;
    r[1].lo = p == 7 ? 0 : p == 6 ? 16 : 56;
    r[1].hi = p == 7 ? 15 : p == 6 ? 55 : 99;
    return 2;
}

// Probes of n seeds of personality p (the cache EG-10's rows search).
static void probe_fill(int p, int n)
{
    Roll head[2];
    size_t nh = pers_rolls(p, head);
    uint32_t start = 1;
    for (int k = 0; k < n && probes_n < PROBES; k++) {
        uint32_t seed = seed_for(start, head, nh);
        if (seed == 0) {
            return;
        }
        start = seed + 1;
        rebase();
        Probe *pr = &probes[probes_n];
        pr->seed = seed;
        pr->hi = eg_probe(seed, &pr->base);
        pr->pers = g_world.game.enemy_type;
        pr->kind = doc_kind(seed);
        probes_n += pr->pers == p ? 1 : 0;
    }
}

// One row of the switch: personality, morale, the tactic before the switch (-1 any, -2 2 or 3), the
// switch's d100 (-1 any), the tactic after (-1: the one before).
typedef struct SwRow {
    int pers, morale, pre, roll, want;
} SwRow;

// The row on the first probed seed that gives it, against the model and its tactic.
static bool sw_row(const SwRow *r)
{
    for (int i = 0; i < probes_n; i++) {
        const Probe *pr = &probes[i];
        if (pr->pers != r->pers) {
            continue;
        }
        g_world.game.ship.picture = 11;
        int host = doc_hostility(pr->pers, pr->kind, r->morale, pr->seed, pr->hi);
        int pre = host < 31 ? 3 : host < 67 ? 2 : 0;
        if ((r->pre >= 0 && pre != r->pre) || (r->pre == -2 && pre != 2 && pre != 3) ||
            (r->roll >= 0 && roll_at(pr->seed, pr->hi + 1, 100) != r->roll)) {
            continue;
        }
        rebase();
        g_world.game.ship.hull = (int16_t)(pr->base - r->morale);
        Eg e = eg_go_known(pr->seed, false, pr->hi);
        bool ok = g_world.game.enemy_morale == r->morale && eg_check(&e) &&
                  g_world.game.enemy_tactic == (r->want >= 0 ? r->want : pre);
        if (!ok) {
            fprintf(stderr, "EG-10 row (%d, %d, %d, %d): seed %lu, tactic %d\n", r->pers, r->morale,
                    r->pre, r->roll, (unsigned long)pr->seed, g_world.game.enemy_tactic);
        }
        return ok;
    }
    fprintf(stderr, "EG-10 row (%d, %d, %d, %d): no probed seed gives it\n", r->pers, r->morale,
            r->pre, r->roll);
    return false;
}

// EG-10: the personalities' switch (the docs' table; F-5), each row on a probed deep-space seed
// (the probe, at a morale above 20, locates the hostility's draw and gives the morale without
// our hull; the row sets our hull for its morale): 1 at morale -1 / 0 with tactic 0 gives 4 / 0,
// at -1 with tactic 2 keeps it; 2 at -31 / -30 with 0: 4 / 0; 3 at -6 / -5 with 0: 4 / 0, at 20 /
// 21: kept / 1, tactic 2 or 3 with the d100 89 / 90: 5 / kept, tactic 1 (morale 21) no draw; 4 at
// 20 keeps, at 21 with 49 / 50: 0 / 1; 5 with 20, 21, 35, 36: 1, 5, 5, 0; 6 and 7: 6 (helm 0); 9:
// 1; 11 keeps.
UTEST(encounter, EG_10_switch)
{
    BEGIN("eg10");
    probes_n = 0;
    probe_fill(1, 40);
    probe_fill(2, 15);
    probe_fill(3, 500);
    probe_fill(4, 300);
    probe_fill(5, 120);
    probe_fill(6, 3);
    probe_fill(7, 3);
    probe_fill(9, 3);
    probe_fill(11, 3);
    static const SwRow rows[] = {
        {1, -1, 0, -1, 4},  {1, 0, 0, -1, 0},   {1, -1, 2, -1, 2},  {2, -31, 0, -1, 4},
        {2, -30, 0, -1, 0}, {3, -6, 0, -1, 4},  {3, -5, 0, -1, 0},  {3, 20, 0, -1, 0},
        {3, 21, -1, -1, 1}, {3, 0, -2, 89, 5},  {3, 0, -2, 90, -1}, {4, 20, -1, -1, -1},
        {4, 21, -1, 49, 0}, {4, 21, -1, 50, 1}, {5, 0, -1, 20, 1},  {5, 0, -1, 21, 5},
        {5, 0, -1, 35, 5},  {5, 0, -1, 36, 0},  {6, 0, -1, -1, 6},  {7, 0, -1, -1, 6},
        {9, 0, -1, -1, 1},  {11, 0, -1, -1, -1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        EXPECT_TRUE(sw_row(&rows[i]));
        if (rows[i].pers == 6 || rows[i].pers == 7) {
            EXPECT_EQ(N(0), N(g_world.game.enemy.helm));
        }
    }
}

// EG-10b: personality 4's story stage 1 (hostility 5, tactic 3; hostility_start as drawn: the
// model) and stage 2 (as rolled).
UTEST(encounter, EG_10b_story_1)
{
    for (int stage = 1; stage <= 2; stage++) {
        BEGIN("eg10b");
        mission_set(0, 2);
        g_world.dgroup.story_stage = (int16_t)stage;
        Eg e = eg_go(41, false);
        EXPECT_TRUE(eg_check(&e));
        if (stage == 1) {
            EXPECT_EQ(N(5), N(g_world.game.hostility));
            EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
        } else {
            EXPECT_EQ(N(g_world.game.hostility_start), N(g_world.game.hostility));
        }
    }
}
// EG-11: the sceptre: mission ship types 3 and 6 (enemy_ship_type 4, 7) with it: tactic 3,
// hostility 20; without it as rolled; types 2, 4, 5, 7 with it as rolled; story stage 9 forces,
// stages 8 and 10 do not.
UTEST(encounter, EG_11_sceptre)
{
    static const struct {
        int type;
        bool sceptre;
        bool forced;
    } rows[6] = {{3, true, true},  {6, true, true},  {3, false, false},
                 {2, true, false}, {4, true, false}, {7, true, false}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        BEGIN("eg11");
        if (rows[i].sceptre) {
            cur_pim[6].id = 0x7D;
            if (!cur_write(cur)) {
                exit(98);
            }
        }
        mission_set(0, rows[i].type);
        Eg e = eg_go(51, rows[i].sceptre);
        EXPECT_TRUE(eg_check(&e));
        EXPECT_EQ(N(rows[i].type + 1), N(g_world.dgroup.enemy_ship_type));
        if (rows[i].forced) {
            EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
            EXPECT_EQ(N(20), N(g_world.game.hostility));
        }
    }
    for (int stage = 8; stage <= 10; stage++) {
        BEGIN("eg11s");
        g_world.dgroup.story_stage = (int16_t)stage;
        Eg e = eg_go(52, false);
        EXPECT_TRUE(eg_check(&e));
        if (stage == 9) {
            EXPECT_EQ(N(3), N(g_world.game.enemy_tactic));
            EXPECT_EQ(N(20), N(g_world.game.hostility));
            EXPECT_EQ(N(2), N(g_world.game.enemy_type));
        }
    }
}

// EG-12: the placement over a sweep: the enemy 2000-3999 away on each axis, our x, y 0, the
// square and cell ours; each of the four quadrant branches reached; helm 0's 1-3 and a helm's
// speed byte (FEh read as -2 where a ship keeps it is checked by the model); a spelljamming ship's
// speed back to its byte (-2 from FEh), else kept; the autopilot 0; [DR-1.0.1 #252] spelljamming 0.
UTEST(encounter, EG_12_placement)
{
    bool quad[4] = {false};
    for (uint32_t seed = 300; seed < 300 + 24; seed++) {
        BEGIN("eg12");
        mission_set(0, (int)(seed % 11));
        g_world.dgroup.ship_obj.spelljamming = (int16_t)(seed % 2);
        g_world.game.ship.speed = 0xFE;
        Eg e = eg_go(seed, false);
        EXPECT_TRUE(eg_check(&e));
        const SPACE_OBJECT *o = &g_world.dgroup.enemy_obj;
        long ax = o->pos.x < 0 ? -(long)o->pos.x : o->pos.x;
        long ay = o->pos.y < 0 ? -(long)o->pos.y : o->pos.y;
        EXPECT_TRUE(ax >= 2000 && ax <= 3999 && ay >= 2000 && ay <= 3999);
        quad[(o->pos.x > 0 ? 1 : 0) + (o->pos.y > 0 ? 2 : 0)] = true;
        EXPECT_EQ(N(seed % 2 != 0 ? -2 : 7), N(g_world.dgroup.ship_obj.speed));
        // [DR-1.0.1 #252] spelljam_set_mode(0): normal flight (the audit's DEL-da99d7db).
        EXPECT_EQ(N(0), N(g_world.dgroup.ship_obj.spelljamming));
    }
    for (int q = 0; q < 4; q++) {
        EXPECT_TRUE(quad[q]);
    }
}

// EG-13: the lookout: none (no line, one draw fewer); our heading for the bearings BOW, STARBOARD
// BOW, STERN, PORT, PORT BOW and their edges by the model; a mission's tactic by its draw and the
// kind line by the flags 80h, A0h (the ghost first), 20h, 60h (neogi first), 40h, 0 ("ITS A " and
// the kind's own space: two); the citadel's line in 0Fh.
UTEST(encounter, EG_13_lookout)
{
    BEGIN("eg13a");
    mission_set(0, 2);
    Eg none = eg_go(61, false);
    EXPECT_TRUE(eg_check(&none));
    EXPECT_EQ(N(0), N(log_lines()));
    BEGIN("eg13a");
    mission_set(0, 2);
    g_party.crew_positions[5] = 1;
    Eg with = eg_go(61, false);
    EXPECT_TRUE(eg_check(&with));
    EXPECT_EQ(N(draws_between(none.seed, none.end) + 1), N(draws_between(with.seed, with.end)));
    static const uint8_t flags[6] = {0x80, 0xA0, 0x20, 0x60, 0x40, 0};
    static const char *const kinds[6] = {"line: ITS AN EVIL UNDEAD GHOST SHIP!",
                                         "line: ITS AN EVIL UNDEAD GHOST SHIP!",
                                         "line: ITS A  NEOGI!",
                                         "line: ITS A  NEOGI!",
                                         "line: ITS A  SLAVER!",
                                         "line: ITS A  PIRATE!"};
    for (size_t i = 0; i < COUNT(flags); i++) {
        BEGIN("eg13b");
        mission_set(flags[i], 2);
        g_party.crew_positions[5] = 1;
        g_world.dgroup.ship_obj.heading = (int16_t)(0x80 * (int)i + 0x5F);
        Eg e = eg_go(62 + (uint32_t)i, false);
        EXPECT_TRUE(eg_check(&e));
        EXPECT_LT(N(log_find(kinds[i])), N(log_n));
    }
    // The bearings: our heading against the enemy's for rel 7Fh / 80h, 200h, 37Fh / 380h.
    static const struct {
        int rel;
        const char *name;
    } bears[5] = {{0x7F, "BOW"},
                  {0x80, "STARBOARD BOW"},
                  {0x200, "STERN"},
                  {0x37F, "PORT"},
                  {0x380, "PORT BOW"}};
    for (size_t i = 0; i < COUNT(bears); i++) {
        BEGIN("eg13c");
        Eg e = eg_go(71, false);
        int h = g_world.dgroup.enemy_obj.heading;
        BEGIN("eg13c");
        g_party.crew_positions[5] = 1;
        g_world.dgroup.ship_obj.heading =
            (int16_t)((((h + 0x20) & 0x3FF) + 0x200 - bears[i].rel) & 0x3FF);
        e = eg_go(71, false);
        EXPECT_TRUE(eg_check(&e));
        char want[64];
        snprintf(want, sizeof want, "line: CAPTAIN! SHIP OFF THE %s.", bears[i].name);
        EXPECT_LT(N(log_find(want)), N(log_n));
    }
    BEGIN("eg13d");
    g_world.dgroup.story_stage = 3;
    g_world.dgroup.story_arg = 1;
    g_party.crew_positions[5] = 1;
    Eg c = eg_go(81, false);
    EXPECT_TRUE(eg_check(&c));
    EXPECT_EQ(N(0x0F), N(log_colors[log_find("line: ITS A DWARVEN CITADEL!!")]));
}

// EG-13b: the mission's draw at its boundary: a mission with a lookout whose last draw (the
// mission's, located from the stream's end) is 49 gives tactic 0, one whose last draw is 50
// tactic 1. The draws before it vary with the seed, so the seeds are found by running.
UTEST(encounter, EG_13b_mission_draw)
{
    BEGIN("eg13e");
    bool seen[2] = {false, false};
    for (uint32_t seed = 1; seed < 4000 && !(seen[0] && seen[1]); seed++) {
        rebase();
        mission_set(0, 2);
        g_party.crew_positions[5] = 1;
        Eg e = eg_go(seed, false);
        long n = draws_between(e.seed, e.end);
        ASSERT_GT(N(n), N(0));
        int d = roll_at(seed, n, 100);
        if ((d != 49 && d != 50) || seen[d - 49]) {
            continue;
        }
        seen[d - 49] = true;
        EXPECT_TRUE(eg_check(&e));
        EXPECT_EQ(N(d == 49 ? 0 : 1), N(g_world.game.enemy_tactic));
        EXPECT_LT(N(log_find("line: ITS A  PIRATE!")), N(log_n));
    }
    EXPECT_TRUE(seen[0]);
    EXPECT_TRUE(seen[1]);
}

// EG-14: story stage 3 with its argument: the citadel ([0] CITADEL, [1]-[8] NULL, crew kind 28's
// crew in OPCREW.CRW, personality 8, speed and options skipped: enemy_speed and enemy_maneuver
// keep their sentinels, the object's speed 0); stage 3 without it and stage 2 with it: a ship.
UTEST(encounter, EG_14_citadel_stage)
{
    BEGIN("eg14");
    g_world.dgroup.story_stage = 3;
    g_world.dgroup.story_arg = 1;
    g_world.game.enemy_speed = 0xA5;
    g_world.game.enemy_maneuver = 0x5A;
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    Eg e = eg_go(91, false);
    EXPECT_TRUE(eg_check(&e));
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], fx_citadel));
    for (int i = 1; i < 9; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    EXPECT_EQ(N(0xA5), N(g_world.game.enemy_speed));
    EXPECT_EQ(N(0x5A), N(g_world.game.enemy_maneuver));
    EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.speed));
    EXPECT_EQ(N(8), N(g_world.game.enemy_type));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/OPCREW.CRW", cur);
    size_t n = 0;
    uint8_t *crw = host_load_file(path, &n);
    ASSERT_TRUE(crw != NULL && n > 2 + CHARACTER_SIZE);
    CHARACTER lich;
    world_character_read(crw + 2, &lich);
    EXPECT_EQ(N(29), N(lich.id)); // kind 28's record (the lich, MONSTERS.CHR record 29)
    host_free(crw);
    static const int other[2][2] = {{3, 0}, {2, 1}};
    for (int k = 0; k < 2; k++) {
        BEGIN("eg14b");
        g_world.dgroup.story_stage = (int16_t)other[k][0];
        g_world.dgroup.story_arg = (int16_t)other[k][1];
        e = eg_go(92, false);
        EXPECT_TRUE(eg_check(&e));
        EXPECT_GE(N(g_world.dgroup.enemy_ship_type), N(1));
        EXPECT_EQ(N(0), N(g_world.dgroup.enemy_obj.kind));
    }
}

// EG-15: story stage 9 on a seed whose table personality is 7 (head draws 1 in 6-15, 2 below 16):
// enemy_type 2 after enemy_ship_roll, which every later step reads: the cargo's and the crew's
// by 2 (elves, kind 3), the tactic by case 2 before the stage's override.
UTEST(encounter, EG_15_type_reread)
{
    Roll want[2] = {{1, 100, 6, 15}, {2, 100, 0, 15}};
    uint32_t seed = seed_for(1, want, 2);
    BEGIN("eg15");
    g_world.dgroup.story_stage = 9;
    Eg e = eg_go(seed, false);
    EXPECT_EQ(N(3), N(e.kind));
    EXPECT_TRUE(eg_check(&e));
    EXPECT_EQ(N(2), N(g_world.game.enemy_type));
    EXPECT_EQ(N(3), N(g_world.dgroup.enemy_ship_type));
}

// --------------------------------------------------------------- CH: combat_crew_hp_load

static World tw;
static PARTY tp;
static World mark_world;
static PARTY mark_party;
static Sf3SceneState mark_sf3;
static uint32_t mark_rand;

// The local World and PARTY with sentinels (crew_hp 5555h, the enemy table 5555h); the officers
// hp 101-110 with distinct conditions and spells; the globals marked.
static void ch_begin(const char *leaf)
{
    begin(leaf);
    memset(&tw, 0, sizeof tw);
    memset(&tp, 0, sizeof tp);
    for (int i = 0; i < 120; i++) {
        tw.game.crew_hp[i] = SENTINEL;
    }
    for (int i = 0; i < SLOTS; i++) {
        tw.enemy_crew_hp[i] = SENTINEL;
    }
    for (int i = 0; i < 10; i++) {
        CHARACTER *c = &tp.crew[i];
        c->id = (int16_t)(1 + i);
        c->hp = (int16_t)(101 + i);
        for (int k = 0; k < 10; k++) {
            c->conditions[k].code = (uint8_t)(i + 1);
            c->conditions[k].duration = (uint8_t)(k + 1);
        }
        memset(c->mage_memorized, 0x11 + i, sizeof c->mage_memorized);
        memset(c->cleric_memorized, 0x21 + i, sizeof c->cleric_memorized);
    }
    tp.crew_positions[2] = 10;
    memcpy(&mark_world, &g_world, sizeof mark_world);
    memcpy(&mark_party, &g_party, sizeof mark_party);
    memcpy(&mark_sf3, &g_sf3, sizeof mark_sf3);
    mark_rand = g_rand.seed;
}

// CH-6: g_world, g_party, g_sf3, g_rand as ch_begin left them.
static bool globals_kept(void)
{
    bool ok = memcmp(&mark_world, &g_world, sizeof mark_world) == 0 &&
              memcmp(&mark_party, &g_party, sizeof mark_party) == 0 &&
              memcmp(&mark_sf3, &g_sf3, sizeof mark_sf3) == 0 && mark_rand == g_rand.seed;
    if (!ok) {
        fprintf(stderr, "a global changed\n");
    }
    return ok;
}

static uint8_t *crw_load(size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.CRW", cur);
    return host_load_file(path, n);
}

// CH-1: the officers' hp into crew_hp[0-9]; every officer's conditions 0 (GD-1.0.1 PD-52, AC-32).
UTEST(encounter, CH_1_officers)
{
    fx_default();
    cur_default();
    ch_begin("ch1");
    combat_crew_hp_load(&tw, &tp);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(101 + i), N(tw.game.crew_hp[i]));
        for (int k = 0; k < 10; k++) {
            EXPECT_EQ(N(0), N(tp.crew[i].conditions[k].code));
            EXPECT_EQ(N(0), N(tp.crew[i].conditions[k].duration));
        }
    }
    EXPECT_TRUE(globals_kept());
}

// CH-2: the helmsman: ids 1-10 and position 10 (officer 9's spells 0, others kept); position 11
// (none); position 0 with officer 3's id 0 (officer 3); officer 9's id 10Ah and position 0Ah
// (none: 16 bits); officers 3 and 9 of id 4 and position 4 (both).
UTEST(encounter, CH_2_helmsman)
{
    static const struct {
        int pos;
        int id3, id9;
        bool hit3, hit9;
    } rows[5] = {{10, 4, 10, false, true},
                 {11, 4, 10, false, false},
                 {0, 0, 10, true, false},
                 {0x0A, 4, 0x10A, false, false},
                 {4, 4, 4, true, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        fx_default();
        cur_default();
        ch_begin("ch2");
        tp.crew_positions[2] = (uint8_t)rows[r].pos;
        tp.crew[3].id = (int16_t)rows[r].id3;
        tp.crew[9].id = (int16_t)rows[r].id9;
        combat_crew_hp_load(&tw, &tp);
        for (int i = 0; i < 10; i++) {
            bool hit = (i == 3 && rows[r].hit3) || (i == 9 && rows[r].hit9);
            EXPECT_EQ(N(hit ? 0 : 0x11 + i), N(tp.crew[i].mage_memorized[68]));
            EXPECT_EQ(N(hit ? 0 : 0x21 + i), N(tp.crew[i].cleric_memorized[0]));
            EXPECT_EQ(N(hit ? 0 : 0x21 + i), N(tp.crew[i].cleric_memorized[36]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// CH-3: count 3 with hp 5, -3, 0 and distinct conditions: crew_hp[10-12], [13] the sentinel; the
// file's +84h-+97h zero, every other byte kept.
UTEST(encounter, CH_3_sailors)
{
    fx_default();
    cur_default();
    cur_sailors[0].hp = 5;
    cur_sailors[1].hp = -3;
    cur_sailors[2].hp = 0;
    ch_begin("ch3");
    combat_crew_hp_load(&tw, &tp);
    EXPECT_EQ(N(5), N(tw.game.crew_hp[10]));
    EXPECT_EQ(N(-3), N(tw.game.crew_hp[11]));
    EXPECT_EQ(N(0), N(tw.game.crew_hp[12]));
    EXPECT_EQ(N(SENTINEL), N(tw.game.crew_hp[13]));
    size_t n = 0;
    uint8_t *f = crw_load(&n);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(crw_len), N(n));
    for (size_t i = 0; i < n; i++) {
        size_t in = i < 2 ? 0 : (i - 2) % CHARACTER_SIZE;
        bool cleared = i >= 2 && in >= 0x84 && in < 0x98;
        EXPECT_EQ(N(cleared ? 0 : crw_buf[i]), N(f[i]));
    }
    host_free(f);
    EXPECT_TRUE(globals_kept());
}

// CH-4: counts -1, 0, 109, 110: none, none, crew_hp[118], crew_hp[119] the record 108's and
// 109's; the enemy table's 5555h kept (GD-1.0.1 PD-68).
UTEST(encounter, CH_4_counts)
{
    static const int counts[4] = {-1, 0, 109, 110};
    for (size_t r = 0; r < COUNT(counts); r++) {
        fx_default();
        cur_default();
        cur_word = (int16_t)counts[r];
        cur_count = counts[r] > 0 ? counts[r] : 0;
        cur_word_len = 2;
        if (cur_count == 0) {
            crw_len = 2;
        }
        ch_begin("ch4");
        combat_crew_hp_load(&tw, &tp);
        int last = counts[r] > 0 ? 10 + counts[r] - 1 : 9;
        for (int i = 10; i < 120; i++) {
            EXPECT_EQ(N(i <= last ? 5 + (i - 10) : SENTINEL), N(tw.game.crew_hp[i]));
        }
        for (int i = 0; i < SLOTS; i++) {
            EXPECT_EQ(N(SENTINEL), N(tw.enemy_crew_hp[i]));
        }
        EXPECT_TRUE(globals_kept());
    }
}

// CH-5: count 4 with 2 records: [12], [13] record 1's hp (the short reads keep the buffer), the
// file 2 + 4 x 524 (the copies written with conditions 0); count 1 with none: 0, one zero record;
// a 1-byte file {2}: count 2 (from a zeroed word's low byte), zeros.
UTEST(encounter, CH_5_short)
{
    fx_default();
    cur_default();
    cur_word = 4;
    cur_count = 2;
    ch_begin("ch5a");
    combat_crew_hp_load(&tw, &tp);
    EXPECT_EQ(N(5), N(tw.game.crew_hp[10]));
    EXPECT_EQ(N(6), N(tw.game.crew_hp[11]));
    EXPECT_EQ(N(6), N(tw.game.crew_hp[12]));
    EXPECT_EQ(N(6), N(tw.game.crew_hp[13]));
    size_t n = 0;
    uint8_t *f = crw_load(&n);
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(2 + 4 * CHARACTER_SIZE), N(n));
    if (n == 2 + 4 * CHARACTER_SIZE) {
        EXPECT_EQ(0,
                  memcmp(f + 2 + 2 * CHARACTER_SIZE, f + 2 + 1 * CHARACTER_SIZE, CHARACTER_SIZE));
        EXPECT_EQ(N(0), N(f[2 + 3 * CHARACTER_SIZE + 0x84]));
    }
    host_free(f);

    fx_default();
    cur_default();
    cur_word = 1;
    cur_count = 0;
    cur_word_len = 2;
    ch_begin("ch5b");
    combat_crew_hp_load(&tw, &tp);
    EXPECT_EQ(N(0), N(tw.game.crew_hp[10]));
    f = crw_load(&n);
    ASSERT_TRUE(f != NULL);
    EXPECT_EQ(N(2 + CHARACTER_SIZE), N(n));
    host_free(f);

    fx_default();
    cur_default();
    cur_word = 2;
    cur_count = 0;
    cur_word_len = 1;
    ch_begin("ch5c");
    combat_crew_hp_load(&tw, &tp);
    EXPECT_EQ(N(0), N(tw.game.crew_hp[10]));
    EXPECT_EQ(N(0), N(tw.game.crew_hp[11]));
    EXPECT_EQ(N(SENTINEL), N(tw.game.crew_hp[12]));
    EXPECT_TRUE(globals_kept());
}

// --------------------------------------------------------------- PS: combat_panel_setup

// PS-1: the dot and saving from sentinels, one erase record in use: the radar's pixels at (B1h,
// 1Eh), SPEED and HEADING in C0h, both icons' pixels; the dot (E1h, 1Eh); saving 0; the record
// count kept (TA-1.0.1.8 AD-18); the radar's block freed. [DR-1.0.1 #252] The labels' area from
// 10Ch, rows 1Fh-3Ah, cleared to 0 first: after the call it is the two labels alone, drawn again
// on it cleared (the audit's DEL-852f430c, DEL-85808657).
UTEST(encounter, PS_1_panel)
{
    BEGIN("ps1");
    for (int y = 0x1F; y <= 0x3A; y++) {
        memset(&tgt->bits[y * W + 0x10C], 0, (size_t)(W - 0x10C));
    }
    g_drawbuf_erase_enabled = 7;
    msh_draw(g_sf3.icon_own_ship[0], 10, 10); // one save-under record
    int16_t records = tgt->n_erase;
    ASSERT_GT(N(records), N(0));
    g_world.heading_dot.x = 0x7171;
    g_world.heading_dot.y = 0x7171;
    size_t live = mem_test_live();
    combat_panel_setup();
    EXPECT_EQ(N(0xE1), N(g_world.heading_dot.x));
    EXPECT_EQ(N(0x1E), N(g_world.heading_dot.y));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_EQ(N(records), N(tgt->n_erase));
    EXPECT_EQ(N(live), N(mem_test_live()));
    for (int y = 0; y < 2; y++) {
        for (int x = 0; x < 4; x++) {
            EXPECT_EQ(N(0x90 + y * 4 + x), N(tgt->bits[(0x1E + y) * W + 0xB1 + x]));
        }
        for (int x = 0; x < 2; x++) {
            EXPECT_EQ(N(C_ICON_OWN), N(tgt->bits[(0x3D + y) * W + 0x10B + x]));
            EXPECT_EQ(N(C_ICON_ENEMY), N(tgt->bits[(0x43 + y) * W + 0x10B + x]));
        }
    }
    int speed = 0;
    int heading = 0;
    for (int y = 0; y < 7; y++) {
        for (int x = 0x10C; x < W; x++) {
            speed += tgt->bits[(0x26 + y) * W + x] == 0xC0 ? 1 : 0;
            heading += tgt->bits[(0x2D + y) * W + x] == 0xC0 ? 1 : 0;
        }
    }
    EXPECT_GT(N(speed), N(0));
    EXPECT_GT(N(heading), N(0));
    // [DR-1.0.1 #252] The labels' area (10Ch, 1Fh)-(13Fh, 3Ah) is the two labels alone, each
    // drawn again by engine/text on the cleared area (the audit's DEL-852f430c).
    static uint8_t got[W * H];
    memcpy(got, tgt->bits, sizeof got);
    for (int y = 0x1F; y <= 0x3A; y++) {
        memset(&tgt->bits[y * W + 0x10C], 0, (size_t)(W - 0x10C));
    }
    text_draw_shadowed(0x10C, 0x26, 0xC0, "SPEED");
    text_draw_shadowed(0x10C, 0x2D, 0xC0, "HEADING");
    int differs = 0;
    for (int y = 0x1F; y <= 0x3A; y++) {
        for (int x = 0x10C; x < W; x++) {
            differs += got[y * W + x] != tgt->bits[y * W + x] ? 1 : 0;
        }
    }
    EXPECT_EQ(0, differs);
}

// ------------------------------------------------------------------- ES: encounter_start

// ES's anchor: the first present with the status box's layer and combat_state 0.
typedef struct Anchor {
    bool seen;
    bool table_zero;
    uint8_t combat;
    uint8_t suspended;
    uint32_t seed;
} Anchor;
static Anchor anchor;

static void anchor_seen(void)
{
    if (anchor.seen || g_gui_status_layer == NULL || g_world.dgroup.combat_state != 0) {
        return;
    }
    anchor.seen = true;
    anchor.table_zero = true;
    for (int i = 0; i < SLOTS; i++) {
        anchor.table_zero = anchor.table_zero && g_world.enemy_crew_hp[i] == 0;
    }
    anchor.combat = g_world.dgroup.combat_state;
    anchor.suspended = g_timer_suspended;
    anchor.seed = g_rand.seed;
    log_push("anchor", NO_COLOR);
}

// An encounter_start on the base with a mission of ship type type (the class picture of its
// record) and the anchor set.
static void es_begin(const char *leaf, int type)
{
    BEGIN(leaf);
    if (type >= 0) {
        mission_set(0, type);
    }
    memset(&anchor, 0, sizeof anchor);
    time_cb = anchor_seen;
    for (int i = 0; i < SLOTS; i++) {
        g_world.enemy_crew_hp[i] = SENTINEL;
    }
}

// ES-1: docking: nothing (no present, the table and combat_state kept, no draw, an empty log).
UTEST(encounter, ES_1_docking)
{
    es_begin("es1", 2);
    g_world.dgroup.docking = 1;
    g_rand.seed = 1234;
    static World before;
    memcpy(&before, &g_world, sizeof before);
    encounter_start();
    EXPECT_FALSE(anchor.seen);
    EXPECT_EQ(0, memcmp(&before, &g_world, sizeof before));
    EXPECT_EQ(N(1234), N(g_rand.seed));
    EXPECT_EQ(N(0), N(log_n));
}

// ES-2: the anchor (the box's present): all 144 entries 0 (TA-1.0.1.8 §4.1), combat_state 0, the
// timer suspended, the start seed.
UTEST(encounter, ES_2_anchor)
{
    es_begin("es2", 2);
    g_rand.seed = 4321;
    encounter_start();
    EXPECT_TRUE(anchor.seen);
    EXPECT_TRUE(anchor.table_zero);
    EXPECT_EQ(N(0), N(anchor.combat));
    EXPECT_EQ(N(1), N(anchor.suspended));
    EXPECT_EQ(N(4321), N(anchor.seed));
}

// ES-3: sentinels in every reset field and in hits_taken / damage_taken; weapons 0 (id 50), 4 (id
// 0), 9 (id 59); frame_count 01020304h; travel_days 3: combat_state 1, enemy_destroyed 0; the
// resets 0, hits_dealt and damage_dealt [0-3] 0 and their neighbours kept; -10 at 0 and 9, 4
// kept; both frames, enemy_dist 2000; encounter_crew = crew_alive; enemy_crew_count =
// enemy_crew_alive; encounter_hull; a sailor's crew_hp the healed hp (the heal before the load).
UTEST(encounter, ES_3_fields)
{
    es_begin("es3", 2);
    SF3_GAME *g = &g_world.game;
    WorldDgroup *d = &g_world.dgroup;
    d->enemy_destroyed = 1;
    d->frame_count = 0x01020304u;
    g->travel_days = 3;
    g->enemy_maneuver_penalty = 0xEE;
    g->enemy_speed_penalty = 0xEE;
    g->rigging_hits_taken = 0xEE;
    g->rigging_hits_dealt = 0xEE;
    g->ram_order = 0xEE;
    g->enemy_badly_damaged = 0xEE;
    g->enemy_fire = -18;
    g->enemy_grapple_lines = 0xEE;
    g->grapple_lines = 0xEE;
    g->flags = 0xEE;
    g->fight_started = 0xEE;
    g->hailed = 0xEE;
    g->talked_out = 0xEE;
    g->enemy_intent = 0xEE;
    g->enemy_fired = 0xEE;
    for (int i = 0; i < 4; i++) {
        g->hits_dealt[i] = 0xEE;
        g->hits_taken[i] = 0xDD;
        g->damage_dealt[i] = 0x7777;
        g->damage_taken[i] = 0x6666;
    }
    for (int i = 0; i < 10; i++) {
        g->weapons[i].id = (int16_t)(i == 4 ? 0 : 50 + i);
        g->weapons[i].fired_min = 33;
        g->weapons[i].fired_sec = 44;
    }
    g->ship.hull = 87;
    g_party.crew_alive = 9;
    encounter_start();
    EXPECT_EQ(N(1), N(d->combat_state));
    EXPECT_EQ(N(0), N(d->enemy_destroyed));
    const uint8_t bytes[] = {g->enemy_maneuver_penalty,
                             g->enemy_speed_penalty,
                             g->rigging_hits_taken,
                             g->rigging_hits_dealt,
                             g->ram_order,
                             g->enemy_badly_damaged,
                             (uint8_t)g->enemy_fire,
                             g->enemy_grapple_lines,
                             g->grapple_lines,
                             g->flags,
                             g->fight_started,
                             g->hailed,
                             g->talked_out,
                             g->enemy_intent,
                             g->enemy_fired};
    for (size_t i = 0; i < sizeof bytes; i++) {
        EXPECT_EQ(N(0), N(bytes[i]));
    }
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(N(0), N(g->hits_dealt[i]));
        EXPECT_EQ(N(0), N(g->damage_dealt[i]));
        EXPECT_EQ(N(0xDD), N(g->hits_taken[i]));
        EXPECT_EQ(N(0x6666), N(g->damage_taken[i]));
    }
    EXPECT_EQ(N(-10), N(g->weapons[0].fired_min));
    EXPECT_EQ(N(-10), N(g->weapons[0].fired_sec));
    EXPECT_EQ(N(-10), N(g->weapons[9].fired_min));
    EXPECT_EQ(N(-10), N(g->weapons[9].fired_sec));
    EXPECT_EQ(N(33), N(g->weapons[4].fired_min));
    EXPECT_EQ(N(44), N(g->weapons[4].fired_sec));
    EXPECT_EQ(N(0x01020304), N(g->enemy_tactic_time));
    EXPECT_EQ(N(0x01020304), N(g->enemy_helm_frame));
    EXPECT_EQ(N(2000), N(d->enemy_dist));
    EXPECT_EQ(N(9), N(g_party.encounter_crew));
    EXPECT_EQ(N(g_world.enemy_crew.enemy_crew_alive), N(g_world.enemy_crew.enemy_crew_count));
    EXPECT_EQ(N(87), N(g->encounter_hull));
    EXPECT_EQ(N(5 + 3), N(g->crew_hp[10]));
    EXPECT_EQ(N(0), N(g->travel_days));
}

// ES-4: the log: pictures 0 and 11 at depth 0 ("log: <date>", "log begin", ": Encountered a
// GALLEON!" / "SHO LUNG TRADER!"; CAPLOG.TMP; depth 1); story 3 with its argument ("DWARVEN
// CITADEL!", arg 0, trigger 1); 3 without and 2 with it (a class line, arg and trigger kept).
UTEST(encounter, ES_4_log)
{
    static const struct {
        int type, stage, arg;
        const char *want;
    } rows[4] = {{0, 0, 0, "log: : Encountered a GALLEON!"},
                 {11, 0, 0, "log: : Encountered a SHO LUNG TRADER!"},
                 {-1, 3, 1, "log: : Encountered a DWARVEN CITADEL!"},
                 {2, 3, 0, NULL}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        es_begin("es4", rows[i].type);
        g_world.dgroup.story_stage = (int16_t)rows[i].stage;
        g_world.dgroup.story_arg = (int16_t)rows[i].arg;
        g_world.dgroup.story_trigger = 5;
        encounter_start();
        size_t begin_at = log_find("log begin");
        ASSERT_LT(N(begin_at), N(log_n));
        ASSERT_GT(N(begin_at), N(0));
        EXPECT_EQ(0, strncmp(log_names[begin_at - 1], "log: ", 5));
        char want[96];
        if (rows[i].want != NULL) {
            snprintf(want, sizeof want, "%s", rows[i].want);
        } else {
            snprintf(want, sizeof want, "log: : Encountered a %s!",
                     doc_classes[g_world.game.enemy.picture]);
        }
        EXPECT_EQ(N(begin_at + 1), N(log_find(want)));
        EXPECT_EQ(N(1), N(g_world.game.log_depth));
        EXPECT_EQ(N(0), N(files_access("caplog.tmp", 0)));
        bool citadel = rows[i].stage == 3 && rows[i].arg != 0;
        EXPECT_EQ(N(citadel ? 0 : rows[i].arg), N(g_world.dgroup.story_arg));
        EXPECT_EQ(N(citadel ? 1 : 5), N(g_world.dgroup.story_trigger));
    }
}

// ES-5: the songs: travel_song 0, 1, 2 give 2; story stage 9 from 0 and from 2 gives 1.
// [DR-1.0.1 #375] EN-1: the music stops when the song before was not 2, and only then; the record
// cleared after es_begin's set-up.
UTEST(encounter, ES_5_songs)
{
    static const int rows[5][3] = {{0, 0, 2}, {1, 0, 2}, {2, 0, 2}, {0, 9, 1}, {2, 9, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        es_begin("es5", rows[i][1] == 9 ? -1 : 2);
        g_world.dgroup.travel_song = (uint8_t)rows[i][0];
        g_world.dgroup.story_stage = (int16_t)rows[i][1];
        g_rec_n = 0; // [DR-1.0.1 #375]
        encounter_start();
        EXPECT_EQ(N(rows[i][2]), N(g_world.dgroup.travel_song));
        EXPECT_STREQ(rows[i][0] != 2 ? "stop" : "", rec_text()); // [DR-1.0.1 #375]
    }
}

// ES-6: the end: the box closed (layer NULL, the timer 0); the panel's next the combat buttons;
// the dispatcher reset (g_gui_active from a sentinel NULL); the panel's effects (the dot); the
// strip and the lookout's line before "log begin"; the mouse's count as before.
UTEST(encounter, ES_6_end)
{
    es_begin("es6", 2);
    g_party.crew_positions[5] = 1;
    g_gui_active = &b_nspace;
    g_world.heading_dot.x = 0x7171;
    int16_t mouse = g_mouse_hide_count;
    encounter_start();
    EXPECT_TRUE(g_gui_status_layer == NULL);
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(b_panel.next == &b_combat);
    EXPECT_TRUE(g_gui_active == NULL);
    EXPECT_EQ(N(0xE1), N(g_world.heading_dot.x));
    EXPECT_EQ(N(0x1E), N(g_world.heading_dot.y));
    size_t begin_at = log_find("log begin");
    size_t strip = log_find("strip");
    EXPECT_LT(N(strip), N(begin_at));
    size_t line = log_n;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        if (strncmp(log_names[i], "line: CAPTAIN! SHIP OFF THE ", 28) == 0) {
            line = i;
            break;
        }
    }
    EXPECT_LT(N(line), N(begin_at));
    EXPECT_LT(N(log_find("anchor")), N(line));
    EXPECT_EQ(N(mouse), N(g_mouse_hide_count));
}

// ------------------------------------------------------------------ CI: captain_add_item

// [DR-1.0.1 #247] DEFAULT.PIM of two officers into the current game: the captain's 16 items with
// ids cap[i], officer 1's ids 101-116; each item's durability its slot, its name "PIM<slot>".
static uint8_t ci_pim[32 * ITEM_SIZE];

static bool ci_pim_write(const int16_t *cap)
{
    for (int i = 0; i < 32; i++) {
        ITEM it;
        memset(&it, 0, sizeof it);
        it.id = i < 16 ? cap[i] : (int16_t)(101 + i - 16);
        it.durability = (uint8_t)i;
        snprintf(it.name, sizeof it.name, "PIM%d", i);
        world_item_write(&it, &ci_pim[(size_t)i * ITEM_SIZE]);
    }
    return save(cur, "DEFAULT.PIM", ci_pim, sizeof ci_pim);
}

// ITEMS.ITM's record id of the installation in bytes rec, or a zero item past its end (n bytes);
// the fired counters -10 (item_read).
static void ci_want(const uint8_t *itm, size_t n, int16_t id, uint8_t *rec)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    if ((size_t)(id + 1) * ITEM_SIZE <= n) {
        world_item_read(itm + (size_t)id * ITEM_SIZE, &it);
    }
    it.fired_min = -10;
    it.fired_sec = -10;
    world_item_write(&it, rec);
}

static World ci_world;
static PARTY ci_party;
static Sf3SceneState ci_sf3;

// captain_add_item(id): no draw, the globals kept, no block left, the log empty; DEFAULT.PIM back
// in *f (host's block) with its size in *n.
static void ci_run(int16_t id, uint8_t **f, size_t *n, int *utest_result)
{
    memcpy(&ci_world, &g_world, sizeof ci_world);
    memcpy(&ci_party, &g_party, sizeof ci_party);
    memcpy(&ci_sf3, &g_sf3, sizeof ci_sf3);
    const uint32_t seed = g_rand.seed;
    const size_t live = mem_test_live();
    log_n = 0;
    captain_add_item(id);
    EXPECT_EQ(0, memcmp(&ci_world, &g_world, sizeof ci_world));
    EXPECT_EQ(0, memcmp(&ci_party, &g_party, sizeof ci_party));
    EXPECT_EQ(0, memcmp(&ci_sf3, &g_sf3, sizeof ci_sf3));
    EXPECT_EQ(N(seed), N(g_rand.seed));
    EXPECT_EQ(N(live), N(mem_test_live()));
    EXPECT_EQ(N(0), N(log_n));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DEFAULT.PIM", cur);
    *f = host_load_file(path, n);
}

// The file's slot k equals want's bytes, every other slot of the 32 ci_pim's.
static bool ci_only(const uint8_t *f, size_t n, int k, const uint8_t *want)
{
    if (f == NULL || n != sizeof ci_pim) {
        fprintf(stderr, "DEFAULT.PIM: %zu bytes, want %zu\n", n, sizeof ci_pim);
        return false;
    }
    for (int i = 0; i < 32; i++) {
        const uint8_t *w = i == k ? want : &ci_pim[(size_t)i * ITEM_SIZE];
        if (memcmp(f + (size_t)i * ITEM_SIZE, w, ITEM_SIZE) != 0) {
            fprintf(stderr, "DEFAULT.PIM: slot %d differs\n", i);
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #247] CI-1 to CI-5 (GD-1.0.1 RL-1; TA-1.0.1.8 AD-17 (d); CP_247 F-4): the captain's ids
// in DEFAULT.PIM of two officers, captain_add_item(id), the slot written:
// CI-1 ids 1-5, 0, 7-9, 0, 11-16, item 42: slot 5 (slot 9 still empty); CI-2 slot 0 empty: 0;
// CI-3 only slot 15 empty: 15; CI-4 all used, slot 3's id -1: 15 overwritten; CI-5 item 59 (the
// fixture's last record) and 60 (past the end: a zero item, fired -10) at slot 5.
UTEST(encounter, CI_1_add_item)
{
    static const struct {
        const char *id;
        int16_t cap[16];
        int16_t item;
        int slot;
    } rows[6] = {
        {"CI-1", {1, 2, 3, 4, 5, 0, 7, 8, 9, 0, 11, 12, 13, 14, 15, 16}, 42, 5},
        {"CI-2", {0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, 42, 0},
        {"CI-3", {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0}, 42, 15},
        {"CI-4", {1, 2, 3, -1, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}, 42, 15},
        {"CI-5", {1, 2, 3, 4, 5, 0, 7, 8, 9, 0, 11, 12, 13, 14, 15, 16}, 59, 5},
        {"CI-5", {1, 2, 3, 4, 5, 0, 7, 8, 9, 0, 11, 12, 13, 14, 15, 16}, 60, 5},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        BEGIN("ci1");
        ASSERT_TRUE(ci_pim_write(rows[r].cap));
        uint8_t want[ITEM_SIZE];
        ci_want(fx_items, sizeof fx_items, rows[r].item, want);
        ITEM w;
        world_item_read(want, &w);
        if (rows[r].item < ITEM_RECS) {
            EXPECT_EQ(N(rows[r].item), N(w.id));
            EXPECT_EQ(N(100 + rows[r].item), N(w.durability));
        } else {
            EXPECT_EQ(N(0), N(w.id));
        }
        EXPECT_EQ(N(-10), N(w.fired_min));
        size_t n = 0;
        uint8_t *f = NULL;
        ci_run(rows[r].item, &f, &n, utest_result);
        if (!ci_only(f, n, rows[r].slot, want)) {
            fprintf(stderr, "%s, item %d\n", rows[r].id, rows[r].item);
            EXPECT_TRUE(false);
        }
        host_free(f);
    }
}

// --------------------------------------------------------------------- the sandbox

// The sandbox's file rel (under SJPORT_GAME_DIR) into the current game as name.
static bool sandbox_copy(const char *rel, const char *name)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    size_t n = 0;
    uint8_t *b = host_load_file(path, &n);
    bool ok = b != NULL && save(cur, name, b, n);
    host_free(b);
    return ok;
}

static uint8_t *sandbox_load(const char *rel, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    return host_load_file(path, n);
}

// RL5-1 (sandbox): a mission of ship type 1 (STAR OF GLYTH), enemy_weapons[3], [4] sentinel
// ITEMs: each slot by C4's readers: an item past ITEMS.ITM's end keeps every byte but flags | 40h,
// ac_magic = (int8) durability and the fired counters -10 (GD-1.0.1 RL-5); an item within it is
// its record so changed. charges is the crew generator's (T-2.2), which runs after ship_load.
UTEST(encounter, RL5_1_star_of_glyth)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: RL5-1 needs SJ_decomp's sandbox");
    }
    fx_default();
    cur_default();
    begin_with("rl51", game_dir());
    ASSERT_TRUE(sandbox_copy("DEFAULT.CRW", "DEFAULT.CRW"));
    ASSERT_TRUE(sandbox_copy("DEFAULT.PIM", "DEFAULT.PIM"));
    mission_set(0, 1);
    ITEM sent;
    memset(&sent, 0xC3, sizeof sent);
    g_world.game.enemy_weapons[3] = sent;
    g_world.game.enemy_weapons[4] = sent;
    g_rand.seed = 7;
    encounter_generate();
    size_t n_shi = 0;
    size_t n_itm = 0;
    uint8_t *shi = sandbox_load("ART/SHIPS.SHI", &n_shi);
    uint8_t *itm = sandbox_load("ART/ITEMS.ITM", &n_itm);
    ASSERT_TRUE(shi != NULL && itm != NULL && n_shi >= 3 * SHIP_SIZE);
    SHIP glyth;
    world_ship_read(shi + 2 * SHIP_SIZE, &glyth);
    EXPECT_EQ(0, strncmp(glyth.name, "STAR OF GLYTH", 13));
    int past = 0;
    for (int i = 0; i < 10; i++) {
        const ITEM *got = &g_world.game.enemy_weapons[i];
        int id = glyth.slots[i].item;
        if (id == 0) {
            EXPECT_EQ(N(0), N(got->id));
            continue;
        }
        ITEM want;
        if (i == 3 || i == 4) {
            want = sent;
        } else {
            memset(&want, 0, sizeof want);
        }
        if ((size_t)(id + 1) * ITEM_SIZE <= n_itm) {
            world_item_read(itm + (size_t)id * ITEM_SIZE, &want);
        } else {
            past++;
        }
        want.flags = (uint16_t)(want.flags | 0x40u);
        want.ac_magic = (int8_t)s8(want.durability);
        want.fired_min = -10;
        want.fired_sec = -10;
        want.charges = got->charges; // enemy_crew_generate's (T-2.2), after ship_load
        uint8_t wb[ITEM_SIZE];
        uint8_t gb[ITEM_SIZE];
        world_item_write(&want, wb);
        world_item_write(got, gb);
        for (int k = 0; k < ITEM_SIZE; k++) {
            if (wb[k] != gb[k]) {
                fprintf(stderr, "slot %d (item %d): byte %02X is %02X, want %02X\n", i, id, k,
                        gb[k], wb[k]);
            }
        }
        EXPECT_EQ(0, memcmp(wb, gb, ITEM_SIZE));
    }
    EXPECT_GT(N(past), N(0));
    host_free(shi);
    host_free(itm);
}

// SB-1 (sandbox): encounter_start at story stage 9 on its DEFAULT files: THE INVINCIBLE (record 3:
// type 2), SHP<picture>S0-8 its files, the class line, song 1, the panel drawn, no stub.
UTEST(encounter, SB_1_sandbox)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: SB-1 needs SJ_decomp's sandbox");
    }
    fx_default();
    cur_default();
    begin_with("sb1", game_dir());
    ASSERT_TRUE(sandbox_copy("DEFAULT.CRW", "DEFAULT.CRW"));
    ASSERT_TRUE(sandbox_copy("DEFAULT.PIM", "DEFAULT.PIM"));
    g_world.dgroup.story_stage = 9;
    g_rand.seed = 99;
    encounter_start();
    EXPECT_EQ(N(3), N(g_world.dgroup.enemy_ship_type));
    EXPECT_EQ(0, strncmp(g_world.game.enemy.name, "THE INVINCIBLE", 14));
    int p = g_world.game.enemy.picture;
    ASSERT_LT(N(p), N(12));
    for (int i = 0; i < 9; i++) {
        char rel[32];
        snprintf(rel, sizeof rel, "ART/SHP%dS%d.MSH", p, i);
        size_t n = 0;
        uint8_t *f = sandbox_load(rel, &n);
        ASSERT_TRUE(f != NULL);
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] != NULL &&
                    memcmp(g_sf3.enemy_ship_images[i], f, n) == 0);
        host_free(f);
    }
    char want[96];
    snprintf(want, sizeof want, "log: : Encountered a %s!", doc_classes[p]);
    EXPECT_LT(N(log_find(want)), N(log_n));
    EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
    EXPECT_EQ(N(0xE1), N(g_world.heading_dot.x));
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
}

// [DR-1.0.1 #247] CI-6 (sandbox; CP_247 §4): its DEFAULT.PIM and ITEMS.ITM, captain_add_item(125):
// slot 7, after 45, 197, 195, 25, 46, 32, 60, holds record 125 "SCEPTRE OF CLOAKING" with the
// fired counters -10; the other 159 items byte for byte.
UTEST(encounter, CI_6_sandbox_sceptre)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: CI-6 needs SJ_decomp's sandbox");
    }
    fx_default();
    cur_default();
    begin_with("ci6", game_dir());
    ASSERT_TRUE(sandbox_copy("DEFAULT.PIM", "DEFAULT.PIM"));
    size_t n_pim = 0;
    size_t n_itm = 0;
    uint8_t *pim = sandbox_load("DEFAULT.PIM", &n_pim);
    uint8_t *itm = sandbox_load("ART/ITEMS.ITM", &n_itm);
    ASSERT_TRUE(pim != NULL && itm != NULL);
    ASSERT_EQ(N(160 * ITEM_SIZE), N(n_pim));
    static const int16_t before[7] = {45, 197, 195, 25, 46, 32, 60};
    for (int i = 0; i < 8; i++) {
        ITEM it;
        world_item_read(pim + (size_t)i * ITEM_SIZE, &it);
        EXPECT_EQ(N(i < 7 ? before[i] : 0), N(it.id));
    }
    uint8_t want[ITEM_SIZE];
    ci_want(itm, n_itm, 125, want);
    ITEM w;
    world_item_read(want, &w);
    EXPECT_EQ(N(125), N(w.id));
    EXPECT_EQ(0, strncmp(w.name, "SCEPTRE OF CLOAKING", 19));
    size_t n = 0;
    uint8_t *f = NULL;
    ci_run(125, &f, &n, utest_result);
    ASSERT_TRUE(f != NULL);
    ASSERT_EQ(N(n_pim), N(n));
    for (int i = 0; i < 160; i++) {
        const uint8_t *e = i == 7 ? want : pim + (size_t)i * ITEM_SIZE;
        EXPECT_EQ(0, memcmp(f + (size_t)i * ITEM_SIZE, e, ITEM_SIZE));
    }
    host_free(f);
    host_free(pim);
    host_free(itm);
}

// ------------------------------------------------------------------------------ the trace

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

// The traced session: a mission of type 3 (enemy_ship_type 4: the sceptre's test) with a lookout.
static uint32_t trc_seed, trc_end;

static char *trc_run(const char *leaf, const char *file)
{
    es_begin(leaf, 3);
    g_party.crew_positions[5] = 1;
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trace", root);
    if (!host_make_dirs(dir)) {
        return NULL;
    }
    trace_enable(dir);
    trace_begin_run("SF3");
    trc_seed = 4242;
    g_rand.seed = trc_seed;
    encounter_start();
    trc_end = g_rand.seed;
    if (!trace_finish()) {
        return NULL;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, file);
    size_t size = 0;
    return host_load_file(path, &size);
}

// TRC-1: functions.tsv: the order of first calls and the five's counts (citadel_ship_load none).
UTEST(encounter, TRC_1_functions)
{
    char *text = trc_run("trc1", "functions.tsv");
    ASSERT_TRUE(text != NULL);
    static const char *const order[] = {"encounter_start",
                                        "spelljam_set_mode",
                                        "crew_heal_travel_days",
                                        "encounter_generate",
                                        "enemy_personality_roll",
                                        "enemy_ship_roll",
                                        "ship_load",
                                        "enemy_crew_generate",
                                        "enemy_helm_roll",
                                        "enemy_cargo_generate",
                                        "ship_speed_update",
                                        "enemy_ship_options_roll",
                                        "captain_has_sceptre",
                                        "combat_crew_hp_load",
                                        "view_frame_draw",
                                        "caplog_entry_begin",
                                        "caplog_append",
                                        "combat_panel_setup"};
    long prev = 0;
    for (size_t i = 0; i < COUNT(order); i++) {
        long calls = 0;
        long rank = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank));
        EXPECT_GT(N(rank), N(prev));
        prev = rank;
        if (i == 0 || i == 3 || i == 13 || i == 17) {
            EXPECT_EQ(N(1), N(calls));
        }
    }
    long calls = 0;
    long rank = 0;
    EXPECT_FALSE(trace_row(text, "citadel_ship_load", &calls, &rank));
    host_free(text);
}

// TRC-2: rand.tsv: the last 5 rows (the placement's 4, the mission's 1) under encounter_generate,
// their values the stream's; no enc_ helper named.
UTEST(encounter, TRC_2_draws)
{
    char *text = trc_run("trc2", "rand.tsv");
    ASSERT_TRUE(text != NULL);
    long n = draws_between(trc_seed, trc_end);
    long rows = 0;
    const char *line = strchr(text, '\n');
    ASSERT_TRUE(line != NULL);
    for (line++; *line != '\0';) {
        const char *end = strchr(line, '\n');
        size_t len = end != NULL ? (size_t)(end - line) : strlen(line);
        char fn[64] = {0};
        char kind[16] = {0};
        long run = -1;
        long value = -1;
        if (sscanf(line, "%ld\t%15[^\t]\t%63[^\t]\t%ld", &run, kind, fn, &value) == 4 &&
            strcmp(kind, "draw") == 0) {
            rows++;
            if (rows > n - 5) {
                EXPECT_EQ(0, strcmp(fn, "encounter_generate"));
                EXPECT_EQ(N(draw_at(trc_seed, rows)), N(value));
            }
            EXPECT_TRUE(strncmp(fn, "enc_", 4) != 0);
        }
        line += len;
        if (*line == '\n') {
            line++;
        }
    }
    EXPECT_EQ(N(n), N(rows));
    host_free(text);
}

#endif

#else

// ------------------------------------------- suite encounter_exit: one process for each case

// Each case ends the process in its call: CTest checks the exit code 1, the marker and the fatal
// on stderr and no "returned" (tests/CMakeLists.txt). 98 means a broken fixture. Each case has a
// scratch leaf of its own (its id), as CTest may run them at once.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// X-1: a count of 111 records: the 111th's slot 120 (GD-1.0.1 PD-68).
UTEST(encounter_exit, X_1_count_111)
{
    (void)utest_result;
    fx_default();
    cur_default();
    cur_word = 111;
    cur_count = 111;
    begin("x1");
    static World w;
    static PARTY p;
    marker("X-1");
    combat_crew_hp_load(&w, &p);
    returned();
}

// X-2: no DEFAULT.CRW: error_exit(235h).
UTEST(encounter_exit, X_2_no_crw)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x2");
    if (files_unlink("default.crw") != 0) {
        exit(98);
    }
    static World w;
    static PARTY p;
    marker("X-2");
    combat_crew_hp_load(&w, &p);
    returned();
}

// X-3: crew 0 + 1: the half-sum 0 (F-4).
UTEST(encounter_exit, X_3_crew_half_0)
{
    (void)utest_result;
    fx_default();
    cur_default();
    fx_ships[3].crew_min = 0;
    fx_ships[3].crew_max = 1;
    begin("x3");
    mission_set(0, 2);
    marker("X-3");
    encounter_generate();
    returned();
}

// X-4: our picture 12: the hostility index past the table (F-2).
UTEST(encounter_exit, X_4_picture_12)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x4");
    mission_set(0, 2);
    g_world.game.ship.picture = 12;
    marker("X-4");
    encounter_generate();
    returned();
}

// X-5: the enemy's picture 200: SHP200S0 is no file, error_exit(B6h).
UTEST(encounter_exit, X_5_enemy_picture_200)
{
    (void)utest_result;
    fx_default();
    cur_default();
    fx_ships[3].picture = 200;
    begin("x5");
    mission_set(0, 2);
    marker("X-5");
    encounter_generate();
    returned();
}

// X-6: the citadel without CITADEL.MSH: C2's FATAL_FILE before error_exit(64h).
UTEST(encounter_exit, X_6_no_citadel)
{
    (void)utest_result;
    fx_default();
    cur_default();
    fx_no_citadel = true;
    begin("x6");
    g_world.dgroup.story_stage = 3;
    g_world.dgroup.story_arg = 1;
    marker("X-6");
    encounter_generate();
    returned();
}

// X-7: no panel: FATAL_PORT before the write through it (F-11).
UTEST(encounter_exit, X_7_no_panel)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x7");
    mission_set(0, 2);
    g_panel_last_button = NULL;
    marker("X-7");
    encounter_start();
    returned();
}

// X-8 and X-9: our icon 0 NULL, the enemy's icon 0 NULL (F-13).
UTEST(encounter_exit, X_8_own_icon)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x8");
    g_sf3.icon_own_ship[0] = NULL;
    marker("X-8");
    combat_panel_setup();
    returned();
}

UTEST(encounter_exit, X_9_enemy_icon)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x9");
    g_sf3.icon_enemy_ship[0] = NULL;
    marker("X-9");
    combat_panel_setup();
    returned();
}

// X-10: no RADAR.MSH: C2's FATAL_FILE before error_exit(8Eh).
UTEST(encounter_exit, X_10_no_radar)
{
    (void)utest_result;
    fx_default();
    cur_default();
    fx_no_radar = true;
    begin("x10");
    marker("X-10");
    combat_panel_setup();
    returned();
}

// [DR-1.0.1 #247] X-11: captain_add_item's block refused: the original's error_exit(31h) (CP_247
// F-4, F-5 (a)).
UTEST(encounter_exit, X_11_add_item_block)
{
    (void)utest_result;
    fx_default();
    cur_default();
    begin("x11");
    mem_test_fail_alloc(1);
    marker("X-11");
    captain_add_item(42);
    returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "space.encounter needs SDL_VIDEO_DRIVER=dummy\n");
        return 2;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
