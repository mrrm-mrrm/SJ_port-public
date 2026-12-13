# [DR-1.0.1 #27] [DR-1.0.1 #56] [DR-1.0.1 #57] Module engine/files: the game file namespace (TA-1.0.1
# §3, §4.3). #56 (coding plan CP_56 D-1, D-13): TA-1.0.1.2 §4.4.1 in files.c.
# #57 (coding plan CP_57 D-1, S6): §4.4.2-§4.4.5 in files_layer.c (the objects, the file layer,
# files_reset), files_handoff.c (the hand-off store) and files_dos.c (the DOS calls), with the
# private files_internal.h they share. TA-1.0.1.2 §3's five edges (AD-1): engine/content for rule
# 5 and the installation's reads, engine/mem for file_load's block, engine/proc for proc_fatal and
# error_exit, engine/trace for SJ_LOG, host for file access.
# [DR-1.0.1 #186] (coding plan CP_186 S5): TA-1.0.1.7 §4.2's directory calls (row F2) in
# files_find.c, over files_resolve and host_list_folder; no new edge (TA-1.0.1.7 AD-1).
sjport_add_module(engine/files
    HEADERS files.h
    SOURCES files.c files_layer.c files_handoff.c files_dos.c files_find.c
    DEPS engine/content engine/mem engine/proc engine/trace host)
