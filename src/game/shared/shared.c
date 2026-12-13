// [DR-1.0.1 #27] [DR-1.0.1 #42] [DR-1.0.1 #77] [DR-1.0.1 #96] Module game/shared (TA-1.0.1 §3):
// from #42 the engine start-up lib_init (TA-1.0.1.1 §4.8, AD-1, AD-7, AD-9; coding plan CP_42 D-1),
// here because it calls audio's sound_init, which engine/* may not. The original: SJ_decomp
// src/common/lib_init.c. #77 loads the three fonts (TA-1.0.1.3 §4.11; coding plan CP_77 D-9). The
// target also checks AD-1's standard. #96 defines the module's shared state with its reset
// (TA-1.0.1.4 §4.3, AD-4; coding plan CP_96 D-1, D-2); the record readers are records.c's. #104's
// shared_reset also restores the scroller's private globals (TA-1.0.1.4 §4.3; CP_104 D-1).
#include "game/shared/shared.h"
// [DR-1.0.1 #96]
#include "shared_internal.h"

#include "audio/audio.h"
#include "engine/draw/draw.h"
// [DR-1.0.1 #82]
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
// [DR-1.0.1 #77]
#include "engine/text/text.h"

// [DR-1.0.1 #96]
#include <stddef.h>
#include <stdint.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// [DR-1.0.1 #96] [DR-1.0.1 #126] TA-1.0.1.4 §4.3 State (AD-4; CP_96 D-2): no initializer, as none
// has one in the original (GLOBALS.tsv init no); shared_reset restores the image at each switch.
// g_party is game/world's from #126 (TA-1.0.1.5 §4.2; CP_126 D-4), reset by world_reset.
PREFS g_prefs;
uint8_t *g_save_buffer;
int16_t g_heal_days;
SHIP_OFFSET g_ship_offsets[16];
int8_t g_ship_yoffsets[16];
char *g_mage_spell_names[69];
char *g_cleric_spell_names[37];

// [DR-1.0.1 #96] [DR-1.0.1 #104] [DR-1.0.1 #126] Port-only (CP_96 D-2): every global above at its
// image, zero and NULL, then records.c's depth and (#104) scroller.c's six globals. The blocks
// behind the pointers are mem_reset's, which runs first, so nothing is freed here; pointers are set
// to NULL one by one, never by a memset of their bytes. g_party is world_reset's from #126, which
// app_start runs right before this (TA-1.0.1.5 §4.6; CP_126 D-4).
void shared_reset(void)
{
    static const PREFS zero_prefs = {0};
    g_prefs = zero_prefs;
    g_save_buffer = NULL;
    g_heal_days = 0;
    for (size_t i = 0; i < sizeof g_ship_offsets / sizeof g_ship_offsets[0]; i++) {
        g_ship_offsets[i].dx = 0;
        g_ship_offsets[i].dy = 0;
    }
    for (size_t i = 0; i < sizeof g_ship_yoffsets / sizeof g_ship_yoffsets[0]; i++) {
        g_ship_yoffsets[i] = 0;
    }
    for (size_t i = 0; i < sizeof g_mage_spell_names / sizeof g_mage_spell_names[0]; i++) {
        g_mage_spell_names[i] = NULL;
    }
    for (size_t i = 0; i < sizeof g_cleric_spell_names / sizeof g_cleric_spell_names[0]; i++) {
        g_cleric_spell_names[i] = NULL;
    }
    shared_records_reset();
    shared_scroller_reset();
}

// [DR-1.0.1 #42] [DR-1.0.1 #71] The names the original's callees register their handlers under,
// kept by the slots and never read (SJ_decomp src/common/mem.c str_mem, input.c str_input_get,
// lib_init.c str_mel, video.c str_video, mouse.c str_mouse, vmem_cache.c str_vmem_cache_init_vmem,
// lib_init.c str_deinitlib).
static const char str_mem[] = "mem";
static const char str_input_get[] = "input: get";
static const char str_mel[] = "MEL";
static const char str_video[] = "video";
static const char str_mouse[] = "mouse";
static const char str_vmem_cache_init_vmem[] = "VMEM";
static const char str_deinitlib[] = "deinitlib";

// [DR-1.0.1 #42] [DR-1.0.1 #53] [DR-1.0.1 #71] [DR-1.0.1 #77] [DR-1.0.1 #374]
// CP_42 D-1: the original's steps in
// its order (AD-9), C1's in place and the later slices' at theirs as comments; #53 says at C2's
// places why they make no call (TA-1.0.1.2 AD-14; coding plan CP_53 D-8). Each registration sits
// where the original's
// callee makes it, under its name and condition: proc_placeholder_handler holds a platform
// handler's slot, sound_shutdown ([DR-1.0.1 #374] Mel's, under g_sound_enabled: TA-1.0.1.12 AD-3)
// and the empty video_shutdown hold theirs because exec sites and game_over unregister them by
// handler (AD-7; TA-1.0.1.1 §4.8). So lib_init(3) with a mouse fills slots 0-7 as SJ:exe-flow.md
// "At exit" observed: mem, input: get, MEL, video, mouse, DECOMP, VMEM, deinitlib.
// Original: SJ lib_init (CODE_0A94:00EE)
void lib_init(int16_t video_mode)
{
    shutdown_init();
    g_video_dac_param = 3;
    // No mem_init() here (TA-1.0.1.2 AD-14): it only registered mem_shutdown as "mem", and the
    // placeholder holds that slot (U§4.2 step 1: the platform handlers have no counterpart).
    shutdown_register(proc_placeholder_handler, str_mem);
    input_init();
    // input_init's own registration of input_shutdown.
    shutdown_register(proc_placeholder_handler, str_input_get);
    sound_init();
    // [DR-1.0.1 #374] sound_init's registration, made under the original's condition
    // (TA-1.0.1.12 AD-3; CP_374 D-13): game_over's lib_init(-1) runs with the flag 0 and registers
    // none, so the ending's Mel is not brought down by a pass.
    if (g_sound_enabled != 0) {
        shutdown_register(sound_shutdown, str_mel);
    }
    if (video_mode != -1) {
        video_init(video_mode);
        // video_init's own registration.
        shutdown_register(video_shutdown, str_video);
    }
    mouse_init();
    // mouse_init's registration of mouse_shutdown, made with a mouse driver only.
    if (g_mouse_present != 0) {
        shutdown_register(proc_placeholder_handler, str_mouse);
    }
    input_clock_reset();
    // [DR-1.0.1 #71] Registers decomp_buffer_free as "DECOMP" (TA-1.0.1.3 §4.11; CP_71 D-10).
    decomp_buffer_init();
    // No vmem_cache_init() here (TA-1.0.1.2 AD-14): VMEM and its cache are dropped (AD-2, rows M3
    // and M4). vmem_cache_init only registered vmem_cache_shutdown as "VMEM" while the cache was
    // up, as in every observed run, so the placeholder always holds the slot.
    shutdown_register(proc_placeholder_handler, str_vmem_cache_init_vmem);
    // No file_init() or file_add_search_dir("art") here (TA-1.0.1.2 AD-14): file_init cleared
    // lists and an error code that nothing reads, the list module has no counterpart, and the
    // search of art is engine/content's lookup order (U§4.6).
    // [DR-1.0.1 #77] TA-1.0.1.3 §4.11; CP_77 D-9: no slot is added.
    g_font_tiny = font_load("tiny.fnt");
    g_font_normal = font_load("normal.fnt");
    g_font_large = font_load("large.fnt");
    // [DR-1.0.1 #82] TA-1.0.1.3 §4.11; CP_82 D-13: no slot is added.
    gui_init();
    // lib_init's own registration of lib_deinit, last.
    shutdown_register(proc_placeholder_handler, str_deinitlib);
}
