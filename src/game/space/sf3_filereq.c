// [DR-1.0.1 #188] game/space: the file requester's checks, listing and drives (TA-1.0.1.7 §4.1,
// §4.5, AD-1, AD-2, AD-3, AD-4, AD-7, AD-9; GD-1.0.1 RL-4, RL-21, RL-22, PD-10, PD-11, PD-71;
// IP-1.0.1.7 T-3.1; coding plan CP_188 D-1 to D-11): char_in_set and SJ_decomp src/sf3/OVL16.c's
// functions before filereq_run in the original's order, with the strings only they read. The
// listing calls engine/files' directory calls where the original called DOS (TA-1.0.1.7 §4.2);
// the checks and the listing call no presentation (§12 seam 3). No state: g_filereq_cmp_a,
// g_filereq_cmp_b and g_filereq_sort_list have no counterpart (AD-2). SJ_decomp
// docs/game/sf3-disk.md "The file requester", "Quirks"; docs/platform/vmem.md "SF3's floppy checks
// (not VMEM)".
// [DR-1.0.1 #189] filereq_run, the modal box over those functions and C3's controls, with the ten
// strings only it reads (TA-1.0.1.7 §4.5, AD-7, AD-9, AD-10; GD-1.0.1 FL-4, RL-1, RL-21, PD-22;
// IP-1.0.1.7 T-3.2; coding plan CP_189 D-1 to D-12): every buffer bounded, the kept quirks kept.
#include "game/space/space.h"

#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded (D-9); the analyzer asks for Annex K's _s functions, which
// are not portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL16's strings that these functions read, under their original names (D-1). "test drv" has no
// reader: the floppy reads have no counterpart (AD-4).
static const char str_filereq_bad_chars[] = "*?\\ :";
static const char str_filereq_cwd_fmt[] = "%c:\\%s";
static const char str_filereq_backslash[] = "\\";
static const char str_filereq_file_block[] = "file";
static const char str_filereq_any_ext[] = ".*";
static const char str_filereq_path_block[] = "path";
static const char str_filereq_dir_suffix[] = " (DIR)";
static const char str_filereq_parent[] = "..PARENT";

// Each list's cap, the rows' block sizes, getcurdir's buffer, filereq_path_valid's component
// buffer and filereq_set_ext's copy of the pattern, as the original's (D-7, D-9).
enum {
    LIST_MAX = 75,
    FILE_BLOCK = 16,
    DIR_BLOCK = 24,
    CWD_SIZE = 90,
    COMPONENT_SIZE = 128,
    PATTERN_SIZE = 8,
    ATTRIB_DIR = 0x10
};

// D-9: text appended to path, which holds FILEREQ_PATH_SIZE bytes, truncated at
// FILEREQ_PATH_SIZE - 1 characters.
static void filereq_append(char *path, const char *text)
{
    size_t len = strlen(path);
    if (len >= (size_t)FILEREQ_PATH_SIZE - 1) {
        return;
    }
    size_t room = (size_t)FILEREQ_PATH_SIZE - 1 - len;
    size_t n = strlen(text);
    if (n > room) {
        n = room;
    }
    memcpy(path + len, text, n);
    path[len + n] = '\0';
}

// D-8 step 8 and step 4: path cut at its last c, when it holds one (the scan back stops at the
// string's start: AD-9 (c)).
static void filereq_cut_last(char *path, char c)
{
    char *at = strrchr(path, c);
    if (at != NULL) {
        *at = '\0';
    }
}

// D-2: Borland's toupper as gui.c's D-4 states it (SJ CODE_0000:13EC; SF3's same RTL routine):
// -1 stays -1; any other code becomes its low byte, less 20h when that byte is 61h-7Ah.
static int16_t filereq_toupper(int16_t c)
{
    if (c == -1) {
        return -1;
    }
    uint16_t low = (uint16_t)((uint16_t)c & 0xFFu);
    return (int16_t)(low >= 0x61u && low <= 0x7Au ? low - 0x20u : low);
}

// D-2: set's bytes compared as Borland's signed char, as the original's; the one caller's set is
// ASCII, so the signedness never shows.
// Original: SF3 char_in_set (CODE_0BC5:2E9F)
int16_t char_in_set(int16_t c, const char *set)
{
    SJ_TRACE_FN();
    int16_t up = filereq_toupper(c);
    for (; *set != '\0'; set++) {
        if ((int16_t)(signed char)*set == up) {
            return 1;
        }
    }
    return 0;
}

// D-3: only qsort reads the value, so its sign is strcmp's (byte order).
// Original: SF3 filereq_name_cmp (OVL16:0000)
int16_t filereq_name_cmp(const void *a, const void *b)
{
    SJ_TRACE_FN();
    int r = strcmp(*(char *const *)a, *(char *const *)b);
    return (int16_t)((r > 0) - (r < 0));
}

// D-3: the pointers move, the strings stay.
// Original: SF3 filereq_sort_names (OVL16:003D)
void filereq_sort_names(char **names, int16_t count)
{
    SJ_TRACE_FN();
    if (count > 1) {
        brand_qsort(names, (uint16_t)count, (uint16_t)sizeof(char *), filereq_name_cmp);
    }
}

// D-4: every character is checked, with no early stop, as the original.
// Original: SF3 filereq_name_valid (OVL16:0072)
int16_t filereq_name_valid(const char *name)
{
    SJ_TRACE_FN();
    if (name[0] == '\0') {
        return 0;
    }
    int16_t result = 7;
    for (const char *p = name; *p != '\0'; p++) {
        if (char_in_set((int16_t)*p, str_filereq_bad_chars) != 0) {
            result = 0;
        }
    }
    if (result == 0) {
        return 0;
    }
    const char *p = name;
    int16_t n = 0;
    while (*p != '\0' && *p != '.') {
        n++;
        p++;
    }
    if (n > 8) {
        return 0;
    }
    if (*p != '\0') {
        n = 0;
        for (p++; *p != '\0'; p++) {
            n++;
        }
        if (n > 3) {
            result = 0;
        }
    }
    return result;
}

// D-5: path[1] is read only when path[0] is not NUL (the original read past ""); a component of
// 128 characters or more is copied as its first 127 while the scan runs to its end (AD-9 (c)), and
// fails either way, as no valid name exceeds 12.
// Original: SF3 filereq_path_valid (OVL16:0125)
int16_t filereq_path_valid(const char *path)
{
    SJ_TRACE_FN();
    const char *p = path;
    if (p[0] != '\0' && p[1] == ':') {
        p += 2;
    }
    if (*p == '\\') {
        p++;
    }
    int16_t result = 7;
    while (result != 0 && *p != '\0') {
        char component[COMPONENT_SIZE];
        size_t n = 0;
        while (*p != '\\' && *p != '\0') {
            if (n < sizeof component - 1) {
                component[n++] = *p;
            }
            p++;
        }
        component[n] = '\0';
        result = filereq_name_valid(component);
        if (*p == '\\') {
            p++;
        }
    }
    return result;
}

// D-6 (AD-4, GD-1.0.1 PD-11; row F5, layer platform: no trace): the original's hard-drive test
// for every letter, the BIOS equipment word having no counterpart; letter - 'A' is the original's
// byte, so 'c' and '@' are no drive.
// Original: SF3 filereq_drive_exists (OVL16:01B8)
int16_t filereq_drive_exists(char letter)
{
    uint8_t drive = (uint8_t)(letter - 'A');
    int16_t current = files_getdisk();
    (void)files_setdisk((int16_t)drive);
    int16_t exists = (int16_t)(files_getdisk() == (int16_t)drive);
    (void)files_setdisk(current);
    return exists;
}

// D-6 (AD-4; row F5, layer platform: no trace): no sector reads and no "test drv" block.
// Original: SF3 filereq_drive_ready (OVL16:0228)
int16_t filereq_drive_ready(char letter) { return filereq_drive_exists(letter); }

// D-8: a row's block (mem_alloc under the original's name), name and suffix copied bounded into
// its size (D-9); NULL when the block cannot be had.
static char *filereq_row(const char *block, uint32_t size, const char *name, const char *suffix)
{
    char *row = mem_alloc(block, size);
    if (row != NULL) {
        snprintf(row, size, "%s%s", name, suffix);
    }
    return row;
}

// D-8, the original's order (AD-3: §4.2's order already sorted, the requester's own sort kept).
// GD-1.0.1 RL-4: the first block of each list, which the original used unchecked, is FATAL_PORT
// (AD-9 (a)); only the findfirst branch's block is unchecked there, so a first directory found by
// the loop keeps 18Bh. GD-1.0.1 PD-71: no directory is read when none was found, ".." is renamed
// only when it is there, and a count of 0 sets names[0] to NULL (AD-9 (b), Q-5). The "." row's
// block, which the original leaked, is freed where it is dropped (AD-9 (d)).
// Original: SF3 filereq_list_dir (OVL16:0324)
int16_t filereq_list_dir(char *path, char **names, uint8_t *kinds, const char *pattern)
{
    SJ_TRACE_FN();
    char *files[LIST_MAX];
    char *dirs[LIST_MAX];

    // 1. The empty path: the current drive and directory.
    if (path[0] == '\0') {
        int16_t drive = (int16_t)(files_getdisk() + 1);
        char cwd[CWD_SIZE];
        memset(cwd, 0, sizeof cwd);
        (void)files_getcurdir(drive, cwd);
        snprintf(path, FILEREQ_PATH_SIZE, str_filereq_cwd_fmt, drive + 0x40, cwd);
    }

    // 2. The backslash and the pattern.
    size_t len = strlen(path);
    if (len == 0 || path[len - 1] != '\\') {
        filereq_append(path, str_filereq_backslash);
    }
    filereq_append(path, pattern);

    // 3. The files: at most 75.
    FilesFind ff;
    memset(&ff, 0, sizeof ff);
    int16_t file_count = 0;
    if (files_findfirst(path, &ff, 0) == 0) {
        files[0] = filereq_row(str_filereq_file_block, FILE_BLOCK, ff.ff_name, "");
        if (files[0] == NULL) {
            proc_fatal(FATAL_PORT, 0, "filereq_list_dir");
        }
        for (;;) {
            file_count++;
            if (files_findnext(&ff) != 0 || file_count >= LIST_MAX) {
                break;
            }
            files[file_count] = filereq_row(str_filereq_file_block, FILE_BLOCK, ff.ff_name, "");
            if (files[file_count] == NULL) {
                error_exit(0x16A);
            }
        }
    }

    // 4. The directories of "*.*" with attribute exactly 10h: at most 75.
    filereq_cut_last(path, '.');
    filereq_append(path, str_filereq_any_ext);
    memset(&ff, 0, sizeof ff);
    int16_t dir_count = 0;
    if (files_findfirst(path, &ff, ATTRIB_DIR) == 0) {
        if (ff.ff_attrib == ATTRIB_DIR) {
            dirs[0] =
                filereq_row(str_filereq_path_block, DIR_BLOCK, ff.ff_name, str_filereq_dir_suffix);
            if (dirs[0] == NULL) {
                proc_fatal(FATAL_PORT, 0, "filereq_list_dir");
            }
            dir_count = 1;
        }
        while (files_findnext(&ff) == 0 && dir_count < LIST_MAX) {
            if (ff.ff_attrib == ATTRIB_DIR) {
                dirs[dir_count] = filereq_row(str_filereq_path_block, DIR_BLOCK, ff.ff_name,
                                              str_filereq_dir_suffix);
                if (dirs[dir_count] == NULL) {
                    error_exit(0x18B);
                }
                dir_count++;
            }
        }
    }

    // 5. Both lists sorted.
    filereq_sort_names(files, file_count);
    filereq_sort_names(dirs, dir_count);

    // 6. "." dropped and ".." made "..PARENT".
    int16_t first = 0;
    if (dir_count > 0 && dirs[0][0] == '.') {
        mem_free(dirs[0], NULL);
        dirs[0] = NULL;
        if (dir_count > 1) {
            snprintf(dirs[1], DIR_BLOCK, "%s", str_filereq_parent);
        }
        first = 1;
    }

    // 7. The rows: the directories, then the files.
    int16_t count = 0;
    for (int16_t i = first; i < dir_count; i++) {
        names[count] = dirs[i];
        kinds[count] = 0;
        count++;
    }
    for (int16_t i = 0; i < file_count; i++) {
        names[count] = files[i];
        kinds[count] = 1;
        count++;
    }
    if (count == 0) {
        names[0] = NULL;
    }

    // 8. path cut at its last backslash.
    filereq_cut_last(path, '\\');
    return count;
}

// D-10: the pattern copied into 8 bytes (at most 7 characters), its extension from its first '.'
// or none; path scanned back from its last character to a '\' or '.', stopping at path[0], and cut
// there only at a '.' (AD-9 (c)); the extension appended bounded (D-9).
// Original: SF3 filereq_set_ext (OVL16:076B)
char *filereq_set_ext(char *path, const char *pattern)
{
    SJ_TRACE_FN();
    char copy[PATTERN_SIZE];
    snprintf(copy, sizeof copy, "%s", pattern);
    const char *dot = strchr(copy, '.');
    const char *ext = dot != NULL ? dot : "";
    size_t len = strlen(path);
    if (len > 0) {
        size_t i = len - 1;
        while (i > 0 && path[i] != '\\' && path[i] != '.') {
            i--;
        }
        if (path[i] == '.') {
            path[i] = '\0';
        }
    }
    filereq_append(path, ext);
    return path;
}

// [DR-1.0.1 #189] -------------------------------------------------------------------- the box

// [DR-1.0.1 #189] D-1: OVL16's strings that only filereq_run reads, under their original names.
static const char str_filereq_btn[] = "filereq";
static const char str_filereq_new[] = "NEW";
static const char str_filereq_invalid_drive[] = "Invalid drive";
static const char str_filereq_drive_not_ready[] = "Drive not ready";
static const char str_filereq_path_not_found[] = "Path not found";
static const char str_filereq_invalid_path[] = "Invalid path name";
static const char str_filereq_invalid_file[] = "Invalid file name";
static const char str_filereq_drive_fmt[] = "%c:";
static const char str_filereq_file_not_found[] = "FILE NOT FOUND";
static const char str_filereq_overwrite[] = "FILE EXISTS, OVERWRITE?";

// [DR-1.0.1 #189] D-1: the controls' ids (FILEREQ.BTN's 14h-1Bh and the box's own), the keys and
// event the loop reads, the boxes' colours, the list's record, the fields' records, the rows, the
// save buffer's bytes, the row bound (TA-1.0.1.7 §4.5 Buffers), the places and sizes of
// SJ_decomp docs/game/sf3-disk.md's table, and the original's error code.
enum {
    FR_ID_PATH_BUTTON = 0x14,
    FR_ID_FILE_BUTTON = 0x15,
    FR_ID_DRIVE_A = 0x16,
    FR_ID_DRIVE_D = 0x19,
    FR_ID_QUIT = 0x1A,
    FR_ID_OK = 0x1B,
    FR_ID_LIST = 0x3E9,
    FR_ID_SLIDER = 0x3EA,
    FR_ID_PATH = 0x3EB,
    FR_ID_FILE = 0x3EC,
    FR_DRIVE_LETTER = 0x2B,
    FR_KEY_ENTER = 0x0D,
    FR_KEY_ESC = 0x1B,
    FR_KEY_HOME = -0x47,
    FR_EV_RIGHT_RELEASE = 4,
    FR_BOX_DRIVE_COLOR = 0x20,
    FR_BOX_COLOR = 0x10,
    FR_PASSTHROUGH = 7,
    FR_TYPE_SLIDER = 2,
    FR_TYPE_INPUT = 3,
    FR_TYPE_LIST = 4,
    FR_LIST_COLOR = 0x1E,
    FR_LIST_MARKED = 1,
    FR_LIST_CURRENT = 0x14,
    FR_LIST_CURRENT_MARKED = 4,
    FR_LIST_BAR = 0x1E,
    FR_LIST_FONT = 1,
    FR_INPUT_COLOR = 1,
    FR_INPUT_CURSOR = 0x0E,
    FR_INPUT_CURSOR_OVERWRITE = 4,
    FR_INPUT_UNKNOWN_C = 1,
    FR_PATH_MAXLEN = 65,
    FR_FILE_MAXLEN = 20,
    FR_FILE_SIZE = FR_FILE_MAXLEN + 1,
    FR_ROWS = 150,
    FR_SAVE_BYTES = 24000,
    FR_ROW_BOUND = FILEREQ_PATH_SIZE - 14,
    FR_BOX_W = 0xA0,
    FR_BOX_H = 0x8C,
    FR_PANEL_OFF = 2,
    FR_PANEL_X2 = 0x98,
    FR_PANEL_Y2 = 0x89,
    FR_PANEL_W = 0x97,
    FR_PANEL_H = 0x88,
    FR_TITLE_W = 0x91,
    FR_TITLE_X = 1,
    FR_TITLE_Y = 5,
    FR_SLIDER_MAX = 0x4F,
    FR_SLIDER_PAGE = 10,
    FR_SLIDER_X = 0x5D,
    FR_SLIDER_W = 0x0F,
    FR_SLIDER_FLAGS = 5,
    FR_CONTROL_Y = 0x0E,
    FR_CONTROL_H = 0x50,
    FR_FIELD_X = 0x2C,
    FR_PATH_Y = 0x68,
    FR_FILE_Y = 0x7C,
    FR_FIELD_W = 0x66,
    FR_FIELD_H = 0x0B,
    FR_LIST_X = 6,
    FR_LIST_W = 0x50,
    FR_BUTTON_OFF = 4,
    FR_ERROR_BTN = 0x253
};

// [DR-1.0.1 #189] The redraw bit of a control, the slider's track bit, the slider's drag bit, the
// dispatcher's keyboard bit and the two flags of the caller (D-1).
#define FR_REDRAW 0x0001u
#define FR_SLIDER_TRACK 0x0004u
#define FR_SLIDER_DRAGGING 0x0001u
#define FR_HAS_KEYBOARD 0x0001u
#define FR_MUST_EXIST 0x0001u
#define FR_ASK_OVERWRITE 0x0002u

// [DR-1.0.1 #189] D-2: the box on filereq_run's stack: the PATH field's own buffer (the path),
// the full name, FILE's 21 bytes, the rows, the words of the original's frame, the layer, the
// scale, the records and controls, the buttons, one event and one result kept across the passes.
typedef struct FilereqBox {
    char path[FILEREQ_PATH_SIZE];
    char full[FILEREQ_PATH_SIZE];
    char file[FR_FILE_SIZE];
    char *names[FR_ROWS];
    uint8_t kinds[FR_ROWS];
    const char *pattern;
    int16_t count, drive, result, chosen, done;
    GFX_LAYER layer;
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_INPUT path_rec, file_rec;
    GUI_LIST list_rec;
    GADGET list, slider, path_in, file_in;
    GADGET *buttons;
    INPUT_EVENT ev;
    GUI_RESULT res;
} FilereqBox;

// [DR-1.0.1 #189] What a branch of the dispatch loop does next: the next gui_dispatch with the
// event as the branch left it (the original's fall-through), or the end of the loop.
typedef enum { FR_AGAIN, FR_LEAVE } FilereqNext;

// [DR-1.0.1 #189] The original's 16-bit sum of two coordinates (sheet_add's rule).
static int16_t filereq_add(int16_t a, int16_t b)
{
    uint16_t v = (uint16_t)((uint16_t)a + (uint16_t)b);
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

// [DR-1.0.1 #189] D-3: src copied into dst (FILEREQ_PATH_SIZE bytes), at most
// FILEREQ_PATH_SIZE - 1 characters and never read past them.
static void filereq_copy(char *dst, const char *src)
{
    size_t n = 0;
    while (n < (size_t)FILEREQ_PATH_SIZE - 1 && src[n] != '\0') {
        dst[n] = src[n];
        n++;
    }
    dst[n] = '\0';
}

// [DR-1.0.1 #189] The dispatcher reset with the list (gui_dispatch(list, NULL, NULL, -1)).
static void filereq_reset(FilereqBox *b) { (void)gui_dispatch(&b->list, NULL, NULL, -1); }

// [DR-1.0.1 #189] D-4, D-6, D-7: a field given the keyboard, the event's code cleared and its scan
// too when scan is set ("Path not found" keeps it, as the original).
static void filereq_keyboard(FilereqBox *b, GADGET *field, bool scan)
{
    g_gui_state |= FR_HAS_KEYBOARD;
    g_gui_active = field;
    b->ev.code = 0;
    if (scan) {
        b->ev.scan = 0;
    }
}

// [DR-1.0.1 #189] D-11: the rows freed and listed again, the slider's track redrawn, its knob and
// the list's current at 0 (top kept, as the original: R-4), the count and the scale.
static void filereq_relist(FilereqBox *b)
{
    for (int16_t i = 0; i < b->count; i++) {
        mem_free(b->names[i], NULL);
    }
    b->count = filereq_list_dir(b->path, b->names, b->kinds, b->pattern);
    b->slider.flags |= FR_SLIDER_TRACK;
    b->list_rec.current = 0;
    b->slider_rec.knob_start = 0;
    b->list_rec.count = b->count;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
}

// [DR-1.0.1 #189] D-5, D-8: a relist's tail: FILE and PATH redrawn with the chain, the list sent
// to its top by a Home key, the dispatcher reset; the next dispatch takes the key.
static void filereq_relisted(FilereqBox *b)
{
    b->file_in.flags |= FR_REDRAW;
    b->path_in.flags |= FR_REDRAW;
    gui_draw_controls(&b->list);
    b->ev.code = FR_KEY_HOME;
    filereq_reset(b);
}

// [DR-1.0.1 #189] D-5: a row chosen. A file goes into FILE; ".." at row 0 cuts the path at its
// last '\' (nothing without one: AD-9 (c)); a directory's name, its characters before its last
// space, is appended only while the path stays within FR_ROW_BOUND (AD-7); then the relist.
// current is read unchecked, as the original: C3's handler gives none outside the rows (GD
// PD-72, PD-73; TA-1.0.1.7 AD-9 (e)).
static FilereqNext filereq_row_chosen(FilereqBox *b)
{
    int32_t current = b->list_rec.current; // [DR-1.0.1 #275] a row (CP_275 D-16)
    // [DR-1.0.1 #275] The list's 16-bit mark word takes a row of at most 150: lossless (CP_275
    // D-15 (e), D-16).
    b->chosen = (int16_t)current;
    const char *row = b->names[current];
    if (b->kinds[current] == 1) {
        snprintf(b->file, sizeof b->file, "%s", row);
        b->file_in.flags |= FR_REDRAW;
        gui_draw_controls(&b->file_in);
        return FR_LEAVE;
    }
    if (current == 0 && row[0] == '.') {
        filereq_cut_last(b->path, '\\');
    } else {
        const char *space = strrchr(row, ' ');
        size_t n = space != NULL ? (size_t)(space - row) : strlen(row);
        size_t len = strlen(b->path);
        if (len + 1 + n <= (size_t)FR_ROW_BOUND) {
            b->path[len] = '\\';
            memcpy(b->path + len + 1, row, n);
            b->path[len + 1 + n] = '\0';
        }
    }
    filereq_relist(b);
    filereq_relisted(b);
    return FR_AGAIN;
}

// [DR-1.0.1 #189] D-6: PATH committed by Enter or ESC: the result word 1; a drive letter
// upper-cased and, when it differs from the drive's, taken and checked (a failure clears the word);
// then filereq_path_valid always (REQ-1.0.1 NFR-2's call order); a cleared word leaves; an invalid
// path, or one files_access does not find, gives its box and the keyboard back; else the relist.
static FilereqNext filereq_path_committed(FilereqBox *b)
{
    if (b->res.value != FR_KEY_ENTER && b->res.value != FR_KEY_ESC) {
        return FR_LEAVE;
    }
    b->result = 1;
    if (b->path[1] == ':') {
        char up = (char)filereq_toupper((int16_t)(signed char)b->path[0]);
        b->path[0] = up;
        if ((int16_t)(signed char)up != b->drive) {
            b->drive = (int16_t)(signed char)up;
            if (filereq_drive_exists(up) == 0) {
                gui_message_box(str_filereq_invalid_drive, FR_BOX_DRIVE_COLOR, 0, 0);
                filereq_reset(b);
                b->result = 0;
            } else if (filereq_drive_ready(up) == 0) {
                gui_message_box(str_filereq_drive_not_ready, FR_BOX_DRIVE_COLOR, 0, 0);
                filereq_reset(b);
                b->result = 0;
            }
        }
    }
    int16_t valid = filereq_path_valid(b->path);
    if (valid == 0 || b->result == 0) {
        if (b->result == 0) {
            return FR_LEAVE;
        }
        gui_message_box(str_filereq_invalid_path, FR_BOX_COLOR, 0, 0);
        filereq_reset(b);
        filereq_keyboard(b, &b->path_in, true);
        return FR_AGAIN;
    }
    if (files_access(b->path, 0) == 0) {
        filereq_relist(b);
        filereq_reset(b);
        b->path_in.flags |= FR_REDRAW;
        gui_draw_controls(&b->list);
        b->ev.code = FR_KEY_HOME;
        filereq_reset(b);
        return FR_AGAIN;
    }
    gui_message_box(str_filereq_path_not_found, FR_BOX_COLOR, 0, 0);
    filereq_reset(b);
    filereq_keyboard(b, &b->path_in, false);
    return FR_AGAIN;
}

// [DR-1.0.1 #189] D-7: FILE committed by Enter or ESC: a DOS name upper-cased and redrawn, else
// its box and the keyboard back. The result word is not touched.
static FilereqNext filereq_file_committed(FilereqBox *b)
{
    if (b->res.value != FR_KEY_ENTER && b->res.value != FR_KEY_ESC) {
        return FR_LEAVE;
    }
    if (filereq_name_valid(b->file) != 0) {
        (void)brand_strupr(b->file);
        b->file_in.flags |= FR_REDRAW;
        gui_draw_controls(&b->file_in);
        filereq_reset(b);
        return FR_LEAVE;
    }
    gui_message_box(str_filereq_invalid_file, FR_BOX_COLOR, 0, 0);
    filereq_reset(b);
    filereq_keyboard(b, &b->file_in, true);
    return FR_AGAIN;
}

// [DR-1.0.1 #189] D-8: A:-D: checked, the path made "X:" and listed; the drive word is not
// changed, as the original.
static FilereqNext filereq_drive_button(FilereqBox *b)
{
    char letter = (char)(b->res.id + FR_DRIVE_LETTER);
    if (filereq_drive_exists(letter) == 0) {
        gui_message_box(str_filereq_invalid_drive, FR_BOX_DRIVE_COLOR, 0, 0);
        filereq_reset(b);
        return FR_LEAVE;
    }
    if (filereq_drive_ready(letter) == 0) {
        gui_message_box(str_filereq_drive_not_ready, FR_BOX_DRIVE_COLOR, 0, 0);
        filereq_reset(b);
        return FR_LEAVE;
    }
    snprintf(b->path, sizeof b->path, str_filereq_drive_fmt, letter);
    filereq_relist(b);
    filereq_relisted(b);
    return FR_AGAIN;
}

// [DR-1.0.1 #189] D-9: OK: path, '\' unless it ends in one (an empty path counts as not: AD-9 (c)),
// FILE and the pattern's extension, bounded; the flags' refusals clear the done and result words
// (R-3); a result of 1 copies the full name into the caller's path.
static FilereqNext filereq_ok(FilereqBox *b, char *path, uint16_t flags)
{
    b->done = 1;
    b->result = 1;
    filereq_copy(b->full, b->path);
    size_t len = strlen(b->full);
    if (len == 0 || b->full[len - 1] != '\\') {
        filereq_append(b->full, str_filereq_backslash);
    }
    filereq_append(b->full, b->file);
    (void)filereq_set_ext(b->full, b->pattern);
    if ((flags & FR_MUST_EXIST) != 0 && files_access(b->full, 0) != 0) {
        b->done = 0;
        b->result = 0;
        gui_message_box(str_filereq_file_not_found, FR_BOX_COLOR, 0, 0);
        filereq_reset(b);
    }
    if ((flags & FR_ASK_OVERWRITE) != 0 && files_access(b->full, 0) == 0) {
        if (gui_confirm_box(str_filereq_overwrite, FR_BOX_DRIVE_COLOR) == 0) {
            b->done = 0;
            b->result = 0;
        }
        filereq_reset(b);
    }
    if (b->result != 0) {
        memcpy(path, b->full, strlen(b->full) + 1);
    }
    return FR_LEAVE;
}

// [DR-1.0.1 #189] D-10: the slider: not dragged, the list follows the knob; dragged, per tick
// one event to the slider and the list following, until the drag ends; then the reset.
static FilereqNext filereq_slider(FilereqBox *b)
{
    if ((b->slider.state & FR_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return FR_LEAVE;
    }
    while ((b->slider.state & FR_SLIDER_DRAGGING) != 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    filereq_reset(b);
    return FR_LEAVE;
}

// [DR-1.0.1 #189] D-4: one dispatch's result, by id compared as the original's unsigned word, in
// the original's order.
static FilereqNext filereq_branch(FilereqBox *b, char *path, uint16_t flags)
{
    uint16_t id = (uint16_t)b->res.id;
    if (id == FR_ID_QUIT) {
        b->done = 1;
        b->result = 0;
        return FR_LEAVE;
    }
    if (id < FR_ID_OK) {
        if (id == FR_ID_PATH_BUTTON || id == FR_ID_FILE_BUTTON) {
            filereq_keyboard(b, id == FR_ID_PATH_BUTTON ? &b->path_in : &b->file_in, true);
            return FR_AGAIN;
        }
        if (id >= FR_ID_DRIVE_A && id <= FR_ID_DRIVE_D) {
            return filereq_drive_button(b);
        }
        return FR_LEAVE;
    }
    if (id == FR_ID_SLIDER) {
        return filereq_slider(b);
    }
    if (id < FR_ID_PATH) {
        if (id == FR_ID_OK) {
            return filereq_ok(b, path, flags);
        }
        if (id != FR_ID_LIST || b->res.value == 0) {
            return FR_LEAVE;
        }
        return filereq_row_chosen(b);
    }
    if (id == FR_ID_PATH) {
        return filereq_path_committed(b);
    }
    if (id == FR_ID_FILE) {
        return filereq_file_committed(b);
    }
    return FR_LEAVE;
}

// [DR-1.0.1 #189] D-3: the controls of the doc's table: the slider, the buttons moved by
// (x + 4, y + 4) (a NULL chain error_exit(253h) at the original's place: GD-1.0.1 RL-22,
// unreachable, R-1), PATH over the path, FILE over its 21 bytes with the first file or "NEW",
// the list in the normal font, chained list, slider, PATH, FILE, buttons (TA-1.0.1.7 §4.5).
static void filereq_controls(FilereqBox *b, int16_t x, int16_t y)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = FR_SLIDER_MAX;
    b->slider_rec.knob_start = 0;
    b->scale.page = FR_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, b->count, &b->slider_rec);
    b->slider.id = FR_ID_SLIDER;
    b->slider.type = FR_TYPE_SLIDER;
    b->slider.x = filereq_add(x, FR_SLIDER_X);
    b->slider.y = filereq_add(y, FR_CONTROL_Y);
    b->slider.w = FR_SLIDER_W;
    b->slider.h = FR_CONTROL_H;
    b->slider.color = filereq_add(g_gui_color_face, 2);
    b->slider.flags |= FR_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    b->buttons = btn_load(str_filereq_btn);
    if (b->buttons == NULL) {
        error_exit(FR_ERROR_BTN);
    }
    for (GADGET *g = b->buttons; g != NULL; g = g->next) {
        g->x = filereq_add(g->x, filereq_add(x, FR_BUTTON_OFF));
        g->y = filereq_add(g->y, filereq_add(y, FR_BUTTON_OFF));
    }

    b->path_in.id = FR_ID_PATH;
    b->path_in.type = FR_TYPE_INPUT;
    b->path_in.x = filereq_add(x, FR_FIELD_X);
    b->path_in.y = filereq_add(y, FR_PATH_Y);
    b->path_in.flags |= FR_REDRAW;
    b->path_in.w = FR_FIELD_W;
    b->path_in.h = FR_FIELD_H;
    b->path_in.color = g_gui_color_face;
    b->path_rec.scroll = 0;
    b->path_rec.cursor = 0;
    b->path_rec.maxlen = FR_PATH_MAXLEN;
    b->path_rec.color = FR_INPUT_COLOR;
    b->path_rec.cursor_color[0] = FR_INPUT_CURSOR;
    b->path_rec.cursor_color[1] = FR_INPUT_CURSOR_OVERWRITE;
    b->path_rec.unknown_c = FR_INPUT_UNKNOWN_C;
    b->path_rec.buf = b->path;
    b->path_in.data = &b->path_rec;

    b->file_in.id = FR_ID_FILE;
    b->file_in.type = FR_TYPE_INPUT;
    b->file_in.x = filereq_add(x, FR_FIELD_X);
    b->file_in.y = filereq_add(y, FR_FILE_Y);
    b->file_in.flags |= FR_REDRAW;
    b->file_in.w = FR_FIELD_W;
    b->file_in.h = FR_FIELD_H;
    b->file_in.color = g_gui_color_face;
    b->file_rec.scroll = 0;
    b->file_rec.cursor = 0;
    b->file_rec.maxlen = FR_FILE_MAXLEN;
    b->file_rec.color = FR_INPUT_COLOR;
    b->file_rec.cursor_color[0] = FR_INPUT_CURSOR;
    b->file_rec.cursor_color[1] = FR_INPUT_CURSOR_OVERWRITE;
    b->file_rec.unknown_c = FR_INPUT_UNKNOWN_C;
    int16_t i = 0;
    while (i < b->count && b->kinds[i] == 0) { // the count first: R-7
        i++;
    }
    snprintf(b->file, sizeof b->file, "%s", i < b->count ? b->names[i] : str_filereq_new);
    b->file_rec.buf = b->file;
    b->file_in.data = &b->file_rec;

    b->list_rec.color = FR_LIST_COLOR;
    b->list_rec.color_marked = FR_LIST_MARKED;
    b->list_rec.color_current = FR_LIST_CURRENT;
    b->list_rec.color_current_marked = FR_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = FR_LIST_BAR;
    b->list_rec.font = FR_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = filereq_add((int16_t)g_font->height, 2);
    b->list_rec.current = 0;
    b->list_rec.top = 0;
    b->list_rec.marks = &b->chosen;
    b->list_rec.count = b->count;
    b->list_rec.items = b->names;
    b->list.id = FR_ID_LIST;
    b->list.type = FR_TYPE_LIST;
    b->list.x = filereq_add(x, FR_LIST_X);
    b->list.y = filereq_add(y, FR_CONTROL_Y);
    b->list.w = FR_LIST_W;
    b->list.h = FR_CONTROL_H;
    b->list.flags = 0;
    b->list.color = g_gui_color_face;
    b->list.data = &b->list_rec;

    b->list.next = &b->slider;
    b->slider.next = &b->path_in;
    b->path_in.next = &b->file_in;
    b->file_in.next = b->buttons;
}

// [DR-1.0.1 #189] D-3: the set-up in the original's order up to the controls: the keyboard to the
// BIOS, the save buffer spilled, the pixels under the box into a layer over it (161 x 141 of
// 24,000 bytes: TA-1.0.1.3 §6), the path and its rows, the drive, the panel and the title.
static void filereq_open(FilereqBox *b, const char *path, const char *title, int16_t x, int16_t y)
{
    input_flush();
    (void)kbd_set_passthrough(FR_PASSTHROUGH);
    save_buffer_push();
    mouse_hide();
    drawbuf_erase_restore();
    b->layer.pixels = g_save_buffer;
    b->layer.size = FR_SAVE_BYTES;
    (void)gfx_layer_save(x, y, filereq_add(x, FR_BOX_W), filereq_add(y, FR_BOX_H), &b->layer);
    filereq_copy(b->path, path);
    b->count = filereq_list_dir(b->path, b->names, b->kinds, b->pattern);
    if (b->path[1] == ':') {
        b->drive = (int16_t)(signed char)b->path[0];
    } else {
        b->drive = filereq_add(files_getdisk(), 'A');
    }
    GADGET panel;
    memset(&panel, 0, sizeof panel);
    panel.x = filereq_add(x, FR_PANEL_OFF);
    panel.y = filereq_add(y, FR_PANEL_OFF);
    panel.w = FR_PANEL_W;
    panel.h = FR_PANEL_H;
    RECT r = {panel.x, panel.y, filereq_add(x, FR_PANEL_X2), filereq_add(y, FR_PANEL_Y2)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    gui_draw_frame(&panel, g_gui_color_dark, g_gui_color_light, 1);
    r.x1 = filereq_add(r.x1, -FR_PANEL_OFF);
    r.y1 = filereq_add(r.y1, -FR_PANEL_OFF);
    r.x2 = filereq_add(r.x2, FR_PANEL_OFF);
    r.y2 = filereq_add(r.y2, FR_PANEL_OFF);
    drawbuf_mark_dirty(&r);
    gui_draw_title(FR_TITLE_W, filereq_add(x, FR_TITLE_X), filereq_add(y, FR_TITLE_Y), title);
}

// [DR-1.0.1 #189] D-12: the end in the original's order: the cursor erased, the dispatcher reset,
// the rows and buttons freed, the pixels back, the save buffer read back, the box marked.
static void filereq_close(FilereqBox *b, int16_t x, int16_t y)
{
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    for (int16_t i = 0; i < b->count; i++) {
        mem_free(b->names[i], NULL);
    }
    gui_controls_free(b->buttons);
    gfx_layer_restore(&b->layer);
    save_buffer_pop();
    RECT r = {x, y, filereq_add(x, FR_BOX_W), filereq_add(y, FR_BOX_H)};
    drawbuf_mark_dirty(&r);
    g_drawbuf_erase_enabled = 1;
    mouse_cursor_draw();
    (void)kbd_set_passthrough(0);
    input_flush();
}

// [DR-1.0.1 #189] D-2 to D-12 (TA-1.0.1.7 §4.5; GD-1.0.1 FL-4, RL-21): the box at (x, y), its
// loop once per tick, and the result word: 1 after OK with a file, 0 after QUIT or a refusal, and
// on ESC or a right release outside an edit whatever the last PATH commit or OK left (the kept
// quirk: SJ_decomp docs/game/sf3-disk.md "Quirks"). The event and the result are zeroed once and
// kept across the passes, which no read can tell from the original's unset words (crew_select's
// rule).
// Original: SF3 filereq_run (OVL16:07F9)
int16_t filereq_run(char *path, const char *pattern, const char *title, uint16_t flags, int16_t x,
                    int16_t y)
{
    SJ_TRACE_FN();
    FilereqBox box;
    memset(&box, 0, sizeof box);
    FilereqBox *b = &box;
    b->pattern = pattern;
    filereq_open(b, path, title, x, y);
    filereq_controls(b, x, y);
    gui_draw_controls(&b->list);
    mouse_show();
    screen_update_end();
    filereq_reset(b);

    int32_t last = 0; // [DR-1.0.1 #275] a row (CP_275 D-16)
    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if ((code == FR_KEY_ESC || b->ev.type == FR_EV_RIGHT_RELEASE) &&
                (g_gui_state & FR_HAS_KEYBOARD) == 0) {
                break; // straight to the end, without this pass's screen_update_end
            }
        }
        if (code != 0 || g_gui_state != 0) {
            while (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
                if (filereq_branch(b, path, flags) == FR_LEAVE) {
                    break;
                }
            }
            if ((uint16_t)b->res.id != FR_ID_SLIDER && b->list_rec.current != last) {
                gui_slider_sync(&b->scale, &b->slider, &b->list);
            }
            last = b->list_rec.current;
        }
        screen_update_end();
    }
    filereq_close(b, x, y);
    return b->result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
