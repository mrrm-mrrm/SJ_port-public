// [DR-1.0.1 #96] [DR-1.0.1 #104] Private header of module game/shared (coding plan CP_96 D-1): what
// its source files share and no other module sees, as engine/files' and engine/mem's *_internal.h.
// Not listed in the module's HEADERS. #104 adds scroller.c's part (coding plan CP_104 D-1).
#ifndef SJ_GAME_SHARED_SHARED_INTERNAL_H
#define SJ_GAME_SHARED_SHARED_INTERNAL_H

// [DR-1.0.1 #104]
#include "game/shared/shared_test.h"

// records.c's part of shared_reset: g_save_buffer_depth back to 0 (TA-1.0.1.4 §4.3 State).
void shared_records_reset(void);

// [DR-1.0.1 #104] scroller.c's part of shared_reset: its six globals back to zero (TA-1.0.1.4 §4.3
// State); and the reads and writes of them that shared_test.c forwards (§4.9).
void shared_scroller_reset(void);
void shared_scroller_peek(SharedTestScroller *out);
void shared_scroller_poke(const SharedTestScroller *in);

#endif
