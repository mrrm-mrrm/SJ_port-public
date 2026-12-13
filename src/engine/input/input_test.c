// [DR-1.0.1 #38] engine/input's test support (engine/input/input_test.h; coding plan CP_38 D-11):
// its own object file, which sjport never references, so it links none of it. Port-only code.
#include "engine/input/input_test.h"
#include "input_internal.h"

void input_test_observe(InputTestObserver observer, void *ctx)
{
    input_observer = observer;
    input_observer_ctx = observer != NULL ? ctx : NULL;
}

void input_test_bios_init(uint8_t flags) { input_bios_init(flags); }

uint8_t input_test_bios_flags(void)
{
    input_bios_ensure();
    return input_bios_flags();
}
