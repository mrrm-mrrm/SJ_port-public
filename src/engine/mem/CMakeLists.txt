# [DR-1.0.1 #27] [DR-1.0.1 #53] Module engine/mem: the game's allocator (TA-1.0.1 §3; TA-1.0.1.2
# §4.1). #53 (coding plan CP_53 D-2, D-6): mem_test.h is public for the tests, mem_test.c its own
# object, which sjport does not link, and the private mem_internal.h what the two sources share.
# TA-1.0.1.2 §3's one edge (AD-1): engine/trace, for SJ_LOG.
sjport_add_module(engine/mem HEADERS mem.h mem_test.h SOURCES mem.c mem_test.c DEPS engine/trace)
