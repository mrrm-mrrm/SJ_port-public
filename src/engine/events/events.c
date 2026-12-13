// [DR-1.0.1 #27] [DR-1.0.1 #75] Module engine/events: the subscriber table and the emission
// (TA-1.0.1 §4.9; TA-1.0.1.3 §4.5, AD-10; coding plan CP_75 D-2, D-3). Port-only: no original
// function. #27's anchor also checks AD-1's standard in this target (TA-1.0.1 §3, AD-1).
#include "engine/events/events.h"

// [DR-1.0.1 #75]
#include "engine/proc/proc.h"

#include <stddef.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #75]
enum { EVENTS_MAX_SUBSCRIBERS = 8 };

// [DR-1.0.1 #75]
typedef struct EventsSubscriber {
    DomainEventHandler fn;
    void *ctx;
} EventsSubscriber;

// [DR-1.0.1 #75] Process lifetime: no reset clears it (AD-10).
static EventsSubscriber events_subscribers[EVENTS_MAX_SUBSCRIBERS];
static int events_subscriber_count;

// [DR-1.0.1 #75] The order of the tests decides the boundary (CP_75 D-2): the scan comes before
// the capacity test, so a pair already held is no ninth even when the table is full.
void events_subscribe(DomainEventHandler fn, void *ctx)
{
    if (fn == NULL) {
        return;
    }
    for (int i = 0; i < events_subscriber_count; i++) {
        if (events_subscribers[i].fn == fn && events_subscribers[i].ctx == ctx) {
            return;
        }
    }
    if (events_subscriber_count == EVENTS_MAX_SUBSCRIBERS) {
        proc_fatal(FATAL_PORT, 0, "events_subscribe");
    }
    events_subscribers[events_subscriber_count].fn = fn;
    events_subscribers[events_subscriber_count].ctx = ctx;
    events_subscriber_count++;
}

// [DR-1.0.1 #75]
void events_emit(const DomainEvent *ev)
{
    if (ev == NULL) {
        return;
    }
    for (int i = 0; i < events_subscriber_count; i++) {
        events_subscribers[i].fn(ev, events_subscribers[i].ctx);
    }
}
