// [DR-1.0.1 #129] Private to persist (not in its HEADERS): what persist_write.c and persist_test.c
// share, the writer's test support (TA-1.0.1.5 §4.6; coding plan CP_129 D-6; the pattern of
// engine/mem/mem_internal.h). sjport never sets them: they are the tests', no program state, so no
// reset and no image (as mem_fail_countdown).
// [DR-1.0.1 #183] Also C5's checks of a save's three parts on spans, which persist_file.c's build,
// reader and [DR-1.0.1 #184] persist_save_read use (TA-1.0.1.7 AD-5; coding plan CP_183 D-3).
#ifndef SJ_PERSIST_PERSIST_INTERNAL_H
#define SJ_PERSIST_PERSIST_INTERNAL_H

#include <stdbool.h>
#include <stdint.h>

#include "game/world/world.h"
#include "persist/persist.h"

// persist_test_fail_at's setting for the next persist_write_all, which takes and clears it at its
// start: the first failing call (0: none) and the count (D-4).
extern int16_t persist_fail_at;
extern int16_t persist_fail_count;

// The calls of the last persist_write_all that failed without the setting.
extern int16_t persist_refused;

// [DR-1.0.1 #183] TA-1.0.1.5 §4.3's checks (AD-6) on the three spans: true when in->gsf_size is at
// least WORLD_GSF_SIZE and in->pty_size at least PARTY_SIZE, the .PTY's first PARTY_SIZE bytes then
// decoded into *party (world_party_read), and the .SFI's parts lie inside its span with
// party->sailor_count, *parts filled as persist_save_read keeps them. The sizes are tested before
// any byte is read, and no byte of the .GSF span is read; on false *party and *parts may be
// written.
bool persist_sections_check(const PersistSections *in, PARTY *party, PersistSfiParts *parts);

#endif
