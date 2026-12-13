# [DR-1.0.1 #27] [DR-1.0.1 #75] Module engine/events: domain events (TA-1.0.1 §3, §4.9), its one
# edge TA-1.0.1.3 §3's: engine/proc, for the ninth subscriber's fatal (AD-1).
sjport_add_module(engine/events HEADERS events.h SOURCES events.c DEPS engine/proc)
