# [DR-1.0.1 #27] Module engine/proc: module entries, the module switch, shutdown handlers and fatal
# exits (TA-1.0.1 §3, §4.2, §4.10).
# [DR-1.0.1 #42] proc_test.h is public for the tests and the probe, proc_test.c its own object,
# which sjport does not link, and the private proc_internal.h what the two sources share (coding
# plan CP_42 D-3; TA-1.0.1.1 §4.2 Test support).
sjport_add_module(engine/proc HEADERS proc.h proc_test.h SOURCES proc.c proc_test.c DEPS host)
