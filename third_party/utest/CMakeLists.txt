# [DR-1.0.1 #27] utest.h (Unlicense: LICENSE beside it), vendored verbatim from
# https://github.com/sheredom/utest.h at commit 706f3574fec4915e78d9234870cfcdf22f7af5d9
# (2026-10-06). TA-1.0.1 AD-5; third-party code keeps its own flags and reaches port code as a
# system include (AD-2).
add_library(utest INTERFACE)
target_include_directories(utest SYSTEM INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}")
