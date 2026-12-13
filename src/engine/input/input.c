// [DR-1.0.1 #27] [DR-1.0.1 #38] Module engine/input (TA-1.0.1 §3; TA-1.0.1.1 §4.3, AD-1, AD-4,
// AD-5, AD-18; coding plan CP_38 D-2, D-3, D-6-D-10): the original's event ring and its readers,
// the keyboard path of kbd_isr pulled from host by input_pump, kbd_poll over the BIOS keyboard
// (input_bios.c), the mouse's state and events, the event clock on port time, and the program
// image input_reset restores. The original: SJ_decomp src/common/input.c and mouse.c.
// [DR-1.0.1 #201] The replay's flush hook (SJPORT_REPLAY; coding plan CP_201 D-9).
#include "engine/input/input.h"
#include "input_internal.h"

#include "host/host.h"

#include <stdbool.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #38] The ring's size, the writers' count limit, the key event's type.
enum {
    INPUT_RING = 50,
    INPUT_COUNT_MAX = 49, /* the writers' count stays below 50; kbd_poll drops at 49 */
    INPUT_TYPE_KEY = 6,
};

// [DR-1.0.1 #38] The program's state (D-10: input_reset restores it).
INPUT_EVENT g_input_queue[INPUT_RING];
int16_t g_input_tail, g_input_head, g_input_count;
uint16_t g_mouse_present;
int16_t g_mouse_x, g_mouse_y, g_mouse_hide_count;
uint8_t g_mouse_activity;
uint16_t g_gui_state;

// [DR-1.0.1 #38] kbd_isr's state and the event clock's start, the program's too.
static int16_t g_kbd_passthrough;
static int16_t g_kbd_arrow_y, g_kbd_arrow_x;
static uint64_t input_clock_start_ns; /* D-9: the port time of input_clock_reset */

// [DR-1.0.1 #38] The test observer (engine/input/input_test.h).
InputTestObserver input_observer;
void *input_observer_ctx;

// ---------------------------------------------------------------------------------- the clock

// [DR-1.0.1 #38] D-9. Original: SJ input_clock_reset (CODE_152A:04F9).
void input_clock_reset(void) { input_clock_start_ns = host_time_ns(); }

// [DR-1.0.1 #38] D-9: whole milliseconds of port time since input_clock_reset (0 if time went back,
// which only a test's restart of virtual time does); the seconds as the original's 16-bit int,
// wrapped without an implementation-defined conversion. The original's 55-ms off-by-one is not kept
// (TA-1.0.1.1 §4.3). Original: SJ input_timestamp (CODE_152A:051F).
void input_timestamp(int16_t *sec, int16_t *ms)
{
    uint64_t now = host_time_ns();
    uint64_t elapsed = now > input_clock_start_ns ? now - input_clock_start_ns : 0;
    uint64_t total_ms = elapsed / 1000000u;
    uint32_t s = (uint32_t)((total_ms / 1000u) & 0xFFFFu);
    *sec = s >= 0x8000u ? (int16_t)((int32_t)s - 0x10000) : (int16_t)s;
    *ms = (int16_t)(total_ms % 1000u);
}

// ------------------------------------------------------------------------------- the producers

// [DR-1.0.1 #38] What every writer of the original does after filling the head record: the time
// stamp, the count raised while below 49, the head advanced (mod 50), whatever the count
// (TA-1.0.1.1 §4.3).
static void input_queue_advance(void)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    input_timestamp(&ev->sec, &ev->ms);
    if (g_input_count < INPUT_COUNT_MAX) {
        g_input_count++;
    }
    g_input_head++;
    if (g_input_head == INPUT_RING) {
        g_input_head = 0;
    }
}

// [DR-1.0.1 #38] D-3: an arrow's key event, code = -scan; shift stays as the slot holds it, as
// kbd_isr left it.
static void input_queue_arrow_key(int16_t scan)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    ev->x = g_mouse_x;
    ev->y = g_mouse_y;
    ev->type = INPUT_TYPE_KEY;
    ev->scan = scan;
    ev->code = (int16_t)-scan;
    input_queue_advance();
}

// [DR-1.0.1 #38] D-3: a direction event (8-13), shift, scan and code 0.
static void input_queue_direction(int16_t type)
{
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    ev->shift = 0;
    ev->x = g_mouse_x;
    ev->y = g_mouse_y;
    ev->type = type;
    ev->code = 0;
    ev->scan = 0;
    input_queue_advance();
}

// [DR-1.0.1 #38] D-3: the arrow cases of kbd_isr for a byte without passthrough (E0 already
// dropped). A make that changes its axis queues the key event and the direction event; a break that
// clears its axis queues 12 or 13. True when the byte goes no further: an arrow, or an arrow's
// repeat while g_gui_state is 0; false for every other byte and for an arrow's repeat the BIOS then
// takes. Original: SJ kbd_isr (CODE_152A:0049).
static bool input_arrow_step(uint8_t byte)
{
    // Left, right, up, down: the axis, its value while the key is down, the direction event.
    static const struct {
        uint8_t make;
        bool vertical;
        int16_t target, direction;
    } arrows[4] = {
        {0x4B, false, -3, 8}, {0x4D, false, 3, 9}, {0x48, true, -3, 10}, {0x50, true, 3, 11}};
    int found = -1;
    for (int i = 0; i < 4; i++) {
        if (arrows[i].make == (byte & 0x7F)) {
            found = i;
        }
    }
    if (found < 0) {
        return false;
    }
    int16_t *axis = arrows[found].vertical ? &g_kbd_arrow_y : &g_kbd_arrow_x;
    int16_t target = arrows[found].target;
    int16_t direction = arrows[found].direction;
    int16_t release = arrows[found].vertical ? 13 : 12;
    int16_t type = 0;
    if ((byte & 0x80) == 0) {
        if (*axis != target) {
            *axis = target;
            input_queue_arrow_key((int16_t)byte);
            type = direction;
        }
    } else if (*axis != 0) {
        *axis = 0;
        type = release;
    }
    if (type != 0) {
        input_queue_direction(type);
        return true;
    }
    return g_gui_state == 0;
}

// [DR-1.0.1 #38] D-3: TA-1.0.1.1 §4.3's key path. The byte is the "port 60h" byte; passthrough
// hands it to the BIOS with its E0, otherwise kbd_isr reads past E0 (host never sends the fake
// shifts E0 2Ah: SDL maps them to no key) and takes the arrows.
static void input_key(const HostInput *in)
{
    uint8_t byte = (uint8_t)(in->scan | (in->down ? 0u : 0x80u));
    input_bios_set_last_byte(byte);
    if (g_kbd_passthrough != 0) {
        input_bios_step(byte, in->extended);
    } else if (!input_arrow_step(byte)) {
        input_bios_step(byte, false);
    }
}

// [DR-1.0.1 #38] D-8: every motion and button sets the position; a motion while the cursor is shown
// sets the activity; a button queues {x, y, time, 0, 0, code 1, type 3/2 left down/up, 5/4 right}.
// No g_mouse_present test (TA-1.0.1.1 §4.3). Original: SJ mouse_event_handler (CODE_0AC5:0201).
static void input_mouse(const HostInput *in)
{
    g_mouse_x = in->x;
    g_mouse_y = in->y;
    if (in->kind == HOST_MOUSE_MOVE) {
        if (g_mouse_hide_count == 0) {
            g_mouse_activity = 1;
        }
        return;
    }
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    ev->shift = 0;
    ev->type = in->button == 0 ? (in->down ? 3 : 2) : (in->down ? 5 : 4);
    ev->x = g_mouse_x;
    ev->y = g_mouse_y;
    ev->code = 1;
    ev->scan = 0;
    input_queue_advance();
}

// [DR-1.0.1 #38] D-2: each event is taken whole before the next host call, so a quit handler that
// leaves through host_next_input (proc_quit's longjmp) leaves the model consistent. A focus gain
// sets the BIOS's Scroll, Num and Caps Lock to its locks (D-15; TA-1.0.1.1 §4.3, amended
// 2026-11-03). Other kinds, a key with scan 0 or 80h and above, and buttons other than left and
// right (AD-18's middle button) are ignored.
void input_pump(void)
{
    input_bios_ensure();
    HostInput in;
    while (host_next_input(&in)) {
        if (input_observer != NULL) {
            input_observer(&in, input_observer_ctx);
        }
        switch (in.kind) {
        case HOST_KEY:
            if (in.scan != 0 && in.scan < 0x80) {
                input_key(&in);
            }
            break;
        case HOST_MOUSE_MOVE:
            input_mouse(&in);
            break;
        case HOST_MOUSE_BUTTON:
            if (in.button < 2) {
                input_mouse(&in);
            }
            break;
        case HOST_FOCUS_GAINED:
            input_bios_set_locks(in.locks);
            break;
        default:
            break;
        }
    }
}

// [DR-1.0.1 #38] D-6: one key from the BIOS buffer into the ring, or taken and dropped with 49
// queued. Its code is AL, or for AL 0 the original's -((int)word >> 8) on a 16-bit int: -AH for AH
// below 80h, 256 - AH from 80h (the arithmetic shift kept the sign), written here without a signed
// shift (CODE_GUIDELINE §Data). Original: SJ kbd_poll (CODE_152A:06EF).
int16_t kbd_poll(void)
{
    input_pump();
    uint16_t word = 0;
    if (!input_bios_pop(&word) || g_input_count >= INPUT_COUNT_MAX) {
        return 0;
    }
    INPUT_EVENT *ev = &g_input_queue[g_input_head];
    ev->shift = (int16_t)(0x0200 | input_bios_flags()); /* AH 02h, as DOSBox-X leaves it */
    ev->x = g_mouse_x;
    ev->y = g_mouse_y;
    ev->type = INPUT_TYPE_KEY;
    int al = word & 0xFF;
    int ah = word >> 8;
    int code = al != 0 ? al : ah >= 0x80 ? 0x100 - ah : -ah;
    ev->scan = input_bios_last_byte();
    ev->code = (int16_t)code;
    input_queue_advance();
    return 0;
}

// --------------------------------------------------------------------------------- the readers

// [DR-1.0.1 #38] D-7. Original: SJ kbd_set_passthrough (CODE_152A:000C).
int16_t kbd_set_passthrough(int16_t mode)
{
    if (mode != -1) {
        g_kbd_passthrough = mode;
    }
    return g_kbd_passthrough;
}

#ifdef SJPORT_REPLAY
// [DR-1.0.1 #201] CP_201 D-9: the replay's flush hook (TA-1.0.1.1 §4.3, amended 2026-11-28).
static void (*input_flush_hook)(uint16_t keys);

void input_set_flush_hook(void (*hook)(uint16_t keys)) { input_flush_hook = hook; }

// [DR-1.0.1 #201] D-9: the keys a flush is about to remove: the BIOS buffer's words and the ring's
// unread records (g_input_count from g_input_tail, mod 50) whose type is not 0, since a record
// input_find_event consumed is no lost key.
static uint16_t input_unread_keys(void)
{
    uint16_t keys = input_bios_count();
    for (int i = 0; i < g_input_count; i++) {
        if (g_input_queue[(g_input_tail + i) % INPUT_RING].type != 0) {
            keys++;
        }
    }
    return keys;
}
#endif

// [DR-1.0.1 #38] D-7: the BIOS buffer emptied, the ring's indices 0; the records stay. Original: SJ
// input_flush (CODE_152A:05CA). [DR-1.0.1 #201] D-9: in a replay build, after the pump and before
// anything is emptied, the keys removed reported to the flush hook when there is one.
void input_flush(void)
{
    input_pump();
#ifdef SJPORT_REPLAY
    if (input_flush_hook != NULL) {
        uint16_t keys = input_unread_keys();
        if (keys > 0) {
            input_flush_hook(keys);
        }
    }
#endif
    input_bios_clear();
    g_input_count = 0;
    g_input_tail = 0;
    g_input_head = 0;
}

// [DR-1.0.1 #38] D-7: INT 9's hook and the shutdown registration have no counterpart (TA-1.0.1.1 §2
// rows I1, I2). Original: SJ input_init (CODE_152A:04B6).
void input_init(void)
{
    g_kbd_passthrough = 0;
    input_flush();
}

// [DR-1.0.1 #38] D-7: all 50 records, read or not; with consume the match's type becomes 0. No
// match writes nothing: the original's write of a 51st record's type is not made (AD-18). Original:
// SJ input_find_event (CODE_152A:0645).
int16_t input_find_event(char consume, uint8_t type, int16_t code)
{
    input_pump();
    for (int i = 0; i < INPUT_RING; i++) {
        INPUT_EVENT *ev = &g_input_queue[i];
        if ((uint16_t)type == (uint16_t)ev->type && ev->code == code) {
            if (consume != 0) {
                ev->type = 0;
            }
            return 1;
        }
    }
    return 0;
}

// [DR-1.0.1 #38] D-7: with nothing queued only x, y and type are written (callers read the type).
// Original: SJ input_get (CODE_152A:0690).
int16_t input_get(INPUT_EVENT *ev)
{
    input_pump();
    if (g_input_count != 0) {
        g_input_count--;
        *ev = g_input_queue[g_input_tail];
        g_input_tail++;
        if (g_input_tail == INPUT_RING) {
            g_input_tail = 0;
        }
        return 1;
    }
    ev->x = g_mouse_x;
    ev->y = g_mouse_y;
    ev->type = 0;
    return 0;
}

// [DR-1.0.1 #38] D-8. Original: SJ mouse_idle_tick (CODE_0AC5:00A2).
void mouse_idle_tick(void)
{
    if (g_mouse_activity != 0) {
        g_mouse_activity++;
    }
}

// ---------------------------------------------------------------------------------- the reset

// [DR-1.0.1 #38] D-10: the program image (the original's globals have no initializer: 0); no pump.
// The BIOS state and the last byte are the machine's and stay.
void input_reset(void)
{
    for (int i = 0; i < INPUT_RING; i++) {
        g_input_queue[i] = (INPUT_EVENT){0};
    }
    g_input_tail = 0;
    g_input_head = 0;
    g_input_count = 0;
    g_kbd_passthrough = 0;
    g_kbd_arrow_x = 0;
    g_kbd_arrow_y = 0;
    g_mouse_present = 0;
    g_mouse_x = 0;
    g_mouse_y = 0;
    g_mouse_hide_count = 0;
    g_mouse_activity = 0;
    g_gui_state = 0;
    input_clock_start_ns = 0;
}
