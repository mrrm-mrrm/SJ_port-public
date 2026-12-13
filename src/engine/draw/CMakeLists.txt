# [DR-1.0.1 #27] Module engine/draw: drawing primitives and scalers (TA-1.0.1 §3).
# [DR-1.0.1 #40] The video module (draw_video.c), the default VGA palette (draw_palette.c), the
# screen and the draw buffers (draw_drawbuf.c), the software cursor (draw_cursor.c), the
# allocation wrapper and draw_reset (draw.c), the private draw_internal.h; draw_test.h is public
# for the tests and the probe, and draw_test.c its own object, which sjport does not link (coding
# plan CP_40 D-1, D-7). TA-1.0.1.1 §3's edges (AD-1; CP_40 D-8): tick_wait_retrace,
# tick_sleep_next_tick and g_timer_ticks from engine/tick, the mouse's state from engine/input,
# engine/proc (no C1 call: the fades' error_exit cannot occur), the DAC, the screen, the mouse's
# presence and warp from host.
# [DR-1.0.1 #68] The primitives, areas, layers and screen updates (draw_gfx.c) and the line
# clippers (draw_clip.c); TA-1.0.1.3 §3's edges (AD-1; CP_68 D-9): engine/mem for the layers'
# blocks, engine/trace for the game-layer functions' SJ_TRACE_FN, engine/proc for error_exit,
# engine/files (no call in #68; [DR-1.0.1 #71] msh_load makes the first, T-1.5 uses it too).
# [DR-1.0.1 #69] The four scalers and their clipping front end (draw_scalers.c).
# [DR-1.0.1 #71] The MSH images and the decompression buffer (draw_msh.c), engine/files' first
# call: msh_load's file_load.
# [DR-1.0.1 #72] [DR-1.0.1 #144] The PCX pictures and mpl_load (draw_pcx.c).
sjport_add_module(engine/draw
    HEADERS draw.h draw_test.h
    SOURCES draw.c draw_video.c draw_palette.c draw_drawbuf.c draw_cursor.c draw_gfx.c draw_clip.c
        draw_scalers.c draw_msh.c draw_pcx.c draw_test.c
    DEPS engine/tick engine/input engine/proc engine/mem engine/files engine/trace host)
