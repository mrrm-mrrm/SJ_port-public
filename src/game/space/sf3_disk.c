// [DR-1.0.1 #131] game/space: save_game and load_game (TA-1.0.1.5 §4.5, AD-2, AD-6, AD-8, AD-9;
// GD-1.0.1 PD-25; coding plan CP_131 D-3 to D-6), SJ_decomp src/sf3/OVL01.c's two functions in the
// original's order: the status boxes, the extension cut and the names in the caller's buffer, the
// combat copies, the World's and the party's bytes through game/world's codecs, the .SFI and the
// all-or-nothing commit through persist, and SF3's scene state. No state beyond OVL01's strings.
// [DR-1.0.1 #184] Both on the save's one file (TA-1.0.1.7 §4.4; coding plan CP_184 D-8): the save
// packs its three files before the commit, the load reads the one file.
// [DR-1.0.1 #191] The SAVE GAME and LOAD GAME dialogs (TA-1.0.1.7 §4.6, AD-8, AD-9 (a); GD-1.0.1
// PD-25, AC-28; coding plan CP_191 D-1 to D-4, D-7), SJ_decomp src/sf3/OVL01.c's save_game_dialog
// and load_game_dialog with the strings they read: the requester, the open log entry's move, the
// party, save_game or load_game, GD-1.0.1 PD-25's outcomes, the combat branch and the enemy images.
// [DR-1.0.1 #192] The panel's DISK menu (TA-1.0.1.7 §4.6, AD-8, AD-9 (a); GD-1.0.1 PD-25; coding
// plan CP_192 D-1 to D-4, D-7), SJ_decomp src/sf3/OVL01.c's disk_menu with the two strings only it
// reads, after the curated decompile (REA misreads its switch).
// [DR-1.0.1 #226] load_game's enemy and combat branches in place of C5's two marks (TA-1.0.1.8
// §4.8, AD-17; TA-1.0.1.5 AD-2; coding plan CP_226 D-1 to D-5), read against SF3's disassembly
// (OVL01, linear 4D740-4D912): the enemy rebuilt with its kept weapons bytes, the panel, and the
// enemy's images through the dialog's helpers with the original's codes 150h and 158h.
// [DR-1.0.1 #233] save_game_dialog's log move is sf3_caplog.c's caplog_entry_move, which
// board_enemy_ship shares (TA-1.0.1.8 §4.8; GD-1.0.1 PD-4; coding plan CP_233 D-3).
// [DR-1.0.1 #339] load_game's snapshot case and the enemy images' two helpers shared through
// space_internal.h (TA-1.0.1.11 §4.3, §4.5, AD-6; coding plan CP_339 D-1 to D-3).
#include "game/space/space.h"
// [DR-1.0.1 #231] str_save_failed (CP_231 D-8). [DR-1.0.1 #233] caplog_entry_move (CP_233 D-3).
#include "space_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
#include "persist/persist.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// The names are formed in the caller's buffer, which has the original's room (TA-1.0.1.5 AD-8),
// and every other copy is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL01's strings.
static const char str_temp[] = "temp";
static const char str_default_nam[] = "default.nam";
static const char str_saving_game[] = "SAVING GAME...";
static const char str_preparing_for_combat[] = "PREPARING FOR COMBAT...";
static const char str_ext_gsf[] = ".gsf";
static const char str_ext_pty[] = ".pty";
static const char str_ext_sfi[] = ".sfi";
static const char str_loading_game[] = "LOADING GAME...";

// [DR-1.0.1 #191] The dialogs' strings (CP_191 D-1): OVL01's (DGROUP:124E-12A1), then the port's
// save-failure text (GD-1.0.1 §7, PD-25).
// [DR-1.0.1 #233] The log move's four ("r", "w", "caplog.log", "caplog.tmp") left with it for
// sf3_caplog.c's caplog_entry_move (CP_233 D-3).
static const char str_save_default_pty[] = "default.pty";
static const char str_save_pattern_gsf[] = "*.gsf";
static const char str_save_game_title[] = "SAVE GAME";
static const char str_load_game_title[] = "LOAD GAME";
static const char str_load_citadel[] = "citadel";
static const char str_load_ship_image_fmt[] = "shp%ds%d";
// [DR-1.0.1 #231] str_save_failed is space_internal.h's, with combat_ai_update's finale its second
// reader (CP_231 D-8).

// The status boxes' colour and offsets (gui_status_box(text, 20h, -46h, 0)).
enum { BOX_COLOR = 0x20, BOX_DX = -0x46 };

// [DR-1.0.1 #191] The dialogs' constants (CP_191 D-1): the requester's flags (2 asks before an
// overwrite, 1 needs the file) and place, the enemy's nine images, the citadel's picture, the
// combat state, the error codes. [DR-1.0.1 #233] The log's chunk and the seek's whence left with
// the move (CP_233 D-3).
enum {
    REQ_FLAGS_SAVE = 2,
    REQ_FLAGS_LOAD = 1,
    REQ_X = 75,
    REQ_Y = 16,
    ENEMY_IMAGES = 9,
    PICTURE_CITADEL = 'b',
    COMBAT_ACTIVE = 1,
    ERROR_CAPLOG = 0x22C,
    ERROR_CITADEL = 0x277,
    ERROR_SHP = 0x27F,
    // [DR-1.0.1 #226] load_game's combat branch (CP_226 D-4): its error codes and the room of its
    // local for the images' names.
    ERROR_LOAD_CITADEL = 0x150,
    ERROR_LOAD_SHP = 0x158,
    IMAGE_NAME_SIZE = 16
};
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == ENEMY_IMAGES,
               "6A8E");

// [DR-1.0.1 #192] The DISK menu's strings (CP_192 D-1): OVL01's (DGROUP:12AB, 12B0); DEFAULT.PTY's
// name is str_save_default_pty, the original's same string.
static const char str_disk_btn[] = "disk";
static const char str_quit_without_saving[] = "QUIT WITHOUT SAVING?";

// [DR-1.0.1 #192] The DISK menu's constants (CP_192 D-1): DISK.BTN's group and its five buttons'
// offsets from its first id, ESC and the right release, LOAD's start mode, the quit's value, the
// value the quits clear, the error code.
enum {
    DISK_GROUP = 100,
    DISK_LOAD = 0,
    DISK_SAVE = 1,
    DISK_QUIT = 2,
    DISK_SAVE_QUIT = 3,
    DISK_EXIT = 4,
    KEY_ESC = 0x1B,
    EV_RIGHT_RELEASE = 4,
    START_MODE_LOAD = 1,
    QUIT_TO_DOS = 7,
    CLEARED_ORDER = 3,
    ERROR_DISK_BTN = 0x296
};

// The original's extension cut (TA-1.0.1.5 AD-8): a '.' at index strlen - 4, when that index is
// above 0, ends the name there. The name's length after the cut.
static size_t disk_cut_len(const char *name)
{
    size_t len = strlen(name);
    return len > 4 && name[len - 4] == '.' ? len - 4 : len;
}

// The cut in the caller's buffer (a NUL over the NUL when there is none).
static void disk_cut(char *name) { name[disk_cut_len(name)] = '\0'; }

// The original's strcat of an extension, in the caller's buffer.
static void disk_append(char *name, const char *ext)
{
    memcpy(name + strlen(name), ext, strlen(ext) + 1);
}

// load_game's names (TA-1.0.1.5 AD-8): name with the cut and ext appended, in a buffer of its own;
// false when that does not fit PERSIST_NAME_SIZE (a name fits with at most 95 characters).
static bool disk_name(char out[PERSIST_NAME_SIZE], const char *name, const char *ext)
{
    size_t cut = disk_cut_len(name);
    size_t ext_len = strlen(ext);
    if (cut + ext_len >= PERSIST_NAME_SIZE) {
        return false;
    }
    memcpy(out, name, cut);
    memcpy(out + cut, ext, ext_len + 1);
    return true;
}

// [DR-1.0.1 #131] TA-1.0.1.5 §4.5 (CP_131 D-3): each file joins the list under the name the buffer
// holds at its step, every buffer reaching persist_add whatever the earlier adds gave, so none
// leaks and a failed add makes the save fail at step 5 with nothing written. Original: SF3
// save_game (OVL01:0000)
int16_t save_game(char *name)
{
    SJ_TRACE_FN();
    PersistSave save;
    memset(&save, 0, sizeof save);
    bool ok = true;

    // 1. The cut; "temp" (C11's snapshot) has no DEFAULT.NAM (GD-1.0.1 PD-13).
    disk_cut(name);
    bool temp = strcmp(name, str_temp) == 0;
    if (temp) {
        gui_status_box(str_preparing_for_combat, BOX_COLOR, BOX_DX, 0);
    } else {
        uint8_t *nam = malloc(PERSIST_NAM_SIZE);
        if (nam != NULL) {
            persist_nam_encode(name, nam);
        }
        ok = persist_add(&save, str_default_nam, nam, PERSIST_NAM_SIZE) && ok;
        gui_status_box(str_saving_game, BOX_COLOR, BOX_DX, 0);
    }

    // 2. The .GSF, with the combat copies (the original's second enemy_hull copy is the same
    // store).
    disk_append(name, str_ext_gsf);
    if (g_world.dgroup.combat_state != 0) {
        g_world.game.enemy_hull = g_world.game.enemy.hull;
        g_world.game.enemy_speed = g_world.game.enemy.speed;
        g_world.game.enemy_maneuver = g_world.game.enemy.maneuver;
    }
    uint8_t *gsf = malloc(WORLD_GSF_SIZE);
    if (gsf != NULL) {
        world_gsf_write(&g_world, gsf);
    }
    ok = persist_add(&save, name, gsf, WORLD_GSF_SIZE) && ok;

    // 3. The .PTY.
    disk_cut(name);
    disk_append(name, str_ext_pty);
    uint8_t *pty = malloc(PARTY_SIZE);
    if (pty != NULL) {
        world_party_write(&g_party, pty);
    }
    ok = persist_add(&save, name, pty, PARTY_SIZE) && ok;

    // 4. The .SFI under a copy of its name, since the build forms the .ROL names in g_sprintf_buf;
    // a name too long for the copy skips the build, as the original skipped the .SFI's part when
    // that file could not be created (CP_131 R-5).
    disk_cut(name);
    disk_append(name, str_ext_sfi);
    size_t sfi_len = strlen(name);
    if (sfi_len < PERSIST_NAME_SIZE) {
        char sfi[PERSIST_NAME_SIZE];
        memcpy(sfi, name, sfi_len + 1);
        uint32_t size = 0;
        uint8_t *bytes = persist_sfi_build(temp, g_party.sailor_count, &size);
        ok = persist_add(&save, sfi, bytes, size) && ok;
    } else {
        ok = false;
    }

    // 5. The commit, all or nothing. [DR-1.0.1 #184] The three files packed into the one file first
    // (TA-1.0.1.7 §4.4; CP_184 D-8): a failed pack writes nothing, as a failed add.
    bool saved = ok && persist_save_pack(&save, &g_world) && persist_write_all(&save);
    persist_save_free(&save);
    gui_status_box(NULL, BOX_COLOR, 0, 0);
    return saved ? 0 : 7;
}

// [DR-1.0.1 #226] [DR-1.0.1 #339] The enemy's images (sf3_disk.c's dialog helpers, below), which
// load_game's combat branch shares with load_game_dialog, are space_internal.h's (TA-1.0.1.11
// §4.5; CP_339 D-3).

// [DR-1.0.1 #131] TA-1.0.1.5 §4.5 (CP_131 D-4): the save ([DR-1.0.1 #184] its one file) read whole
// and checked before anything changes (AD-6), then the World, [DR-1.0.1 #226] the enemy's and the
// combat's branches (TA-1.0.1.8 §4.8), the party and its far pointers (AD-9), the state files and
// the music. The PersistLoad is automatic, so the function holds no state (CP_131 R-3).
// [DR-1.0.1 #339] The snapshot (TA-1.0.1.11 §4.3, AD-6; GD-1.0.1 PD-7; CP_339 D-2, C-4): a name
// whose cut is "temp", save_game's own test, passes it to the split; a player's TEMP arrives with
// its path and is an ordinary save. Original: SF3 load_game (OVL01:07B1)
int16_t load_game(char *name)
{
    SJ_TRACE_FN();
    // 1. The box; the .PTY's and the .SFI's names in buffers of their own, the .GSF's as given.
    gui_status_box(str_loading_game, BOX_COLOR, BOX_DX, 0);
    char pty[PERSIST_NAME_SIZE];
    char sfi[PERSIST_NAME_SIZE];
    bool fits = disk_name(pty, name, str_ext_pty) && disk_name(sfi, name, str_ext_sfi);
    // [DR-1.0.1 #339] save_game's "temp" test on a cut copy; name stays as given (CP_339 D-2).
    char base[PERSIST_NAME_SIZE];
    bool snapshot = disk_name(base, name, "") && strcmp(base, str_temp) == 0;

    // 2. The read; a failure changes nothing. [DR-1.0.1 #184] The one file under the .GSF's name;
    // the .PTY's and the .SFI's names only for their fit (TA-1.0.1.7 §4.4; CP_184 D-8).
    PersistLoad load;
    if (!fits || !persist_save_read(name, &g_world, &load)) {
        gui_status_box(NULL, BOX_COLOR, 0, 0);
        return 7;
    }

    // 3. The World's five parts.
    g_world = load.world;
    g_sf3.quit_to_dos = 0;

    // 4. [DR-1.0.1 #226] The enemy's branch (CP_226 F-1, D-1, D-3): the saved picture 'b' rebuilds
    // the citadel, any other the ship of enemy_ship_type; weapons_items the enemy's items (C4:AD-3)
    // and weapons the save's bytes (where the original wrote the running program's address); then
    // speed, maneuver, hull and maneuver_base from the game block's copies, in the original's
    // order.
    if (g_world.dgroup.enemy_present != 0) {
        SHIP *enemy = &g_world.game.enemy;
        uint32_t weapons = enemy->weapons;
        if (enemy->picture == PICTURE_CITADEL) {
            citadel_ship_load(enemy, g_world.game.enemy_weapons);
        } else {
            ship_load(enemy, g_world.game.enemy_weapons, (int16_t)g_world.dgroup.enemy_ship_type);
        }
        enemy->weapons_items = g_world.game.enemy_weapons;
        enemy->weapons = weapons;
        enemy->speed = g_world.game.enemy_speed;
        enemy->maneuver = g_world.game.enemy_maneuver;
        enemy->hull = g_world.game.enemy_hull;
        enemy->maneuver_base = g_world.game.enemy_maneuver;
    }
    // [DR-1.0.1 #226] The combat's branch (CP_226 F-2 to F-5, D-2): the panel redrawn, the combat
    // buttons chained after it, the dispatcher reset, the buttons drawn, combat_panel_setup; not
    // docking, the enemy's images freed (and cleared: F-4) and loaded for the rebuilt picture,
    // their names formed in a local (no caller's buffer: C5:AD-8). GD-1.0.1 RL-4: no panel, where
    // the original wrote through NULL, is FATAL_PORT right before that write (TA-1.0.1.8 AD-17
    // (a)).
    if (g_world.dgroup.combat_state == COMBAT_ACTIVE) {
        button_panel_redraw();
        if (g_panel_last_button == NULL) {
            proc_fatal(FATAL_PORT, 0, "load_game");
        }
        g_panel_last_button->next = g_sf3.combat_buttons;
        (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
        gui_redraw_buttons(g_sf3.combat_buttons);
        combat_panel_setup();
        if (g_world.dgroup.docking == 0) {
            dialog_free_enemy_images();
            char image[IMAGE_NAME_SIZE];
            dialog_reload_enemy_images(image, sizeof image, ERROR_LOAD_CITADEL, ERROR_LOAD_SHP);
        }
    }

    // 5. The party; ship.weapons and ship.party keep the bytes read (AD-9).
    g_party = load.party;
    g_world.game.ship.weapons_items = g_world.game.weapons;

    // 6. The current game's state files (GD-1.0.1 RL-18); [DR-1.0.1 #339] the snapshot's without
    // DEFAULT.CRW, DEFAULT.PIM and CREW.PIM (TA-1.0.1.11 AD-6).
    persist_sfi_split(&load, snapshot);
    persist_load_free(&load);

    // 7. The combat song stopped; the box removed.
    if (g_world.dgroup.travel_song == 2) {
        mel_music_stop();
    }
    gui_status_box(NULL, BOX_COLOR, 0, 0);
    return 0;
}

// [DR-1.0.1 #233] The open log entry's move (CP_191 D-2) is sf3_caplog.c's caplog_entry_move, which
// board_enemy_ship and caplog_entry_end call too (TA-1.0.1.8 §4.8; CP_233 D-3).

// [DR-1.0.1 #191] TA-1.0.1.7 §4.6 (CP_191 D-2; GD-1.0.1 PD-25, AC-28; AD-8): the requester with
// flags 2 at (75, 16) from the current directory; 0 there returns 0 with nothing else done. Else in
// the original's order: the timer suspended, an open log entry (log_depth nonzero, left as it is)
// moved, DEFAULT.PTY written, save_game, the timer resumed and resynchronized; then save_game's 7
// shows "SAVE FAILED." and returns 0, its 0 returns 1. The steps before save_game stay done.
// Original: SF3 save_game_dialog (OVL01:100B)
int16_t save_game_dialog(void)
{
    SJ_TRACE_FN();
    char path[FILEREQ_PATH_SIZE];
    path[0] = '\0';
    if (filereq_run(path, str_save_pattern_gsf, str_save_game_title, REQ_FLAGS_SAVE, REQ_X,
                    REQ_Y) == 0) {
        return 0;
    }
    g_timer_suspended = 1;
    if (g_world.game.log_depth != 0) {
        caplog_entry_move(ERROR_CAPLOG); // [DR-1.0.1 #233]
    }
    party_write(&g_party, str_save_default_pty);
    int16_t saved = save_game(path);
    g_timer_suspended = 0;
    timer_resync();
    if (saved != 0) {
        gui_message_box(str_save_failed, BOX_COLOR, 0, 0);
        return 0;
    }
    return 1;
}

// [DR-1.0.1 #191] The enemy's nine images (CP_191 D-4): each loaded one freed, its pointer cleared.
// [DR-1.0.1 #339] Shared through space_internal.h (TA-1.0.1.11 §4.5; CP_339 D-3).
void dialog_free_enemy_images(void)
{
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// [DR-1.0.1 #191] The enemy's views reloaded (CP_191 D-4): the citadel's picture 'b' into [0]
// (NULL: error_exit(err_citadel)), else shp<picture>s<i> for i 0-8, formed in the caller's own
// buffer buf of size bytes as the original's sprintf into its local, into [i] (NULL:
// error_exit(err_shp)). [DR-1.0.1 #226] The codes are the caller's (CP_226 D-4): load_game_dialog's
// 277h and 27Fh, load_game's 150h and 158h. [DR-1.0.1 #339] Shared through space_internal.h
// (TA-1.0.1.11 §4.5; CP_339 D-3).
void dialog_reload_enemy_images(char *buf, size_t size, int16_t err_citadel, int16_t err_shp)
{
    uint8_t picture = g_world.game.enemy.picture;
    if (picture == PICTURE_CITADEL) {
        g_sf3.enemy_ship_images[0] = msh_load(str_load_citadel);
        if (g_sf3.enemy_ship_images[0] == NULL) {
            error_exit(err_citadel);
        }
        return;
    }
    for (int i = 0; i < ENEMY_IMAGES; i++) {
        snprintf(buf, size, str_load_ship_image_fmt, (int)picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(buf);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(err_shp);
        }
    }
}

// [DR-1.0.1 #191] TA-1.0.1.7 §4.6 (CP_191 D-3, D-4; GD-1.0.1 PD-25, RL-1; AD-8, AD-9 (a)): the
// timer suspended; not docking, the enemy's images freed (and left freed outside combat: the kept
// quirk); the requester with flags 1 at (75, 16); a 1 calls load_game. A 0 there, or load_game's 7,
// takes the original's cancelled branch: in combat (combat_state 1) the panel redrawn with the
// combat buttons chained after it, the dispatcher reset, the combat buttons drawn,
// combat_panel_setup and, not docking, the enemy's images reloaded. GD-1.0.1 RL-4: no panel, where
// the original wrote through NULL, is FATAL_PORT right before that write. Then the timer resumed
// and resynchronized. Original: SF3 load_game_dialog (OVL01:1170)
void load_game_dialog(void)
{
    SJ_TRACE_FN();
    g_timer_suspended = 1;
    if (g_world.dgroup.docking == 0) {
        dialog_free_enemy_images();
    }
    char path[FILEREQ_PATH_SIZE];
    path[0] = '\0';
    if (filereq_run(path, str_save_pattern_gsf, str_load_game_title, REQ_FLAGS_LOAD, REQ_X,
                    REQ_Y) == 0 ||
        load_game(path) != 0) {
        if (g_world.dgroup.combat_state == COMBAT_ACTIVE) {
            button_panel_redraw();
            if (g_panel_last_button == NULL) {
                proc_fatal(FATAL_PORT, 0, "load_game_dialog");
            }
            g_panel_last_button->next = g_sf3.combat_buttons;
            (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            gui_redraw_buttons(g_sf3.combat_buttons);
            combat_panel_setup();
            if (g_world.dgroup.docking == 0) {
                dialog_free_enemy_images();
                dialog_reload_enemy_images(path, sizeof path, ERROR_CITADEL, ERROR_SHP);
            }
        }
    }
    g_timer_suspended = 0;
    timer_resync();
}

// [DR-1.0.1 #192] The quits (CP_192 D-3; port shape, the original's own lines in disk_menu):
// quit_to_dos 7; ram_order and enemy_intent both 0 when either is 3 (the original tests the pair
// twice: once is the same rule).
static void disk_quit(void)
{
    g_sf3.quit_to_dos = QUIT_TO_DOS;
    if (g_world.game.ram_order == CLEARED_ORDER || g_world.game.enemy_intent == CLEARED_ORDER) {
        g_world.game.ram_order = 0;
        g_world.game.enemy_intent = 0;
    }
}

// [DR-1.0.1 #192] TA-1.0.1.7 §4.6 (CP_192 D-2 to D-4; GD-1.0.1 PD-25, RL-1, RL-4; AD-8, AD-9 (a)):
// DISK.BTN loaded (NULL: error_exit(296h), unreachable: C2's FATAL_FILE comes first), chained after
// the panel, the dispatcher reset, drawn. Each tick: the animations, input_get; ESC or a right
// release leaves at once (without the screen's update end, as the original); the dispatcher runs
// with an event's code or g_gui_state. Group 100 by id - DISK's first id (16-bit unsigned; any
// value past 4 does nothing): LOAD start mode 1; SAVE the dialog, then DEFAULT.PTY and PREFS.DAT
// whatever it returned (the kept quirk); QUIT the confirm, OK quits, then the dispatcher reset;
// SAVE AND QUIT the two writes and the quit only on the dialog's 1, else the menu stays; EXIT.
// Then the dispatcher reset. Another group's id ends the menu and is returned. Leaving: the panel's
// next NULL, the reset, DISK freed, the panel redrawn. GD-1.0.1 RL-4: no panel, where the original
// wrote through NULL, is FATAL_PORT before that write. The event and result locals start zeroed.
// Original: SF3 disk_menu (OVL01:1323)
int16_t disk_menu(void)
{
    SJ_TRACE_FN();
    GADGET *disk = btn_load(str_disk_btn);
    if (disk == NULL) {
        error_exit(ERROR_DISK_BTN);
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "disk_menu");
    }
    g_panel_last_button->next = disk;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(disk);
    bool done = false;
    int16_t result = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (!done) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (ev.code == KEY_ESC || ev.type == EV_RIGHT_RELEASE) {
                break;
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, disk->id) != 0) {
            if (res.value == DISK_GROUP) {
                switch ((uint16_t)((uint16_t)res.id - (uint16_t)disk->id)) {
                case DISK_LOAD:
                    g_sf3.start_mode = START_MODE_LOAD;
                    done = true;
                    break;
                case DISK_SAVE:
                    (void)save_game_dialog();
                    party_write(&g_party, str_save_default_pty);
                    prefs_save(&g_prefs);
                    done = true;
                    break;
                case DISK_QUIT:
                    if (gui_confirm_box(str_quit_without_saving, BOX_COLOR) != 0) {
                        disk_quit();
                        done = true;
                    }
                    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
                    break;
                case DISK_SAVE_QUIT:
                    if (save_game_dialog() != 0) {
                        party_write(&g_party, str_save_default_pty);
                        prefs_save(&g_prefs);
                        disk_quit();
                        done = true;
                    }
                    break;
                case DISK_EXIT:
                    done = true;
                    break;
                default:
                    break;
                }
                (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            } else {
                result = res.id;
                done = true;
            }
        }
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(disk);
    button_panel_redraw();
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
