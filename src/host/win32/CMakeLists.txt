# [DR-1.0.1 #27] Module host/win32: the registry lookup, the only Windows-only code (TA-1.0.1 §3,
# AD-11, AD-25).
sjport_add_module(host/win32 HEADERS win32.h SOURCES win32.c)
# [DR-1.0.1 #60] RegGetValueW is advapi32's (TA-1.0.1.2 §4.3; coding plan CP_60 D-2); a static
# library passes it on to what links it.
target_link_libraries(sj_host_win32 PRIVATE advapi32)
