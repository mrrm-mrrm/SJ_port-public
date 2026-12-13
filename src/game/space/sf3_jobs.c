// [DR-1.0.1 #278] game/space: OVL31, the cargo jobs (TA-1.0.1.9 §2, §4.1, §4.2, §4.7, §4.11, §12
// seams 1 and 3, AD-1, AD-4, AD-10, AD-12, AD-17; GD-1.0.1 RL-1, RL-8, PD-76, PD-82, PD-87, §13;
// IP-1.0.1.9 T-5.1; coding plan CP_278 D-1 to D-9): warehouse_action, the rule functions
// cargo_job_generate and cargo_job_load (on w, party and rng), cargo_job_manifest, cargo_job_draw
// and cargo_job_deliver, with the tables and strings only they read (TA-1.0.1.9 §4.2). The other
// four read g_world, g_party, g_sf3 and g_rand (§12 seam 3). GD:PD-82: the job's load adds no
// 32,768th line, by C4's cargo_file_append alone; GD:PD-76: the delivery's hold at full width;
// GD:PD-87: one test in the delivery's removal past the lines left. SJ_decomp src/sf3/OVL31.c and
// SF3's disassembly (linear 71460-72339; the jump table at OVL31:0EDA); docs/game/sf3-ports.md
// "Cargo jobs (the warehouses wrh<n>, OVL31)", "Quirks". None pushes a save-under record (AD-12;
// CP_278 F-8): the manifest draws straight onto the target, the boxes keep their own.
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL31's strings under their original names with their DGROUP offsets (SF3.bin; CP_278 C-2): this
// file is their only reader.
SPACE_STRING(str_job_port_umberguard, 11, "UMBERGUARD");                     /* 3FB9 */
SPACE_STRING(str_job_port_hissta, 7, "HISSTA");                              /* 3FC4 */
SPACE_STRING(str_job_port_athenar, 8, "ATHENAR");                            /* 3FCB */
SPACE_STRING(str_job_port_waterdeep, 10, "WATERDEEP");                       /* 3FD3 */
SPACE_STRING(str_job_port_minagwbe, 9, "MINAGWBE");                          /* 3FDD */
SPACE_STRING(str_job_port_cliveden, 12, "CLIVE'S DEN");                      /* 3FE6 */
SPACE_STRING(str_job_port_spindle, 12, "THE SPINDLE");                       /* 3FF2 */
SPACE_STRING(str_job_destination, 13, "DESTINATION:");                       /* 3FFE */
SPACE_STRING(str_job_fee, 5, "FEE:");                                        /* 400B */
SPACE_STRING(str_job_fee_fmt, 4, "%ld");                                     /* 4010 */
SPACE_STRING(str_job_tons_fmt, 15, "%s  %d.%d TONS");                        /* 4014 */
SPACE_STRING(str_job_tenth_tons_fmt, 14, "%s  0.%d TONS");                   /* 4023 */
SPACE_STRING(str_job_lbs_fmt, 11, "%s  %d LBS");                             /* 4031 */
SPACE_STRING(str_manifest_btn, 9, "manifest");                               /* 403C */
SPACE_STRING(str_job_default_crg, 12, "default.crg");                        /* 4045 */
SPACE_STRING(str_job_wrong_planet, 34, "YOU'RE ON THE WRONG PLANET BUDDY."); /* 4051 */
SPACE_STRING(str_job_other_port, 34, "THIS CARGO IS FOR THE OTHER PORT.");   /* 4073 */
SPACE_STRING(str_job_cargo_missing, 30, "SOME OF THE CARGO IS MISSING!");    /* 4095 */
SPACE_STRING(str_job_paid_fmt, 21, "YOU ARE PAID %ld GP.");                  /* 40B3 */
SPACE_STRING(str_job_fined_fmt, 22, "YOU ARE FINED %ld GP.");                /* 40C8 */
SPACE_STRING(str_job_fined_all_fmt, 61,
             "YOU ARE FINED %ld GP, AND THE REST OF YOU'RE CARGO IS TAKEN.");         /* 40DE */
SPACE_STRING(str_wrh, 4, "wrh");                                                      /* 411B */
SPACE_STRING(str_job_no_current_delivery, 21, "NO CURRENT DELIVERY.");                /* 411F */
SPACE_STRING(str_job_not_delivered, 42, "YOU HAVEN'T DELIVERED YOUR CURRENT CARGO."); /* 4134 */
SPACE_STRING(str_accept_cargo_job, 24, "DO YOU ACCEPT THIS JOB?");                    /* 415E */
SPACE_STRING(str_no_jobs_now, 23, "NO JOBS AVAILABLE NOW.");                          /* 4176 */

// The tables (TA-1.0.1.9 §4.2; CP_278 C-2). The port names by planet x 2 + port: the nine without a
// port of their own point at UMBERGUARD's NUL in the original, the empty name here.
enum { JOB_PORT_NAMES = 16, JOB_PLANET_DRAWS = 5, JOB_PLANET_PORTS = 8 };
static const char *const g_job_port_names[JOB_PORT_NAMES] = {str_job_port_umberguard,
                                                             "",
                                                             str_job_port_hissta,
                                                             str_job_port_athenar,
                                                             str_job_port_waterdeep,
                                                             "",
                                                             "",
                                                             "",
                                                             "",
                                                             "",
                                                             str_job_port_minagwbe,
                                                             "",
                                                             str_job_port_cliveden,
                                                             "",
                                                             str_job_port_spindle,
                                                             ""};                     /* 3F6C */
static const uint8_t g_job_planets[JOB_PLANET_DRAWS] = {0, 1, 2, 5, 6};               /* 3FAC */
static const uint8_t g_job_planet_ports[JOB_PLANET_PORTS] = {1, 2, 1, 0, 0, 1, 1, 0}; /* 3FB1 */

// The constants (CP_278 F-1 to F-7): the warehouse's actions and the captain; the boxes' and the
// texts' colours; the chance's floor, bonuses and their prestige bounds, the refusal's cost; the
// stream's range and the draws' spans; the job's lines, the lines divisor, the price limit's rate
// and base, the retry's keep, a ton's amount, the fee's rate, divisor and floor; the delivery's
// prestige divisors, cap and luck, the fine's shown word; the value's shift; the manifest's place,
// panel, area, EXIT id, control type and error code; the draw's columns and rows; the World's
// planets and a planet's name; the keys the manifest reads.
enum {
    ACTION_BUY = 1,
    ACTION_SELL = 2,
    ACTION_MANIFEST = 3,
    ACTION_DELIVER = 4,
    ACTION_JOB = 5,
    CAPTAIN = 0,
    JOB_COLOR = 0x20,
    JOB_VALUE = 0x0F,
    CHANCE_MIN = 7,
    CHANCE_LOSS = 30,
    PRESTIGE_HIGH = 79,
    BONUS_HIGH = 50,
    PRESTIGE_MID = 59,
    BONUS_MID = 40,
    PRESTIGE_LOW = 19,
    BONUS_LOW = 15,
    REFUSAL_COST = 20,
    RAND_RANGE = 0x8000,
    PERCENT = 100,
    JOB_IDS = 55,
    JOB_LINES = 8,
    LINES_DIV = 32,
    LIMIT_RATE = 1000,
    LIMIT_BASE = 1000,
    RETRY_KEEP = 20,
    JOB_TON = 4000,
    FEE_TIMES = 10,
    FEE_PER = 100,
    FEE_MIN = 1000,
    PAY_DIV = 2500,
    MISSING_DIV = 10000,
    PRESTIGE_MAX = 99,
    LUCK = 20,
    FINE_ALL_SHOWN = 0x20,
    FIX_SHIFT = 12,
    TENTHS = 10,
    LBS_MAX = 400,
    BOX_X = 0xB0,
    BOX_Y = 0x17,
    BOX_PANEL_D = 2,
    BOX_PANEL_W = 0x87,
    BOX_PANEL_H = 0x74,
    BOX_PANEL_FLAGS = 0x40,
    BOX_X2 = 0x13C,
    BOX_Y2 = 0x8D,
    BOX_EXIT = 0x14,
    BOX_TYPE_BUTTON = 1,
    ERR_MANIFEST = 0x94,
    DRAW_LABEL_X = 5,
    DRAW_NAME_X = 0x3E,
    DRAW_FEE_X = 0x1B,
    DRAW_ROW0 = 0x10,
    DRAW_ROW = 8,
    WORLD_PLANETS = 8,
    PLANET_NAME = sizeof g_world.dgroup.planets[0].name,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4
};
// The job amount's dividend, the dear price above which a line takes the record's amount, the
// value's bound for its small path and the generation's stop (CP_278 F-2).
static const int32_t JOB_AMOUNT_DIVIDEND = 4000000;
static const int32_t JOB_DEAR = 10000;
static const int32_t VALUE_BIG = 1000000;
static const int32_t JOB_STOP = 1000000;

_Static_assert(sizeof g_world.dgroup.planets / sizeof g_world.dgroup.planets[0] == WORLD_PLANETS,
               "the World's 8 planets");
_Static_assert(sizeof g_world.game.cargo_job.cargo_ids /
                       sizeof g_world.game.cargo_job.cargo_ids[0] ==
                   JOB_LINES,
               "+12A8: 8 ids");
_Static_assert(sizeof g_world.game.cargo_job == 0x28, "+12A4: the job's 40 bytes");
_Static_assert(sizeof((CARGO *)NULL)->name == 31, "a name's 31 bytes");

// rng's next draw scaled by span (r x span / 8000h, LXMUL@ and LDIV@ truncating, so a negative span
// gives 0 or less). A macro, so that a trace build records the draw under the ported function's
// name (sf3_shop.c's SHOP_DRAW).
#define JOBS_DRAW(rng, span) ((int16_t)((int32_t)brand_rand(rng) * (span) / RAND_RANGE))

// A byte, a word and a long as the original's signed values, without an implementation-defined
// conversion; a + b, a - b and a * b in 32 bits, as add/adc, sub/sbb and LXMUL@ wrap; a / b as
// Borland's LDIV@, truncating; LXLSH@ and LXRSH@ (arithmetic) by 12 (sf3_shop.c's, CP_278 D-1).
// No caller divides by 0 (F-7 (b)).
static int8_t jobs_s8(uint8_t v) { return v < 0x80u ? (int8_t)v : (int8_t)(-(int)(uint8_t)~v - 1); }
static int16_t jobs_s16(uint16_t v) { return v < 0x8000u ? (int16_t)v : (int16_t)(v - 0x10000L); }
static int32_t jobs_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }
static int32_t jobs_add(int32_t a, int32_t b) { return jobs_s32((uint32_t)a + (uint32_t)b); }
static int32_t jobs_sub(int32_t a, int32_t b) { return jobs_s32((uint32_t)a - (uint32_t)b); }
static int32_t jobs_mul(int32_t a, int32_t b) { return jobs_s32((uint32_t)a * (uint32_t)b); }
static int32_t jobs_ldiv(int32_t a, int32_t b)
{
    return jobs_s32((uint32_t)(uint64_t)((int64_t)a / (int64_t)b));
}
static int32_t jobs_shl12(int32_t v) { return jobs_s32((uint32_t)v << FIX_SHIFT); }
static int32_t jobs_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t fill = (u & 0x80000000u) != 0u ? ~(0xFFFFFFFFu >> FIX_SHIFT) : 0u;
    return jobs_s32((u >> FIX_SHIFT) | fill);
}

// x + d in 16 bits, as the original's coordinates.
static int16_t jobs_at(int16_t x, int32_t d)
{
    return jobs_s16((uint16_t)(uint32_t)((int32_t)x + d));
}

// CP_278 F-2, F-6 (D-1; R-3): a record's value from its amount (zero-extended) and price: a price
// below 1,000,000 (signed) gives ((amount << 12) / 4000 x price) >> 12, else price / 4000 x amount,
// 32 bits wrapping (the file-static pattern of shop_cargo_value).
static int32_t jobs_cargo_value(uint16_t amount, int32_t price)
{
    if (price < VALUE_BIG) {
        return jobs_sar12(jobs_mul(jobs_ldiv(jobs_shl12((int32_t)amount), JOB_TON), price));
    }
    return jobs_mul(jobs_ldiv(price, JOB_TON), (int32_t)amount);
}

// A box of text in 20h at (0, 0); one of fmt with a long, formatted in g_sprintf_buf.
static void jobs_box(const char *text) { gui_message_box(text, JOB_COLOR, 0, 0); }

static void jobs_box_ld(const char *fmt, int32_t value)
{
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, fmt, (long)value);
    jobs_box(g_sprintf_buf);
}

// ------------------------------------------------------------------------------ warehouse_action

// TA-1.0.1.9 §4.1, §4.7 (CP_278 D-2; F-1): the warehouse's button by the original's jump table
// (actions 1-5; any other nothing): 1 BUY shop_buy(number, "wrh", 0) and 2 SELL shop_sell(number,
// "wrh", 0), the captain's; 3 the manifest and 4 the delivery of an active job, else "NO CURRENT
// DELIVERY."; 5 with an active job "YOU HAVEN'T DELIVERED YOUR CURRENT CARGO.", else the offer.
// The offer's chance is the ledger's cargo_jobs, - 30 for a negative prestige (a signed byte), + 50
// above 79, + 40 above 59, + 15 above 19, at least 7; a draw of d100 below it generates the job
// (on g_world, g_party, g_rand), shows its manifest and asks "DO YOU ACCEPT THIS JOB?": OK loads it
// into the hold; NO zeroes the job and lowers cargo_jobs by 20 (below 20: to 0). Any other draw
// "NO JOBS AVAILABLE NOW.". Every box 20h at (0, 0); no dispatcher reset. It pushes no save-under
// record (AD-12).
// Original: SF3 warehouse_action (OVL31:0D4F)
void warehouse_action(int16_t action, int16_t number)
{
    SJ_TRACE_FN();
    CARGO_JOB *job = &g_world.game.cargo_job;
    switch (action) {
    case ACTION_BUY:
        shop_buy(number, (char *)str_wrh, CAPTAIN);
        return;
    case ACTION_SELL:
        shop_sell(number, (char *)str_wrh, CAPTAIN);
        return;
    case ACTION_MANIFEST:
        if (job->active != 0) {
            cargo_job_manifest();
        } else {
            jobs_box(str_job_no_current_delivery);
        }
        return;
    case ACTION_DELIVER:
        if (job->active != 0) {
            cargo_job_deliver();
        } else {
            jobs_box(str_job_no_current_delivery);
        }
        return;
    case ACTION_JOB:
        break;
    default:
        return;
    }
    if (job->active != 0) {
        jobs_box(str_job_not_delivered);
        return;
    }
    ROL *ledger = &g_sf3.port_ledger;
    int8_t prestige = g_party.crew[CAPTAIN].prestige;
    int16_t chance = ledger->cargo_jobs;
    if (prestige < 0) {
        chance = (int16_t)(chance - CHANCE_LOSS);
    } else if (prestige > PRESTIGE_HIGH) {
        chance = (int16_t)(chance + BONUS_HIGH);
    } else if (prestige > PRESTIGE_MID) {
        chance = (int16_t)(chance + BONUS_MID);
    } else if (prestige > PRESTIGE_LOW) {
        chance = (int16_t)(chance + BONUS_LOW);
    }
    if (chance < CHANCE_MIN) {
        chance = CHANCE_MIN;
    }
    if (JOBS_DRAW(&g_rand, PERCENT) >= chance) {
        jobs_box(str_no_jobs_now);
        return;
    }
    cargo_job_generate(&g_world, &g_party, &g_rand);
    cargo_job_manifest();
    if (gui_confirm_box(str_accept_cargo_job, JOB_COLOR) != 0) {
        cargo_job_load(&g_world);
        return;
    }
    memset(job, 0, sizeof *job);
    ledger->cargo_jobs =
        ledger->cargo_jobs < REFUSAL_COST ? 0 : (uint8_t)(ledger->cargo_jobs - REFUSAL_COST);
}

// ---------------------------------------------------------------------------- cargo_job_generate

// TA-1.0.1.9 §4.7, §4.11 (a rule function on w, party and rng; CP_278 D-3; F-2): the free space
// ship_cargo_space_free(w) x 4000 (32-bit; it sets w's cargo_load) first; the job zeroed, active 1.
// The planet a draw of the five job planets until it differs from w's dock planet; the port a draw
// of its ports (none: 0 without a draw). The lines prestige / 32 (truncating) q: q not 0 draws
// (q x r) / 8000h + 1 (0 or less from -64 down), else 1 without a draw. For each line while free is
// above 0 (signed): CARGO.CRG record (r x 55) / 8000h + 1 into one record kept across the lines
// (zeroed once: F-7 (d)), drawn again while its price is above prestige x 1000 + 1000 (signed) and
// a d100 above 20; its id the line's; the amount the low word of 4,000,000 / price for a price up
// to 10,000 (signed), else the record's; the total plus the record's value (its own amount and
// price); above 1,000,000 the line kept and the loop left, else free less the amount's signed
// word. The fee (total x 10) / 100 (32-bit wrap), at least 1000. GD:RL-1, §13: the hold is not
// otherwise tested. FATAL_PORT "cargo_job_generate" for a record priced 0, before the division.
// It reads and writes only w's ship and job, DEFAULT.CRG and CARGO.CRG, party's captain and rng.
// Original: SF3 cargo_job_generate (OVL31:042D)
void cargo_job_generate(World *w, PARTY *party, BorlandRand *rng)
{
    SJ_TRACE_FN();
    int32_t free_space = jobs_mul(ship_cargo_space_free(w), JOB_TON);
    CARGO_JOB *job = &w->game.cargo_job;
    memset(job, 0, sizeof *job);
    job->active = 1;
    do {
        job->planet = g_job_planets[JOBS_DRAW(rng, JOB_PLANET_DRAWS)];
    } while (job->planet == w->dgroup.dock_planet);
    uint8_t ports = g_job_planet_ports[job->planet];
    job->port = ports != 0 ? (uint8_t)JOBS_DRAW(rng, ports) : 0;
    int8_t prestige = party->crew[CAPTAIN].prestige;
    int16_t q = (int16_t)(prestige / LINES_DIV);
    int16_t lines = q != 0 ? jobs_s16((uint16_t)(JOBS_DRAW(rng, q) + 1)) : 1;
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    int32_t total = 0;
    for (int16_t i = 0; i < lines && free_space > 0; i++) {
        int32_t limit = jobs_add(jobs_mul(prestige, LIMIT_RATE), LIMIT_BASE);
        int16_t id = 0;
        do {
            id = (int16_t)(JOBS_DRAW(rng, JOB_IDS) + 1);
            cargo_read(id, &rec);
        } while (rec.price > limit && JOBS_DRAW(rng, PERCENT) > RETRY_KEEP);
        job->cargo_ids[i] = id;
        if (rec.price <= JOB_DEAR) {
            // F-7 (b): a record priced 0, which the original divided into 4,000,000.
            if (rec.price == 0) {
                proc_fatal(FATAL_PORT, 0, "cargo_job_generate");
            }
            job->amounts[i] = (uint16_t)(uint32_t)jobs_ldiv(JOB_AMOUNT_DIVIDEND, rec.price);
        } else {
            job->amounts[i] = rec.amount;
        }
        total = jobs_add(total, jobs_cargo_value(rec.amount, rec.price));
        if (total > JOB_STOP) {
            break;
        }
        free_space = jobs_sub(free_space, jobs_s16(job->amounts[i]));
    }
    int32_t fee = jobs_ldiv(jobs_mul(total, FEE_TIMES), FEE_PER);
    job->fee = fee < FEE_MIN ? FEE_MIN : fee;
}

// ---------------------------------------------------------------------------- cargo_job_manifest

// CP_278 F-4, F-7 (a) (D-4; TA-1.0.1.8 AD-17 (a)): MANIFEST's controls, each record's colour 20h
// (its word +10h; the original also zeroed its word +12h, which GUI_BUTTON has no field for: CP_268
// F-9) and its place moved by (B0h, 17h) in 16 bits; a control that is no button or has no record,
// through which the original wrote, is FATAL_PORT "cargo_job_manifest" first (MANIFEST.BTN holds
// one button).
static void jobs_manifest_place(GADGET *list)
{
    for (GADGET *g = list; g != NULL; g = g->next) {
        if (g->type != BOX_TYPE_BUTTON || g->data == NULL) {
            proc_fatal(FATAL_PORT, 0, "cargo_job_manifest");
        }
        ((GUI_BUTTON *)g->data)->color = JOB_COLOR;
        g->x = jobs_at(g->x, BOX_X);
        g->y = jobs_at(g->y, BOX_Y);
    }
}

// TA-1.0.1.9 §4.7 (CP_278 D-4; F-4, F-7 (a), (d)): the job's manifest. The cursor hidden, the panel
// redrawn, a zeroed panel (B2h, 19h) 87h x 74h, flags 40h, drawn raised; MANIFEST.BTN (NULL:
// error_exit(94h), kept: btn_load never gives NULL) placed (jobs_manifest_place), the dispatcher
// reset with it, drawn; (B0h, 17h)-(13Ch, 8Dh) marked; the job drawn (cargo_job_draw(B0h, 17h));
// presented, the cursor shown. Each tick: the cursor erased; an event's code kept (the word is
// written only on an event, kept across passes, starting at 0: R-4); ESC or a right release leaves
// at once, without the pass's cursor and present; with a code or g_gui_state, the dispatch with the
// first control's id, EXIT (14h) ending the loop after the pass's cursor and present. Then the
// panel redrawn, the chain after g_panel_last_button redrawn, MANIFEST freed; the cursor stays
// shown; no dispatcher reset. The event and the result are zeroed once (CP_236 F-8). FATAL_PORT
// "cargo_job_manifest" for a NULL g_panel_last_button at the close, before the read. It pushes no
// save-under record (AD-12).
// Original: SF3 cargo_job_manifest (OVL31:01FC)
void cargo_job_manifest(void)
{
    SJ_TRACE_FN();
    mouse_hide();
    button_panel_redraw();
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = BOX_X + BOX_PANEL_D;
    panel.y = BOX_Y + BOX_PANEL_D;
    panel.w = BOX_PANEL_W;
    panel.h = BOX_PANEL_H;
    panel.flags = BOX_PANEL_FLAGS;
    gui_draw_panel(&panel, 0);
    GADGET *list = btn_load(str_manifest_btn);
    if (list == NULL) {
        error_exit(ERR_MANIFEST);
    }
    jobs_manifest_place(list);
    (void)gui_dispatch(list, NULL, NULL, -1);
    gui_draw_controls(list);
    RECT r = {BOX_X, BOX_Y, BOX_X2, BOX_Y2};
    drawbuf_mark_dirty(&r);
    cargo_job_draw(BOX_X, BOX_Y);
    drawbuf_present();
    mouse_show();
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    int16_t code = 0;
    bool done = false;
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        mouse_cursor_erase();
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's cursor and present
            }
        }
        if ((code != 0 || g_gui_state != 0) && gui_dispatch(list, &res, &ev, list->id) != 0 &&
            res.id == BOX_EXIT) {
            done = true;
        }
        mouse_cursor_draw();
        drawbuf_present();
    }
    button_panel_redraw();
    // F-7 (a): no panel button, whose next the original read.
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "cargo_job_manifest");
    }
    gui_redraw_buttons(g_panel_last_button->next);
    gui_controls_free(list);
}

// ------------------------------------------------------------------------------- cargo_job_draw

// TA-1.0.1.9 §4.7 (CP_278 D-4; F-3, F-7 (c), (d)): the job of g_world from (x, y), each place a
// 16-bit sum: "DESTINATION:" at (x + 5, y + 10h) in 20h; the job planet's name (copied NUL-ended)
// at (x + 3Eh, y + 10h) and the port's name, g_job_port_names[planet x 2 + port], at (x + 3Eh, y +
// 18h), in 0Fh; "FEE:" at (x + 5, y + 20h) in 20h, the fee "%ld" at (x + 1Bh, y + 20h) in 0Fh. Then
// each line while its id is not 0 (at most 8), 8 px down from y + 28h at x + 5 in 0Fh: CARGO.CRG
// record id (one record kept across the lines, zeroed once) with the line's amount, at least 4000
// (unsigned) "%s  %d.%d TONS" of its name, amount / 4000 and the remainder x 10 as a signed word /
// 4000 (so a remainder of 3277 or more shows a negative tenth); at least 400 "%s  0.%d TONS" of the
// word amount x 10 / 4000 (unsigned); else "%s  %d LBS". FATAL_PORT "cargo_job_draw", none of which
// the shipped game forms, before any draw: a job planet above 7, a port name index above 15; before
// its format: a line's name without a NUL in its 31 bytes.
// Original: SF3 cargo_job_draw (OVL31:0000)
void cargo_job_draw(int16_t x, int16_t y)
{
    SJ_TRACE_FN();
    const CARGO_JOB *job = &g_world.game.cargo_job;
    unsigned index = (unsigned)job->planet * 2u + job->port;
    // F-7 (c): past g_planets and past g_job_port_names' copy.
    if (job->planet >= WORLD_PLANETS || index >= JOB_PORT_NAMES) {
        proc_fatal(FATAL_PORT, 0, "cargo_job_draw");
    }
    int16_t row = DRAW_ROW0;
    text_draw_shadowed(jobs_at(x, DRAW_LABEL_X), jobs_at(y, row), JOB_COLOR, str_job_destination);
    char name[PLANET_NAME + 1];
    memcpy(name, g_world.dgroup.planets[job->planet].name, PLANET_NAME);
    name[PLANET_NAME] = '\0';
    text_draw_shadowed(jobs_at(x, DRAW_NAME_X), jobs_at(y, row), JOB_VALUE, name);
    row = (int16_t)(row + DRAW_ROW);
    text_draw_shadowed(jobs_at(x, DRAW_NAME_X), jobs_at(y, row), JOB_VALUE,
                       g_job_port_names[index]);
    row = (int16_t)(row + DRAW_ROW);
    text_draw_shadowed(jobs_at(x, DRAW_LABEL_X), jobs_at(y, row), JOB_COLOR, str_job_fee);
    snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_job_fee_fmt, (long)job->fee);
    text_draw_shadowed(jobs_at(x, DRAW_FEE_X), jobs_at(y, row), JOB_VALUE, g_sprintf_buf);
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    for (int i = 0; i < JOB_LINES && job->cargo_ids[i] != 0; i++) {
        cargo_read(job->cargo_ids[i], &rec);
        rec.amount = job->amounts[i];
        row = (int16_t)(row + DRAW_ROW);
        // F-7 (c): a name without a NUL, which "%s" read past.
        if (memchr(rec.name, '\0', sizeof rec.name) == NULL) {
            proc_fatal(FATAL_PORT, 0, "cargo_job_draw");
        }
        if (rec.amount >= JOB_TON) {
            uint16_t tons = (uint16_t)(rec.amount / JOB_TON);
            uint16_t rem = (uint16_t)(rec.amount - tons * JOB_TON);
            int16_t tenth = (int16_t)(jobs_s16((uint16_t)(rem * TENTHS)) / JOB_TON);
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_job_tons_fmt, rec.name, (int)tons,
                     (int)tenth);
        } else if (rec.amount >= LBS_MAX) {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_job_tenth_tons_fmt, rec.name,
                     (int)((uint16_t)(rec.amount * TENTHS) / JOB_TON));
        } else {
            snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_job_lbs_fmt, rec.name,
                     (int)rec.amount);
        }
        text_draw_shadowed(jobs_at(x, DRAW_LABEL_X), jobs_at(y, row), JOB_VALUE, g_sprintf_buf);
    }
}

// ------------------------------------------------------------------------------- cargo_job_load

// TA-1.0.1.9 §4.7, §4.11 (a rule function on w; CP_278 D-5; F-5): each of w's job lines while its
// id is not 0 (at most 8): CARGO.CRG record id (one record kept across the lines, zeroed once:
// F-7 (d)) with the line's amount appended to DEFAULT.CRG. GD:RL-1, §13: the hold is not tested and
// cargo_load is not recomputed. It reads only w's job and CARGO.CRG, and writes DEFAULT.CRG.
// Original: SF3 cargo_job_load (OVL31:03CE)
void cargo_job_load(World *w)
{
    SJ_TRACE_FN();
    const CARGO_JOB *job = &w->game.cargo_job;
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    for (int i = 0; i < JOB_LINES && job->cargo_ids[i] != 0; i++) {
        cargo_read(job->cargo_ids[i], &rec);
        rec.amount = job->amounts[i];
        // [DR-1.0.1 #278] GD:PD-82, TA-1.0.1.9 §4.7: a hold of 32,767 lines takes no line, by
        // C4's cargo_file_append alone; no refusal is shown and no gold moves (no gold is paid).
        cargo_file_append(&rec, str_job_default_crg);
    }
}

// ---------------------------------------------------------------------------- cargo_job_deliver

// TA-1.0.1.9 §4.7 (CP_278 D-6; F-6, F-7 (d)): the delivery of g_world's job at the dock. A job
// planet other than the dock planet "YOU'RE ON THE WRONG PLANET BUDDY.", a port other than the dock
// port button "THIS CARGO IS FOR THE OTHER PORT.", each returning at once. Else DEFAULT.CRG loaded
// (its count 0 for a missing file); for each line while its id is not 0 (at most 8) the hold's
// first record of its id: holding at least the line's amount (unsigned) it gives it, the line 0;
// else the line keeps the rest, the record 0, and the missing value grows by the value of CARGO.CRG
// record id (its own amount and price: one record kept across the lines, zeroed once); no record
// adds the same. Paid in full when nothing is missing, or when the fee is above the missing value
// (signed) and a d100 is below 20: the gold plus the fee, "YOU ARE PAID %ld GP.", prestige + (fee /
// 2500)'s low byte + 1 as a byte, then above 99 (signed) 99. Else prestige - ((missing / 10000)'s
// low byte + 1) as a byte, "SOME OF THE CARGO IS MISSING!"; a fee of at least the missing value
// pays the fee less it ("YOU ARE PAID %ld GP."), else the fine (missing - fee): above the gold
// (signed) the gold 0, the hold emptied and "YOU ARE FINED 32 GP, AND THE REST OF YOU'RE CARGO IS
// TAKEN." (the original's pushed 20h, 0), else "YOU ARE FINED %ld GP." and the gold less it. The
// job zeroed; the emptied lines removed (GD:PD-87 below); DEFAULT.CRG saved with the count;
// ship_cargo_space_free(&g_world); the hold freed. 32-bit sums wrap; every box 20h at (0, 0).
// GD:RL-1, §13 (kept): the missing line's whole value, the 32, the prestige that wraps, the record
// moved into a removed one's place left untested. Original: SF3 cargo_job_deliver (OVL31:07A9)
void cargo_job_deliver(void)
{
    SJ_TRACE_FN();
    CARGO_JOB *job = &g_world.game.cargo_job;
    CHARACTER *capt = &g_party.crew[CAPTAIN];
    if (job->planet != g_world.dgroup.dock_planet) {
        jobs_box(str_job_wrong_planet);
        return;
    }
    if (job->port != g_world.dgroup.dock_port_button) {
        jobs_box(str_job_other_port);
        return;
    }
    int16_t count = 0; // F-7 (d): a missing DEFAULT.CRG leaves it unset
    CARGO *hold = cargo_file_load(str_job_default_crg, &count);
    int32_t missing = 0;
    CARGO rec;
    memset(&rec, 0, sizeof rec);
    for (int i = 0; i < JOB_LINES && job->cargo_ids[i] != 0; i++) {
        bool found = false;
        // [DR-1.0.1 #278] GD:PD-76, TA-1.0.1.9 §4.7: the hold's records at full width (the
        // original's 16-bit offsets wrapped from record 705).
        for (int16_t j = 0; j < count; j++) {
            CARGO *c = &hold[j];
            if (c->id != job->cargo_ids[i]) {
                continue;
            }
            found = true;
            if (c->amount >= job->amounts[i]) {
                c->amount = (uint16_t)(c->amount - job->amounts[i]);
                job->amounts[i] = 0;
            } else {
                job->amounts[i] = (uint16_t)(job->amounts[i] - c->amount);
                c->amount = 0;
                cargo_read(job->cargo_ids[i], &rec);
                missing = jobs_add(missing, jobs_cargo_value(rec.amount, rec.price));
            }
            break;
        }
        if (!found) {
            cargo_read(job->cargo_ids[i], &rec);
            missing = jobs_add(missing, jobs_cargo_value(rec.amount, rec.price));
        }
    }
    // The original's luck word is the lines walked, at least 1 whenever something is missing,
    // unless the draw sets it.
    bool paid = missing == 0;
    if (!paid && job->fee > missing) {
        paid = JOBS_DRAW(&g_rand, PERCENT) < LUCK;
    }
    if (paid) {
        capt->gold = jobs_add(capt->gold, job->fee);
        jobs_box_ld(str_job_paid_fmt, job->fee);
        uint8_t raised = (uint8_t)((uint32_t)jobs_ldiv(job->fee, PAY_DIV) +
                                   (uint32_t)(uint8_t)capt->prestige + 1u);
        capt->prestige = jobs_s8(raised);
        if (capt->prestige > PRESTIGE_MAX) {
            capt->prestige = PRESTIGE_MAX;
        }
    } else {
        uint8_t loss = (uint8_t)((uint32_t)jobs_ldiv(missing, MISSING_DIV) + 1u);
        capt->prestige = jobs_s8((uint8_t)((uint8_t)capt->prestige - loss));
        jobs_box(str_job_cargo_missing);
        if (job->fee >= missing) {
            job->fee = jobs_sub(job->fee, missing);
            capt->gold = jobs_add(capt->gold, job->fee);
            jobs_box_ld(str_job_paid_fmt, job->fee);
        } else {
            int32_t fine = jobs_sub(missing, job->fee);
            if (fine > capt->gold) {
                capt->gold = 0;
                count = 0;
                jobs_box_ld(str_job_fined_all_fmt, FINE_ALL_SHOWN);
            } else {
                snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_job_fined_fmt, (long)fine);
                capt->gold = jobs_sub(capt->gold, fine);
                jobs_box(g_sprintf_buf);
            }
        }
    }
    memset(job, 0, sizeof *job);
    // [DR-1.0.1 #278] GD:PD-87, TA-1.0.1.9 §4.7, AD-17: the original's removal, si from 0 while
    // below the count before the loop; a record of amount 0 moves the records after it down one
    // place while si is below count - 1 and lowers the count; si then rises, so the record moved
    // into si is not tested (kept). The one added test: at si = count or more (the bytes the moves
    // left past the lines left), a record of amount 0 changes nothing while record count - 1, the
    // last line left, holds cargo (the original dropped it). Count is at least 1 at every step.
    // [DR-1.0.1 #278] GD:PD-76, TA-1.0.1.9 §4.7: the moves at full width.
    int16_t n = count;
    for (int16_t si = 0; si < n; si++) {
        if (hold[si].amount != 0) {
            continue;
        }
        if (si >= count && hold[count - 1].amount != 0) {
            continue;
        }
        if (si < count - 1) {
            memmove(&hold[si], &hold[si + 1], (size_t)(count - si - 1) * sizeof *hold);
        }
        count = (int16_t)(count - 1);
    }
    cargo_file_save(hold, str_job_default_crg, count);
    (void)ship_cargo_space_free(&g_world);
    if (hold != NULL) {
        mem_free(hold, NULL);
    }
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
