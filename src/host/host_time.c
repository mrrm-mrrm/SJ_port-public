// [DR-1.0.1 #35] host's time: port time with stall compression, the sleeping wait, the local date
// and time, and virtual time with its observer (TA-1.0.1.1 §4.1 Time, AD-3, AD-12; TA-1.0.1
// §4.4; GD:RL-7; coding plan CP_35 D-2 to D-5). Port-only code: the original's clocks are built
// on this time by engine/tick (T-2.3).
#include "host/host.h"
#include "host/host_test.h"
#include "host_internal.h"

#include <stdint.h>

// A raw delta above this is a stall and counts as HOST_STALL_STEP_NS (exactly 250 ms is kept).
#define HOST_STALL_NS 250000000ULL
#define HOST_STALL_STEP_NS 10000000ULL
// host_sleep_until_ns pumps at least this often, far below a stall.
#define HOST_SLEEP_CHUNK_NS 10000000ULL
#define HOST_NS_PER_S 1000000000ULL

// Real time: the last raw reading and port time at it; a read before any host_init starts the
// clock at 0.
static bool host_time_started;
static uint64_t host_time_last_raw;
static uint64_t host_time_port;

// Virtual time (D-4): one-way for the process.
static bool host_virtual;
static uint64_t host_virtual_ns;
static HostDateTime host_virtual_clock;
static void (*host_virtual_observer)(uint64_t now_ns, void *ctx);
static void *host_virtual_ctx;
static bool host_in_observer;

uint64_t host_time_step_ns(uint64_t raw_delta)
{
    return raw_delta > HOST_STALL_NS ? HOST_STALL_STEP_NS : raw_delta;
}

void host_time_start(void)
{
    host_time_port = 0;
    host_time_last_raw = SDL_GetTicksNS();
    host_time_started = true;
}

bool host_time_is_virtual(void) { return host_virtual; }

uint64_t host_time_ns(void)
{
    if (host_virtual) {
        return host_virtual_ns;
    }
    uint64_t raw = SDL_GetTicksNS();
    if (!host_time_started) {
        host_time_port = 0;
        host_time_last_raw = raw;
        host_time_started = true;
        return 0;
    }
    // SDL_Quit restarts SDL's tick count; a reading behind the last adds nothing.
    uint64_t delta = raw >= host_time_last_raw ? raw - host_time_last_raw : 0;
    host_time_port += host_time_step_ns(delta);
    host_time_last_raw = raw;
    return host_time_port;
}

void host_sleep_until_ns(uint64_t t)
{
    if (host_virtual) {
        host_advance_to_ns(t);
        return;
    }
    // D-3: at least one pump per call and one per 10 ms. A pump blocked in Windows' modal move or
    // size loop is a stall (GD:RL-7); a 10-ms chunk never is. [maintenance #389] SDL_DelayPrecise
    // sleeps in 1-ms steps, then spins out the rest of the wait, up to 1 ms per call (SDL 3.4.18's
    // SDL_timer.c; #39's review). That CPU is the sj-run skill's §CPU (AD-3).
    for (;;) {
        if (host_is_up()) {
            host_pump();
        }
        uint64_t now = host_time_ns();
        if (now >= t) {
            return;
        }
        uint64_t wait = t - now;
        SDL_DelayPrecise(wait < HOST_SLEEP_CHUNK_NS ? wait : HOST_SLEEP_CHUNK_NS);
    }
}

static void host_date_time_from_sdl(const SDL_DateTime *dt, uint8_t hundredths, HostDateTime *out)
{
    out->year = (uint16_t)dt->year;
    out->month = (uint8_t)dt->month;
    out->day = (uint8_t)dt->day;
    out->hour = (uint8_t)dt->hour;
    out->minute = (uint8_t)dt->minute;
    out->second = (uint8_t)dt->second;
    out->hundredths = hundredths;
}

// D-5: the clock as UTC with no daylight shift, plus the whole seconds of virtual time: naive
// calendar arithmetic. False when the clock is no valid date or the sum leaves SDL_Time's range.
static bool host_virtual_local_time(HostDateTime *out)
{
    SDL_DateTime clock;
    SDL_zero(clock);
    clock.year = host_virtual_clock.year;
    clock.month = host_virtual_clock.month;
    clock.day = host_virtual_clock.day;
    clock.hour = host_virtual_clock.hour;
    clock.minute = host_virtual_clock.minute;
    clock.second = host_virtual_clock.second;
    clock.utc_offset = 0;
    SDL_Time start;
    if (!SDL_DateTimeToTime(&clock, &start)) {
        return false;
    }
    uint64_t seconds = host_virtual_ns / HOST_NS_PER_S;
    // start is at most SDL_MAX_TIME; the sum must stay below it too.
    if (seconds > (uint64_t)(SDL_MAX_TIME / (SDL_Time)HOST_NS_PER_S) ||
        start > SDL_MAX_TIME - (SDL_Time)(seconds * HOST_NS_PER_S)) {
        SDL_SetError("virtual time out of SDL_Time's range");
        return false;
    }
    SDL_DateTime dt;
    if (!SDL_TimeToDateTime(start + (SDL_Time)(seconds * HOST_NS_PER_S), &dt, false)) {
        return false;
    }
    host_date_time_from_sdl(&dt, host_virtual_clock.hundredths, out);
    return true;
}

void host_local_time(HostDateTime *out)
{
    if (out == NULL) {
        return;
    }
    if (host_virtual) {
        if (host_virtual_local_time(out)) {
            return;
        }
    } else {
        SDL_Time now;
        SDL_DateTime dt;
        if (SDL_GetCurrentTime(&now) && SDL_TimeToDateTime(now, &dt, true)) {
            host_date_time_from_sdl(&dt, (uint8_t)(dt.nanosecond / 10000000), out);
            return;
        }
    }
    host_log("host_local_time: %s", SDL_GetError());
    HostDateTime zero = {0, 0, 0, 0, 0, 0, 0};
    *out = zero;
}

void host_use_virtual_time(const HostDateTime *clock, void (*observer)(uint64_t now_ns, void *ctx),
                           void *ctx)
{
    if (clock == NULL) {
        host_log("host_use_virtual_time: no clock");
        return;
    }
    // D-4: each call restarts at 0, so test cases are independent; the replay calls it once.
    host_virtual = true;
    host_virtual_ns = 0;
    host_virtual_clock = *clock;
    host_virtual_observer = observer;
    host_virtual_ctx = ctx;
    host_in_observer = false;
    // [DR-1.0.1 #369] An open audio device is paused and stays paused, so fill never runs in
    // virtual time (TA-1.0.1.12 §4.3; coding plan CP_369 D-8).
    host_audio_pause();
}

void host_advance_to_ns(uint64_t t)
{
    if (!host_virtual) {
        host_log("host_advance_to_ns: not in virtual time");
        return;
    }
    if (t > host_virtual_ns) {
        host_virtual_ns = t;
    }
    // A call from inside the observer moves time but does not re-enter it.
    if (host_virtual_observer != NULL && !host_in_observer) {
        host_in_observer = true;
        host_virtual_observer(host_virtual_ns, host_virtual_ctx);
        host_in_observer = false;
    }
}
