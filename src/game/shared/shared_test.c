// [DR-1.0.1 #104] game/shared's test support (game/shared/shared_test.h; coding plan CP_104 D-1):
// its own object file, which sjport never references, so it links none of it. Port-only code.
#include "game/shared/shared_test.h"
#include "shared_internal.h"

void shared_test_scroller(SharedTestScroller *out) { shared_scroller_peek(out); }

void shared_test_scroller_set(const SharedTestScroller *in) { shared_scroller_poke(in); }
