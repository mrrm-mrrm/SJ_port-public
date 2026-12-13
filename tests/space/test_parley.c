// [DR-1.0.1 #243] [DR-1.0.1 #244] space.parley (TA-1.0.1.8 §4.1, §4.2, §4.7, §8, §10 T-5.1, AD-7,
// AD-10, AD-14, AD-17, AD-18; GD-1.0.1 RL-1, RL-4, RL-8, RL-19, PD-13, PD-25, PD-36, PD-53, AC-32,
// Q-15, §13 "Encounters, the parley in space and the loot"; coding plan CP_243 §4): game/space's
// HAIL and the opening of the parley, parley_run, parley_say, parley_choices_show and parley_reply
// (SJ_decomp src/sf3/OVL24.c and SF3's disassembly, linear 67F50-698A6; docs/game/sf3-outcomes.md
// "The parley", "Quirks"; CP_243 F-1 to F-9's readings, SF3.bin's strings and btn.py's SFNEG.BTN
// written in as literals).
//
// The harness (test_crewmenu.c's and test_ai.c's): every module the four touch at its program
// image, in virtual time on a fixed clock; the identity font (height 6, advance 4: a say line holds
// 28 characters) for every font; GUI colours 11h/22h/33h; a 320 x 200 target with update records
// and an erase buffer, filled with a pattern ([maintenance #389] no hook); the subscriber logging
// "line: <text>" with its colour and "box: <text>"; seed_for and roll_at over the test's own
// Borland generator. Every row checks the stream after exactly its draws, and expected pictures are
// drawn on ref with C3's drawers from CP_243's literals and compared by region. Nothing expected is
// computed by src/.
//
// Plain start (PS-1-PS-3, PS-5, PC, PR, RU-1): no installation; a crafted SFNEG chain (ids 14h-17h
// at (B9h, 2Ch + 0Eh i) 15 x 10, text-style, "^A"-"^D", EXIT 18h at (E7h, 64h) 30 x 10 "E^XIT",
// distinct preset state and flags per button); the actions pre-filled 77h; the PARLEY state
// pre-set {EEh, 7777h, 66h, 55h}; OPCREW.CRW written into SCRATCH/<leaf>/current (count 1, record
// 0's creature_bits per row). The fight base: enemy_dist 1000, combat 1, picture 3, tactic 5,
// hostility 0, morale 0, not fired, flags 0, travel_song 9 (so that any song store shows), stage 0.
//
// Sandbox start (PS-4, RU-2-RU-12, TRC-1; skipped without SJPORT_GAME_DIR): lib_init(3) on the
// installation, sysmenu_load's panel with its next NULL, g_save_buffer and save_op_buffer static
// blocks of EEh, the nine enemy images mem_alloc blocks, the sandbox's current-game files and an
// OPCREW.CRW of bits 0 in SCRATCH/<leaf>/current, the fight base. The panel opens at the
// observer's first sight of parley_buttons with the chain's reset bounds (B9h, 2Ch); inputs are
// timed acts at 100-ms steps after it; briefings and the MORE box are answered by an Enter at every
// step while pressing is on (test_nav.c's way); the finale's game_over ([DR-1.0.1 #345] the real
// one, its request to SJ) is caught in-process by run_landed (test_ai.c's way), and its "SAVE
// FAILED." box by ESC from the observer.
// RU-2 also checks SFNEG's records and button pixels at the open (#290: BC-1, BC-2).
//
// Built a second time with SPACE_PARLEY_EXITS as test_space_parley_exits, whose parley_exit cases
// end the process (CTest runs each through tests/app/expect_exit.cmake): each writes "<ID> ok" to
// stderr before its fatal call, and "returned" and exit 99 after it; a sandbox case without
// SJPORT_GAME_DIR prints "SKIPPED: SJPORT_GAME_DIR is not set" and exits 0. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr. TRC_1 exists only
// under SJPORT_TRACE and writes its session into SCRATCH/trc1.
//
// [DR-1.0.1 #244] T-5.2 (TA-1.0.1.8 §4.7, §8, §10 T-5.2, AD-10, AD-17; GD-1.0.1 RL-1, RL-8,
// PD-36, AC-31, Q-15; coding plan CP_244 §4): the talk and the trade, parley_talk_open,
// parley_talk_reply, parley_trade_offer and parley_trade_reply (SJ_decomp src/sf3/OVL24.c,
// OVL33.c and SF3's disassembly, linear 68630-6883F and 74416-74798; CP_244 F-1 to F-9's readings
// and SF3.bin's strings written in as literals). rum_install writes SCRATCH/<leaf>/game/ART's
// TEXT1.RUM and TEXT2.RUM (80 records XORed with TEXT.md's key: "TRUE r" / "FALSE r", or one text
// of 240 or 241 characters) and makes that folder the installation (test_records.c's way); the
// plain talk rows (TO, TR, TD) use its short texts. PR-7-PR-10, RU-4, RU-5, RU-7 and RU-8 run the
// real talk and trade past their callers; only the two tribute stubs keep the stubs' result.
// RU-8 reads the sandbox's own ART/TEXT1.RUM record 0 at run time (rum_decode; nothing of it is
// committed); TR-7 answers the MORE boxes as PS-4 does; TRC-2 (SJPORT_TRACE) writes SCRATCH/trc2;
// X-13 is the exits build's AD-17 (c) case.
//
// [DR-1.0.1 #245] T-5.3 (TA-1.0.1.8 §4.4, §4.7, §8, §10 T-5.3, AD-10, AD-17, AD-21, AD-24;
// GD-1.0.1 RL-1, RL-8, PD-45, PD-81, AC-32, Q-15, §13; coding plan CP_245 §4): the tribute,
// cargo_transfer, tribute_pay_haggle and tribute_take_haggle (SJ_decomp src/sf3/OVL33.c and SF3's
// disassembly, linear 74230-75199; CP_245 F-1 to F-10's readings and SF3.bin's strings written in
// as literals). Cargo files are the test's own: crg_put encodes 93-byte records (CRG.md) whose
// fields but the amount and the price come from the name, crg_is compares a file with records
// byte for byte, crg_empty with the 2 bytes 00 00. The haggles' plain rows (PH, PM, TH, TF) run on
// the plain start with captain gold 100000 and enemy_gold 500; the AGREED rows (PA, TG, EH-1-EH-5)
// on the plain start with time_seen as its observer and pressing on, so that each box is answered
// by Enter (TR-7's way). The stubs' result is gone with the stubs: PR-2-PR-5, RU-4 and the new
// RU-13 run the real haggles past parley_reply; EH-6 saves the sandbox's game after its hold went
// empty; TRC-3 (SJPORT_TRACE) writes SCRATCH/trc3.
//
// [DR-1.0.1 #279] T-5.2 of C9 (TA-1.0.1.9 §4.8, §10 T-5.2; coding plan CP_279 §4): LETS TRADE runs
// the real trade_screen past parley_trade_reply: TD-2 enables the crafted EXIT (SFNEG.BTN's is
// enabled) and pushes X before the call; RU-4's YES row and TRC-2 leave the trade's menu by X and
// close the panel by a second X.
//
// [DR-1.0.1 #375] PY-1-PY-3 (TA-1.0.1.12 §4.10, §10 T-3.3; GD-1.0.1 RL-14; coding plan CP_375
// §4): the call hook's record, set by engine_start and cleared by reply and haggle, holds every
// call Mel reports. parley_reply's song change stops the music: each PR row from song 9 gives
// "stop", HOW RUDE, NO RESPONSE and I DO NOT WISH TO TALK give none; PY_2_same_song runs each of
// the eleven sites with its own song already playing (no call). tribute_take_haggle's agreement
// stops it from song 9 (TG-1, TG-2), not from song 1 (TG-3).
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook function goes, with its action pointer, the action's
// record and the check that reads it; the log stays with its other writers. The paragraphs above
// that name the hook or a stub describe the file before #389.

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
#include "persist/persist.h"
#include "persist/persist_test.h"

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

enum { W = 320, H = 200, SEED = 0x2468ACE1, LIGHT = 0x11, FACE = 0x22, DARK = 0x33, REC = 0x20C };

// CP_243 F-1-F-4's places: the say box and its text; the choices' box, column and rows; the
// crafted chain; the panel; the view and the op area; the save buffers.
enum {
    SAY_X1 = 0xB9,
    SAY_Y1 = 0x72,
    SAY_X2 = 0x133,
    SAY_Y2 = 0x86,
    SAY_X = 0xBA,
    SAY_Y = 0x73,
    CH_X1 = 0xB7,
    CH_Y1 = 0x29,
    CH_X2 = 0x137,
    CH_Y2 = 0x61,
    CH_X = 0xD3,
    CH_Y = 0x2F,
    CH_DY = 0x0E,
    BTN_X = 0xB9,
    BTN_Y = 0x2C,
    EXIT_X = 0xE7,
    EXIT_Y = 0x64,
    PANEL_X1 = 0xB5,
    PANEL_Y1 = 0x20,
    PANEL_X2 = 0x138,
    PANEL_Y2 = 0x8A,
    VIEW_X1 = 8,
    VIEW_Y1 = 7,
    VIEW_W = 160,
    VIEW_H = 136,
    OP_X1 = 0xAB,
    OP_Y1 = 4,
    OP_W = 149,
    OP_H = 143,
    SAVE_SF = 24000,
    SAVE_OP = 22000
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

#ifndef SPACE_PARLEY_EXITS
// The choices' texts (SF3.bin 30E1-3237).
static const char *const T_OPENING[4] = {"LETS TALK.", "GO AWAY.", "SURRENDER NOW.", "LETS TRADE."};
static const char *const T_FIRED[3] = {"I SURRENDER.", "SURRENDER NOW.", "LETS BOTH WITHDRAW."};
static const char *const T_PAY[4] = {"AGREED.", "I'LL GIVE LESS.", "I'LL GIVE LITTLE.",
                                     "I'LL GIVE NOTHING."};
static const char *const T_TAKE[4] = {"AGREED.", "I WANT MORE.", "I WANT ALOT MORE.",
                                      "I WANT IT ALL!"};
static const char *const T_TALK0[4] = {"TELL ME MORE.", "I BELEIVE YOU.", "I DON'T BELEIVE.",
                                       "THANKS, GOODBYE."};
static const char *const T_TALK2[4] = {"HELLO.", "NICE SHIP.", "HOWS THE KIDS?.",
                                       "THANKS, GOODBYE."};
static const char *const T_TALK3[4] = {"TELL ME MORE.", "OK, I BELEIVE YOU.",
                                       "I STILL DON'T BELIEVE.", "THANKS, GOODBYE."};
static const char *const T_TALK4[2] = {"TELL ME MORE.", "GOODBYE."};
static const char *const T_TRADE[2] = {"YES, LETS TRADE", "NO THANKS, GOODBYE."};
#endif

// ------------------------------------------------------------------------------ the log

enum { LOG_MAX = 64, LOG_NAME = 200, NO_COLOR = -1 };

static char log_names[LOG_MAX][LOG_NAME];
static int log_colors[LOG_MAX];
static size_t log_n;

static void log_add(const char *text, int color)
{
    if (log_n < LOG_MAX) {
        snprintf(log_names[log_n], LOG_NAME, "%s", text);
        log_colors[log_n] = color;
    }
    log_n++;
}

// The finale's box seen (its event comes at its close).
static bool box_failed_seen;

// The subscriber: each printed line with its colour, each box's text.
static void on_event(const DomainEvent *ev, void *ctx)
{
    (void)ctx;
    char line[LOG_NAME];
    if (ev->kind == EV_TEXT_LINE && ev->text != NULL) {
        snprintf(line, sizeof line, "line: %s", ev->text);
        log_add(line, g_gfx_color & 0xFF);
    } else if (ev->kind == EV_MESSAGE_BOX && ev->text != NULL) {
        snprintf(line, sizeof line, "box: %s", ev->text);
        log_add(line, NO_COLOR);
        if (strcmp(ev->text, "SAVE FAILED.") == 0) {
            box_failed_seen = true;
        }
    }
}

// ------------------------------------------------------------------------------ the fixtures

static FONT *f_four, *f_one;
static DRAWBUF *tgt;
#ifndef SPACE_PARLEY_EXITS
static DRAWBUF *ref;
#endif
static uint8_t save_sf[SAVE_SF];
static uint8_t save_op[SAVE_OP];

// The identity font (gui.controls): a glyph's rows are its character's code, the space blank.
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
        for (int r = 0; r < height && i > 0; r++) {
            b[98 + (size_t)i * height + (size_t)r] =
                (uint8_t)(r < height / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// Every font the identity font of advance 4, or of advance 1 (PS-5, X-8).
static void fonts_set(bool narrow)
{
    if (f_four == NULL) {
        f_four = font_make(6, 4);
        f_one = font_make(6, 1);
    }
    FONT *f = narrow ? f_one : f_four;
    g_font = f;
    g_font_tiny = f;
    g_font_normal = f;
    g_font_large = f;
}

// The pattern.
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

#ifndef SPACE_PARLEY_EXITS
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

// The modules the four touch at their program image, virtual time at 0 on the fixed clock with
// observer, the log empty, no places. [DR-1.0.1 #245] The stubs' result is gone. [maintenance #389]
static bool engine_start(void (*observer)(uint64_t now, void *ctx))
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, observer, NULL);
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
    memset(log_names, 0, sizeof log_names);
    log_n = 0;
    box_failed_seen = false;
    rec_start(); // [DR-1.0.1 #375]
    return true;
}

// The target current with its erase stack, the identity font, the colours, the seed.
static bool screen_ready(void)
{
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 0x39, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
#ifndef SPACE_PARLEY_EXITS
    ref = drawbuf_create(W, H, 0, 0x39, 0, 0, &pos, &margin);
    if (ref == NULL) {
        return false;
    }
#endif
    drawbuf_select(tgt);
    fill_spat(tgt);
    fonts_set(false);
    g_gui_color_light = LIGHT;
    g_gui_color_face = FACE;
    g_gui_color_dark = DARK;
    g_rand.seed = SEED;
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static char cur[PATH_LEN], sav[PATH_LEN];

static bool put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    return host_save_file(path, data, n);
}

// SCRATCH/<leaf>/current (and save) fresh as the current game.
static bool place(const char *leaf)
{
    char root[PATH_LEN];
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(cur, sizeof cur, "%s/current", root);
    snprintf(sav, sizeof sav, "%s/save", root);
    if (!host_remove_tree(root) || !host_make_dirs(cur) || !host_make_dirs(sav)) {
        return false;
    }
    FilesPlaces p = {.save_folder = sav, .current_folder = cur};
    files_set_places(&p);
    return true;
}

// OPCREW.CRW: count 1, record 0 of bytes 11h with creature_bits (+4) bits, its first len bytes.
static bool crw_put(uint16_t bits, size_t len)
{
    static uint8_t b[2 + REC];
    memset(b, 0x11, sizeof b);
    b[0] = 1;
    b[1] = 0;
    b[2 + 4] = (uint8_t)(bits & 0xFF);
    b[2 + 5] = (uint8_t)(bits >> 8);
    return put(cur, "OPCREW.CRW", b, len);
}

// The crafted SFNEG chain's presets: each button's state and flags (text-style, some hidden).
static const uint16_t pre_state[5] = {0x0104, 0x0205, 0x0404, 0x0805, 0x2004};
static const uint16_t pre_flags[5] = {0x0182, 0x0202, 0x0482, 0x0802, 0x4002};

// The first n of the crafted chain's five buttons (the header's).
static GADGET *chain_make(int n)
{
    static const char *const labels[4] = {"^A", "^B", "^C", "^D"};
    GADGET *first = NULL;
    GADGET *last = NULL;
    for (int i = 0; i < n; i++) {
        GADGET *g;
        if (i < 4) {
            g = gui_button_create((int16_t)(0x14 + i), 100, BTN_X, (int16_t)(BTN_Y + CH_DY * i),
                                  0x0F, 0x0A, (int16_t)('A' + i), labels[i]);
        } else {
            g = gui_button_create(0x18, 100, EXIT_X, EXIT_Y, 0x1E, 0x0A, 'X', "E^XIT");
        }
        g->state = pre_state[i];
        g->flags = pre_flags[i];
        if (first == NULL) {
            first = g;
        } else {
            last->next = g;
        }
        last = g;
    }
    return first;
}

// The fight base (the header's).
static void fight_base(void)
{
    WorldDgroup *d = &g_world.dgroup;
    SF3_GAME *g = &g_world.game;
    d->enemy_dist = 1000;
    d->combat_state = 1;
    g->enemy.picture = 3;
    g->enemy_tactic = 5;
    g->hostility = 0;
    g->enemy_morale = 0;
    g->enemy_fired = 0;
    g->flags = 0;
    d->travel_song = 9;
    d->story_stage = 0;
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

// dir/rel's bytes (host's block, NULL when absent), *n their count.
static uint8_t *load(const char *dir, const char *rel, size_t *n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", dir, rel);
    *n = 0;
    return host_load_file(path, n);
}

// [DR-1.0.1 #244] The rumour files (CP_244 F-7, §4's harness): 80 records of 256 bytes each, XORed
// with the key from each record's start (TEXT.md).
static const uint8_t rum_key[8] = {0xA1, 0x09, 0x1A, 0xFB, 0x6B, 0x55, 0x1C, 0x9A};

enum { RUM_RECORDS = 80, RUM_SIZE = 256, RUM_TEXT_MAX = 256 };

// TEXT1 record r "TRUE r" and TEXT2 "FALSE r", or every record one text of 240 or 241 characters.
typedef enum { RUM_SHORT, RUM_240, RUM_241 } RumKind;

// A text of n letters with a space at every eighth place from the fourth, never last (n 240, 241).
static void rum_long(char *out, int n)
{
    for (int i = 0; i < n; i++) {
        out[i] = i % 8 == 3 ? ' ' : (char)('A' + (i / 8) % 26);
    }
    out[n] = '\0';
}

// SCRATCH/<leaf>/game/ART's TEXT1.RUM and TEXT2.RUM of kind, space-padded, and that folder the
// installation (test_records.c's way); after place, which clears SCRATCH/<leaf>.
static bool rum_install(const char *leaf, RumKind kind)
{
    char game[PATH_LEN];
    char art[PATH_LEN];
    snprintf(game, sizeof game, "%s/%s/game", SCRATCH, leaf);
    snprintf(art, sizeof art, "%s/ART", game);
    if (!host_make_dirs(art)) {
        return false;
    }
    static uint8_t file[RUM_RECORDS * RUM_SIZE];
    for (int f = 1; f <= 2; f++) {
        for (int r = 0; r < RUM_RECORDS; r++) {
            uint8_t *rec = file + (size_t)r * RUM_SIZE;
            char text[RUM_TEXT_MAX + 1];
            if (kind == RUM_SHORT) {
                snprintf(text, sizeof text, "%s %d", f == 1 ? "TRUE" : "FALSE", r);
            } else {
                rum_long(text, kind == RUM_240 ? 240 : 241);
            }
            memset(rec, ' ', RUM_SIZE);
            memcpy(rec, text, strlen(text));
            for (int j = 0; j < RUM_SIZE; j++) {
                rec[j] = (uint8_t)(rec[j] ^ rum_key[j % 8]);
            }
        }
        if (!put(art, f == 1 ? "TEXT1.RUM" : "TEXT2.RUM", file, sizeof file)) {
            return false;
        }
    }
    return content_set_installation(game);
}

// The sandbox (the header's).
static bool sandbox_setup(void (*observer)(uint64_t now, void *ctx), const char *leaf)
{
    if (!engine_start(observer) || !content_set_installation(game_dir())) {
        return false;
    }
    lib_init(3);
    shutdown_init();
    if (!screen_ready() || !place(leaf)) {
        return false;
    }
    sysmenu_load();
    if (g_panel_last_button == NULL) {
        return false;
    }
    g_panel_last_button->next = NULL;
    g_drawbuf_erase_enabled = 0;
    memset(save_sf, 0xEE, sizeof save_sf);
    memset(save_op, 0xEE, sizeof save_op);
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = save_op;
    for (int i = 0; i < 9; i++) {
        g_sf3.enemy_ship_images[i] = block();
    }
    static const char *const names[12] = {
        "DEFAULT.CRW", "DEFAULT.PTY", "DEFAULT.PIM", "DEFAULT.CRG", "CREW.PIM",   "PORT10.ROL",
        "PORT20.ROL",  "PORT21.ROL",  "PORT30.ROL",  "PORT60.ROL",  "PORT70.ROL", "CAPLOG.LOG"};
    for (int i = 0; i < 12; i++) {
        size_t n = 0;
        uint8_t *b = load(game_dir(), names[i], &n);
        bool ok = b != NULL && put(cur, names[i], b, n);
        host_free(b);
        if (!ok) {
            return false;
        }
    }
    if (!crw_put(0, 2 + REC)) {
        return false;
    }
    fight_base();
    g_rand.seed = SEED;
    return true;
}

// ------------------------------------------------------------------------------ the observer

#define MS 1000000ULL
#define STEP(k) ((uint64_t)(k) * 100ULL * MS)

// Set-1 make codes of the keys the cases press.
enum {
    K_ESC = 0x01,
    K_ENTER = 0x1C,
    K_A = 0x1E,
    K_B = 0x30,
    K_C = 0x2E,
    K_D = 0x20,
    K_X = 0x2D,
    K_Z = 0x2C,
    K_Y = 0x15
};

typedef enum { A_PUSH, A_CALL } ActKind;

typedef struct Act {
    uint64_t at;
    void (*fn)(void);
    ActKind kind;
    HostInput in;
    bool done;
} Act;

static Act acts[64];
static int acts_n;
static bool opened, chain_seen, pressing, esc_armed;
static uint64_t open_at, next_press;
static int esc_seen_n;

// What the open saw.
typedef struct OpenSnap {
    bool taken;
    uint8_t pic[W * H];
    int16_t n_erase;
    uint8_t suspended;
    bool images_null;
    int chain_len;
    int16_t ids[8];
    // [DR-1.0.1 #290] Each button's record and placement at the open.
    int16_t color[8], hot[8], font[8], hotkey[8], x[8], y[8];
} OpenSnap;

static OpenSnap at_open;

static bool panel_open(void)
{
    return g_sf3.parley_buttons != NULL && g_gui_bounds_x1 == BTN_X && g_gui_bounds_y1 == BTN_Y;
}

static void open_note(void)
{
    at_open.taken = true;
    memcpy(at_open.pic, tgt->bits, sizeof at_open.pic);
    at_open.n_erase = tgt->n_erase;
    at_open.suspended = g_timer_suspended;
    at_open.images_null = true;
    for (int i = 0; i < 9; i++) {
        at_open.images_null = at_open.images_null && g_sf3.enemy_ship_images[i] == NULL;
    }
    at_open.chain_len = 0;
    for (GADGET *g = g_sf3.parley_buttons; g != NULL; g = g->next) {
        if (at_open.chain_len < (int)COUNT(at_open.ids)) {
            int k = at_open.chain_len;
            at_open.ids[k] = g->id;
            // [DR-1.0.1 #290] The record's colours, font and hotkey, and the placement.
            const GUI_BUTTON *rec = g->data;
            at_open.color[k] = rec != NULL ? rec->color : -1;
            at_open.hot[k] = rec != NULL ? rec->hot_color : -1;
            at_open.font[k] = rec != NULL ? rec->font : -1;
            at_open.hotkey[k] = rec != NULL ? rec->hotkey : -1;
            at_open.x[k] = g->x;
            at_open.y[k] = g->y;
        }
        at_open.chain_len++;
    }
}

static void key_push(uint8_t scan)
{
    HostInput make = {HOST_KEY, scan, false, true, 0, 0, 0, 0};
    HostInput brk = {HOST_KEY, scan, false, false, 0, 0, 0, 0};
    (void)host_push_input(&make);
    (void)host_push_input(&brk);
}

static void time_seen(uint64_t now, void *ctx)
{
    (void)ctx;
    chain_seen = chain_seen || g_sf3.parley_buttons != NULL;
    if (pressing && now >= next_press) {
        key_push(K_ENTER);
        next_press = now + STEP(1);
    }
    if (esc_armed && !box_failed_seen && esc_seen_n++ % 20 == 0) {
        key_push(K_ESC);
    }
    if (!opened && panel_open()) {
        opened = true;
        open_at = now;
        open_note();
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
        } else {
            a->fn();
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

static void acts_clear(void)
{
    acts_n = 0;
    opened = false;
    chain_seen = false;
    pressing = false;
    esc_armed = false;
    esc_seen_n = 0;
    next_press = 0;
    memset(&at_open, 0, sizeof at_open);
}

#ifndef SPACE_PARLEY_EXITS

// fn in a landing (test_service.c's run_landed): true when it ended there with *code.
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

// ------------------------------------------------------------------------------ the generator

// Borland's generator, the test's own.
static uint32_t lcg(uint32_t s) { return s * 0x015A4E35u + 1u; }

// A roll a seed must give: draw i by k within lo to hi.
typedef struct Roll {
    int i;
    int32_t k, lo, hi;
} Roll;

// The first seed from 1 whose draws give every roll (want in rising i); 0 when none below the
// bound.
static uint32_t seed_for(const Roll *want, size_t n)
{
    for (uint32_t s = 1; s < 100000000u; s++) {
        uint32_t x = s;
        int at = 0;
        bool ok = true;
        for (size_t j = 0; ok && j < n; j++) {
            while (at < want[j].i) {
                x = lcg(x);
                at++;
            }
            int32_t r = (int32_t)((x >> 16) & 0x7FFF) * want[j].k / 0x8000;
            ok = r >= want[j].lo && r <= want[j].hi;
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

#define SEED_OF(w) seed_for((w), COUNT(w))

// The seed after n draws; the i-th draw's (1-based) roll of k.
static uint32_t seed_after(uint32_t s, int n)
{
    for (int i = 0; i < n; i++) {
        s = lcg(s);
    }
    return s;
}

static int32_t roll_at(uint32_t seed, int i, int32_t k)
{
    return (int32_t)((seed_after(seed, i) >> 16) & 0x7FFF) * k / 0x8000;
}

// ------------------------------------------------------------------------------ the checks

static World want_w;

static void want_now(void) { memcpy(&want_w, &g_world, sizeof want_w); }

// The World as want_w has it, byte for byte (the first difference on stderr).
static bool world_is(const char *row)
{
    const uint8_t *a = (const uint8_t *)&want_w;
    const uint8_t *b = (const uint8_t *)&g_world;
    for (size_t i = 0; i < sizeof want_w; i++) {
        if (a[i] != b[i]) {
            fprintf(stderr, "%s: the World differs at byte %zu (want %02X, got %02X)\n", row, i,
                    a[i], b[i]);
            return false;
        }
    }
    return true;
}

// The log exactly want's n entries in order (a "line:" entry in colour 07h); on stderr if not.
static bool log_is(const char *row, const char *const *want, size_t n)
{
    bool ok = log_n == n;
    for (size_t i = 0; ok && i < n; i++) {
        ok = strcmp(log_names[i], want[i]) == 0 &&
             (strncmp(want[i], "line: ", 6) != 0 || log_colors[i] == 0x07);
    }
    if (!ok) {
        fprintf(stderr, "%s: log (%zu):\n", row, log_n);
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            fprintf(stderr, "  %s [%d]\n", log_names[i], log_colors[i]);
        }
    }
    return ok;
}

#define LOG_IS(row, want) log_is((row), (want), COUNT(want))

static bool stream_is(const char *row, uint32_t seed, int draws)
{
    if (seed_after(seed, draws) != g_rand.seed) {
        fprintf(stderr, "%s: the stream is not %d draws on\n", row, draws);
        return false;
    }
    return true;
}

// The rectangle of got equal to ref's, the first difference on stderr.
static bool region_equal(const char *what, const uint8_t *got, int x1, int y1, int x2, int y2)
{
    for (int y = y1; y <= y2; y++) {
        for (int x = x1; x <= x2; x++) {
            if (got[y * W + x] != ref->bits[y * W + x]) {
                fprintf(stderr, "%s: (%d, %d) is %02Xh, want %02Xh\n", what, x, y, got[y * W + x],
                        ref->bits[y * W + x]);
                return false;
            }
        }
    }
    return true;
}

// ref filled with the pattern and current, saving off; tgt current again, saving back.
static uint16_t saving_kept;

static void ref_on(void)
{
    saving_kept = g_drawbuf_erase_enabled;
    g_drawbuf_erase_enabled = 0;
    fill_spat(ref);
    drawbuf_select(ref);
}

static void ref_off(void)
{
    drawbuf_select(tgt);
    g_drawbuf_erase_enabled = saving_kept;
}

// The say box on ref: filled in 27h, lines in 10h at (BAh, 73h + 7i).
static void ref_say_draw(const char *const *lines, int n)
{
    RECT r = {SAY_X1, SAY_Y1, SAY_X2, SAY_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    gfx_set_color(0x10);
    for (int i = 0; i < n; i++) {
        text_move_to(SAY_X, (int16_t)(SAY_Y + 7 * i));
        text_draw(lines[i]);
    }
}

static bool say_is(const char *row, const uint8_t *got, const char *const *lines, int n)
{
    ref_on();
    if (lines != NULL) {
        ref_say_draw(lines, n);
    }
    ref_off();
    return region_equal(row, got, SAY_X1, SAY_Y1, SAY_X2, SAY_Y2);
}

// The say box with one line, or untouched (NULL).
static bool said(const char *row, const char *text)
{
    const char *one[1] = {text};
    return say_is(row, tgt->bits, text != NULL ? one : NULL, 1);
}

// The choices on ref: (B7h, 29h)-(137h, 61h) in 27h, texts in 20h at (D3h, 2Fh + 0Eh i), the
// crafted chain's first enabled buttons enabled and drawn.
static void ref_choices_draw(const char *const *texts, int n, int enabled)
{
    RECT r = {CH_X1, CH_Y1, CH_X2, CH_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    for (int i = 0; i < n; i++) {
        text_draw_shadowed(CH_X, (int16_t)(CH_Y + CH_DY * i), 0x20, texts[i]);
    }
    GADGET *c = chain_make(5);
    GADGET *g = c;
    for (int i = 0; i < enabled; i++) {
        g->state |= 1;
        g->flags = (uint16_t)((g->flags & ~0x80u) | 1u);
        gui_button_draw(g);
        g = g->next;
    }
    gui_controls_free(c);
}

static bool choices_in(const char *row, const uint8_t *got, const char *const *texts, int n,
                       int enabled)
{
    ref_on();
    ref_choices_draw(texts, n, enabled);
    ref_off();
    return region_equal(row, got, CH_X1, CH_Y1, CH_X2, CH_Y2);
}

// The choices' area untouched (the pattern).
static bool choices_untouched(const char *row, const uint8_t *got)
{
    ref_on();
    ref_off();
    return region_equal(row, got, CH_X1, CH_Y1, CH_X2, CH_Y2);
}

// The choices' column only (texts and fill right of the buttons and their edges, CBh-137h): the
// menu shown whatever the buttons' looks.
static bool column_in(const char *row, const uint8_t *got, const char *const *texts, int n)
{
    ref_on();
    ref_choices_draw(texts, n, 0);
    ref_off();
    return region_equal(row, got, 0xCB, CH_Y1, CH_X2, CH_Y2);
}

// ------------------------------------------------------------------------------ the plain start

static GADGET *chain;
static char actions[30];
static PARLEY st;

static void st_preset(void)
{
    st.mode = 0xEE;
    st.choice = 0x7777;
    st.gold_pct = 0x66;
    st.cargo_pct = 0x55;
}

// The plain start (the header's), OPCREW.CRW of bits and len bytes.
static bool plain_start(const char *leaf, uint16_t bits, size_t len)
{
    if (!engine_start(NULL) || !screen_ready() || !place(leaf) || !crw_put(bits, len)) {
        return false;
    }
    fight_base();
    chain = chain_make(5);
    memset(actions, 0x77, sizeof actions);
    st_preset();
    return true;
}

#define PLAIN(leaf) ASSERT_TRUE(plain_start((leaf), 0, 2 + REC))

// The live blocks at a row's start.
static size_t live0;

static int16_t reply(int16_t action, uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    g_rec_n = 0; // [DR-1.0.1 #375]
    live0 = mem_test_live();
    return parley_reply(action, chain, actions, &st);
}

static bool st_is(const char *row, uint8_t mode, int16_t choice, int8_t gold, int8_t cargo)
{
    bool ok =
        st.mode == mode && st.choice == choice && st.gold_pct == gold && st.cargo_pct == cargo;
    if (!ok) {
        fprintf(stderr, "%s: PARLEY {%u, %d, %d, %d}, want {%u, %d, %d, %d}\n", row, st.mode,
                st.choice, st.gold_pct, st.cargo_pct, mode, choice, gold, cargo);
    }
    return ok;
}

static bool st_untouched(const char *row) { return st_is(row, 0xEE, 0x7777, 0x66, 0x55); }

static bool actions_77(int from)
{
    for (int i = from; i < 30; i++) {
        if ((uint8_t)actions[i] != 0x77) {
            return false;
        }
    }
    return true;
}

// ================================================================================ parley_say

static void say(const char *text)
{
    static char buf[512];
    snprintf(buf, sizeof buf, "%s", text);
    live0 = mem_test_live();
    uint32_t seed = g_rand.seed;
    parley_say(buf);
    if (g_rand.seed != seed) {
        fprintf(stderr, "parley_say drew\n");
        exit(97);
    }
}

// PS-1 (CP_243 F-1): one short text: the box filled in 27h and marked, the text in 10h at (BAh,
// 73h), nothing else drawn (the choices' area untouched), no box, no hook, no blocks.
UTEST(parley, PS_1_short)
{
    PLAIN("ps1");
    say("HELLO.");
    EXPECT_TRUE(said("PS-1", "HELLO."));
    EXPECT_TRUE(choices_untouched("PS-1 choices", tgt->bits));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(live0), N(mem_test_live()));
    bool marked = false;
    for (int i = 0; i < tgt->n_update; i++) {
        const DRAWBUF_UPDATE *u = &tgt->update[i];
        marked = marked || (u->flag != 0 && u->r.x1 <= SAY_X1 && u->r.y1 <= SAY_Y1 &&
                            u->r.x2 >= SAY_X2 && u->r.y2 >= SAY_Y2);
    }
    EXPECT_TRUE(marked);
}

// PS-2 (CP_243 F-1; GD:RL-1): three lines, the last spaces within 28 characters at 20 and 25 and
// none in the last: each cut after its last space, the space kept, at rows 73h, 7Ah, 81h.
UTEST(parley, PS_2_wrap)
{
    PLAIN("ps2");
    say("AAAAAAAAAAAAAAAAAAAA BBBBBBBBBBBBBBBBBBBBBBBBB CCCCCCCCCC");
    static const char *const lines[3] = {"AAAAAAAAAAAAAAAAAAAA ", "BBBBBBBBBBBBBBBBBBBBBBBBB ",
                                         "CCCCCCCCCC"};
    EXPECT_TRUE(say_is("PS-2", tgt->bits, lines, 3));
    EXPECT_EQ(N(0), N(log_n));
}

// PS-3 (CP_243 F-1; GD:RL-1): 30 X: "X", "X", then 28 X; 29 X: "X", then 28 X.
UTEST(parley, PS_3_long_word)
{
    PLAIN("ps3");
    char x30[31];
    memset(x30, 'X', 30);
    x30[30] = '\0';
    say(x30);
    static const char *const three[3] = {"X", "X", "XXXXXXXXXXXXXXXXXXXXXXXXXXXX"};
    EXPECT_TRUE(say_is("PS-3 30", tgt->bits, three, 3));
    x30[29] = '\0';
    fill_spat(tgt);
    say(x30);
    static const char *const two[2] = {"X", "XXXXXXXXXXXXXXXXXXXXXXXXXXXX"};
    EXPECT_TRUE(say_is("PS-3 29", tgt->bits, two, 2));
    EXPECT_EQ(N(0), N(log_n));
}

// PS-5 (CP_243 F-7 (c)): the width-1 font, 109 characters: one line, no fatal (X-8's other side).
UTEST(parley, PS_5_width_one)
{
    PLAIN("ps5");
    fonts_set(true);
    char t[110];
    for (int i = 0; i < 109; i++) {
        t[i] = (char)('A' + i % 26);
    }
    t[109] = '\0';
    say(t);
    const char *one[1] = {t};
    EXPECT_TRUE(say_is("PS-5", tgt->bits, one, 1));
}

// ======================================================================= parley_choices_show

static void show(int16_t menu)
{
    live0 = mem_test_live();
    uint32_t seed = g_rand.seed;
    log_n = 0;
    parley_choices_show(menu, chain, actions, &st);
    if (g_rand.seed != seed) {
        fprintf(stderr, "parley_choices_show drew\n");
        exit(97);
    }
}

// Button i of the chain.
static GADGET *btn(int i)
{
    GADGET *g = chain;
    for (int k = 0; k < i && g != NULL; k++) {
        g = g->next;
    }
    return g;
}

// The walks (F-2): the first n enabled (state | 1, flags & ~80h | 1, then the draw's redraw bit
// cleared), the following ones disabled (state & ~1, flags | 80h), EXIT as preset.
static bool walks_are(const char *row, int n)
{
    bool ok = true;
    for (int i = 0; i < 4; i++) {
        const GADGET *g = btn(i);
        uint16_t want_s;
        uint16_t want_f;
        if (i < n) {
            want_s = (uint16_t)(pre_state[i] | 1u);
            want_f = (uint16_t)(pre_flags[i] & ~0x81u);
        } else {
            want_s = (uint16_t)(pre_state[i] & ~1u);
            want_f = (uint16_t)(pre_flags[i] | 0x80u);
        }
        if (g == NULL || g->state != want_s || g->flags != want_f) {
            fprintf(stderr, "%s: button %d state %04X flags %04X, want %04X %04X\n", row, i,
                    g != NULL ? g->state : 0, g != NULL ? g->flags : 0, want_s, want_f);
            ok = false;
        }
    }
    const GADGET *e = btn(4);
    if (e == NULL || e->state != pre_state[4] || e->flags != pre_flags[4]) {
        fprintf(stderr, "%s: EXIT touched\n", row);
        ok = false;
    }
    return ok;
}

static bool actions_are(const int8_t *want, int n)
{
    for (int i = 0; i < n; i++) {
        if ((int8_t)actions[i] != want[i]) {
            fprintf(stderr, "actions[%d] is %d, want %d\n", i, (int8_t)actions[i], want[i]);
            return false;
        }
    }
    return actions_77(n);
}

// PC-1 (CP_243 F-2): menu 0, not fired, hostility 65: the area filled and marked, the four choices,
// actions 4, 6, 2, 5, A-D enabled and drawn, EXIT as preset, no hook.
UTEST(parley, PC_1_opening)
{
    PLAIN("pc1");
    g_world.game.hostility = 65;
    show(0);
    EXPECT_TRUE(choices_in("PC-1", tgt->bits, T_OPENING, 4, 4));
    static const int8_t want[4] = {4, 6, 2, 5};
    EXPECT_TRUE(actions_are(want, 4));
    EXPECT_TRUE(walks_are("PC-1", 4));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(live0), N(mem_test_live()));
    EXPECT_TRUE(st_untouched("PC-1"));
}

// PC-2 (CP_243 F-2): hostility 66 and -32768: three choices (-32768 as 65: four), the actions 4,
// 6, 2, 5 always; D disabled, not drawn.
UTEST(parley, PC_2_hostile)
{
    PLAIN("pc2");
    g_world.game.hostility = 66;
    show(0);
    EXPECT_TRUE(choices_in("PC-2 66", tgt->bits, T_OPENING, 3, 3));
    static const int8_t want[4] = {4, 6, 2, 5};
    EXPECT_TRUE(actions_are(want, 4));
    EXPECT_TRUE(walks_are("PC-2 66", 3));
    PLAIN("pc2b");
    g_world.game.hostility = -32768;
    show(0);
    EXPECT_TRUE(choices_in("PC-2 -32768", tgt->bits, T_OPENING, 4, 4));
    EXPECT_TRUE(walks_are("PC-2 -32768", 4));
}

// PC-3 (CP_243 F-2): fired: I SURRENDER., SURRENDER NOW., LETS BOTH WITHDRAW.; actions 1, 2, 3,
// actions[3] 77h; n 3.
UTEST(parley, PC_3_fired)
{
    PLAIN("pc3");
    g_world.game.enemy_fired = 1;
    show(0);
    EXPECT_TRUE(choices_in("PC-3", tgt->bits, T_FIRED, 3, 3));
    static const int8_t want[3] = {1, 2, 3};
    EXPECT_TRUE(actions_are(want, 3));
    EXPECT_TRUE(walks_are("PC-3", 3));
}

// PC-4 (CP_243 F-2): menus 1 and 2: their four; actions 9Ch, 0Ah, 19h, 32h; n 4.
UTEST(parley, PC_4_haggles)
{
    static const int8_t want[4] = {-100, 10, 25, 50};
    PLAIN("pc4");
    show(1);
    EXPECT_TRUE(choices_in("PC-4 1", tgt->bits, T_PAY, 4, 4));
    EXPECT_TRUE(actions_are(want, 4));
    EXPECT_TRUE(walks_are("PC-4 1", 4));
    PLAIN("pc4b");
    show(2);
    EXPECT_TRUE(choices_in("PC-4 2", tgt->bits, T_TAKE, 4, 4));
    EXPECT_TRUE(actions_are(want, 4));
    EXPECT_TRUE(walks_are("PC-4 2", 4));
}

// PC-5 (CP_243 F-2; GD:RL-1): menu 4, modes 0-5: the sets; mode 4 TELL ME MORE. and GOODBYE.,
// actions 1, 3; mode 5 nothing drawn, n 0.
UTEST(parley, PC_5_talk_modes)
{
    static const int8_t doubt[4] = {1, 1, 2, 3};
    static const int8_t hello[4] = {1, 1, 1, 3};
    static const int8_t last[2] = {1, 3};
    struct {
        const char *const *texts;
        int n;
        const int8_t *acts;
    } want[6] = {{T_TALK0, 4, doubt}, {T_TALK0, 4, doubt}, {T_TALK2, 4, hello},
                 {T_TALK3, 4, doubt}, {T_TALK4, 2, last},  {NULL, 0, NULL}};
    for (uint8_t m = 0; m < 6; m++) {
        char leaf[16];
        snprintf(leaf, sizeof leaf, "pc5_%u", m);
        PLAIN(leaf);
        st.mode = m;
        show(4);
        char row[32];
        snprintf(row, sizeof row, "PC-5 mode %u", m);
        EXPECT_TRUE(choices_in(row, tgt->bits, want[m].texts, want[m].n, want[m].n));
        if (want[m].acts != NULL) {
            EXPECT_TRUE(actions_are(want[m].acts, want[m].n));
        } else {
            EXPECT_TRUE(actions_77(0));
        }
        EXPECT_TRUE(walks_are(row, want[m].n));
        EXPECT_EQ(N(m), N(st.mode));
    }
}

// PC-6 (CP_243 F-2): menu 5: YES, LETS TRADE / NO THANKS, GOODBYE., 0, 1, n 2; menu 7: n 0, A-D
// disabled (D's asserted), nothing drawn, EXIT untouched.
UTEST(parley, PC_6_trade_none)
{
    PLAIN("pc6");
    show(5);
    EXPECT_TRUE(choices_in("PC-6 5", tgt->bits, T_TRADE, 2, 2));
    static const int8_t want[2] = {0, 1};
    EXPECT_TRUE(actions_are(want, 2));
    EXPECT_TRUE(walks_are("PC-6 5", 2));
    PLAIN("pc6b");
    show(7);
    EXPECT_TRUE(choices_in("PC-6 7", tgt->bits, NULL, 0, 0));
    EXPECT_TRUE(actions_77(0));
    EXPECT_TRUE(walks_are("PC-6 7", 0));
    EXPECT_EQ(N(0x0804), N(btn(3)->state));
    EXPECT_EQ(N(0x0882), N(btn(3)->flags));
}

// ============================================================================== parley_reply

// [DR-1.0.1 #245] The haggles' actions (menus 1 and 2: CP_243 F-2).
static const int8_t ACT_HAGGLE[4] = {-100, 10, 25, 50};

// After a reply that ended: the say box holds the n lines, menu 7 drawn, the return, no hook.
static bool ended_lines(const char *row, int16_t ret, const char *const *lines, int n)
{
    bool ok = ret == 1;
    ok = say_is(row, tgt->bits, lines, n) && ok;
    ok = choices_in(row, tgt->bits, NULL, 0, 0) && ok;
    ok = actions_77(0) && ok;
    ok = log_n == 0 && ok;
    ok = mem_test_live() == live0 && ok;
    if (!ok) {
        fprintf(stderr, "%s: ended_with failed (ret %d, log %zu)\n", row, ret, log_n);
    }
    return ok;
}

// The same with one line.
static bool ended_with(const char *row, int16_t ret, const char *text)
{
    const char *one[1] = {text};
    return ended_lines(row, ret, one, 1);
}

// The two texts wider than a line, as F-1 cuts them (28 characters, back to the last space).
static const char *const L_ATTACK[2] = {"YOU WOULD ATTACK? PREPARE ", "TO FIGHT!"};
static const char *const L_NO_TALK[2] = {"I DO NOT WISH TO TALK WITH ", "THE LIKES OF YOU."};

// PR-1 (CP_243 F-3; GD:RL-1): NO RESPONSE.: tactic 6; tactic 1 at 401; flags 02h: the words, menu
// 7, 1, no draw, the World unchanged. Against: tactic 1 at 400 and -1, tactic 2 at 401, flags FDh:
// GO AWAY's farewell (one draw).
UTEST(parley, PR_1_no_response)
{
    struct {
        int32_t dist;
        uint8_t tactic;
        uint8_t flags;
        bool none;
    } rows[7] = {{1000, 6, 0, true}, {401, 1, 0, true},  {1000, 5, 2, true},    {400, 1, 0, false},
                 {-1, 1, 0, false},  {401, 2, 0, false}, {1000, 5, 0xFD, false}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        PLAIN("pr1");
        g_world.game.enemy_tactic = rows[r].tactic;
        g_world.dgroup.enemy_dist = rows[r].dist;
        g_world.game.flags = rows[r].flags;
        want_now();
        char row[32];
        snprintf(row, sizeof row, "PR-1 %zu", r);
        int16_t ret = reply(3, SEED);
        EXPECT_STREQ(rows[r].none ? "" : "stop", rec_text()); // [DR-1.0.1 #375]
        if (rows[r].none) {
            EXPECT_TRUE(ended_with(row, ret, "NO RESPONSE."));
            EXPECT_TRUE(stream_is(row, SEED, 0));
        } else {
            want_w.dgroup.travel_song = 1;
            want_w.game.enemy_tactic = 4;
            want_w.game.enemy_intent = 0;
            EXPECT_TRUE(ended_with(row, ret, "FAREWELL THEN!"));
            EXPECT_TRUE(stream_is(row, SEED, 1));
        }
        EXPECT_TRUE(world_is(row));
        EXPECT_TRUE(st_untouched(row));
        EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
    }
}

// PR-2 (CP_243 F-3; GD:RL-1; [DR-1.0.1 #245] CP_245 §4): action 1. r 85 morale 46, r 95 morale
// 45: the surrender (song 1, mode 0, choice 0, the rolls + 10 and + 1, 3 draws), then the real pay
// haggle; r 86 morale 46, r 96 morale 45: "PREPARE TO DIE!", song 2, tactic 0, menu 7, 1, one
// draw; morale 41 / 40 with r 0; hostility -4 / -5 at r 86 morale 46: -4 adds 0 (prepare), -5
// adds -1 (surrender). The haggle: morale above 40 (choice and both shares 100), its d100 34 or
// more (k 2: every nudge cut at 100), mode 3 and "FOOL, DIE!" (menu 7, hostility + roll(10),
// tactic 0), whose 1 parley_reply drops: 0, {3, 100, 100, 100}, 9 draws, parley_mode 3; morale
// 40, its d100 below 67 (k 0) and roll(50) below 25: the shares less their rolls, "I WANT 0 OF
// YOUR GOLD.", menu 1, 0, {0, 0, ...}, 8 draws, parley_mode 0. No hook.
UTEST(parley, PR_2_surrender)
{
    struct {
        int d100;
        int16_t morale, hostility;
        bool ok;
    } rows[8] = {{85, 46, 0, true}, {86, 46, 0, false}, {95, 45, 0, true},   {96, 45, 0, false},
                 {0, 41, 0, true},  {0, 40, 0, true},   {86, 46, -4, false}, {86, 46, -5, true}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        PLAIN("pr2");
        g_world.game.enemy_morale = rows[r].morale;
        g_world.game.hostility = rows[r].hostility;
        bool bold = rows[r].morale > 40;
        const Roll want[3] = {{1, 100, rows[r].d100, rows[r].d100},
                              {4, 100, bold ? 34 : 0, bold ? 99 : 66},
                              {8, 50, 0, bold ? 49 : 24}};
        uint32_t seed = seed_for(want, rows[r].ok ? 3 : 1);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "PR-2 %zu", r);
        int16_t ret = reply(1, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        if (rows[r].ok) {
            want_w.dgroup.travel_song = 1;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_EQ(N(0), N(log_n));
            if (bold) {
                want_w.game.enemy_tactic = 0;
                want_w.game.hostility = (int16_t)(rows[r].hostility + roll_at(seed, 9, 10));
                EXPECT_TRUE(stream_is(row, seed, 9));
                EXPECT_TRUE(st_is(row, 3, 100, 100, 100));
                EXPECT_EQ(N(3), N(g_sf3.parley_mode));
                EXPECT_TRUE(said(row, "FOOL, DIE!"));
                EXPECT_TRUE(choices_in(row, tgt->bits, NULL, 0, 0));
                EXPECT_TRUE(actions_77(0));
            } else {
                int gold = (int)roll_at(seed, 2, 50) + 10 - (int)roll_at(seed, 6, 20);
                int cargo = (int)roll_at(seed, 3, 50) + 1 - (int)roll_at(seed, 7, 20);
                EXPECT_TRUE(stream_is(row, seed, 8));
                EXPECT_TRUE(st_is(row, 0, 0, (int8_t)(gold < 0 ? 0 : gold),
                                  (int8_t)(cargo < 0 ? 0 : cargo)));
                EXPECT_EQ(N(0), N(g_sf3.parley_mode));
                EXPECT_TRUE(said(row, "I WANT 0 OF YOUR GOLD."));
                EXPECT_TRUE(choices_in(row, tgt->bits, T_PAY, 4, 4));
                EXPECT_TRUE(actions_are(ACT_HAGGLE, 4));
            }
        } else {
            want_w.dgroup.travel_song = 2;
            want_w.game.enemy_tactic = 0;
            EXPECT_TRUE(ended_with(row, ret, "PREPARE TO DIE!"));
            EXPECT_TRUE(stream_is(row, seed, 1));
            EXPECT_TRUE(st_untouched(row));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
        }
        EXPECT_TRUE(world_is(row));
    }
}

// PR-3 (CP_243 F-3): action 2, hostility 65 (r = d100 + 13), tactic 2. morale 26; morale 25 d100
// 9; d100 10 undead (200h): YOU WOULD ATTACK (song 2, tactic 0, hostility + roll(66), 1; 2 / 3
// draws). Not undead (1FFh) morale -5 r 40: the surrender (song 1, {0, 0, roll + 1, roll + 1},
// 4 draws), [DR-1.0.1 #245] then the real take haggle, roll(3) 1 (nothing) and roll(75) below 50:
// mode 0, "I 'LL GIVE YOU 0 GOLD.", menu 2, 0, 6 draws, parley_mode 0. morale -4 r 40; morale -5
// r 39: HOW RUDE (tactic 4, hostility + roll(33), intent 0, menu 7, 1, the song kept, 3 draws);
// [DR-1.0.1 #252] each HOW RUDE row's roll(33) 32.
UTEST(parley, PR_3_surrender_now)
{
    enum { ATTACK, SURRENDER, RUDE };
    struct {
        int16_t morale;
        int d100, d100b;
        uint16_t bits;
        int kind, draws;
    } rows[6] = {{26, 0, -1, 0, ATTACK, 2},     {25, 0, 9, 0, ATTACK, 3},
                 {25, 0, 10, 0x200, ATTACK, 3}, {-5, 27, 10, 0x1FF, SURRENDER, 6},
                 {-4, 27, 10, 0x1FF, RUDE, 3},  {-5, 26, 10, 0x1FF, RUDE, 3}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        ASSERT_TRUE(plain_start("pr3", rows[r].bits, 2 + REC));
        g_world.game.hostility = 65;
        g_world.game.enemy_tactic = 2;
        g_world.game.enemy_morale = rows[r].morale;
        Roll want[4] = {{1, 100, rows[r].d100, rows[r].d100},
                        {2, 100, rows[r].d100b, rows[r].d100b},
                        {5, 3, 1, 1},
                        {6, 75, 0, 49}};
        size_t wants = rows[r].d100b < 0 ? 1 : rows[r].kind == SURRENDER ? 4 : 2;
        if (rows[r].kind == RUDE) {
            // [DR-1.0.1 #252] The hostility's roll(33) at its top, 32, which a roll(32) never
            // gives (the audit's CONST-17e1411a).
            want[2] = (Roll){3, 33, 32, 32};
            wants = 3;
        }
        uint32_t seed = seed_for(want, wants);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "PR-3 %zu", r);
        int16_t ret = reply(2, seed);
        EXPECT_STREQ(rows[r].kind == RUDE ? "" : "stop", rec_text()); // [DR-1.0.1 #375]
        EXPECT_TRUE(stream_is(row, seed, rows[r].draws));
        if (rows[r].kind == ATTACK) {
            want_w.dgroup.travel_song = 2;
            want_w.game.enemy_tactic = 0;
            want_w.game.hostility = (int16_t)(65 + roll_at(seed, rows[r].draws, 66));
            EXPECT_TRUE(ended_lines(row, ret, L_ATTACK, 2));
        } else if (rows[r].kind == RUDE) {
            want_w.game.enemy_tactic = 4;
            want_w.game.enemy_intent = 0;
            want_w.game.hostility = (int16_t)(65 + roll_at(seed, 3, 33));
            EXPECT_EQ(N(65 + 32), N(want_w.game.hostility));
            EXPECT_TRUE(ended_with(row, ret, "HOW RUDE! GOOD-BYE!"));
        } else {
            want_w.dgroup.travel_song = 1;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(st_is(row, 0, 0, (int8_t)(roll_at(seed, 3, 50) + 1),
                              (int8_t)(roll_at(seed, 4, 50) + 1)));
            EXPECT_EQ(N(0), N(g_sf3.parley_mode));
            EXPECT_TRUE(said(row, "I 'LL GIVE YOU 0 GOLD."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TAKE, 4, 4));
            EXPECT_TRUE(actions_are(ACT_HAGGLE, 4));
        }
        EXPECT_TRUE(world_is(row));
    }
}

// PR-4 (CP_243 F-3): action 2, hostility 66 (r = d100 + 13), tactic 5. morale 21; 20 r 51; 20 r
// 50 d100 9; r 50 undead: YOU WILL LOSE (song 2, tactic 0, hostility + roll(20), 1). Not undead,
// mode rolls 0 and 1: the surrender {mode, 0, roll + 1, roll + 1}, 5 draws, [DR-1.0.1 #245] then
// the real take haggle, roll(3) 1 and roll(75) below 50: mode 0 whatever the surrender's roll,
// "I 'LL GIVE YOU 0 GOLD.", menu 2, 0, 7 draws, parley_mode 0. morale -10 r 99 takes the d100; -9
// r 51 loses. Tactics 0 and 1 (at 400) with hostility 0 take this branch too.
UTEST(parley, PR_4_otherwise)
{
    struct {
        int d100, d100b, mode, draws;
        int16_t hostility, morale;
        uint16_t bits;
        uint8_t tactic;
        bool surrender;
    } rows[9] = {{0, -1, -1, 2, 66, 21, 0, 5, false}, {38, -1, -1, 2, 66, 20, 0, 5, false},
                 {37, 9, -1, 3, 66, 20, 0, 5, false}, {37, 10, -1, 3, 66, 20, 0x200, 5, false},
                 {37, 10, 0, 7, 66, 20, 0, 5, true},  {37, 10, 1, 7, 66, 20, 0, 5, true},
                 {86, 10, 0, 7, 66, -10, 0, 5, true}, {38, -1, -1, 2, 66, -9, 0, 5, false},
                 {50, 10, 1, 7, 0, 0, 0, 0, true}};
    for (size_t r = 0; r < COUNT(rows) + 1; r++) {
        size_t k = r < COUNT(rows) ? r : COUNT(rows) - 1;
        ASSERT_TRUE(plain_start("pr4", rows[k].bits, 2 + REC));
        g_world.game.hostility = rows[k].hostility;
        g_world.game.enemy_morale = rows[k].morale;
        g_world.game.enemy_tactic = r < COUNT(rows) ? rows[k].tactic : 1;
        g_world.dgroup.enemy_dist = 400;
        Roll want[5] = {{1, 100, rows[k].d100, rows[k].d100},
                        {2, 100, rows[k].d100b, rows[k].d100b},
                        {5, 2, rows[k].mode, rows[k].mode},
                        {6, 3, 1, 1},
                        {7, 75, 0, 49}};
        size_t nw = rows[k].d100b < 0 ? 1 : rows[k].mode < 0 ? 2 : 5;
        uint32_t seed = seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "PR-4 %zu", r);
        int16_t ret = reply(2, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        EXPECT_TRUE(stream_is(row, seed, rows[k].draws));
        if (rows[k].surrender) {
            want_w.dgroup.travel_song = 1;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(st_is(row, 0, 0, (int8_t)(roll_at(seed, 3, 50) + 1),
                              (int8_t)(roll_at(seed, 4, 50) + 1)));
            EXPECT_EQ(N(0), N(g_sf3.parley_mode));
            EXPECT_TRUE(said(row, "I 'LL GIVE YOU 0 GOLD."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TAKE, 4, 4));
        } else {
            want_w.dgroup.travel_song = 2;
            want_w.game.enemy_tactic = 0;
            want_w.game.hostility = (int16_t)(rows[k].hostility + roll_at(seed, rows[k].draws, 20));
            EXPECT_TRUE(ended_with(row, ret, "YOU WILL LOSE THIS BATTLE!"));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
        }
        EXPECT_TRUE(world_is(row));
    }
}

// PR-5 (CP_243 F-7 (d)): a 2-byte OPCREW.CRW, action 2's non-hostile surrender path: not undead
// (zeros past the end): the surrender, [DR-1.0.1 #245] then the real take haggle (roll(3) 1,
// roll(75) below 50): its offer and menu 2, no hook, 6 draws.
UTEST(parley, PR_5_short_file)
{
    ASSERT_TRUE(plain_start("pr5", 0x200, 2));
    g_world.game.hostility = 65;
    g_world.game.enemy_tactic = 2;
    g_world.game.enemy_morale = -5;
    const Roll want[4] = {{1, 100, 27, 27}, {2, 100, 10, 10}, {5, 3, 1, 1}, {6, 75, 0, 49}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    int16_t ret = reply(2, seed);
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
    EXPECT_EQ(N(0), N(ret));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(said("PR-5", "I 'LL GIVE YOU 0 GOLD."));
    EXPECT_TRUE(choices_in("PR-5", tgt->bits, T_TAKE, 4, 4));
    EXPECT_TRUE(stream_is("PR-5", seed, 6));
}

// PR-6 (CP_243 F-3): actions 3 and 6. hostility 65; 66 r 65; r 66 morale -11: FAREWELL THEN! (song
// 1, tactic 4, intent 0, menu 7, 1, one draw). r 66 morale -10; morale 36; morale 35 r 91; morale
// 35 r 66: HA! DIE COWARD! (song 2, tactic 0, 1, hostility unchanged, one draw: the original's
// second farewell needs r <= 50 after r >= 66, and its hostility add hostility < 66 after hostility
// >= 66, so neither runs).
UTEST(parley, PR_6_withdraw)
{
    struct {
        int16_t hostility, morale;
        int d100;
        bool farewell;
    } rows[7] = {{65, 0, 99, true},    {66, 0, 52, true},   {66, -11, 53, true},
                 {66, -10, 53, false}, {66, 36, 86, false}, {66, 35, 78, false},
                 {66, 35, 53, false}};
    for (int16_t action = 3; action <= 6; action = (int16_t)(action + 3)) {
        for (size_t r = 0; r < COUNT(rows); r++) {
            PLAIN("pr6");
            g_world.game.hostility = rows[r].hostility;
            g_world.game.enemy_morale = rows[r].morale;
            g_world.game.enemy_intent = 3;
            const Roll want[1] = {{1, 100, rows[r].d100, rows[r].d100}};
            uint32_t seed = SEED_OF(want);
            ASSERT_NE(N(0), N(seed));
            want_now();
            char row[32];
            snprintf(row, sizeof row, "PR-6 %d %zu", action, r);
            int16_t ret = reply(action, seed);
            EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
            if (rows[r].farewell) {
                want_w.dgroup.travel_song = 1;
                want_w.game.enemy_tactic = 4;
                want_w.game.enemy_intent = 0;
                EXPECT_TRUE(ended_with(row, ret, "FAREWELL THEN!"));
            } else {
                want_w.dgroup.travel_song = 2;
                want_w.game.enemy_tactic = 0;
                EXPECT_TRUE(ended_with(row, ret, "HA! DIE COWARD!"));
            }
            EXPECT_TRUE(stream_is(row, seed, 1));
            EXPECT_TRUE(world_is(row));
        }
    }
}

// [DR-1.0.1 #244] The talk's two farewells as F-1 cuts them, and menu 4's actions by mode (CP_244
// §4's harness).
static const char *const L_NOTHING[2] = {"FARE WELL, I HAVE NOTHING ", "TO SAY."};
static const char *const L_TOLD_ALL[2] = {"FARE WELL, I HAVE TOLD YOU ", "ALL I KNOW."};
static const int8_t ACT_DOUBT[4] = {1, 1, 2, 3};
static const int8_t ACT_HELLO[4] = {1, 1, 1, 3};
static const int8_t ACT_TRADE[2] = {0, 1};

// PR-7 (CP_243 F-3; [DR-1.0.1 #244] CP_244 §4): actions 4 and 5, first chance (hostility 65, mode
// 0): song 1, tactic 2 / 3, the real talk or offer, then its menu. The talk's HELLO.: TALK2 drawn
// after it (actions 1, 1, 1, 3), 0, parley_mode 2, 3 draws; its nothing-to-say: menu 7 (actions
// 77h), tactic 4, talked_out 1, 1, 2 draws. Action 5: the offer, menu 5, tactic 3, 0, 1 draw.
UTEST(parley, PR_7_first_chance)
{
    enum { HELLO, NOTHING, OFFER };
    for (int k = HELLO; k <= OFFER; k++) {
        PLAIN("pr7");
        g_world.game.hostility = 65;
        st.mode = 0;
        const Roll want[2] = {{2, 100, k == NOTHING ? 0 : 25, k == NOTHING ? 24 : 99},
                              {3, 100, 75, 99}};
        uint32_t seed = k == OFFER ? (uint32_t)SEED : seed_for(want, k == HELLO ? 2 : 1);
        ASSERT_NE(N(0), N(seed));
        want_now();
        want_w.dgroup.travel_song = 1;
        char row[32];
        snprintf(row, sizeof row, "PR-7 %d", k);
        int16_t ret = reply(k == OFFER ? 5 : 4, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        if (k == HELLO) {
            want_w.game.enemy_tactic = 2;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_TRUE(said(row, "HELLO."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TALK2, 4, 4));
            EXPECT_TRUE(actions_are(ACT_HELLO, 4));
            EXPECT_TRUE(st_is(row, 2, 0x7777, 0x66, 0x55));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 3));
        } else if (k == NOTHING) {
            want_w.game.enemy_tactic = 4;
            want_w.game.talked_out = 1;
            EXPECT_TRUE(ended_lines(row, ret, L_NOTHING, 2));
            EXPECT_TRUE(st_is(row, 0, 0x7777, 0x66, 0x55));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 2));
        } else {
            want_w.game.enemy_tactic = 3;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_TRUE(said(row, "WOULD YOU LIKE TO TRADE?"));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TRADE, 2, 2));
            EXPECT_TRUE(actions_are(ACT_TRADE, 2));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 1));
        }
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(live0), N(mem_test_live()));
        EXPECT_TRUE(world_is(row));
    }
}

// The second chance's seed (hostility h): r = d100 + h / 5 at most 50, then a d100 of at least 10.
static uint32_t second_seed(int16_t hostility)
{
    const Roll want[2] = {{1, 100, 0, 50 - hostility / 5}, {2, 100, 10, 99}};
    return SEED_OF(want);
}

// [DR-1.0.1 #244] The second chance's draws (hostility 66) and then the talk's: HELLO. (two
// draws), nothing to say, or talked out with the d100 d.
enum { TALK_HELLO, TALK_NOTHING, TALK_TOLD, TALK_AGAIN };

static uint32_t second_talk_seed(int kind)
{
    Roll want[4] = {{1, 100, 0, 37}, {2, 100, 10, 99}, {3, 100, 25, 99}, {4, 100, 75, 99}};
    size_t n = 4;
    if (kind == TALK_NOTHING) {
        want[2].lo = 0;
        want[2].hi = 24;
        n = 3;
    } else if (kind == TALK_TOLD) {
        want[2].lo = 10;
        want[2].hi = 10;
        n = 3;
    } else if (kind == TALK_AGAIN) {
        want[2].lo = 9;
        want[2].hi = 9;
        n = 3;
    }
    return seed_for(want, n);
}

// PR-8 (CP_243 D-2; GD:PD-36, AC-31, TA:AD-10; [DR-1.0.1 #244] CP_244 §4): action 4's second
// chance (hostility 66) with parley_mode -1 and state.mode EEh, on the real talk. Its HELLO.: menu
// 4 of mode 2 after the talk (drawn before it with mode EEh it would be X-5's fatal: the return
// proves the order), 0, parley_mode 2, 4 draws. Nothing to say, and talked out with d 10 (told
// all): menu 7, actions 77h (menu 4 never drawn), 1, tactic 4, parley_mode -1, 3 draws. Talked out
// with d 9: TALK2, 0, 3 draws.
UTEST(parley, PR_8_second_chance_unset)
{
    for (int k = TALK_HELLO; k <= TALK_AGAIN; k++) {
        PLAIN("pr8");
        g_world.game.hostility = 66;
        g_world.game.talked_out = (uint8_t)(k >= TALK_TOLD ? 1 : 0);
        uint32_t seed = second_talk_seed(k);
        ASSERT_NE(N(0), N(seed));
        want_now();
        want_w.dgroup.travel_song = 1;
        char row[32];
        snprintf(row, sizeof row, "PR-8 %d", k);
        int16_t ret = reply(4, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        if (k == TALK_HELLO || k == TALK_AGAIN) {
            want_w.game.enemy_tactic = 2;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_TRUE(said(row, "HELLO."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TALK2, 4, 4));
            EXPECT_TRUE(actions_are(ACT_HELLO, 4));
            EXPECT_TRUE(st_is(row, 2, 0x7777, 0x66, 0x55));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, k == TALK_HELLO ? 4 : 3));
        } else {
            want_w.game.enemy_tactic = 4;
            want_w.game.talked_out = 1;
            EXPECT_TRUE(ended_lines(row, ret, k == TALK_NOTHING ? L_NOTHING : L_TOLD_ALL, 2));
            EXPECT_TRUE(st_untouched(row));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 3));
        }
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_TRUE(world_is(row));
    }
}

// PR-9 (CP_243 D-2; GD:PD-36, AC-31; [DR-1.0.1 #244] CP_244 §4): the same with parley_mode 0
// (state.mode 0). HELLO.: TALK0 (actions 1, 1, 2, 3) drawn before the talk and kept after its mode
// 2 (not redrawn), 0, parley_mode 2. Nothing to say and told all: menu 7 after it, the actions 1,
// 1, 2, 3 kept, 1, tactic 4, parley_mode 0.
UTEST(parley, PR_9_second_chance_stored)
{
    for (int k = TALK_HELLO; k <= TALK_TOLD; k++) {
        PLAIN("pr9");
        g_world.game.hostility = 66;
        g_world.game.talked_out = (uint8_t)(k == TALK_TOLD ? 1 : 0);
        st.mode = 0;
        g_sf3.parley_mode = 0;
        uint32_t seed = second_talk_seed(k);
        ASSERT_NE(N(0), N(seed));
        want_now();
        want_w.dgroup.travel_song = 1;
        char row[32];
        snprintf(row, sizeof row, "PR-9 %d", k);
        int16_t ret = reply(4, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        EXPECT_TRUE(actions_are(ACT_DOUBT, 4));
        if (k == TALK_HELLO) {
            want_w.game.enemy_tactic = 2;
            EXPECT_EQ(N(0), N(ret));
            EXPECT_TRUE(said(row, "HELLO."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TALK0, 4, 4));
            EXPECT_TRUE(st_is(row, 2, 0x7777, 0x66, 0x55));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 4));
        } else {
            want_w.game.enemy_tactic = 4;
            want_w.game.talked_out = 1;
            EXPECT_EQ(N(1), N(ret));
            EXPECT_TRUE(say_is(row, tgt->bits, k == TALK_NOTHING ? L_NOTHING : L_TOLD_ALL, 2));
            EXPECT_TRUE(choices_in(row, tgt->bits, NULL, 0, 0));
            EXPECT_TRUE(st_is(row, 0, 0x7777, 0x66, 0x55));
            EXPECT_EQ(N(0), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, seed, 3));
        }
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(live0), N(mem_test_live()));
        EXPECT_TRUE(world_is(row));
    }
}

// PR-10 (CP_243 F-3; [DR-1.0.1 #244] CP_244 §4): action 5's second chance (hostility 66): menu 5
// before the offer, the offer said, tactic 3, 0, 2 draws. I DO NOT WISH...: r 51; hostility 91
// (against 90, the second chance, there by action 4 with the talk's HELLO.: TALK2, 0, 4 draws);
// d100 9: tactic 4, intent 0, menu 7, 1, the song kept.
UTEST(parley, PR_10_trade_and_refusal)
{
    PLAIN("pr10");
    g_world.game.hostility = 66;
    uint32_t seed = second_seed(66);
    ASSERT_NE(N(0), N(seed));
    want_now();
    want_w.dgroup.travel_song = 1;
    want_w.game.enemy_tactic = 3;
    int16_t ret = reply(5, seed);
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
    EXPECT_EQ(N(0), N(ret));
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(said("PR-10 trade", "WOULD YOU LIKE TO TRADE?"));
    EXPECT_TRUE(choices_in("PR-10 trade", tgt->bits, T_TRADE, 2, 2));
    EXPECT_TRUE(actions_are(ACT_TRADE, 2));
    EXPECT_TRUE(stream_is("PR-10 trade", seed, 2));
    EXPECT_TRUE(world_is("PR-10 trade"));

    struct {
        int16_t hostility;
        int r, d100b;
        bool refused;
    } rows[4] = {{66, 51, -1, true}, {91, 18, -1, true}, {90, 18, 10, false}, {66, 50, 9, true}};
    for (size_t k = 0; k < COUNT(rows); k++) {
        PLAIN("pr10b");
        st.mode = 0;
        g_world.game.hostility = rows[k].hostility;
        g_world.game.enemy_intent = 3;
        int base = rows[k].hostility / 5;
        Roll want[4] = {{1, 100, rows[k].r - base, rows[k].r - base},
                        {2, 100, rows[k].d100b, rows[k].d100b},
                        {3, 100, 25, 99},
                        {4, 100, 75, 99}};
        uint32_t s = seed_for(want, rows[k].d100b < 0 ? 1 : rows[k].refused ? 2 : 4);
        ASSERT_NE(N(0), N(s));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "PR-10 %zu", k);
        int16_t got = reply(4, s);
        EXPECT_STREQ(rows[k].refused ? "" : "stop", rec_text()); // [DR-1.0.1 #375]
        if (rows[k].refused) {
            want_w.game.enemy_tactic = 4;
            want_w.game.enemy_intent = 0;
            EXPECT_TRUE(ended_lines(row, got, L_NO_TALK, 2));
            EXPECT_TRUE(stream_is(row, s, rows[k].d100b < 0 ? 1 : 2));
        } else {
            want_w.dgroup.travel_song = 1;
            want_w.game.enemy_tactic = 2;
            EXPECT_EQ(N(0), N(got));
            EXPECT_EQ(N(0), N(log_n));
            EXPECT_TRUE(said(row, "HELLO."));
            EXPECT_TRUE(choices_in(row, tgt->bits, T_TALK2, 4, 4));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
            EXPECT_TRUE(stream_is(row, s, 4));
        }
        EXPECT_TRUE(world_is(row));
    }
}

// [DR-1.0.1 #375] PY-2 (TA-1.0.1.12 §4.10; coding plan CP_375 §4): each of parley_reply's eleven
// song sites, by a PR row's path (PR-2 0 and 1, PR-3 3 and 0, PR-4 4 and 0, PR-6 0 and 3, PR-7's
// offer, PR-8's HELLO., PR-10's trade). From song 9 the record "stop" and the site's song stored
// (the path reaches it); then the same row with that song already playing: no call, the song
// kept.
UTEST(parley, PY_2_same_song)
{
    enum { ROLLS, PLAIN_SEED, TALK, SECOND };
    static const Roll pay[3] = {{1, 100, 85, 85}, {4, 100, 34, 99}, {8, 50, 0, 49}};
    static const Roll die[1] = {{1, 100, 86, 86}};
    static const Roll take[4] = {{1, 100, 27, 27}, {2, 100, 10, 10}, {5, 3, 1, 1}, {6, 75, 0, 49}};
    static const Roll zero[1] = {{1, 100, 0, 0}};
    static const Roll give[5] = {
        {1, 100, 37, 37}, {2, 100, 10, 10}, {5, 2, 0, 0}, {6, 3, 1, 1}, {7, 75, 0, 49}};
    static const Roll d99[1] = {{1, 100, 99, 99}};
    static const Roll d53[1] = {{1, 100, 53, 53}};
    struct {
        int16_t action;
        uint16_t bits;
        int16_t hostility, morale;
        uint8_t tactic, song;
        int seed_kind;
        const Roll *want;
        size_t n;
    } rows[11] = {
        {1, 0, 0, 46, 5, 1, ROLLS, pay, 3},       {1, 0, 0, 46, 5, 2, ROLLS, die, 1},
        {2, 0x1FF, 65, -5, 2, 1, ROLLS, take, 4}, {2, 0, 65, 26, 2, 2, ROLLS, zero, 1},
        {2, 0, 66, 20, 5, 1, ROLLS, give, 5},     {2, 0, 66, 21, 5, 2, ROLLS, zero, 1},
        {3, 0, 65, 0, 5, 1, ROLLS, d99, 1},       {3, 0, 66, -10, 5, 2, ROLLS, d53, 1},
        {5, 0, 65, 0, 5, 1, PLAIN_SEED, NULL, 0}, {4, 0, 66, 0, 5, 1, TALK, NULL, 0},
        {5, 0, 66, 0, 5, 1, SECOND, NULL, 0},
    };
    for (size_t r = 0; r < COUNT(rows); r++) {
        uint32_t seed = rows[r].seed_kind == ROLLS        ? seed_for(rows[r].want, rows[r].n)
                        : rows[r].seed_kind == PLAIN_SEED ? (uint32_t)SEED
                        : rows[r].seed_kind == TALK       ? second_talk_seed(TALK_HELLO)
                                                          : second_seed(66);
        ASSERT_NE(N(0), N(seed));
        for (int same = 0; same < 2; same++) {
            ASSERT_TRUE(plain_start("py2", rows[r].bits, 2 + REC));
            g_world.game.hostility = rows[r].hostility;
            g_world.game.enemy_morale = rows[r].morale;
            g_world.game.enemy_tactic = rows[r].tactic;
            if (rows[r].action == 5 && rows[r].hostility == 65) {
                st.mode = 0;
            }
            g_world.dgroup.travel_song = same ? rows[r].song : 9;
            (void)reply(rows[r].action, seed);
            EXPECT_STREQ(same ? "" : "stop", rec_text());
            EXPECT_EQ(N(rows[r].song), N(g_world.dgroup.travel_song));
        }
    }
}

// PR-11 (CP_243 F-3): actions 0 and 7: the file read, one draw, 0, nothing else.
UTEST(parley, PR_11_outside)
{
    static const int16_t acts_out[3] = {0, 7, -1};
    for (size_t k = 0; k < COUNT(acts_out); k++) {
        PLAIN("pr11");
        want_now();
        int16_t ret = reply(acts_out[k], SEED);
        EXPECT_EQ(N(0), N(ret));
        EXPECT_TRUE(stream_is("PR-11", SEED, 1));
        EXPECT_TRUE(world_is("PR-11"));
        EXPECT_TRUE(said("PR-11", NULL));
        EXPECT_TRUE(choices_untouched("PR-11", tgt->bits));
        EXPECT_TRUE(st_untouched("PR-11"));
        EXPECT_EQ(N(0), N(log_n));
    }
}

// [DR-1.0.1 #244] F-1's cut, the test's own (CP_244 §4's wrap28): lines of up to 28 characters
// (the identity font's say line), cut back to the last space (kept) when text is left, a line
// without one its first character alone. Returns the number of lines.
enum { WRAP_MAX = 16, WRAP_W = 28 };

static int wrap28(const char *text, char lines[WRAP_MAX][WRAP_W + 1])
{
    int n = 0;
    while (*text != '\0' && n < WRAP_MAX) {
        char line[WRAP_W + 2];
        int j = 0;
        line[0] = '\0';
        while (j < WRAP_W && *text != '\0') {
            line[j] = *text;
            line[j + 1] = '\0';
            j++;
            text++;
        }
        if (*text != '\0') {
            while (line[j] != ' ' && j != 0) {
                j--;
                text--;
            }
            text++;
            line[j + 1] = '\0';
        }
        snprintf(lines[n], WRAP_W + 1, "%s", line);
        n++;
    }
    return n;
}

// The say box of got holding text's last page (three lines a page, F-1's MORE).
static bool said_text(const char *row, const uint8_t *got, const char *text)
{
    char lines[WRAP_MAX][WRAP_W + 1];
    int n = wrap28(text, lines);
    int first = n > 0 ? (n - 1) / 3 * 3 : 0;
    const char *ptrs[3] = {"", "", ""};
    int count = 0;
    for (int i = first; i < n && count < 3; i++) {
        ptrs[count++] = lines[i];
    }
    return say_is(row, got, ptrs, count);
}

// Record r of the sandbox's ART/TEXT1.RUM (file 1) or TEXT2.RUM decoded as rumor_read gives it: the
// 256 bytes and a NUL, trailing spaces cut (read at run time: nothing of it is committed).
static bool rum_decode(int file, int r, char out[RUM_TEXT_MAX + 1])
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), file == 1 ? "TEXT1.RUM" : "TEXT2.RUM");
    size_t n = 0;
    uint8_t *b = host_load_file(path, &n);
    bool ok = b != NULL && n >= (size_t)(r + 1) * RUM_SIZE;
    if (ok) {
        for (int j = 0; j < RUM_SIZE; j++) {
            out[j] = (char)(b[(size_t)r * RUM_SIZE + (size_t)j] ^ rum_key[j % 8]);
        }
        out[RUM_SIZE] = '\0';
        size_t k = strlen(out);
        while (k > 0 && out[k - 1] == ' ') {
            out[--k] = '\0';
        }
    }
    host_free(b);
    return ok;
}

// ===================================================== [DR-1.0.1 #244] the talk and the trade

// The plain start with rum_install's short rumours (CP_244 §4's plain row).
static bool talk_start(const char *leaf)
{
    return plain_start(leaf, 0, 2 + REC) && rum_install(leaf, RUM_SHORT);
}

#define TALK_START(leaf) ASSERT_TRUE(talk_start(leaf))

static int16_t talk_open(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    live0 = mem_test_live();
    return parley_talk_open(&st);
}

static int16_t talk_reply(uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    live0 = mem_test_live();
    return parley_talk_reply(chain, actions, &st);
}

// After a function that draws no menu: the return, the stream after exactly draws, the World,
// the choices and the actions untouched, no hook, no block left.
static bool quiet_is(const char *row, int16_t ret, int16_t want_ret, uint32_t seed, int draws)
{
    bool ok = ret == want_ret;
    if (!ok) {
        fprintf(stderr, "%s: returned %d, want %d\n", row, ret, want_ret);
    }
    ok = stream_is(row, seed, draws) && ok;
    ok = world_is(row) && ok;
    ok = choices_untouched(row, tgt->bits) && ok;
    ok = actions_77(0) && ok;
    ok = log_n == 0 && ok;
    ok = mem_test_live() == live0 && ok;
    return ok;
}

// After the talk's reply: the return, the stream, the World, menu 7 (actions 77h) for a result of
// 1, else menu 4 of mode (TALK2 for 2, else TALK0), no hook, no block left.
static bool replied_is(const char *row, int16_t ret, int16_t want_ret, uint32_t seed, int draws,
                       uint8_t mode)
{
    bool ok = ret == want_ret;
    if (!ok) {
        fprintf(stderr, "%s: returned %d, want %d\n", row, ret, want_ret);
    }
    ok = stream_is(row, seed, draws) && ok;
    ok = world_is(row) && ok;
    if (want_ret != 0) {
        ok = choices_in(row, tgt->bits, NULL, 0, 0) && actions_77(0) && ok;
    } else if (mode == 2) {
        ok = choices_in(row, tgt->bits, T_TALK2, 4, 4) && actions_are(ACT_HELLO, 4) && ok;
    } else {
        ok = choices_in(row, tgt->bits, T_TALK0, 4, 4) && actions_are(ACT_DOUBT, 4) && ok;
    }
    ok = log_n == 0 && ok;
    ok = mem_test_live() == live0 && ok;
    return ok;
}

// TO-1 (CP_244 F-3): parley_talk_open, d 24: the nothing-to-say lines, 1, tactic 4, talked_out 1,
// the state untouched, parley_mode -1, 1 draw.
UTEST(parley, TO_1_nothing)
{
    TALK_START("to1");
    const Roll want[1] = {{1, 100, 24, 24}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    want_w.game.enemy_tactic = 4;
    want_w.game.talked_out = 1;
    int16_t ret = talk_open(seed);
    EXPECT_TRUE(quiet_is("TO-1", ret, 1, seed, 1));
    EXPECT_TRUE(say_is("TO-1", tgt->bits, L_NOTHING, 2));
    EXPECT_TRUE(st_untouched("TO-1"));
    EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
}

// TO-2 (CP_244 F-3, F-6): d 25, 75: "HELLO.", 0, mode 2, parley_mode 2, tactic 5 kept, 2 draws.
UTEST(parley, TO_2_hello)
{
    TALK_START("to2");
    const Roll want[2] = {{1, 100, 25, 25}, {2, 100, 75, 75}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    int16_t ret = talk_open(seed);
    EXPECT_TRUE(quiet_is("TO-2", ret, 0, seed, 2));
    EXPECT_TRUE(said("TO-2", "HELLO."));
    EXPECT_TRUE(st_is("TO-2", 2, 0x7777, 0x66, 0x55));
    EXPECT_EQ(N(2), N(g_sf3.parley_mode));
}

// TO-3 (CP_244 F-3, F-6): d 25 or more, 74, 49, the pick's d 9 with rumor_next 3: "TRUE 3" (TEXT1's
// record 3), mode 1, parley_mode 1, rumor_next 4, 0, 4 draws.
UTEST(parley, TO_3_true)
{
    TALK_START("to3");
    g_world.game.rumor_next = 3;
    const Roll want[4] = {{1, 100, 25, 99}, {2, 100, 74, 74}, {3, 100, 49, 49}, {4, 100, 9, 9}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    want_w.game.rumor_next = 4;
    int16_t ret = talk_open(seed);
    EXPECT_TRUE(quiet_is("TO-3", ret, 0, seed, 4));
    EXPECT_TRUE(said("TO-3", "TRUE 3"));
    EXPECT_TRUE(st_is("TO-3", 1, 0x7777, 0x66, 0x55));
    EXPECT_EQ(N(1), N(g_sf3.parley_mode));
}

// TO-4 (CP_244 F-3, F-6): d 25 or more, below 75, 50, the pick's d 10 and roll(70) 69: "FALSE 79"
// (TEXT2's record 79), mode 0, parley_mode 0, rumor_next 0 kept, 0, 5 draws.
UTEST(parley, TO_4_false)
{
    TALK_START("to4");
    const Roll want[5] = {
        {1, 100, 25, 99}, {2, 100, 0, 74}, {3, 100, 50, 50}, {4, 100, 10, 10}, {5, 70, 69, 69}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    int16_t ret = talk_open(seed);
    EXPECT_TRUE(quiet_is("TO-4", ret, 0, seed, 5));
    EXPECT_TRUE(said("TO-4", "FALSE 79"));
    EXPECT_TRUE(st_is("TO-4", 0, 0x7777, 0x66, 0x55));
    EXPECT_EQ(N(0), N(g_sf3.parley_mode));
}

// TO-5 (CP_244 F-3): talked_out 1, d 9: "HELLO.", mode 2, 0, 1 draw.
UTEST(parley, TO_5_talked_hello)
{
    TALK_START("to5");
    g_world.game.talked_out = 1;
    const Roll want[1] = {{1, 100, 9, 9}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    int16_t ret = talk_open(seed);
    EXPECT_TRUE(quiet_is("TO-5", ret, 0, seed, 1));
    EXPECT_TRUE(said("TO-5", "HELLO."));
    EXPECT_TRUE(st_is("TO-5", 2, 0x7777, 0x66, 0x55));
    EXPECT_EQ(N(2), N(g_sf3.parley_mode));
}

// TO-6 (CP_244 F-3, F-9; GD:RL-1): talked_out 1 and 80h, d 10: the told-all lines, 1, tactic 4,
// talked_out kept, the state untouched, parley_mode -1, 1 draw.
UTEST(parley, TO_6_told_all)
{
    static const uint8_t talked[2] = {1, 0x80};
    for (int r = 0; r < 2; r++) {
        TALK_START("to6");
        g_world.game.talked_out = talked[r];
        const Roll want[1] = {{1, 100, 10, 10}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        want_w.game.enemy_tactic = 4;
        char row[32];
        snprintf(row, sizeof row, "TO-6 %u", talked[r]);
        int16_t ret = talk_open(seed);
        EXPECT_TRUE(quiet_is(row, ret, 1, seed, 1));
        EXPECT_TRUE(say_is(row, tgt->bits, L_TOLD_ALL, 2));
        EXPECT_TRUE(st_untouched(row));
        EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
    }
}

// TR-1 (CP_244 F-4, F-9; GD:RL-1): parley_talk_reply talked out, choice 3 (ignored): d 44: HELLO.,
// mode 2, parley_mode 2, menu 4 of mode 2, 0; d 45, and talked_out 80h with d 45: the told-all
// lines, tactic 4, talked_out 1, menu 7, 1, the state untouched; 1 draw.
UTEST(parley, TR_1_talked_out)
{
    struct {
        uint8_t talked;
        int d100;
    } rows[3] = {{1, 44}, {1, 45}, {0x80, 45}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        TALK_START("tr1");
        g_world.game.talked_out = rows[r].talked;
        st.choice = 3;
        const Roll want[1] = {{1, 100, rows[r].d100, rows[r].d100}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "TR-1 %zu", r);
        bool hello = rows[r].d100 < 45;
        if (!hello) {
            want_w.game.enemy_tactic = 4;
            want_w.game.talked_out = 1;
        }
        int16_t ret = talk_reply(seed);
        EXPECT_TRUE(replied_is(row, ret, hello ? 0 : 1, seed, 1, 2));
        if (hello) {
            EXPECT_TRUE(said(row, "HELLO."));
            EXPECT_TRUE(st_is(row, 2, 3, 0x66, 0x55));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
        } else {
            EXPECT_TRUE(say_is(row, tgt->bits, L_TOLD_ALL, 2));
            EXPECT_TRUE(st_is(row, 0xEE, 3, 0x66, 0x55));
            EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
        }
    }
}

// TR-2 (CP_244 F-4, F-6): choice 1 (mode 0, rumor_next 0). d 49: THATS ALL I KNOW., tactic 4,
// talked_out 1, menu 7, 1, 1 draw. d 50 or more, 74, 49, the pick at rumor_next 0: "TRUE 0", mode
// 1, rumor_next 1, menu 4 (TALK0), 0, 4 draws. d 50 or more, below 75, 50, the pick's two draws:
// "FALSE n", mode 0, menu 4, 0, 5 draws. d 50, 75: HELLO., mode 2, menu 4 (TALK2), 0, 2 draws.
UTEST(parley, TR_2_tell_me_more)
{
    enum { THATS_ALL, TRUE_ONE, FALSE_ONE, HELLO };
    for (int k = THATS_ALL; k <= HELLO; k++) {
        TALK_START("tr2");
        st.choice = 1;
        st.mode = 0;
        Roll want[4] = {{1, 100, 49, 49}, {2, 100, 0, 99}, {3, 100, 0, 99}, {4, 100, 0, 99}};
        size_t nw = 1;
        int draws = 1;
        if (k == TRUE_ONE) {
            Roll w[4] = {{1, 100, 50, 99}, {2, 100, 74, 74}, {3, 100, 49, 49}, {4, 100, 0, 9}};
            memcpy(want, w, sizeof want);
            nw = 4;
            draws = 4;
        } else if (k == FALSE_ONE) {
            Roll w[4] = {{1, 100, 50, 99}, {2, 100, 0, 74}, {3, 100, 50, 50}, {4, 100, 10, 99}};
            memcpy(want, w, sizeof want);
            nw = 4;
            draws = 5;
        } else if (k == HELLO) {
            Roll w[2] = {{1, 100, 50, 50}, {2, 100, 75, 75}};
            memcpy(want, w, sizeof w);
            nw = 2;
            draws = 2;
        }
        uint32_t seed = seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "TR-2 %d", k);
        uint8_t mode = 0;
        char text[32];
        if (k == THATS_ALL) {
            want_w.game.enemy_tactic = 4;
            want_w.game.talked_out = 1;
            snprintf(text, sizeof text, "THATS ALL I KNOW.");
        } else if (k == TRUE_ONE) {
            want_w.game.rumor_next = 1;
            mode = 1;
            snprintf(text, sizeof text, "TRUE 0");
        } else if (k == FALSE_ONE) {
            snprintf(text, sizeof text, "FALSE %d", (int)(roll_at(seed, 5, 70) + 10));
        } else {
            mode = 2;
            snprintf(text, sizeof text, "HELLO.");
        }
        int16_t ret = talk_reply(seed);
        EXPECT_TRUE(replied_is(row, ret, k == THATS_ALL ? 1 : 0, seed, draws, mode));
        EXPECT_TRUE(said(row, text));
        EXPECT_TRUE(st_is(row, mode, 1, 0x66, 0x55));
        EXPECT_EQ(N(k == THATS_ALL ? -1 : mode), N(g_sf3.parley_mode));
    }
}

// TR-3 (CP_244 F-4): choice 2, mode 1: d 49: I AM INSULTED, GOODBYE, tactic 4, talked_out 0, menu
// 7, 1; d 50: IT IS TRUE., mode 1, menu 4 (TALK0), 0; 1 draw.
UTEST(parley, TR_3_doubt_true)
{
    for (int d = 49; d <= 50; d++) {
        TALK_START("tr3");
        st.choice = 2;
        st.mode = 1;
        const Roll want[1] = {{1, 100, d, d}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        char row[32];
        snprintf(row, sizeof row, "TR-3 %d", d);
        if (d == 49) {
            want_w.game.enemy_tactic = 4;
        }
        int16_t ret = talk_reply(seed);
        EXPECT_TRUE(replied_is(row, ret, d == 49 ? 1 : 0, seed, 1, 1));
        EXPECT_TRUE(said(row, d == 49 ? "I AM INSULTED, GOODBYE" : "IT IS TRUE."));
        EXPECT_TRUE(st_is(row, 1, 2, 0x66, 0x55));
        EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
    }
}

// TR-4 (CP_244 F-4, F-6, F-9; GD:RL-1): choice 2, mode 0 and mode 2 (the greeting judged as a
// false rumour), rumor_next 5: d 44: insulted, tactic 4, menu 7, 1, 1 draw. d 45 or more, 29, 49
// and the pick at rumor_next: "I WAS KIDDING, TRUE 5" in g_sprintf_buf and the box, mode 1
// (parley_mode 1), rumor_next 6, TALK0, 0, 4 draws. d 45, below 30, 50 and the pick's two draws:
// "I WAS KIDDING, FALSE n", mode 0 (parley_mode 0), TALK0, 0, 5 draws. d 45 or more, 30: IT IS
// TRUE. (the lie), the mode kept, menu 4 by it (TALK0 / TALK2), 0, 2 draws.
UTEST(parley, TR_4_doubt_other)
{
    enum { INSULTED, KID_TRUE, KID_FALSE, LIE };
    static const uint8_t modes[2] = {0, 2};
    for (int m = 0; m < 2; m++) {
        for (int k = INSULTED; k <= LIE; k++) {
            TALK_START("tr4");
            st.choice = 2;
            st.mode = modes[m];
            g_world.game.rumor_next = 5;
            Roll want[4] = {{1, 100, 44, 44}, {2, 100, 0, 99}, {3, 100, 0, 99}, {4, 100, 0, 99}};
            size_t nw = 1;
            int draws = 1;
            if (k == KID_TRUE) {
                Roll w[4] = {{1, 100, 45, 99}, {2, 100, 29, 29}, {3, 100, 49, 49}, {4, 100, 0, 9}};
                memcpy(want, w, sizeof want);
                nw = 4;
                draws = 4;
            } else if (k == KID_FALSE) {
                Roll w[4] = {{1, 100, 45, 45}, {2, 100, 0, 29}, {3, 100, 50, 50}, {4, 100, 10, 99}};
                memcpy(want, w, sizeof want);
                nw = 4;
                draws = 5;
            } else if (k == LIE) {
                Roll w[2] = {{1, 100, 45, 99}, {2, 100, 30, 30}};
                memcpy(want, w, sizeof w);
                nw = 2;
                draws = 2;
            }
            uint32_t seed = seed_for(want, nw);
            ASSERT_NE(N(0), N(seed));
            want_now();
            char row[32];
            snprintf(row, sizeof row, "TR-4 %u %d", modes[m], k);
            uint8_t mode = modes[m];
            char text[64];
            if (k == INSULTED) {
                want_w.game.enemy_tactic = 4;
                snprintf(text, sizeof text, "I AM INSULTED, GOODBYE");
            } else if (k == KID_TRUE) {
                want_w.game.rumor_next = 6;
                mode = 1;
                snprintf(text, sizeof text, "I WAS KIDDING, TRUE 5");
            } else if (k == KID_FALSE) {
                mode = 0;
                snprintf(text, sizeof text, "I WAS KIDDING, FALSE %d",
                         (int)(roll_at(seed, 5, 70) + 10));
            } else {
                snprintf(text, sizeof text, "IT IS TRUE.");
            }
            int16_t ret = talk_reply(seed);
            EXPECT_TRUE(replied_is(row, ret, k == INSULTED ? 1 : 0, seed, draws, mode));
            EXPECT_TRUE(said(row, text));
            EXPECT_TRUE(st_is(row, mode, 2, 0x66, 0x55));
            if (k == KID_TRUE || k == KID_FALSE) {
                EXPECT_STREQ(text, g_sprintf_buf);
                EXPECT_EQ(N(mode), N(g_sf3.parley_mode));
            } else {
                EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
            }
        }
    }
}

// TR-5 (CP_244 F-4): choice 3: GOODBYE., tactic 4, talked_out 0, menu 7, 1, no draw.
UTEST(parley, TR_5_goodbye)
{
    TALK_START("tr5");
    st.choice = 3;
    want_now();
    want_w.game.enemy_tactic = 4;
    int16_t ret = talk_reply(SEED);
    EXPECT_TRUE(replied_is("TR-5", ret, 1, SEED, 0, 0));
    EXPECT_TRUE(said("TR-5", "GOODBYE."));
    EXPECT_TRUE(st_is("TR-5", 0xEE, 3, 0x66, 0x55));
    EXPECT_EQ(N(-1), N(g_sf3.parley_mode));
}

// TR-6 (CP_244 F-4): choices 0, 4 and -100 (mode 2): nothing said (the box untouched), no draw,
// menu 4 of mode 2, 0.
UTEST(parley, TR_6_other_choice)
{
    static const int16_t choices[3] = {0, 4, -100};
    for (size_t k = 0; k < COUNT(choices); k++) {
        TALK_START("tr6");
        st.choice = choices[k];
        st.mode = 2;
        want_now();
        char row[32];
        snprintf(row, sizeof row, "TR-6 %d", choices[k]);
        int16_t ret = talk_reply(SEED);
        EXPECT_TRUE(replied_is(row, ret, 0, SEED, 0, 2));
        EXPECT_TRUE(said(row, NULL));
        EXPECT_TRUE(st_is(row, 2, choices[k], 0x66, 0x55));
    }
}

// TD-1 (CP_244 F-2): parley_trade_offer: "WOULD YOU LIKE TO TRADE?", 0, no draw, the choices
// untouched, the World unchanged.
UTEST(parley, TD_1_offer)
{
    PLAIN("td1");
    want_now();
    g_rand.seed = SEED;
    log_n = 0;
    live0 = mem_test_live();
    int16_t ret = parley_trade_offer();
    EXPECT_TRUE(quiet_is("TD-1", ret, 0, SEED, 0));
    EXPECT_TRUE(said("TD-1", "WOULD YOU LIKE TO TRADE?"));
    EXPECT_TRUE(st_untouched("TD-1"));
}

// TD-2, TD-3 (CP_244 F-1, F-9; TA:§4.9): parley_trade_reply. Choice 0 (YES): [DR-1.0.1 #279] the
// real trade_screen (CP_279 §4: the crafted EXIT enabled, as SFNEG.BTN's is: R-5; X pushed before
// the call), no hook; then "OK, GOODBYE.", menu 7, tactic 4, 1, no draw. Choices 1 and -1: no hook,
// the same.
UTEST(parley, TD_2_trade_reply)
{
    static const int16_t choices[3] = {0, 1, -1};
    for (size_t k = 0; k < COUNT(choices); k++) {
        PLAIN("td2");
        st.choice = choices[k];
        want_now();
        want_w.game.enemy_tactic = 4;
        char row[32];
        snprintf(row, sizeof row, "TD %d", choices[k]);
        g_rand.seed = SEED;
        log_n = 0;
        live0 = mem_test_live();
        if (choices[k] == 0) {
            // [DR-1.0.1 #279] The crafted EXIT enabled (R-5); X leaves trade_screen's menu.
            GADGET *exit_button = chain;
            while (exit_button->next != NULL) {
                exit_button = exit_button->next;
            }
            exit_button->state |= 1;
            key_push(K_X);
        }
        int16_t ret = parley_trade_reply(chain, actions, &st);
        EXPECT_EQ(N(1), N(ret));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_TRUE(said(row, "OK, GOODBYE."));
        EXPECT_TRUE(choices_in(row, tgt->bits, NULL, 0, 0));
        EXPECT_TRUE(actions_77(0));
        EXPECT_TRUE(stream_is(row, SEED, 0));
        EXPECT_TRUE(world_is(row));
        EXPECT_EQ(N(live0), N(mem_test_live()));
        EXPECT_TRUE(st_is(row, 0xEE, choices[k], 0x66, 0x55));
    }
}
// ================================================================ [DR-1.0.1 #245] the tribute

// CP_245 §4's cargo records: 93 bytes (CRG.md) by the test's own encoder, every byte but the
// amount (+06) and the price (+08) from the name (+1E, NUL-padded), so a moved record keeps its
// other bytes and distinct names give distinct records.
// [DR-1.0.1 #248] CRG_MAX 720 for CT-12's 706 records (CP_248 D-6).
// [DR-1.0.1 #259] CRG_MAX 32,767 for CT-13's full files (CP_259 D-4).
enum { CRG_REC = 0x5D, CRG_NAME = 0x1E, CRG_MAX = 32767 };

typedef struct Crg {
    const char *name;
    uint16_t amount;
    int32_t price;
} Crg;

static void le16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
}

static void crg_encode(const Crg *c, uint8_t *out)
{
    uint32_t h = 7;
    for (const char *p = c->name; *p != '\0'; p++) {
        h = h * 31u + (uint8_t)*p;
    }
    for (int i = 0; i < CRG_REC; i++) {
        out[i] = (uint8_t)((h >> (i % 3 * 8)) ^ (uint32_t)i);
    }
    le16(out + 0x06, c->amount);
    le16(out + 0x08, (uint32_t)c->price & 0xFFFFu);
    le16(out + 0x0A, (uint32_t)c->price >> 16);
    memset(out + CRG_NAME, 0, 31);
    memcpy(out + CRG_NAME, c->name, strlen(c->name));
}

static uint8_t crg_buf[2 + CRG_REC * CRG_MAX];

// A cargo file of n records in crg_buf (the count word, then the records); its length.
static size_t crg_bytes(const Crg *recs, size_t n)
{
    le16(crg_buf, (uint32_t)n);
    for (size_t i = 0; i < n && i < CRG_MAX; i++) {
        crg_encode(&recs[i], crg_buf + 2 + i * CRG_REC);
    }
    return 2 + n * CRG_REC;
}

// The current game's name made of the n records.
static bool crg_put(const char *name, const Crg *recs, size_t n)
{
    size_t len = crg_bytes(recs, n);
    return put(cur, name, crg_buf, len);
}

#define CRG_PUT(name, recs) crg_put((name), (recs), COUNT(recs))

// The current game's name holding exactly want's n bytes (the first difference on stderr).
static bool bytes_are(const char *row, const char *name, const uint8_t *want, size_t n)
{
    size_t got_n = 0;
    uint8_t *got = load(cur, name, &got_n);
    bool ok = got != NULL && got_n == n && memcmp(got, want, n) == 0;
    if (!ok) {
        size_t at = 0;
        while (got != NULL && at < got_n && at < n && got[at] == want[at]) {
            at++;
        }
        fprintf(stderr, "%s: %s %s %zu bytes, want %zu; the first difference at %zu\n", row, name,
                got == NULL ? "missing:" : "holds", got_n, n, at);
    }
    host_free(got);
    return ok;
}

// The current game's name holding the n records, byte for byte.
static bool crg_is(const char *row, const char *name, const Crg *recs, size_t n)
{
    size_t len = crg_bytes(recs, n);
    return bytes_are(row, name, crg_buf, len);
}

#define CRG_IS(row, name, recs) crg_is((row), (name), (recs), COUNT(recs))

// GD:PD-81's empty cargo file: exactly the 2 bytes 00 00.
static bool crg_empty(const char *row, const char *name)
{
    static const uint8_t two[2] = {0, 0};
    return bytes_are(row, name, two, 2);
}

static bool crg_absent(const char *row, const char *name)
{
    size_t n = 0;
    uint8_t *b = load(cur, name, &n);
    bool ok = b == NULL;
    if (!ok) {
        fprintf(stderr, "%s: %s exists (%zu bytes)\n", row, name, n);
    }
    host_free(b);
    return ok;
}

// The holds the rows share: RU-4's and TRC-3's [A 100 @ 5], the enemy's [O1], ours [Z], CT-3's
// and EH's (every record priced, the lowest-priced not last in file order: picks L3, L1, L2).
static const Crg H_A[1] = {{"A", 100, 5}};
static const Crg H_O1[1] = {{"O1", 33, 70}};
static const Crg H_Z[1] = {{"Z", 44, 60}};
static const Crg H_CT3[5] = {
    {"A", 100, 300}, {"B", 50, 200}, {"C", 70, 0}, {"D", 40, 100}, {"E", 0, 900}};
static const Crg H_CT3_TO[2] = {{"A", 100, 300}, {"B", 30, 200}};
static const Crg H_CT3_LEFT[3] = {{"B", 20, 200}, {"C", 70, 0}, {"D", 40, 100}};
static const Crg H_EH[3] = {{"L1", 30, 40}, {"L2", 20, 5}, {"L3", 10, 90}};

static char s_op[] = "op.crg";
static char s_def[] = "default.crg";

static uint8_t pic_kept[W * H];

// CT-11 (seam 3): cargo_transfer(pct, to, from) on the plain start, the World, the stream, the
// screen and the log as before and no block left.
static bool transfer(const char *row, int16_t pct, char *to, char *from)
{
    want_now();
    memcpy(pic_kept, tgt->bits, sizeof pic_kept);
    g_rand.seed = SEED;
    log_n = 0;
    live0 = mem_test_live();
    cargo_transfer(pct, to, from);
    bool ok = world_is(row);
    ok = stream_is(row, SEED, 0) && ok;
    if (memcmp(pic_kept, tgt->bits, sizeof pic_kept) != 0) {
        fprintf(stderr, "%s: the screen changed\n", row);
        ok = false;
    }
    if (log_n != 0 || mem_test_live() != live0) {
        fprintf(stderr, "%s: log %zu, blocks %zu -> %zu\n", row, log_n, live0, mem_test_live());
        ok = false;
    }
    return ok;
}

// A CT row on DEFAULT.CRG (from) and OP.CRG (to, absent): from of nf records moved at pct; then
// OP.CRG the nt records (absent for none) and DEFAULT.CRG the nl records (the empty file for none).
static bool ct_row(const char *row, int16_t pct, const Crg *from, size_t nf, const Crg *to,
                   size_t nt, const Crg *left, size_t nl)
{
    bool ok = crg_put("DEFAULT.CRG", from, nf);
    ok = transfer(row, pct, s_op, s_def) && ok;
    ok = (nt == 0 ? crg_absent(row, "OP.CRG") : crg_is(row, "OP.CRG", to, nt)) && ok;
    ok = (nl == 0 ? crg_empty(row, "DEFAULT.CRG") : crg_is(row, "DEFAULT.CRG", left, nl)) && ok;
    return ok;
}

// CT-1 (CP_245 F-1, F-2; TA:AD-24): from absent; from of count 0 (2 bytes): nothing written, from
// absent / as it was, to absent, no fatal.
UTEST(parley, CT_1_nothing)
{
    PLAIN("ct1");
    EXPECT_TRUE(transfer("CT-1 absent", 50, s_op, s_def));
    EXPECT_TRUE(crg_absent("CT-1 absent", "DEFAULT.CRG"));
    EXPECT_TRUE(crg_absent("CT-1 absent", "OP.CRG"));
    PLAIN("ct1b");
    ASSERT_TRUE(crg_put("DEFAULT.CRG", NULL, 0));
    EXPECT_TRUE(transfer("CT-1 count 0", 50, s_op, s_def));
    EXPECT_TRUE(crg_empty("CT-1 count 0", "DEFAULT.CRG"));
    EXPECT_TRUE(crg_absent("CT-1 count 0", "OP.CRG"));
}

// CT-2 (CP_245 F-1, F-2; GD:PD-81): [A 10 @ 5] at 100 %, to holding [Z]: to [Z, A 10], from the
// empty cargo file.
UTEST(parley, CT_2_one_record)
{
    PLAIN("ct2");
    static const Crg from[1] = {{"A", 10, 5}};
    static const Crg to[2] = {{"Z", 44, 60}, {"A", 10, 5}};
    ASSERT_TRUE(CRG_PUT("DEFAULT.CRG", from) && CRG_PUT("OP.CRG", H_Z));
    EXPECT_TRUE(transfer("CT-2", 100, s_op, s_def));
    EXPECT_TRUE(CRG_IS("CT-2", "OP.CRG", to));
    EXPECT_TRUE(crg_empty("CT-2", "DEFAULT.CRG"));
}

// CT-3 (CP_245 F-1; GD:PD-45, RL-1): [A 100 @ 300, B 50 @ 200, C 70 @ 0, D 40 @ 100, E 0 @ 900] at
// 50 % (quota 130): to [A 100, B 30] (the original B 50), from [B 20, C 70, D 40]; E never picked
// (amount 0 at the top price) and dropped; C (price 0) never moves.
UTEST(parley, CT_3_last_record)
{
    PLAIN("ct3");
    EXPECT_TRUE(ct_row("CT-3", 50, H_CT3, COUNT(H_CT3), H_CT3_TO, COUNT(H_CT3_TO), H_CT3_LEFT,
                       COUNT(H_CT3_LEFT)));
}

// CT-4 (CP_245 F-1, F-2; GD:PD-81): [P1 10 @ 5, P2 20 @ 7, P3 30 @ 9] at 100 % (the top price
// last): to [P3, P2, P1 10] (P1 exactly its amount), from the empty file (the original: absent).
UTEST(parley, CT_4_all_moved)
{
    PLAIN("ct4");
    static const Crg from[3] = {{"P1", 10, 5}, {"P2", 20, 7}, {"P3", 30, 9}};
    static const Crg to[3] = {{"P3", 30, 9}, {"P2", 20, 7}, {"P1", 10, 5}};
    EXPECT_TRUE(ct_row("CT-4", 100, from, 3, to, 3, NULL, 0));
}

// CT-5 (CP_245 F-1, F-10): [T1 5 @ 50, T2 5 @ 50] at 50 %: to [T1 5], from [T2 5] (the first of
// equal prices).
UTEST(parley, CT_5_equal_prices)
{
    PLAIN("ct5");
    static const Crg from[2] = {{"T1", 5, 50}, {"T2", 5, 50}};
    static const Crg to[1] = {{"T1", 5, 50}};
    static const Crg left[1] = {{"T2", 5, 50}};
    EXPECT_TRUE(ct_row("CT-5", 50, from, 2, to, 1, left, 1));
}

// CT-6 (CP_245 F-1): [N 10 @ -5, Q 10 @ 1] at 100 %: to [Q 10], from [N 10] (quota 10 left, no
// pick: a price below 0 never moves).
UTEST(parley, CT_6_negative_price)
{
    PLAIN("ct6");
    static const Crg from[2] = {{"N", 10, -5}, {"Q", 10, 1}};
    static const Crg to[1] = {{"Q", 10, 1}};
    static const Crg left[1] = {{"N", 10, -5}};
    EXPECT_TRUE(ct_row("CT-6", 100, from, 2, to, 1, left, 1));
}

// CT-7 (CP_245 F-1, F-2; GD:PD-81, TA:§4.7): [R 0 @ 10, S 7 @ 3] at 0 %: to absent, from [S 7] (R
// dropped); [R 0 @ 10] at 0 %: to absent, from the empty file (no append, nothing moved); [S 99 @
// 3] at 1 % (quota 0): from [S 99]; [S 100 @ 3] at 1 % (quota 1): to [S 1], from [S 99].
UTEST(parley, CT_7_quota_edges)
{
    static const Crg rs[2] = {{"R", 0, 10}, {"S", 7, 3}};
    static const Crg s7[1] = {{"S", 7, 3}};
    static const Crg s99[1] = {{"S", 99, 3}};
    static const Crg s100[1] = {{"S", 100, 3}};
    static const Crg s1[1] = {{"S", 1, 3}};
    PLAIN("ct7a");
    EXPECT_TRUE(ct_row("CT-7 R S", 0, rs, 2, NULL, 0, s7, 1));
    PLAIN("ct7b");
    EXPECT_TRUE(ct_row("CT-7 R", 0, rs, 1, NULL, 0, NULL, 0));
    PLAIN("ct7c");
    EXPECT_TRUE(ct_row("CT-7 99", 1, s99, 1, NULL, 0, s99, 1));
    PLAIN("ct7d");
    EXPECT_TRUE(ct_row("CT-7 100", 1, s100, 1, s1, 1, s99, 1));
}

// CT-8 (CP_245 F-1, F-8): [H1 60000 @ 3, H2 60000 @ 2, H3 60000 @ 1] at 50 % (total 180000 past
// 16 bits, quota 90000): to [H1 60000, H2 30000], from [H2 30000, H3 60000].
UTEST(parley, CT_8_wide_total)
{
    PLAIN("ct8");
    static const Crg from[3] = {{"H1", 60000, 3}, {"H2", 60000, 2}, {"H3", 60000, 1}};
    static const Crg to[2] = {{"H1", 60000, 3}, {"H2", 30000, 2}};
    static const Crg left[2] = {{"H2", 30000, 2}, {"H3", 60000, 1}};
    EXPECT_TRUE(ct_row("CT-8", 50, from, 3, to, 2, left, 2));
}

// CT-9 (CP_245 F-1): [X 99 @ 9, Y 1 @ 1] at 100 %: to [X 99, Y 1], from the empty file; [X 101 @
// 9, Y 99 @ 1] at 50 % (quota 100): to [X 100], from [X 1, Y 99].
UTEST(parley, CT_9_quota_against_amount)
{
    static const Crg a[2] = {{"X", 99, 9}, {"Y", 1, 1}};
    static const Crg b[2] = {{"X", 101, 9}, {"Y", 99, 1}};
    static const Crg b_to[1] = {{"X", 100, 9}};
    static const Crg b_left[2] = {{"X", 1, 9}, {"Y", 99, 1}};
    PLAIN("ct9a");
    EXPECT_TRUE(ct_row("CT-9 100", 100, a, 2, a, 2, NULL, 0));
    PLAIN("ct9b");
    EXPECT_TRUE(ct_row("CT-9 50", 50, b, 2, b_to, 1, b_left, 2));
}

// CT-10 (CP_245 F-1, F-7 (e), R-3): 330 records of 65535, prices 1-330, at 100 %: the product's low
// 32 bits are negative, so the quota is below 0: to absent, from rewritten byte for byte.
UTEST(parley, CT_10_product_wraps)
{
    enum { MANY = 330 };
    static char names[MANY][8];
    static Crg many[MANY];
    for (int i = 0; i < MANY; i++) {
        snprintf(names[i], sizeof names[i], "K%03d", i);
        many[i].name = names[i];
        many[i].amount = 65535;
        many[i].price = i + 1;
    }
    PLAIN("ct10");
    EXPECT_TRUE(ct_row("CT-10", 100, many, MANY, NULL, 0, many, MANY));
}

// [DR-1.0.1 #248] CT-12 (CP_248 D-6; CP_245 F-3 at full width, GD:PD-76): 706 records of amount 1
// and price 1 but record 705 of amount 50 and price 9, at 6 % (total 755, quota 45): the pick lies
// past 704 lines, so C4's load reads it now: OP.CRG [R705 45], DEFAULT.CRG all 706 with R705 at 5.
UTEST(parley, CT_12_past_704)
{
    enum { MANY = 706, PICK = 705 };
    static char names[MANY][8];
    static Crg many[MANY];
    static Crg left[MANY];
    for (int i = 0; i < MANY; i++) {
        snprintf(names[i], sizeof names[i], "R%03d", i);
        many[i].name = names[i];
        many[i].amount = i == PICK ? 50 : 1;
        many[i].price = i == PICK ? 9 : 1;
        left[i] = many[i];
    }
    left[PICK].amount = 5;
    const Crg to[1] = {{names[PICK], 45, 9}};
    PLAIN("ct12");
    EXPECT_TRUE(ct_row("CT-12", 6, many, MANY, to, 1, left, MANY));
}

// [DR-1.0.1 #259] CT-13 (CP_259 §4; GD:PD-82, TA:§4.7): OP.CRG of n stamped lines ("T%05d", amount
// and price i + 1) meets cargo_file_append's stop: (a) [A 10 @ 9, B 30 @ 0] at 100 %, n 32,766:
// OP.CRG the n lines and [A 10 @ 9]; (b) n 32,767: OP.CRG as it was; DEFAULT.CRG [B 30 @ 0] in
// both; (c) [A 100 @ 9] at 50 %, n 32,766: OP.CRG the n lines and [A 50 @ 9]; (d) n 32,767: OP.CRG
// as it was; DEFAULT.CRG [A 50 @ 9] in both.
UTEST(parley, CT_13_append_stop)
{
    enum { MOST = 32767 };
    static char names[MOST][8];
    static Crg lines[MOST];
    for (int i = 0; i < MOST; i++) {
        snprintf(names[i], sizeof names[i], "T%05d", i);
        lines[i].name = names[i];
        lines[i].amount = (uint16_t)(i + 1);
        lines[i].price = i + 1;
    }
    static const Crg whole[2] = {{"A", 10, 9}, {"B", 30, 0}};
    static const Crg whole_left[1] = {{"B", 30, 0}};
    static const Crg part[1] = {{"A", 100, 9}};
    static const Crg part_left[1] = {{"A", 50, 9}};
    static const struct {
        const char *row, *leaf;
        int n;
        int16_t pct;
        const Crg *from;
        size_t nf;
        Crg moved;
        const Crg *left;
    } rows[4] = {
        {"CT-13 a", "ct13a", MOST - 1, 100, whole, 2, {"A", 10, 9}, whole_left},
        {"CT-13 b", "ct13b", MOST, 100, whole, 2, {"A", 10, 9}, whole_left},
        {"CT-13 c", "ct13c", MOST - 1, 50, part, 1, {"A", 50, 9}, part_left},
        {"CT-13 d", "ct13d", MOST, 50, part, 1, {"A", 50, 9}, part_left},
    };
    for (size_t k = 0; k < COUNT(rows); k++) {
        PLAIN(rows[k].leaf);
        size_t n = (size_t)rows[k].n;
        ASSERT_TRUE(crg_put("OP.CRG", lines, n));
        ASSERT_TRUE(crg_put("DEFAULT.CRG", rows[k].from, rows[k].nf));
        EXPECT_TRUE(transfer(rows[k].row, rows[k].pct, s_op, s_def));
        if (n < MOST) {
            Crg keep = lines[n];
            lines[n] = rows[k].moved;
            EXPECT_TRUE(crg_is(rows[k].row, "OP.CRG", lines, n + 1));
            lines[n] = keep;
        } else {
            EXPECT_TRUE(crg_is(rows[k].row, "OP.CRG", lines, n));
        }
        EXPECT_TRUE(crg_is(rows[k].row, "DEFAULT.CRG", rows[k].left, 1));
    }
}

// The plain haggle start (CP_245 §4): captain gold 100000, enemy_gold 500.
#define HAGGLE_START(leaf)                                                                         \
    do {                                                                                           \
        PLAIN(leaf);                                                                               \
        g_party.crew[0].gold = 100000;                                                             \
        g_world.enemy_crew.enemy_gold = 500;                                                       \
    } while (0)

// The observed plain start of the AGREED rows: the plain start with time_seen as its observer and
// pressing on (each box answered by Enter), captain gold 100000, enemy_gold 500.
static bool tribute_start(const char *leaf)
{
    if (!engine_start(time_seen) || !screen_ready() || !place(leaf) || !crw_put(0, 2 + REC)) {
        return false;
    }
    acts_clear();
    pressing = true;
    opened = true;
    fight_base();
    chain = chain_make(5);
    memset(actions, 0x77, sizeof actions);
    st_preset();
    g_party.crew[0].gold = 100000;
    g_world.enemy_crew.enemy_gold = 500;
    return true;
}

#define TRIBUTE_START(leaf) ASSERT_TRUE(tribute_start(leaf))

static void st_set(uint8_t mode, int16_t choice, int8_t gold, int8_t cargo)
{
    st.mode = mode;
    st.choice = choice;
    st.gold_pct = gold;
    st.cargo_pct = cargo;
}

// A haggle (pay or take) from seed.
static int16_t haggle(bool pay_side, uint32_t seed)
{
    g_rand.seed = seed;
    log_n = 0;
    g_rec_n = 0; // [DR-1.0.1 #375]
    live0 = mem_test_live();
    return pay_side ? tribute_pay_haggle(chain, actions, &st)
                    : tribute_take_haggle(chain, actions, &st);
}

// AGREED: choice -100 with the shares, on SEED.
static int16_t agreed(bool pay_side, int8_t gold, int8_t cargo)
{
    st.choice = -100;
    st.gold_pct = gold;
    st.cargo_pct = cargo;
    return haggle(pay_side, SEED);
}

// The words a haggle says (CP_245 F-3, F-4, F-9): pay's demand or take's offer by mode (0 gold, 1
// gold and cargo, 2 all), from g and the cargo share.
static char said_buf[128];

static const char *demand(int mode, long g, int cargo)
{
    if (mode == 0) {
        snprintf(said_buf, sizeof said_buf, "I WANT %ld OF YOUR GOLD.", g);
    } else if (mode == 1) {
        snprintf(said_buf, sizeof said_buf, "I WANT %ld GOLD AND %d PERCENT OF YOUR CARGO.", g,
                 cargo);
    } else {
        snprintf(said_buf, sizeof said_buf, "I WANT ALL YOUR GOLD AND CARGO!");
    }
    return said_buf;
}

static const char *offer(int mode, long g, int cargo)
{
    if (mode == 0) {
        snprintf(said_buf, sizeof said_buf, "I 'LL GIVE YOU %ld GOLD.", g);
    } else if (mode == 1) {
        snprintf(said_buf, sizeof said_buf, "I 'LL GIVE YOU %ld GOLD AND %d PERCENT OF MY CARGO.",
                 g, cargo);
    } else {
        snprintf(said_buf, sizeof said_buf, "I'LL GIVE YOU ALL MY GOLD AND CARGO!");
    }
    return said_buf;
}

// After a haggling round: the return, the stream after exactly draws, the World (want_w), the
// words (text's last page), menu 1 (pay) or 2 (take) with their actions for 0, menu 7 (actions
// 77h) for 1, parley_mode the state's mode (AD-10), no hook, no box, no block left.
static bool haggled_is(const char *row, int16_t ret, int16_t want_ret, uint32_t seed, int draws,
                       bool pay_side, const char *text)
{
    bool ok = ret == want_ret;
    if (!ok) {
        fprintf(stderr, "%s: returned %d, want %d\n", row, ret, want_ret);
    }
    ok = stream_is(row, seed, draws) && ok;
    ok = world_is(row) && ok;
    ok = said_text(row, tgt->bits, text) && ok;
    if (want_ret != 0) {
        ok = choices_in(row, tgt->bits, NULL, 0, 0) && actions_77(0) && ok;
    } else {
        ok = choices_in(row, tgt->bits, pay_side ? T_PAY : T_TAKE, 4, 4) &&
             actions_are(ACT_HAGGLE, 4) && ok;
    }
    if (g_sf3.parley_mode != (int16_t)st.mode) {
        fprintf(stderr, "%s: parley_mode %d, mode %u\n", row, g_sf3.parley_mode, st.mode);
        ok = false;
    }
    if (log_n != 0 || mem_test_live() != live0) {
        fprintf(stderr, "%s: log %zu, blocks %zu -> %zu\n", row, log_n, live0, mem_test_live());
        ok = false;
    }
    return ok;
}

// After an AGREED: 1, the words, menu 7 (actions 77h), the stream after draws, the World (want_w),
// no mode stored (the state's mode as it was, parley_mode -1), no block left.
static bool agreed_mode_is(const char *row, int16_t ret, const char *text, uint32_t seed, int draws,
                           uint8_t mode)
{
    bool ok = ret == 1;
    if (!ok) {
        fprintf(stderr, "%s: returned %d, want 1\n", row, ret);
    }
    ok = said(row, text) && ok;
    ok = choices_in(row, tgt->bits, NULL, 0, 0) && actions_77(0) && ok;
    ok = stream_is(row, seed, draws) && ok;
    ok = world_is(row) && ok;
    if (g_sf3.parley_mode != -1 || st.mode != mode || mem_test_live() != live0) {
        fprintf(stderr, "%s: parley_mode %d, mode %u, blocks %zu -> %zu\n", row, g_sf3.parley_mode,
                st.mode, live0, mem_test_live());
        ok = false;
    }
    return ok;
}

// The same with the preset mode EEh.
static bool agreed_is(const char *row, int16_t ret, const char *text, uint32_t seed, int draws)
{
    return agreed_mode_is(row, ret, text, seed, draws, 0xEE);
}

static const char *const BOX_MOVED[1] = {"box: CARGO TRANSFERED"};
static const char *const BOX_NONE[1] = {"box: ENEMY HAS NO CARGO"};

// PA-1 (CP_245 F-3, F-10; GD:PD-45, RL-1): pay, choice -100, gold_pct 37, cargo_pct 50, OP.CRG
// [O1], DEFAULT.CRG CT-3's: menu 7 and "THANK YOU.", intent 0, tactic 4, captain 63000, enemy_gold
// 37500, "box: CARGO TRANSFERED", OP.CRG [O1, A 100, B 30], DEFAULT.CRG [B 20, C 70, D 40], 1, no
// draw, the state and parley_mode -1 kept.
UTEST(parley, PA_1_agreed)
{
    TRIBUTE_START("pa1");
    ASSERT_TRUE(CRG_PUT("OP.CRG", H_O1) && CRG_PUT("DEFAULT.CRG", H_CT3));
    g_world.game.enemy_intent = 3;
    want_now();
    want_w.game.enemy_intent = 0;
    want_w.game.enemy_tactic = 4;
    want_w.enemy_crew.enemy_gold = 37500;
    int16_t ret = agreed(true, 37, 50);
    EXPECT_TRUE(LOG_IS("PA-1", BOX_MOVED));
    EXPECT_TRUE(agreed_is("PA-1", ret, "THANK YOU.", SEED, 0));
    EXPECT_EQ(N(63000), N(g_party.crew[0].gold));
    EXPECT_TRUE(st_is("PA-1", 0xEE, -100, 37, 50));
    static const Crg op[3] = {{"O1", 33, 70}, {"A", 100, 300}, {"B", 30, 200}};
    EXPECT_TRUE(CRG_IS("PA-1", "OP.CRG", op));
    EXPECT_TRUE(CRG_IS("PA-1", "DEFAULT.CRG", H_CT3_LEFT));
}

// PA-2 (CP_245 F-3, F-7 (d), F-10; GD:RL-1): choice -1, OP.CRG absent / of count 0 / of 0 bytes,
// mode 0 (a gold-only demand): "box: ENEMY HAS NO CARGO", and our cargo still moves: OP.CRG [A
// 100, B 30] each time (the appends make it, count it from 0, or count it from the zeroed word),
// DEFAULT.CRG [B 20, C 70, D 40]; captain 90000, enemy_gold 10500.
UTEST(parley, PA_2_no_enemy_cargo)
{
    static const char *const leaves[3] = {"pa2a", "pa2b", "pa2c"};
    for (int r = 0; r < 3; r++) {
        TRIBUTE_START(leaves[r]);
        ASSERT_TRUE(CRG_PUT("DEFAULT.CRG", H_CT3));
        if (r == 1) {
            ASSERT_TRUE(crg_put("OP.CRG", NULL, 0));
        } else if (r == 2) {
            static const uint8_t none[1] = {0};
            ASSERT_TRUE(put(cur, "OP.CRG", none, 0));
        }
        st.mode = 0;
        want_now();
        want_w.game.enemy_tactic = 4;
        want_w.enemy_crew.enemy_gold = 10500;
        st.choice = -1;
        st.gold_pct = 10;
        st.cargo_pct = 50;
        int16_t ret = haggle(true, SEED);
        char row[16];
        snprintf(row, sizeof row, "PA-2 %d", r);
        EXPECT_TRUE(LOG_IS(row, BOX_NONE));
        EXPECT_TRUE(agreed_mode_is(row, ret, "THANK YOU.", SEED, 0, 0));
        EXPECT_EQ(N(90000), N(g_party.crew[0].gold));
        EXPECT_TRUE(CRG_IS(row, "OP.CRG", H_CT3_TO));
        EXPECT_TRUE(CRG_IS(row, "DEFAULT.CRG", H_CT3_LEFT));
    }
}

// PA-3 (CP_245 F-8, R-7): captain gold 30000000, gold_pct 100, cargo_pct 0, no files: g is the
// product's low 32 bits over 100, -12949672: captain 42949672, enemy_gold -12949172; "box: ENEMY
// HAS NO CARGO"; no file made.
UTEST(parley, PA_3_gold_width)
{
    TRIBUTE_START("pa3");
    g_party.crew[0].gold = 30000000;
    want_now();
    want_w.game.enemy_tactic = 4;
    want_w.enemy_crew.enemy_gold = -12949172;
    int16_t ret = agreed(true, 100, 0);
    EXPECT_TRUE(LOG_IS("PA-3", BOX_NONE));
    EXPECT_TRUE(agreed_is("PA-3", ret, "THANK YOU.", SEED, 0));
    EXPECT_EQ(N(42949672), N(g_party.crew[0].gold));
    EXPECT_TRUE(crg_absent("PA-3", "OP.CRG"));
    EXPECT_TRUE(crg_absent("PA-3", "DEFAULT.CRG"));
}

// EH-1-EH-3 (CP_245 F-2; GD:PD-81, AC-32; TA:§10 T-5.3): pay AGREED, DEFAULT.CRG the EH hold,
// OP.CRG [O1]. At cargo_pct 100: OP.CRG [O1, L3 10, L1 30, L2 20], DEFAULT.CRG the empty file (the
// original: deleted). EH-3, after it: AGREED again (cargo_pct 100, gold_pct 10): DEFAULT.CRG still
// empty and OP.CRG as before, byte for byte (no cargo moves), "box: CARGO TRANSFERED" (OP.CRG's
// count 4: F-10), captain 90000, enemy_gold 10500, no draw. EH-2: cargo_pct 70 (quota 42): OP.CRG
// [O1, L3 10, L1 30, L2 2] (GD:PD-45), DEFAULT.CRG count 1 [L2 18], the original's appended file.
UTEST(parley, EH_1_3_pay_empties)
{
    static const Crg op_all[4] = {{"O1", 33, 70}, {"L3", 10, 90}, {"L1", 30, 40}, {"L2", 20, 5}};
    TRIBUTE_START("eh1");
    ASSERT_TRUE(CRG_PUT("DEFAULT.CRG", H_EH) && CRG_PUT("OP.CRG", H_O1));
    want_now();
    want_w.game.enemy_tactic = 4;
    int16_t ret = agreed(true, 0, 100);
    EXPECT_TRUE(LOG_IS("EH-1", BOX_MOVED));
    EXPECT_TRUE(agreed_is("EH-1", ret, "THANK YOU.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-1", "OP.CRG", op_all));
    EXPECT_TRUE(crg_empty("EH-1", "DEFAULT.CRG"));
    EXPECT_EQ(N(100000), N(g_party.crew[0].gold));

    want_now();
    want_w.enemy_crew.enemy_gold = 10500;
    ret = agreed(true, 10, 100);
    EXPECT_TRUE(LOG_IS("EH-3", BOX_MOVED));
    EXPECT_TRUE(agreed_is("EH-3", ret, "THANK YOU.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-3", "OP.CRG", op_all));
    EXPECT_TRUE(crg_empty("EH-3", "DEFAULT.CRG"));
    EXPECT_EQ(N(90000), N(g_party.crew[0].gold));

    TRIBUTE_START("eh2");
    ASSERT_TRUE(CRG_PUT("DEFAULT.CRG", H_EH) && CRG_PUT("OP.CRG", H_O1));
    want_now();
    want_w.game.enemy_tactic = 4;
    ret = agreed(true, 0, 70);
    static const Crg op_70[4] = {{"O1", 33, 70}, {"L3", 10, 90}, {"L1", 30, 40}, {"L2", 2, 5}};
    static const Crg def_70[1] = {{"L2", 18, 5}};
    EXPECT_TRUE(agreed_is("EH-2", ret, "THANK YOU.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-2", "OP.CRG", op_70));
    EXPECT_TRUE(CRG_IS("EH-2", "DEFAULT.CRG", def_70));
}

// EH-4, EH-5 (CP_245 F-2, F-4; GD:PD-81, AC-32): take AGREED, OP.CRG the EH hold, DEFAULT.CRG [Z],
// gold_pct 0. At cargo_pct 100: DEFAULT.CRG [Z, L3 10, L1 30, L2 20], OP.CRG the empty file; then
// AGREED again: both files byte for byte as after the first, the award run twice (prestige 7, 5,
// 3), no draw. EH-5: cargo_pct 67 (quota 40): DEFAULT.CRG [Z, L3 10, L1 30], OP.CRG count 1 [L2
// 20] (L1's amount 0 dropped).
UTEST(parley, EH_4_5_take_empties)
{
    static const Crg def_all[4] = {{"Z", 44, 60}, {"L3", 10, 90}, {"L1", 30, 40}, {"L2", 20, 5}};
    TRIBUTE_START("eh4");
    ASSERT_TRUE(CRG_PUT("OP.CRG", H_EH) && CRG_PUT("DEFAULT.CRG", H_Z));
    g_party.crew[0].prestige = 7;
    want_now();
    want_w.game.enemy_tactic = 4;
    want_w.dgroup.travel_song = 1;
    int16_t ret = agreed(false, 0, 100);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(agreed_is("EH-4", ret, "BYE.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-4", "DEFAULT.CRG", def_all));
    EXPECT_TRUE(crg_empty("EH-4", "OP.CRG"));
    EXPECT_EQ(N(5), N(g_party.crew[0].prestige));
    ret = agreed(false, 0, 100);
    EXPECT_TRUE(agreed_is("EH-4 again", ret, "BYE.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-4 again", "DEFAULT.CRG", def_all));
    EXPECT_TRUE(crg_empty("EH-4 again", "OP.CRG"));
    EXPECT_EQ(N(3), N(g_party.crew[0].prestige));
    EXPECT_EQ(N(100000), N(g_party.crew[0].gold));

    TRIBUTE_START("eh5");
    ASSERT_TRUE(CRG_PUT("OP.CRG", H_EH) && CRG_PUT("DEFAULT.CRG", H_Z));
    want_now();
    want_w.game.enemy_tactic = 4;
    want_w.dgroup.travel_song = 1;
    ret = agreed(false, 0, 67);
    static const Crg def_67[3] = {{"Z", 44, 60}, {"L3", 10, 90}, {"L1", 30, 40}};
    static const Crg op_67[1] = {{"L2", 20, 5}};
    EXPECT_TRUE(agreed_is("EH-5", ret, "BYE.", SEED, 0));
    EXPECT_TRUE(CRG_IS("EH-5", "DEFAULT.CRG", def_67));
    EXPECT_TRUE(CRG_IS("EH-5", "OP.CRG", op_67));
}

// TG-1 (CP_245 F-4, F-10; GD:PD-45, RL-1): take, choice -100, gold_pct 50, cargo_pct 50, OP.CRG
// CT-3's, DEFAULT.CRG [Z], hostility 65, morale 0, our hull 30 and the enemy's 10: menu 7 and
// "BYE.", intent 0, tactic 4, g 250 (enemy_gold's): captain 100250, enemy_gold 250, DEFAULT.CRG
// [Z, A 100, B 30], OP.CRG [B 20, C 70, D 40], award 3 (xp - 20, prestige - 2), travel_song 1, 1,
// no draw, no box.
UTEST(parley, TG_1_agreed)
{
    TRIBUTE_START("tg1");
    ASSERT_TRUE(CRG_PUT("OP.CRG", H_CT3) && CRG_PUT("DEFAULT.CRG", H_Z));
    g_world.game.hostility = 65;
    g_world.game.ship.hull = 30;
    g_world.game.enemy.hull = 10;
    g_world.game.enemy_intent = 3;
    g_party.crew[0].xp = 5000;
    g_party.crew[0].prestige = 7;
    want_now();
    want_w.game.enemy_intent = 0;
    want_w.game.enemy_tactic = 4;
    want_w.dgroup.travel_song = 1;
    want_w.enemy_crew.enemy_gold = 250;
    int16_t ret = agreed(false, 50, 50);
    EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(agreed_is("TG-1", ret, "BYE.", SEED, 0));
    EXPECT_EQ(N(100250), N(g_party.crew[0].gold));
    EXPECT_EQ(N(4980), N(g_party.crew[0].xp));
    EXPECT_EQ(N(5), N(g_party.crew[0].prestige));
    static const Crg def[3] = {{"Z", 44, 60}, {"A", 100, 300}, {"B", 30, 200}};
    EXPECT_TRUE(CRG_IS("TG-1", "DEFAULT.CRG", def));
    EXPECT_TRUE(CRG_IS("TG-1", "OP.CRG", H_CT3_LEFT));
}

// TG-2 (CP_245 F-4): choice -1, gold_pct 50: enemy_gold 10000 (g 5000): no draw, 5000 moved;
// 10002 (g 5001) with d 29: one draw, 2500; with d 30: one draw, 5001. No file.
UTEST(parley, TG_2_halving)
{
    struct {
        int32_t enemy;
        int d;
        int32_t g;
    } rows[3] = {{10000, -1, 5000}, {10002, 29, 2500}, {10002, 30, 5001}};
    for (int r = 0; r < 3; r++) {
        TRIBUTE_START("tg2");
        g_world.enemy_crew.enemy_gold = rows[r].enemy;
        const Roll want[1] = {{1, 100, rows[r].d, rows[r].d}};
        uint32_t seed = rows[r].d < 0 ? (uint32_t)SEED : SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        want_w.game.enemy_tactic = 4;
        want_w.dgroup.travel_song = 1;
        want_w.enemy_crew.enemy_gold = rows[r].enemy - rows[r].g;
        st_set(0xEE, -1, 50, 50);
        int16_t ret = haggle(false, seed);
        EXPECT_STREQ("stop", rec_text()); // [DR-1.0.1 #375]
        char row[16];
        snprintf(row, sizeof row, "TG-2 %d", r);
        EXPECT_TRUE(agreed_is(row, ret, "BYE.", seed, rows[r].d < 0 ? 0 : 1));
        EXPECT_EQ(N(100000 + rows[r].g), N(g_party.crew[0].gold));
        EXPECT_TRUE(crg_absent(row, "DEFAULT.CRG"));
    }
}

// TG-3 (CP_245 F-4): hostility 66, travel_song 1: award 2 (xp + 500 + 1000, prestige + 1), the
// song kept.
UTEST(parley, TG_3_hostile_award)
{
    TRIBUTE_START("tg3");
    g_world.game.hostility = 66;
    g_world.dgroup.travel_song = 1;
    g_party.crew[0].xp = 5000;
    g_party.crew[0].prestige = 7;
    want_now();
    want_w.game.enemy_tactic = 4;
    want_w.enemy_crew.enemy_gold = 250;
    int16_t ret = agreed(false, 50, 0);
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #375]
    EXPECT_TRUE(agreed_is("TG-3", ret, "BYE.", SEED, 0));
    EXPECT_EQ(N(6500), N(g_party.crew[0].xp));
    EXPECT_EQ(N(8), N(g_party.crew[0].prestige));
}

// PH-1 (CP_245 F-3): pay, st {0, 10, 3, 3}, d 56 (k 0) with roll(20)s 11, 4, 4 and 9, 2, 2: choice
// and both shares -1 -> 0 each / 1, 1, 1; roll(50) below 15: mode 0, "I WANT <g> OF YOUR GOLD."
// from the nudged share, menu 1, 0, 5 draws. d 57 (k 1) with a d100 below 50: the shares plus
// their rolls, choice kept, 5 draws.
UTEST(parley, PH_1_k0)
{
    static const int rolls[2][3] = {{11, 4, 4}, {9, 2, 2}};
    for (int r = 0; r < 2; r++) {
        HAGGLE_START("ph1");
        st_set(0, 10, 3, 3);
        const Roll want[5] = {{1, 100, 56, 56},
                              {2, 20, rolls[r][0], rolls[r][0]},
                              {3, 20, rolls[r][1], rolls[r][1]},
                              {4, 20, rolls[r][2], rolls[r][2]},
                              {5, 50, 0, 14}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        int16_t ret = haggle(true, seed);
        int v = r;
        char row[16];
        snprintf(row, sizeof row, "PH-1 %d", r);
        EXPECT_TRUE(st_is(row, 0, (int16_t)v, (int8_t)v, (int8_t)v));
        EXPECT_TRUE(haggled_is(row, ret, 0, seed, 5, true, demand(0, 1000L * v, 0)));
    }
    HAGGLE_START("ph1b");
    st_set(0, 10, 3, 3);
    const Roll want[3] = {{1, 100, 57, 57}, {2, 100, 0, 49}, {5, 50, 0, 14}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    want_now();
    int16_t ret = haggle(true, seed);
    int a = (int)roll_at(seed, 3, 20);
    int b = (int)roll_at(seed, 4, 20);
    EXPECT_TRUE(st_is("PH-1 k 1", 0, 10, (int8_t)(3 + a), (int8_t)(3 + b)));
    EXPECT_TRUE(haggled_is("PH-1 k 1", ret, 0, seed, 5, true, demand(0, 1000L * (3 + a), 0)));
}

// PH-2 (CP_245 F-3): k 1 (choice 0, d 67 or more): d' 49 adds 5 and 5 to 94 / 96: 99 and 100 (101
// cut); d' 50 takes 5 and 5 from 4 / 6: 0 (-1 cut) and 1. Mode 0, menu 1, 5 draws.
UTEST(parley, PH_2_k1)
{
    struct {
        int d2;
        int8_t gold, cargo, gold_after, cargo_after;
    } rows[2] = {{49, 94, 96, 99, 100}, {50, 4, 6, 0, 1}};
    for (int r = 0; r < 2; r++) {
        HAGGLE_START("ph2");
        st_set(0, 0, rows[r].gold, rows[r].cargo);
        const Roll want[5] = {{1, 100, 67, 99},
                              {2, 100, rows[r].d2, rows[r].d2},
                              {3, 20, 5, 5},
                              {4, 20, 5, 5},
                              {5, 50, 0, 24}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        int16_t ret = haggle(true, seed);
        char row[16];
        snprintf(row, sizeof row, "PH-2 %d", r);
        EXPECT_TRUE(st_is(row, 0, 0, rows[r].gold_after, rows[r].cargo_after));
        EXPECT_TRUE(
            haggled_is(row, ret, 0, seed, 5, true, demand(0, 1000L * rows[r].gold_after, 0)));
    }
}

// The FOOL, DIE! row's World: tactic 0, hostility + the roll(10) of draw i (CP_245 F-3, F-4).
static void threat_want(uint32_t seed, int i)
{
    want_w.game.enemy_tactic = 0;
    want_w.game.hostility = (int16_t)(want_w.game.hostility + roll_at(seed, i, 10));
}

// PH-3 (CP_245 F-3, F-5): morale 21, so mode 3 is FOOL, DIE! (menu 7, hostility + roll(10),
// tactic 0, 1, 6 draws) and keeps the nudges. choice 50, d 83 (k 1, a d100 below 50): {3, 50, 10 +
// a, 20 + b}; d 84 (k 2) with a roll(20) of 6 and pcts 98, 99 plus 3 or more: {3, 56, 100, 100}
// (cut); choice 95 + 6: {3, 100 (cut), 10 + a, 20 + b}.
UTEST(parley, PH_3_k2)
{
    struct {
        int16_t choice;
        int d1;
        int8_t gold, cargo;
        bool k2;
    } rows[3] = {{50, 83, 10, 20, false}, {50, 84, 98, 99, true}, {95, 84, 10, 20, true}};
    for (int r = 0; r < 3; r++) {
        HAGGLE_START("ph3");
        g_world.game.enemy_morale = 21;
        st_set(0, rows[r].choice, rows[r].gold, rows[r].cargo);
        Roll want[5] = {{1, 100, rows[r].d1, rows[r].d1},
                        {2, 100, 0, 49},
                        {3, 20, 0, 19},
                        {4, 20, 0, 19},
                        {5, 50, 25, 49}};
        if (rows[r].k2) {
            want[1].k = 20;
            want[1].lo = 6;
            want[1].hi = 6;
            if (rows[r].gold > 90) {
                want[2].lo = 3;
                want[3].lo = 3;
                want[4].lo = 19;
            } else {
                want[4].lo = 0;
            }
        }
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        threat_want(seed, 6);
        int16_t ret = haggle(true, seed);
        int a = (int)roll_at(seed, 3, 20);
        int b = (int)roll_at(seed, 4, 20);
        int16_t choice = rows[r].k2 ? (int16_t)(rows[r].choice + 6) : rows[r].choice;
        int gold = rows[r].gold + a;
        int cargo = rows[r].cargo + b;
        char row[16];
        snprintf(row, sizeof row, "PH-3 %d", r);
        EXPECT_TRUE(st_is(row, 3, (int16_t)(choice > 100 ? 100 : choice),
                          (int8_t)(gold > 100 ? 100 : gold), (int8_t)(cargo > 100 ? 100 : cargo)));
        EXPECT_TRUE(haggled_is(row, ret, 1, seed, 6, true, "FOOL, DIE!"));
    }
}

// PH-4 (CP_245 F-3, F-5): choice 200 (crafted), morale 21: d 0 (k 2): choice 100 (cut), the
// shares plus their rolls, FOOL, DIE!, 6 draws; d 1 (k 3): nothing nudged, {3, 200, 30, 40}, 3
// draws.
UTEST(parley, PH_4_k3)
{
    for (int d = 0; d < 2; d++) {
        HAGGLE_START("ph4");
        g_world.game.enemy_morale = 21;
        st_set(0, 200, 30, 40);
        const Roll want[1] = {{1, 100, d, d}};
        uint32_t seed = SEED_OF(want);
        ASSERT_NE(N(0), N(seed));
        want_now();
        int draws = d == 0 ? 6 : 3;
        threat_want(seed, draws);
        int16_t ret = haggle(true, seed);
        char row[16];
        snprintf(row, sizeof row, "PH-4 %d", d);
        if (d == 0) {
            EXPECT_TRUE(st_is(row, 3, 100, (int8_t)(30 + roll_at(seed, 3, 20)),
                              (int8_t)(40 + roll_at(seed, 4, 20))));
        } else {
            EXPECT_TRUE(st_is(row, 3, 200, 30, 40));
        }
        EXPECT_TRUE(haggled_is(row, ret, 1, seed, draws, true, "FOOL, DIE!"));
    }
}

// A PM row (CP_245 F-3): pay, choice c, k 1 (a d100 that makes it) with its d100 50 or more (both
// shares, 50 and 60, less a roll(20)), roll(50) r50, morale: mode `mode` (2 and 3 at morale 20 or
// less: ALL, both 100), menu 1, 0, 5 draws; mode 3 at morale above 20: FOOL, DIE!, 6 draws.
static bool pm_row(const char *row, int16_t c, int r50, int16_t morale, uint8_t mode)
{
    if (!plain_start("pm", 0, 2 + REC)) {
        return false;
    }
    g_party.crew[0].gold = 100000;
    g_world.enemy_crew.enemy_gold = 500;
    g_world.game.enemy_morale = morale;
    st_set(0xEE, c, 50, 60);
    const Roll want[3] = {{1, 100, 67 - c < 0 ? 0 : 67 - c, 133 - c > 99 ? 99 : 133 - c},
                          {2, 100, 50, 99},
                          {5, 50, r50, r50}};
    uint32_t seed = SEED_OF(want);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", row);
        return false;
    }
    bool fool = mode == 3 && morale > 20;
    want_now();
    if (fool) {
        threat_want(seed, 6);
    }
    int16_t ret = haggle(true, seed);
    int gold = 50 - (int)roll_at(seed, 3, 20);
    int cargo = 60 - (int)roll_at(seed, 4, 20);
    bool all = mode >= 2 && !fool;
    bool ok = st_is(row, mode, c, (int8_t)(all ? 100 : gold), (int8_t)(all ? 100 : cargo));
    const char *text = fool ? "FOOL, DIE!" : demand(mode > 2 ? 2 : mode, 1000L * gold, cargo);
    return haggled_is(row, ret, fool ? 1 : 0, seed, fool ? 6 : 5, true, text) && ok;
}

// PM-1 (CP_245 F-3, F-6): sums 24 / 25, 49 / 50, 74 / 75: modes 0 / 1, 1 / 2, 2 / 3 (3 at morale
// 0 says ALL, mode 3 kept); parley_mode the mode.
UTEST(parley, PM_1_modes)
{
    EXPECT_TRUE(pm_row("PM-1 24", 0, 24, 0, 0));
    EXPECT_TRUE(pm_row("PM-1 25", 0, 25, 0, 1));
    EXPECT_TRUE(pm_row("PM-1 49", 0, 49, 0, 1));
    EXPECT_TRUE(pm_row("PM-1 50", 1, 49, 0, 2));
    EXPECT_TRUE(pm_row("PM-1 74", 25, 49, 0, 2));
    EXPECT_TRUE(pm_row("PM-1 75", 26, 49, 0, 3));
}

// PM-2 (CP_245 F-3, F-8): sums 99 / 100 (quotient 3 / 4): mode 3 both (4 cut).
UTEST(parley, PM_2_cut)
{
    EXPECT_TRUE(pm_row("PM-2 99", 50, 49, 0, 3));
    EXPECT_TRUE(pm_row("PM-2 100", 51, 49, 0, 3));
}

// PM-3 (CP_245 F-3, F-10): mode 3 at morale 20: ALL with mode 3, menu 1, 0; at 21: menu 7, "FOOL,
// DIE!", hostility + roll(10), tactic 0, 1, one more draw.
UTEST(parley, PM_3_threat)
{
    EXPECT_TRUE(pm_row("PM-3 20", 26, 49, 20, 3));
    EXPECT_TRUE(pm_row("PM-3 21", 26, 49, 21, 3));
}

// TH-1 (CP_245 F-4): take. roll(3) 0: choice 190 + 10 = 200, 191 + 10 = 201 cut to 200 (crafted,
// F-5), then mode 3 (cut) at morale 0: the gold offer, 3 draws; roll(3) 1: nothing, roll(75) below
// 40: mode 0, 2 draws; roll(3) 2: choice 10 - 11 and gold 3 - 4 cut to 0, cargo 30 less its roll,
// mode 0, 5 draws. Menu 2, 0.
UTEST(parley, TH_1_nudges)
{
    for (int r = 0; r < 4; r++) {
        HAGGLE_START("th1");
        Roll want[4] = {{1, 3, 0, 0}, {2, 20, 10, 10}, {0, 0, 0, 0}, {0, 0, 0, 0}};
        size_t nw = 2;
        int draws = 3;
        if (r < 2) {
            st_set(0xEE, (int16_t)(190 + r), 50, 60);
        } else if (r == 2) {
            st_set(0xEE, 10, 50, 60);
            want[0].lo = want[0].hi = 1;
            want[1] = (Roll){2, 75, 0, 39};
            draws = 2;
        } else {
            st_set(0xEE, 10, 3, 30);
            want[0].lo = want[0].hi = 2;
            want[1] = (Roll){2, 20, 11, 11};
            want[2] = (Roll){3, 20, 4, 4};
            want[3] = (Roll){5, 75, 0, 49};
            nw = 4;
            draws = 5;
        }
        uint32_t seed = seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        want_now();
        int16_t ret = haggle(false, seed);
        char row[16];
        snprintf(row, sizeof row, "TH-1 %d", r);
        if (r < 2) {
            EXPECT_TRUE(st_is(row, 3, 200, 50, 60));
            EXPECT_TRUE(haggled_is(row, ret, 0, seed, draws, false, offer(0, 50000, 0)));
        } else if (r == 2) {
            EXPECT_TRUE(st_is(row, 0, 10, 50, 60));
            EXPECT_TRUE(haggled_is(row, ret, 0, seed, draws, false, offer(0, 50000, 0)));
        } else {
            EXPECT_TRUE(st_is(row, 0, 0, 0, (int8_t)(30 - roll_at(seed, 4, 20))));
            EXPECT_TRUE(haggled_is(row, ret, 0, seed, draws, false, offer(0, 0, 0)));
        }
    }
}

// A TF row (CP_245 F-4): take, roll(3) 1, choice c, roll(75) r75, the mode-2 d100 d (-1: none),
// morale, captain gold 100000 and enemy_gold 777, shares 50 and 60: mode `mode`, the offer quoted
// from the captain's gold (50000: GD:RL-1), menu 2, 0, or GREEDY SWINE, DIE! (menu 7, hostility
// + roll(10), tactic 0, 1) for mode 3 at morale above 10; draws in all.
static bool tf_row(const char *row, int16_t c, int r75, int d, int16_t morale, uint8_t mode,
                   int draws)
{
    if (!plain_start("tf", 0, 2 + REC)) {
        return false;
    }
    g_party.crew[0].gold = 100000;
    g_world.enemy_crew.enemy_gold = 777;
    g_world.game.enemy_morale = morale;
    st_set(0xEE, c, 50, 60);
    const Roll want[3] = {{1, 3, 1, 1}, {2, 75, r75, r75}, {3, 100, d, d}};
    uint32_t seed = seed_for(want, d < 0 ? 2 : 3);
    if (seed == 0) {
        fprintf(stderr, "%s: no seed\n", row);
        return false;
    }
    bool greedy = mode == 3 && morale > 10;
    want_now();
    if (greedy) {
        threat_want(seed, draws);
    }
    int16_t ret = haggle(false, seed);
    bool ok = st_is(row, mode, c, (int8_t)(mode == 2 ? 100 : 50), (int8_t)(mode == 2 ? 100 : 60));
    const char *text = greedy ? "GREEDY SWINE, DIE!" : offer(mode == 3 ? 0 : mode, 50000, 60);
    return haggled_is(row, ret, greedy ? 1 : 0, seed, draws, false, text) && ok;
}

// TF-1 (CP_245 F-4, F-6, F-10): sums 49 / 50, 99 / 100 (morale -10, d 15): modes 0 / 1, 1 / 2.
UTEST(parley, TF_1_modes)
{
    EXPECT_TRUE(tf_row("TF-1 49", 0, 49, -1, -10, 0, 2));
    EXPECT_TRUE(tf_row("TF-1 50", 0, 50, -1, -10, 1, 2));
    EXPECT_TRUE(tf_row("TF-1 99", 25, 74, -1, -10, 1, 2));
    EXPECT_TRUE(tf_row("TF-1 100", 26, 74, 15, -10, 2, 3));
}

// TF-2 (CP_245 F-4): mode 2 at morale -9: mode 1, no draw; at -10 with d 14: 1; with d 15: 2, both
// shares 100 and ALL; one draw.
UTEST(parley, TF_2_all)
{
    EXPECT_TRUE(tf_row("TF-2 -9", 26, 74, -1, -9, 1, 2));
    EXPECT_TRUE(tf_row("TF-2 14", 26, 74, 14, -10, 1, 3));
    EXPECT_TRUE(tf_row("TF-2 15", 26, 74, 15, -10, 2, 3));
}

// TF-3 (CP_245 F-4, F-5): sums 149 / 150, 199 / 200 (crafted choices; morale -10, d 15 for the
// 2): modes 2 / 3, 3 / 3 (cut); mode 3 at morale -10 offers gold.
UTEST(parley, TF_3_cut)
{
    EXPECT_TRUE(tf_row("TF-3 149", 75, 74, 15, -10, 2, 3));
    EXPECT_TRUE(tf_row("TF-3 150", 76, 74, -1, -10, 3, 2));
    EXPECT_TRUE(tf_row("TF-3 199", 125, 74, -1, -10, 3, 2));
    EXPECT_TRUE(tf_row("TF-3 200", 126, 74, -1, -10, 3, 2));
}

// TF-4 (CP_245 F-4, F-10): mode 3 at morale 10: the gold offer, mode 3 kept, menu 2, 0; at 11:
// menu 7, "GREEDY SWINE, DIE!", hostility + roll(10), tactic 0, 1, one more draw.
UTEST(parley, TF_4_threat)
{
    EXPECT_TRUE(tf_row("TF-4 10", 76, 74, -1, 10, 3, 2));
    EXPECT_TRUE(tf_row("TF-4 11", 76, 74, -1, 11, 3, 3));
}
// ================================================================================= parley_run

// RU-1 (CP_243 F-4): dist 2001 (plain start): "TOO FAR AWAY TO HAIL." in 07h; tactic time the
// frame count; the timer resumed; no draw, the images kept, no chain, no hook, nothing drawn.
UTEST(parley, RU_1_too_far)
{
    PLAIN("ru1");
    uint8_t *img = block();
    g_sf3.enemy_ship_images[4] = img;
    g_world.dgroup.enemy_dist = 2001;
    g_world.dgroup.frame_count = 0x12345;
    g_world.game.enemy_tactic_time = 777;
    want_now();
    want_w.game.enemy_tactic_time = 0x12345;
    static uint8_t before[W * H];
    memcpy(before, tgt->bits, sizeof before);
    log_n = 0;
    parley_run();
    static const char *const want[1] = {"line: TOO FAR AWAY TO HAIL."};
    EXPECT_TRUE(LOG_IS("RU-1", want));
    EXPECT_TRUE(world_is("RU-1"));
    EXPECT_TRUE(stream_is("RU-1", SEED, 0));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_TRUE(g_sf3.enemy_ship_images[4] == img);
    EXPECT_TRUE(g_sf3.parley_buttons == NULL);
    EXPECT_EQ(0, memcmp(before + 4 * W, tgt->bits + 4 * W, (size_t)W * 0x8F));
}

// The sandbox case's start.
#define CASE_START(leaf)                                                                           \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's files");          \
        }                                                                                          \
        ASSERT_TRUE(sandbox_setup(time_seen, (leaf)));                                             \
        acts_clear();                                                                              \
    } while (0)

typedef struct RunOut {
    bool opened, chain_seen, no_draw;
    long long live;
} RunOut;

static RunOut R;
static uint8_t pic_before[W * H];

static void go_run(void) { parley_run(); }

// parley_run with the acts scheduled before it; the acts are dropped after it.
static void run_parley(void)
{
    memset(&R, 0, sizeof R);
    HostInput drop;
    while (host_next_input(&drop)) {
    }
    opened = false;
    log_n = 0;
    memcpy(pic_before, tgt->bits, sizeof pic_before);
    size_t live = mem_test_live();
    uint32_t seed = g_rand.seed;
    parley_run();
    R.opened = opened;
    R.chain_seen = chain_seen;
    R.live = (long long)mem_test_live() - (long long)live;
    R.no_draw = g_rand.seed == seed;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        fprintf(stderr, "log: %s\n", log_names[i]);
    }
    acts_n = 0;
}

// The view and the op area as before the run.
static bool areas_back(const char *row)
{
    bool ok = true;
    for (int y = 0; y < VIEW_H && ok; y++) {
        ok = memcmp(pic_before + (VIEW_Y1 + y) * W + VIEW_X1,
                    tgt->bits + (VIEW_Y1 + y) * W + VIEW_X1, VIEW_W) == 0;
    }
    for (int y = 0; y < OP_H && ok; y++) {
        ok = memcmp(pic_before + (OP_Y1 + y) * W + OP_X1, tgt->bits + (OP_Y1 + y) * W + OP_X1,
                    OP_W) == 0;
    }
    if (!ok) {
        fprintf(stderr, "%s: the view or the op area not back\n", row);
    }
    return ok;
}

// The image file ART/<name>.MSH of the sandbox equal to the block's first bytes.
static bool image_is(const uint8_t *img, const char *name)
{
    if (img == NULL) {
        return false;
    }
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s.MSH", game_dir(), name);
    size_t n = 0;
    uint8_t *file = host_load_file(path, &n);
    if (file == NULL) {
        exit(98);
    }
    bool ok = memcmp(img, file, n) == 0;
    host_free(file);
    return ok;
}

// The SHP<picture>S0-8 images in [0]-[8].
static bool shp_loaded(int picture)
{
    bool ok = true;
    for (int i = 0; i < 9; i++) {
        char name[16];
        snprintf(name, sizeof name, "SHP%dS%d", picture, i);
        ok = ok && image_is(g_sf3.enemy_ship_images[i], name);
    }
    return ok;
}

// The panel on ref (CP_243 F-4): fill, frame, title, SFNEG placed with colour 20h, the file's hot
// colour, the say box, menu 0's four choices with A-D enabled.
// [DR-1.0.1 #290] No hot-colour store: the original's 0 goes to the record's unused word +12h.
static void ref_panel_draw(void)
{
    ref_on();
    GADGET *c = btn_load("sfneg");
    if (c == NULL) {
        exit(98);
    }
    for (GADGET *g = c; g != NULL; g = g->next) {
        GUI_BUTTON *rec = g->data;
        rec->color = 0x20;
        g->x = (int16_t)(g->x + 0xB5);
        g->y = (int16_t)(g->y + 0x20);
    }
    RECT r = {PANEL_X1, PANEL_Y1, PANEL_X2, PANEL_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&r);
    GADGET frame;
    memset(&frame, 0, sizeof frame);
    frame.x = 0xB5;
    frame.y = 0x20;
    frame.w = 0x84;
    frame.h = 0x6B;
    gui_draw_frame(&frame, 0x3E, 0x24, 1);
    gui_draw_title(0x82, 0xB4, 0x23, "NEGOTIATION");
    gui_draw_controls(c);
    RECT b = {0xB9, 0x72, 0x134, 0x87};
    gfx_set_color(0x27);
    gfx_fill_rect(&b);
    frame.x = 0xB9;
    frame.y = 0x72;
    frame.w = 0x7C;
    frame.h = 0x16;
    gui_draw_frame(&frame, 0x3E, 0x24, 1);
    RECT ch = {CH_X1, CH_Y1, CH_X2, CH_Y2};
    gfx_set_color(0x27);
    gfx_fill_rect(&ch);
    for (int i = 0; i < 4; i++) {
        text_draw_shadowed(CH_X, (int16_t)(CH_Y + CH_DY * i), 0x20, T_OPENING[i]);
    }
    GADGET *g = c;
    for (int i = 0; i < 4; i++) {
        g->state |= 1;
        g->flags = (uint16_t)((g->flags & ~0x80u) | 1u);
        gui_button_draw(g);
        g = g->next;
    }
    gui_controls_free(c);
    ref_off();
}

// RU-2 (CP_243 F-4, F-8; TA:§4.1): dist 2000 (and -5), combat 1, picture 3, ESC at the open: at the
// open the nine freed and NULL, the timer suspended, the chain 5 of ids 20-24, the panel equal to
// ref; g_save_buffer holds the view's 160 x 136 and save_op_buffer the op area's 149 x 143 row by
// row, the rest EEh. After: the view and the op area back, the op area's cells flagged, saving 1,
// SHP3S0-S8 in [0]-[8], parley_buttons NULL, the chain freed, the timer resumed, no draw, no hook.
// Picture 'b': CITADEL in [0], [1]-[8] NULL. combat 0 and 2: none loaded.
UTEST(parley, RU_2_open_close)
{
    static const int32_t dists[2] = {2000, -5};
    for (int r = 0; r < 2; r++) {
        CASE_START("ru2");
        g_world.dgroup.enemy_dist = dists[r];
        key(1, K_ESC);
        run_parley();
        EXPECT_TRUE(R.opened);
        EXPECT_TRUE(R.no_draw);
        EXPECT_EQ(N(0), N(R.live));
        EXPECT_TRUE(at_open.images_null);
        EXPECT_EQ(N(1), N(at_open.suspended));
        EXPECT_EQ(N(5), N(at_open.chain_len));
        for (int i = 0; i < 5; i++) {
            EXPECT_EQ(N(20 + i), N(at_open.ids[i]));
        }
        if (r == 0) {
            // [DR-1.0.1 #290] BC-1: colour 20h, SFNEG.BTN's hot colour 10h, font 1, hotkeys A-D
            // and X, placed; BC-2: each button shows its hot letter in 10h and nothing in 0.
            static const char keys[5] = {'A', 'B', 'C', 'D', 'X'};
            static const int16_t bx[5] = {0xB9, 0xB9, 0xB9, 0xB9, 0xE7};
            static const int16_t by[5] = {0x2C, 0x3A, 0x48, 0x56, 0x64};
            static const int bw[5] = {15, 15, 15, 15, 30};
            for (int i = 0; i < 5; i++) {
                EXPECT_EQ(N(0x20), N(at_open.color[i]));
                EXPECT_EQ(N(0x10), N(at_open.hot[i]));
                EXPECT_EQ(N(1), N(at_open.font[i]));
                EXPECT_EQ(N(keys[i]), N(at_open.hotkey[i] & 0xFF));
                EXPECT_EQ(N(bx[i]), N(at_open.x[i]));
                EXPECT_EQ(N(by[i]), N(at_open.y[i]));
                int hot_px = 0;
                int black_px = 0;
                for (int y = by[i]; y < by[i] + 10; y++) {
                    for (int x = bx[i]; x < bx[i] + bw[i]; x++) {
                        hot_px += at_open.pic[y * W + x] == 0x10;
                        black_px += at_open.pic[y * W + x] == 0;
                    }
                }
                EXPECT_TRUE(hot_px > 0);
                EXPECT_EQ(N(0), N(black_px));
            }
            ref_panel_draw();
            EXPECT_TRUE(
                region_equal("RU-2 panel", at_open.pic, PANEL_X1, PANEL_Y1, PANEL_X2, PANEL_Y2));
        }
        for (int y = 0; y < VIEW_H; y++) {
            EXPECT_EQ(
                0, memcmp(save_sf + y * VIEW_W, pic_before + (VIEW_Y1 + y) * W + VIEW_X1, VIEW_W));
        }
        EXPECT_EQ(N(0xEE), N(save_sf[VIEW_W * VIEW_H]));
        for (int y = 0; y < OP_H; y++) {
            EXPECT_EQ(0, memcmp(save_op + y * OP_W, pic_before + (OP_Y1 + y) * W + OP_X1, OP_W));
        }
        EXPECT_EQ(N(0xEE), N(save_op[OP_W * OP_H]));
        EXPECT_TRUE(areas_back("RU-2"));
        bool flagged = false;
        for (int i = 0; i < tgt->n_update; i++) {
            const DRAWBUF_UPDATE *u = &tgt->update[i];
            flagged = flagged || (u->flag != 0 && u->r.x1 <= OP_X1 && u->r.y1 <= OP_Y1 &&
                                  u->r.x2 >= 0x13F && u->r.y2 >= 0x92);
        }
        EXPECT_TRUE(flagged);
        EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
        EXPECT_TRUE(shp_loaded(3));
        EXPECT_TRUE(g_sf3.parley_buttons == NULL);
        EXPECT_EQ(N(0), N(g_timer_suspended));
        EXPECT_EQ(N(0), N(log_n));
    }

    CASE_START("ru2b");
    g_world.game.enemy.picture = 'b';
    key(1, K_ESC);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_TRUE(image_is(g_sf3.enemy_ship_images[0], "CITADEL"));
    for (int i = 1; i < 9; i++) {
        EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
    }
    static const uint8_t states[2] = {0, 2};
    for (int r = 0; r < 2; r++) {
        CASE_START("ru2c");
        g_world.dgroup.combat_state = states[r];
        key(1, K_ESC);
        run_parley();
        EXPECT_TRUE(R.opened);
        for (int i = 0; i < 9; i++) {
            EXPECT_TRUE(g_sf3.enemy_ship_images[i] == NULL);
        }
    }
}

// RU-3 (CP_243 F-4): ESC; a right release; X: each closes at once; no hook, no draw; the World as
// it was but enemy_tactic_time.
UTEST(parley, RU_3_leave)
{
    for (int r = 0; r < 3; r++) {
        CASE_START("ru3");
        g_world.dgroup.frame_count = 0x4321;
        g_world.game.enemy_tactic_time = 7;
        if (r == 0) {
            key(1, K_ESC);
        } else if (r == 1) {
            HostInput down = {HOST_MOUSE_BUTTON, 0, false, true, 1, 0x10, 0xA0, 0};
            HostInput up = {HOST_MOUSE_BUTTON, 0, false, false, 1, 0x10, 0xA0, 0};
            act_new(1, A_PUSH)->in = down;
            act_new(1, A_PUSH)->in = up;
        } else {
            key(1, K_X);
        }
        want_now();
        want_w.game.enemy_tactic_time = 0x4321;
        run_parley();
        EXPECT_TRUE(R.opened);
        EXPECT_TRUE(R.no_draw);
        EXPECT_EQ(N(0), N(R.live));
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_TRUE(world_is("RU-3"));
    }
}

// The log holding exactly want's names.
static bool hooks_are(const char *row, const char *const *want, size_t n)
{
    return log_is(row, want, n);
}

// [DR-1.0.1 #244] Pictures an act takes while the panel is open, with whether it was open; a late
// act notes a panel still open (none runs after the close: the observer runs only in a loop).
static uint8_t snaps[2][W * H];
static bool snap_open[2];
static int snap_n;
static bool late_open;

static void snap_note(void)
{
    if (snap_n < 2) {
        memcpy(snaps[snap_n], tgt->bits, sizeof snaps[snap_n]);
        snap_open[snap_n] = g_sf3.parley_buttons != NULL;
    }
    snap_n++;
}

static void late_note(void) { late_open = g_sf3.parley_buttons != NULL; }

static void snaps_clear(void)
{
    snap_n = 0;
    snap_open[0] = false;
    snap_open[1] = false;
    late_open = false;
}

// RU-4 (CP_243 F-4; [DR-1.0.1 #244] CP_244 §4): the press handlers, the talk and the trade real. A
// (the talk's HELLO.) then B (NICE SHIP.: HELLO. again), X: no hook, tactic 2, 5 draws, HELLO. in
// the box before X; D (the offer) then A (YES), X: the hook trade_screen, tactic 4, "OK, GOODBYE.",
// 1 draw ([DR-1.0.1 #279] CP_279 §4: no hook; a snap at 5 shows the trade's menu, X at 6 leaves
// it, "OK, GOODBYE." after it at 7, a second X at 7 closes the panel); D then B (NO THANKS), X: no
// hook, tactic 4, "OK, GOODBYE.", 1 draw. [DR-1.0.1 #245] CP_245 §4 RU-4: the tribute real, on
// crafted holds in the current game (DEFAULT.CRG [A 100 @ 5], OP.CRG [O1]; for the take OP.CRG [A
// 100 @ 5], DEFAULT.CRG [Z]), captain gold 100000, enemy_gold 500. Fired: A (I SURRENDER, r 0; the
// pay haggle's d100 below 67 and roll(50) below 25: menu 1), A (AGREED), its box answered by Enter,
// X: "THANK YOU.", "box: CARGO TRANSFERED", OP.CRG [O1, A c], DEFAULT.CRG [A 100 - c] (GD:PD-45,
// AC-32: c the haggled cargo share), the gold, tactic 4, 8 draws. Not fired, morale -5: C
// (SURRENDER NOW, r 40 or more, d100 10 or more; the take haggle's roll(3) 1 and roll(75) below 50:
// menu 2), A (AGREED), X: "BYE.", DEFAULT.CRG [Z, A c], OP.CRG [A 100 - c], the gold (no halving:
// 500 x c / 100), tactic 4, the award (prestige - 2), the calm song, 6 draws. No hook, no block
// left; the panel closes at X.
UTEST(parley, RU_4_handlers)
{
    struct {
        uint8_t first, second;
        bool fired;
        int16_t morale;
        const char *const *hooks;
        size_t n_hooks;
        int draws;
        int tactic;
        const char *said;
    } rows[5] = {{K_A, K_B, false, 0, NULL, 0, 5, 2, "HELLO."},
                 {K_D, K_A, false, 0, NULL, 0, 1, 4, "OK, GOODBYE."},
                 {K_D, K_B, false, 0, NULL, 0, 1, 4, "OK, GOODBYE."},
                 {K_A, K_A, true, 0, NULL, 0, 8, 4, "THANK YOU."},
                 {K_C, K_A, false, -5, NULL, 0, 6, 4, "BYE."}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("ru4");
        snaps_clear();
        g_world.game.enemy_fired = rows[r].fired ? 1 : 0;
        g_world.game.enemy_morale = rows[r].morale;
        g_world.game.enemy_tactic = 2;
        uint32_t seed = SEED;
        if (r == 0) {
            const Roll want[4] = {
                {2, 100, 25, 99}, {3, 100, 75, 99}, {4, 100, 50, 99}, {5, 100, 75, 99}};
            seed = SEED_OF(want);
        } else if (r == 3) {
            const Roll want[4] = {{1, 100, 0, 0}, {3, 50, 20, 49}, {4, 100, 0, 66}, {8, 50, 0, 24}};
            seed = SEED_OF(want);
        } else if (r == 4) {
            const Roll want[4] = {{1, 100, 40, 99}, {2, 100, 10, 99}, {5, 3, 1, 1}, {6, 75, 0, 49}};
            seed = SEED_OF(want);
        }
        ASSERT_NE(N(0), N(seed));
        if (r >= 3) {
            g_party.crew[0].gold = 100000;
            g_party.crew[0].prestige = 7;
            g_world.enemy_crew.enemy_gold = 500;
            g_world.game.ship.hull = 0;
            g_world.game.enemy.hull = 0;
            ASSERT_TRUE(r == 3 ? CRG_PUT("DEFAULT.CRG", H_A) && CRG_PUT("OP.CRG", H_O1)
                               : CRG_PUT("OP.CRG", H_A) && CRG_PUT("DEFAULT.CRG", H_Z));
        }
        g_rand.seed = seed;
        key(1, rows[r].first);
        key(3, rows[r].second);
        if (r == 3) {
            key(4, K_ENTER);
        }
        act_new(5, A_CALL)->fn = snap_note;
        key(6, K_X);
        if (r == 1) {
            // [DR-1.0.1 #279] The trade's menu left at 6; the panel's words, then its close.
            act_new(7, A_CALL)->fn = snap_note;
            key(7, K_X);
        }
        act_new(8, A_CALL)->fn = late_note;
        key(9, K_ESC);
        run_parley();
        char row[32];
        snprintf(row, sizeof row, "RU-4 %zu", r);
        EXPECT_TRUE(R.opened);
        EXPECT_FALSE(late_open);
        if (r == 3) {
            static const char *const box[1] = {"box: CARGO TRANSFERED"};
            EXPECT_TRUE(LOG_IS(row, box));
        } else {
            EXPECT_TRUE(hooks_are(row, rows[r].hooks, rows[r].n_hooks));
        }
        EXPECT_TRUE(stream_is(row, seed, rows[r].draws));
        EXPECT_EQ(N(0), N(R.live));
        if (rows[r].tactic >= 0) {
            EXPECT_EQ(N(rows[r].tactic), N(g_world.game.enemy_tactic));
        }
        if (r == 1) {
            // [DR-1.0.1 #279] The trade's menu at 5, the panel's words at 7 (CP_279 §4).
            static const char *const menu[2] = {"I WANT TO BUY.", "I WANT TO SELL."};
            static const char *const lets[1] = {"OK, LETS TRADE."};
            const char *one[1] = {rows[r].said};
            EXPECT_EQ(N(2), N(snap_n));
            EXPECT_TRUE(say_is(row, snaps[0], lets, 1));
            EXPECT_TRUE(column_in(row, snaps[0], menu, 2));
            EXPECT_TRUE(say_is(row, snaps[1], one, 1));
        } else if (rows[r].said != NULL) {
            const char *one[1] = {rows[r].said};
            EXPECT_EQ(N(1), N(snap_n));
            EXPECT_TRUE(say_is(row, snaps[0], one, 1));
        }
        if (r == 3) {
            int gold = (int)roll_at(seed, 2, 50) + 10 - (int)roll_at(seed, 6, 20);
            int c = (int)roll_at(seed, 3, 50) + 1 - (int)roll_at(seed, 7, 20);
            gold = gold < 0 ? 0 : gold;
            ASSERT_GE(N(c), N(2));
            const Crg op[2] = {H_O1[0], {"A", (uint16_t)c, 5}};
            const Crg def[1] = {{"A", (uint16_t)(100 - c), 5}};
            EXPECT_TRUE(CRG_IS(row, "OP.CRG", op));
            EXPECT_TRUE(CRG_IS(row, "DEFAULT.CRG", def));
            EXPECT_EQ(N(100000 - 1000 * gold), N(g_party.crew[0].gold));
            EXPECT_EQ(N(500 + 1000 * gold), N(g_world.enemy_crew.enemy_gold));
            EXPECT_EQ(N(0), N(g_world.game.enemy_intent));
        } else if (r == 4) {
            int gold = (int)roll_at(seed, 3, 50) + 1;
            int c = (int)roll_at(seed, 4, 50) + 1;
            const Crg def[2] = {H_Z[0], {"A", (uint16_t)c, 5}};
            const Crg op[1] = {{"A", (uint16_t)(100 - c), 5}};
            EXPECT_TRUE(CRG_IS(row, "DEFAULT.CRG", def));
            EXPECT_TRUE(CRG_IS(row, "OP.CRG", op));
            EXPECT_EQ(N(100000 + 500 * gold / 100), N(g_party.crew[0].gold));
            EXPECT_EQ(N(500 - 500 * gold / 100), N(g_world.enemy_crew.enemy_gold));
            EXPECT_EQ(N(5), N(g_party.crew[0].prestige));
            EXPECT_EQ(N(1), N(g_world.dgroup.travel_song));
            EXPECT_EQ(N(0), N(g_world.game.enemy_intent));
        }
    }
}

// RU-6's controls appended at the open: id 25 'Z' and id 19 'Y' of group 100, enabled.
static void append_zy(void)
{
    GADGET *g = g_sf3.parley_buttons;
    while (g->next != NULL) {
        g = g->next;
    }
    GADGET *z = gui_button_create(25, 100, 4, 4, 8, 8, 'Z', "^Z");
    GADGET *y = gui_button_create(19, 100, 4, 20, 8, 8, 'Y', "^Y");
    z->state |= 1;
    y->state |= 1;
    g->next = z;
    z->next = y;
}

// RU-5 (CP_243 F-4; [DR-1.0.1 #244] CP_244 §4): RU-6's Z and Y appended at the open (the walks
// then disable all but Y, the chain's last). A (HELLO.), B (THATS ALL I KNOW.: 1, menu 7), Y: Y
// closes without a handler (ended), no draw after B's (4). Against: B's HELLO. (0), Y: nothing (k
// FFFFh), the panel still open, ESC closes (5 draws). No hook, no block left.
UTEST(parley, RU_5_ended)
{
    for (int r = 0; r < 2; r++) {
        CASE_START("ru5");
        snaps_clear();
        g_world.game.enemy_tactic = 2;
        Roll want[4] = {{2, 100, 25, 99}, {3, 100, 75, 99}, {4, 100, 0, 49}, {5, 100, 75, 99}};
        if (r == 1) {
            want[2].lo = 50;
            want[2].hi = 99;
        }
        uint32_t seed = seed_for(want, r == 0 ? 3 : 4);
        ASSERT_NE(N(0), N(seed));
        g_rand.seed = seed;
        act_new(1, A_CALL)->fn = append_zy;
        key(2, K_A);
        key(4, K_B);
        key(6, K_Y);
        act_new(8, A_CALL)->fn = late_note;
        key(9, K_ESC);
        run_parley();
        char row[32];
        snprintf(row, sizeof row, "RU-5 %d", r);
        EXPECT_TRUE(R.opened);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(0), N(R.live));
        EXPECT_TRUE(stream_is(row, seed, r == 0 ? 4 : 5));
        EXPECT_EQ(N(r == 0 ? 1 : 0), N(g_world.game.talked_out));
        if (r == 0) {
            EXPECT_FALSE(late_open);
        } else {
            EXPECT_TRUE(late_open);
        }
    }
}
// RU-6 (CP_243 F-4): appended controls of ids 25 and 19 pressed, then X: k 5 and FFFFh run no
// handler and the panel stays open; X closes.
UTEST(parley, RU_6_other_k)
{
    CASE_START("ru6");
    act_new(1, A_CALL)->fn = append_zy;
    key(2, K_Z);
    key(4, K_Y);
    key(6, K_X);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(R.no_draw);
    EXPECT_EQ(N(0), N(R.live));
}

// RU-7 (CP_243 D-2; GD:PD-36, AC-31, TA:AD-10; [DR-1.0.1 #244] CP_244 §4): hostility 66, the
// second chance by A on the real talk, a snapshot after A. parley_mode -1 with HELLO.: TALK2's
// column, parley_mode 2; -1 with nothing to say: no choices (menu 7) with the panel open, then C
// changes nothing (a second snapshot), X closes; parley_mode 0 with HELLO.: TALK0's column kept,
// parley_mode 2; 0 with told all (talked_out 1): menu 7, the panel open, C nothing, X closes (no
// replies, the parley goes on as after any finished talk).
UTEST(parley, RU_7_second_chance)
{
    struct {
        int16_t mode;
        int kind;
    } rows[4] = {{-1, TALK_HELLO}, {-1, TALK_NOTHING}, {0, TALK_HELLO}, {0, TALK_TOLD}};
    for (size_t r = 0; r < COUNT(rows); r++) {
        CASE_START("ru7");
        snaps_clear();
        g_world.game.hostility = 66;
        g_world.game.talked_out = (uint8_t)(rows[r].kind == TALK_TOLD ? 1 : 0);
        g_sf3.parley_mode = rows[r].mode;
        Roll want[4] = {{1, 100, 0, 37}, {2, 100, 10, 99}, {3, 100, 25, 99}, {4, 100, 75, 99}};
        size_t nw = 4;
        if (rows[r].kind == TALK_NOTHING) {
            want[2].lo = 0;
            want[2].hi = 24;
            nw = 3;
        } else if (rows[r].kind == TALK_TOLD) {
            want[2].lo = 10;
            nw = 3;
        }
        uint32_t seed = seed_for(want, nw);
        ASSERT_NE(N(0), N(seed));
        g_rand.seed = seed;
        bool hello = rows[r].kind == TALK_HELLO;
        key(1, K_A);
        act_new(2, A_CALL)->fn = snap_note;
        if (!hello) {
            key(3, K_C);
            act_new(4, A_CALL)->fn = snap_note;
        }
        key(5, K_X);
        act_new(7, A_CALL)->fn = late_note;
        key(8, K_ESC);
        run_parley();
        char row[32];
        snprintf(row, sizeof row, "RU-7 %d %d", rows[r].mode, rows[r].kind);
        EXPECT_TRUE(R.opened);
        EXPECT_TRUE(snap_open[0]);
        EXPECT_FALSE(late_open);
        EXPECT_EQ(N(0), N(log_n));
        EXPECT_EQ(N(0), N(R.live));
        if (hello) {
            EXPECT_EQ(N(1), N(snap_n));
            EXPECT_TRUE(column_in(row, snaps[0], rows[r].mode == -1 ? T_TALK2 : T_TALK0, 4));
            const char *one[1] = {"HELLO."};
            EXPECT_TRUE(say_is(row, snaps[0], one, 1));
            EXPECT_EQ(N(2), N(g_sf3.parley_mode));
            EXPECT_EQ(N(2), N(g_world.game.enemy_tactic));
            EXPECT_TRUE(stream_is(row, seed, 4));
        } else {
            EXPECT_EQ(N(2), N(snap_n));
            EXPECT_TRUE(snap_open[1]);
            EXPECT_TRUE(column_in(row, snaps[0], NULL, 0));
            EXPECT_TRUE(
                say_is(row, snaps[0], rows[r].kind == TALK_NOTHING ? L_NOTHING : L_TOLD_ALL, 2));
            bool same = true;
            for (int y = CH_Y1; y <= SAY_Y2 && same; y++) {
                same = memcmp(snaps[0] + y * W + CH_X1, snaps[1] + y * W + CH_X1,
                              (size_t)(CH_X2 - CH_X1 + 1)) == 0;
            }
            EXPECT_TRUE(same);
            EXPECT_EQ(N(rows[r].mode), N(g_sf3.parley_mode));
            EXPECT_EQ(N(4), N(g_world.game.enemy_tactic));
            EXPECT_EQ(N(1), N(g_world.game.talked_out));
            EXPECT_TRUE(stream_is(row, seed, 3));
        }
    }
}

// RU-8 (CP_243 D-2, TA:AD-10; [DR-1.0.1 #244] CP_244 §4): parley 1 (hostility 0): A, the talk's
// HELLO., X: parley_mode -1 -> 2. Parley 2 (hostility 66): A, the second chance, the talk's true
// rumour (rumor_next 0, the pick's d below 10: the sandbox's record 0): parley_mode 1, the column
// TALK2 (the kept mode's menu, drawn before the talk) after it, the box holding rum_decode's record
// 0 as F-1 cuts it.
UTEST(parley, RU_8_mode_kept)
{
    CASE_START("ru8");
    snaps_clear();
    g_world.game.rumor_next = 0;
    const Roll first[2] = {{2, 100, 25, 99}, {3, 100, 75, 99}};
    g_rand.seed = SEED_OF(first);
    ASSERT_NE(N(0), N(g_rand.seed));
    key(1, K_A);
    key(3, K_X);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(2), N(g_sf3.parley_mode));
    acts_clear();
    g_world.game.hostility = 66;
    const Roll second[6] = {{1, 100, 0, 37}, {2, 100, 10, 99}, {3, 100, 25, 99},
                            {4, 100, 0, 74}, {5, 100, 0, 49},  {6, 100, 0, 9}};
    uint32_t seed = SEED_OF(second);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    key(1, K_A);
    act_new(2, A_CALL)->fn = snap_note;
    key(3, K_X);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(1), N(snap_n));
    EXPECT_EQ(N(1), N(g_sf3.parley_mode));
    EXPECT_EQ(N(1), N(g_world.game.rumor_next));
    EXPECT_TRUE(stream_is("RU-8", seed, 6));
    EXPECT_TRUE(column_in("RU-8", snaps[0], T_TALK2, 4));
    char record[257];
    ASSERT_TRUE(rum_decode(1, 0, record));
    ASSERT_NE(N(0), N(strlen(record)));
    EXPECT_TRUE(said_text("RU-8", snaps[0], record));
}
// RU-13 ([DR-1.0.1 #245] CP_245 F-6; TA:AD-10, GD:PD-36): parley 1: fired, morale 41, A (I
// SURRENDER: choice and both shares 100, the pay haggle's mode 3 and "FOOL, DIE!", dropped by
// parley_reply), X: parley_mode 3, tactic 0, 9 draws. Parley 2: not fired, hostility 66, A (LETS
// TALK), the second chance with the talk's HELLO.: menu 4 drawn from the kept mode 3 before the
// talk (T_TALK3's column after it), parley_mode 2, 4 draws.
UTEST(parley, RU_13_threat_mode_kept)
{
    CASE_START("ru13");
    snaps_clear();
    g_world.game.enemy_fired = 1;
    g_world.game.enemy_morale = 41;
    const Roll first[1] = {{1, 100, 0, 95}};
    uint32_t seed = SEED_OF(first);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    key(1, K_A);
    key(3, K_X);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_TRUE(stream_is("RU-13 1", seed, 9));
    EXPECT_EQ(N(3), N(g_sf3.parley_mode));
    EXPECT_EQ(N(0), N(g_world.game.enemy_tactic));
    acts_clear();
    g_world.game.enemy_fired = 0;
    g_world.game.enemy_morale = 0;
    g_world.game.hostility = 66;
    const Roll second[4] = {{1, 100, 0, 37}, {2, 100, 10, 99}, {3, 100, 25, 99}, {4, 100, 75, 99}};
    seed = SEED_OF(second);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    key(1, K_A);
    act_new(2, A_CALL)->fn = snap_note;
    key(3, K_X);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(0), N(log_n));
    EXPECT_EQ(N(1), N(snap_n));
    EXPECT_TRUE(column_in("RU-13 2", snaps[0], T_TALK3, 4));
    const char *one[1] = {"HELLO."};
    EXPECT_TRUE(say_is("RU-13 2", snaps[0], one, 1));
    EXPECT_EQ(N(2), N(g_sf3.parley_mode));
    EXPECT_TRUE(stream_is("RU-13 2", seed, 4));
}

// EH-6 ([DR-1.0.1 #245] CP_245 F-2; GD:PD-81, AC-32; TA:AD-24, §10 T-5.3): the sandbox's
// DEFAULT.CRG (ELM, PINE, LIMESTONE, 4000 each, prices 3500, 3000, 250), no OP.CRG: pay AGREED at
// cargo_pct 100: "box: ENEMY HAS NO CARGO"; OP.CRG the three in order, the sandbox's file byte for
// byte; DEFAULT.CRG the empty cargo file. Then save_game of "s1.gsf" (a writable
// PERSIST_NAME_SIZE buffer): 0, S1_save.sav in the save folder, no fatal (the original:
// error_exit(0AAh)).
UTEST(parley, EH_6_save_after_empty)
{
    CASE_START("eh6");
    chain = chain_make(5);
    memset(actions, 0x77, sizeof actions);
    st_preset();
    size_t n = 0;
    uint8_t *orig = load(game_dir(), "DEFAULT.CRG", &n);
    ASSERT_TRUE(orig != NULL);
    ASSERT_EQ(N(2 + 3 * CRG_REC), N(n));
    EXPECT_EQ(0, memcmp(orig + 2 + CRG_NAME, "ELM", 4));
    EXPECT_EQ(0, memcmp(orig + 2 + CRG_REC + CRG_NAME, "PINE", 5));
    EXPECT_EQ(0, memcmp(orig + 2 + 2 * CRG_REC + CRG_NAME, "LIMESTONE", 10));
    pressing = true;
    opened = true; // no panel: the acts are none, the presses from the start
    int16_t ret = agreed(true, 0, 100);
    pressing = false;
    EXPECT_EQ(N(1), N(ret));
    EXPECT_TRUE(LOG_IS("EH-6", BOX_NONE));
    EXPECT_TRUE(bytes_are("EH-6", "OP.CRG", orig, n));
    EXPECT_TRUE(crg_empty("EH-6", "DEFAULT.CRG"));
    host_free(orig);
    char name[PERSIST_NAME_SIZE] = "s1.gsf";
    int16_t saved = save_game(name);
    EXPECT_EQ(N(0), N(saved));
    size_t sn = 0;
    uint8_t *sb = load(sav, "S1_save.sav", &sn);
    EXPECT_TRUE(sb != NULL && sn > 0);
    host_free(sb);
    gui_controls_free(chain);
}
// TR-7 ([DR-1.0.1 #244] CP_244 F-5 (c); the sandbox for the MORE boxes): rum_install's
// 240-character texts, choice 2, mode 0, the kidding path with a true rumour, MORE answered by
// Enter (PS-4's way): no fatal; g_sprintf_buf holds the 255 characters of "I WAS KIDDING, " and the
// text; 0; mode 1, menu 4 of it; the box's last page as F-1 cuts the text, a MORE box for each
// full page before it (X-13's other side).
UTEST(parley, TR_7_kidding_240)
{
    CASE_START("tr7");
    ASSERT_TRUE(rum_install("tr7", RUM_240));
    chain = chain_make(5);
    g_sf3.parley_buttons = chain;
    g_gui_bounds_x1 = 1;
    memset(actions, 0x77, sizeof actions);
    st_preset();
    st.choice = 2;
    st.mode = 0;
    g_world.game.rumor_next = 0;
    const Roll want[4] = {{1, 100, 45, 99}, {2, 100, 0, 29}, {3, 100, 0, 49}, {4, 100, 0, 9}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    pressing = true;
    opened = true; // no panel: the acts are none, the presses from the start
    log_n = 0;
    int16_t ret = parley_talk_reply(chain, actions, &st);
    pressing = false;
    char text[RUM_TEXT_MAX + 1];
    rum_long(text, 240);
    char want_text[300];
    snprintf(want_text, sizeof want_text, "I WAS KIDDING, %s", text);
    EXPECT_EQ(N(0), N(ret));
    EXPECT_EQ(N(255), N(strlen(g_sprintf_buf)));
    EXPECT_STREQ(want_text, g_sprintf_buf);
    EXPECT_TRUE(said_text("TR-7", tgt->bits, want_text));
    char lines[WRAP_MAX][WRAP_W + 1];
    int n = wrap28(want_text, lines);
    int boxes = 0;
    for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
        boxes += strcmp(log_names[i], "box: MORE") == 0 ? 1 : 0;
    }
    EXPECT_NE(N(0), N(boxes));
    EXPECT_EQ(N((n - 1) / 3), N(boxes));
    EXPECT_TRUE(choices_in("TR-7", tgt->bits, T_TALK0, 4, 4));
    EXPECT_TRUE(actions_are(ACT_DOUBT, 4));
    EXPECT_TRUE(st_is("TR-7", 1, 2, 0x66, 0x55));
    EXPECT_EQ(N(1), N(g_sf3.parley_mode));
    EXPECT_TRUE(stream_is("TR-7", seed, 4));
    g_sf3.parley_buttons = NULL;
    gui_controls_free(chain);
}

// CRW hp of record i in the current game's DEFAULT.CRW (-999 when short).
static int16_t crw_hp(int i)
{
    size_t n = 0;
    uint8_t *b = load(cur, "DEFAULT.CRW", &n);
    int16_t hp = -999;
    if (b != NULL && n >= 2 + (size_t)(i + 1) * REC) {
        const uint8_t *p = b + 2 + (size_t)i * REC + 8;
        hp = (int16_t)(uint16_t)(p[0] | (p[1] << 8));
    }
    host_free(b);
    return hp;
}

// A POI slot in use.
static void slot_used(int k)
{
    g_world.game.pois[k].pos.sys_x = 100 + k;
    g_world.game.pois[k].pos.sys_y = 200 + k;
}

// RU-9 (CP_243 F-4, F-5): stage 1 with story_trigger 1 (gold 0000FC18h): briefing 1 run to its end,
// stage 2, gold 00010000h, tactic 4, no chain, the areas back, the images reloaded, the timer
// resumed; story_trigger 0: the negotiation. Stage 6 with story_arg 1: briefing 6, stage 7, tactic
// 4, the enemy's speed 5, intent 0, story_arg 0, story_trigger 1, story_count 0 (preset 3), the
// MOTHER SHIP in the first slot with sys_x or sys_y 0 (slot 3 by sys_y with 0-2 full, slot 4
// untouched; slot 1 by sys_x; slot 14 with all 15 full); story_arg 0: the negotiation.
UTEST(parley, RU_9_story)
{
    CASE_START("ru9a");
    g_world.dgroup.story_stage = 1;
    g_world.dgroup.story_trigger = 1;
    g_party.crew[0].gold = 0xFC18;
    pressing = true;
    run_parley();
    EXPECT_FALSE(R.chain_seen);
    EXPECT_EQ(N(2), N(g_world.dgroup.story_stage));
    EXPECT_EQ(N(0x10000), N(g_party.crew[0].gold));
    EXPECT_EQ(N(4), N(g_world.game.enemy_tactic));
    EXPECT_TRUE(areas_back("RU-9 stage 1"));
    EXPECT_TRUE(shp_loaded(3));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));

    CASE_START("ru9b");
    g_world.dgroup.story_stage = 1;
    g_world.dgroup.story_trigger = 0;
    key(1, K_ESC);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(1), N(g_world.dgroup.story_stage));

    struct {
        int full, slot;
        int32_t free_x, free_y;
    } walks[3] = {{3, 3, 0x7FFF, 0}, {1, 1, 0, 0x7FFF}, {15, 14, 1, 1}};
    for (int w = 0; w < 3; w++) {
        CASE_START("ru9c");
        g_world.dgroup.story_stage = 6;
        g_world.dgroup.story_arg = 1;
        g_world.dgroup.story_trigger = 0;
        g_world.dgroup.story_count = 3;
        g_world.game.enemy_intent = 3;
        for (int k = 0; k < walks[w].full && k < 15; k++) {
            slot_used(k);
        }
        if (walks[w].full < 15) {
            g_world.game.pois[walks[w].slot].pos.sys_x = walks[w].free_x;
            g_world.game.pois[walks[w].slot].pos.sys_y = walks[w].free_y;
            memcpy(g_world.game.pois[walks[w].slot].name, "ABCDEFGHIJKLMNOPQRS", 20);
        }
        // [DR-1.0.1 #252] The slot's cells and in-cell place nonzero before: all four 0 after (the
        // audit's DEL-66759693, DEL-701bafde).
        g_world.game.pois[walks[w].slot].pos.cell_x = 7;
        g_world.game.pois[walks[w].slot].pos.cell_y = 8;
        g_world.game.pois[walks[w].slot].pos.x = 9;
        g_world.game.pois[walks[w].slot].pos.y = 10;
        MAP_POI next_before = g_world.game.pois[walks[w].slot == 14 ? 0 : walks[w].slot + 1];
        pressing = true;
        run_parley();
        char row[32];
        snprintf(row, sizeof row, "RU-9 walk %d", w);
        EXPECT_FALSE(R.chain_seen);
        EXPECT_EQ(N(7), N(g_world.dgroup.story_stage));
        EXPECT_EQ(N(4), N(g_world.game.enemy_tactic));
        EXPECT_EQ(N(5), N(g_world.dgroup.enemy_obj.speed));
        EXPECT_EQ(N(0), N(g_world.game.enemy_intent));
        EXPECT_EQ(N(0), N(g_world.dgroup.story_arg));
        EXPECT_EQ(N(1), N(g_world.dgroup.story_trigger));
        EXPECT_EQ(N(0), N(g_world.dgroup.story_count));
        const MAP_POI *p = &g_world.game.pois[walks[w].slot];
        EXPECT_EQ(N(-4834), N(p->pos.sys_x));
        EXPECT_EQ(N(-7925), N(p->pos.sys_y));
        EXPECT_EQ(N(0), N(p->pos.cell_x));
        EXPECT_EQ(N(0), N(p->pos.cell_y));
        EXPECT_EQ(N(0), N(p->pos.x));
        EXPECT_EQ(N(0), N(p->pos.y));
        EXPECT_EQ(0, memcmp(p->name, "MOTHER SHIP", 12));
        if (walks[w].full < 15) {
            EXPECT_EQ(0, memcmp(p->name + 12, "MNOPQRS", 7));
        }
        const MAP_POI *nx = &g_world.game.pois[walks[w].slot == 14 ? 0 : walks[w].slot + 1];
        EXPECT_EQ(0, memcmp(&next_before, nx, sizeof next_before));
        EXPECT_TRUE(areas_back(row));
    }

    CASE_START("ru9d");
    g_world.dgroup.story_stage = 6;
    g_world.dgroup.story_arg = 0;
    key(1, K_ESC);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(6), N(g_world.dgroup.story_stage));
}

// [DR-1.0.1 #345] game_over's request (CP_345 D-4): landed with MODULE_SJ, exit 0, no fatal.
static bool game_over_requested(void)
{
    int code = -1;
    if (!run_landed(go_run, &code) || code != 0) {
        fprintf(stderr, "not landed (code %d)\n", code);
        return false;
    }
    return proc_next()->module == MODULE_SJ && proc_last_fatal() == NULL;
}

// The finale's start: stage 9, crew_hp[10-12] 5, 6, 7 (below the sandbox's records) and the rest
// 500 (not below: kept), our ship moving.
static void finale_set(void)
{
    g_world.dgroup.story_stage = 9;
    g_world.dgroup.ship_obj.speed = 9;
    for (int i = 13; i < 120; i++) {
        g_world.game.crew_hp[i] = 500;
    }
    g_world.game.crew_hp[10] = 5;
    g_world.game.crew_hp[11] = 6;
    g_world.game.crew_hp[12] = 7;
    memcpy(pic_before, tgt->bits, sizeof pic_before);
}

// RU-10 (CP_243 F-6; TA:§4.7, AD-7, AD-14; GD:PD-53, AC-32, RL-19, PD-13): stage 9: game_over's
// [DR-1.0.1 #345] request to SJ (CP_345 D-4); stage 10; the flags 1; our ship stopped out of
// orbit; DEFAULT.CRW's records 0-2 stored (5, 6, 7), 3 kept (10); TORIL_FN_save.sav; DEFAULT.NAM
// "toril_fn" and 52 zeros; the view in g_save_buffer; no chain.
UTEST(parley, RU_10_finale)
{
    CASE_START("ru10");
    ASSERT_EQ(N(12), N(crw_hp(0)));
    int16_t hp3 = crw_hp(3);
    ASSERT_NE(N(-999), N(hp3));
    finale_set();
    log_n = 0;
    EXPECT_TRUE(game_over_requested()); // [DR-1.0.1 #345]
    WorldDgroup *d = &g_world.dgroup;
    EXPECT_EQ(N(10), N(d->story_stage));
    EXPECT_EQ(N(1), N(d->combat_state));
    EXPECT_EQ(N(1), N(d->enemy_present));
    EXPECT_EQ(N(0), N(d->ship_obj.speed));
    EXPECT_EQ(N(5), N(crw_hp(0)));
    EXPECT_EQ(N(6), N(crw_hp(1)));
    EXPECT_EQ(N(7), N(crw_hp(2)));
    EXPECT_EQ(N(hp3), N(crw_hp(3)));
    size_t n = 0;
    uint8_t *sv = load(sav, "TORIL_FN_save.sav", &n);
    EXPECT_TRUE(sv != NULL && n > 0);
    host_free(sv);
    uint8_t *nam = load(sav, "DEFAULT.NAM", &n);
    ASSERT_TRUE(nam != NULL);
    uint8_t want[PERSIST_NAM_SIZE] = {0};
    memcpy(want, "toril_fn", 8);
    EXPECT_EQ(N(PERSIST_NAM_SIZE), N(n));
    EXPECT_EQ(0, memcmp(want, nam, PERSIST_NAM_SIZE));
    host_free(nam);
    for (int y = 0; y < VIEW_H; y++) {
        EXPECT_EQ(0,
                  memcmp(save_sf + y * VIEW_W, pic_before + (VIEW_Y1 + y) * W + VIEW_X1, VIEW_W));
    }
    EXPECT_FALSE(chain_seen);
}

// RU-11 (CP_243 F-6; GD:PD-25, TA:AD-14): the save fails (persist's first call), DEFAULT.NAM
// preset: the box "SAVE FAILED." answered, DEFAULT.NAM unchanged, no save, the store done, the
// flags 1, game_over ([DR-1.0.1 #345] its request). Stages 8 and 10: the negotiation, no store.
UTEST(parley, RU_11_save_failed)
{
    CASE_START("ru11");
    uint8_t preset[PERSIST_NAM_SIZE];
    memset(preset, 0xA5, sizeof preset);
    memcpy(preset, "C:\\SPELLJAM\\S1", 15);
    ASSERT_TRUE(put(sav, "DEFAULT.NAM", preset, sizeof preset));
    finale_set();
    persist_test_fail_at(1, 1);
    esc_armed = true;
    log_n = 0;
    EXPECT_TRUE(game_over_requested()); // [DR-1.0.1 #345]
    EXPECT_TRUE(box_failed_seen);
    size_t n = 0;
    uint8_t *nam = load(sav, "DEFAULT.NAM", &n);
    EXPECT_TRUE(nam != NULL && n == sizeof preset && memcmp(nam, preset, n) == 0);
    host_free(nam);
    uint8_t *sv = load(sav, "TORIL_FN_save.sav", &n);
    EXPECT_TRUE(sv == NULL);
    host_free(sv);
    EXPECT_EQ(N(5), N(crw_hp(0)));
    EXPECT_EQ(N(1), N(g_world.dgroup.combat_state));
    EXPECT_EQ(N(1), N(g_world.dgroup.enemy_present));
    EXPECT_EQ(N(10), N(g_world.dgroup.story_stage));

    static const int16_t stages[2] = {8, 10};
    for (int r = 0; r < 2; r++) {
        CASE_START("ru11b");
        finale_set();
        g_world.dgroup.story_stage = stages[r];
        key(1, K_ESC);
        run_parley();
        EXPECT_TRUE(R.opened);
        EXPECT_EQ(N(stages[r]), N(g_world.dgroup.story_stage));
        EXPECT_EQ(N(12), N(crw_hp(0)));
        uint8_t *s2 = load(sav, "TORIL_FN_save.sav", &n);
        EXPECT_TRUE(s2 == NULL);
        host_free(s2);
    }
}

// RU-12 (CP_243 F-8; TA:AD-18): saving 1 and a save-under record pushed before; ESC at the open:
// the erase stack empty at the open and at the close; saving 1 after.
UTEST(parley, RU_12_erase_stack)
{
    CASE_START("ru12");
    g_drawbuf_erase_enabled = 1;
    RECT r = {10, 150, 20, 160};
    drawbuf_erase_save(&r);
    ASSERT_EQ(N(1), N(tgt->n_erase));
    key(1, K_ESC);
    run_parley();
    EXPECT_TRUE(R.opened);
    EXPECT_EQ(N(0), N(at_open.n_erase));
    EXPECT_EQ(N(0), N(tgt->n_erase));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
}

// PS-4 (CP_243 F-1; sandbox): 3 lines exactly: no box; 4: one "MORE" box after line 3, then the
// reset on the chain (its bounds), the box cleared, line 4 at 73h; 6: one box; 7: two boxes, line
// 7 at 73h. Each line two ten-letter words.
UTEST(parley, PS_4_more)
{
    static const int lines_n[4] = {3, 4, 6, 7};
    static const int boxes[4] = {0, 1, 1, 2};
    for (int r = 0; r < 4; r++) {
        CASE_START("ps4");
        chain = chain_make(5);
        g_sf3.parley_buttons = chain;
        g_gui_bounds_x1 = 1;
        g_gui_bounds_y1 = 1;
        char text[256];
        size_t k = 0;
        static char words[14][16];
        for (int w = 0; w < 2 * lines_n[r]; w++) {
            memset(words[w], 'A' + w, 10);
            words[w][10] = '\0';
            memcpy(text + k, words[w], 10);
            k += 10;
            if (w + 1 < 2 * lines_n[r]) {
                text[k++] = ' ';
            }
        }
        text[k] = '\0';
        pressing = true;
        opened = true; // no panel: the acts are none, the presses from the start
        log_n = 0;
        parley_say(text);
        pressing = false;
        int got = 0;
        for (size_t i = 0; i < log_n && i < LOG_MAX; i++) {
            got += strcmp(log_names[i], "box: MORE") == 0 ? 1 : 0;
        }
        char row[32];
        snprintf(row, sizeof row, "PS-4 %d", lines_n[r]);
        EXPECT_EQ(N(boxes[r]), N(got));
        int first = (lines_n[r] - 1) / 3 * 3;
        static char shown[3][32];
        const char *ptrs[3];
        int n = 0;
        for (int l = first; l < lines_n[r]; l++) {
            snprintf(shown[n], sizeof shown[n], "%s %s%s", words[2 * l], words[2 * l + 1],
                     l + 1 < lines_n[r] ? " " : "");
            ptrs[n] = shown[n];
            n++;
        }
        EXPECT_TRUE(say_is(row, tgt->bits, ptrs, n));
        if (boxes[r] > 0) {
            EXPECT_EQ(N(BTN_X), N(g_gui_bounds_x1));
            EXPECT_EQ(N(BTN_Y), N(g_gui_bounds_y1));
        } else {
            EXPECT_EQ(N(1), N(g_gui_bounds_x1));
        }
        g_sf3.parley_buttons = NULL;
        gui_controls_free(chain);
    }
}

// ------------------------------------------------------------------------------- the trace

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

// TRC-1 (REQ-1.0.1 NFR-2; GD:Q-15): fired, A with r 96 (PREPARE TO DIE!), X: functions.tsv
// parley_run, parley_choices_show, parley_reply, parley_say in first-call order (SJ_TRACE_FN first
// in each); rand.tsv one draw.
UTEST(parley, TRC_1_trace)
{
    CASE_START("trc1");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc1/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    g_world.game.enemy_fired = 1;
    const Roll want[1] = {{1, 100, 96, 99}};
    g_rand.seed = SEED_OF(want);
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_A);
    key(3, K_X);
    run_parley();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(R.opened);
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[4] = {"parley_run", "parley_choices_show", "parley_reply",
                                         "parley_say"};
    long calls = 0;
    long rank[4] = {0};
    for (int i = 0; i < 4; i++) {
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        EXPECT_GE(N(calls), N(1));
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    const char *first = strstr(text, "\tdraw\t");
    EXPECT_TRUE(first != NULL);
    EXPECT_TRUE(first == NULL || strstr(first + 1, "\tdraw\t") == NULL);
    host_free(text);
}

// TRC-2 ([DR-1.0.1 #244] REQ-1.0.1 NFR-2; GD:Q-15; CP_244 §4): one session: parley 1 (hostility
// 0) A (a true rumour, the pick at rumor_next 0), B (choice 1: HELLO.), X; parley 2 D (the offer),
// A (YES), X: functions.tsv parley_reply, parley_talk_open, rumor_pick_index, rumor_read,
// parley_talk_reply, parley_trade_offer, parley_trade_reply in first-call order (SJ_TRACE_FN first
// in each), the four with 1 call; rand.tsv the runs' 8 draws. [DR-1.0.1 #279] Parley 2's X leaves
// the trade's menu, a second X closes the panel; trade_screen and trade_say follow
// parley_trade_reply, 1 call each (CP_279 §4).
UTEST(parley, TRC_2_trace)
{
    CASE_START("trc2");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc2/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    g_world.game.rumor_next = 0;
    const Roll want[6] = {{2, 100, 25, 99}, {3, 100, 0, 74},  {4, 100, 0, 49},
                          {5, 100, 0, 9},   {6, 100, 50, 99}, {7, 100, 75, 99}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_A);
    key(3, K_B);
    key(5, K_X);
    run_parley();
    bool first = R.opened;
    acts_clear();
    key(1, K_D);
    key(3, K_A);
    key(5, K_X);
    key(7, K_X); // [DR-1.0.1 #279]
    run_parley();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(first);
    EXPECT_TRUE(R.opened);
    EXPECT_TRUE(stream_is("TRC-2", seed, 8));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    // [DR-1.0.1 #279] trade_screen and trade_say after parley_trade_reply.
    static const char *const order[9] = {
        "parley_reply",       "parley_talk_open",  "rumor_pick_index",
        "rumor_read",         "parley_talk_reply", "parley_trade_offer",
        "parley_trade_reply", "trade_screen",      "trade_say"};
    long rank[9] = {0};
    for (int i = 0; i < 9; i++) {
        long calls = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        if (i == 1 || i >= 4) {
            EXPECT_EQ(N(1), N(calls));
        } else {
            EXPECT_GE(N(calls), N(1));
        }
        if (i > 0) {
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    int draws = 0;
    for (const char *at = strstr(text, "\tdraw\t"); at != NULL; at = strstr(at + 1, "\tdraw\t")) {
        draws++;
    }
    EXPECT_EQ(N(8), N(draws));
    host_free(text);
}

// TRC-3 ([DR-1.0.1 #245] REQ-1.0.1 NFR-2; GD:Q-15; CP_245 §4): RU-4's two tribute parleys in one
// session (the pay: fired, A, A, Enter, X; the take: morale -5, C, A, X): functions.tsv
// parley_reply, tribute_pay_haggle, cargo_transfer, tribute_take_haggle in first-call order
// (SJ_TRACE_FN first in each), the last three with 2 calls each; rand.tsv the runs' 14 draws.
UTEST(parley, TRC_3_trace)
{
    CASE_START("trc3");
    char dir[PATH_LEN];
    snprintf(dir, sizeof dir, "%s/trc3/trace", SCRATCH);
    ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
    g_party.crew[0].gold = 100000;
    g_world.enemy_crew.enemy_gold = 500;
    ASSERT_TRUE(CRG_PUT("DEFAULT.CRG", H_A) && CRG_PUT("OP.CRG", H_O1));
    g_world.game.enemy_fired = 1;
    g_world.game.enemy_tactic = 2;
    const Roll want[8] = {{1, 100, 0, 0},   {3, 50, 20, 49},   {4, 100, 0, 66}, {8, 50, 0, 24},
                          {9, 100, 40, 99}, {10, 100, 10, 99}, {13, 3, 1, 1},   {14, 75, 0, 49}};
    uint32_t seed = SEED_OF(want);
    ASSERT_NE(N(0), N(seed));
    g_rand.seed = seed;
    trace_enable(dir);
    trace_begin_run("SF3");
    key(1, K_A);
    key(3, K_A);
    key(4, K_ENTER);
    key(6, K_X);
    run_parley();
    bool first = R.opened;
    acts_clear();
    g_world.game.enemy_fired = 0;
    g_world.game.enemy_morale = -5;
    g_world.game.enemy_tactic = 2;
    key(1, K_C);
    key(3, K_A);
    key(6, K_X);
    run_parley();
    ASSERT_TRUE(trace_finish());
    EXPECT_TRUE(first);
    EXPECT_TRUE(R.opened);
    EXPECT_TRUE(stream_is("TRC-3", seed, 14));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/functions.tsv", dir);
    size_t size = 0;
    char *text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    static const char *const order[4] = {"parley_reply", "tribute_pay_haggle", "cargo_transfer",
                                         "tribute_take_haggle"};
    long rank[4] = {0};
    for (int i = 0; i < 4; i++) {
        long calls = 0;
        EXPECT_TRUE(trace_row(text, order[i], &calls, &rank[i]));
        if (i > 0) {
            EXPECT_EQ(N(2), N(calls));
            EXPECT_LT(N(rank[i - 1]), N(rank[i]));
        } else {
            EXPECT_GE(N(calls), N(2));
        }
    }
    host_free(text);
    snprintf(path, sizeof path, "%s/rand.tsv", dir);
    text = host_load_file(path, &size);
    ASSERT_TRUE(text != NULL);
    int draws = 0;
    for (const char *at = strstr(text, "\tdraw\t"); at != NULL; at = strstr(at + 1, "\tdraw\t")) {
        draws++;
    }
    EXPECT_EQ(N(14), N(draws));
    host_free(text);
}
#endif

#else

// ---------------------------------------------------- suite parley_exit: one process for each
// case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

static GADGET *x_chain;
static char x_actions[30];
static PARLEY x_state;

// No installation: the engine, the screen, a current game, the fight base, the crafted chain.
static void plain_begin(const char *leaf)
{
    if (!engine_start(NULL) || !screen_ready() || !place(leaf)) {
        exit(98);
    }
    fight_base();
    x_chain = chain_make(5);
    memset(&x_state, 0, sizeof x_state);
}

// X-1-X-4 (GD:RL-4, TA:AD-17): menus 3, 6, 8 and -1.
UTEST(parley_exit, X_1_menu_3)
{
    (void)utest_result;
    plain_begin("x1");
    mark("X-1");
    parley_choices_show(3, x_chain, x_actions, &x_state);
    fatal_returned();
}

UTEST(parley_exit, X_2_menu_6)
{
    (void)utest_result;
    plain_begin("x2");
    mark("X-2");
    parley_choices_show(6, x_chain, x_actions, &x_state);
    fatal_returned();
}

UTEST(parley_exit, X_3_menu_8)
{
    (void)utest_result;
    plain_begin("x3");
    mark("X-3");
    parley_choices_show(8, x_chain, x_actions, &x_state);
    fatal_returned();
}

UTEST(parley_exit, X_4_menu_minus_1)
{
    (void)utest_result;
    plain_begin("x4");
    mark("X-4");
    parley_choices_show(-1, x_chain, x_actions, &x_state);
    fatal_returned();
}

// X-5 (GD:RL-4): menu 4 with mode 6.
UTEST(parley_exit, X_5_mode_6)
{
    (void)utest_result;
    plain_begin("x5");
    x_state.mode = 6;
    mark("X-5");
    parley_choices_show(4, x_chain, x_actions, &x_state);
    fatal_returned();
}

// X-6, X-7 (AD-17 (c)): menu 0 (n 4) on a chain of 4 and of 3 buttons.
UTEST(parley_exit, X_6_chain_4)
{
    (void)utest_result;
    plain_begin("x6");
    GADGET *c = chain_make(4);
    mark("X-6");
    parley_choices_show(0, c, x_actions, &x_state);
    fatal_returned();
}

UTEST(parley_exit, X_7_chain_3)
{
    (void)utest_result;
    plain_begin("x7");
    GADGET *c = chain_make(3);
    mark("X-7");
    parley_choices_show(0, c, x_actions, &x_state);
    fatal_returned();
}

// X-8 (AD-17 (c)): the width-1 font, 110 characters: the line's write at index 110.
UTEST(parley_exit, X_8_line_110)
{
    (void)utest_result;
    plain_begin("x8");
    fonts_set(true);
    static char t[111];
    memset(t, 'M', 110);
    t[110] = '\0';
    mark("X-8");
    parley_say(t);
    fatal_returned();
}

// X-9 (CP_243 F-3): parley_reply without OPCREW.CRW (tactic 6): error_exit(1C0h).
UTEST(parley_exit, X_9_no_opcrew)
{
    (void)utest_result;
    plain_begin("x9");
    g_world.game.enemy_tactic = 6;
    mark("X-9");
    (void)parley_reply(3, x_chain, x_actions, &x_state);
    fatal_returned();
}

// X-10, X-11 (AD-17 (a)): parley_run at dist 0 with g_save_buffer, then save_op_buffer, NULL.
UTEST(parley_exit, X_10_no_save_buffer)
{
    (void)utest_result;
    plain_begin("x10");
    g_world.dgroup.enemy_dist = 0;
    g_save_buffer = NULL;
    g_sf3.save_op_buffer = save_op;
    mark("X-10");
    parley_run();
    fatal_returned();
}

UTEST(parley_exit, X_11_no_op_buffer)
{
    (void)utest_result;
    plain_begin("x11");
    g_world.dgroup.enemy_dist = 0;
    g_save_buffer = save_sf;
    g_sf3.save_op_buffer = NULL;
    mark("X-11");
    parley_run();
    fatal_returned();
}

// X-12 (CP_243 F-4): combat 1, picture 200 (no SHP200S0), ESC at the open: error_exit(40Bh); the
// sandbox.
UTEST(parley_exit, X_12_picture_200)
{
    (void)utest_result;
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
    if (!sandbox_setup(time_seen, "x12")) {
        exit(98);
    }
    acts_clear();
    key(1, K_ESC);
    g_world.game.enemy.picture = 200;
    mark("X-12");
    parley_run();
    fatal_returned();
}

// [DR-1.0.1 #244] X-13's seed: Borland's generator from 1, the first seed whose d100s are 45 or
// more, below 30, below 50 and below 10 (the kidding path with a true rumour, the pick at
// rumor_next); 0 when none below the bound.
static uint32_t x13_seed(void)
{
    static const int lo[4] = {45, 0, 0, 0};
    static const int hi[4] = {99, 29, 49, 9};
    for (uint32_t s = 1; s < 100000000u; s++) {
        uint32_t x = s;
        bool ok = true;
        for (int i = 0; ok && i < 4; i++) {
            x = x * 0x015A4E35u + 1u;
            int d = (int)((x >> 16) & 0x7FFF) * 100 / 0x8000;
            ok = d >= lo[i] && d <= hi[i];
        }
        if (ok) {
            return s;
        }
    }
    return 0;
}

// X-13 ([DR-1.0.1 #244] TA:AD-17 (c); CP_244 F-5 (c)): plain start, rum_install's 241-character
// texts, choice 2, mode 0, the kidding path: FATAL_PORT "parley_talk_reply" before the format.
UTEST(parley_exit, X_13_kidding_241)
{
    (void)utest_result;
    plain_begin("x13");
    if (!rum_install("x13", RUM_241)) {
        exit(98);
    }
    x_state.choice = 2;
    x_state.mode = 0;
    g_world.game.rumor_next = 0;
    g_rand.seed = x13_seed();
    if (g_rand.seed == 0) {
        exit(98);
    }
    mark("X-13");
    (void)parley_talk_reply(x_chain, x_actions, &x_state);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_parley: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
