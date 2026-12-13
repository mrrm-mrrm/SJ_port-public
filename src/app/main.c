// [DR-1.0.1 #27] [DR-1.0.1 #34] The sjport entry point (TA-1.0.1.1 §4.1 Process, AD-10): runs
// app_main through host_run_main, which hands it UTF-8 arguments. A console program in Debug, a
// Windows-subsystem program with the C main kept as its entry in Release (src/app/CMakeLists.txt).
#include "app/app.h"
#include "host/host.h"

int main(int argc, char **argv) { return host_run_main(argc, argv, app_main); }
