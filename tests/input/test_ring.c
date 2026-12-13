// [DR-1.0.1 #38] input.ring (TA-1.0.1.1 §4.3, §8; coding plan CP_38 §4): the event ring and its
// readers as SJ_decomp src/common/input.c has them, the mouse's events and variables
// (src/common/mouse.c), input_pump, the event clock on virtual time, and input_reset's program
// image. Events are host events pushed into host's queue in virtual time (host queues nothing
// else). The clang-cl-asan-ubsan build sees any write past the 50 records. [DR-1.0.1 #201] The
// replay's flush hook (SJPORT_REPLAY builds: msvc-debug).
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "host/host.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#define MS 1000000ULL
#define SEC 1000000000ULL

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static void push_key(int scan, bool down)
{
    HostInput in = {HOST_KEY, (uint8_t)scan, false, down, 0, 0, 0, 0};
    host_push_input(&in);
}

static void push_button(int which, bool down, int x, int y)
{
    HostInput in = {HOST_MOUSE_BUTTON, 0, false, down, (uint8_t)which, (int16_t)x, (int16_t)y, 0};
    host_push_input(&in);
}

static void push_move(int x, int y)
{
    HostInput in = {HOST_MOUSE_MOVE, 0, false, false, 0, (int16_t)x, (int16_t)y, 0};
    host_push_input(&in);
}

// As input.keyboard's: host up in virtual time with its queue empty, the BIOS state first created
// with Num Lock, the program image, the ring empty, the clock at 0, the mouse at (15, 180).
static bool start(void)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_test_observe(NULL, NULL);
    input_test_bios_init(0x20);
    input_reset();
    input_init();
    input_clock_reset();
    g_mouse_x = 15;
    g_mouse_y = 180;
    return true;
}

enum { MAX_READ = 64 };
static INPUT_EVENT got[MAX_READ];

static int read_all(void)
{
    int n = 0;
    INPUT_EVENT ev;
    while (input_get(&ev) != 0) {
        if (n < MAX_READ) {
            got[n] = ev;
        }
        n++;
    }
    return n;
}

// ---------------------------------------------------------------------------------- the ring

UTEST(ring, get_empty)
{
    // Callers read the type when nothing is queued: x, y and type are written, nothing else.
    ASSERT_TRUE(start());
    INPUT_EVENT ev = {111, 222, 333, 444, 555, 666, 777, 888};
    EXPECT_EQ(input_get(&ev), 0);
    EXPECT_EQ(ev.x, 15);
    EXPECT_EQ(ev.y, 180);
    EXPECT_EQ(ev.type, 0);
    EXPECT_EQ(ev.sec, 333);
    EXPECT_EQ(ev.ms, 444);
    EXPECT_EQ(ev.shift, 555);
    EXPECT_EQ(ev.scan, 666);
    EXPECT_EQ(ev.code, 777);
}

UTEST(ring, get_order)
{
    ASSERT_TRUE(start());
    push_button(0, true, 1, 2);
    push_button(0, false, 3, 4);
    push_button(1, true, 5, 6);
    input_pump();
    ASSERT_EQ(g_input_count, 3);
    ASSERT_EQ(g_input_head, 3);
    static const int16_t types[3] = {3, 2, 5};
    for (int i = 0; i < 3; i++) {
        EXPECT_EQ(g_input_queue[i].type, types[i]);
        INPUT_EVENT ev;
        memset(&ev, 0, sizeof ev);
        EXPECT_EQ(input_get(&ev), 1);
        EXPECT_EQ(ev.type, types[i]);
        EXPECT_EQ(ev.x, 1 + 2 * i);
        EXPECT_EQ(ev.y, 2 + 2 * i);
        EXPECT_EQ(g_input_tail, i + 1);
        EXPECT_EQ(g_input_count, 2 - i);
    }
    INPUT_EVENT ev;
    EXPECT_EQ(input_get(&ev), 0);
    EXPECT_EQ(ev.type, 0);
}

UTEST(ring, find_all_50)
{
    ASSERT_TRUE(start());
    // 51 writes, left down and up in turn: the 51st (a down) overwrites slot 0.
    for (int i = 0; i < 51; i++) {
        push_button(0, (i % 2) == 0, i, 0);
    }
    ASSERT_EQ(read_all(), 49);
    ASSERT_EQ(g_input_count, 0);
    ASSERT_EQ(g_input_queue[0].x, 50);
    // All 50 records, read or not.
    EXPECT_EQ(input_find_event(0, 3, 1), 1);
    EXPECT_EQ(g_input_queue[0].type, 3);
    EXPECT_EQ(input_find_event(1, 3, 1), 1);
    EXPECT_EQ(g_input_queue[0].type, 0);
    EXPECT_EQ(g_input_queue[2].type, 3);
    EXPECT_EQ(input_find_event(1, 3, 1), 1);
    EXPECT_EQ(g_input_queue[2].type, 0);
    EXPECT_EQ(input_find_event(0, 2, 1), 1);
    // No match, with consume: nothing is written (AD-18: no 51st record's type).
    INPUT_EVENT before[50];
    memcpy(before, g_input_queue, sizeof before);
    EXPECT_EQ(input_find_event(1, 7, 1), 0);
    EXPECT_EQ(input_find_event(1, 3, 2), 0);
    EXPECT_EQ(input_find_event(1, 6, -0x44), 0);
    EXPECT_EQ(memcmp(before, g_input_queue, sizeof before), 0);
    // The last record is scanned.
    memset(g_input_queue, 0, sizeof g_input_queue);
    g_input_queue[49].type = 4;
    g_input_queue[49].code = 1;
    EXPECT_EQ(input_find_event(1, 4, 1), 1);
    EXPECT_EQ(g_input_queue[49].type, 0);
    // The type byte is compared as a 16-bit word: 0103h and FF03h are not 3.
    g_input_queue[5].type = 0x0103;
    g_input_queue[5].code = 1;
    g_input_queue[6].type = -253;
    g_input_queue[6].code = 1;
    EXPECT_EQ(input_find_event(1, 3, 1), 0);
    EXPECT_EQ(g_input_queue[5].type, 0x0103);
    EXPECT_EQ(g_input_queue[6].type, -253);
    g_input_queue[7].type = 3;
    g_input_queue[7].code = 1;
    EXPECT_EQ(input_find_event(1, 3, 1), 1);
    EXPECT_EQ(g_input_queue[7].type, 0);
}

UTEST(ring, overflow)
{
    ASSERT_TRUE(start());
    for (int i = 0; i < 49; i++) {
        push_button(0, true, i, 0);
    }
    input_pump();
    EXPECT_EQ(g_input_count, 49);
    EXPECT_EQ(g_input_head, 49);
    // The writers go on at the head whatever the count; the count stays at 49.
    push_button(0, true, 49, 0);
    input_pump();
    EXPECT_EQ(g_input_queue[49].x, 49);
    EXPECT_EQ(g_input_head, 0);
    EXPECT_EQ(g_input_count, 49);
    push_button(0, true, 50, 0);
    input_pump();
    EXPECT_EQ(g_input_queue[0].x, 50);
    EXPECT_EQ(g_input_head, 1);
    EXPECT_EQ(g_input_count, 49);
    ASSERT_EQ(read_all(), 49);
    EXPECT_EQ(got[0].x, 50);
    for (int i = 1; i < 49; i++) {
        EXPECT_EQ(got[i].x, i);
    }
    EXPECT_EQ(g_input_tail, 49);
    // The overwrites left the tail behind the head; a flush puts both at 0. Then kbd_poll with 49
    // queued takes the key from the buffer and drops it.
    input_flush();
    for (int i = 0; i < 49; i++) {
        push_button(1, true, i, 0);
    }
    input_pump();
    ASSERT_EQ(g_input_count, 49);
    int16_t head = g_input_head;
    push_key(0x1E, true);
    push_key(0x1E, false);
    kbd_poll();
    EXPECT_EQ(g_input_count, 49);
    EXPECT_EQ(g_input_head, head);
    ASSERT_EQ(read_all(), 49);
    for (int i = 0; i < 49; i++) {
        EXPECT_EQ(got[i].type, 5);
    }
    kbd_poll();
    EXPECT_EQ(read_all(), 0);
}

UTEST(ring, flush_init)
{
    ASSERT_TRUE(start());
    push_button(0, true, 1, 1);
    push_button(0, false, 1, 1);
    input_pump();
    ASSERT_EQ(g_input_count, 2);
    // A key host still holds is taken by the flush's pump, then discarded with the buffer.
    push_key(0x1E, true);
    push_key(0x1E, false);
    input_flush();
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(g_input_head, 0);
    EXPECT_EQ(g_input_tail, 0);
    EXPECT_EQ(g_input_queue[0].type, 3);
    EXPECT_EQ(g_input_queue[1].type, 2);
    kbd_poll();
    EXPECT_EQ(read_all(), 0);
    // input_init clears passthrough.
    EXPECT_EQ(kbd_set_passthrough(7), 7);
    input_init();
    EXPECT_EQ(kbd_set_passthrough(-1), 0);
}

UTEST(ring, reset)
{
    ASSERT_TRUE(start());
    // An arrow held, Caps Lock on, everything of the program's set.
    push_key(0x4D, true);
    ASSERT_EQ(read_all(), 2);
    push_key(0x3A, true);
    push_key(0x3A, false);
    input_pump();
    ASSERT_EQ(input_test_bios_flags(), 0x60);
    g_mouse_present = 0xFFFF;
    g_mouse_x = 100;
    g_mouse_y = 50;
    g_mouse_hide_count = 1;
    g_mouse_activity = 9;
    g_gui_state = 1;
    kbd_set_passthrough(7);
    host_advance_to_ns(5 * SEC);
    input_clock_reset();
    host_advance_to_ns(7 * SEC);
    // input_reset does not pump: this stays in host's queue.
    push_button(0, true, 3, 4);
    input_reset();
    static INPUT_EVENT zero[50]; // all 0
    EXPECT_EQ(memcmp(g_input_queue, zero, sizeof zero), 0);
    EXPECT_EQ(g_input_tail, 0);
    EXPECT_EQ(g_input_head, 0);
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(kbd_set_passthrough(-1), 0);
    EXPECT_EQ(g_mouse_present, 0);
    EXPECT_EQ(g_mouse_x, 0);
    EXPECT_EQ(g_mouse_y, 0);
    EXPECT_EQ(g_mouse_hide_count, 0);
    EXPECT_EQ(g_mouse_activity, 0);
    EXPECT_EQ(g_gui_state, 0);
    int16_t sec = -1;
    int16_t ms = -1;
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, 7);
    EXPECT_EQ(ms, 0);
    // The BIOS state is the machine's.
    EXPECT_EQ(input_test_bios_flags(), 0x60);
    // The pending button, then the arrow's break: the axis is released, so nothing queues.
    input_pump();
    EXPECT_EQ(g_input_count, 1);
    push_key(0x4D, false);
    kbd_poll();
    ASSERT_EQ(read_all(), 1);
    EXPECT_EQ(got[0].type, 3);
}

// --------------------------------------------------------------------------------- the clock

UTEST(ring, timestamp)
{
    ASSERT_TRUE(start());
    host_advance_to_ns(1 * SEC);
    input_clock_reset();
    host_advance_to_ns(1 * SEC + 1234 * MS + 500000);
    int16_t sec = -1;
    int16_t ms = -1;
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, 1);
    EXPECT_EQ(ms, 234);
    push_button(0, true, 1, 1);
    ASSERT_EQ(read_all(), 1);
    EXPECT_EQ(got[0].sec, 1);
    EXPECT_EQ(got[0].ms, 234);
    // The seconds wrap as the original's 16-bit int.
    host_advance_to_ns(1 * SEC + 32768 * SEC);
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, -32768);
    EXPECT_EQ(ms, 0);
    host_advance_to_ns(1 * SEC + 65536 * SEC + 999 * MS);
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, 0);
    EXPECT_EQ(ms, 999);
    // Time before the clock's start (a restart of virtual time): 0.
    host_use_virtual_time(&clock_1993, NULL, NULL);
    host_advance_to_ns(500 * MS);
    input_timestamp(&sec, &ms);
    EXPECT_EQ(sec, 0);
    EXPECT_EQ(ms, 0);
}

// --------------------------------------------------------------------------------- the mouse

UTEST(ring, mouse)
{
    ASSERT_TRUE(start());
    // Motion: the position; the activity while the cursor is shown.
    push_move(100, 50);
    input_pump();
    EXPECT_EQ(g_mouse_x, 100);
    EXPECT_EQ(g_mouse_y, 50);
    EXPECT_EQ(g_mouse_activity, 1);
    EXPECT_EQ(g_input_count, 0);
    g_mouse_activity = 7;
    g_mouse_hide_count = 1;
    push_move(101, 51);
    input_pump();
    EXPECT_EQ(g_mouse_x, 101);
    EXPECT_EQ(g_mouse_y, 51);
    EXPECT_EQ(g_mouse_activity, 7);
    g_mouse_hide_count = 0;
    // Buttons: the position and one record each; shift written 0 in a used slot.
    g_input_queue[0].shift = 0x1234;
    g_input_queue[0].scan = 0x55;
    push_button(0, true, 10, 20);
    push_button(0, false, 11, 21);
    push_button(1, true, 300, 180);
    push_button(1, false, 299, 179);
    input_pump();
    EXPECT_EQ(g_mouse_x, 299);
    EXPECT_EQ(g_mouse_y, 179);
    EXPECT_EQ(g_mouse_activity, 7);
    ASSERT_EQ(read_all(), 4);
    static const int16_t types[4] = {3, 2, 5, 4};
    static const int16_t xs[4] = {10, 11, 300, 299};
    static const int16_t ys[4] = {20, 21, 180, 179};
    for (int i = 0; i < 4; i++) {
        EXPECT_EQ(got[i].type, types[i]);
        EXPECT_EQ(got[i].x, xs[i]);
        EXPECT_EQ(got[i].y, ys[i]);
        EXPECT_EQ(got[i].shift, 0);
        EXPECT_EQ(got[i].scan, 0);
        EXPECT_EQ(got[i].code, 1);
    }
    // The middle button: nothing (AD-18).
    push_button(2, true, 50, 50);
    push_button(2, false, 50, 50);
    input_pump();
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(g_input_head, 4);
    EXPECT_EQ(g_mouse_x, 299);
    EXPECT_EQ(g_mouse_y, 179);
    // mouse_idle_tick: 0 stays 0; otherwise + 1, wrapping to 0.
    g_mouse_activity = 0;
    mouse_idle_tick();
    EXPECT_EQ(g_mouse_activity, 0);
    g_mouse_activity = 254;
    mouse_idle_tick();
    EXPECT_EQ(g_mouse_activity, 255);
    mouse_idle_tick();
    EXPECT_EQ(g_mouse_activity, 0);
}

// ---------------------------------------------------------------------------------- the pump

typedef struct Seen {
    int calls;
    HostInputKind kinds[8];
    uint8_t locks[8];  /* the event's locks (a focus gain's) */
    int16_t counts[8]; /* g_input_count when the observer ran */
    int16_t xs[8];     /* g_mouse_x when the observer ran */
} Seen;

static void observe(const HostInput *in, void *ctx)
{
    Seen *seen = ctx;
    if (seen->calls < 8) {
        seen->kinds[seen->calls] = in->kind;
        seen->locks[seen->calls] = in->locks;
        seen->counts[seen->calls] = g_input_count;
        seen->xs[seen->calls] = g_mouse_x;
    }
    seen->calls++;
}

UTEST(ring, pump)
{
    ASSERT_TRUE(start());
    Seen seen;
    memset(&seen, 0, sizeof seen);
    input_test_observe(observe, &seen);
    push_key(0x1E, true);
    push_button(0, true, 5, 5);
    // A focus gain between the keys (CP_38 D-15): Caps Lock on from here.
    HostInput gain = {HOST_FOCUS_GAINED, 0, false, false, 0, 0, 0, 0x60};
    host_push_input(&gain);
    // A kind host does not have, on purpose: engine/input must ignore it, its locks included.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    HostInput unknown = {(HostInputKind)7, 0x1F, false, true, 0, 9, 9, 0x40};
    host_push_input(&unknown);
    push_key(0x00, true);
    push_key(0x80, true);
    push_move(7, 7);
    input_pump();
    // Each event in order, seen before the model took it.
    ASSERT_EQ(seen.calls, 7);
    // The kinds as ints: 7 is the unknown one.
    static const int kinds[7] = {HOST_KEY, HOST_MOUSE_BUTTON, HOST_FOCUS_GAINED, 7,
                                 HOST_KEY, HOST_KEY,          HOST_MOUSE_MOVE};
    for (int i = 0; i < 7; i++) {
        EXPECT_EQ((int)seen.kinds[i], kinds[i]);
    }
    EXPECT_EQ(seen.locks[2], 0x60);
    EXPECT_EQ(seen.counts[1], 0);
    EXPECT_EQ(seen.counts[2], 1);
    EXPECT_EQ(seen.xs[6], 5);
    EXPECT_EQ(g_mouse_x, 7);
    EXPECT_EQ(g_input_count, 1);
    // The gain set Caps Lock; the unknown kind (its locks 40h included) and the keys with scan 0
    // and 80h did nothing: the last byte is still a's, the word the one made before the gain.
    EXPECT_EQ(input_test_bios_flags(), 0x60);
    kbd_poll();
    ASSERT_EQ(read_all(), 2);
    EXPECT_EQ(got[1].type, 6);
    EXPECT_EQ(got[1].code, 0x61);
    EXPECT_EQ(got[1].scan, 0x1E);
    EXPECT_EQ(got[1].shift, 0x0260);
    kbd_poll();
    EXPECT_EQ(read_all(), 0);
    // NULL stops the observer.
    input_test_observe(NULL, NULL);
    push_button(0, false, 5, 5);
    input_pump();
    EXPECT_EQ(seen.calls, 7);
    EXPECT_EQ(g_input_count, 1);
}

// ------------------------------------------------------------------ [DR-1.0.1 #201] the flush hook

#ifdef SJPORT_REPLAY
// TA-1.0.1.1 §4.3 as amended 2026-11-28 (coding plan CP_201 D-9, §4 rows RF-1 to RF-8): the hook's
// calls and the keys each reported. Replay builds only.
static int flush_calls;
static uint16_t flush_keys[8];

static void count_flush(uint16_t keys)
{
    if (flush_calls < 8) {
        flush_keys[flush_calls] = keys;
    }
    flush_calls++;
}

// start() with the hook set and its log empty; nothing pending in the ring or the BIOS buffer.
static bool start_hooked(void)
{
    if (!start()) {
        return false;
    }
    flush_calls = 0;
    memset(flush_keys, 0, sizeof flush_keys);
    input_set_flush_hook(count_flush);
    return true;
}

// The ring holds count unread records from tail, of these types in order.
static void put_unread(int tail, const int16_t *types, int count)
{
    for (int i = 0; i < count; i++) {
        g_input_queue[(tail + i) % 50].type = types[i];
    }
    g_input_tail = (int16_t)tail;
    g_input_head = (int16_t)((tail + count) % 50);
    g_input_count = (int16_t)count;
}

// One letter key, make and break, into the BIOS buffer through a pump.
static void bios_word(int scan)
{
    push_key(scan, true);
    push_key(scan, false);
    input_pump();
}

UTEST(ring, flush_hook_nothing)
{
    // RF-1: nothing queued, no call.
    ASSERT_TRUE(start_hooked());
    input_flush();
    EXPECT_EQ(flush_calls, 0);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_own_pump)
{
    // RF-2: a letter host still holds is pumped by the flush itself, then counted.
    ASSERT_TRUE(start_hooked());
    push_key(0x1E, true);
    push_key(0x1E, false);
    input_flush();
    ASSERT_EQ(flush_calls, 1);
    EXPECT_EQ(flush_keys[0], 1);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_types)
{
    // RF-3: one unread record, type 6 counts; type 0 (consumed) does not.
    static const int16_t key[1] = {6};
    static const int16_t consumed[1] = {0};
    ASSERT_TRUE(start_hooked());
    put_unread(0, key, 1);
    input_flush();
    ASSERT_EQ(flush_calls, 1);
    EXPECT_EQ(flush_keys[0], 1);
    put_unread(0, consumed, 1);
    input_flush();
    EXPECT_EQ(flush_calls, 1);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_wraps)
{
    // RF-4: from tail 49 the walk wraps to record 0, whose type is the one that counts; then both.
    static const int16_t first_consumed[2] = {0, 6};
    static const int16_t both[2] = {6, 6};
    ASSERT_TRUE(start_hooked());
    put_unread(49, first_consumed, 2);
    input_flush();
    ASSERT_EQ(flush_calls, 1);
    EXPECT_EQ(flush_keys[0], 1);
    put_unread(49, both, 2);
    input_flush();
    ASSERT_EQ(flush_calls, 2);
    EXPECT_EQ(flush_keys[1], 2);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_bios_and_ring)
{
    // RF-5: two unread records from tail 48 and one BIOS word.
    static const int16_t both[2] = {6, 6};
    ASSERT_TRUE(start_hooked());
    bios_word(0x1E);
    put_unread(48, both, 2);
    input_flush();
    ASSERT_EQ(flush_calls, 1);
    EXPECT_EQ(flush_keys[0], 3);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_full)
{
    // RF-6: the BIOS buffer full (15 words) and 49 unread records.
    static const int letters[15] = {0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
                                    0x18, 0x19, 0x1E, 0x1F, 0x20, 0x21, 0x22};
    int16_t types[49];
    for (int i = 0; i < 49; i++) {
        types[i] = (int16_t)(2 + i % 5);
    }
    ASSERT_TRUE(start_hooked());
    for (int i = 0; i < 15; i++) {
        bios_word(letters[i]);
    }
    put_unread(0, types, 49);
    input_flush();
    ASSERT_EQ(flush_calls, 1);
    EXPECT_EQ(flush_keys[0], 64);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_read_records)
{
    // RF-7: records before the tail are read (count 0): no call.
    ASSERT_TRUE(start_hooked());
    for (int i = 0; i < 5; i++) {
        g_input_queue[i].type = 6;
    }
    g_input_tail = 5;
    g_input_head = 5;
    g_input_count = 0;
    input_flush();
    EXPECT_EQ(flush_calls, 0);
    input_set_flush_hook(NULL);
}

UTEST(ring, flush_hook_cleared)
{
    // RF-8: with the hook cleared, keys queued are flushed as before and nothing is called.
    static const int16_t key[1] = {6};
    ASSERT_TRUE(start_hooked());
    input_set_flush_hook(NULL);
    bios_word(0x1E);
    put_unread(7, key, 1);
    input_flush();
    EXPECT_EQ(flush_calls, 0);
    EXPECT_EQ(g_input_count, 0);
    EXPECT_EQ(g_input_head, 0);
    EXPECT_EQ(g_input_tail, 0);
    kbd_poll();
    EXPECT_EQ(g_input_count, 0);
}
#endif

UTEST_MAIN()

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
