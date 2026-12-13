# [DR-1.0.1 #27] [DR-1.0.1 #54] Module engine/content: the content registry, the only reader of the
# installation (TA-1.0.1 §3, §4.6; TA-1.0.1.2 §4.2). #54 (coding plan CP_54 D-1, D-12): the index,
# reads and listing in content.c, FL-1's check in content_check.c, the LIB entries in
# content_lib.c, the table alone in content_manifest.c, and the private content_internal.h they
# share. TA-1.0.1.2 §3's edges (AD-1): engine/trace for SJ_LOG, host for file access.
sjport_add_module(engine/content
    HEADERS content.h
    SOURCES content.c content_check.c content_lib.c content_manifest.c
    DEPS engine/trace host)
