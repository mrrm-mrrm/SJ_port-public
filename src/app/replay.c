// [DR-1.0.1 #46] [DR-1.0.1 #61] The replay mode (TA-1.0.1.1 §4.9, clarified 2026-11-04, AD-12,
// AD-13; TA-1.0.1 §4.11, AD-19; coding plan CP_46 D-2, D-4 to D-8): the command line, the setup,
// the run on virtual time with its observer (keys, shots, collects, end), the module switch with
// its sync, the three finishes and replay.json. #61 (TA-1.0.1.2 §4.5.3, AD-12; coding plan CP_61
// D-1 to D-4): the stores at step 4 and each collect's hand-off part. [DR-1.0.1 #184] TA-1.0.1.7
// §4.8 (coding plan CP_184 D-9 to D-11): the take-in of the original's saves at step 4 and the
// collect's giving out of the port's files ([DR-1.0.1 #173] with the file's ECHP section: CP_173
// D-9). Built only with SJPORT_REPLAY (msvc-debug). Port-only
// code: no original function. [DR-1.0.1 #201] TA-1.0.1.1 §4.9 as amended 2026-11-28 (coding plan
// CP_201 D-7 to D-10): the frames line's retraces per present, the wait lines through the trace's
// entry hook (SJPORT_TRACE), the flushes that removed keys, each shot's presents.tsv row, and
// replay.json's waits and flushes. [DR-1.0.1 #377] TA-1.0.1.12 §5 step 5 (coding plan CP_377 D-7):
// the finish's last audio_sync.
#include "replay.h"
#include "replay_script.h"

#include "app/app.h"
#include "audio/audio.h" // [DR-1.0.1 #377] audio_sync
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/input/input.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "game/world/world.h"
#include "host/host.h"
#include "persist/persist.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

enum {
    REPLAY_SCREEN_BYTES = 64000, /* host_screen() */
    REPLAY_DAC_BYTES = 768,      /* host_dac() */
    REPLAY_ERROR_KEEP = 4095,    /* app_test_replay_error's copy (D-9) */
    REPLAY_SETUP_ERROR = 3       /* TA-1.0.1.1 §4.9's exit code for a setup error */
};

// The finish's kind: replay.json's "end".
typedef enum ReplayEnd { REPLAY_END_END, REPLAY_END_QUIT, REPLAY_END_FATAL } ReplayEnd;

// A shot's or a collect's record; name points into the script's lines or is "after".
typedef struct ReplayRecord {
    const char *name;
    uint32_t tick;
    bool ok;
} ReplayRecord;

// A module switch's record (D-6).
typedef struct ReplaySwitch {
    size_t n;
    ModuleId module;
    uint32_t tick;
    bool synced; /* the script has sync n */
    uint32_t sync;
} ReplaySwitch;

// [DR-1.0.1 #201] D-8: a wait taken: its line's n and function (into the script), the tick at the
// entry before time moved, the line's tick.
typedef struct ReplayWaitRecord {
    uint32_t n;
    const char *function;
    uint32_t tick;
    uint32_t to;
} ReplayWaitRecord;

// [DR-1.0.1 #201] D-9: a flush that removed keys.
typedef struct ReplayFlush {
    uint32_t tick;
    uint16_t keys;
} ReplayFlush;

// The run's state, active from virtual time's start to the finish; the observer and the switch do
// nothing while it is inactive, before a replay and after it.
static bool replay_active;
static const char *replay_out;
static const char *replay_data;
static ReplayScript replay_script;
static size_t replay_next_line; /* the first at or end line not yet handled */
static size_t replay_next_sync; /* the first sync whose n is not below the next switch's */
static ReplayRecord *replay_shots;
static size_t replay_shot_count;
static ReplayRecord *replay_collects;
static size_t replay_collect_count;
static ReplaySwitch *replay_switches;
static size_t replay_switch_count;
static size_t replay_switch_capacity;
static ReplayWaitRecord *replay_waits; /* [DR-1.0.1 #201] D-8: one per wait line, preallocated */
static size_t replay_wait_count;
static size_t replay_next_wait; /* [DR-1.0.1 #201] the first wait line not yet taken or skipped */
static ReplayFlush *replay_flushes; /* [DR-1.0.1 #201] D-9: growing */
static size_t replay_flush_count;
static size_t replay_flush_capacity;

// D-9: what the last replay_main wrote to stderr for a setup error or a failed replay.json.
static char replay_error[REPLAY_ERROR_KEEP + 1];
static size_t replay_error_len;

// ------------------------------------------------------------------------------------ helpers

// v in decimal, unpadded, into out (20 bytes); its length.
static size_t replay_decimal(uint64_t v, char out[20])
{
    char reversed[20];
    size_t n = 0;
    do {
        reversed[n++] = (char)('0' + (int)(v % 10u));
        v /= 10u;
    } while (v != 0);
    for (size_t i = 0; i < n; i++) {
        out[i] = reversed[n - 1 - i];
    }
    return n;
}

// Bytes to stderr and to the copy app_test_replay_error gives.
static void replay_put(const char *bytes, size_t len)
{
    if (len == 0) {
        return;
    }
    fwrite(bytes, 1, len, stderr);
    size_t room = REPLAY_ERROR_KEEP - replay_error_len;
    size_t keep = len < room ? len : room;
    memcpy(replay_error + replay_error_len, bytes, keep);
    replay_error_len += keep;
    replay_error[replay_error_len] = '\0';
}

static void replay_puts(const char *text) { replay_put(text, strlen(text)); }

static void replay_put_line_end(void)
{
    replay_puts("\n");
    fflush(stderr);
}

// a, b, c and d joined at their exact length (a NULL part is empty); NULL when the memory cannot
// be had. Free with free.
static char *replay_path(const char *a, const char *b, const char *c, const char *d)
{
    const char *parts[4] = {a, b, c, d};
    size_t lens[4];
    size_t total = 0;
    for (int i = 0; i < 4; i++) {
        lens[i] = parts[i] != NULL ? strlen(parts[i]) : 0;
        total += lens[i];
    }
    char *path = malloc(total + 1);
    if (path == NULL) {
        return NULL;
    }
    size_t at = 0;
    for (int i = 0; i < 4; i++) {
        if (lens[i] > 0) {
            memcpy(path + at, parts[i], lens[i]);
            at += lens[i];
        }
    }
    path[at] = '\0';
    return path;
}

// ---------------------------------------------------------------------------- the command line

// D-2: the four options, in the order of the missing-option check.
enum { REPLAY_OPT_SCRIPT, REPLAY_OPT_INSTALL, REPLAY_OPT_DATA, REPLAY_OPT_OUT, REPLAY_OPTS };
static const char *const replay_option_names[REPLAY_OPTS] = {"--replay", "--install", "--data",
                                                             "--out"};

// The problem's line is written; the usage follows it.
static bool replay_usage(void)
{
    replay_puts("usage: sjport --replay <script> --install <dir> --data <dir> --out <dir>\n");
    fflush(stderr);
    return false;
}

// "replay: <option> <what>", then the usage.
static bool replay_option_problem(int option, const char *what)
{
    replay_puts("replay: ");
    replay_puts(replay_option_names[option]);
    replay_puts(what);
    replay_put_line_end();
    return replay_usage();
}

// D-2: from argv[1], left to right, each option taking the next argument whatever it is; the first
// problem met is reported, before anything is touched.
static bool replay_arguments(int argc, char **argv, const char *values[REPLAY_OPTS])
{
    for (int k = 0; k < REPLAY_OPTS; k++) {
        values[k] = NULL;
    }
    for (int i = 1; argv != NULL && i < argc; i++) {
        const char *arg = argv[i] != NULL ? argv[i] : "";
        int option = -1;
        for (int k = 0; k < REPLAY_OPTS; k++) {
            if (strcmp(arg, replay_option_names[k]) == 0) {
                option = k;
            }
        }
        if (option < 0) {
            replay_puts("replay: unknown argument ");
            replay_puts(arg);
            replay_put_line_end();
            return replay_usage();
        }
        if (i + 1 >= argc) {
            return replay_option_problem(option, " needs a value");
        }
        if (values[option] != NULL) {
            return replay_option_problem(option, " given twice");
        }
        const char *value = argv[++i] != NULL ? argv[i] : "";
        // N2: an empty --out would put the trace files at the drive's root.
        if (value[0] == '\0') {
            return replay_option_problem(option, " is empty");
        }
        values[option] = value;
    }
    for (int k = 0; k < REPLAY_OPTS; k++) {
        if (values[k] == NULL) {
            return replay_option_problem(k, " is missing");
        }
    }
    return true;
}

// D-3: "replay: <script>:<line>: <text>", "replay: <script>: no start line" or
// "replay: out of memory".
static void replay_script_problem(const char *script, const ReplayScriptError *err)
{
    if (err->problem == REPLAY_SCRIPT_NO_MEMORY) {
        replay_puts("replay: out of memory");
        replay_put_line_end();
        return;
    }
    replay_puts("replay: ");
    replay_puts(script);
    if (err->line > 0) {
        char digits[20];
        replay_puts(":");
        replay_put(digits, replay_decimal(err->line, digits));
    }
    replay_puts(": ");
    const char *before = "";
    const char *after = "";
    replay_script_message(err->problem, &before, &after);
    replay_puts(before);
    if (err->field != NULL) {
        replay_put(err->field, err->field_len);
    }
    replay_puts(after);
    replay_put_line_end();
}

// ------------------------------------------------------------------------------ replay.json (D-8)

// A measuring pass (buf NULL) counts the bytes; the writing pass fills buf.
typedef struct ReplayJson {
    char *buf;
    size_t len;
} ReplayJson;

static void replay_json_put(ReplayJson *j, const char *bytes, size_t n)
{
    if (j->buf != NULL) {
        memcpy(j->buf + j->len, bytes, n);
    }
    j->len += n;
}

static void replay_json_text(ReplayJson *j, const char *text)
{
    replay_json_put(j, text, strlen(text));
}

static void replay_json_unsigned(ReplayJson *j, uint64_t v)
{
    char digits[20];
    replay_json_put(j, digits, replay_decimal(v, digits));
}

static void replay_json_int(ReplayJson *j, int v)
{
    if (v < 0) {
        replay_json_text(j, "-");
        replay_json_unsigned(j, (uint64_t)(-(int64_t)v));
    } else {
        replay_json_unsigned(j, (uint64_t)v);
    }
}

// Bytes 20h-7Eh other than " and \ stay, " and \ get a \ before them, every other byte (tested as
// unsigned char) is \u00 and two upper-case hex digits.
static void replay_json_string(ReplayJson *j, const char *text)
{
    static const char hex[] = "0123456789ABCDEF";
    replay_json_text(j, "\"");
    for (const unsigned char *p = (const unsigned char *)text; *p != 0; p++) {
        if (*p == '"' || *p == '\\') {
            char escaped[2] = {'\\', (char)*p};
            replay_json_put(j, escaped, sizeof escaped);
        } else if (*p >= 0x20 && *p <= 0x7E) {
            char plain = (char)*p;
            replay_json_put(j, &plain, 1);
        } else {
            char escaped[6] = {'\\', 'u', '0', '0', hex[*p >> 4], hex[*p & 0x0F]};
            replay_json_put(j, escaped, sizeof escaped);
        }
    }
    replay_json_text(j, "\"");
}

static const char *replay_module_name(ModuleId module)
{
    switch (module) {
    case MODULE_SJ:
        return "SJ";
    case MODULE_SF3:
        return "SF3";
    case MODULE_OTC:
        return "OTC";
    default:
        return "";
    }
}

// The box treats any kind other than the first two as FATAL_PORT (TA-1.0.1.1 §4.2).
static const char *replay_fatal_kind(FatalKind kind)
{
    switch (kind) {
    case FATAL_ERROR_CODE:
        return "error_code";
    case FATAL_FILE:
        return "file";
    default:
        return "port";
    }
}

static void replay_json_records(ReplayJson *j, const char *key, const ReplayRecord *records,
                                size_t count)
{
    replay_json_text(j, ",\"");
    replay_json_text(j, key);
    replay_json_text(j, "\":[");
    for (size_t i = 0; i < count; i++) {
        replay_json_text(j, i > 0 ? ",{\"name\":" : "{\"name\":");
        replay_json_string(j, records[i].name);
        replay_json_text(j, ",\"tick\":");
        replay_json_unsigned(j, records[i].tick);
        replay_json_text(j, records[i].ok ? ",\"ok\":true}" : ",\"ok\":false}");
    }
    replay_json_text(j, "]");
}

// D-8: one line without spaces, then LF, the keys in their order.
static void replay_json(ReplayJson *j, ReplayEnd end, uint32_t tick, int exit_code)
{
    static const char *const ends[] = {"end", "quit", "fatal"};
    replay_json_text(j, "{\"end\":\"");
    replay_json_text(j, ends[end]);
    replay_json_text(j, "\",\"tick\":");
    replay_json_unsigned(j, tick);
    replay_json_text(j, ",\"exit_code\":");
    replay_json_int(j, exit_code);
    replay_json_text(j, ",\"fatal\":");
    const ProcFatal *fatal = end == REPLAY_END_FATAL ? proc_last_fatal() : NULL;
    if (fatal == NULL) {
        replay_json_text(j, "null");
    } else {
        replay_json_text(j, "{\"kind\":\"");
        replay_json_text(j, replay_fatal_kind(fatal->kind));
        replay_json_text(j, "\",\"code\":");
        replay_json_unsigned(j, fatal->code);
        replay_json_text(j, ",\"what\":");
        replay_json_string(j, fatal->what);
        replay_json_text(j, "}");
    }
    replay_json_text(j, ",\"switches\":[");
    for (size_t i = 0; i < replay_switch_count; i++) {
        const ReplaySwitch *s = &replay_switches[i];
        replay_json_text(j, i > 0 ? ",{\"n\":" : "{\"n\":");
        replay_json_unsigned(j, s->n);
        replay_json_text(j, ",\"module\":\"");
        replay_json_text(j, replay_module_name(s->module));
        replay_json_text(j, "\",\"tick\":");
        replay_json_unsigned(j, s->tick);
        replay_json_text(j, ",\"sync\":");
        if (s->synced) {
            replay_json_unsigned(j, s->sync);
        } else {
            replay_json_text(j, "null");
        }
        replay_json_text(j, "}");
    }
    replay_json_text(j, "]");
    // [DR-1.0.1 #201] D-10: waits, then flushes, both always present.
    replay_json_text(j, ",\"waits\":[");
    for (size_t i = 0; i < replay_wait_count; i++) {
        const ReplayWaitRecord *w = &replay_waits[i];
        replay_json_text(j, i > 0 ? ",{\"n\":" : "{\"n\":");
        replay_json_unsigned(j, w->n);
        replay_json_text(j, ",\"function\":");
        replay_json_string(j, w->function);
        replay_json_text(j, ",\"tick\":");
        replay_json_unsigned(j, w->tick);
        replay_json_text(j, ",\"to\":");
        replay_json_unsigned(j, w->to);
        replay_json_text(j, "}");
    }
    replay_json_text(j, "],\"flushes\":[");
    for (size_t i = 0; i < replay_flush_count; i++) {
        replay_json_text(j, i > 0 ? ",{\"tick\":" : "{\"tick\":");
        replay_json_unsigned(j, replay_flushes[i].tick);
        replay_json_text(j, ",\"keys\":");
        replay_json_unsigned(j, replay_flushes[i].keys);
        replay_json_text(j, "}");
    }
    replay_json_text(j, "]");
    replay_json_records(j, "shots", replay_shots, replay_shot_count);
    replay_json_records(j, "collects", replay_collects, replay_collect_count);
    replay_json_text(j, "}\n");
}

// D-7 step 4: built in a buffer measured first; a failure is reported and leaves the exit code.
static void replay_write_json(ReplayEnd end, uint32_t tick, int exit_code)
{
    ReplayJson measure = {NULL, 0};
    replay_json(&measure, end, tick, exit_code);
    char *path = replay_path(replay_out, "/replay.json", NULL, NULL);
    ReplayJson json = {malloc(measure.len), 0};
    bool written = false;
    if (path != NULL && json.buf != NULL) {
        replay_json(&json, end, tick, exit_code);
        written = json.len == measure.len && host_save_file(path, json.buf, json.len);
    }
    if (!written) {
        replay_puts("replay: cannot write ");
        replay_puts(replay_out);
        replay_puts("/replay.json");
        replay_put_line_end();
    }
    free(json.buf);
    free(path);
}

// ------------------------------------------------------------------------- shots and collects

// D-5: shots/<name>.png, .idx and .pal, all three attempted; ok when all three were written.
static void replay_shot(const char *name, uint32_t tick)
{
#ifdef SJPORT_TRACE
    trace_shot(name); // [DR-1.0.1 #201] D-2: presents.tsv's shot row, inside a run only
#endif
    char *png = replay_path(replay_out, "/shots/", name, ".png");
    char *idx = replay_path(replay_out, "/shots/", name, ".idx");
    char *pal = replay_path(replay_out, "/shots/", name, ".pal");
    bool png_ok = png != NULL && host_save_shot(png);
    bool idx_ok = idx != NULL && host_save_file(idx, host_screen(), REPLAY_SCREEN_BYTES);
    bool pal_ok = pal != NULL && host_save_file(pal, host_dac(), REPLAY_DAC_BYTES);
    free(png);
    free(idx);
    free(pal);
    // The records were allocated for every shot line, each handled once.
    if (replay_shot_count < replay_script.shot_count) {
        replay_shots[replay_shot_count++] = (ReplayRecord){name, tick, png_ok && idx_ok && pal_ok};
    }
}

// [DR-1.0.1 #184] The collect's pass, below with the take-in (CP_184 D-10).
static bool replay_saves_out(const char *folder);

// D-5: <data>/save and <data>/current to collect/<name>/, both attempted; ok when both copied.
// [DR-1.0.1 #61] (TA-1.0.1.2 §4.5.3, CP_61 D-4) Then the hand-off store to collect/<name>/handoff,
// always attempted, the folder made even for an empty store; ok when all three parts are.
static void replay_collect(const char *name, uint32_t tick)
{
    char *save_from = replay_path(replay_data, "/save", NULL, NULL);
    char *save_to = replay_path(replay_out, "/collect/", name, "/save");
    char *current_from = replay_path(replay_data, "/current", NULL, NULL);
    char *current_to = replay_path(replay_out, "/collect/", name, "/current");
    char *handoff_to = replay_path(replay_out, "/collect/", name, "/handoff"); // [DR-1.0.1 #61]
    bool save_ok = save_from != NULL && save_to != NULL && host_copy_tree(save_from, save_to);
    bool current_ok =
        current_from != NULL && current_to != NULL && host_copy_tree(current_from, current_to);
    bool handoff_ok = handoff_to != NULL && files_handoff_export(handoff_to); // [DR-1.0.1 #61]
    // [DR-1.0.1 #184] TA-1.0.1.7 §4.8 (CP_184 D-10): the port's files in both copies given out as
    // the original's three files; a file that cannot be makes the collect not ok.
    bool files_ok = save_to != NULL && replay_saves_out(save_to);
    files_ok = handoff_to != NULL && replay_saves_out(handoff_to) && files_ok;
    free(save_from);
    free(save_to);
    free(current_from);
    free(current_to);
    free(handoff_to);
    // The records were allocated for every collect line and after, each handled once.
    if (replay_collect_count <= replay_script.collect_count) {
        replay_collects[replay_collect_count++] =
            (ReplayRecord){name, tick, save_ok && current_ok && handoff_ok && files_ok}; // #184
    }
}

// ------------------------------------------------------------------------- the saves' passes

// [DR-1.0.1 #184] TA-1.0.1.7 §4.8 (coding plan CP_184 D-9 to D-11): the original's saves in the
// replay's folders become the port's files at the start, and the port's files in each collect go
// back to the original's three files. They work on host folders (TA-1.0.1.7 AD-1).

_Static_assert(OWNER_NONE == 0, "CP_184 D-9: a zeroed WorldOwners holds OWNER_NONE");

// One entry of a listed folder: the host's name, its ASCII upper case, and whether it is a folder.
typedef struct ReplayEntry {
    char *name;
    char *upper;
    bool folder;
} ReplayEntry;

// A folder's files and folders, sorted by upper case (D-9).
typedef struct ReplayListing {
    ReplayEntry *items;
    size_t count;
    size_t cap;
    bool failed;
} ReplayListing;

static const char *const replay_save_exts[3] = {".GSF", ".PTY", ".SFI"};
static const char replay_file_ext[] = "_save.sav";
static const char replay_file_upper[] = "_SAVE.SAV";

// A copy of text, ASCII a-z upper-cased; NULL when the memory cannot be had.
static char *replay_upper(const char *text, size_t len)
{
    char *up = malloc(len + 1);
    if (up == NULL) {
        return NULL;
    }
    for (size_t i = 0; i < len; i++) {
        char c = text[i];
        up[i] = c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
    }
    up[len] = '\0';
    return up;
}

static bool replay_list_visit(const char *name, HostPathKind kind, void *ctx)
{
    ReplayListing *l = ctx;
    if (kind != HOST_PATH_FILE && kind != HOST_PATH_FOLDER) {
        return true;
    }
    if (l->count == l->cap) {
        size_t cap = l->cap == 0 ? 16 : l->cap * 2;
        ReplayEntry *grown = realloc(l->items, cap * sizeof *grown);
        if (grown == NULL) {
            l->failed = true;
            return false;
        }
        l->items = grown;
        l->cap = cap;
    }
    size_t len = strlen(name);
    char *copy = replay_path(name, NULL, NULL, NULL);
    char *upper = replay_upper(name, len);
    if (copy == NULL || upper == NULL) {
        free(copy);
        free(upper);
        l->failed = true;
        return false;
    }
    l->items[l->count++] = (ReplayEntry){copy, upper, kind == HOST_PATH_FOLDER};
    return true;
}

static void replay_list_free(ReplayListing *l)
{
    for (size_t i = 0; i < l->count; i++) {
        free(l->items[i].name);
        free(l->items[i].upper);
    }
    free(l->items);
    memset(l, 0, sizeof *l);
}

static int replay_entry_cmp(const void *a, const void *b)
{
    return strcmp(((const ReplayEntry *)a)->upper, ((const ReplayEntry *)b)->upper);
}

static int replay_name_cmp(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

// The folder's entries sorted by their upper-cased names; false, nothing held, when it cannot be
// listed or the memory cannot be had.
static bool replay_list(const char *folder, ReplayListing *l)
{
    memset(l, 0, sizeof *l);
    if (!host_list_folder(folder, replay_list_visit, l) || l->failed) {
        replay_list_free(l);
        return false;
    }
    if (l->count > 1) {
        qsort(l->items, l->count, sizeof *l->items, replay_entry_cmp);
    }
    return true;
}

// The length of NAME when upper is NAME and suffix with NAME not empty (D-11); 0 otherwise.
static size_t replay_base_len(const char *upper, const char *suffix)
{
    size_t n = strlen(upper);
    size_t k = strlen(suffix);
    return n > k && strcmp(upper + n - k, suffix) == 0 ? n - k : 0;
}

// The file entry whose upper-cased name is the n bytes of base and then suffix; NULL when none.
static const ReplayEntry *replay_find(const ReplayListing *l, const char *base, size_t n,
                                      const char *suffix)
{
    for (size_t i = 0; i < l->count; i++) {
        const ReplayEntry *e = &l->items[i];
        if (!e->folder && replay_base_len(e->upper, suffix) == n &&
            memcmp(e->upper, base, n) == 0) {
            return e;
        }
    }
    return NULL;
}

// "replay: <what> <a><b><c>" on stderr; false.
static bool replay_save_problem(const char *what, const char *a, const char *b, const char *c)
{
    replay_puts("replay: ");
    replay_puts(what);
    replay_puts(a);
    replay_puts(b);
    replay_puts(c != NULL ? c : "");
    replay_put_line_end();
    return false;
}

// D-9: one original save NAME of the folder taken in: its three files read whole, built into the
// port's file with every owner OWNER_NONE [DR-1.0.1 #173] and every ECHP entry 0 (TA-1.0.1.7 §4.8;
// CP_173 D-9), written as <folder>/<NAME>_save.sav, then removed.
static bool replay_save_in(const char *folder, const ReplayListing *l, const char *name)
{
    static const int16_t zero_crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0}; // [DR-1.0.1 #173]
    size_t n = strlen(name);
    const ReplayEntry *parts[3];
    for (int k = 0; k < 3; k++) {
        parts[k] = replay_find(l, name, n, replay_save_exts[k]);
        if (parts[k] == NULL) {
            return replay_save_problem("incomplete save ", folder, "/", name);
        }
    }
    void *bytes[3] = {NULL, NULL, NULL};
    size_t sizes[3] = {0, 0, 0};
    bool read = true;
    for (int k = 0; k < 3; k++) {
        char *path = replay_path(folder, "/", parts[k]->name, NULL);
        bytes[k] = path != NULL ? host_load_file(path, &sizes[k]) : NULL;
        read = read && bytes[k] != NULL && sizes[k] <= UINT32_MAX;
        free(path);
    }
    uint8_t *file = NULL;
    uint32_t size = 0;
    if (read) {
        PersistSections in = {.gsf = bytes[0],
                              .pty = bytes[1],
                              .sfi = bytes[2],
                              .gsf_size = (uint32_t)sizes[0],
                              .pty_size = (uint32_t)sizes[1],
                              .sfi_size = (uint32_t)sizes[2]};
        WorldOwners owners;
        memset(&owners, 0, sizeof owners);
        file = persist_file_build(&in, &owners, zero_crew_hp, &size);
    }
    for (int k = 0; k < 3; k++) {
        host_free(bytes[k]);
    }
    if (file == NULL) {
        return replay_save_problem("unreadable save ", folder, "/", name);
    }
    char *out = replay_path(folder, "/", name, replay_file_ext);
    bool ok = out != NULL && host_save_file(out, file, size);
    free(file);
    if (!ok) {
        replay_save_problem("cannot write ", out != NULL ? out : folder, "", NULL);
        free(out);
        return false;
    }
    free(out);
    for (int k = 0; k < 3; k++) {
        char *path = replay_path(folder, "/", parts[k]->name, NULL);
        bool removed = path != NULL && host_remove(path);
        if (!removed) {
            replay_save_problem("cannot remove ", path != NULL ? path : folder, "", NULL);
            free(path);
            return false;
        }
        free(path);
    }
    return true;
}

// D-9: the NAMEs of the folder's original saves, sorted and each once, into *names (malloc's);
// false when the memory cannot be had.
static bool replay_save_names(const ReplayListing *l, char ***names, size_t *count)
{
    *names = NULL;
    *count = 0;
    char **list = malloc((l->count > 0 ? l->count : 1) * sizeof *list);
    if (list == NULL) {
        return false;
    }
    size_t c = 0;
    for (size_t i = 0; i < l->count; i++) {
        const ReplayEntry *e = &l->items[i];
        for (int k = 0; !e->folder && k < 3; k++) {
            size_t n = replay_base_len(e->upper, replay_save_exts[k]);
            if (n > 0) {
                list[c] = replay_upper(e->upper, n);
                if (list[c] == NULL) {
                    for (size_t j = 0; j < c; j++) {
                        free(list[j]);
                    }
                    free(list);
                    return false;
                }
                c++;
                break; // a name ends in one extension: one NAME per entry at most
            }
        }
    }
    if (c > 1) {
        qsort(list, c, sizeof *list, replay_name_cmp);
    }
    *names = list;
    *count = c;
    return true;
}

// D-9: a listed folder's saves taken in, then its sub-folders in order, recursively.
static bool replay_saves_in_folder(const char *folder)
{
    ReplayListing l;
    if (!replay_list(folder, &l)) {
        return replay_save_problem("cannot read ", folder, "", NULL);
    }
    char **names = NULL;
    size_t count = 0;
    bool ok = replay_save_names(&l, &names, &count);
    if (!ok) {
        replay_save_problem("out of memory", "", "", NULL);
    }
    for (size_t i = 0; i < count; i++) {
        bool repeat = i > 0 && strcmp(names[i], names[i - 1]) == 0;
        if (ok && !repeat) {
            ok = replay_save_in(folder, &l, names[i]);
        }
    }
    for (size_t i = 0; i < count; i++) {
        free(names[i]);
    }
    free(names);
    for (size_t i = 0; ok && i < l.count; i++) {
        if (l.items[i].folder) {
            char *sub = replay_path(folder, "/", l.items[i].name, NULL);
            ok = sub != NULL ? replay_saves_in_folder(sub)
                             : replay_save_problem("out of memory", "", "", NULL);
            free(sub);
        }
    }
    replay_list_free(&l);
    return ok;
}

// D-9: a folder that is not one takes nothing in.
static bool replay_saves_in(const char *folder)
{
    return host_path_kind(folder, NULL) != HOST_PATH_FOLDER || replay_saves_in_folder(folder);
}

// D-10: one port's file given out as <NAME>.GSF, .PTY and .SFI beside it, then removed; false,
// the file left, when it cannot be read or a part cannot be written. [DR-1.0.1 #173] OWNR and
// ECHP are not given out: the check decodes them into scratch it never reads (TA-1.0.1.7 §4.8;
// CP_173 D-9).
static bool replay_save_out(const char *folder, const ReplayEntry *e, size_t n)
{
    char *path = replay_path(folder, "/", e->name, NULL);
    size_t size = 0;
    void *bytes = path != NULL ? host_load_file(path, &size) : NULL;
    PersistSections s;
    memset(&s, 0, sizeof s);
    WorldOwners owners;
    int16_t crew_hp[WORLD_ENEMY_CREW_HP_SLOTS] = {0}; // [DR-1.0.1 #173]
    bool ok = bytes != NULL && size <= UINT32_MAX &&
              persist_file_sections(bytes, (uint32_t)size, &s, &owners, crew_hp);
    const uint8_t *spans[3] = {s.gsf, s.pty, s.sfi};
    uint32_t lens[3] = {s.gsf_size, s.pty_size, s.sfi_size};
    char *name = replay_upper(e->upper, n);
    ok = ok && name != NULL;
    int written = 0;
    for (int k = 0; ok && k < 3; k++) {
        char *part = replay_path(folder, "/", name, replay_save_exts[k]);
        ok = part != NULL && host_save_file(part, spans[k], lens[k]);
        if (ok) {
            written++;
        } else if (part != NULL) {
            host_remove(part); // a half-written part
        }
        free(part);
    }
    for (int k = 0; !ok && k < written; k++) {
        char *part = replay_path(folder, "/", name, replay_save_exts[k]);
        if (part != NULL) {
            host_remove(part);
        }
        free(part);
    }
    host_free(bytes);
    if (ok) {
        ok = host_remove(path);
    } else {
        host_log("replay: cannot give out the save %s", path != NULL ? path : folder);
    }
    free(name);
    free(path);
    return ok;
}

// D-10: a folder's port files given out, then its sub-folders in order, recursively; every file is
// tried, false when any one failed. A missing folder is true.
static bool replay_saves_out(const char *folder)
{
    if (host_path_kind(folder, NULL) != HOST_PATH_FOLDER) {
        return true;
    }
    ReplayListing l;
    if (!replay_list(folder, &l)) {
        return false;
    }
    bool ok = true;
    for (size_t i = 0; i < l.count; i++) {
        const ReplayEntry *e = &l.items[i];
        size_t n = e->folder ? 0 : replay_base_len(e->upper, replay_file_upper);
        if (n > 0) {
            ok = replay_save_out(folder, e, n) && ok;
        }
    }
    for (size_t i = 0; i < l.count; i++) {
        if (l.items[i].folder) {
            char *sub = replay_path(folder, "/", l.items[i].name, NULL);
            ok = sub != NULL && replay_saves_out(sub) && ok;
            free(sub);
        }
    }
    replay_list_free(&l);
    return ok;
}

// --------------------------------------------------------------------------------- the finish

// D-7 (at end; after app_dispatch returns): the tick, the collect after, the trace files (their
// result ignored: missing files are the driver's report, TA-1.0.1.1 §4.7), replay.json, then the
// replay inert.
static void replay_finish(ReplayEnd end, int exit_code)
{
    if (!replay_active) {
        return;
    }
    uint32_t tick = bios_ticks();
    replay_collect("after", tick);
    // [DR-1.0.1 #377] TA-1.0.1.12 §5 step 5 (CP_377 D-7): the last sync, so music.tsv holds the
    // services due up to the finish; on the quit and fatal paths Mel is down and it does nothing.
    audio_sync();
#ifdef SJPORT_TRACE
    (void)trace_finish();
#endif
    replay_write_json(end, tick, exit_code);
    replay_active = false;
}

// ------------------------------------------------------------------------------- the observer

// D-5: a push the full queue refuses is dropped, as host drops real events (TA-1.0.1.1 §4.1).
static void replay_push_key(uint8_t scan, bool down)
{
    HostInput in;
    memset(&in, 0, sizeof in);
    in.kind = HOST_KEY;
    in.scan = scan;
    in.extended = false;
    in.down = down;
    if (!host_push_input(&in)) {
        host_log("replay: the input queue is full: key %02X %s dropped", scan,
                 down ? "make" : "break");
    }
}

// D-5 (AD-12): inside the wait that passes a line's tick, every at and end line not yet handled
// whose tick is at most bios_ticks(), in script order, each recorded at the handling tick. It never
// waits, calls no game code and never longjmps; end ends the process.
static void replay_observe(uint64_t now_ns, void *ctx)
{
    (void)now_ns;
    (void)ctx;
    if (!replay_active) {
        return;
    }
    uint32_t now = bios_ticks();
    while (replay_next_line < replay_script.line_count) {
        const ReplayLine *line = &replay_script.lines[replay_next_line];
        if (line->tick > now) {
            return;
        }
        replay_next_line++;
        switch (line->kind) {
        case REPLAY_KEY:
            replay_push_key(line->scan, true);
            replay_push_key(line->scan, false);
            break;
        case REPLAY_KEYDOWN:
            replay_push_key(line->scan, true);
            break;
        case REPLAY_KEYUP:
            replay_push_key(line->scan, false);
            break;
        case REPLAY_SHOT:
            replay_shot(line->name, now);
            break;
        case REPLAY_COLLECT:
            replay_collect(line->name, now);
            break;
        case REPLAY_END:
            replay_finish(REPLAY_END_END, 0);
            proc_terminate(0);
        }
    }
}

// --------------------------------------------------------------------------------- the switch

// D-6 (AD-13): virtual time moves forward to the first whole millisecond at which bios_ticks()
// reads tick, m = ceil(tick * 65,536,000 / 1,193,182) in 64-bit arithmetic, only when bios_ticks()
// is below it (never back); the advance runs the observer. [DR-1.0.1 #201] D-8: factored out of
// replay_switch for the wait lines.
static void replay_move_to(uint32_t tick)
{
    if (bios_ticks() < tick) {
        uint64_t ms = ((uint64_t)tick * 65536000u + 1193181u) / 1193182u;
        host_advance_to_ns(ms * 1000000u);
    }
}

// D-6 (AD-13): switch n is recorded before time moves, then virtual time moves forward to its
// sync's tick (replay_move_to).
void replay_switch(const ModuleRequest *request)
{
    if (!replay_active || request == NULL) {
        return;
    }
    if (replay_switch_count == replay_switch_capacity) {
        size_t capacity = replay_switch_capacity == 0 ? 8 : replay_switch_capacity * 2;
        ReplaySwitch *grown = realloc(replay_switches, capacity * sizeof *grown);
        if (grown == NULL) {
            proc_fatal(FATAL_PORT, 0, "replay_switch");
        }
        replay_switches = grown;
        replay_switch_capacity = capacity;
    }
    size_t n = replay_switch_count + 1;
    while (replay_next_sync < replay_script.sync_count &&
           replay_script.syncs[replay_next_sync].n < n) {
        replay_next_sync++;
    }
    const ReplaySync *sync =
        replay_next_sync < replay_script.sync_count && replay_script.syncs[replay_next_sync].n == n
            ? &replay_script.syncs[replay_next_sync]
            : NULL;
    replay_switches[replay_switch_count++] = (ReplaySwitch){
        n, request->module, bios_ticks(), sync != NULL, sync != NULL ? sync->tick : 0};
    if (sync != NULL) {
        replay_move_to(sync->tick); // [DR-1.0.1 #201]
    }
}

// [DR-1.0.1 #201] D-9: engine/input's flush hook while the replay is active: {bios_ticks(), keys}
// appended; a failed growth is a port fatal, as replay_switch's.
static void replay_flush(uint16_t keys)
{
    if (!replay_active) {
        return;
    }
    if (replay_flush_count == replay_flush_capacity) {
        size_t capacity = replay_flush_capacity == 0 ? 8 : replay_flush_capacity * 2;
        ReplayFlush *grown = realloc(replay_flushes, capacity * sizeof *grown);
        if (grown == NULL) {
            proc_fatal(FATAL_PORT, 0, "replay_flush");
        }
        replay_flushes = grown;
        replay_flush_capacity = capacity;
    }
    replay_flushes[replay_flush_count++] = (ReplayFlush){bios_ticks(), keys};
}

#ifdef SJPORT_TRACE
// [DR-1.0.1 #201] D-8: engine/trace's entry hook, set for a script with a wait line. The current
// run is replay_switch_count (0 for the first entry, k after switch k); waits of an earlier run are
// skipped, never recorded. The next wait is taken at the first entry of its function in its run:
// the index moves past it first (no re-entry), its record is written, then time moves forward.
static void replay_entry(const char *function)
{
    if (!replay_active || function == NULL) {
        return;
    }
    const ReplayWait *waits = replay_script.waits;
    while (replay_next_wait < replay_script.wait_count &&
           waits[replay_next_wait].n < replay_switch_count) {
        replay_next_wait++;
    }
    if (replay_next_wait >= replay_script.wait_count) {
        return;
    }
    const ReplayWait *w = &waits[replay_next_wait];
    if (w->n != replay_switch_count || strcmp(function, w->function) != 0) {
        return;
    }
    replay_next_wait++;
    // Preallocated for every wait line, each taken once.
    replay_waits[replay_wait_count++] =
        (ReplayWaitRecord){w->n, w->function, bios_ticks(), w->tick};
    replay_move_to(w->tick);
}
#endif

// ------------------------------------------------------------------------------------ the run

// Frees the records and the script; the replay is inert.
static void replay_release(void)
{
    replay_active = false;
    // [DR-1.0.1 #201] D-7 to D-9: the process back to one retrace per present, no hooks.
    drawbuf_set_present_retraces(1);
    input_set_flush_hook(NULL);
#ifdef SJPORT_TRACE
    trace_set_entry_hook(NULL);
#endif
    free(replay_shots);
    free(replay_collects);
    free(replay_switches);
    free(replay_waits);   // [DR-1.0.1 #201]
    free(replay_flushes); // [DR-1.0.1 #201]
    replay_shots = NULL;
    replay_collects = NULL;
    replay_switches = NULL;
    replay_waits = NULL;
    replay_flushes = NULL;
    replay_shot_count = 0;
    replay_collect_count = 0;
    replay_switch_count = 0;
    replay_switch_capacity = 0;
    replay_wait_count = 0;
    replay_next_wait = 0;
    replay_flush_count = 0;
    replay_flush_capacity = 0;
    replay_script_free(&replay_script);
    replay_out = NULL;
    replay_data = NULL;
}

// D-4: the folders and records, the host, virtual time at once (N1), the window, the trace, the
// tick-0 lines, the dispatch and its finish. [DR-1.0.1 #61] install: --install, for step 4.
static int replay_run(const char *install, const char *out, const char *data, ReplayScript *script,
                      const ModuleEntries *entries)
{
    char *shots = replay_path(out, "/shots", NULL, NULL);
    char *collect = replay_path(out, "/collect", NULL, NULL);
    // [DR-1.0.1 #61] CP_61 D-3: made before app_start, so that step 4 has no allocation to fail.
    char *save_place = replay_path(data, "/save", NULL, NULL);
    char *current_place = replay_path(data, "/current", NULL, NULL);
    char *handoff_from = replay_path(data, "/handoff", NULL, NULL);
    // One more collect for after; one more shot, so that a script without shots allocates too.
    ReplayRecord *shot_records = malloc((script->shot_count + 1) * sizeof *shot_records);
    ReplayRecord *collect_records = malloc((script->collect_count + 1) * sizeof *collect_records);
    // [DR-1.0.1 #201] D-8: one more wait record, as for the shots.
    ReplayWaitRecord *wait_records = malloc((script->wait_count + 1) * sizeof *wait_records);
    int code = 0;
    if (shots == NULL || collect == NULL || save_place == NULL || current_place == NULL ||
        handoff_from == NULL || shot_records == NULL || collect_records == NULL ||
        wait_records == NULL) {
        replay_puts("replay: out of memory");
        replay_put_line_end();
        code = REPLAY_SETUP_ERROR;
    }
    const char *folders[3] = {out, shots, collect};
    for (int i = 0; code == 0 && i < 3; i++) {
        if (!host_make_dirs(folders[i])) {
            replay_puts("replay: cannot create the folder ");
            replay_puts(folders[i]);
            replay_put_line_end();
            code = REPLAY_SETUP_ERROR;
        }
    }
    free(shots);
    free(collect);
    replay_script = *script;
    replay_shots = shot_records;
    replay_collects = collect_records;
    replay_waits = wait_records; // [DR-1.0.1 #201]
    if (code != 0) {
        free(save_place);
        free(current_place);
        free(handoff_from);
        replay_release();
        return code;
    }
    replay_out = out;
    replay_data = data;
    replay_next_line = 0;
    replay_next_sync = 0;
    // D-4 step 2: app_main's failure code.
    if (!app_start(true)) {
        free(save_place);
        free(current_place);
        free(handoff_from);
        replay_release();
        return 1;
    }
    // Step 3, at once (N1): nothing pumps between host_init's emptied queue and virtual time, so
    // the dummy driver's focus gain at host_show_window is dropped and engine/input's BIOS state is
    // first used in virtual time, with locks 20h (TA-1.0.1.1 §4.3).
    replay_active = true;
    host_use_virtual_time(&replay_script.clock, replay_observe, NULL);
    // [DR-1.0.1 #201] D-7 to D-9: the script's retraces per present, the flush hook, and the entry
    // hook only for a script with a wait line; replay_release undoes all three.
    drawbuf_set_present_retraces(replay_script.frames);
    input_set_flush_hook(replay_flush);
#ifdef SJPORT_TRACE
    if (replay_script.wait_count > 0) {
        trace_set_entry_hook(replay_entry);
    }
#endif
    // [DR-1.0.1 #61] Step 4: the stores (TA-1.0.1.2 §4.5.3, AD-12; CP_61 D-1 to D-3), in virtual
    // time and with no wait, so the first entry stays at tick 0. No FL-1: no installation.txt, no
    // registry, no dialog, no check, no first start. An --install that cannot be listed is not an
    // error here: it leaves an installation without files, and the first manifest open is the
    // FATAL_FILE of AD-12. Only a folder at <data>/handoff imports.
    if (!content_set_installation(install)) {
        host_log("replay: cannot list the installation %s", install);
    }
    FilesPlaces places = {save_place, current_place};
    files_set_places(&places);
    // [DR-1.0.1 #184] TA-1.0.1.7 §4.8 (CP_184 D-9): the original's saves of both folders taken in
    // before the import, with no wait; a save that cannot be is a setup error, its line written.
    bool taken = replay_saves_in(save_place) && replay_saves_in(handoff_from);
    bool imported = taken && (host_path_kind(handoff_from, NULL) != HOST_PATH_FOLDER ||
                              files_handoff_import(handoff_from));
    if (taken && !imported) {
        replay_puts("replay: cannot read ");
        replay_puts(handoff_from);
        replay_put_line_end();
    }
    free(save_place);
    free(current_place);
    free(handoff_from);
    if (!imported) {
        replay_release();
        app_stop();
        return REPLAY_SETUP_ERROR;
    }
    host_show_window();
    // Step 5, before the tick-0 lines, so that end 0 still writes the three files.
#ifdef SJPORT_TRACE
    trace_enable(out);
#endif
    // Step 6: the tick-0 lines before the first entry.
    host_advance_to_ns(0);
    // Step 7.
    code = app_dispatch(&replay_script.start, entries);
    replay_finish(proc_last_fatal() != NULL ? REPLAY_END_FATAL : REPLAY_END_QUIT, code);
    replay_release();
    app_stop();
    return code;
}

int replay_main(int argc, char **argv, const ModuleEntries *entries)
{
    replay_error_len = 0;
    replay_error[0] = '\0';
    const char *values[REPLAY_OPTS];
    if (!replay_arguments(argc, argv, values)) {
        return REPLAY_SETUP_ERROR;
    }
    const char *script_path = values[REPLAY_OPT_SCRIPT];
    size_t size = 0;
    char *text = host_load_file(script_path, &size);
    if (text == NULL) {
        replay_puts("replay: cannot read the script ");
        replay_puts(script_path);
        replay_put_line_end();
        return REPLAY_SETUP_ERROR;
    }
    ReplayScript script;
    ReplayScriptError err;
    bool parsed = replay_script_parse(text, size, &script, &err);
    if (!parsed) {
        replay_script_problem(script_path, &err);
    }
    host_free(text);
    if (!parsed) {
        return REPLAY_SETUP_ERROR;
    }
    // [DR-1.0.1 #61]
    return replay_run(values[REPLAY_OPT_INSTALL], values[REPLAY_OPT_OUT], values[REPLAY_OPT_DATA],
                      &script, entries);
}

const char *replay_last_error(void) { return replay_error; }

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
