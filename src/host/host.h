// [DR-1.0.1 #27] [DR-1.0.1 #34] [DR-1.0.1 #35] [DR-1.0.1 #54] [DR-1.0.1 #56] [DR-1.0.1 #59]
// [DR-1.0.1 #60] [DR-1.0.1 #369] Public header of module host: the platform layer over SDL3 and
// the C library (TA-1.0.1 §3, AD-7; TA-1.0.1.1 §4.1). #34 gives Process, Picture, Box and log with
// the file helpers; #35 gives Time, Input events, the rest of Window keys and virtual time; #54
// gives host_path_kind and host_list_folder (TA-1.0.1.2 §4.3); #56 gives the rest of TA-1.0.1.2
// §4.3 but host_choose_folder; #59 states host_save_file's whole write and host_remove_tree's
// links; #60 gives host_choose_folder; #369 gives Audio (TA-1.0.1.12 §4.3) and makes
// host_time_is_virtual public. Tests and the probe also see host/host_test.h; game code never
// does.
#ifndef SJ_HOST_HOST_H
#define SJ_HOST_HOST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// [DR-1.0.1 #35] A local date and time (host_local_time, the replay's clock).
typedef struct HostDateTime {
    uint16_t year;
    uint8_t month, day, hour, minute, second, hundredths;
} HostDateTime;

typedef struct HostRect {
    int x, y, w, h;
} HostRect;

// [DR-1.0.1 #38] HOST_FOCUS_GAINED and locks: the window gained focus, with the lock flags as
// Windows had them then (TA-1.0.1.1 §4.1 Window keys, amended 2026-11-03; coding plan CP_38 D-14).
typedef enum HostInputKind {
    HOST_KEY,
    HOST_MOUSE_MOVE,
    HOST_MOUSE_BUTTON,
    HOST_FOCUS_GAINED
} HostInputKind;

// [DR-1.0.1 #38] locks: a focus gain's lock flags (coding plan CP_38 D-14).
typedef struct HostInput {
    HostInputKind kind;
    uint8_t scan;   /* HOST_KEY: set-1 make code, without E0 */
    bool extended;  /* HOST_KEY: the key sends E0 first */
    bool down;      /* HOST_KEY: make (repeats too) or break; HOST_MOUSE_BUTTON: press or release */
    uint8_t button; /* HOST_MOUSE_BUTTON: 0 left, 1 right */
    int16_t x, y;   /* HOST_MOUSE_*: position in the picture, 0..319 and 0..199 */
    uint8_t locks;  /* HOST_FOCUS_GAINED: host_lock_flags() as the window gained focus */
} HostInput;

// Process. Runs main_fn through SDL_RunApp with UTF-8 arguments built from Windows' command line
// and returns its exit code.
int host_run_main(int argc, char **argv, int (*main_fn)(int argc, char **argv));

// Starts video (SDL's dummy video and audio drivers when headless), creates the window hidden at
// its opening size, the renderer and the picture's texture. Returns false when SDL cannot start;
// debug builds log why.
bool host_init(bool headless);

// [DR-1.0.1 #369] Destroys the audio stream first, then the window, and stops SDL; nothing when
// host is not up. The screen copy and the DAC stay.
void host_shutdown(void);

// Places the window centred in the primary display's usable bounds and shows it.
void host_show_window(void);

// Picture (GD:RL-11, TA-1.0.1 AD-13): the largest integer 4:3 rectangle inside the output,
// centred.
HostRect host_picture_rect(int out_w, int out_h);

// Keeps a copy of the 320 x 200 indices and draws them through the DAC.
void host_present(const uint8_t screen[64000]);

// Writes 3 * count 6-bit components from entry first on (masked to 6 bits, the entry index
// wrapping at 256), then presents again.
void host_set_dac(int first, int count, const uint8_t *rgb6);

const uint8_t *host_screen(void); /* the last presented indices */
const uint8_t *host_dac(void);    /* the 768 DAC components */

// A DAC component's 8-bit value in the window and in shots: floor((v & 3Fh) * 255 / 63).
uint8_t host_dac_rgb8(uint8_t component);

// Writes the screen through the DAC as an opaque truecolour PNG (RGBA, alpha FFh).
bool host_save_shot(const char *png_path);

// [DR-1.0.1 #35] Time (TA-1.0.1.1 §4.1 Time, AD-3). Port time in nanoseconds, 0 at host_init:
// each call adds the raw monotonic delta since the previous host read, or 10 ms when that delta
// exceeds 250 ms (a stall). In virtual time: the virtual time.
uint64_t host_time_ns(void);

// [DR-1.0.1 #35] Sleeps until port time reaches t, processing window events at least every 10 ms
// (the quit handler may run). In virtual time: host_advance_to_ns(t).
void host_sleep_until_ns(uint64_t t);

// [DR-1.0.1 #35] The host's local date and time; in virtual time the clock plus the whole seconds
// of virtual time. Zeros when SDL cannot tell.
void host_local_time(HostDateTime *out);

// [DR-1.0.1 #369] Virtual time is in use (TA-1.0.1.12 §4.3: was host-internal).
bool host_time_is_virtual(void);

// [DR-1.0.1 #369] Audio (TA-1.0.1.12 §4.3, AD-5; coding plan CP_369 D-1 to D-10): the process's
// one playback device with one bound stream of signed 16-bit stereo.
//
// fill writes every one of frames stereo frames, L then R. It runs on SDL's audio thread under the
// stream's lock, so it allocates nothing, reads no file, writes no log and calls no host function
// (TA-1.0.1.12 §4.1 Threads).
typedef void (*HostAudioFill)(void *ctx, int16_t *stereo, int frames);

// [DR-1.0.1 #369] Answers by the first rule that applies: (1) host is down: false. (2) Time is
// virtual: true, with nothing stored or opened, so fill is never called. (3) host_init(true) ran
// and host_test_allow_audio has not lifted this rule: false. (4) With the device open, the same
// sample_rate takes the new fill and ctx under the lock and gives true; any other sample_rate gives
// false and changes nothing (D-4). Without it, SDL's audio is started with the driver host_init's
// hint or the environment names, the default playback device opened at sample_rate and resumed:
// true; false (logged) when SDL has no driver or no device or the open fails, which leaves nothing
// behind, so the next call tries again (D-3). A NULL fill is a fill like any other: the device then
// plays silence (D-5).
bool host_audio_open(int sample_rate, HostAudioFill fill, void *ctx);

// [DR-1.0.1 #369] The stream's lock (SDL_LockAudioStream, recursive): between the two calls fill
// is not running. Nothing without a device. D-7: between host_audio_lock and host_audio_unlock
// the caller makes no other host call (the audio thread takes the device's lock before the
// stream's, and opening, pausing and closing take the device's), so only the swap of what fill
// uses goes inside.
void host_audio_lock(void);
void host_audio_unlock(void);

// [DR-1.0.1 #35] [DR-1.0.1 #38] Input events (GD:RL-13, AD-4, AD-5). Processes the window's
// events (fullscreen toggle, re-presents, focus loss, close requests) and returns the oldest
// queued event: keys as set-1 make codes with the E0 flag, mouse motion and left or right button
// changes in picture coordinates, and focus gains with host_lock_flags() read at the gain (not in
// virtual time). False when the queue is empty. The queue holds 256 events.
bool host_next_input(HostInput *out);

// [DR-1.0.1 #35] Scroll, Num and Caps Lock as BIOS flag bits 4, 5, 6; 20h (Num Lock) in virtual
// time.
uint8_t host_lock_flags(void);

// [DR-1.0.1 #35] True, except in virtual time (a replay has no mouse).
bool host_mouse_present(void);

// [DR-1.0.1 #35] Moves Windows' pointer to that picture pixel's centre (clamped to 0-319, 0-199)
// while the window has input focus; the point counts as the last move, so the warp queues no
// event. Nothing in virtual time.
void host_warp_mouse(int16_t x, int16_t y);

// Box and log. The box shows an error box titled "Spelljammer: Pirates of Realmspace" and
// returns after OK; with SDL's dummy video driver it writes the text to stderr instead.
void host_message_box(const char *text);

// [DR-1.0.1 #60] The folder dialog (TA-1.0.1.2 §4.3, §7; TA-1.0.1 AD-11; coding plan CP_60 D-1):
// shows SDL's folder dialog titled title (NULL: no title of the port's) over the window, hidden or
// shown, and waits for its answer in host_sleep_until_ns steps of 10 ms, which process the window's
// events, so a close request ends the port through the quit handler as in any of host's waits.
// The dialog's callback may run on another thread and only stores its answer. True when a folder
// was chosen whose UTF-8 path fits in size bytes, copied to out. False, with out "" when size > 0,
// for NULL out or size 0, under SDL's dummy video driver (checked before any dialog call, so
// nothing shows, as host_message_box writes to stderr there), when host is not up, for a cancel, a
// failure (logged) and a path of size bytes or more. Main thread only.
bool host_choose_folder(const char *title, char *out, size_t size);

// [DR-1.0.1 #35] Called once per batch with a close request (close button, Alt+F4,
// SDL_EVENT_QUIT), after host's event processing.
void host_set_quit_handler(void (*handler)(void));

// SDL_LogMessageV in debug builds; nothing under NDEBUG.
void host_log(const char *fmt, ...);

// Files: UTF-8 paths through SDL3 (TA-1.0.1 AD-24).
// [DR-1.0.1 #56] NUL-terminated, free with host_free; an empty file gives a non-NULL block of size
// 0. NULL when the file cannot be opened or read to its end (coding plan CP_56 D-2); size (may be
// NULL) is then 0.
void *host_load_file(const char *path, size_t *size);
void host_free(void *p);
// [DR-1.0.1 #59] Writes size bytes of data as the whole file at path, creating it or emptying the
// one there ("wb"); the folder must exist (coding plan CP_59 D-2). True only when every byte was
// written and the file closed; (data NULL, size 0) makes an empty file. False, having created or
// emptied nothing, for NULL path or NULL data with size > 0; false also when the open fails (a
// missing folder, a folder at path, a held file) and for a failed write (logged) or close, either
// of which may leave part of the bytes in the file.
bool host_save_file(const char *path, const void *data, size_t size);
bool host_make_dirs(const char *path); /* parents included */
bool host_copy_tree(const char *from, const char *to);

// [DR-1.0.1 #54] What a path names (TA-1.0.1.2 §4.3; coding plan CP_54 D-2).
typedef enum HostPathKind {
    HOST_PATH_NONE,
    HOST_PATH_FILE,
    HOST_PATH_FOLDER,
    HOST_PATH_OTHER
} HostPathKind;

// [DR-1.0.1 #54] SDL's kind of path: NONE for NULL or anything SDL cannot stat, FOLDER for a
// directory, FILE, or OTHER (neither, such as a device). size (may be NULL) gets a file's size, 0
// for any other kind.
HostPathKind host_path_kind(const char *path, uint64_t *size);

// [DR-1.0.1 #54] Calls visit with each entry's name (no folder part, never "." or "..") and kind,
// in SDL's order, which is no fixed order: callers sort. An entry gone before its kind is read is
// not visited. False for a NULL argument, a path that is no listable folder, a failed allocation,
// and when visit returns false, which stops the listing; true when every entry was visited.
bool host_list_folder(const char *path,
                      bool (*visit)(const char *name, HostPathKind kind, void *ctx), void *ctx);

// [DR-1.0.1 #56] Writes count bytes of src at offset into an existing file, which is neither
// created nor truncated (TA-1.0.1.2 §4.3, AD-4; coding plan CP_56 D-3). An offset past the end
// first fills the gap with zeros (TA-1.0.1.2 AD-13 (e)). The file is opened for this call alone
// and closed before it returns. True only when every byte was written and the file closed; count
// 0 changes nothing and is true when the file can be opened for writing. False for NULL path, NULL
// src with count > 0, offset above INT64_MAX or offset + count past it, a missing file, a folder,
// a file another handle holds, and a short write.
bool host_write_at(const char *path, uint64_t offset, const void *src, size_t count);

// [DR-1.0.1 #56] Creates an empty file, emptying one that exists (D-4). False for NULL, a folder,
// a missing parent folder, and a file held by another handle or read-only.
bool host_create_file(const char *path);

// [DR-1.0.1 #56] Removes a file or an empty folder (D-5). True only when a file or a folder was at
// path and is gone; false for NULL, nothing at path, a folder that is not empty, a held file.
bool host_remove(const char *path);

// [DR-1.0.1 #56] [DR-1.0.1 #59] Removes path with everything below it (D-5). True when nothing is
// left at path, which includes nothing there at the call (a missing parent too); false for NULL
// and at the first failure, what was removed before it staying removed. A link to a folder (a
// junction) is tried as a link first, which removes the link alone; only a folder that refuses its
// removal as it stands is emptied entry by entry and tried again (coding plan CP_59 D-3).
bool host_remove_tree(const char *path);

// [DR-1.0.1 #56] Renames or moves a file or a folder (D-6). False for NULL, when anything is at to
// (DOS refuses a rename onto an existing file, a rename to another letter case of the same name
// included, where SDL would replace it), and when the rename fails (from missing, to's folder
// missing, a held file).
bool host_rename(const char *from, const char *to);

// [DR-1.0.1 #56] SDL_GetBasePath(): the running program's folder, ending with a separator ('\' on
// Windows); NULL when SDL cannot tell (D-7). The string is SDL's: never freed by the caller, the
// same pointer at every call, and freed by SDL_Quit (host_shutdown, a failed host_init), so a
// caller that keeps it past those copies it. It needs no host_init and creates nothing.
const char *host_program_folder(void);

// [DR-1.0.1 #56] SDL_getenv: the variable from SDL's copy of the environment, taken at its first
// use and again after an SDL_Quit; NULL for NULL or an unset name (D-7). The string is SDL's.
const char *host_getenv(const char *name);

// [DR-1.0.1 #35] Virtual time, in every build: the replay mode (TA-1.0.1.1 §4.9) and the unit
// tests. One-way for the process: each call restarts virtual time at 0 with a copy of the clock
// (a NULL clock does nothing) and the observer (may be NULL). [DR-1.0.1 #369] It pauses an open
// audio device, which stays paused (TA-1.0.1.12 §4.3; coding plan CP_369 D-8).
void host_use_virtual_time(const HostDateTime *clock, void (*observer)(uint64_t now_ns, void *ctx),
                           void *ctx);

// [DR-1.0.1 #35] Virtual time jumps to t, never back, then the observer runs once with the new
// time (not again from inside itself). Nothing outside virtual time.
void host_advance_to_ns(uint64_t t);

// [DR-1.0.1 #35] Appends an event to the input queue as given (the replay); false for NULL or a
// full queue.
bool host_push_input(const HostInput *in);

#endif
