// [DR-1.0.1 #27] [DR-1.0.1 #37] [DR-1.0.1 #300] Module game/deck (TA-1.0.1 §3). #37 adds the stub
// entry that C10 replaces (TA-1.0.1.1 §4.8). #300 holds OTC's scene state g_otc and deck_reset
// (TA-1.0.1.10 §4.2); otc_main's stub moves to deck_stubs.c (coding plan CP_300 D-5).
#include "game/deck/deck.h"

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #300] TA-1.0.1.10 §4.2, AD-3 (CP_300 D-5).
OtcState g_otc;

// [DR-1.0.1 #300] GLOBALS.tsv: 00C9 init 4; the rest no initializer.
void deck_reset(void)
{
    static const OtcState image = {.msg_lines = 4};
    g_otc = image;
}
