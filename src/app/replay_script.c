// [DR-1.0.1 #46] The replay script's parser (TA-1.0.1.1 §4.9, clarified 2026-11-04; TA-1.0.1 §4.11;
// coding plan CP_46 D-3): U§4.11's commands with sync, their fields, their order and CP_46 D-3's
// messages. The meaning follows SJ_decomp tools/dosbox_trace.py (names, the clock month first) and
// tools/dosbox_ctl.py (SCANCODES 01h-53h). Built only with SJPORT_REPLAY. Port-only code: no
// original function.
// [DR-1.0.1 #201] The frames and wait lines, their fields, places and messages (TA-1.0.1.1 §4.9 as
// amended 2026-11-28; coding plan CP_201 D-6).
#include "replay_script.h"

#include <stdlib.h>
#include <string.h>

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// A line has at most five fields that matter (start OTC <our> <enemy> <refusal>); one more is
// kept so that an extra field shows.
enum { REPLAY_FIELDS_MAX = 6 };

typedef struct ReplayField {
    const char *at;
    size_t len;
} ReplayField;

typedef enum ReplayCommand {
    REPLAY_CMD_NONE,
    REPLAY_CMD_START,
    REPLAY_CMD_CLOCK,
    REPLAY_CMD_AT,
    REPLAY_CMD_SYNC,
    REPLAY_CMD_END,
    REPLAY_CMD_FRAMES, /* [DR-1.0.1 #201] */
    REPLAY_CMD_WAIT    /* [DR-1.0.1 #201] */
} ReplayCommand;

// The parse in progress.
typedef struct ReplayParse {
    ReplayScript *script;
    size_t line_capacity;
    size_t sync_capacity;
    size_t wait_capacity; /* [DR-1.0.1 #201] */
    ReplayCommand last;   /* the previous command */
    bool start_seen;
    bool end_seen;
    uint32_t last_tick; /* of the at, sync and end lines so far */
    ReplayScriptError *err;
} ReplayParse;

// ------------------------------------------------------------------------------------ messages

void replay_script_message(ReplayScriptProblem problem, const char **before, const char **after)
{
    const char *b = "";
    const char *a = "";
    switch (problem) {
    case REPLAY_SCRIPT_OK:
        break;
    case REPLAY_SCRIPT_NO_MEMORY:
        b = "out of memory";
        break;
    case REPLAY_SCRIPT_NO_START:
        b = "no start line";
        break;
    case REPLAY_SCRIPT_START_FIRST:
        b = "start must be the first command";
        break;
    case REPLAY_SCRIPT_START_FORM:
        b = "expected start SJ, start SF3 <mode> or start OTC <our> <enemy> <refusal>";
        break;
    case REPLAY_SCRIPT_CLOCK_PLACE:
        b = "clock must come right after start";
        break;
    case REPLAY_SCRIPT_CLOCK_FORM:
        b = "expected clock HH:MM:SS MM-DD-YYYY, a real time and date from 1980 to 2099";
        break;
    case REPLAY_SCRIPT_UNKNOWN_COMMAND:
        b = "unknown command ";
        break;
    case REPLAY_SCRIPT_AT_FORM:
        b = "expected at <tick> key|keydown|keyup <K>, at <tick> shot <name> or at <tick> collect "
            "<name>";
        break;
    case REPLAY_SCRIPT_KEY_CODE:
        b = "key code ";
        a = " must be two hex digits from 01 to 53";
        break;
    case REPLAY_SCRIPT_NAME:
        b = "name ";
        a = " must be 1 to 64 of A-Z a-z 0-9 _ . - and not . or ..";
        break;
    case REPLAY_SCRIPT_RESERVED:
        b = "collect ";
        a = " is reserved";
        break;
    case REPLAY_SCRIPT_DUPLICATE:
        b = "collect ";
        a = " given twice";
        break;
    case REPLAY_SCRIPT_TICKS:
        b = "ticks must not decrease";
        break;
    case REPLAY_SCRIPT_SYNC_FORM:
        b = "expected sync <n> <tick>, n from 1 and rising";
        break;
    case REPLAY_SCRIPT_END_FORM:
        b = "expected end <tick>";
        break;
    case REPLAY_SCRIPT_END_LAST:
        b = "end must be the last command";
        break;
    // [DR-1.0.1 #201] D-6's messages.
    case REPLAY_SCRIPT_FRAMES_FORM:
        b = "expected frames <n>, n from 1 to 255";
        break;
    case REPLAY_SCRIPT_FRAMES_PLACE:
        b = "frames must come once, right after start and its clock";
        break;
    case REPLAY_SCRIPT_WAIT_FORM:
        b = "expected wait <n> <function> <tick>, n rising";
        break;
    case REPLAY_SCRIPT_WAIT_FUNCTION:
        b = "function ";
        a = " must be 1 to 64 of A-Z a-z 0-9 _";
        break;
    case REPLAY_SCRIPT_WAIT_TRACE:
        b = "wait needs a build with SJPORT_TRACE";
        break;
    }
    if (before != NULL) {
        *before = b;
    }
    if (after != NULL) {
        *after = a;
    }
}

// ------------------------------------------------------------------------------------ fields

static bool replay_field_is(ReplayField f, const char *word)
{
    size_t n = strlen(word);
    return f.len == n && memcmp(f.at, word, n) == 0;
}

static bool replay_is_digit(char c) { return c >= '0' && c <= '9'; }

// Decimal digits, leading zeros allowed, no sign, at most max.
static bool replay_unsigned(ReplayField f, uint32_t max, uint32_t *out)
{
    if (f.len == 0) {
        return false;
    }
    uint64_t v = 0;
    for (size_t i = 0; i < f.len; i++) {
        if (!replay_is_digit(f.at[i])) {
            return false;
        }
        v = v * 10u + (uint64_t)(f.at[i] - '0');
        if (v > max) {
            return false;
        }
    }
    *out = (uint32_t)v;
    return true;
}

// A tick or a sync's n: 0 to 4,294,967,295.
static bool replay_tick(ReplayField f, uint32_t *out)
{
    return replay_unsigned(f, UINT32_MAX, out);
}

// <mode>: an optional '-' and digits, -32768 to 32767.
static bool replay_mode(ReplayField f, int16_t *out)
{
    bool negative = f.len > 0 && f.at[0] == '-';
    ReplayField digits = {f.at + (negative ? 1 : 0), f.len - (negative ? 1 : 0)};
    uint32_t v = 0;
    if (!replay_unsigned(digits, negative ? 32768u : 32767u, &v)) {
        return false;
    }
    *out = (int16_t)(negative ? -(int32_t)v : (int32_t)v);
    return true;
}

static bool replay_byte(ReplayField f, uint8_t *out)
{
    uint32_t v = 0;
    if (!replay_unsigned(f, 255u, &v)) {
        return false;
    }
    *out = (uint8_t)v;
    return true;
}

static int replay_hex_digit(char c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

// <K>: exactly two hex digits of either case, 01h-53h (dosbox_ctl.py's SCANCODES).
static bool replay_key_code(ReplayField f, uint8_t *out)
{
    if (f.len != 2) {
        return false;
    }
    int hi = replay_hex_digit(f.at[0]);
    int lo = replay_hex_digit(f.at[1]);
    if (hi < 0 || lo < 0) {
        return false;
    }
    int v = hi * 16 + lo;
    if (v < 0x01 || v > 0x53) {
        return false;
    }
    *out = (uint8_t)v;
    return true;
}

// A name: 1 to 64 of A-Z a-z 0-9 _ . -, not "." or ".." (dosbox_trace.py's rule, bounded).
static bool replay_name(ReplayField f)
{
    if (f.len == 0 || f.len > REPLAY_NAME_MAX || replay_field_is(f, ".") ||
        replay_field_is(f, "..")) {
        return false;
    }
    for (size_t i = 0; i < f.len; i++) {
        char c = f.at[i];
        bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || replay_is_digit(c) ||
                  c == '_' || c == '.' || c == '-';
        if (!ok) {
            return false;
        }
    }
    return true;
}

// ASCII case folded.
static char replay_lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c; }

static bool replay_same_name(const char *a, size_t a_len, const char *b)
{
    if (strlen(b) != a_len) {
        return false;
    }
    for (size_t i = 0; i < a_len; i++) {
        if (replay_lower(a[i]) != replay_lower(b[i])) {
            return false;
        }
    }
    return true;
}

// Two decimal digits at s.
static bool replay_two_digits(const char *s, int *out)
{
    if (!replay_is_digit(s[0]) || !replay_is_digit(s[1])) {
        return false;
    }
    *out = (s[0] - '0') * 10 + (s[1] - '0');
    return true;
}

// Days in a month of the Gregorian calendar.
static int replay_month_days(int month, int year)
{
    static const int days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : days[month - 1];
}

// HH:MM:SS MM-DD-YYYY: a real time and a real date from 01-01-1980 to 12-31-2099.
static bool replay_clock(ReplayField time, ReplayField date, HostDateTime *out)
{
    if (time.len != 8 || time.at[2] != ':' || time.at[5] != ':' || date.len != 10 ||
        date.at[2] != '-' || date.at[5] != '-') {
        return false;
    }
    int hour = 0;
    int minute = 0;
    int second = 0;
    int month = 0;
    int day = 0;
    int century = 0;
    int year2 = 0;
    if (!replay_two_digits(time.at, &hour) || !replay_two_digits(time.at + 3, &minute) ||
        !replay_two_digits(time.at + 6, &second) || !replay_two_digits(date.at, &month) ||
        !replay_two_digits(date.at + 3, &day) || !replay_two_digits(date.at + 6, &century) ||
        !replay_two_digits(date.at + 8, &year2)) {
        return false;
    }
    int year = century * 100 + year2;
    if (hour > 23 || minute > 59 || second > 59 || year < 1980 || year > 2099 || month < 1 ||
        month > 12 || day < 1 || day > replay_month_days(month, year)) {
        return false;
    }
    out->year = (uint16_t)year;
    out->month = (uint8_t)month;
    out->day = (uint8_t)day;
    out->hour = (uint8_t)hour;
    out->minute = (uint8_t)minute;
    out->second = (uint8_t)second;
    out->hundredths = 0;
    return true;
}

// ------------------------------------------------------------------------------------ the lines

static bool replay_fail(ReplayParse *p, ReplayScriptProblem problem, const ReplayField *field)
{
    p->err->problem = problem;
    if (field != NULL) {
        p->err->field = field->at;
        p->err->field_len = field->len;
    }
    return false;
}

// Doubles a growing array; false when the memory cannot be had (the array stays).
static bool replay_grow(void **items, size_t *capacity, size_t count, size_t size)
{
    if (count < *capacity) {
        return true;
    }
    size_t grown = *capacity == 0 ? 16 : *capacity * 2;
    void *more = realloc(*items, grown * size);
    if (more == NULL) {
        return false;
    }
    *items = more;
    *capacity = grown;
    return true;
}

static bool replay_start(ReplayParse *p, const ReplayField *f, size_t n)
{
    ModuleRequest *start = &p->script->start;
    if (n == 2 && replay_field_is(f[1], "SJ")) {
        *start = (ModuleRequest){.module = MODULE_SJ};
        return true;
    }
    int16_t mode = 0;
    if (n == 3 && replay_field_is(f[1], "SF3") && replay_mode(f[2], &mode)) {
        *start = (ModuleRequest){.module = MODULE_SF3, .sf3_start_mode = mode};
        return true;
    }
    uint8_t our = 0;
    uint8_t enemy = 0;
    uint8_t refusal = 0;
    if (n == 5 && replay_field_is(f[1], "OTC") && replay_byte(f[2], &our) &&
        replay_byte(f[3], &enemy) && replay_byte(f[4], &refusal)) {
        *start = (ModuleRequest){.module = MODULE_OTC,
                                 .otc_our_type = our,
                                 .otc_enemy_type = enemy,
                                 .otc_refusal = refusal};
        return true;
    }
    return replay_fail(p, REPLAY_SCRIPT_START_FORM, NULL);
}

// The at, sync and end lines' ticks never decrease, in the file's order.
static bool replay_order(ReplayParse *p, uint32_t tick)
{
    if (tick < p->last_tick) {
        return replay_fail(p, REPLAY_SCRIPT_TICKS, NULL);
    }
    p->last_tick = tick;
    return true;
}

static bool replay_at(ReplayParse *p, const ReplayField *f, size_t n)
{
    ReplayScript *s = p->script;
    uint32_t tick = 0;
    if (n != 4 || !replay_tick(f[1], &tick)) {
        return replay_fail(p, REPLAY_SCRIPT_AT_FORM, NULL);
    }
    ReplayLine line;
    memset(&line, 0, sizeof line);
    line.tick = tick;
    bool key = true;
    if (replay_field_is(f[2], "key")) {
        line.kind = REPLAY_KEY;
    } else if (replay_field_is(f[2], "keydown")) {
        line.kind = REPLAY_KEYDOWN;
    } else if (replay_field_is(f[2], "keyup")) {
        line.kind = REPLAY_KEYUP;
    } else if (replay_field_is(f[2], "shot")) {
        line.kind = REPLAY_SHOT;
        key = false;
    } else if (replay_field_is(f[2], "collect")) {
        line.kind = REPLAY_COLLECT;
        key = false;
    } else {
        return replay_fail(p, REPLAY_SCRIPT_AT_FORM, NULL);
    }
    if (key && !replay_key_code(f[3], &line.scan)) {
        return replay_fail(p, REPLAY_SCRIPT_KEY_CODE, &f[3]);
    }
    if (!key && !replay_name(f[3])) {
        return replay_fail(p, REPLAY_SCRIPT_NAME, &f[3]);
    }
    if (!replay_order(p, tick)) {
        return false;
    }
    if (line.kind == REPLAY_COLLECT) {
        // Compared ignoring ASCII case, as Windows' file names are.
        static const char *const reserved[] = {"before", "after", "shots"};
        for (size_t i = 0; i < sizeof reserved / sizeof reserved[0]; i++) {
            if (replay_same_name(f[3].at, f[3].len, reserved[i])) {
                return replay_fail(p, REPLAY_SCRIPT_RESERVED, &f[3]);
            }
        }
        for (size_t i = 0; i < s->line_count; i++) {
            if (s->lines[i].kind == REPLAY_COLLECT &&
                replay_same_name(f[3].at, f[3].len, s->lines[i].name)) {
                return replay_fail(p, REPLAY_SCRIPT_DUPLICATE, &f[3]);
            }
        }
    }
    if (!key) {
        memcpy(line.name, f[3].at, f[3].len);
        line.name[f[3].len] = '\0';
    }
    void *lines = s->lines;
    if (!replay_grow(&lines, &p->line_capacity, s->line_count, sizeof line)) {
        return replay_fail(p, REPLAY_SCRIPT_NO_MEMORY, NULL);
    }
    s->lines = lines;
    s->lines[s->line_count++] = line;
    s->shot_count += line.kind == REPLAY_SHOT ? 1u : 0u;
    s->collect_count += line.kind == REPLAY_COLLECT ? 1u : 0u;
    return true;
}

static bool replay_sync(ReplayParse *p, const ReplayField *f, size_t n)
{
    ReplayScript *s = p->script;
    ReplaySync sync = {0, 0};
    if (n != 3 || !replay_tick(f[1], &sync.n) || !replay_tick(f[2], &sync.tick) || sync.n == 0 ||
        (s->sync_count > 0 && sync.n <= s->syncs[s->sync_count - 1].n)) {
        return replay_fail(p, REPLAY_SCRIPT_SYNC_FORM, NULL);
    }
    if (!replay_order(p, sync.tick)) {
        return false;
    }
    void *syncs = s->syncs;
    if (!replay_grow(&syncs, &p->sync_capacity, s->sync_count, sizeof sync)) {
        return replay_fail(p, REPLAY_SCRIPT_NO_MEMORY, NULL);
    }
    s->syncs = syncs;
    s->syncs[s->sync_count++] = sync;
    return true;
}

static bool replay_end(ReplayParse *p, const ReplayField *f, size_t n)
{
    ReplayScript *s = p->script;
    ReplayLine line;
    memset(&line, 0, sizeof line);
    line.kind = REPLAY_END;
    if (n != 2 || !replay_tick(f[1], &line.tick)) {
        return replay_fail(p, REPLAY_SCRIPT_END_FORM, NULL);
    }
    if (!replay_order(p, line.tick)) {
        return false;
    }
    void *lines = s->lines;
    if (!replay_grow(&lines, &p->line_capacity, s->line_count, sizeof line)) {
        return replay_fail(p, REPLAY_SCRIPT_NO_MEMORY, NULL);
    }
    s->lines = lines;
    s->lines[s->line_count++] = line;
    p->end_seen = true;
    return true;
}

// [DR-1.0.1 #201] D-6: frames <n>, n 1-255, only right after start or its clock (so once, before
// any other line).
static bool replay_frames(ReplayParse *p, const ReplayField *f, size_t n)
{
    if (p->last != REPLAY_CMD_START && p->last != REPLAY_CMD_CLOCK) {
        return replay_fail(p, REPLAY_SCRIPT_FRAMES_PLACE, NULL);
    }
    uint32_t v = 0;
    if (n != 2 || !replay_unsigned(f[1], 255u, &v) || v == 0) {
        return replay_fail(p, REPLAY_SCRIPT_FRAMES_FORM, NULL);
    }
    p->script->frames = (uint8_t)v;
    return true;
}

#ifdef SJPORT_TRACE
// [DR-1.0.1 #201] D-6: a wait's function, 1 to 64 of A-Z a-z 0-9 _.
static bool replay_function(ReplayField f)
{
    if (f.len == 0 || f.len > REPLAY_FUNCTION_MAX) {
        return false;
    }
    for (size_t i = 0; i < f.len; i++) {
        char c = f.at[i];
        bool ok =
            (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || replay_is_digit(c) || c == '_';
        if (!ok) {
            return false;
        }
    }
    return true;
}
#endif

// [DR-1.0.1 #201] D-6: wait <n> <function> <tick>: the fields, the function, n above the previous
// wait's, the tick in the file's order with the at, sync and end lines. Without SJPORT_TRACE the
// replay cannot see a function's entry: a setup error.
static bool replay_wait(ReplayParse *p, const ReplayField *f, size_t n)
{
#ifndef SJPORT_TRACE
    (void)f;
    (void)n;
    return replay_fail(p, REPLAY_SCRIPT_WAIT_TRACE, NULL);
#else
    ReplayScript *s = p->script;
    ReplayWait wait;
    memset(&wait, 0, sizeof wait);
    if (n != 4 || !replay_tick(f[1], &wait.n) || !replay_tick(f[3], &wait.tick)) {
        return replay_fail(p, REPLAY_SCRIPT_WAIT_FORM, NULL);
    }
    if (!replay_function(f[2])) {
        return replay_fail(p, REPLAY_SCRIPT_WAIT_FUNCTION, &f[2]);
    }
    if (s->wait_count > 0 && wait.n <= s->waits[s->wait_count - 1].n) {
        return replay_fail(p, REPLAY_SCRIPT_WAIT_FORM, NULL);
    }
    if (!replay_order(p, wait.tick)) {
        return false;
    }
    memcpy(wait.function, f[2].at, f[2].len);
    wait.function[f[2].len] = '\0';
    void *waits = s->waits;
    if (!replay_grow(&waits, &p->wait_capacity, s->wait_count, sizeof wait)) {
        return replay_fail(p, REPLAY_SCRIPT_NO_MEMORY, NULL);
    }
    s->waits = waits;
    s->waits[s->wait_count++] = wait;
    return true;
#endif
}

// One command line's fields: the command's place first, then its fields, its tick's order and its
// name's rules.
static bool replay_command(ReplayParse *p, const ReplayField *f, size_t n)
{
    ReplayCommand cmd = REPLAY_CMD_NONE;
    if (replay_field_is(f[0], "start")) {
        cmd = REPLAY_CMD_START;
    } else if (replay_field_is(f[0], "clock")) {
        cmd = REPLAY_CMD_CLOCK;
    } else if (replay_field_is(f[0], "at")) {
        cmd = REPLAY_CMD_AT;
    } else if (replay_field_is(f[0], "sync")) {
        cmd = REPLAY_CMD_SYNC;
    } else if (replay_field_is(f[0], "end")) {
        cmd = REPLAY_CMD_END;
    } else if (replay_field_is(f[0], "frames")) { // [DR-1.0.1 #201]
        cmd = REPLAY_CMD_FRAMES;
    } else if (replay_field_is(f[0], "wait")) { // [DR-1.0.1 #201]
        cmd = REPLAY_CMD_WAIT;
    } else {
        return replay_fail(p, REPLAY_SCRIPT_UNKNOWN_COMMAND, &f[0]);
    }
    if (p->end_seen) {
        return replay_fail(p, REPLAY_SCRIPT_END_LAST, NULL);
    }
    // start only as the first command; every other command only after it.
    bool misplaced = cmd == REPLAY_CMD_START ? p->last != REPLAY_CMD_NONE : !p->start_seen;
    if (misplaced) {
        return replay_fail(p, REPLAY_SCRIPT_START_FIRST, NULL);
    }
    bool ok = true;
    switch (cmd) {
    case REPLAY_CMD_START:
        ok = replay_start(p, f, n);
        p->start_seen = ok;
        break;
    case REPLAY_CMD_CLOCK:
        // At most once, right after start: a second clock follows a clock.
        if (p->last != REPLAY_CMD_START) {
            return replay_fail(p, REPLAY_SCRIPT_CLOCK_PLACE, NULL);
        }
        ok = n == 3 && replay_clock(f[1], f[2], &p->script->clock);
        if (!ok) {
            return replay_fail(p, REPLAY_SCRIPT_CLOCK_FORM, NULL);
        }
        break;
    case REPLAY_CMD_AT:
        ok = replay_at(p, f, n);
        break;
    case REPLAY_CMD_SYNC:
        ok = replay_sync(p, f, n);
        break;
    case REPLAY_CMD_END:
        ok = replay_end(p, f, n);
        break;
    case REPLAY_CMD_FRAMES: // [DR-1.0.1 #201]
        ok = replay_frames(p, f, n);
        break;
    case REPLAY_CMD_WAIT: // [DR-1.0.1 #201]
        ok = replay_wait(p, f, n);
        break;
    case REPLAY_CMD_NONE:
        break;
    }
    p->last = cmd;
    return ok;
}

void replay_script_free(ReplayScript *script)
{
    if (script == NULL) {
        return;
    }
    free(script->lines);
    free(script->syncs);
    free(script->waits); // [DR-1.0.1 #201]
    memset(script, 0, sizeof *script);
}

bool replay_script_parse(const char *text, size_t size, ReplayScript *out, ReplayScriptError *err)
{
    ReplayScriptError ignored;
    if (err == NULL) {
        err = &ignored;
    }
    *err = (ReplayScriptError){REPLAY_SCRIPT_OK, 0, NULL, 0};
    memset(out, 0, sizeof *out);
    // TA-1.0.1 §4.11: dosbox_trace.py's DEFAULT_CLOCK.
    out->clock = (HostDateTime){1993, 6, 1, 8, 0, 0, 0};
    out->frames = 1; // [DR-1.0.1 #201] D-6: without a frames line
    ReplayParse p;
    memset(&p, 0, sizeof p);
    p.script = out;
    p.last = REPLAY_CMD_NONE;
    p.err = err;
    size_t at = 0;
    size_t number = 0;
    while (text != NULL && at < size) {
        number++;
        size_t end = at;
        while (end < size && text[end] != '\n') {
            end++;
        }
        size_t next = end < size ? end + 1 : end;
        // A CR right before the LF or the end is dropped.
        if (end > at && text[end - 1] == '\r') {
            end--;
        }
        ReplayField f[REPLAY_FIELDS_MAX];
        size_t n = 0;
        size_t i = at;
        while (i < end) {
            while (i < end && (text[i] == ' ' || text[i] == '\t')) {
                i++;
            }
            if (i == end) {
                break;
            }
            size_t start = i;
            while (i < end && text[i] != ' ' && text[i] != '\t') {
                i++;
            }
            if (n < REPLAY_FIELDS_MAX) {
                f[n] = (ReplayField){text + start, i - start};
            }
            n++;
        }
        at = next;
        if (n == 0 || f[0].at[0] == '#') {
            continue;
        }
        if (!replay_command(&p, f, n < REPLAY_FIELDS_MAX ? n : REPLAY_FIELDS_MAX)) {
            err->line = err->problem == REPLAY_SCRIPT_NO_MEMORY ? 0 : number;
            replay_script_free(out);
            return false;
        }
    }
    if (!p.start_seen) {
        err->problem = REPLAY_SCRIPT_NO_START;
        err->line = 0;
        replay_script_free(out);
        return false;
    }
    return true;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
