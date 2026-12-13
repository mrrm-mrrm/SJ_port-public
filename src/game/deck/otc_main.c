// [DR-1.0.1 #302] game/deck's entry (TA-1.0.1.10 §4.1, §4.3, AD-15; coding plan CP_302 D-1): OTC's
// main (SJ_decomp src/otc/CODE_04C2.c; docs/exe-flow.md "At start") up to combat_loop's call.
// [DR-1.0.1 #303] Its end (coding plan CP_303 D-1; docs/exe-flow.md "At exit"): combat_cleanup,
// the shutdown and the exec of SF3 with the original's start mode.
#include "game/deck/deck.h"

#include "engine/draw/draw.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stddef.h>
#include <stdint.h>

// The original's constants: the video mode, the cursor's place and mou2.msh's error code
// (unreachable: a required manifest name, CP_302 C-4). [DR-1.0.1 #303] SF3's start modes after a
// fight without a result and after LOOT (docs/exe-flow.md "The command lines"; CP_303 C-1).
enum {
    OTC_VIDEO_MODE = 3,
    OTC_CURSOR_X = 150,
    OTC_CURSOR_Y = 100,
    OTC_ERROR_MOU2 = 0x61,
    OTC_START_NONE = 2,
    OTC_START_LOOT = 4
};

// OTC DGROUP 009A: the cursor's name.
static const char str_mou2[] = "mou2";

// TA-1.0.1.10 §4.3 (CP_302 C-1, D-1): main's steps less harderr, the argument count, the magic
// number and the overlay manager (AD-12, AD-15); the types and the refusal come from the dispatcher
// (TA-1.0.1.1 §4.8), not from argv. No decompression buffer (g_unpack_buf_size 0). [DR-1.0.1 #303]
// After combat_loop (CP_303 C-1, D-1): combat_cleanup, video_shutdown unregistered, the handlers
// run, the cursor freed; then the start mode, talk_result (zero-extended) when nonzero, else 4
// after LOOT, else 2, read after the free as the original's, and proc_exec to SF3 with it in place
// of execl (AD-15). The magic number's sprintf, execl's arguments and the error code 81h after it
// have no counterpart (AD-12): proc_exec does not return. Original: OTC main (CODE_04C2:000D)
void otc_main(uint8_t our_type, uint8_t enemy_type, uint8_t refusal)
{
    SJ_TRACE_FN();
    g_unpack_buf_size = 0;
    lib_init(OTC_VIDEO_MODE);
    video_load_mode();
    mouse_set_position(OTC_CURSOR_X, OTC_CURSOR_Y);
    brand_srand(&g_rand, (uint16_t)brand_time(NULL));
    g_otc.mouse_cursor_image = msh_load(str_mou2);
    if (g_otc.mouse_cursor_image == NULL) {
        error_exit(OTC_ERROR_MOU2);
    }
    mouse_set_cursor(g_otc.mouse_cursor_image);
    combat_init(our_type, enemy_type, refusal);
    combat_loop();
    combat_cleanup();
    shutdown_unregister(video_shutdown);
    shutdown_run_all();
    mem_free(g_otc.mouse_cursor_image, NULL);
    int16_t mode = OTC_START_NONE;
    if (g_otc.talk_result != 0) {
        mode = (int16_t)g_otc.talk_result;
    } else if (g_otc.loot != 0) {
        mode = OTC_START_LOOT;
    }
    proc_exec(&(ModuleRequest){.module = MODULE_SF3, .sf3_start_mode = mode});
}
