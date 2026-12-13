// [DR-1.0.1 #27] [DR-1.0.1 #75] Public header of module engine/events: domain events (TA-1.0.1 §3,
// §4.9): U§4.9's declarations as written, with the semantics TA-1.0.1.3 §4.5 and AD-10 give them.
// An event says that the game printed a line, showed a message box or wrote to the captain's log;
// it is emitted after the original's own effect. Port-only (VIS-1.0.1 §9 seam 7): no original
// function, so nothing here is traced, and no per-module reset (coding plan CP_75).
#ifndef SJ_ENGINE_EVENTS_EVENTS_H
#define SJ_ENGINE_EVENTS_EVENTS_H

// [DR-1.0.1 #75]
typedef enum {
    EV_TEXT_LINE,
    EV_MESSAGE_BOX,
    EV_LOG_BEGIN,
    EV_LOG_APPEND,
    EV_LOG_END
} DomainEventKind;

// [DR-1.0.1 #75] text may be NULL and is valid only during the events_emit call: a handler that
// needs it later copies it.
typedef struct DomainEvent {
    DomainEventKind kind;
    const char *text;
} DomainEvent;

// [DR-1.0.1 #75] A handler only observes (U§4.9): it draws nothing, draws no random number,
// changes no game state and calls no game function. ctx is the value it was subscribed with.
typedef void (*DomainEventHandler)(const DomainEvent *ev, void *ctx);

// [DR-1.0.1 #75] Adds the pair (fn, ctx) for the rest of the process: no reset clears it and
// nothing removes it (AD-10). A pair already held is ignored, even when the table is full, and
// so is a NULL fn; ctx NULL is an ordinary value. A ninth pair is
// proc_fatal(FATAL_PORT, 0, "events_subscribe").
void events_subscribe(DomainEventHandler fn, void *ctx);

// [DR-1.0.1 #75] Calls each subscriber once, at once, in subscription order, with that
// subscriber's ctx. Keeps no pointer to ev or ev->text and writes through neither. A NULL ev does
// nothing.
void events_emit(const DomainEvent *ev);

#endif
