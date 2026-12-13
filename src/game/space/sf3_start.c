// [DR-1.0.1 #148] game/space: the start modes (TA-1.0.1.6 §4.4, AD-1, AD-2, AD-7, AD-8 (a), (f);
// GD-1.0.1 PD-9, PD-66, FL-2, RL-4; IP-1.0.1.6 §1; coding plan CP_148 D-1 to D-4, D-6):
// apply_start_mode, with the two strings only it reads (TA-1.0.1.6 §4.2). SJ_decomp
// src/sf3/CODE_0BC5.c; docs/exe-flow.md "SF3: sf3.exe haha 6384548 <start mode>",
// docs/formats/GSF.md "DEFAULT.NAM".
// [DR-1.0.1 #339] The branch for start modes 2 and 4-9 (TA-1.0.1.11 §4.3, AD-4, AD-5, AD-7;
// GD-1.0.1 PD-1, PD-7, RL-4; IP-1.0.1.11 T-1.1; coding plan CP_339 D-6, C-2), read against SF3's
// disassembly (linear 1E91F-1E9F9).
#include "game/space/space.h"
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "persist/persist.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The strings, each under its original name with its DGROUP offset (CP_148 D-6). [DR-1.0.1 #221]
// str_caplog_mode_r (0818) is space_internal.h's, with sf3_caplog.c its second reader (CP_221 D-6).
SPACE_STRING(str_default_nam, 12, "default.nam"); /* 0AAE */

// The original's constants: the text window's last line after the clear, the start modes of the
// last save (from SJ) and of OTC's hand-off (2, then 4 to 9). [DR-1.0.1 #339] The branch's
// (CP_339 C-2): enemy_tactic 6 (out of the fight) and 4 (flee), flags bit 1 (no parley), the
// combat song 2 and the travel song 1.
enum {
    START_TEXTWIN_LAST = 6,
    START_MODE_HANDOFF = 2,
    START_MODE_LAST_SAVE = 3,
    START_MODE_HANDOFF_FIRST = 4,
    START_MODE_HANDOFF_LAST = 9,
    TACTIC_OUT = 6,
    TACTIC_FLEE = 4,
    FLAG_NO_PARLEY = 0x02,
    SONG_COMBAT = 2,
    SONG_TRAVEL = 1
};

// TA-1.0.1.6 §4.4 (CP_148 C-1 to C-5, D-1 to D-4): the panel's part and the redraw are the
// original's, the second gui_event_pending write included. GD:RL-4 (AD-8 (a)): without a panel,
// where the original read through NULL, FATAL_PORT before the read; sjport always has one.
// [DR-1.0.1 #339] Modes 2 and 4-9, C11's branch (TA-1.0.1.11 §4.3; CP_339 C-2): "temp.gsf" into
// g_sprintf_buf and load_game, whose failure is FATAL_PORT (AD-4; GD-1.0.1 RL-4); temp.gsf and
// temp.sfi unlinked, results ignored (AD-5: the entry TEMP_SAVE.SAV goes whole, temp.sfi names
// nothing); board_result_apply. Mode 4: enemy_tactic 6, the enemy's speed 0, the combat song
// stopped for the travel song, loot_enemy_ship. Above 4 (signed): enemy_tactic 4, flags bit 1.
// GD-1.0.1 PD-1 (AD-7): 6-9, which the original sent to load_game_dialog, take mode 5's writes;
// OVL08's switch and combat_disengage, which the original never reached, are not ported. Mode 3
// (GD:PD-9, PD-66, FL-2): DEFAULT.NAM's 60 bytes into a record zeroed first (AD-8 (f)), the name by
// persist_nam_path in g_sprintf_buf in place of the original's strcat of ".gsf", no drive letter
// tested and no floppy prompt; no name, or a load that gives 7 (C5's only other result), opens the
// requester. Original: SF3 apply_start_mode (CODE_0BC5:2C1B)
void apply_start_mode(void)
{
    SJ_TRACE_FN();
    g_world.dgroup.gui_event_pending = 1;
    mouse_hide();
    textwin_print(NULL, START_TEXTWIN_LAST);
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "apply_start_mode");
    }
    if (g_panel_last_button->next == g_sf3.combat_buttons) {
        button_panel_redraw();
        g_panel_last_button->next = g_sf3.nspace_buttons;
        gui_dispatch(g_screen_buttons, NULL, NULL, -1);
        gui_redraw_buttons(g_sf3.nspace_buttons);
    }
    mouse_show();
    int16_t mode = g_sf3.start_mode;
    if (mode == START_MODE_HANDOFF ||
        (mode >= START_MODE_HANDOFF_FIRST && mode <= START_MODE_HANDOFF_LAST)) {
        // [DR-1.0.1 #339] TA-1.0.1.11 §4.3 (CP_339 D-6). The copy is bounded (9 bytes into 256);
        // the analyzer asks for Annex K's memcpy_s, which is not portable C (TA-1.0.1 AD-24).
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
        memcpy(g_sprintf_buf, str_temp_gsf, sizeof str_temp_gsf);
        if (load_game(g_sprintf_buf) != 0) {
            proc_fatal(FATAL_PORT, 0, "apply_start_mode");
        }
        (void)files_unlink(str_temp_gsf);
        (void)files_unlink(str_temp_sfi);
        board_result_apply();
        if (mode == START_MODE_HANDOFF_FIRST) {
            g_world.game.enemy_tactic = TACTIC_OUT;
            g_world.dgroup.enemy_obj.speed = 0;
            if (g_world.dgroup.travel_song == SONG_COMBAT) {
                mel_music_stop();
                g_world.dgroup.travel_song = SONG_TRAVEL;
            }
            loot_enemy_ship();
        } else if (mode > START_MODE_HANDOFF_FIRST) {
            g_world.game.enemy_tactic = TACTIC_FLEE;
            g_world.game.flags = (uint8_t)(g_world.game.flags | FLAG_NO_PARLEY);
        }
    } else if (mode == START_MODE_LAST_SAVE) {
        FILEOBJ *f = file_open(str_default_nam, str_caplog_mode_r);
        if (f != NULL) {
            uint8_t record[PERSIST_NAM_SIZE] = {0};
            (void)file_read(f, record, PERSIST_NAM_SIZE);
            bool named = persist_nam_path(record, g_sprintf_buf);
            file_close(f);
            if (!named || load_game(g_sprintf_buf) != 0) {
                load_game_dialog();
            }
        }
    } else {
        load_game_dialog();
    }
    mouse_hide();
    g_world.dgroup.gui_event_pending = 0;
    gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    view_frame_draw();
    mouse_show();
    g_world.dgroup.gui_event_pending = 0;
    input_flush();
    helm_idle(&g_world, &g_sf3);
    g_world.dgroup.dust_shift = 0;
    g_world.dgroup.turn_input = 0;
    g_world.dgroup.speed_input = 0;
    input_flush();
}
