// [DR-1.0.1 #321] deck.parley (TA-1.0.1.10 §4.1, §4.2, §4.10, §4.11, §8, AD-4, AD-12, AD-13;
// GD-1.0.1 RL-1, RL-8, PD-16, AC-30, §13; coding plan CP_321 §4, D-9): game/deck's parley, OVL20's
// parley_demand_surrender, parley_offer_quarter, parley_suggest_withdraw, parley_ask_quarter and
// parley_beg_mercy, and OVL12's combat_strength_ratio (SJ_decomp src/otc/OVL20.c, OVL12.c;
// docs/game/otc-negotiation.md).
//
// No files. Every handler row starts from the program images ([maintenance #389] no hook), in
// virtual time on the fixed clock with a time observer and no tick
// handler, on a 320 x 200 buffer with no erase buffer and the identity font of test_panel.c in all
// three slots. A row sets the level sums and refusal, and g_rand.seed to a state whose draws fall
// in the row's ranges, which the test's model of Borland's generator (s * 015A4E35h + 1, the draw
// (s >> 16) & 7FFFh, d = draw x 100 / 8000h) finds by a search over 0-2^24 (exit 98 when none
// does). Box i is seen at 200(i + 1) ms of virtual time and answered 50 ms later (Enter: yes or
// close; ESC: no): a message box by its EV_MESSAGE_BOX event, a confirm box by which of the eight
// confirm texts the observer finds drawn in colour B0h, the paged box by its two lines. From 500
// ms past the last slot a guard pushes ESC every 500 ms, at most 8 times, so a missing box cannot
// hang a row and an extra one fails it. Each row's outcome is one line (the start mode, over,
// refusal, enemy_talks, the boxes, the draws, the rest of g_otc byte for byte, g_party, the
// guards and the live blocks) compared with the row's expected line. The ratio's
// rows run on a local OtcState of 5Ah but the two sums. Nothing expected is computed by
// src/game/deck.
//
// Built a second time with DECK_PARLEY_EXITS as test_deck_parley_exits, whose parley_exit cases
// end the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr.
// Each writes "<ID> ok" before its call and "returned" after it, then exits 99. main refuses to
// run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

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

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// The screen, the time unit, the box colour, the slots' spacing and answer delay, the guards.
enum {
    SW = 320,
    SH = 200,
    MS = 1000000,
    COLOR = 0xB0,
    SLOT_MS = 200,
    ANSWER_MS = 50,
    GUARD_AFTER_MS = 500,
    GUARD_EVERY_MS = 500,
    GUARDS = 8,
    KEY_ENTER = 0x0D,
    KEY_ESC = 0x1B,
    MAX_DRAWS = 6,
    MAX_BOXES = 6
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

// ------------------------------------------------------------------------------ the fixture

// The identity font: rows the code, the lower half shifted left by 4; height 6, advance 6, the
// space's 2 (test_panel.c's).
static FONT *font;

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

static DRAWBUF *tgt;

// [maintenance #389]
// Every module the functions touch at its program image; the target (no erase
// buffer) current and cleared, the font in all three slots, the parley panel's colours (30h, 34h,
// 3Dh, combat_negotiate's). No files and no folders (test_round.c's start without them).
static bool start(void)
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
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(SW, SH, 0, 0x4B, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    memset(tgt->bits, 0, (size_t)SW * SH);
    if (font == NULL) {
        font = font_make();
    }
    g_font = font;
    g_font_tiny = font;
    g_font_normal = font;
    g_font_large = font;
    gui_set_colors(0x30, 0x34, 0x3D);
    return true;
}

#ifndef DECK_PARLEY_EXITS
static void on_event(const DomainEvent *ev, void *ctx);

// The message boxes' events, subscribed once (test_round.c's).
static void subscribe(void)
{
    static bool subscribed;
    if (!subscribed) {
        events_subscribe(on_event, NULL);
        subscribed = true;
    }
}
#endif

#ifndef DECK_PARLEY_EXITS

// ------------------------------------------------------------------------------ the model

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

// A draw as the handlers take it: 0-99.
static int m_d(uint32_t *s) { return (int32_t)m_draw(s) * 100 / 0x8000; }

// The first state in 0-2^24 whose n draws fall in lo[k]-hi[k]; none: exit 98 (CP_321 R-4).
static uint32_t seed_search(int n, const int *lo, const int *hi)
{
    for (uint32_t s = 0; s < (1u << 24); s++) {
        uint32_t m = s;
        bool ok = true;
        for (int k = 0; k < n && ok; k++) {
            int d = m_d(&m);
            ok = d >= lo[k] && d <= hi[k];
        }
        if (ok) {
            return s;
        }
    }
    exit(98);
}

// The draws taken from seed to now (0-32), else -1.
static int draws_taken(uint32_t seed, uint32_t now)
{
    for (int k = 0; k <= 32; k++) {
        if (m_after(seed, k) == now) {
            return k;
        }
    }
    return -1;
}

// ------------------------------------------------------------------------------ the texts

// The texts by a code letter: the confirm boxes' eight, the message boxes' four, the paged box's
// text (P), its two lines as the identity font splits it (CP_321 C-6).
typedef struct Text {
    char code;
    char kind; // 'C' confirm, 'M' message, 'P' paged
    const char *text;
} Text;

static const Text texts[] = {
    {'a', 'C', "SPARE MY CREW AND CARGO AND I WILL SURRENDER."},
    {'b', 'C', "LET US BOTH WITHDRAW."},
    {'c', 'C', "SURRENDER, AND I WILL SPARE YOUR CREW."},
    {'d', 'C', "I DEMAND YOUR SURRENDER"},
    {'e', 'C', "SURRENDER OR DIE."},
    {'g', 'C', "WITHDRAW OR FACE MORE BLOODY BATTLE."},
    {'j', 'C', "SURRENDER, AND I MAY BE MERCIFUL."},
    {'k', 'C', "I DEMAND THAT YOU SURRENDER!"},
    {'L', 'M', "I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE YOURSELF!"},
    {'f', 'M', "THEN FACE THE CONSEQUENCES!"},
    {'h', 'M', "I ACCEPT YOUR OFFER TO WITHDRAW."},
    {'i', 'M', "WE FIGHT TO THE DEATH!"},
    {'P', 'P', "I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE YOURSELF! I WILL CRUSH YOU LIKE INSECTS!"},
};

static const char paged_line_1[] = "I LAUGH AT YOUR FEEBLE ATTEMPT TO SAVE";
static const char paged_line_2[] = "YOURSELF! I WILL CRUSH YOU LIKE INSECTS!";

static const Text *text_of(char code)
{
    for (size_t i = 0; i < COUNT(texts); i++) {
        if (texts[i].code == code) {
            return &texts[i];
        }
    }
    return NULL;
}

// ------------------------------------------------------------------------------ the boxes seen

// The boxes seen, in order, as code letters ('?' an unknown message, '*' more than one confirm
// text drawn at once).
static char seen[32];
static size_t seen_n;

static void seen_add(char c)
{
    if (seen_n + 1 < sizeof seen) {
        seen[seen_n++] = c;
        seen[seen_n] = '\0';
    }
}

static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    if (ev->kind != EV_MESSAGE_BOX) {
        return;
    }
    char c = '?';
    for (size_t i = 0; i < COUNT(texts); i++) {
        if (texts[i].kind == 'M' && ev->text != NULL && strcmp(ev->text, texts[i].text) == 0) {
            c = texts[i].code;
        }
    }
    seen_add(c);
    // [DR-1.0.1 #326] Every parley message box is centred (dx, dy 0): its OK button, the
    // dispatcher's bounds still, at (144, 100); '@' marks one elsewhere.
    if (g_gui_bounds_x1 != 144 || g_gui_bounds_y1 != 100) {
        seen_add('@');
    }
}

// The identity font's text at (x, y), every pixel of its glyphs' set bits in the box colour.
static bool text_at(int x, int y, const char *text)
{
    long pixels = 0;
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
                if (tgt->bits[(y + r) * SW + x + k] != COLOR) {
                    return false;
                }
                pixels++;
            }
        }
        x += b == ' ' ? 2 : 6;
    }
    return pixels > 0;
}

// The text drawn anywhere on the buffer.
static bool text_seen(const char *text)
{
    for (int y = 0; y < SH; y++) {
        for (int x = 0; x < SW; x++) {
            if (text_at(x, y, text)) {
                return true;
            }
        }
    }
    return false;
}

// A slot's look at the screen: the one confirm text drawn, or the paged box's two lines.
static void capture(void)
{
    int hits = 0;
    char hit = '\0';
    for (size_t i = 0; i < COUNT(texts); i++) {
        if (texts[i].kind == 'C' && text_seen(texts[i].text)) {
            hits++;
            hit = texts[i].code;
        }
    }
    if (hits == 1) {
        seen_add(hit);
    } else if (hits > 1) {
        seen_add('*');
    }
    if (text_seen(paged_line_1) && text_seen(paged_line_2)) {
        seen_add('P');
        // [DR-1.0.1 #326] The paged box centred (dx, dy 0): its button row at 77 + 1Ah.
        if (g_gui_bounds_y1 != 103) {
            seen_add('@');
        }
    }
}

// ---------------------------------------------------------------------- the time observer

typedef enum { A_KEY, A_CALL } ActionKind;

typedef struct Action {
    uint64_t at;
    void (*fn)(void);
    ActionKind kind;
    int16_t code;
    bool done;
} Action;

static Action acts[2 * MAX_BOXES + GUARDS + 4];
static int acts_n;
static int guards_fired;

// A key record as the writers make it (test_round.c's ring_put).
static void key_put(int16_t code)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    memset(ev, 0, sizeof *ev);
    ev->type = 6;
    ev->code = code;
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
        if (a->kind == A_KEY) {
            key_put(a->code);
        } else {
            a->fn();
        }
    }
}

static Action *act_at(int ms, ActionKind kind)
{
    if (acts_n >= (int)COUNT(acts)) {
        exit(98);
    }
    Action *a = &acts[acts_n++];
    memset(a, 0, sizeof *a);
    a->at = (uint64_t)ms * MS;
    a->kind = kind;
    return a;
}

static void key_at(int ms, int16_t code) { act_at(ms, A_KEY)->code = code; }

static void call_at(int ms, void (*fn)(void)) { act_at(ms, A_CALL)->fn = fn; }

static void guard(void)
{
    guards_fired++;
    key_put(KEY_ESC);
}

// ------------------------------------------------------------------------------ the rows

typedef enum { H_DEMAND, H_OFFER, H_SUGGEST, H_ASK, H_BEG } Handler;

static void (*const handlers[5])(void) = {parley_demand_surrender, parley_offer_quarter,
                                          parley_suggest_withdraw, parley_ask_quarter,
                                          parley_beg_mercy};

// A handler row (CP_321 §4): draws "4", "20-39", "*" (0-99), space-separated, in order; boxes as
// pairs, a text code and the answer ('+' yes, '-' no, '.' a message or paged box closed);
// result 0 for nothing, else the start mode (over 1); refusal_after -1 for unchanged; silenced:
// enemy_talks 0 after (1 before).
typedef struct Row {
    const char *id;
    int16_t h; // a Handler
    int16_t crew, enemy;
    int16_t refusal;
    const char *draws;
    const char *boxes;
    int16_t result;
    int16_t refusal_after;
    bool silenced;
} Row;

// The draws' ranges of spec; their count.
static int draws_parse(const char *spec, int *lo, int *hi)
{
    int n = 0;
    const char *p = spec;
    while (*p != '\0') {
        while (*p == ' ') {
            p++;
        }
        if (*p == '\0') {
            break;
        }
        if (n >= MAX_DRAWS) {
            exit(98);
        }
        if (*p == '*') {
            lo[n] = 0;
            hi[n] = 99;
            p++;
        } else {
            char *end = NULL;
            lo[n] = (int)strtol(p, &end, 10);
            hi[n] = lo[n];
            p = end;
            if (*p == '-') {
                hi[n] = (int)strtol(p + 1, &end, 10);
                p = end;
            }
        }
        n++;
    }
    return n;
}

// One row run: its outcome line into out, its expected line into want.
static void row_run(const Row *row, char *out, size_t out_n, char *want, size_t want_n)
{
    int lo[MAX_DRAWS];
    int hi[MAX_DRAWS];
    int nd = draws_parse(row->draws, lo, hi);
    size_t nb = strlen(row->boxes) / 2;
    if (nb > MAX_BOXES || !start()) {
        exit(98);
    }
    subscribe();
    // The expected boxes as code letters, the answers as keys.
    char want_boxes[MAX_BOXES + 1];
    int16_t keys[MAX_BOXES];
    for (size_t i = 0; i < nb; i++) {
        const Text *t = text_of(row->boxes[2 * i]);
        if (t == NULL) {
            exit(98);
        }
        want_boxes[i] = t->code;
        keys[i] = row->boxes[2 * i + 1] == '-' ? KEY_ESC : KEY_ENTER;
    }
    want_boxes[nb] = '\0';
    g_otc.crew_levels = row->crew;
    g_otc.enemy_levels = row->enemy;
    g_otc.refusal = (uint8_t)row->refusal;
    g_otc.enemy_talks = 1;
    uint32_t seed = nd == 0 ? 0x1234u : seed_search(nd, lo, hi);
    g_rand.seed = seed;
    static OtcState before;
    static PARTY party_before;
    memcpy(&before, &g_otc, sizeof before);
    memcpy(&party_before, &g_party, sizeof party_before);
    seen_n = 0;
    seen[0] = '\0';
    acts_n = 0;
    guards_fired = 0;
    for (size_t i = 0; i < nb; i++) {
        int at = SLOT_MS * (int)(i + 1);
        call_at(at, capture);
        key_at(at + ANSWER_MS, keys[i]);
    }
    for (int g = 0; g < GUARDS; g++) {
        call_at(SLOT_MS * (int)nb + GUARD_AFTER_MS + GUARD_EVERY_MS * g, guard);
    }
    host_use_virtual_time(&clock_1993, time_seen, NULL);
    tick_reset();
    size_t live = mem_test_live();
    handlers[row->h]();
    host_use_virtual_time(&clock_1993, NULL, NULL);
    // The rest of g_otc: its bytes with the four fields put back.
    static OtcState rest;
    memcpy(&rest, &g_otc, sizeof rest);
    rest.talk_result = before.talk_result;
    rest.over = before.over;
    rest.refusal = before.refusal;
    rest.enemy_talks = before.enemy_talks;
    snprintf(out, out_n,
             "%s talk=%d over=%d refusal=%d talks=%d boxes=%s draws=%d rest=%d party=%d "
             "guards=%d live=%d",
             row->id, g_otc.talk_result, g_otc.over, g_otc.refusal, g_otc.enemy_talks, seen,
             draws_taken(seed, g_rand.seed), memcmp(&rest, &before, sizeof rest) == 0,
             memcmp(&party_before, &g_party, sizeof party_before) == 0, guards_fired,
             mem_test_live() == live);
    snprintf(want, want_n,
             "%s talk=%d over=%d refusal=%d talks=%d boxes=%s draws=%d rest=1 party=1 guards=0 "
             "live=1",
             row->id, row->result, row->result != 0 ? 1 : 0,
             row->refusal_after < 0 ? row->refusal : row->refusal_after, row->silenced ? 0 : 1,
             want_boxes, nd);
}

static void rows_run(const Row *rows, size_t n, int *utest_result)
{
    char out[512];
    char want[512];
    for (size_t i = 0; i < n; i++) {
        row_run(&rows[i], out, sizeof out, want, sizeof want);
        EXPECT_STREQ(want, out);
    }
}

#define ROWS(rows) rows_run(rows, COUNT(rows), utest_result)

// The sums: m (10, 10: ratio 1), s (21, 1: 21), w (1, 21: -21).
#define M_ 10, 10
#define S_ 21, 1
#define W_ 1, 21

// ------------------------------------------------------------------------------ SR: the ratio

static OtcState ls;
static OtcState ls_before;
static OtcState g_before;

// combat_strength_ratio on a local state of 5Ah but the sums; *kept: no draw, g_otc's bytes and
// the local state unchanged (SR-6).
static int16_t ratio_of(int16_t crew, int16_t enemy, bool *kept)
{
    memset(&ls, 0x5A, sizeof ls);
    ls.crew_levels = crew;
    ls.enemy_levels = enemy;
    memcpy(&ls_before, &ls, sizeof ls);
    memcpy(&g_before, &g_otc, sizeof g_before);
    g_rand.seed = 0x1234u;
    int16_t v = combat_strength_ratio(&ls);
    *kept = g_rand.seed == 0x1234u && memcmp(&g_before, &g_otc, sizeof g_before) == 0 &&
            memcmp(&ls_before, &ls, sizeof ls) == 0;
    return v;
}

typedef struct RatioRow {
    int16_t crew, enemy, want;
} RatioRow;

static void ratio_rows(const RatioRow *rows, size_t n, int *utest_result)
{
    ASSERT_TRUE(start());
    for (size_t i = 0; i < n; i++) {
        bool kept = false;
        int16_t v = ratio_of(rows[i].crew, rows[i].enemy, &kept);
        EXPECT_EQ(N(rows[i].want), N(v));
        EXPECT_TRUE(kept);
        if (v != rows[i].want) {
            fprintf(stderr, "  ratio (%d, %d)\n", rows[i].crew, rows[i].enemy);
        }
    }
}

// SR-1: the branch at equal sums and one apart, and the bands' ratios.
UTEST(parley, SR_1_ratio)
{
    static const RatioRow rows[] = {{10, 10, 1},  {10, 11, -1}, {11, 10, 1},
                                    {20, 1, 20},  {21, 1, 21},  {41, 2, 20},
                                    {1, 20, -20}, {1, 21, -21}, {2, 41, -20}};
    ratio_rows(rows, COUNT(rows), utest_result);
}

// SR-2: GD-1.0.1 PD-16: the enemy's sum 0 as the divisor gives 21, ours -21; a zero sum that is
// not the divisor gives 0.
UTEST(parley, SR_2_divisor_zero)
{
    static const RatioRow rows[] = {{0, 0, 21},  {5, 0, 21}, {1, 0, 21}, {0, 5, -21},
                                    {0, 1, -21}, {1, 1, 1},  {-3, 0, 0}, {0, -3, 0}};
    ratio_rows(rows, COUNT(rows), utest_result);
}

// SR-3: the 16-bit product, kept (GD-1.0.1 §13): 327 and 328, and the wrong signs at 400.
UTEST(parley, SR_3_product_16_bit)
{
    static const RatioRow rows[] = {{327, 1, 327}, {328, 1, -327}, {10, 400, 25}, {400, 10, -25}};
    ratio_rows(rows, COUNT(rows), utest_result);
}

// SR-4: the drift's negative sums.
UTEST(parley, SR_4_negative_sums)
{
    static const RatioRow rows[] = {{-5, 10, 2}, {10, -5, -2}};
    ratio_rows(rows, COUNT(rows), utest_result);
}

// SR-5: the overflow's other side: the product one off, the divisor one off.
UTEST(parley, SR_5_overflow_neighbours)
{
    static const RatioRow rows[] = {{8191, -1, -326}, {8192, -2, 163}, {-2, 24576, -163}};
    ratio_rows(rows, COUNT(rows), utest_result);
}

// ------------------------------------------------------------------------------ DEMAND SURRENDER

// DS-1: below -20 the laugh and + 10 under F0h, no draw; at -20 the roll (the middle's reply 4).
UTEST(parley, DS_1_weak)
{
    static const Row rows[] = {
        {"DS-1a", H_DEMAND, W_, 0, "", "L.", 0, 10, false},
        {"DS-1b", H_DEMAND, W_, 0xEF, "", "L.", 0, 0xF9, false},
        {"DS-1c", H_DEMAND, W_, 0xF0, "", "L.", 0, -1, false},
        {"DS-1d", H_DEMAND, 1, 20, 0, "99", "L.", 0, 5, false},
    };
    ROWS(rows);
}

// DS-2 to DS-6: the middle table's replies at their edges.
UTEST(parley, DS_2_6_middle)
{
    static const Row rows[] = {
        {"DS-2a", H_DEMAND, M_, 0, "4", "a+", 7, -1, false},
        {"DS-2b", H_DEMAND, M_, 0, "4", "a-", 0, -1, false},
        {"DS-3a", H_DEMAND, M_, 0, "5", "b+", 5, -1, false},
        {"DS-3b", H_DEMAND, M_, 0, "5", "b-", 0, 5, false},
        {"DS-3c", H_DEMAND, M_, 0, "19", "b-", 0, 5, false},
        {"DS-4a", H_DEMAND, M_, 0, "20", "c+", 9, -1, false},
        {"DS-4b", H_DEMAND, M_, 0, "20", "c-", 0, 20, false},
        {"DS-4c", H_DEMAND, M_, 0, "39", "c-", 0, 20, false},
        {"DS-5a", H_DEMAND, M_, 0, "40", "d+", 8, -1, false},
        {"DS-5b", H_DEMAND, M_, 0, "40", "d-", 0, -1, false},
        {"DS-5c", H_DEMAND, M_, 0, "59", "d-", 0, -1, false},
        {"DS-6a", H_DEMAND, M_, 0, "60", "L.", 0, 5, false},
        {"DS-6b", H_DEMAND, M_, 0, "99", "L.", 0, 5, false},
        {"DS-6c", H_DEMAND, M_, 0xEF, "0", "L.", 0, 0xF4, false},
        {"DS-6d", H_DEMAND, M_, 0xF0, "0", "L.", 0, -1, false},
    };
    ROWS(rows);
}

// DS-7: refusal in the roll: 20 + 0 is reply 2; 100 + 0 is capped at 99 (index 19). DS-8: the
// bands at 20 (middle) and 21 (strong).
UTEST(parley, DS_7_8_roll_and_bands)
{
    static const Row rows[] = {
        {"DS-7a", H_DEMAND, M_, 20, "0", "c-", 0, 40, false},
        {"DS-7b", H_DEMAND, M_, 100, "0", "L.", 0, 105, false},
        {"DS-8a", H_DEMAND, 20, 1, 0, "0", "a+", 7, -1, false},
        {"DS-8b", H_DEMAND, S_, 0, "0", "", 6, -1, false},
    };
    ROWS(rows);
}

// DS-9 to DS-14: the strong table's replies, their later draws and the chains 2 -> 1, 4 -> 3.
UTEST(parley, DS_9_14_strong)
{
    static const Row rows[] = {
        {"DS-9a", H_DEMAND, S_, 0, "9", "", 6, -1, false},
        {"DS-9b", H_DEMAND, S_, 0, "10", "a+", 7, -1, false},
        {"DS-9c", H_DEMAND, S_, 0, "10 49", "a-", 6, -1, false},
        {"DS-9d", H_DEMAND, S_, 0, "39 50", "a-", 0, -1, false},
        {"DS-10a", H_DEMAND, S_, 0, "40", "b+", 5, -1, false},
        {"DS-10b", H_DEMAND, S_, 0, "40 70", "b-", 0, -1, false},
        {"DS-10c", H_DEMAND, S_, 0, "69 69", "b-", 6, -1, false},
        {"DS-10d", H_DEMAND, S_, 0, "40 30", "b-", 6, -1, false},
        {"DS-11a", H_DEMAND, S_, 0, "40 29", "b-a+", 7, -1, false},
        {"DS-11b", H_DEMAND, S_, 0, "40 29 49", "b-a-", 6, -1, false},
        {"DS-11c", H_DEMAND, S_, 0, "40 29 50", "b-a-", 0, -1, false},
        {"DS-12a", H_DEMAND, S_, 0, "70", "c+", 9, -1, false},
        {"DS-12b", H_DEMAND, S_, 0, "79", "c-", 0, 20, false},
        {"DS-13a", H_DEMAND, S_, 0, "80", "d+", 8, -1, false},
        {"DS-13b", H_DEMAND, S_, 0, "80 15", "d-", 0, -1, false},
        {"DS-13c", H_DEMAND, S_, 0, "89 14", "d-c+", 9, -1, false},
        {"DS-13d", H_DEMAND, S_, 0, "89 14", "d-c-", 0, 20, false},
        {"DS-14a", H_DEMAND, S_, 0, "90", "L.", 0, 5, false},
        {"DS-14b", H_DEMAND, S_, 0xEF, "*", "L.", 0, 0xF4, false},
        {"DS-14c", H_DEMAND, S_, 0xF0, "*", "L.", 0, -1, false},
    };
    ROWS(rows);
}

// ------------------------------------------------------------------------------ OFFER QUARTER

// OQ-1 to OQ-3: below -20 as DEMAND; at -20 the roll; the middle table's replies 0-2.
UTEST(parley, OQ_1_3)
{
    static const Row rows[] = {
        {"OQ-1a", H_OFFER, W_, 0, "", "L.", 0, 10, false},
        {"OQ-1b", H_OFFER, W_, 0xEF, "", "L.", 0, 0xF9, false},
        {"OQ-1c", H_OFFER, W_, 0xF0, "", "L.", 0, -1, false},
        {"OQ-1d", H_OFFER, 1, 20, 0, "4", "", 7, -1, false},
        {"OQ-2a", H_OFFER, M_, 0, "4", "", 7, -1, false},
        {"OQ-2b", H_OFFER, M_, 0, "5", "b+", 5, -1, false},
        {"OQ-2c", H_OFFER, M_, 0, "5", "b-", 0, 5, false},
        {"OQ-2d", H_OFFER, M_, 0, "19", "b-", 0, 5, false},
        {"OQ-3a", H_OFFER, M_, 0, "20", "c+", 9, -1, false},
        {"OQ-3b", H_OFFER, M_, 0, "20 10", "c-", 0, -1, false},
        {"OQ-3c", H_OFFER, M_, 0, "39 30", "c-e+", 8, -1, false},
        {"OQ-3d", H_OFFER, M_, 0, "20 30", "c-e-", 0, -1, false},
    };
    ROWS(rows);
}

// OQ-4, OQ-5: the second reply (kept, GD-1.0.1 §13) and the loop to its last reply.
UTEST(parley, OQ_4_5_roll_again)
{
    static const Row rows[] = {
        {"OQ-4a", H_OFFER, M_, 0, "20 11 4", "c-", 7, -1, false},
        {"OQ-4b", H_OFFER, M_, 0, "20 29 60", "c-L.", 0, 5, false},
        {"OQ-5", H_OFFER, M_, 0, "20-39 11-29 20-39 11-29 40-59", "c-c-d-f.", 0, 20, false},
    };
    ROWS(rows);
}

// OQ-6 to OQ-9: the middle's replies 3 and 4, the bands, the strong table (its laugh adds no
// refusal: kept).
UTEST(parley, OQ_6_9)
{
    static const Row rows[] = {
        {"OQ-6a", H_OFFER, M_, 0, "40", "d+", 8, -1, false},
        {"OQ-6b", H_OFFER, M_, 0, "59", "d-f.", 0, 20, false},
        {"OQ-7a", H_OFFER, M_, 0, "60", "L.", 0, 5, false},
        {"OQ-7b", H_OFFER, M_, 0xEF, "*", "L.", 0, 0xF4, false},
        {"OQ-7c", H_OFFER, M_, 0xF0, "*", "L.", 0, -1, false},
        {"OQ-8a", H_OFFER, 20, 1, 0, "60", "L.", 0, 5, false},
        {"OQ-8b", H_OFFER, S_, 0, "59", "", 7, -1, false},
        {"OQ-8c", H_OFFER, S_, 0, "60", "g+", 5, -1, false},
        {"OQ-8d", H_OFFER, S_, 0, "60 64", "g-", 7, -1, false},
        {"OQ-8e", H_OFFER, S_, 0, "79 65", "g-", 0, -1, false},
        {"OQ-9a", H_OFFER, S_, 0, "80", "L.", 0, -1, false},
        {"OQ-9b", H_OFFER, S_, 0xEF, "*", "L.", 0, -1, false},
    };
    ROWS(rows);
}

// ------------------------------------------------------------------------------ SUGGEST WITHDRAW

// SW-1 to SW-4: the weak table, the empty retry (kept), the fight to the death, the paged laugh
// (C3:Q-5), and -20's middle table.
UTEST(parley, SW_1_4_weak)
{
    static const Row rows[] = {
        {"SW-1a", H_SUGGEST, W_, 0, "19", "h.", 5, -1, false},
        {"SW-1b", H_SUGGEST, W_, 0, "20", "c+", 9, -1, false},
        {"SW-1c", H_SUGGEST, W_, 0, "20 60", "c-", 0, -1, false},
        {"SW-1d", H_SUGGEST, W_, 0, "49 61", "c-h.", 5, -1, false},
        {"SW-2a", H_SUGGEST, W_, 0, "50", "d+", 8, -1, false},
        {"SW-2b", H_SUGGEST, W_, 0, "50 4", "d-h.", 5, -1, false},
        {"SW-2c", H_SUGGEST, W_, 0, "50 5", "d-", 0, -1, false},
        {"SW-2d", H_SUGGEST, W_, 0, "50 24", "d-", 0, -1, false},
        {"SW-2e", H_SUGGEST, W_, 0, "50 25", "d-i.", 0, -1, true},
        {"SW-2f", H_SUGGEST, W_, 0, "50 39", "d-i.", 0, -1, true},
        {"SW-2g", H_SUGGEST, W_, 0, "50 40", "d-", 0, -1, false},
        {"SW-2h", H_SUGGEST, W_, 0, "74 40", "d-", 0, -1, false},
        {"SW-3a", H_SUGGEST, W_, 0, "75", "P.", 0, -1, false},
        {"SW-3b", H_SUGGEST, W_, 0, "99", "P.", 0, -1, false},
        {"SW-4", H_SUGGEST, 1, 20, 0, "0", "h.", 5, -1, false},
        // [DR-1.0.1 #326] -20 is the middle band: its roll 50 asks "MAY BE MERCIFUL".
        {"SW-4b", H_SUGGEST, 1, 20, 0, "50 75", "j-", 0, -1, false},
    };
    ROWS(rows);
}

// SW-5 to SW-10: the middle table, its chain 2 -> 1, the strong band's second draw, and a roll of
// 50 from refusal that the handler never raises.
UTEST(parley, SW_5_10)
{
    static const Row rows[] = {
        {"SW-5a", H_SUGGEST, M_, 0, "19", "h.", 5, -1, false},
        {"SW-5b", H_SUGGEST, M_, 0, "20", "c+", 9, -1, false},
        {"SW-5c", H_SUGGEST, M_, 0, "20 79", "c-h.", 5, -1, false},
        {"SW-5d", H_SUGGEST, M_, 0, "39 80", "c-", 0, -1, false},
        {"SW-6a", H_SUGGEST, M_, 0, "40 29", "j+", 9, -1, false},
        {"SW-6b", H_SUGGEST, M_, 0, "40 30", "j+", 8, -1, false},
        {"SW-6c", H_SUGGEST, M_, 0, "40 39", "j-h.", 5, -1, false},
        {"SW-6d", H_SUGGEST, M_, 0, "40 75", "j-", 0, -1, false},
        {"SW-6e", H_SUGGEST, M_, 0, "59 74", "j-c+", 9, -1, false},
        {"SW-7a", H_SUGGEST, M_, 0, "40 40 80", "j-c-", 0, -1, false},
        {"SW-7b", H_SUGGEST, M_, 0, "40 40 79", "j-c-h.", 5, -1, false},
        {"SW-8a", H_SUGGEST, M_, 0, "60", "L.", 0, -1, false},
        {"SW-8b", H_SUGGEST, M_, 0, "99", "L.", 0, -1, false},
        {"SW-9a", H_SUGGEST, 20, 1, 0, "0", "h.", 5, -1, false},
        {"SW-9b", H_SUGGEST, S_, 0, "* 9", "L.", 0, -1, false},
        {"SW-9c", H_SUGGEST, S_, 0, "* 10", "h.", 5, -1, false},
        {"SW-10", H_SUGGEST, W_, 50, "0 30", "d-i.", 0, -1, true},
    };
    ROWS(rows);
}

// ------------------------------------------------------------------------------ ASK, BEG

// AQ-1: a ratio of 0 or more gives 9 without a word (kept). AQ-2: -1, the draws (refusal 30
// neither read nor raised). BM-1: 8, no ratio needed.
UTEST(parley, AQ_BM)
{
    static const Row rows[] = {
        {"AQ-1a", H_ASK, 5, 5, 0, "", "", 9, -1, false},
        {"AQ-1b", H_ASK, -5, 0, 0, "", "", 9, -1, false},
        {"AQ-2a", H_ASK, 10, 11, 30, "9", "", 8, -1, false},
        {"AQ-2b", H_ASK, 10, 11, 30, "10", "", 9, -1, false},
        {"AQ-2c", H_ASK, 10, 11, 30, "59", "", 9, -1, false},
        {"AQ-2d", H_ASK, 10, 11, 30, "60", "k+", 8, -1, false},
        {"AQ-2e", H_ASK, 10, 11, 30, "60 24", "k-", 9, -1, false},
        {"AQ-2f", H_ASK, 10, 11, 30, "60 25", "k-", 0, -1, false},
        {"BM-1a", H_BEG, 0, 0, 30, "", "", 8, -1, false},
        {"BM-1b", H_BEG, 0, 5, 30, "", "", 8, -1, false},
    };
    ROWS(rows);
}

// ------------------------------------------------------------------------------ PZ: GD-1.0.1 PD-16

// PZ-1 to PZ-5: GD-1.0.1 PD-16 (AC-30) through each handler, each side's sum at 0.
UTEST(parley, PZ_divisor_zero)
{
    static const Row rows[] = {
        {"PZ-1a", H_DEMAND, 7, 0, 0, "0", "", 6, -1, false},
        {"PZ-1b", H_DEMAND, 0, 7, 0, "", "L.", 0, 10, false},
        {"PZ-2a", H_OFFER, 7, 0, 0, "0", "", 7, -1, false},
        {"PZ-2b", H_OFFER, 0, 7, 0, "", "L.", 0, 10, false},
        {"PZ-3a", H_SUGGEST, 7, 0, 0, "* 10", "h.", 5, -1, false},
        {"PZ-3b", H_SUGGEST, 0, 7, 0, "0", "h.", 5, -1, false},
        {"PZ-4a", H_ASK, 7, 0, 0, "", "", 9, -1, false},
        {"PZ-4b", H_ASK, 0, 7, 0, "0", "", 8, -1, false},
        {"PZ-5", H_DEMAND, 0, 0, 0, "0", "", 6, -1, false},
    };
    ROWS(rows);
}

#else

// ------------------------------------------------------------------------ exit paths (CTest)

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static OtcState px;

// The ratio's quotient overflow (TA-1.0.1.10 AD-12; CP_321 C-4, D-3): a product of -32768 by a
// divisor of -1.
static void px_run(const char *id, int16_t crew, int16_t enemy)
{
    if (!start()) {
        exit(98);
    }
    memset(&px, 0x5A, sizeof px);
    px.crew_levels = crew;
    px.enemy_levels = enemy;
    marker(id);
    (void)combat_strength_ratio(&px);
    returned();
}

// PX-1: ours 8192 (8192 x 100 is 8000h in 16 bits) by the enemy's -1.
UTEST(parley_exit, PX_1_ratio_8192_by_minus_1)
{
    (void)utest_result;
    px_run("PX-1", 8192, -1);
}

// PX-2: the enemy's 24576 by ours -1.
UTEST(parley_exit, PX_2_ratio_minus_1_by_24576)
{
    (void)utest_result;
    px_run("PX-2", -1, 24576);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_parley: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
