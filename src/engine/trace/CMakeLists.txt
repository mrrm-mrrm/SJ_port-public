# [DR-1.0.1 #27] [DR-1.0.1 #45] Module engine/trace: SJ_TRACE_FN and the function trace (TA-1.0.1
# §3, §4.11; TA-1.0.1.1 §4.7). #45 (coding plan CP_45 D-1, D-6, D-9): the trace files in trace.c,
# the private trace_internal.h; trace_test.h is public for the tests, and trace_test.c its own
# object, which sjport does not link. host_save_file and host_log from host.
sjport_add_module(engine/trace
    HEADERS trace.h trace_test.h
    SOURCES trace.c trace_test.c
    DEPS host)
