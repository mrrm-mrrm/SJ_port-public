// [DR-1.0.1 #34] [DR-1.0.1 #35] Private to module host (not in its HEADERS): the SDL handles host.c
// owns and the calls host's sources make into one another (TA-1.0.1.1 §4.1; coding plans CP_34
// S1, S2, CP_35 S4).
#ifndef SJ_HOST_HOST_INTERNAL_H
#define SJ_HOST_HOST_INTERNAL_H

#include <stdbool.h>

#include <SDL3/SDL.h>

#define HOST_TITLE "Spelljammer: Pirates of Realmspace"

// The window and its renderer while host is up, else NULL (host.c).
extern SDL_Window *host_sdl_window;
extern SDL_Renderer *host_sdl_renderer;

// Creates the picture's 320 x 200 streaming texture on the renderer (host_picture.c). Returns
// false and logs why when it cannot.
bool host_picture_create(SDL_Renderer *renderer);

// Destroys the texture; the screen copy and the DAC stay.
void host_picture_destroy(void);

// Draws the screen copy through the DAC into the picture rectangle and presents; does nothing
// without a renderer or with an empty rectangle (minimized).
void host_picture_refresh(void);

// [DR-1.0.1 #35] As host_picture_refresh, reading the output back before the present: an
// SDL_PIXELFORMAT_RGB24 surface the caller destroys, or NULL when nothing was drawn.
SDL_Surface *host_picture_read_back(void);

// [DR-1.0.1 #35] host.c: host_init has finished and host_shutdown has not run.
bool host_is_up(void);

// [DR-1.0.1 #369] host.c: the last host_init that started SDL had headless true (coding plan
// CP_369 D-1).
bool host_is_headless(void);

// [DR-1.0.1 #35] [DR-1.0.1 #369] host_time.c: port time restarts at 0 (host_init's last action).
// host_time_is_virtual is public since #369 (host.h).
void host_time_start(void);

// [DR-1.0.1 #369] host_audio.c (TA-1.0.1.12 §4.3; coding plan CP_369 D-2, D-3, D-8): pauses the
// open device (host_use_virtual_time); destroys the stream and stops SDL's audio, nothing without
// a stream (host_teardown, before SDL_Quit); sets the test switch that lifts rule 3
// (host_test_allow_audio).
void host_audio_pause(void);
void host_audio_close(void);
void host_audio_allow_headless(bool allow);

// [DR-1.0.1 #35] host_events.c: one batch of SDL's events (CP_35 D-7); the queue and the tracking
// emptied (host_init); full screen at the desktop's resolution and back (Window keys).
void host_pump(void);
void host_events_reset(void);
void host_toggle_fullscreen(void);

#endif
