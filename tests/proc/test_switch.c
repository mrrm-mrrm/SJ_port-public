// [DR-1.0.1 #37] [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #57] proc.switch (TA-1.0.1.1 §4.2, §8;
// coding plan CP_37 §4): U§4.2's steps and U§4.10's fatal exits through app_dispatch with fake
// entries, handlers, resets and audio stop, and the original's ten registry slots (SJ_decomp
// src/common/shutdown.c). Fakes append a word to a text log, compared whole after the dispatch or
// pass returns; no assertion runs inside an entry or a handler. Slots are observed only through
// pass logs and drops. Built a second time with PROC_SWITCH_EXITS as test_proc_switch_exits, whose
// switch_exit cases end the process; CTest runs each through tests/app/expect_exit.cmake. #42
// (coding plan CP_42 §4) adds app_start's resets and quit handler, lib_init's slots and steps
// (SJ_decomp src/common/lib_init.c), the random stream at each entry and every C1 module's program
// image after a switch. Its cases follow the older ones in file order: lib_init_mouse is the one
// real-time case and comes before the virtual-time ones (virtual time is one-way per process);
// entries record what they see into statics, which the case asserts after app_dispatch returns.
// #53 (coding plan CP_53 §4) adds C2's mem_reset after C1's four resets and engine/mem's blocks to
// the program image: the switch and the quit free them (TA-1.0.1.2 §4, AD-16). #57 (coding plan
// CP_57 §4) puts engine/files' files_reset between C1's resets and mem_reset. [DR-1.0.1 #77] #77
// (coding plan CP_77 §4, D-11): lib_init loads the three synthetic fonts, which start_case writes
// and makes the installation; text_reset follows mem_reset, the ten fields of engine/text are in
// the program image, and lib_init's font order and place are observed in a dispatch. [DR-1.0.1 #79]
// #79 (coding plan CP_79 S6): anim_reset follows text_reset and g_mda_dirty_rect is in the image.
// [DR-1.0.1 #82] #82 (coding plan CP_82 S6): gui_reset follows anim_reset and the four gui bounds
// are in the image; lib_init(3) calls gui_init after the fonts (TRC-2, SJPORT_TRACE only).
// [DR-1.0.1 #83] #83 (coding plan CP_83 S6, D-17): g_gui_active and g_gui_default_id are in the
// image (SWI-1). [DR-1.0.1 #84] #84 (coding plan CP_84 S7, D-19): the status box's rectangle and
// layer, g_screen_buttons, g_panel_last_button and g_view_rect are in the image (SWI-1).
// [DR-1.0.1 #96] #96 (coding plan CP_96 D-12): shared_reset follows gui_reset, game/shared's state
// is in the image, and the save buffer's depth is seen across the switch through its file names.
// [DR-1.0.1 #104] #104 (coding plan CP_104 D-9, SWI-1): the scroller's six private globals are in
// the image, read and set through game/shared/shared_test.h. [DR-1.0.1 #106] #106 (coding plan
// CP_106 D-10, APP-1, SWI-1): title_reset follows shared_reset, and every field of game/title's
// g_sj is in the image. [DR-1.0.1 #126] #126 (coding plan CP_126 D-9, SWI-1, SWI-2): world_reset
// comes between gui_reset and shared_reset, and game/world's g_world (its .GSF bytes, the owners
// and both weapons_items) is in the image, beside g_party, which world_reset now restores.
// [DR-1.0.1 #131] #131 (coding plan CP_131 D-11, SW-1, SW-2): space_reset follows title_reset, and
// game/space's g_sf3 is in the image. [DR-1.0.1 #142] #142 (coding plan CP_142 SW-1): C6's fields
// of g_sf3 are in the image, the six initialized ones at their values (TA-1.0.1.6 §4.2).
// [DR-1.0.1 #143] #143 (coding plan CP_143 SW-1): the calendar's lists are in the image: a switch
// leaves both empty (TA-1.0.1.6 §4.3, §4.9).
// [DR-1.0.1 #173] #173 (coding plan CP_173 §4): g_world's enemy crew table, all 144 entries, is in
// the image (TA-1.0.1.5 §4.2, §8).
// [DR-1.0.1 #219] #219 (coding plan CP_219 SW-1): C8's six fields of g_sf3 are in the image,
// enemy_turn_rate at 1 and parley_mode at -1 (TA-1.0.1.8 §4.2).
// [DR-1.0.1 #265] #265 (coding plan CP_265 SW-1): C9's port_ledger of g_sf3 is in the image, zero
// (TA-1.0.1.9 §4.2).
// [DR-1.0.1 #300] #300 (coding plan CP_300 APP-1, SW-1): app_start adds game/deck's deck_reset
// right after space_reset, and OTC's g_otc is in the image, msg_lines at 4 (TA-1.0.1.10 §4.2).
// [DR-1.0.1 #345] #345 (coding plan CP_345 D-6, SW-GO): switch.game_over_to_sj runs the real
// game_over twice (reasons 0 and 5) from fake SF3 entries; start_case's installation gains the
// endings' synthetic files (NEBULA1.PCX, DEFSF0.MSH, FINALE.BDA, FINALE0.MSH), and R1 calls a
// case's probe (NULL in every other case).
// [DR-1.0.1 #374] #374 (coding plan CP_374 §4, SW-1-SW-4): app_start makes audio_stop the audio
// stop and adds audio_reset last, right after deck_reset (TA-1.0.1.12 §4.2); start_case sets the
// fake stop again after app_start, so every log is as before. switch.sound_flag_lib_init and
// switch.audio_across_exec run Mel in virtual time on a built song and library.
// [DR-1.0.1 #377] #377 (coding plan CP_377 §4 SW-5): switch.song_stopped_at_a_switch records a
// trace session's music.tsv across an exec: the song's stop row in the ending run, Mel down at the
// next entry (GD:RL-9; TA-1.0.1.12 §4.8).

// main's getenv is the C library's; MSVC's CRT asks for _dupenv_s instead, which is not portable C
// (TA-1.0.1 AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "app/app.h"
#include "audio/audio.h"
#include "audio/audio_test.h" // [DR-1.0.1 #374]
// [DR-1.0.1 #79]
#include "engine/anim/anim.h"
// [DR-1.0.1 #77]
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
// [DR-1.0.1 #82]
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/proc/proc_test.h"
// [DR-1.0.1 #77]
#include "engine/text/text.h"
#include "engine/text/text_test.h"
#include "engine/tick/tick.h"
// [DR-1.0.1 #82] CP_82 TRC-2.
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/deck/deck.h"
#include "game/shared/shared.h"
// [DR-1.0.1 #104]
#include "game/shared/shared_test.h"
#include "game/space/space.h"
#include "game/title/title.h"
// [DR-1.0.1 #126]
#include "game/world/world.h"
#include "host/host.h"
#include "host/host_test.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// [DR-1.0.1 #77] The scratch folder (tests/CMakeLists.txt; CP_77 D-11).
#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

// ------------------------------------------------------------------------------------- the log

static char test_log[2048];

static void log_word(const char *word)
{
    size_t len = strlen(test_log);
    snprintf(test_log + len, sizeof test_log - len, "%s%s", len > 0 ? " " : "", word);
}

static void log_sf3(int16_t start_mode)
{
    char word[32];
    snprintf(word, sizeof word, "sf3:%d", start_mode);
    log_word(word);
}

static void log_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    char word[48];
    snprintf(word, sizeof word, "otc:%d,%d,%d", our_type, enemy_type, refusal);
    log_word(word);
}

// A logging handler: a function that appends its own name.
#define LOGGING_HANDLER(name)                                                                      \
    static void name(void) { log_word(#name); }

// [DR-1.0.1 #345] R1 logs, then calls the case's probe: NULL but in switch.game_over_to_sj, which
// reads the state an ending leaves before the module resets (R1 is added before them: CP_345 D-6).
static void (*r1_probe)(void);

static void R1(void)
{
    log_word("R1");
    if (r1_probe != NULL) {
        r1_probe();
    }
}

LOGGING_HANDLER(R2)
LOGGING_HANDLER(A)
LOGGING_HANDLER(B)
LOGGING_HANDLER(C)
LOGGING_HANDLER(D)
LOGGING_HANDLER(E)
LOGGING_HANDLER(G)
LOGGING_HANDLER(G2)
LOGGING_HANDLER(M)
LOGGING_HANDLER(V)
LOGGING_HANDLER(S)
LOGGING_HANDLER(W)
LOGGING_HANDLER(X)
LOGGING_HANDLER(Z)
LOGGING_HANDLER(L0)
LOGGING_HANDLER(L2)
LOGGING_HANDLER(L4)
LOGGING_HANDLER(H0)
LOGGING_HANDLER(H1)
LOGGING_HANDLER(H2)
LOGGING_HANDLER(H3)
LOGGING_HANDLER(H4)
LOGGING_HANDLER(H5)
LOGGING_HANDLER(H6)
LOGGING_HANDLER(H7)
LOGGING_HANDLER(H8)
LOGGING_HANDLER(H9)

static void (*const ten_handlers[10])(void) = {H0, H1, H2, H3, H4, H5, H6, H7, H8, H9};

static void fake_stop(void) { log_word("stop"); }

// A fresh case: empty slots and log, the audio stop, and the resets R1, R2 (added once: D-3).
static void test_begin(ProcHook stop)
{
    shutdown_init();
    test_log[0] = '\0';
    r1_probe = NULL; // [DR-1.0.1 #345]
    proc_set_audio_stop(stop);
    proc_add_reset(R1);
    proc_add_reset(R2);
}

// The ten slots are empty: ten registrations all take a slot and run, slot 9 first.
static bool slots_all_free(void)
{
    test_log[0] = '\0';
    for (int i = 0; i < 10; i++) {
        shutdown_register(ten_handlers[i], "ten");
    }
    shutdown_run_all();
    bool free_before = strcmp(test_log, "H9 H8 H7 H6 H5 H4 H3 H2 H1 H0") == 0;
    shutdown_init();
    test_log[0] = '\0';
    return free_before;
}

static const ModuleRequest REQUEST_SJ = {.module = MODULE_SJ};

// ------------------------------------------------------------------------------- registry cases

UTEST(switch, resets_once)
{
    test_begin(fake_stop);
    proc_add_reset(R1);
    proc_add_reset(NULL);
    proc_run_resets();
    EXPECT_STREQ("R1 R2", test_log);
}

// The two functions of identical code (D-14): a Release link without /OPT:NOICF folds them into one
// address, so unregistering one would clear the other's slot.
static void empty_1(void) {}
static void empty_2(void) {}

UTEST(switch, slots)
{
    test_begin(fake_stop);
    // The lowest free slot; a pass from slot 9 down to 0; the handlers stay registered.
    shutdown_register(A, "A");
    shutdown_register(B, "B");
    shutdown_register(C, "C");
    shutdown_run_all();
    EXPECT_STREQ("C B A", test_log);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("C B A", test_log);

    // A cleared slot is reused: D takes B's slot 1, so it runs after the older C.
    shutdown_unregister(B);
    shutdown_register(D, "D");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("C D A", test_log);

    // An unknown handler unregistered, NULL registered and unregistered: nothing changes.
    shutdown_unregister(Z);
    shutdown_register(NULL, "null");
    shutdown_unregister(NULL);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("C D A", test_log);

    // Full: the 11th registration is dropped; after one unregister it takes the freed slot.
    shutdown_init();
    for (int i = 0; i < 10; i++) {
        shutdown_register(ten_handlers[i], "ten");
    }
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("H9 H8 H7 H6 H5 H4 H3 H2 H1 H0", test_log);
    shutdown_register(X, "X");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("H9 H8 H7 H6 H5 H4 H3 H2 H1 H0", test_log);
    shutdown_unregister(H3);
    shutdown_register(X, "X");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("H9 H8 H7 H6 H5 H4 X H2 H1 H0", test_log);

    // A handler held twice: one unregister clears the lowest slot only.
    shutdown_init();
    shutdown_register(A, "A");
    shutdown_register(A, "A");
    shutdown_register(B, "B");
    shutdown_unregister(A);
    shutdown_register(C, "C");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("B A C", test_log);

    // Identical handlers kept apart (C17 6.5.9p6): empty_2 in slot 3 is cleared, not empty_1 in
    // slot 1, so X takes slot 3.
    shutdown_init();
    shutdown_register(L0, "L0");
    shutdown_register(empty_1, "E1");
    shutdown_register(L2, "L2");
    shutdown_register(empty_2, "E2");
    shutdown_register(L4, "L4");
    shutdown_unregister(empty_2);
    shutdown_register(X, "X");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("L4 X L2 L0", test_log);

    // shutdown_init clears all ten.
    shutdown_init();
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("", test_log);
    EXPECT_TRUE(slots_all_free());
}

// D unregisters itself and E (a lower slot) during the pass.
static void D_clears(void)
{
    log_word("D");
    shutdown_unregister(D_clears);
    shutdown_unregister(E);
}

static bool registered_g;

// F registers G once, into the lowest free slot, below or above itself.
static void F_registers(void)
{
    log_word("F");
    if (!registered_g) {
        registered_g = true;
        shutdown_register(G, "G");
    }
}

static void F2_registers(void)
{
    log_word("F2");
    if (!registered_g) {
        registered_g = true;
        shutdown_register(G2, "G2");
    }
}

UTEST(switch, pass_live)
{
    test_begin(fake_stop);
    // A cleared lower slot is not called later in the same pass.
    shutdown_register(E, "E");
    shutdown_register(D_clears, "D");
    shutdown_run_all();
    EXPECT_STREQ("D", test_log);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("", test_log);

    // A lower slot filled during the pass is called in it: G takes slot 0 below F.
    shutdown_init();
    registered_g = false;
    shutdown_register(A, "A");
    shutdown_register(B, "B");
    shutdown_register(F_registers, "F");
    shutdown_unregister(A);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("F B G", test_log);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("F B G", test_log);

    // A higher slot filled during the pass waits for the next: G2 takes slot 1 above F2.
    shutdown_init();
    registered_g = false;
    shutdown_register(F2_registers, "F2");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("F2", test_log);
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("G2 F2", test_log);
}

UTEST(switch, placeholders)
{
    test_begin(fake_stop);
    // lib_init(3)'s slots (TA-1.0.1.1 §4.8): M stands for sound_shutdown, V for video_shutdown,
    // D for decomp_buffer_free; then two game handlers fill the table, as SF3's wildspace screen.
    shutdown_register(proc_placeholder_handler, "mem");
    shutdown_register(proc_placeholder_handler, "input: get");
    shutdown_register(M, "MEL");
    shutdown_register(V, "video");
    shutdown_register(proc_placeholder_handler, "mouse");
    shutdown_register(D, "DECOMP");
    shutdown_register(proc_placeholder_handler, "VMEM");
    shutdown_register(proc_placeholder_handler, "deinitlib");
    shutdown_register(S, "sysmenu");
    shutdown_register(W, "sf");
    shutdown_register(X, "X");
    shutdown_run_all();
    EXPECT_STREQ("W S D V M", test_log);

    // An exec site's shutdown_unregister(video_shutdown): X then takes the video slot.
    shutdown_unregister(V);
    shutdown_register(X, "X");
    test_log[0] = '\0';
    shutdown_run_all();
    EXPECT_STREQ("W S D X M", test_log);

    // The placeholder does nothing: called directly, the log and the next pass are unchanged.
    test_log[0] = '\0';
    proc_placeholder_handler();
    EXPECT_STREQ("", test_log);
    shutdown_run_all();
    EXPECT_STREQ("W S D X M", test_log);
}

// ---------------------------------------------------------------------------- dispatch cases

static int chain_sj_calls;

// E1-E4 and X1 (SJ:exe-flow.md "The chain").
static void chain_sj(void)
{
    log_word("sj");
    if (chain_sj_calls++ == 0) {
        shutdown_register(A, "A");
        shutdown_register(B, "B");
        ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
        proc_exec(&next);
    }
}

static void chain_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    if (start_mode == 3) {
        shutdown_register(C, "C");
        ModuleRequest next = {
            .module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 6, .otc_refusal = 100};
        proc_exec(&next);
    }
    proc_exec(&REQUEST_SJ);
}

static void chain_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    log_otc(our_type, enemy_type, refusal);
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 2};
    proc_exec(&next);
}

UTEST(switch, chain)
{
    test_begin(fake_stop);
    chain_sj_calls = 0;
    const ModuleEntries entries = {chain_sj, chain_sf3, chain_otc};
    int code = app_dispatch(&REQUEST_SJ, &entries);
    EXPECT_EQ(0, code);
    EXPECT_STREQ("R1 R2 sj B A stop R1 R2 sf3:3 C stop R1 R2 otc:1,6,100 stop R1 R2 sf3:2 stop "
                 "R1 R2 sj stop R1 R2",
                 test_log);
    const ModuleRequest *last = proc_next();
    ASSERT_TRUE(last != NULL);
    EXPECT_EQ((int)MODULE_QUIT, (int)last->module);
    EXPECT_EQ(0, last->exit_code);
    EXPECT_TRUE(proc_last_fatal() == NULL);
    EXPECT_TRUE(slots_all_free());
}

static void e5_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    log_otc(our_type, enemy_type, refusal);
    proc_exec(&REQUEST_SJ);
}

static void e5_sj(void)
{
    log_word("sj");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 5};
    proc_exec(&next);
}

static void x2_sf3(int16_t start_mode) { log_sf3(start_mode); }

UTEST(switch, otc_to_sj)
{
    test_begin(NULL);
    const ModuleEntries entries = {e5_sj, x2_sf3, e5_otc};
    const ModuleRequest first = {
        .module = MODULE_OTC, .otc_our_type = 3, .otc_enemy_type = 99, .otc_refusal = 0};
    EXPECT_EQ(0, app_dispatch(&first, &entries));
    EXPECT_STREQ("R1 R2 otc:3,99,0 R1 R2 sj R1 R2 sf3:5 R1 R2", test_log);
}

static void exit2_sj(void)
{
    log_word("sj");
    proc_exit(2);
}

static void quit9_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    ModuleRequest quit = {.module = MODULE_QUIT, .exit_code = 9};
    proc_exec(&quit);
}

UTEST(switch, exit_codes)
{
    test_begin(fake_stop);
    const ModuleEntries exit2 = {exit2_sj, NULL, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &exit2));
    EXPECT_STREQ("R1 R2 sj stop R1 R2", test_log);

    test_begin(fake_stop);
    const ModuleRequest quit7 = {.module = MODULE_QUIT, .exit_code = 7};
    EXPECT_EQ(7, app_dispatch(&quit7, &exit2));
    EXPECT_STREQ("R1 R2", test_log);

    test_begin(fake_stop);
    const ModuleEntries quit9 = {quit9_sj, NULL, NULL};
    EXPECT_EQ(9, app_dispatch(&REQUEST_SJ, &quit9));
    EXPECT_STREQ("R1 R2 sj A stop R1 R2", test_log);
}

static int16_t error_code;

static void error_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    error_exit(error_code);
}

UTEST(switch, error_exit)
{
    test_begin(fake_stop);
    const ModuleEntries entries = {error_sj, NULL, NULL};
    char text[160];
    error_code = 7;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj A stop R1 R2", test_log);
    const ProcFatal *fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_EQ((int)FATAL_ERROR_CODE, (int)fatal->kind);
    EXPECT_EQ(7u, fatal->code);
    EXPECT_STREQ("", fatal->what);
    proc_fatal_text(fatal, text, sizeof text);
    EXPECT_STREQ("Sorry an error occured.\nError code 7.", text);

    // A new dispatch starts without a fatal (D-4): error_exit(-1) is a first fatal again.
    test_begin(fake_stop);
    error_code = -1;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_EQ(65535u, fatal->code);
    proc_fatal_text(fatal, text, sizeof text);
    EXPECT_STREQ("Sorry an error occured.\nError code -1.", text);
}

static const char *fatal_what;

static void fatal_sj(void)
{
    log_word("sj");
    proc_fatal(FATAL_FILE, 0, fatal_what);
}

UTEST(switch, fatal_texts)
{
    char text[160];
    ProcFatal file = {FATAL_FILE, 0, "ART\\SF.PCX"};
    proc_fatal_text(&file, text, sizeof text);
    EXPECT_STREQ("Cannot read the game file ART\\SF.PCX.", text);
    ProcFatal port = {FATAL_PORT, 0, "x"};
    proc_fatal_text(&port, text, sizeof text);
    EXPECT_STREQ("Internal error: x.", text);
    // A kind outside the enum on purpose: it takes FATAL_PORT's text.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    ProcFatal unknown = {(FatalKind)7, 0, "y"};
    proc_fatal_text(&unknown, text, sizeof text);
    EXPECT_STREQ("Internal error: y.", text);
    // Truncated and NUL-terminated; a NULL fatal gives "".
    proc_fatal_text(&port, text, 9);
    EXPECT_STREQ("Internal", text);
    proc_fatal_text(NULL, text, sizeof text);
    EXPECT_STREQ("", text);

    // what: 63 bytes kept; NULL recorded as "".
    char long_what[101];
    memset(long_what, 'w', 100);
    long_what[100] = '\0';
    test_begin(fake_stop);
    const ModuleEntries fatal = {fatal_sj, NULL, NULL};
    fatal_what = long_what;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &fatal));
    const ProcFatal *recorded = proc_last_fatal();
    ASSERT_TRUE(recorded != NULL);
    EXPECT_EQ(63u, (unsigned)strlen(recorded->what));
    EXPECT_EQ(0, strncmp(recorded->what, long_what, 63));
    test_begin(fake_stop);
    fatal_what = NULL;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &fatal));
    recorded = proc_last_fatal();
    ASSERT_TRUE(recorded != NULL);
    EXPECT_EQ((int)FATAL_FILE, (int)recorded->kind);
    EXPECT_STREQ("", recorded->what);

    // [DR-1.0.1 #302] The real stubs' check goes (coding plan CP_302 D-10): otc_main, OTC's real
    // entry now, starts with lib_init(3), which needs a host and an installation this case, before
    // app_start, lacks, as sf3_main (CP_146 D-9); the replay's app.sjport_replay_stub_* run it.
}

static void quit_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    proc_quit();
}

UTEST(switch, quit)
{
    test_begin(fake_stop);
    const ModuleEntries entries = {quit_sj, NULL, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj A stop R1 R2", test_log);
}

// Q: a close while handlers run.
static void Q(void)
{
    log_word("Q");
    proc_quit();
}

// Q2 also unregisters itself, as the original's handlers do.
static void Q2(void)
{
    log_word("Q2");
    proc_quit();
    shutdown_unregister(Q2);
}

static void exec_sf3_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    shutdown_register(Q, "Q");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void never_sf3(int16_t start_mode) { log_sf3(start_mode); }

static void run_all_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    shutdown_register(Q2, "Q2");
    shutdown_run_all();
    log_word("after");
}

// error_exit's step (1) runs Q: the quit is marked after the fatal is recorded.
static void quit_then_error_sj(void)
{
    log_word("sj");
    shutdown_register(Q, "Q");
    error_exit(7);
}

// N starts a pass of its own (no original handler does), nested in the pass that called N.
static void N(void)
{
    log_word("N");
    shutdown_unregister(N);
    shutdown_run_all();
}

static void nested_sj(void)
{
    log_word("sj");
    shutdown_register(Q, "Q");
    shutdown_register(N, "N");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

UTEST(switch, quit_while_handlers)
{
    // Step (1) of an exec ends with a quit marked: proc_exit(2) instead, SF3 never entered.
    test_begin(fake_stop);
    const ModuleEntries exec = {exec_sf3_sj, never_sf3, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &exec));
    EXPECT_STREQ("R1 R2 sj Q A stop R1 R2", test_log);

    // shutdown_run_all's pass ends with a quit marked: proc_exit(2), whose step (1) runs A again.
    test_begin(fake_stop);
    const ModuleEntries run_all = {run_all_sj, NULL, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &run_all));
    EXPECT_STREQ("R1 R2 sj Q2 A A stop R1 R2", test_log);

    // A nested pass: its end leaves Q's mark to the outermost pass, the exec's step (1), which
    // makes the exec proc_exit(2). SF3 never entered, no fatal (TA-1.0.1.1 §4.2, CP_37 D-6).
    test_begin(fake_stop);
    const ModuleEntries nested = {nested_sj, never_sf3, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &nested));
    EXPECT_STREQ("R1 R2 sj N Q Q stop R1 R2", test_log);
    EXPECT_TRUE(proc_last_fatal() == NULL);

    // A fatal over a marked quit: error_exit's step (1) marks a quit, and the fatal's 1 stands.
    test_begin(fake_stop);
    const ModuleEntries quit_fatal = {quit_then_error_sj, NULL, NULL};
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &quit_fatal));
    EXPECT_STREQ("R1 R2 sj Q stop R1 R2", test_log);
    const ProcFatal *fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_EQ((int)FATAL_ERROR_CODE, (int)fatal->kind);
    EXPECT_EQ(7u, fatal->code);
}

static void F_fatal(void)
{
    log_word("F");
    proc_fatal(FATAL_PORT, 0, "f");
}

static void F_exit(void)
{
    log_word("F");
    proc_exit(0);
}

static void F_exec(void)
{
    log_word("F");
    proc_exec(&REQUEST_SJ);
}

static void (*handler_in_pass)(void);
static void (*handler_before)(void);

static void handlers_sj(void)
{
    log_word("sj");
    shutdown_register(handler_before, "before");
    shutdown_register(handler_in_pass, "in pass");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

UTEST(switch, fatal_while_handlers)
{
    // A fatal in a handler: from step (2), A never called, all slots cleared.
    const ModuleEntries entries = {handlers_sj, never_sf3, NULL};
    test_begin(fake_stop);
    handler_before = A;
    handler_in_pass = F_fatal;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj F stop R1 R2", test_log);
    const ProcFatal *fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_STREQ("f", fatal->what);
    EXPECT_TRUE(slots_all_free());

    // proc_exit and proc_exec from a handler are fatals naming themselves.
    test_begin(fake_stop);
    handler_in_pass = F_exit;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj F stop R1 R2", test_log);
    fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_STREQ("proc_exit", fatal->what);

    test_begin(fake_stop);
    handler_in_pass = F_exec;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_STREQ("proc_exec", fatal->what);

    // A quit marked, then a fatal in a later handler: the fatal's 1 stands.
    test_begin(fake_stop);
    handler_before = F_fatal;
    handler_in_pass = Q;
    EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj Q F stop R1 R2", test_log);
    fatal = proc_last_fatal();
    ASSERT_TRUE(fatal != NULL);
    EXPECT_STREQ("f", fatal->what);
}

static void exec_null_sj(void)
{
    log_word("sj");
    proc_exec(NULL);
}

UTEST(switch, invalid)
{
    const ModuleEntries no_sf3 = {chain_sj, NULL, chain_otc};
    const ModuleRequest sf3 = {.module = MODULE_SF3, .sf3_start_mode = 3};
    // A module id outside the enum on purpose: app_dispatch rejects it.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    const ModuleRequest bad = {.module = (ModuleId)9};
    const ModuleEntries exec_null = {exec_null_sj, NULL, NULL};
    struct {
        const ModuleRequest *first;
        const ModuleEntries *entries;
        const char *what;
    } cases[] = {
        {&sf3, &no_sf3, "app_dispatch"},        {&bad, &no_sf3, "app_dispatch"},
        {NULL, &no_sf3, "app_dispatch"},        {&REQUEST_SJ, NULL, "app_dispatch"},
        {&REQUEST_SJ, &exec_null, "proc_exec"},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        test_begin(fake_stop);
        chain_sj_calls = 1;
        EXPECT_EQ(1, app_dispatch(cases[i].first, cases[i].entries));
        const ProcFatal *fatal = proc_last_fatal();
        ASSERT_TRUE(fatal != NULL);
        EXPECT_EQ((int)FATAL_PORT, (int)fatal->kind);
        EXPECT_STREQ(cases[i].what, fatal->what);
    }
}

UTEST(switch, app_start)
{
    EXPECT_TRUE(app_start(true));
    app_stop();
}

// ------------------------------------------------------ start-up, resets and the program image

// [DR-1.0.1 #42] CP_42 §4: the program image's constants these cases use.
// ORACLE BEGIN: checked against SJ_decomp's sources by tmp/oracle/cp42/check_lib_init.py (V3).
#define ORACLE_ERASE_ENABLED 7 /* drawbuf.c: uint16_t g_drawbuf_erase_enabled = 7 */
#define ORACLE_ARROW_W 9       /* mouse.c: g_mouse_default_cursor = {9, 0xB, ...} */
#define ORACLE_ARROW_H 11
#define ORACLE_RAND_SEED 1u   /* rtl.c: static uint32_t g_rand_seed = 1 */
#define ORACLE_FIRST_DRAW 346 /* rand() from seed 1: (1 * 0x015A4E35 + 1) >> 16 & 0x7FFF */
#define ORACLE_DAC_PARAM 3    /* lib_init.c: g_video_dac_param = 3 */
// [DR-1.0.1 #71] CP_71 V3 (tmp/oracle/cp71/check_constants.py) checks it.
#define ORACLE_UNPACK_SIZE 14000 /* lib_init.c: g_unpack_buf_size = 0x36B0 */
// ORACLE END

// [DR-1.0.1 #42] Virtual time (CP_42 §4): 08:00:00 06-01-1993, with an observer that counts the
// waits of the code under test (the cases' own advances are not counted).
#define MS 1000000ULL
#define SEC 1000000000ULL

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};
static uint32_t waits;
static bool advancing;

static void observe(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    if (!advancing) {
        waits++;
    }
}

static void advance_to(uint64_t t)
{
    advancing = true;
    host_advance_to_ns(t);
    advancing = false;
}

// [DR-1.0.1 #77] Makes folder <leaf> under the scratch folder hold the synthetic fonts and be the
// installation (CP_77 D-11).
static bool fonts_installation(const char *leaf, char *dir, size_t size)
{
    int n = snprintf(dir, size, "%s/%s", SCRATCH, leaf);
    return n >= 0 && (size_t)n < size && text_test_write_fonts(dir) &&
           content_set_installation(dir);
}

// [DR-1.0.1 #345] A file of the installation dir.
static bool inst_put(const char *dir, const char *rel, const void *data, size_t n)
{
    char path[900];
    int len = snprintf(path, sizeof path, "%s/%s", dir, rel);
    return len >= 0 && (size_t)len < sizeof path && host_save_file(path, data, n);
}

// [DR-1.0.1 #345] A raw MSH of 20 x 10, flags 0, every pixel C1h (CP_345 D-6).
static bool ending_msh(const char *dir, const char *rel)
{
    static uint8_t b[9 + 20 * 10];
    memset(b, 0, 9);
    b[4] = 20;
    b[6] = 10;
    memset(b + 9, 0xC1, sizeof b - 9);
    return inst_put(dir, rel, b, sizeof b);
}

// [DR-1.0.1 #345] FINALE.BDA (test_menu.c's bda_file): a raw 10 x 6 key frame at (100, 80), then
// frame 1 (spans 1-8 XORed at (60, 30), 4 x 2) and frame 2 (a run of 3 of 0Fh at (41, 21)); its
// palette all 21h.
static uint8_t ending_bda_bytes[1024];
static size_t ending_bda_n;

static void bda8(uint8_t v)
{
    if (ending_bda_n < sizeof ending_bda_bytes) {
        ending_bda_bytes[ending_bda_n++] = v;
    }
}

static void bda16(uint16_t v)
{
    bda8((uint8_t)(v & 0xFF));
    bda8((uint8_t)(v >> 8));
}

static bool ending_bda(const char *dir)
{
    ending_bda_n = 0;
    bda16(3);
    bda16(5);
    for (int i = 0; i < 768; i++) {
        bda8(0x21);
    }
    static const uint16_t key[7] = {0, 100, 80, 0, 0, 10, 6};
    for (int i = 0; i < 7; i++) {
        bda16(key[i]);
    }
    bda8(0);
    bda8(0x9D);
    for (int i = 0; i < 60; i++) {
        bda8((uint8_t)(0x20 + i));
    }
    static const uint16_t f1[6] = {2, 60, 30, 4, 2, 8};
    for (int i = 0; i < 6; i++) {
        bda16(f1[i]);
    }
    for (int i = 1; i <= 8; i++) {
        bda8((uint8_t)i);
    }
    static const uint16_t f2[6] = {3, 2, 41, 21, 3, 1};
    for (int i = 0; i < 6; i++) {
        bda16(f2[i]);
    }
    bda16(3);
    bda8(0xFF);
    bda8(3);
    bda8(0x0F);
    bda16(3);
    return ending_bda_n < sizeof ending_bda_bytes &&
           inst_put(dir, "FINALE.BDA", ending_bda_bytes, ending_bda_n);
}

// [DR-1.0.1 #345] The endings' files (CP_345 D-6; test_menu.c's builders): NEBULA1.PCX (320 x 200
// of literal 0, its palette 0), DEFSF0.MSH and FINALE0.MSH (ending_msh), FINALE.BDA.
static bool ending_files(const char *dir)
{
    static uint8_t pcx[0x80 + 64000 + 768];
    memset(pcx, 0, sizeof pcx);
    pcx[0] = 0x0A;
    pcx[1] = 5;
    pcx[2] = 1;
    pcx[3] = 8;
    pcx[8] = (uint8_t)(319 & 0xFF);
    pcx[9] = (uint8_t)(319 >> 8);
    pcx[10] = 199;
    pcx[0x42] = (uint8_t)(320 & 0xFF);
    pcx[0x43] = (uint8_t)(320 >> 8);
    return inst_put(dir, "NEBULA1.PCX", pcx, sizeof pcx) && ending_msh(dir, "DEFSF0.MSH") &&
           ending_msh(dir, "FINALE0.MSH") && ending_bda(dir);
}

// [DR-1.0.1 #42] [DR-1.0.1 #77] A fresh case with the host up (app_start: the resets after R1 and
// R2 and the quit handler), on the synthetic fonts' installation (CP_77 D-11), in virtual time from
// 0 when asked. [DR-1.0.1 #345] The installation holds the endings' files too (CP_345 D-6).
// [DR-1.0.1 #374] start_case_stop keeps app_start's audio stop when asked; start_case sets the fake
// stop again after app_start, which makes audio_stop the stop (CP_374 SW-1).
static bool start_case_stop(bool virtual_time, bool keep_audio_stop)
{
    test_begin(fake_stop);
    if (!app_start(true)) {
        return false;
    }
    if (!keep_audio_stop) {
        proc_set_audio_stop(fake_stop);
    }
    // [DR-1.0.1 #77] CP_77 D-11.
    char fonts[800];
    if (!fonts_installation("fonts", fonts, sizeof fonts) || !ending_files(fonts)) {
        return false;
    }
    if (virtual_time) {
        host_use_virtual_time(&clock_1993, observe, NULL);
        waits = 0;
    }
    return true;
}

static bool start_case(bool virtual_time) { return start_case_stop(virtual_time, false); }

// [DR-1.0.1 #42] Host events as the replay pushes them.
static bool push_key(uint8_t scan, bool down)
{
    HostInput in = {HOST_KEY, scan, false, down, 0, 0, 0, 0};
    return host_push_input(&in);
}

static bool push_move(int16_t x, int16_t y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, x, y, 0};
    return host_push_input(&in);
}

// [DR-1.0.1 #42] A screen and a DAC to keep: every byte nonzero, the DAC unlike the default one.
static uint8_t kept_screen[64000];
static uint8_t kept_dac[768];

static void kept_fill(void)
{
    for (size_t i = 0; i < sizeof kept_screen; i++) {
        kept_screen[i] = (uint8_t)(1 + i % 251);
    }
    for (size_t i = 0; i < sizeof kept_dac; i++) {
        kept_dac[i] = (uint8_t)(1 + (i * 5) % 63);
    }
}

static bool all_zero(const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        if (p[i] != 0) {
            return false;
        }
    }
    return true;
}

// [DR-1.0.1 #42] The slot map (CP_42 §4): G1-G5 into the free slots (the excess dropped); six
// rounds of one unregister of the placeholder and one registration of P1-P6, each P taking the slot
// freed (dropped when none was, the slots being full); then M for sound_shutdown and V for
// video_shutdown the same way; then one pass, whose log is the map. A placeholder too many leaves a
// silent slot (one G fewer), one too few drops a P, and a moved registration moves M, V or a P. The
// slots are left holding the loggers.
LOGGING_HANDLER(G1)
LOGGING_HANDLER(G3)
LOGGING_HANDLER(G4)
LOGGING_HANDLER(G5)
LOGGING_HANDLER(P1)
LOGGING_HANDLER(P2)
LOGGING_HANDLER(P3)
LOGGING_HANDLER(P4)
LOGGING_HANDLER(P5)
LOGGING_HANDLER(P6)
LOGGING_HANDLER(J1)
LOGGING_HANDLER(J2)

static const char *slot_map(void)
{
    static void (*const fill[5])(void) = {G1, G2, G3, G4, G5};
    static void (*const take[6])(void) = {P1, P2, P3, P4, P5, P6};
    for (int i = 0; i < 5; i++) {
        shutdown_register(fill[i], "G");
    }
    for (int i = 0; i < 6; i++) {
        shutdown_unregister(proc_placeholder_handler);
        shutdown_register(take[i], "P");
    }
    shutdown_unregister(sound_shutdown);
    shutdown_register(M, "M");
    shutdown_unregister(video_shutdown);
    shutdown_register(V, "V");
    test_log[0] = '\0';
    shutdown_run_all();
    return test_log;
}

// [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #57] [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82]
// [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126] D2: app_start adds C1's four resets and then C2's
// files_reset and mem_reset (TA-1.0.1.2 §4, AD-16; CP_53 D-7, CP_57 D-13), C3's text_reset,
// anim_reset and gui_reset right after them (TA-1.0.1.3 §4.11; CP_77 SWI-1, CP_79 SWI-1, CP_82
// SWI-1), C5's world_reset right after gui_reset (TA-1.0.1.5 §4.6; CP_126 SWI-1) and C4's
// shared_reset right after it (TA-1.0.1.4 §4.9; CP_96 SWI-1) and title_reset right after that
// (CP_106 APP-1) [DR-1.0.1 #131] and C5's space_reset right after title_reset (TA-1.0.1.5 §4.6;
// CP_131 SW-1) [DR-1.0.1 #300] and C10's deck_reset right after space_reset (TA-1.0.1.10 §4.2;
// CP_300 APP-1) once each, adjacent and in that order, after the cases' R1 and R2, however often
// it runs; nothing else.
UTEST(switch, app_start_resets)
{
    test_begin(fake_stop);
    ASSERT_TRUE(app_start(true));
    app_stop();
    ASSERT_TRUE(app_start(true));
    app_stop();
    // [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126]
    // [DR-1.0.1 #131] Thirteen resets, anim_reset right after text_reset, gui_reset right after it,
    // world_reset right after that, shared_reset right after it, title_reset right after that and
    // space_reset last (CP_79 SWI-1, CP_82 SWI-1, CP_126 SWI-1, CP_96 SWI-1, CP_106 APP-1, CP_131
    // SW-1). [DR-1.0.1 #300] Fourteen, deck_reset last, right after space_reset (CP_300 APP-1).
    // [DR-1.0.1 #374] Fifteen, audio_reset last, right after deck_reset (CP_374 SW-2).
    enum { RESETS = 15 };
    static const ProcHook resets[RESETS] = {input_reset, tick_reset,  draw_reset,   util_reset,
                                            files_reset, mem_reset,   text_reset,   anim_reset,
                                            gui_reset,   world_reset, shared_reset, title_reset,
                                            space_reset, deck_reset,  audio_reset};
    ProcHook list[RESETS + 2];
    size_t n = proc_test_resets(list, RESETS + 2);
    // [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126]
    // [DR-1.0.1 #131] [DR-1.0.1 #300] [DR-1.0.1 #374]
    ASSERT_TRUE(n >= RESETS && n <= RESETS + 2);
    int seen[RESETS] = {0};
    int r1 = 0;
    int r2 = 0;
    int other = 0;
    size_t at = n;
    for (size_t i = 0; i < n; i++) {
        bool found = false;
        // [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82] [DR-1.0.1 #96] [DR-1.0.1 #106]
        // [DR-1.0.1 #126] [DR-1.0.1 #131] [DR-1.0.1 #300] [DR-1.0.1 #374]
        for (int k = 0; k < RESETS; k++) {
            if (list[i] == resets[k]) {
                seen[k]++;
                found = true;
                if (k == 0 && at == n) {
                    at = i;
                }
            }
        }
        if (!found) {
            r1 += list[i] == R1;
            r2 += list[i] == R2;
            other += list[i] != R1 && list[i] != R2;
        }
    }
    // [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126]
    // [DR-1.0.1 #131] Thirteen resets (CP_79 SWI-1, CP_82 SWI-1, CP_96 SWI-1, CP_106 APP-1, CP_126
    // SWI-1, CP_131 SW-1). [DR-1.0.1 #300] Fourteen (CP_300 APP-1). [DR-1.0.1 #374] Fifteen.
    for (int k = 0; k < RESETS; k++) {
        EXPECT_EQ(1, seen[k]);
    }
    EXPECT_EQ(1, r1);
    EXPECT_EQ(1, r2);
    EXPECT_EQ(0, other);
    // [DR-1.0.1 #77] [DR-1.0.1 #79] [DR-1.0.1 #82] [DR-1.0.1 #96] [DR-1.0.1 #106] [DR-1.0.1 #126]
    // [DR-1.0.1 #131] [DR-1.0.1 #300] [DR-1.0.1 #374]
    ASSERT_TRUE(at + RESETS <= n);
    for (int k = 0; k < RESETS; k++) {
        EXPECT_TRUE(list[at + (size_t)k] == resets[k]);
    }
    // The copy is bounded by max; the count is the whole list's.
    ProcHook two[2] = {NULL, NULL};
    EXPECT_EQ(n, proc_test_resets(two, 2));
    EXPECT_TRUE(two[0] == list[0] && two[1] == list[1]);
    EXPECT_EQ(n, proc_test_resets(NULL, 0));
}

// [DR-1.0.1 #42] [DR-1.0.1 #71] D1 and C-2, the one real-time case (host_mouse_present is true
// outside virtual time): lib_init(3) with a mouse clears the slots first, fills 0-7 in §4.8's
// order, and a pass leaves them except "DECOMP", whose real decomp_buffer_free frees the buffer and
// unregisters itself (the placeholders and the empty sound_shutdown and video_shutdown do nothing
// and keep their slots: TA-1.0.1.1 §4.2 Registry); lib_init(-1) keeps the picture and the mode and
// skips "video".
UTEST(switch, lib_init_mouse)
{
    ASSERT_TRUE(start_case(false));
    ASSERT_TRUE(host_mouse_present());
    proc_run_resets();
    test_log[0] = '\0';
    shutdown_register(J1, "J1");
    shutdown_register(J2, "J2");
    g_mouse_hide_count = 5;
    g_video_dac_param = 0;
    lib_init(3);
    EXPECT_EQ(g_mouse_present, 0xFFFF);
    EXPECT_EQ(g_mouse_hide_count, 1);
    EXPECT_EQ(g_video_dac_param, ORACLE_DAC_PARAM);
    shutdown_run_all();
    EXPECT_STREQ("", test_log);
    // [DR-1.0.1 #71] The pass above ran the real decomp_buffer_free, which left slot 5 free.
    EXPECT_STREQ("G3 G2 P5 P4 G1 P3 V M P2 P1", slot_map());

    shutdown_init();
    kept_fill();
    host_present(kept_screen);
    ASSERT_EQ(0, memcmp(host_screen(), kept_screen, sizeof kept_screen));
    g_video_mode = 9;
    g_video_dac_param = 0;
    lib_init(-1);
    EXPECT_EQ(0, memcmp(host_screen(), kept_screen, sizeof kept_screen));
    EXPECT_EQ(g_video_mode, 9);
    EXPECT_EQ(g_video_dac_param, ORACLE_DAC_PARAM);
    EXPECT_EQ(g_mouse_present, 0xFFFF);
    // [DR-1.0.1 #71]
    EXPECT_STREQ("G3 G2 G1 P5 P4 P3 M P2 P1", slot_map());
    shutdown_init();
    app_stop();
}

// [DR-1.0.1 #42] What input_pump shows the observer at lib_init's input_init: the program state
// then, which places the steps around input_init.
typedef struct StepsSeen {
    int moves;
    int16_t dac_param;
    uint8_t screen0;
    int16_t video_mode;
    uint16_t mouse_present;
} StepsSeen;

static StepsSeen steps_seen;

static void steps_observer(const HostInput *in, void *ctx)
{
    (void)ctx;
    if (in->kind == HOST_MOUSE_MOVE) {
        steps_seen.moves++;
        steps_seen.dac_param = g_video_dac_param;
        steps_seen.screen0 = host_screen()[0];
        steps_seen.video_mode = g_video_mode;
        steps_seen.mouse_present = g_mouse_present;
    }
}

// [DR-1.0.1 #42] D1 in virtual time (no mouse): g_video_dac_param before input_init; input_init
// clears passthrough, the ring's indices and the BIOS buffer; video_init and mouse_init after it;
// the mode set; the event clock restarted; the slots without a mouse.
UTEST(switch, lib_init_steps)
{
    ASSERT_TRUE(start_case(true));
    proc_run_resets();
    test_log[0] = '\0';
    input_test_bios_init(0x20);
    advance_to(2 * SEC);
    input_clock_reset();
    // Passthrough on, and two q makes into the BIOS buffer: kbd_poll takes one into the ring, so
    // the buffer holds words, and leaves the other for input_init to empty.
    ASSERT_EQ(0, kbd_set_passthrough(-1));
    ASSERT_EQ(1, kbd_set_passthrough(1));
    ASSERT_TRUE(push_key(0x10, true));
    ASSERT_TRUE(push_key(0x10, true));
    input_pump();
    kbd_poll();
    ASSERT_EQ(g_input_count, 1);
    ASSERT_EQ(g_input_queue[0].code, 0x71);
    g_input_tail = 3;
    g_input_head = 8;
    g_input_count = 5;
    g_mouse_present = 0xFFFF;
    kept_fill();
    host_present(kept_screen);
    host_set_dac(0, 256, kept_dac);
    ASSERT_NE(0, memcmp(host_dac(), draw_test_default_dac(), 768));
    ASSERT_EQ(g_video_mode, 0);
    advance_to(7500 * MS);
    ASSERT_TRUE(push_move(7, 9));
    memset(&steps_seen, 0, sizeof steps_seen);
    input_test_observe(steps_observer, NULL);
    waits = 0;
    lib_init(3);
    input_test_observe(NULL, NULL);
    // Start-up waits on nothing (TA-1.0.1.1 §4.9: the first entry is at tick 0).
    EXPECT_EQ(waits, 0u);

    // At input_init's pump: the DAC parameter set, no mode set yet, the mouse not yet started.
    EXPECT_EQ(steps_seen.moves, 1);
    EXPECT_EQ(steps_seen.dac_param, ORACLE_DAC_PARAM);
    EXPECT_EQ(steps_seen.screen0, kept_screen[0]);
    EXPECT_EQ(steps_seen.video_mode, 0);
    EXPECT_EQ(steps_seen.mouse_present, 0xFFFF);

    EXPECT_EQ(g_video_dac_param, ORACLE_DAC_PARAM);
    EXPECT_EQ(kbd_set_passthrough(-1), 0);
    EXPECT_EQ(g_input_tail, 0);
    EXPECT_EQ(g_input_head, 0);
    EXPECT_EQ(g_input_count, 0);
    kbd_poll();
    EXPECT_EQ(g_input_count, 0);
    EXPECT_TRUE(all_zero(host_screen(), 64000));
    EXPECT_TRUE(all_zero(g_screen, sizeof g_screen));
    EXPECT_EQ(0, memcmp(host_dac(), draw_test_default_dac(), 768));
    EXPECT_EQ(g_video_mode, 3);
    EXPECT_TRUE(g_screen_drawbuf.bits == g_screen);
    EXPECT_EQ(g_mouse_present, 0);
    EXPECT_EQ(g_mouse_x, 7);
    EXPECT_EQ(g_mouse_y, 9);

    // input_clock_reset at 7.5 s: 1.25 s later (from 2 s it would be 6.75 s).
    advance_to(8750 * MS);
    int16_t sec = -1;
    int16_t ms = -1;
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, 1);
    EXPECT_EQ(ms, 250);
    // [DR-1.0.1 #71] Slot 4 holds decomp_buffer_free, silent in slot_map's pass.
    EXPECT_STREQ("G3 G2 G1 P4 P3 V M P2 P1", slot_map());
    shutdown_init();
    app_stop();
}

// [DR-1.0.1 #77] CP_77 SWI-3: lib_init loads the three synthetic fonts; the last is current.
UTEST(switch, lib_init_fonts)
{
    ASSERT_TRUE(start_case(true));
    proc_run_resets();
    EXPECT_TRUE(g_font == NULL);
    lib_init(3);
    ASSERT_TRUE(g_font_tiny != NULL && g_font_normal != NULL && g_font_large != NULL);
    EXPECT_TRUE(g_font_tiny != g_font_normal && g_font_normal != g_font_large &&
                g_font_tiny != g_font_large);
    EXPECT_EQ(5, g_font_tiny->height);
    EXPECT_EQ(6, g_font_normal->height);
    EXPECT_EQ(6, g_font_large->height);
    EXPECT_TRUE(g_font == g_font_large);
    shutdown_init();
    app_stop();
}

// [DR-1.0.1 #82] CP_82 TRC-2: gui_init called once by lib_init(3), after the three font_loads.
#ifdef SJPORT_TRACE
UTEST(switch, lib_init_gui_init_after_fonts)
{
    ASSERT_TRUE(start_case(true));
    proc_run_resets();
    char dir[800];
    int n = snprintf(dir, sizeof dir, "%s/trace_lib_init", SCRATCH);
    ASSERT_TRUE(n > 0 && (size_t)n < sizeof dir);
    ASSERT_TRUE(host_make_dirs(dir));
    trace_enable(dir);
    trace_begin_run("SJ");
    lib_init(3);
    ASSERT_TRUE(trace_finish());
    char path[900];
    n = snprintf(path, sizeof path, "%s/functions.tsv", dir);
    ASSERT_TRUE(n > 0 && (size_t)n < sizeof path);
    size_t size = 0;
    char *data = host_load_file(path, &size);
    ASSERT_TRUE(data != NULL);
    char *text = malloc(size + 1);
    ASSERT_TRUE(text != NULL);
    memcpy(text, data, size);
    text[size] = '\0';
    host_free(data);
    const char *gui = strstr(text, "\tgui_init\t1\t");
    const char *font = strstr(text, "\tfont_load\t3\t");
    EXPECT_TRUE(gui != NULL && font != NULL);
    if (gui != NULL && font != NULL) {
        int gui_first = atoi(gui + strlen("\tgui_init\t1\t"));
        int font_first = atoi(font + strlen("\tfont_load\t3\t"));
        EXPECT_TRUE(gui_first > font_first);
    }
    free(text);
    shutdown_init();
    app_stop();
}
#endif

// [DR-1.0.1 #77] CP_77 SWI-4, SWI-5: lib_init(3) as a module's entry would call it.
static void lib_init_sj(void) { lib_init(3); }

// [DR-1.0.1 #77] CP_77 SWI-4: the first absent font ends the dispatch, so the fatal names the order
// tiny, normal, large. A font is absent by being removed from the case's own installation.
UTEST(switch, lib_init_font_order)
{
    static const struct {
        const char *leaf;
        const char *remove[3];
        size_t n_remove;
        const char *what;
    } cases[] = {
        {"order_all", {"TINY.FNT", "NORMAL.FNT", "LARGE.FNT"}, 3, "TINY.FNT"},
        {"order_two", {"NORMAL.FNT", "LARGE.FNT", NULL}, 2, "NORMAL.FNT"},
        {"order_one", {"LARGE.FNT", NULL, NULL}, 1, "LARGE.FNT"},
    };
    const ModuleEntries entries = {lib_init_sj, NULL, NULL};
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        ASSERT_TRUE(start_case(true));
        char dir[800];
        ASSERT_TRUE(fonts_installation(cases[k].leaf, dir, sizeof dir));
        for (size_t r = 0; r < cases[k].n_remove; r++) {
            char path[900];
            snprintf(path, sizeof path, "%s/%s", dir, cases[k].remove[r]);
            ASSERT_TRUE(host_remove(path));
        }
        EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
        const ProcFatal *fatal = proc_last_fatal();
        ASSERT_TRUE(fatal != NULL);
        EXPECT_EQ((int)FATAL_FILE, (int)fatal->kind);
        EXPECT_STREQ(cases[k].what, fatal->what);
        app_stop();
    }
}

// [DR-1.0.1 #77] CP_77 SWI-5: the decompression buffer's allocation comes first (98h), the fonts
// after it (91Dh).
UTEST(switch, lib_init_font_place)
{
    static const struct {
        int fail;
        uint32_t code;
    } cases[] = {{1, 0x98}, {2, 0x91D}};
    const ModuleEntries entries = {lib_init_sj, NULL, NULL};
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        ASSERT_TRUE(start_case(true));
        mem_test_fail_alloc(cases[k].fail);
        EXPECT_EQ(1, app_dispatch(&REQUEST_SJ, &entries));
        mem_test_fail_alloc(0);
        const ProcFatal *fatal = proc_last_fatal();
        ASSERT_TRUE(fatal != NULL);
        EXPECT_EQ((int)FATAL_ERROR_CODE, (int)fatal->kind);
        EXPECT_EQ(cases[k].code, (uint32_t)fatal->code);
        app_stop();
    }
}

// [DR-1.0.1 #71] [DR-1.0.1 #77] CP_71 SWI-5: lib_init's "DECOMP" slot holds decomp_buffer_free: the
// buffer live, freed by its handler in a pass, the slot then free (Z takes it, slot_map shows it at
// slot 4 in the mouseless map); SJ's and OTC's mains' sizes set before lib_init give that block or
// none. CP_77 SWI-7: the three fonts' blocks are live too and survive the pass.
UTEST(switch, decomp_slot)
{
    static const struct {
        uint16_t size;
        size_t blocks;
    } cases[] = {{ORACLE_UNPACK_SIZE, 1}, {64000, 1}, {0, 0}};
    for (size_t k = 0; k < sizeof cases / sizeof cases[0]; k++) {
        ASSERT_TRUE(start_case(true));
        proc_run_resets();
        g_unpack_buf_size = cases[k].size;
        size_t live = mem_test_live();
        lib_init(3);
        // [DR-1.0.1 #77] CP_77 SWI-7: plus the three fonts.
        EXPECT_EQ(live + cases[k].blocks + 3, mem_test_live());
        EXPECT_EQ(cases[k].blocks != 0, g_unpack_buf != NULL);
        EXPECT_EQ(g_unpack_buf_size, cases[k].size);
        if (g_unpack_buf != NULL) {
            g_unpack_buf[0] = 1;
            g_unpack_buf[cases[k].size - 1] = 2;
        }
        g_unpack_last_id = 3;
        g_unpack_buf_id = 4;
        test_log[0] = '\0';
        shutdown_run_all();
        EXPECT_STREQ("", test_log);
        // [DR-1.0.1 #77] CP_77 SWI-7: the fonts stay live after the pass.
        EXPECT_EQ(live + 3, mem_test_live());
        EXPECT_EQ(g_unpack_buf_size, 0);
        EXPECT_EQ(g_unpack_last_id, 0);
        EXPECT_EQ(g_unpack_buf_id, 0);
        // The freed slot 4 takes Z, the lowest free slot; a map puts it between P3 (slot 5) and V
        // (slot 3).
        shutdown_register(Z, "Z");
        EXPECT_STREQ("G3 G2 G1 P4 P3 Z V M P2 P1", slot_map());
        shutdown_init();
        app_stop();
    }
}

// [DR-1.0.1 #42] D2: a window close ends the run as Ctrl+Shift+Esc does (GD:RL-12), through
// app_start's proc_quit, also while handlers run.
static void close_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    host_test_window_event(HOST_TEST_CLOSE);
    for (int i = 0; i < 100; i++) {
        game_poll();
    }
    log_word("returned");
}

static void keys_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    push_key(0x1D, true);
    push_key(0x2A, true);
    push_key(0x01, true);
    for (int i = 0; i < 100; i++) {
        game_poll();
    }
    log_word("returned");
}

// Hc: a close while handlers run.
static void Hc(void)
{
    log_word("Hc");
    host_test_window_event(HOST_TEST_CLOSE);
    kbd_poll();
}

static void close_in_pass_sj(void)
{
    log_word("sj");
    shutdown_register(A, "A");
    shutdown_register(Hc, "Hc");
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

UTEST(switch, window_close)
{
    ASSERT_TRUE(start_case(true));
    input_test_bios_init(0x20);
    const ModuleEntries closing = {close_sj, NULL, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &closing));
    EXPECT_STREQ("R1 R2 sj A stop R1 R2", test_log);
    EXPECT_TRUE(proc_last_fatal() == NULL);

    // The same entry with Ctrl, left Shift and Esc made: the same end.
    test_begin(fake_stop);
    const ModuleEntries keys = {keys_sj, NULL, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &keys));
    EXPECT_STREQ("R1 R2 sj A stop R1 R2", test_log);
    EXPECT_TRUE(proc_last_fatal() == NULL);

    // A close in a handler is marked: the exec ends as proc_exit(2), SF3 never entered, no fatal.
    test_begin(fake_stop);
    const ModuleEntries in_pass = {close_in_pass_sj, never_sf3, NULL};
    EXPECT_EQ(2, app_dispatch(&REQUEST_SJ, &in_pass));
    EXPECT_STREQ("R1 R2 sj Hc A stop R1 R2", test_log);
    EXPECT_TRUE(proc_last_fatal() == NULL);

    // The three keys released, so the process's BIOS state holds no Ctrl or Shift afterwards.
    push_key(0x1D, false);
    push_key(0x2A, false);
    push_key(0x01, false);
    input_pump();
    EXPECT_EQ(input_test_bios_flags() & 0x0F, 0);
    app_stop();
}

// [DR-1.0.1 #42] D4: the stream at seed 1 at each entry and after the quit (GD:RL-8; U§4.5).
static uint32_t rand_seeds[3];
static int16_t rand_draws[3];

static void rand_sj(void)
{
    log_word("sj");
    rand_seeds[0] = g_rand.seed;
    rand_draws[0] = brand_rand(&g_rand);
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

static void rand_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    rand_seeds[1] = g_rand.seed;
    rand_draws[1] = brand_rand(&g_rand);
    brand_srand(&g_rand, 0x1234);
    ModuleRequest next = {
        .module = MODULE_OTC, .otc_our_type = 1, .otc_enemy_type = 6, .otc_refusal = 100};
    proc_exec(&next);
}

static void rand_otc(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    log_otc(our_type, enemy_type, refusal);
    rand_seeds[2] = g_rand.seed;
    rand_draws[2] = brand_rand(&g_rand);
    proc_exit(0);
}

UTEST(switch, rand_each_entry)
{
    ASSERT_TRUE(start_case(true));
    brand_srand(&g_rand, 0x44C0);
    brand_rand(&g_rand);
    brand_rand(&g_rand);
    ASSERT_NE(g_rand.seed, ORACLE_RAND_SEED);
    for (int i = 0; i < 3; i++) {
        rand_seeds[i] = 0;
        rand_draws[i] = -1;
    }
    const ModuleEntries entries = {rand_sj, rand_sf3, rand_otc};
    EXPECT_EQ(0, app_dispatch(&REQUEST_SJ, &entries));
    EXPECT_STREQ("R1 R2 sj stop R1 R2 sf3:3 stop R1 R2 otc:1,6,100 stop R1 R2", test_log);
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(rand_seeds[i], ORACLE_RAND_SEED);
        EXPECT_EQ(rand_draws[i], ORACLE_FIRST_DRAW);
    }
    EXPECT_EQ(g_rand.seed, ORACLE_RAND_SEED);
    app_stop();
}

// [DR-1.0.1 #42] D3, D4 (CP_42 D-5): every C1 module's state, public and private, as one snapshot,
// taken by the same function before the switch (every field given a value off the image) and at
// the next entry (every field at the image). The timestamp is read, not compared with the image.
typedef struct ImageSnap {
    INPUT_EVENT queue[50];
    int16_t tail, head, count;
    uint16_t mouse_present;
    int16_t mouse_x, mouse_y, hide_count;
    uint8_t activity;
    uint16_t gui_state;
    int16_t passthrough;
    int16_t stamp_sec, stamp_ms;
    uint16_t ticks, hotkeys_hit;
    uint8_t ticked, suspended;
    int16_t hotkey_count, hotkeys[16];
    uint8_t palette[768];
    int16_t screen_width, screen_height, screen_stride;
    int16_t video_mode, video_mode_index, video_dac_param;
    DRAWBUF screen_drawbuf;
    const DRAWBUF *current;
    uint16_t erase_enabled;
    const uint8_t *target_bits;
    int16_t target_max_y, target_max_x, target_origin_y, target_origin_x, target_stride,
        target_rows;
    int live_blocks;
    DrawTestCursor cursor;
    // [DR-1.0.1 #68] g_gfx_color and the clippers' copy (TA-1.0.1.3 §4.11).
    uint16_t gfx_color;
    RECT clip_rect;
    // [DR-1.0.1 #71] The decompression buffer (TA-1.0.1.3 §4.11).
    const uint8_t *unpack_buf;
    uint16_t unpack_buf_size, unpack_last_id, unpack_buf_id;
    // [DR-1.0.1 #72] The PCX picture sizes (TA-1.0.1.3 §4.11).
    int16_t pcx_width, pcx_height;
    uint32_t rand_seed;
    // [DR-1.0.1 #74] The games' formatting buffer (TA-1.0.1.3 §4.11).
    uint8_t sprintf_buf[256];
    // [DR-1.0.1 #77] The fonts, the pen and the colours (TA-1.0.1.3 §4.11).
    const FONT *font, *font_tiny, *font_normal, *font_large;
    int16_t text_x, text_y, text_left;
    int16_t color_light, color_face, color_dark;
    // [DR-1.0.1 #78] The text window (TA-1.0.1.3 §4.6, §4.11).
    int16_t textwin_line, textwin_last_line;
    // [DR-1.0.1 #79] engine/anim's rectangle (TA-1.0.1.3 §4.7, §4.11; CP_79 S6).
    RECT mda_dirty_rect;
    // [DR-1.0.1 #82] CP_82 SWI-2.
    int16_t gui_bounds_x1, gui_bounds_y1, gui_bounds_x2, gui_bounds_y2;
    // [DR-1.0.1 #83] CP_83 SWI-1.
    GADGET *gui_active;
    int16_t gui_default_id;
    // [DR-1.0.1 #84] CP_84 SWI-1.
    GADGET *screen_buttons, *panel_last_button;
    RECT status_rect, view_rect;
    GFX_LAYER *status_layer;
    // [DR-1.0.1 #96] CP_96 D-12: game/shared's state (TA-1.0.1.4 §4.3), the records as their codec
    // bytes and each spell name as 1 when it is set; the pointer first and the word last, so the
    // byte arrays add no padding.
    const uint8_t *save_buffer;
    uint8_t party[PARTY_SIZE];
    uint8_t prefs[PREFS_SIZE];
    uint8_t ship_offsets[16 * SHIP_OFFSET_SIZE];
    uint8_t ship_yoffsets[16];
    uint8_t mage_names[69];
    uint8_t cleric_names[37];
    int16_t heal_days;
    // [DR-1.0.1 #104] CP_104 D-9: scroller.c's six (TA-1.0.1.4 §4.3 State).
    SharedTestScroller scroller;
    // [DR-1.0.1 #106] CP_106 D-10: game/title's state (TA-1.0.1.4 §4.8).
    SjState sj;
    // [DR-1.0.1 #126] CP_126 D-9: game/world's g_world (TA-1.0.1.5 §4.2): its .GSF codec bytes,
    // the owners element by element and both weapons_items.
    const ITEM *ship_weapons_items, *enemy_weapons_items;
    WorldOwners owners;
    uint8_t world[WORLD_GSF_SIZE];
    // [DR-1.0.1 #173] CP_173 §4: the enemy crew table, beside the image (TA-1.0.1.5 §4.2).
    int16_t enemy_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS];
    // [DR-1.0.1 #131] CP_131 D-11: game/space's g_sf3 (TA-1.0.1.5 §4.5).
    Sf3SceneState sf3;
    // [DR-1.0.1 #300] CP_300 SW-1: game/deck's g_otc (TA-1.0.1.10 §4.2).
    OtcState otc;
} ImageSnap;

static void image_snap(ImageSnap *s)
{
    memcpy(s->queue, g_input_queue, sizeof s->queue);
    s->tail = g_input_tail;
    s->head = g_input_head;
    s->count = g_input_count;
    s->mouse_present = g_mouse_present;
    s->mouse_x = g_mouse_x;
    s->mouse_y = g_mouse_y;
    s->hide_count = g_mouse_hide_count;
    s->activity = g_mouse_activity;
    s->gui_state = g_gui_state;
    s->passthrough = kbd_set_passthrough(-1);
    input_timestamp(&s->stamp_sec, &s->stamp_ms);
    s->ticks = g_timer_ticks;
    s->hotkeys_hit = g_hotkeys_hit;
    s->ticked = g_timer_ticked;
    s->suspended = g_timer_suspended;
    s->hotkey_count = g_hotkey_count;
    memcpy(s->hotkeys, g_hotkeys, sizeof s->hotkeys);
    memcpy(s->palette, g_palette, sizeof s->palette);
    s->screen_width = g_screen_width;
    s->screen_height = g_screen_height;
    s->screen_stride = g_screen_stride;
    s->video_mode = g_video_mode;
    s->video_mode_index = g_video_mode_index;
    s->video_dac_param = g_video_dac_param;
    s->screen_drawbuf = g_screen_drawbuf;
    s->current = g_drawbuf_current;
    s->erase_enabled = g_drawbuf_erase_enabled;
    s->target_bits = g_gfx_target_bits;
    s->target_max_y = g_gfx_target_max_y;
    s->target_max_x = g_gfx_target_max_x;
    s->target_origin_y = g_gfx_target_origin_y;
    s->target_origin_x = g_gfx_target_origin_x;
    s->target_stride = g_gfx_target_stride;
    s->target_rows = g_gfx_target_rows;
    s->live_blocks = draw_test_live_blocks();
    draw_test_cursor(&s->cursor);
    // [DR-1.0.1 #68]
    s->gfx_color = g_gfx_color;
    draw_test_clip_rect(&s->clip_rect);
    // [DR-1.0.1 #71]
    s->unpack_buf = g_unpack_buf;
    s->unpack_buf_size = g_unpack_buf_size;
    s->unpack_last_id = g_unpack_last_id;
    s->unpack_buf_id = g_unpack_buf_id;
    // [DR-1.0.1 #72]
    s->pcx_width = g_pcx_width;
    s->pcx_height = g_pcx_height;
    s->rand_seed = g_rand.seed;
    // [DR-1.0.1 #74]
    memcpy(s->sprintf_buf, g_sprintf_buf, sizeof s->sprintf_buf);
    // [DR-1.0.1 #77]
    s->font = g_font;
    s->font_tiny = g_font_tiny;
    s->font_normal = g_font_normal;
    s->font_large = g_font_large;
    s->text_x = g_text_x;
    s->text_y = g_text_y;
    s->text_left = g_text_left;
    s->color_light = g_gui_color_light;
    s->color_face = g_gui_color_face;
    s->color_dark = g_gui_color_dark;
    // [DR-1.0.1 #78]
    s->textwin_line = g_textwin_line;
    s->textwin_last_line = g_textwin_last_line;
    // [DR-1.0.1 #79]
    s->mda_dirty_rect = g_mda_dirty_rect;
    // [DR-1.0.1 #82]
    s->gui_bounds_x1 = g_gui_bounds_x1;
    s->gui_bounds_y1 = g_gui_bounds_y1;
    s->gui_bounds_x2 = g_gui_bounds_x2;
    s->gui_bounds_y2 = g_gui_bounds_y2;
    // [DR-1.0.1 #83]
    s->gui_active = g_gui_active;
    s->gui_default_id = g_gui_default_id;
    // [DR-1.0.1 #84]
    s->screen_buttons = g_screen_buttons;
    s->panel_last_button = g_panel_last_button;
    s->status_rect = g_gui_status_rect;
    s->view_rect = g_view_rect;
    s->status_layer = g_gui_status_layer;
    // [DR-1.0.1 #96]
    world_party_write(&g_party, s->party);
    world_prefs_write(&g_prefs, s->prefs);
    s->save_buffer = g_save_buffer;
    s->heal_days = g_heal_days;
    for (int b = 0; b < 16; b++) {
        world_ship_offset_write(&g_ship_offsets[b], s->ship_offsets + b * SHIP_OFFSET_SIZE);
        s->ship_yoffsets[b] = (uint8_t)g_ship_yoffsets[b];
    }
    for (int i = 0; i < 69; i++) {
        s->mage_names[i] = g_mage_spell_names[i] != NULL;
    }
    for (int i = 0; i < 37; i++) {
        s->cleric_names[i] = g_cleric_spell_names[i] != NULL;
    }
    // [DR-1.0.1 #104]
    shared_test_scroller(&s->scroller);
    // [DR-1.0.1 #106]
    s->sj = g_sj;
    // [DR-1.0.1 #126]
    world_gsf_write(&g_world, s->world);
    s->owners = g_world.owners;
    s->ship_weapons_items = g_world.game.ship.weapons_items;
    s->enemy_weapons_items = g_world.game.enemy.weapons_items;
    // [DR-1.0.1 #173]
    memcpy(s->enemy_crew_hp, g_world.enemy_crew_hp, sizeof s->enemy_crew_hp);
    // [DR-1.0.1 #131]
    s->sf3 = g_sf3;
    // [DR-1.0.1 #300]
    s->otc = g_otc;
}

// The names of a snapshot's fields that are at the image (at true) or off it (at false); an array
// or one of the ring's eight columns is one name, listed when any of its elements qualifies.
// [DR-1.0.1 #142] 2048 bytes, so a failure lists g_sf3's fields whole (CP_142 SW-1).
typedef struct ImageList {
    char text[2048];
    bool at;
} ImageList;

static void image_field(ImageList *l, const char *name, bool any_at, bool any_off)
{
    if (l->at ? any_at : any_off) {
        size_t len = strlen(l->text);
        snprintf(l->text + len, sizeof l->text - len, "%s%s", len > 0 ? " " : "", name);
    }
}

// A scalar field: at the image or off it.
static void image_scalar(ImageList *l, const char *name, bool at_image)
{
    image_field(l, name, at_image, !at_image);
}

static void image_bytes(ImageList *l, const char *name, const uint8_t *p, size_t n)
{
    bool any_at = false;
    bool any_off = false;
    for (size_t i = 0; i < n; i++) {
        any_at = any_at || p[i] == 0;
        any_off = any_off || p[i] != 0;
    }
    image_field(l, name, any_at, any_off);
}

static void image_words(ImageList *l, const char *name, const int16_t *p, size_t n)
{
    bool any_at = false;
    bool any_off = false;
    for (size_t i = 0; i < n; i++) {
        any_at = any_at || p[i] == 0;
        any_off = any_off || p[i] != 0;
    }
    image_field(l, name, any_at, any_off);
}

// [DR-1.0.1 #142] An array of image pointers: NULL at the image (CP_142 SW-1).
static void image_pointers(ImageList *l, const char *name, uint8_t *const *p, size_t n)
{
    bool any_at = false;
    bool any_off = false;
    for (size_t i = 0; i < n; i++) {
        any_at = any_at || p[i] == NULL;
        any_off = any_off || p[i] != NULL;
    }
    image_field(l, name, any_at, any_off);
}

// One of the ring record's eight fields, by its place in INPUT_EVENT.
static int16_t image_column(const INPUT_EVENT *ev, size_t c)
{
    const int16_t fields[8] = {ev->x,     ev->y,    ev->sec,  ev->ms,
                               ev->shift, ev->scan, ev->code, ev->type};
    return fields[c];
}

// What the cases noted: the live blocks before the dispatch and the arrow's pixels.
static int image_blocks;
static const uint8_t *image_arrow_bits;

static const char *image_list(const ImageSnap *s, bool at, ImageList *l)
{
    l->text[0] = '\0';
    l->at = at;
    // engine/input: the ring's eight columns, its indices, the mouse, the GUI word, passthrough.
    static const char *const columns[8] = {"queue.x",     "queue.y",    "queue.sec",  "queue.ms",
                                           "queue.shift", "queue.scan", "queue.code", "queue.type"};
    for (size_t c = 0; c < 8; c++) {
        int16_t column[50];
        for (size_t i = 0; i < 50; i++) {
            column[i] = image_column(&s->queue[i], c);
        }
        image_words(l, columns[c], column, 50);
    }
    image_scalar(l, "g_input_tail", s->tail == 0);
    image_scalar(l, "g_input_head", s->head == 0);
    image_scalar(l, "g_input_count", s->count == 0);
    image_scalar(l, "g_mouse_present", s->mouse_present == 0);
    image_scalar(l, "g_mouse_x", s->mouse_x == 0);
    image_scalar(l, "g_mouse_y", s->mouse_y == 0);
    image_scalar(l, "g_mouse_hide_count", s->hide_count == 0);
    image_scalar(l, "g_mouse_activity", s->activity == 0);
    image_scalar(l, "g_gui_state", s->gui_state == 0);
    image_scalar(l, "passthrough", s->passthrough == 0);
    // engine/tick's public globals.
    image_scalar(l, "g_timer_ticks", s->ticks == 0);
    image_scalar(l, "g_hotkeys_hit", s->hotkeys_hit == 0);
    image_scalar(l, "g_timer_ticked", s->ticked == 0);
    image_scalar(l, "g_timer_suspended", s->suspended == 0);
    image_scalar(l, "g_hotkey_count", s->hotkey_count == 0);
    image_words(l, "g_hotkeys", s->hotkeys, 16);
    // engine/draw: the video variables, the screen's buffer field by field, the current buffer, the
    // save-under flag, the target, the live blocks, the cursor.
    image_bytes(l, "g_palette", s->palette, sizeof s->palette);
    image_scalar(l, "g_screen_width", s->screen_width == 0);
    image_scalar(l, "g_screen_height", s->screen_height == 0);
    image_scalar(l, "g_screen_stride", s->screen_stride == 0);
    image_scalar(l, "g_video_mode", s->video_mode == 0);
    image_scalar(l, "g_video_mode_index", s->video_mode_index == 0);
    image_scalar(l, "g_video_dac_param", s->video_dac_param == 0);
    const DRAWBUF *b = &s->screen_drawbuf;
    image_scalar(l, "screen.margin.x", b->margin.x == 0);
    image_scalar(l, "screen.margin.y", b->margin.y == 0);
    image_scalar(l, "screen.pos.x", b->pos.x == 0);
    image_scalar(l, "screen.pos.y", b->pos.y == 0);
    image_scalar(l, "screen.width", b->width == 0);
    image_scalar(l, "screen.height", b->height == 0);
    image_scalar(l, "screen.update", b->update == NULL);
    image_scalar(l, "screen.n_update", b->n_update == 0);
    image_scalar(l, "screen.erase_buf", b->erase_buf == NULL);
    image_scalar(l, "screen.erase_top", b->erase_top == NULL);
    image_scalar(l, "screen.erase", b->erase == NULL);
    image_scalar(l, "screen.n_erase", b->n_erase == 0);
    image_scalar(l, "screen.bits", b->bits == NULL);
    image_scalar(l, "screen.next", b->next == NULL);
    image_scalar(l, "screen.prev", b->prev == NULL);
    image_scalar(l, "g_drawbuf_current", s->current == &g_screen_drawbuf);
    image_scalar(l, "g_drawbuf_erase_enabled", s->erase_enabled == ORACLE_ERASE_ENABLED);
    image_scalar(l, "g_gfx_target_bits", s->target_bits == NULL);
    image_scalar(l, "g_gfx_target_max_y", s->target_max_y == 0);
    image_scalar(l, "g_gfx_target_max_x", s->target_max_x == 0);
    image_scalar(l, "g_gfx_target_origin_y", s->target_origin_y == 0);
    image_scalar(l, "g_gfx_target_origin_x", s->target_origin_x == 0);
    image_scalar(l, "g_gfx_target_stride", s->target_stride == 0);
    image_scalar(l, "g_gfx_target_rows", s->target_rows == 0);
    image_scalar(l, "live blocks", s->live_blocks == image_blocks);
    image_scalar(l, "cursor.width", s->cursor.width == ORACLE_ARROW_W);
    image_scalar(l, "cursor.height", s->cursor.height == ORACLE_ARROW_H);
    image_scalar(l, "cursor.bits", s->cursor.bits == image_arrow_bits);
    image_scalar(l, "cursor.save_valid", s->cursor.save_valid == 0);
    image_scalar(l, "cursor.save_rect.x1", s->cursor.save_rect.x1 == 0);
    image_scalar(l, "cursor.save_rect.y1", s->cursor.save_rect.y1 == 0);
    image_scalar(l, "cursor.save_rect.x2", s->cursor.save_rect.x2 == 0);
    image_scalar(l, "cursor.save_rect.y2", s->cursor.save_rect.y2 == 0);
    // [DR-1.0.1 #68] engine/draw's colour and the clippers' private copy.
    image_scalar(l, "g_gfx_color", s->gfx_color == 0);
    image_scalar(l, "clip.x1", s->clip_rect.x1 == 0);
    image_scalar(l, "clip.y1", s->clip_rect.y1 == 0);
    image_scalar(l, "clip.x2", s->clip_rect.x2 == 0);
    image_scalar(l, "clip.y2", s->clip_rect.y2 == 0);
    // [DR-1.0.1 #71] The decompression buffer: the pointer, its size and both ids.
    image_scalar(l, "g_unpack_buf", s->unpack_buf == NULL);
    image_scalar(l, "g_unpack_buf_size", s->unpack_buf_size == ORACLE_UNPACK_SIZE);
    image_scalar(l, "g_unpack_last_id", s->unpack_last_id == 0);
    image_scalar(l, "g_unpack_buf_id", s->unpack_buf_id == 0);
    // [DR-1.0.1 #72]
    image_scalar(l, "g_pcx_width", s->pcx_width == 0);
    image_scalar(l, "g_pcx_height", s->pcx_height == 0);
    // engine/util.
    image_scalar(l, "g_rand", s->rand_seed == ORACLE_RAND_SEED);
    // [DR-1.0.1 #74] CP_74 SWI-1.
    image_bytes(l, "g_sprintf_buf", s->sprintf_buf, sizeof s->sprintf_buf);
    // [DR-1.0.1 #77] CP_77 SWI-2: gui.c's colours; the rest zero.
    image_scalar(l, "g_font", s->font == NULL);
    image_scalar(l, "g_font_tiny", s->font_tiny == NULL);
    image_scalar(l, "g_font_normal", s->font_normal == NULL);
    image_scalar(l, "g_font_large", s->font_large == NULL);
    image_scalar(l, "g_text_x", s->text_x == 0);
    image_scalar(l, "g_text_y", s->text_y == 0);
    image_scalar(l, "g_text_left", s->text_left == 0);
    image_scalar(l, "g_gui_color_light", s->color_light == 0x14);
    image_scalar(l, "g_gui_color_face", s->color_face == 0x17);
    image_scalar(l, "g_gui_color_dark", s->color_dark == 0x1E);
    // [DR-1.0.1 #78]
    image_scalar(l, "g_textwin_line", s->textwin_line == 0);
    image_scalar(l, "g_textwin_last_line", s->textwin_last_line == 6);
    // [DR-1.0.1 #79] CP_79 SWI-2.
    image_scalar(l, "g_mda_dirty_rect.x1", s->mda_dirty_rect.x1 == 0);
    image_scalar(l, "g_mda_dirty_rect.y1", s->mda_dirty_rect.y1 == 0);
    image_scalar(l, "g_mda_dirty_rect.x2", s->mda_dirty_rect.x2 == 0);
    image_scalar(l, "g_mda_dirty_rect.y2", s->mda_dirty_rect.y2 == 0);
    // [DR-1.0.1 #82] CP_82 SWI-2.
    image_scalar(l, "g_gui_bounds_x1", s->gui_bounds_x1 == 0);
    image_scalar(l, "g_gui_bounds_y1", s->gui_bounds_y1 == 0);
    image_scalar(l, "g_gui_bounds_x2", s->gui_bounds_x2 == 0);
    image_scalar(l, "g_gui_bounds_y2", s->gui_bounds_y2 == 0);
    // [DR-1.0.1 #83] CP_83 SWI-1: the dispatcher's state (GLOBALS.tsv; src/common/gui.c:41).
    image_scalar(l, "g_gui_active", s->gui_active == NULL);
    image_scalar(l, "g_gui_default_id", s->gui_default_id == -1);
    // [DR-1.0.1 #84] CP_84 SWI-1: the five of TA-1.0.1.3 §4.10 (GLOBALS.tsv init no).
    image_scalar(l, "g_screen_buttons", s->screen_buttons == NULL);
    image_scalar(l, "g_panel_last_button", s->panel_last_button == NULL);
    const int16_t status[4] = {s->status_rect.x1, s->status_rect.y1, s->status_rect.x2,
                               s->status_rect.y2};
    image_words(l, "g_gui_status_rect", status, 4);
    image_scalar(l, "g_gui_status_layer", s->status_layer == NULL);
    const int16_t view[4] = {s->view_rect.x1, s->view_rect.y1, s->view_rect.x2, s->view_rect.y2};
    image_words(l, "g_view_rect", view, 4);
    // [DR-1.0.1 #96] CP_96 D-12: zero and NULL at the image (GLOBALS.tsv init no).
    image_bytes(l, "g_party", s->party, sizeof s->party);
    image_bytes(l, "g_prefs", s->prefs, sizeof s->prefs);
    image_scalar(l, "g_save_buffer", s->save_buffer == NULL);
    image_scalar(l, "g_heal_days", s->heal_days == 0);
    image_bytes(l, "g_ship_offsets", s->ship_offsets, sizeof s->ship_offsets);
    image_bytes(l, "g_ship_yoffsets", s->ship_yoffsets, sizeof s->ship_yoffsets);
    image_bytes(l, "g_mage_spell_names", s->mage_names, sizeof s->mage_names);
    image_bytes(l, "g_cleric_spell_names", s->cleric_names, sizeof s->cleric_names);
    // [DR-1.0.1 #104] CP_104 SWI-1: zero at the image (GLOBALS.tsv init no).
    const SharedTestScroller *sc = &s->scroller;
    image_scalar(l, "g_scroll_redraw", sc->redraw == 0);
    const int16_t scroll_pos[4] = {sc->pos[0].x, sc->pos[0].y, sc->pos[1].x, sc->pos[1].y};
    image_words(l, "g_scroll_pos", scroll_pos, 4);
    const int16_t scroll_step[4] = {sc->step[0].x, sc->step[0].y, sc->step[1].x, sc->step[1].y};
    image_words(l, "g_scroll_step", scroll_step, 4);
    image_scalar(l, "g_scroll_delay", sc->delay == 0);
    image_scalar(l, "g_scroll_next_tick", sc->next_tick == 0);
    image_scalar(l, "g_scroll_song", sc->song == 0);
    // [DR-1.0.1 #106] CP_106 SWI-1: zero and NULL at the image (GLOBALS.tsv init no); a RECT, a
    // POINT and the INPUT_EVENT as one word list each.
    const SjState *sj = &s->sj;
    image_scalar(l, "sj.quit_to_dos", sj->quit_to_dos == 0);
    image_scalar(l, "sj.title_pic", sj->title_pic == NULL);
    image_scalar(l, "sj.title_layer", sj->title_layer == NULL);
    image_scalar(l, "sj.title_sphere", sj->title_sphere == NULL);
    image_scalar(l, "sj.mouse_cursor_image", sj->mouse_cursor_image == NULL);
    image_scalar(l, "sj.main_drawbuf", sj->main_drawbuf == NULL);
    image_scalar(l, "sj.title_in_handler", sj->title_in_handler == 0);
    const INPUT_EVENT *tev = &sj->title_event;
    const int16_t event[8] = {tev->x,     tev->y,    tev->sec,  tev->ms,
                              tev->shift, tev->scan, tev->code, tev->type};
    image_words(l, "sj.title_event", event, 8);
    image_scalar(l, "sj.title_result.id", sj->title_result.id == 0);
    image_scalar(l, "sj.title_result.value", sj->title_result.value == 0);
    image_scalar(l, "sj.title_play", sj->title_play == 0);
    image_scalar(l, "sj.title_ticks", sj->title_ticks == 0);
    image_scalar(l, "sj.title_buttons", sj->title_buttons == NULL);
    const int16_t dirty[4] = {sj->title_dirty.x1, sj->title_dirty.y1, sj->title_dirty.x2,
                              sj->title_dirty.y2};
    image_words(l, "sj.title_dirty", dirty, 4);
    image_scalar(l, "sj.title_slide_ticks", sj->title_slide_ticks == 0);
    image_scalar(l, "sj.title_slide_hold_count", sj->title_slide_hold_count == 0);
    image_scalar(l, "sj.title_slide_phase", sj->title_slide_phase == 0);
    const int16_t slide_pos[2] = {sj->title_slide_pos.x, sj->title_slide_pos.y};
    image_words(l, "sj.title_slide_pos", slide_pos, 2);
    const int16_t slide_step[2] = {sj->title_slide_step.x, sj->title_slide_step.y};
    image_words(l, "sj.title_slide_step", slide_step, 2);
    image_scalar(l, "sj.title_slide_index", sj->title_slide_index == 0);
    image_scalar(l, "sj.title_zoom_ticks", sj->title_zoom_ticks == 0);
    image_scalar(l, "sj.title_zoom_scale", sj->title_zoom_scale == 0);
    image_scalar(l, "sj.title_zoom_phase", sj->title_zoom_phase == 0);
    image_scalar(l, "sj.title_zoom_hold_count", sj->title_zoom_hold_count == 0);
    image_scalar(l, "sj.title_zoom_index", sj->title_zoom_index == 0);
    // [DR-1.0.1 #126] CP_126 SWI-2: zero, OWNER_NONE and NULL at the image (GLOBALS.tsv init no);
    // each owner array one name, listed when any element qualifies.
    image_bytes(l, "g_world", s->world, sizeof s->world);
    bool port_at = false;
    bool port_off = false;
    for (int i = 0; i < 6; i++) {
        port_at = port_at || s->owners.port[i] == OWNER_NONE;
        port_off = port_off || s->owners.port[i] != OWNER_NONE;
    }
    image_field(l, "g_world.owners.port", port_at, port_off);
    bool building_at = false;
    bool building_off = false;
    for (int i = 0; i < 6; i++) {
        for (int j = 0; j < 10; j++) {
            building_at = building_at || s->owners.building[i][j] == OWNER_NONE;
            building_off = building_off || s->owners.building[i][j] != OWNER_NONE;
        }
    }
    image_field(l, "g_world.owners.building", building_at, building_off);
    image_scalar(l, "g_world.game.ship.weapons_items", s->ship_weapons_items == NULL);
    image_scalar(l, "g_world.game.enemy.weapons_items", s->enemy_weapons_items == NULL);
    // [DR-1.0.1 #173] CP_173 §4: the whole table zero at the image.
    image_words(l, "g_world.enemy_crew_hp", s->enemy_crew_hp, WORLD_ENEMY_CREW_HP_SLOTS);
    // [DR-1.0.1 #131] CP_131 SW-2: zero at the image (GLOBALS.tsv: g_quit_to_dos init no).
    image_scalar(l, "g_sf3.quit_to_dos", s->sf3.quit_to_dos == 0);
    // [DR-1.0.1 #142] CP_142 SW-1: C6's fields (TA-1.0.1.6 §4.2): the six GLOBALS.tsv marks
    // initialized at their values, the rest zero or NULL; an array or view_sprites one name.
    const Sf3SceneState *f = &s->sf3;
    image_scalar(l, "g_sf3.nav_planet", f->nav_planet == -1);
    image_scalar(l, "g_sf3.nav_poi", f->nav_poi == -1);
    image_scalar(l, "g_sf3.status_panel_redraw", f->status_panel_redraw == 1);
    image_scalar(l, "g_sf3.nav_marker_color", f->nav_marker_color == 0x0F);
    image_scalar(l, "g_sf3.dust_outward", f->dust_outward == 1);
    image_scalar(l, "g_sf3.turn_rate", f->turn_rate == 1);
    image_scalar(l, "g_sf3.wild_drawbuf_pos.x", f->wild_drawbuf_pos.x == 0);
    image_scalar(l, "g_sf3.wild_drawbuf_pos.y", f->wild_drawbuf_pos.y == 0);
    image_scalar(l, "g_sf3.wild_drawbuf_margin.x", f->wild_drawbuf_margin.x == 0);
    image_scalar(l, "g_sf3.wild_drawbuf_margin.y", f->wild_drawbuf_margin.y == 0);
    image_scalar(l, "g_sf3.dust_drift_input", f->dust_drift_input == 0);
    image_scalar(l, "g_sf3.start_mode", f->start_mode == 0);
    image_scalar(l, "g_sf3.mouse_cursor_image", f->mouse_cursor_image == NULL);
    bool sprite_at = false;
    bool sprite_off = false;
    for (int i = 0; i < VIEW_SPRITES_MAX; i++) {
        const VIEW_SPRITE *v = &f->view_sprites[i];
        const bool fields_at[7] = {v->x == 0,    v->w == 0,    v->h == 0,       v->y == 0,
                                   v->dist == 0, v->mode == 0, v->image == NULL};
        for (int k = 0; k < 7; k++) {
            sprite_at = sprite_at || fields_at[k];
            sprite_off = sprite_off || !fields_at[k];
        }
    }
    image_field(l, "g_sf3.view_sprites", sprite_at, sprite_off);
    image_pointers(l, "g_sf3.icon_weapon_ready", f->icon_weapon_ready, 5);
    image_scalar(l, "g_sf3.icon_weapon_loading", f->icon_weapon_loading == NULL);
    image_scalar(l, "g_sf3.icon_weapon_broken", f->icon_weapon_broken == NULL);
    image_pointers(l, "g_sf3.icon_enemy_ship", f->icon_enemy_ship, 8);
    image_pointers(l, "g_sf3.icon_own_ship", f->icon_own_ship, 8);
    image_pointers(l, "g_sf3.shot_images", f->shot_images, 18);
    image_pointers(l, "g_sf3.view_frame_images", f->view_frame_images, 5);
    image_pointers(l, "g_sf3.effect_images", f->effect_images, 5);
    image_pointers(l, "g_sf3.sun_images", f->sun_images, 5);
    image_pointers(l, "g_sf3.debris_images", f->debris_images, 5);
    image_pointers(l, "g_sf3.planet_images", f->planet_images, 8);
    image_pointers(l, "g_sf3.enemy_ship_images", f->enemy_ship_images, 9);
    image_scalar(l, "g_sf3.panel_saved_chain", f->panel_saved_chain == NULL);
    image_scalar(l, "g_sf3.status_panel_image2", f->status_panel_image2 == NULL);
    image_scalar(l, "g_sf3.status_panel_image", f->status_panel_image == NULL);
    image_scalar(l, "g_sf3.combat_buttons", f->combat_buttons == NULL);
    image_scalar(l, "g_sf3.nspace_buttons", f->nspace_buttons == NULL);
    image_scalar(l, "g_sf3.save_op_buffer", f->save_op_buffer == NULL);
    image_scalar(l, "g_sf3.wild_drawbuf", f->wild_drawbuf == NULL);
    image_scalar(l, "g_sf3.nav_marker_under", f->nav_marker_under == 0);
    // [DR-1.0.1 #219] CP_219 SW-1: C8's six (TA-1.0.1.8 §4.2): enemy_turn_rate 1 (GLOBALS.tsv init
    // yes), the port-only parley_mode -1, the rest zero or NULL.
    image_scalar(l, "g_sf3.weapon_blink_frame", f->weapon_blink_frame == 0);
    image_scalar(l, "g_sf3.ai_weave_side", f->ai_weave_side == 0);
    image_scalar(l, "g_sf3.ai_weave_time", f->ai_weave_time == 0);
    image_scalar(l, "g_sf3.enemy_turn_rate", f->enemy_turn_rate == 1);
    image_scalar(l, "g_sf3.parley_buttons", f->parley_buttons == NULL);
    image_scalar(l, "g_sf3.parley_mode", f->parley_mode == -1);
    // [DR-1.0.1 #265] CP_265 SW-1: C9's port_ledger (TA-1.0.1.9 §4.2), zero: its 42 bytes written.
    uint8_t ledger[ROL_SIZE];
    memset(ledger, 0x5A, sizeof ledger);
    world_rol_write(&f->port_ledger, ledger);
    bool ledger_zero = true;
    for (size_t i = 0; i < sizeof ledger; i++) {
        ledger_zero = ledger_zero && ledger[i] == 0;
    }
    image_scalar(l, "g_sf3.port_ledger", ledger_zero);
    // [DR-1.0.1 #300] CP_300 SW-1: OTC's g_otc (TA-1.0.1.10 §4.2): msg_lines 4 (GLOBALS.tsv 00C9
    // init 4), the rest zero or NULL; ai_item and active_base by their codecs' bytes.
    const OtcState *o = &s->otc;
    image_scalar(l, "g_otc.loot", o->loot == 0);
    image_scalar(l, "g_otc.msg_lines", o->msg_lines == 4);
    image_bytes(l, "g_otc.icon_slots", o->icon_slots, sizeof o->icon_slots);
    uint8_t item[ITEM_SIZE];
    memset(item, 0x5A, sizeof item);
    world_item_write(&o->ai_item, item);
    bool item_zero = true;
    for (size_t i = 0; i < sizeof item; i++) {
        item_zero = item_zero && item[i] == 0;
    }
    image_scalar(l, "g_otc.ai_item", item_zero);
    image_scalar(l, "g_otc.main_buttons", o->main_buttons == NULL);
    image_scalar(l, "g_otc.sailor_index", o->sailor_index == NULL);
    image_scalar(l, "g_otc.ai_item_source", o->ai_item_source == NULL);
    static uint8_t base[CHARACTER_SIZE];
    memset(base, 0x5A, sizeof base);
    world_character_write(&o->active_base, base);
    bool base_zero = true;
    for (size_t i = 0; i < sizeof base; i++) {
        base_zero = base_zero && base[i] == 0;
    }
    image_scalar(l, "g_otc.active_base", base_zero);
    return l->text;
}

// What the SF3 entry found: the snapshot, what was kept, and the probes of the private state, in
// order (CP_42 §4 program_image).
typedef struct ImageProbes {
    bool kept_screen, kept_host_screen, kept_dac;
    uint8_t bios_flags;
    uint16_t ticks_updated;      // 1: tick_update
    int16_t stamp_sec, stamp_ms; // 2: input_timestamp
    int16_t polled_count;        // 3: kbd_poll's one record
    INPUT_EVENT polled;
    int16_t left_count, up_count; // 4: the arrows
    uint32_t tick_calls;          // 6: timer_run_ticks
    uint8_t ticked;
    uint64_t poll_ns; // 7: game_poll with F10
    uint32_t poll_waits;
    int pauses;
    int16_t draw; // 8: brand_rand
} ImageProbes;

static ImageSnap image_before;
static ImageSnap image_after;
static bool image_before_taken;
static bool image_after_taken;
static ImageProbes image_probes;
static int image_pauses;
static uint32_t image_tick_calls;

// Off-image values for the screen's buffer's lists (never used through it: it is not current).
static DRAWBUF image_dummy_buffer;
static DRAWBUF_UPDATE image_dummy_update;
static DRAWBUF_ERASE image_dummy_erase;
static uint8_t image_dummy_bytes[4];

// The MSH image of a 3 x 3 cursor: width at +4, height at +6, pixels from +9.
static const uint8_t image_shape[18] = {0, 0, 0, 0, 3, 0, 3, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
static int16_t image_hotkeys[16] = {0x101, 0x102, 0x103, 0x104, 0x105, 0x106, 0x107, 0x108,
                                    0x109, 0x10A, 0x10B, 0x10C, 0x10D, 0x10E, 0x10F, 0x110};

static void image_tick(void) { image_tick_calls++; }

LOGGING_HANDLER(hot)
// [DR-1.0.1 #143] CP_143 SW-1: the calendar's updates, one per list.
LOGGING_HANDLER(CM)
LOGGING_HANDLER(CD)

// [DR-1.0.1 #53] CP_53 §4 program_image: engine/mem's live blocks before the dispatch, just before
// the switch and first thing at SF3's entry, and whether the entries had their blocks.
static size_t image_mem_base;
static size_t image_mem_at_switch;
static size_t image_mem_at_sf3;
static bool image_mem_sj_blocks;
static bool image_mem_sf3_block;
// [DR-1.0.1 #96] CP_96 SWI-3: the save buffer's file names after SJ's two pushes and after SF3's
// probe push.
static char image_save_name_sj[16];
static char image_save_name_sf3[16];

// [DR-1.0.1 #53] The rest of SJ's state, set from the pause box's first call: off the image, then
// the switch. #53: the live blocks just before it.
static void image_switch(void)
{
    // engine/input's event clock from 5 s; engine/tick's T_last at 5.01 s and a wait after
    // game_poll's check; the public tick globals.
    advance_to(5 * SEC);
    input_clock_reset();
    tick_sleep_next_tick();
    g_timer_ticks = 0x1234;
    g_hotkeys_hit = 5;
    g_timer_ticked = 1;
    g_timer_suspended = 1;
    // Passthrough, and q into the BIOS buffer (1071h; the last byte 10h).
    kbd_set_passthrough(1);
    push_key(0x10, true);
    input_pump();
    for (int i = 0; i < 50; i++) {
        g_input_queue[i] = (INPUT_EVENT){(int16_t)(100 + i), 60, 3, 4, 5, 0x33, 0x34, 7};
    }
    g_input_tail = 7;
    g_input_head = 12;
    g_input_count = 5;
    g_mouse_x = 123;
    g_mouse_y = 45;
    g_mouse_hide_count = 3;
    g_mouse_activity = 9;
    g_gui_state = 2;
    // engine/draw: the palette, the save-under flag, and the screen's buffer's fields that
    // video_init and drawbuf_create left at the image (its bits and next are already set).
    memset(g_palette, 0x2A, sizeof g_palette);
    g_drawbuf_erase_enabled = 1;
    g_screen_drawbuf.margin = (POINT){1, 2};
    g_screen_drawbuf.pos = (POINT){3, 4};
    g_screen_drawbuf.update = &image_dummy_update;
    g_screen_drawbuf.n_update = 7;
    g_screen_drawbuf.erase_buf = image_dummy_bytes;
    g_screen_drawbuf.erase_top = image_dummy_bytes + 1;
    g_screen_drawbuf.erase = &image_dummy_erase;
    g_screen_drawbuf.n_erase = 8;
    g_screen_drawbuf.prev = &image_dummy_buffer;
    // The target on no buffer's bitmap, so freeing the buffers cannot clear it: only the reset can.
    g_gfx_target_bits = image_dummy_bytes;
    g_gfx_target_max_y = 11;
    g_gfx_target_max_x = 12;
    g_gfx_target_origin_y = 13;
    g_gfx_target_origin_x = 14;
    g_gfx_target_stride = 15;
    g_gfx_target_rows = 16;
    // [DR-1.0.1 #68] The colour and the clippers' copy.
    gfx_set_color(0x1234);
    RECT clip_box = {1, 2, 3, 4};
    int16_t clip_x1 = 2;
    int16_t clip_y1 = 3;
    int16_t clip_x2 = 3;
    int16_t clip_y2 = 3;
    (void)clip_line_rect(&clip_x1, &clip_y1, &clip_x2, &clip_y2, &clip_box);
    // [DR-1.0.1 #71] Off the image: lib_init's real pointer kept, and the handler unregistered, so
    // only the reset can restore the size and the ids.
    shutdown_unregister(decomp_buffer_free);
    g_unpack_buf_size = 0x1234;
    g_unpack_last_id = 5;
    g_unpack_buf_id = 6;
    // [DR-1.0.1 #72] CP_72 SWI-1.
    g_pcx_width = 320;
    g_pcx_height = 200;
    // [DR-1.0.1 #77] CP_77 SWI-2: the fonts are lib_init's, off the image already; the pen and the
    // colours here.
    g_text_x = 21;
    g_text_y = 22;
    g_text_left = 23;
    g_gui_color_light = 24;
    g_gui_color_face = 25;
    g_gui_color_dark = 26;
    // [DR-1.0.1 #78] CP_78 SWI-7.
    g_textwin_line = 7;
    g_textwin_last_line = 9;
    // [DR-1.0.1 #79] CP_79 SWI-2.
    g_mda_dirty_rect = (RECT){31, 32, 33, 34};
    // [DR-1.0.1 #82] CP_82 SWI-2.
    g_gui_bounds_x1 = 1;
    g_gui_bounds_y1 = 2;
    g_gui_bounds_x2 = 3;
    g_gui_bounds_y2 = 4;
    // [DR-1.0.1 #83] CP_83 SWI-1.
    static GADGET switch_gadget;
    g_gui_active = &switch_gadget;
    g_gui_default_id = 5;
    // [DR-1.0.1 #84] CP_84 SWI-1 (D-19).
    static GFX_LAYER switch_layer;
    g_screen_buttons = &switch_gadget;
    g_panel_last_button = &switch_gadget;
    g_gui_status_rect = (RECT){1, 2, 3, 4};
    g_gui_status_layer = &switch_layer;
    g_view_rect = (RECT){5, 6, 7, 8};
    // [DR-1.0.1 #96] CP_96 D-12: game/shared's state, every byte off the image; g_save_buffer is
    // image_sj's pushes' block.
    static uint8_t switch_5a[PARTY_SIZE];
    memset(switch_5a, 0x5A, sizeof switch_5a);
    world_party_read(switch_5a, &g_party);
    world_prefs_read(switch_5a, &g_prefs);
    g_heal_days = 7;
    for (int b = 0; b < 16; b++) {
        g_ship_offsets[b].dx = (int8_t)(b + 1);
        g_ship_offsets[b].dy = (int8_t)-(b + 1);
        g_ship_yoffsets[b] = (int8_t)(b + 1);
    }
    static char switch_name[] = "name";
    for (int i = 0; i < 69; i++) {
        g_mage_spell_names[i] = switch_name;
    }
    for (int i = 0; i < 37; i++) {
        g_cleric_spell_names[i] = switch_name;
    }
    // [DR-1.0.1 #104] CP_104 D-9: the scroller's six, every word off the image.
    SharedTestScroller scroll = {1, {{1, 2}, {3, 4}}, {{5, 6}, {7, 8}}, 9, 0x1234, 5};
    shared_test_scroller_set(&scroll);
    // [DR-1.0.1 #106] CP_106 D-10: g_sj, every field off the image; the pointers name the case's
    // dummies, which no reset frees.
    static uint8_t switch_bytes[4];
    static GFX_LAYER switch_sj_layer;
    static MDA_ANIM switch_sphere;
    static DRAWBUF switch_drawbuf;
    g_sj.quit_to_dos = 1;
    g_sj.title_pic = switch_bytes;
    g_sj.title_layer = &switch_sj_layer;
    g_sj.title_sphere = &switch_sphere;
    g_sj.mouse_cursor_image = switch_bytes + 1;
    g_sj.main_drawbuf = &switch_drawbuf;
    g_sj.title_in_handler = 2;
    g_sj.title_event = (INPUT_EVENT){1, 2, 3, 4, 5, 6, 7, 8};
    g_sj.title_result.id = 9;
    g_sj.title_result.value = 10;
    g_sj.title_play = 11;
    g_sj.title_ticks = 0x12345678;
    g_sj.title_buttons = &switch_gadget;
    g_sj.title_dirty = (RECT){12, 13, 14, 15};
    g_sj.title_slide_ticks = 0x12345678;
    g_sj.title_slide_hold_count = 16;
    g_sj.title_slide_phase = 17;
    g_sj.title_slide_pos = (POINT){18, 19};
    g_sj.title_slide_step = (POINT){20, 21};
    g_sj.title_slide_index = 22;
    g_sj.title_zoom_ticks = 0x12345678;
    g_sj.title_zoom_scale = 23;
    g_sj.title_zoom_phase = 24;
    g_sj.title_zoom_hold_count = 25;
    g_sj.title_zoom_index = 26;
    // [DR-1.0.1 #126] CP_126 D-9: g_world, every codec byte 5Ah, every owner nonzero, and both
    // weapons_items at the block's weapons, as load_game sets them.
    static uint8_t switch_world[WORLD_GSF_SIZE];
    memset(switch_world, 0x5A, sizeof switch_world);
    world_gsf_read(switch_world, &g_world);
    for (int i = 0; i < 6; i++) {
        g_world.owners.port[i] = (uint16_t)(i + 1);
        for (int j = 0; j < 10; j++) {
            g_world.owners.building[i][j] = (uint16_t)(0x100 + 10 * i + j);
        }
    }
    g_world.game.ship.weapons_items = g_world.game.weapons;
    g_world.game.enemy.weapons_items = g_world.game.enemy_weapons;
    // [DR-1.0.1 #173] CP_173 §4: entries 0-119 are 5A5Ah from the record; 120-143 distinct and
    // nonzero, so no entry is at the image before the switch.
    for (int i = WORLD_GSF_ENEMY_CREW_HP; i < WORLD_ENEMY_CREW_HP_SLOTS; i++) {
        g_world.enemy_crew_hp[i] = (int16_t)(0x4400 + i);
    }
    // [DR-1.0.1 #131] CP_131 D-11: g_sf3 off the image, quit_to_dos 7 as disk_menu's quit sets it.
    g_sf3.quit_to_dos = 7;
    // [DR-1.0.1 #142] CP_142 SW-1: C6's fields off the image: the six initialized ones at other
    // nonzero values, every other field, element and sprite record nonzero; the pointers name the
    // case's dummies, which no reset frees.
    static uint8_t switch_sf3_bytes[4];
    static GADGET switch_sf3_gadget;
    static DRAWBUF switch_sf3_drawbuf;
    uint8_t *const p = switch_sf3_bytes;
    g_sf3.nav_planet = 5;
    g_sf3.nav_poi = 6;
    g_sf3.status_panel_redraw = 2;
    g_sf3.nav_marker_color = 3;
    g_sf3.dust_outward = 2;
    g_sf3.turn_rate = 3;
    g_sf3.wild_drawbuf_pos = (POINT){1, 2};
    g_sf3.wild_drawbuf_margin = (POINT){3, 4};
    g_sf3.dust_drift_input = 5;
    g_sf3.start_mode = 6;
    g_sf3.mouse_cursor_image = p;
    for (int i = 0; i < VIEW_SPRITES_MAX; i++) {
        g_sf3.view_sprites[i] = (VIEW_SPRITE){(int16_t)(i + 1), 2, 3, 4, 0x12345, 1, p + 1};
    }
    uint8_t **const arrays[] = {
        g_sf3.icon_weapon_ready, g_sf3.icon_enemy_ship,  g_sf3.icon_own_ship, g_sf3.shot_images,
        g_sf3.view_frame_images, g_sf3.effect_images,    g_sf3.sun_images,    g_sf3.debris_images,
        g_sf3.planet_images,     g_sf3.enemy_ship_images};
    const size_t lengths[] = {5, 8, 8, 18, 5, 5, 5, 5, 8, 9};
    for (size_t a = 0; a < sizeof lengths / sizeof lengths[0]; a++) {
        for (size_t i = 0; i < lengths[a]; i++) {
            arrays[a][i] = p + 2;
        }
    }
    g_sf3.icon_weapon_loading = p + 3;
    g_sf3.icon_weapon_broken = p + 3;
    g_sf3.panel_saved_chain = &switch_sf3_gadget;
    g_sf3.status_panel_image2 = p;
    g_sf3.status_panel_image = p + 1;
    g_sf3.combat_buttons = &switch_sf3_gadget;
    g_sf3.nspace_buttons = &switch_sf3_gadget;
    g_sf3.save_op_buffer = p + 2;
    g_sf3.wild_drawbuf = &switch_sf3_drawbuf;
    g_sf3.nav_marker_under = 7;
    // [DR-1.0.1 #219] CP_219 SW-1: C8's six off the image: enemy_turn_rate 2, parley_mode 3, the
    // others nonzero or the case's gadget.
    g_sf3.weapon_blink_frame = 0x10001;
    g_sf3.ai_weave_side = 4;
    g_sf3.ai_weave_time = 0x20002;
    g_sf3.enemy_turn_rate = 2;
    g_sf3.parley_buttons = &switch_sf3_gadget;
    g_sf3.parley_mode = 3;
    // [DR-1.0.1 #265] CP_265 SW-1: C9's port_ledger off the image.
    g_sf3.port_ledger.taxes_owed = 7;
    g_sf3.port_ledger.base[4] = 9;
    g_sf3.port_ledger.sailor_dice.bonus = 3;
    // [DR-1.0.1 #300] CP_300 SW-1: OTC's g_otc off its image: loot 1, msg_lines 9, every icon slot
    // nonzero (the last 5), the item's id 7, three pointers and one field of the base.
    static uint16_t switch_otc_sailors[2];
    static COMBAT_ITEM switch_otc_item;
    g_otc.loot = 1;
    g_otc.msg_lines = 9;
    memset(g_otc.icon_slots, 1, sizeof g_otc.icon_slots);
    g_otc.icon_slots[47] = 5;
    g_otc.ai_item.id = 7;
    g_otc.main_buttons = &switch_sf3_gadget;
    g_otc.sailor_index = switch_otc_sailors;
    g_otc.ai_item_source = &switch_otc_item;
    g_otc.active_base.gold = 3;
    // [DR-1.0.1 #143] CP_143 SW-1: one update in each calendar list, both run (CM CD in the log),
    // so the lists are live before the switch.
    tick_calendar_subscribe(CALENDAR_MINUTE, CM);
    tick_calendar_subscribe(CALENDAR_DAY, CD);
    tick_calendar_run(CALENDAR_MINUTE);
    tick_calendar_run(CALENDAR_DAY);
    // engine/util. [DR-1.0.1 #74] CP_74 SWI-1: all 256 bytes off the image.
    memset(g_sprintf_buf, 'S', sizeof g_sprintf_buf);
    brand_srand(&g_rand, 0x44C0);
    for (int i = 0; i < 3; i++) {
        brand_rand(&g_rand);
    }
    advance_to(6250 * MS);
    image_snap(&image_before);
    image_before_taken = true;
    // [DR-1.0.1 #53]
    image_mem_at_switch = mem_test_live();
    ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
    proc_exec(&next);
}

// The stand-in pause box (process state, AD-2): its first call switches, the second returns.
static void image_pause_box(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    log_word("pause");
    if (image_pauses++ == 0) {
        image_switch();
    }
}

static void image_sj(void)
{
    log_word("sj");
    lib_init(3);
    shutdown_register(A, "A");
    // [DR-1.0.1 #53] Two blocks of engine/mem, one of them above 64 KB, live until the switch.
    void *small_block = mem_alloc("image", 128);
    void *large_block = mem_alloc("image", 70000);
    image_mem_sj_blocks = small_block != NULL && large_block != NULL;
    // [DR-1.0.1 #96] CP_96 D-12: two pushes with no buffer: AD-8's block, the depth 2.
    save_buffer_push();
    save_buffer_push();
    snprintf(image_save_name_sj, sizeof image_save_name_sj, "%s", g_sprintf_buf);
    DrawTestCursor arrow;
    draw_test_cursor(&arrow);
    image_arrow_bits = arrow.bits;
    // Two buffers, the first selected with margins (the target's origin off 0); the kept screen
    // and DAC.
    static const POINT origin = {0, 0};
    static const POINT margin = {2, 3};
    DRAWBUF *first = drawbuf_create(320, 200, 0, 10, 0, 0, &origin, &margin);
    drawbuf_create(320, 200, 0, 10, 0, 0, &origin, &origin);
    drawbuf_select(first);
    memcpy(g_screen, kept_screen, sizeof kept_screen);
    host_present(g_screen);
    video_dac_write(kept_dac, 0, 256);
    // A mouse with a 3 x 3 cursor drawn at (5, 6): saved under, with its rectangle.
    g_mouse_present = 0xFFFF;
    g_mouse_x = 5;
    g_mouse_y = 6;
    mouse_set_cursor(image_shape);
    g_mouse_activity = 1;
    mouse_cursor_draw();
    // Left and Up: both arrow axes -3 (four records).
    push_key(0x4B, true);
    push_key(0x48, true);
    input_pump();
    timer_set_tick_handler(image_tick);
    hotkeys_set(hot, 16, image_hotkeys);
    // A wait before game_poll's check, so both wait counts leave the image: the check records 1,
    // and image_switch's wait makes the count 2.
    tick_sleep_next_tick();
    // F10: game_poll calls the pause box, which switches.
    push_key(0x44, true);
    game_poll();
}

static void image_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    // [DR-1.0.1 #53] The switch's resets freed SJ's blocks; this one the quit's resets free.
    image_mem_at_sf3 = mem_test_live();
    image_mem_sf3_block = mem_alloc("image", 256) != NULL;
    image_snap(&image_after);
    image_after_taken = true;
    // [DR-1.0.1 #96] CP_96 SWI-3: a probe push names the depth at the image, then is popped.
    save_buffer_push();
    snprintf(image_save_name_sf3, sizeof image_save_name_sf3, "%s", g_sprintf_buf);
    save_buffer_pop();
    ImageProbes *p = &image_probes;
    p->kept_screen = memcmp(g_screen, kept_screen, sizeof kept_screen) == 0;
    p->kept_host_screen = memcmp(host_screen(), kept_screen, sizeof kept_screen) == 0;
    p->kept_dac = memcmp(host_dac(), kept_dac, sizeof kept_dac) == 0;
    p->bios_flags = input_test_bios_flags();
    // 1. T_last: no tick since the switch (a stale 5.01 s gives 124).
    tick_update();
    p->ticks_updated = g_timer_ticks;
    // 2. The event clock from the switch (a stale start gives (1, 250)).
    input_timestamp(&p->stamp_sec, &p->stamp_ms);
    // 3. The BIOS buffer, flags and last byte kept, the mouse reset.
    kbd_poll();
    p->polled_count = g_input_count;
    p->polled = g_input_queue[0];
    // 4. Both arrow axes at 0: each make queues two records (stale axes queue none).
    push_key(0x4B, true);
    input_pump();
    p->left_count = g_input_count;
    push_key(0x48, true);
    input_pump();
    p->up_count = g_input_count;
    // 5. No hotkey handler (it would log "hot").
    hotkeys_call_handler();
    // 6. No tick handler enabled.
    uint32_t calls_before = image_tick_calls;
    timer_run_ticks();
    p->tick_calls = image_tick_calls - calls_before;
    p->ticked = g_timer_ticked;
    // Disabled again (a no-op at the image), so a kept flag fails here and not as probe 7's call of
    // a cleared handler.
    timer_disable_tick_handler();
    // 7. The wait counts and g_paused at the image: game_poll sleeps to 6.26 s and the kept pause
    // box returns (a kept g_paused loops on kbd_poll for good: CTest's timeout).
    push_key(0x44, true);
    uint32_t waits_before = waits;
    game_poll();
    p->poll_waits = waits - waits_before;
    p->poll_ns = host_time_ns();
    p->pauses = image_pauses;
    // 8. The stream at seed 1.
    p->draw = brand_rand(&g_rand);
    // [DR-1.0.1 #143] 9. Both calendar lists empty (CP_143 SW-1): a stale list logs CM or CD after
    // sf3:3.
    tick_calendar_run(CALENDAR_MINUTE);
    tick_calendar_run(CALENDAR_DAY);
}

// [DR-1.0.1 #53] CP_53 §4: engine/mem's blocks are part of the image. A block live before the
// dispatch makes the base at least 1; the resets before the first entry free it, as they do at
// every entry, so the count just before the switch is SJ's two blocks alone.
UTEST(switch, program_image)
{
    ASSERT_TRUE(start_case(true));
    input_test_bios_init(0xA0);
    tick_set_pause_box(image_pause_box);
    image_pauses = 0;
    image_tick_calls = 0;
    image_before_taken = false;
    image_after_taken = false;
    memset(&image_probes, 0, sizeof image_probes);
    image_blocks = draw_test_live_blocks();
    kept_fill();
    ASSERT_FALSE(all_zero(kept_screen, sizeof kept_screen));
    ASSERT_FALSE(all_zero(kept_dac, sizeof kept_dac));
    ASSERT_NE(0, memcmp(kept_dac, draw_test_default_dac(), sizeof kept_dac));
    ASSERT_TRUE(mem_alloc("before", 64) != NULL);
    image_mem_base = mem_test_live();
    ASSERT_TRUE(image_mem_base >= 1);
    image_mem_at_switch = SIZE_MAX;
    image_mem_at_sf3 = SIZE_MAX;
    image_mem_sj_blocks = false;
    image_mem_sf3_block = false;
    // [DR-1.0.1 #96]
    image_save_name_sj[0] = '\0';
    image_save_name_sf3[0] = '\0';
    ASSERT_EQ(-1, files_access("temp1.sf", 0));
    ASSERT_EQ(-1, files_access("temp2.sf", 0));

    const ModuleEntries entries = {image_sj, image_sf3, NULL};
    EXPECT_EQ(0, app_dispatch(&REQUEST_SJ, &entries));
    // [DR-1.0.1 #143] CM CD: the calendar's lists ran before the switch (CP_143 SW-1).
    EXPECT_STREQ("R1 R2 sj pause CM CD A stop R1 R2 sf3:3 pause stop R1 R2", test_log);
    EXPECT_EQ(g_rand.seed, ORACLE_RAND_SEED);

    // [DR-1.0.1 #71] [DR-1.0.1 #77] [DR-1.0.1 #96] engine/mem: SJ's two blocks, the decompression
    // buffer, the three fonts (CP_77 SWI-7) and AD-8's save buffer (CP_96 SWI-2) live at the
    // switch, none at SF3's entry, none after the quit.
    EXPECT_TRUE(image_mem_sj_blocks);
    EXPECT_TRUE(image_mem_sf3_block);
    // [DR-1.0.1 #77] [DR-1.0.1 #96]
    EXPECT_EQ((size_t)7, image_mem_at_switch);
    // [DR-1.0.1 #96] CP_96 SWI-3: the depth 2 before the switch, at its image (0) at SF3's entry;
    // the probe's file popped, SJ's second one left for the case to remove.
    EXPECT_STREQ("temp2.sf", image_save_name_sj);
    EXPECT_STREQ("temp1.sf", image_save_name_sf3);
    EXPECT_EQ(-1, files_access("temp1.sf", 0));
    EXPECT_EQ(0, files_unlink("temp2.sf"));
    EXPECT_EQ((size_t)0, image_mem_at_sf3);
    EXPECT_EQ((size_t)0, mem_test_live());

    // Before the switch every field was off the image; at the next entry every one is at it.
    ASSERT_TRUE(image_before_taken);
    ASSERT_TRUE(image_after_taken);
    ImageList list;
    EXPECT_STREQ("", image_list(&image_before, true, &list));
    EXPECT_EQ(image_before.stamp_sec, 1);
    EXPECT_EQ(image_before.stamp_ms, 250);
    EXPECT_EQ(image_before.passthrough, 1);
    EXPECT_STREQ("", image_list(&image_after, false, &list));
    EXPECT_EQ(image_after.stamp_sec, 6);
    EXPECT_EQ(image_after.stamp_ms, 250);

    // Kept: the screen, host's screen and DAC, the BIOS state.
    const ImageProbes *p = &image_probes;
    EXPECT_TRUE(p->kept_screen);
    EXPECT_TRUE(p->kept_host_screen);
    EXPECT_TRUE(p->kept_dac);
    EXPECT_EQ(p->bios_flags, 0xA0);

    // The probes of the private state.
    EXPECT_EQ(p->ticks_updated, 0);
    EXPECT_EQ(p->stamp_sec, 6);
    EXPECT_EQ(p->stamp_ms, 250);
    EXPECT_EQ(p->polled_count, 1);
    EXPECT_EQ(p->polled.x, 0);
    EXPECT_EQ(p->polled.y, 0);
    EXPECT_EQ(p->polled.sec, 6);
    EXPECT_EQ(p->polled.ms, 250);
    EXPECT_EQ(p->polled.shift, 0x02A0);
    EXPECT_EQ(p->polled.scan, 0x10);
    EXPECT_EQ(p->polled.code, 0x71);
    EXPECT_EQ(p->polled.type, 6);
    EXPECT_EQ(p->left_count, 3);
    EXPECT_EQ(p->up_count, 5);
    EXPECT_EQ(p->tick_calls, 0u);
    EXPECT_EQ(p->ticked, 1);
    EXPECT_EQ(p->poll_ns, 6260 * MS);
    EXPECT_EQ(p->poll_waits, 1u);
    EXPECT_EQ(p->pauses, 2);
    EXPECT_EQ(p->draw, ORACLE_FIRST_DRAW);

    tick_set_pause_box(NULL);
    app_stop();
}

// ------------------------------------------- [DR-1.0.1 #345] SW-GO: game_over's ending to SJ

// SJ's entries: the first notes the arrow and execs SF3 (start mode 3); the second and third
// snapshot the state at SJ's entry (the image, the live blocks, the slots: the log kept across
// slots_all_free), the second execs SF3 again, the third returns (the quit).
static int go_sj_calls;
static int go_sf3_calls;
static ImageSnap go_snap[2];
static size_t go_live[2];
static bool go_free[2];

// What R1 saw at each switch, before the module resets: the save-under flag and the scroller.
typedef struct GoSwitch {
    uint16_t erase;
    SharedTestScroller scroller;
} GoSwitch;

static GoSwitch go_switch[8];
static int go_switches;

static void go_probe(void)
{
    if (go_switches < 8) {
        go_switch[go_switches].erase = g_drawbuf_erase_enabled;
        shared_test_scroller(&go_switch[go_switches].scroller);
    }
    go_switches++;
}

static void go_sj(void)
{
    log_word("sj");
    int k = go_sj_calls++;
    if (k == 0) {
        DrawTestCursor arrow;
        draw_test_cursor(&arrow);
        image_arrow_bits = arrow.bits;
    } else if (k <= 2) {
        image_snap(&go_snap[k - 1]);
        go_live[k - 1] = mem_test_live();
        char kept[sizeof test_log];
        memcpy(kept, test_log, sizeof kept);
        go_free[k - 1] = slots_all_free();
        memcpy(test_log, kept, sizeof kept);
    }
    if (k < 2) {
        ModuleRequest next = {.module = MODULE_SF3, .sf3_start_mode = 3};
        proc_exec(&next);
    }
}

// SF3's entries: a module's lib_init(3), then the real game_over(0), the next time game_over(5).
static void go_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    lib_init(3);
    game_over(go_sf3_calls++ == 0 ? 0 : 5);
}

// SW-GO (CP_345 D-6): SJ, SF3's game_over(0), SJ, SF3's game_over(5), SJ, quit. At SJ's second and
// third entries every field is at the image, no block is live (the six fonts gone: CP_345 R-3), the
// slots are free and the save-under flag is 7. The log: three SJ and two SF3 entries, each after
// R1 R2, and no fatal. R1's probe shows the endings' fields were off the image at the switch: the
// flag 0, the scroller's delay 25 and its picture at y -113 (a picture under 112 rows run to its
// end), the song 5 for reason 0 and 0 for reason 5.
UTEST(switch, game_over_to_sj)
{
    ASSERT_TRUE(start_case(true));
    r1_probe = go_probe;
    go_sj_calls = 0;
    go_sf3_calls = 0;
    go_switches = 0;
    memset(go_snap, 0, sizeof go_snap);
    memset(go_live, 0xFF, sizeof go_live);
    memset(go_free, 0, sizeof go_free);
    image_blocks = draw_test_live_blocks();

    const ModuleEntries entries = {go_sj, go_sf3, NULL};
    EXPECT_EQ(0, app_dispatch(&REQUEST_SJ, &entries));
    r1_probe = NULL;
    EXPECT_STREQ("R1 R2 sj stop R1 R2 sf3:3 stop R1 R2 sj stop R1 R2 sf3:3 stop R1 R2 sj stop "
                 "R1 R2",
                 test_log);
    EXPECT_TRUE(proc_last_fatal() == NULL);
    EXPECT_EQ(3, go_sj_calls);
    EXPECT_EQ(2, go_sf3_calls);

    ImageList list;
    for (int i = 0; i < 2; i++) {
        EXPECT_STREQ("", image_list(&go_snap[i], false, &list));
        EXPECT_EQ((size_t)0, go_live[i]);
        EXPECT_TRUE(go_free[i]);
        EXPECT_EQ(ORACLE_ERASE_ENABLED, go_snap[i].erase_enabled);
    }

    // R1's calls: before SJ, SF3, SJ, SF3, SJ, and after the quit; the third and the fifth follow
    // the endings.
    ASSERT_EQ(6, go_switches);
    static const int after_ending[2] = {2, 4};
    static const int16_t song[2] = {5, 0};
    for (int i = 0; i < 2; i++) {
        const GoSwitch *w = &go_switch[after_ending[i]];
        EXPECT_EQ(0, w->erase);
        EXPECT_EQ(25, w->scroller.delay);
        EXPECT_EQ(-113, w->scroller.pos[0].y);
        EXPECT_EQ(song[i], w->scroller.song);
    }
    app_stop();
}

// ------------------------------------------------------------------ Mel and the switch (#374)

// [DR-1.0.1 #374] The library's two timbres, and folder "mel": the fonts, the endings' files,
// song 0 of 2,400 ticks (20 s) and the library, made the installation (CP_374 SW-3, SW-4).
static const uint8_t mel_lib[2][2] = {{0, 0}, {1, 0}};

static bool mel_installation(void)
{
    char dir[800];
    int n = snprintf(dir, sizeof dir, "%s/mel", SCRATCH);
    return n >= 0 && (size_t)n < sizeof dir && text_test_write_fonts(dir) && ending_files(dir) &&
           audio_test_write_song(dir, 0, 2400, mel_lib, 2) &&
           audio_test_write_library(dir, mel_lib, 2) && content_set_installation(dir);
}

// [DR-1.0.1 #374] SW-3 (TA-1.0.1.12 §4.2; CP_374 D-13): g_sound_enabled 0 keeps lib_init(3) from
// starting Mel and from registering "MEL" (no M in the map, Mel down: a play starts nothing); the
// module resets' audio_reset sets it to 1 again, and the next lib_init(3) starts Mel and registers
// it in the slot lib_init_steps shows.
UTEST(switch, sound_flag_lib_init)
{
    ASSERT_TRUE(start_case(true));
    ASSERT_TRUE(mel_installation());
    proc_run_resets();
    g_sound_enabled = 0;
    lib_init(3);
    EXPECT_STREQ("G4 G3 G2 G1 P4 P3 V P2 P1", slot_map());
    mel_music_play(0);
    EXPECT_EQ(0, mel_music_is_playing());
    shutdown_init();
    proc_run_resets();
    EXPECT_EQ(1, g_sound_enabled);
    lib_init(3);
    EXPECT_STREQ("G3 G2 G1 P4 P3 V M P2 P1", slot_map());
    mel_music_play(0);
    EXPECT_EQ(1, mel_music_is_playing());
    audio_reset();
    shutdown_init();
    app_stop();
}

// [DR-1.0.1 #374] SW-4: what R1 saw at the switch to B, and what B saw.
static int sw4_r1_calls;
static int16_t sw4_r1[2];
static int16_t sw4_b[3];

static void sw4_probe(void)
{
    if (sw4_r1_calls++ == 1) {
        sw4_r1[0] = mel_music_is_playing();
        mel_music_play(0);
        sw4_r1[1] = mel_music_is_playing();
    }
}

// Entry A: Mel started and playing, "MEL" unregistered so the exec's pass keeps it, the flag 0,
// then B.
static void sw4_sj(void)
{
    log_word("sj");
    lib_init(3);
    mel_music_play(0);
    shutdown_unregister(sound_shutdown);
    g_sound_enabled = 0;
    proc_exec(&(ModuleRequest){.module = MODULE_SF3, .sf3_start_mode = 3});
}

// Entry B: the flag and the song before and after a module's lib_init(3); then it returns.
static void sw4_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    sw4_b[0] = g_sound_enabled;
    mel_music_play(0);
    sw4_b[1] = mel_music_is_playing();
    lib_init(3);
    mel_music_play(0);
    sw4_b[2] = mel_music_is_playing();
}

// [DR-1.0.1 #374] SW-4 (TA-1.0.1.12 §4.2; CP_374 D-9, D-10): with app_start's own audio stop, the
// exec stops the song before the resets (R1 sees none playing, and Mel still started plays the
// next), and audio_reset, after R1, brings Mel down and sets the flag to 1: B finds Mel down until
// its lib_init(3) starts it.
UTEST(switch, audio_across_exec)
{
    ASSERT_TRUE(start_case_stop(true, true));
    ASSERT_TRUE(mel_installation());
    r1_probe = sw4_probe;
    sw4_r1_calls = 0;
    memset(sw4_r1, 0xFF, sizeof sw4_r1);
    memset(sw4_b, 0xFF, sizeof sw4_b);
    const ModuleEntries entries = {sw4_sj, sw4_sf3, NULL};
    app_dispatch(&REQUEST_SJ, &entries);
    r1_probe = NULL;
    EXPECT_TRUE(proc_last_fatal() == NULL);
    EXPECT_STREQ("R1 R2 sj R1 R2 sf3:3 R1 R2", test_log);
    EXPECT_EQ(0, sw4_r1[0]);
    EXPECT_EQ(1, sw4_r1[1]);
    EXPECT_EQ(1, sw4_b[0]);
    EXPECT_EQ(0, sw4_b[1]);
    EXPECT_EQ(1, sw4_b[2]);
    EXPECT_EQ(0, mel_music_is_playing());
    audio_reset();
    shutdown_init();
    app_stop();
}

// ------------------------------------------------- [DR-1.0.1 #377] SW-5: a song's stop row

// What entry A and entry B saw: the time before each one's play, and B's mel_music_is_playing.
static bool sw5_keep_mel;
static uint64_t sw5_a_ns;
static uint64_t sw5_b_ns;
static int16_t sw5_b_playing;

// Entry A: Mel started, song 0 played at 1 s, then at 1.1 s the exec to B; "MEL" kept registered
// (the exec's pass stops the song in sound_shutdown) or unregistered (the audio stop stops it).
static void sw5_sj(void)
{
    log_word("sj");
    lib_init(3);
    sw5_a_ns = host_time_ns();
    advance_to(SEC);
    mel_music_play(0);
    advance_to(1100 * MS);
    if (!sw5_keep_mel) {
        shutdown_unregister(sound_shutdown);
    }
    proc_exec(&(ModuleRequest){.module = MODULE_SF3, .sf3_start_mode = 3});
}

// Entry B: Mel down at its entry (a play starts nothing), started by its lib_init(3), song 0 played
// at 2 s; it returns at 2.25 s, and the quit's pass stops the song.
static void sw5_sf3(int16_t start_mode)
{
    log_sf3(start_mode);
    sw5_b_playing = mel_music_is_playing();
    mel_music_play(0);
    lib_init(3);
    sw5_b_ns = host_time_ns();
    advance_to(2 * SEC);
    mel_music_play(0);
    advance_to(2250 * MS);
}

// SW-5 (CP_377 §4; GD:RL-9; TA-1.0.1.12 §4.8): in both variants the song A plays is stopped at the
// switch (tick 12: 1.1 s - 1 s) with its stop row in A's run 0, B's first play writes nothing, and
// B's song is stopped at tick 30 (2.25 s - 2 s) in run 1.
UTEST(switch, song_stopped_at_a_switch)
{
    static const char music[] = "run\tkind\tnumber\ttick\tstatus\tdata1\tdata2\n"
                                "0\tplay\t0\t\t\t\t\n"
                                "0\tevent\t0\t0\t192\t0\t0\n"
                                "0\tstop\t0\t12\t\t\t\n"
                                "1\tplay\t0\t\t\t\t\n"
                                "1\tevent\t0\t0\t192\t0\t0\n"
                                "1\tstop\t0\t30\t\t\t\n";
    static const char *const leaves[2] = {"sw5_keep", "sw5_unregister"};
    for (int v = 0; v < 2; v++) {
        ASSERT_TRUE(start_case_stop(true, true));
        ASSERT_TRUE(mel_installation());
        char dir[800];
        int n = snprintf(dir, sizeof dir, "%s/%s", SCRATCH, leaves[v]);
        ASSERT_TRUE(n > 0 && (size_t)n < sizeof dir);
        ASSERT_TRUE(host_remove_tree(dir) && host_make_dirs(dir));
        sw5_keep_mel = v == 0;
        sw5_a_ns = UINT64_MAX;
        sw5_b_ns = UINT64_MAX;
        sw5_b_playing = -1;
        trace_enable(dir);
        const ModuleEntries entries = {sw5_sj, sw5_sf3, NULL};
        int code = app_dispatch(&REQUEST_SJ, &entries);
        bool written = trace_finish();
        char path[900];
        snprintf(path, sizeof path, "%s/music.tsv", dir);
        size_t size = 0;
        char *data = host_load_file(path, &size);
        bool same =
            data != NULL && size == strlen(music) && memcmp(data, music, strlen(music)) == 0;
        if (!same) {
            fprintf(stderr, "%s:\n--- got\n%.*s--- expected\n%s---\n", path,
                    data != NULL ? (int)size : 0, data != NULL ? data : "", music);
        }
        host_free(data);
        bool fatal = proc_last_fatal() != NULL;
        audio_reset();
        shutdown_init();
        app_stop();
        EXPECT_EQ(0, code);
        EXPECT_FALSE(fatal);
        EXPECT_STREQ("R1 R2 sj R1 R2 sf3:3 R1 R2", test_log);
        EXPECT_LT(sw5_a_ns, SEC);
        EXPECT_LT(sw5_b_ns, 2 * SEC);
        EXPECT_EQ(0, sw5_b_playing);
        EXPECT_TRUE(written);
        EXPECT_TRUE(same);
    }
}

// ------------------------------------------------------------------------ exit paths (CTest)

#ifdef PROC_SWITCH_EXITS

static void H_second_fatal(void) { proc_fatal(FATAL_FILE, 0, "B.DAT"); }

static void first_fatal_sj(void)
{
    shutdown_register(H_second_fatal, "H");
    proc_fatal(FATAL_PORT, 0, "first");
}

static void handler_prints(void)
{
    fprintf(stderr, "handler ran\n");
    fflush(stderr);
}

// Each case ends the process: CTest checks its exit code and stderr (tests/CMakeLists.txt), so no
// case reaches an assertion of its own.
#define EXIT_CASE_BEGIN() (void)utest_result

// A second fatal in one dispatch ends the process with 1 and no second box.
UTEST(switch_exit, second_fatal)
{
    EXIT_CASE_BEGIN();
    test_begin(fake_stop);
    const ModuleEntries entries = {first_fatal_sj, NULL, NULL};
    app_dispatch(&REQUEST_SJ, &entries);
    exit(99); // not reached: the second fatal ends the process with 1
}

// Without a dispatcher, proc_exit runs the handlers and exits with its code.
UTEST(switch_exit, exit_no_dispatcher)
{
    EXIT_CASE_BEGIN();
    test_begin(fake_stop);
    shutdown_register(handler_prints, "prints");
    proc_exit(3);
}

// Without a dispatcher, proc_exec is a fatal: its box's text, then exit 1.
UTEST(switch_exit, exec_no_dispatcher)
{
    EXIT_CASE_BEGIN();
    test_begin(fake_stop);
    proc_exec(&REQUEST_SJ);
}

// proc_terminate runs no handler.
UTEST(switch_exit, terminate)
{
    EXIT_CASE_BEGIN();
    test_begin(fake_stop);
    shutdown_register(handler_prints, "prints");
    proc_terminate(4);
}

// A dispatch ended by error_exit(7), its fatal still recorded; any other result exits 98.
static void dispatch_ended_by_fatal(void)
{
    test_begin(fake_stop);
    error_code = 7;
    const ModuleEntries entries = {error_sj, NULL, NULL};
    if (app_dispatch(&REQUEST_SJ, &entries) != 1 || proc_last_fatal() == NULL) {
        exit(98);
    }
}

// The second fatal is per dispatch: after a dispatch ended by a fatal, a fatal outside a dispatch
// is a first one (its box, then the exit path without a dispatcher, exit 1), and the fatal its
// handler raises is a second one (no box).
UTEST(switch_exit, fatal_after_dispatch)
{
    EXIT_CASE_BEGIN();
    dispatch_ended_by_fatal();
    shutdown_register(H_second_fatal, "H");
    proc_fatal(FATAL_PORT, 0, "later");
}

// The ended dispatch's fatal no longer stands: a quit marked in proc_exit(0)'s handlers makes 2.
UTEST(switch_exit, quit_after_dispatch)
{
    EXIT_CASE_BEGIN();
    dispatch_ended_by_fatal();
    shutdown_register(Q, "Q");
    proc_exit(0);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal cases need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_proc_switch: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
