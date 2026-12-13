# [DR-1.0.1 #27] Module engine/tick: the clocks and the tick service (TA-1.0.1 §3, §4.4).
# [DR-1.0.1 #39] [DR-1.0.1 #45] TA-1.0.1.1 §3's edges (AD-1; coding plans CP_39 D-8, CP_45 D-9):
# kbd_poll, input_find_event and mouse_idle_tick from engine/input, proc_exit and proc_fatal from
# engine/proc, SJ_TRACE_FN's trace_fn from engine/trace, port time and its sleep from host.
sjport_add_module(engine/tick HEADERS tick.h SOURCES tick.c
    DEPS engine/input engine/proc engine/trace host)
