// [DR-1.0.1 #302] deck.map (TA-1.0.1.10 §4.4, §8, AD-12; coding plan CP_302 §4, D-6, D-11):
// game/deck's level reader, oml_level_read and oml_level_free (SJ_decomp src/otc/CODE_04E2.c;
// docs/formats/OML.md). [DR-1.0.1 #305] T-3.1's (TA-1.0.1.10 §4.4, §4.11, AD-4, AD-12; GD-1.0.1
// RL-1, RL-4, RL-10; coding plan CP_305 §4): the cell accessor, the view, the animations and the
// tick handler, the visibility pass, and the drawing of the tiles, dressings, animated dressings,
// clouds, figures and the walker (docs/game/otc-fight.md "Coordinates and the view", "Animations",
// "Visibility", "Drawing the figures", "Quirks (part 2)"; LIB.md). Those cases run on grids the
// test draws in ASCII, on its own synthetic libraries (a TILE block of distinct 24 x 24 images,
// DRESS-, TNM- and ICON-style tables, SPELLANM-style blocks) and, the sandbox's, on DNG0.OML,
// S1C1.IPC and DRESS0.LIB; they draw into a 320 x 200 buffer of their own. The expected pixels
// come from the test's own MSH blit (type 1: the first pixel transparent; clipped to the view
// (8, 7)-(175, 150)), its own visibility model of otc-fight.md's six steps and hand-drawn pictures.
//
// Every case starts from the program images, the installation a scratch folder of the test's own
// DNG*.OML files (little-endian, per OML.md: a 256-slot table of u32 offsets, FFFFFFFFh unused,
// then each level's 22-byte header, its cells, animated dressings and dressings) or the sandbox's
// (SJPORT_GAME_DIR, read at run time; such a case is skipped without it). Each case reads on a
// local OtcState, whose map_file and enemy_map_file it opens, into a map from mem_alloc, as
// oml_level_free frees it. The expected values are the test's own decode of the files' raw bytes;
// nothing expected is computed by src/.
//
// Built a second time with DECK_MAP_EXITS as test_deck_map_exits, whose map_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each writes
// "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture). main
// refuses to run without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] MA-1-MA-3 (TA-1.0.1.12 §4.10, §10 T-3.4, AD-14; coding plan CP_376 §4, D-2): the
// call hook's record, set by start, holds every call Mel reports; start also brings Mel down. The
// tick handler's play with the music on and none playing, song 7 wrapping to 0 (MT-1, Mel down);
// in virtual time, on songs and a timbre library of the case's own, its playing branch (MT-4).
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the include and the NULL registration go. The paragraphs above
// that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #376]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/draw/draw_test.h"
#include "engine/files/files.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/input/input_test.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/util/util.h"
#include "game/deck/deck.h"
#include "game/shared/shared.h"
#include "game/world/world.h"
#include "host/host.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "utest.h"

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

#ifndef SJPORT_TEST_SCRATCH
#error "SJPORT_TEST_SCRATCH names the test's scratch folder (tests/CMakeLists.txt)"
#endif
#define SCRATCH SJPORT_TEST_SCRATCH

#define PATH_LEN 1024
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

// OML.md's sizes.
enum { SLOTS = 256, TABLE = SLOTS * 4, HEADER = 22, CELL = 3, DANIM = 13, DRESSING = 9 };

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

static char root[PATH_LEN];
static char game[PATH_LEN];

// [DR-1.0.1 #376] The call hook's record (TA-1.0.1.12 §4.10; coding plan CP_376 D-1, CP_375 D-1):
// every call Mel reports, the first REC_MAX kept and all counted in g_rec_n. The fixture's start
// clears it and sets the hook; rec_slice gives the kept calls [from, to) as "init", "shutdown",
// "play <n>", "stop" and "sound <n>" joined by spaces ("" for none), rec_text the whole record.
enum { REC_MAX = 4096 };
static AudioCall g_rec[REC_MAX];
static int g_rec_n;

static void rec_hook(const AudioCall *call, void *ctx)
{
    (void)ctx;
    if (g_rec_n < REC_MAX) {
        g_rec[g_rec_n] = *call;
    }
    g_rec_n++;
}

static void rec_start(void)
{
    g_rec_n = 0;
    audio_test_set_call_hook(rec_hook, NULL);
}

#ifndef DECK_MAP_EXITS
static const char *rec_slice(int from, int to)
{
    static char text[REC_MAX * 14 + 1];
    static const char *const names[] = {"init", "shutdown", "play", "stop", "sound"};
    size_t n = 0;
    text[0] = '\0';
    for (int i = from < 0 ? 0 : from; i < to && i < REC_MAX; i++) {
        const AudioCall *c = &g_rec[i];
        const char *sep = n == 0 ? "" : " ";
        int k = c->kind == AUDIO_CALL_MUSIC_PLAY || c->kind == AUDIO_CALL_SOUND_PLAY
                    ? snprintf(text + n, sizeof text - n, "%s%s %d", sep, names[c->kind], c->number)
                    : snprintf(text + n, sizeof text - n, "%s%s", sep, names[c->kind]);
        if (k < 0 || (size_t)k >= sizeof text - n) {
            break;
        }
        n += (size_t)k;
    }
    return text;
}

static const char *rec_text(void) { return rec_slice(0, g_rec_n); }
#endif

// Every module the functions touch at its program image, virtual time on the fixed clock; leaf's
// scratch folder made, with an empty game folder.
static bool start(const char *leaf)
{
    if (!host_init(true)) {
        return false;
    }
    host_use_virtual_time(&clock_1993, NULL, NULL);
    HostInput in;
    while (host_next_input(&in)) {
    }
    input_reset();
    input_test_bios_init(0);
    input_test_observe(NULL, NULL);
    tick_reset();
    tick_set_pause_box(gui_pause_box);
    draw_reset();
    draw_test_fail_alloc(0);
    files_reset();
    files_set_places(NULL);
    mem_reset();
    mem_test_fail_alloc(0);
    shutdown_init();
    world_reset();
    shared_reset();
    util_reset();
    deck_reset();
    audio_reset(); // [DR-1.0.1 #376] Mel down (CP_376 D-2), the record cleared and the hook set
    rec_start();
    snprintf(root, sizeof root, "%s/%s", SCRATCH, leaf);
    snprintf(game, sizeof game, "%s/game", root);
    return host_remove_tree(root) && host_make_dirs(game);
}

#ifndef DECK_MAP_EXITS
static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
#endif

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// ------------------------------------------------------------------------ the test's DNG files

// One level of a synthetic file: its slot, size and counts; seed varies its bytes.
typedef struct Spec {
    int slot;
    uint8_t w, h, danims, dressings, seed;
} Spec;

typedef struct Raw {
    uint8_t *bytes;
    size_t size;
} Raw;

static size_t level_bytes(const Spec *sp)
{
    return HEADER + (size_t)sp->w * sp->h * CELL + (size_t)sp->danims * DANIM +
           (size_t)sp->dressings * DRESSING;
}

// The file of n levels: the table all FFh but the specs' slots, then each level in turn, its
// header's sets seed, seed + 1, seed + 2 and its unknown and pointer bytes C0h + k, its records'
// bytes a pattern of seed.
static Raw oml_make(const Spec *sp, size_t n)
{
    size_t total = TABLE;
    for (size_t i = 0; i < n; i++) {
        total += level_bytes(&sp[i]);
    }
    Raw r = {malloc(total), total};
    if (r.bytes == NULL) {
        exit(98);
    }
    memset(r.bytes, 0xFF, TABLE);
    size_t at = TABLE;
    for (size_t i = 0; i < n; i++) {
        uint8_t *p = r.bytes + at;
        put_le32(r.bytes + (size_t)sp[i].slot * 4, (uint32_t)at);
        p[0] = sp[i].seed;
        p[1] = (uint8_t)(sp[i].seed + 1);
        p[2] = (uint8_t)(sp[i].seed + 2);
        p[3] = sp[i].danims;
        p[4] = sp[i].dressings;
        p[5] = sp[i].w;
        p[6] = sp[i].h;
        for (int k = 7; k < HEADER; k++) {
            p[k] = (uint8_t)(0xC0 + k);
        }
        size_t body = level_bytes(&sp[i]) - HEADER;
        for (size_t k = 0; k < body; k++) {
            p[HEADER + k] = (uint8_t)(sp[i].seed * 31u + k * 7u + (k >> 8));
        }
        at += level_bytes(&sp[i]);
    }
    return r;
}

// name in the scratch installation.
static bool inst_put(const char *name, const Raw *r)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game, name);
    return host_save_file(path, r->bytes, r->size);
}

#ifndef DECK_MAP_EXITS
// The sandbox's ART/<name>.
static Raw art(const char *name)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/ART/%s", game_dir(), name);
    Raw r = {NULL, 0};
    r.bytes = host_load_file(path, &r.size);
    return r;
}

static void raw_free(Raw *r)
{
    free(r->bytes);
    r->bytes = NULL;
}

static void art_free(Raw *r)
{
    host_free(r->bytes);
    r->bytes = NULL;
}

// The level of slot's level number: slot, or 80h - slot past 127.
static int16_t slot_level(int slot) { return (int16_t)(slot < 128 ? slot : 0x80 - slot); }
#endif

// A fresh map, as combat_init's: from mem_alloc, its buffers NULL.
static OML_LEVEL *map_new(void)
{
    OML_LEVEL *m = mem_alloc("test map", sizeof(OML_LEVEL));
    if (m == NULL) {
        exit(98);
    }
    m->cells = NULL;
    m->danims = NULL;
    m->dressings = NULL;
    return m;
}

// ------------------------------------------------------------------- T-3.1's grids (CP_305 §4)

// [DR-1.0.1 #305] game/deck's cell accessor (TA-1.0.1.10 §4.4) is private to the module
// (deck_internal.h); the tests include only public headers, so it is declared here, as defined in
// otc_map.c.
OML_CELL *deck_oml_cell(const OML_LEVEL *map, int32_t index, const char *fn);

// A grid's character's flags: '.' floor, '#' wall, ':' the void (11h), 'D' a closed door, '/' an
// open one, 'L' a locked one (12h), '<' stairs, '>' stairs 28h, 'r' a rail (20h), '*' 41h.
static uint8_t flag_of(char c)
{
    switch (c) {
    case '#':
        return 0x01;
    case ':':
        return 0x11;
    case 'D':
        return 0x02;
    case '/':
        return 0x22;
    case 'L':
        return 0x12;
    case '<':
        return 0x08;
    case '>':
        return 0x28;
    case 'r':
        return 0x20;
    case '*':
        return 0x41;
    default:
        return 0x00;
    }
}

// A w x h level on cells from mem_alloc, as oml_level_read's: row y's x-th character of rows (n of
// them) where given, else fill; every tile 13, every area 0.
static OML_LEVEL *grid(int w, int h, char fill, const char *const *rows, int n)
{
    OML_LEVEL *m = map_new();
    m->h.width = (uint8_t)w;
    m->h.height = (uint8_t)h;
    m->cells = mem_alloc("test cells", (uint32_t)((size_t)w * h * sizeof(OML_CELL)));
    if (m->cells == NULL) {
        exit(98);
    }
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            char c = fill;
            if (y < n && x < (int)strlen(rows[y])) {
                c = rows[y][x];
            }
            OML_CELL *cell = &m->cells[(size_t)y * w + x];
            cell->tile = 13;
            cell->flags = flag_of(c);
            cell->area = 0;
        }
    }
    return m;
}

// The cell (x, y) of m, read by the test directly.
static OML_CELL *at(const OML_LEVEL *m, int x, int y)
{
    return &m->cells[(size_t)y * m->h.width + x];
}

// n zeroed animated dressings on m.
static OML_DANIM *danims_new(OML_LEVEL *m, int n)
{
    m->h.danim_count = (uint8_t)n;
    m->danims = mem_alloc("test danims", (uint32_t)((size_t)(n > 0 ? n : 1) * sizeof(OML_DANIM)));
    if (m->danims == NULL) {
        exit(98);
    }
    memset(m->danims, 0, (size_t)(n > 0 ? n : 1) * sizeof(OML_DANIM));
    return m->danims;
}

// n zeroed dressings on m.
static OML_DRESSING *dressings_new(OML_LEVEL *m, int n)
{
    m->h.dressing_count = (uint8_t)n;
    m->dressings = mem_alloc("test dressings", (uint32_t)((size_t)n * sizeof(OML_DRESSING)));
    if (m->dressings == NULL) {
        exit(98);
    }
    memset(m->dressings, 0, (size_t)n * sizeof(OML_DRESSING));
    return m->dressings;
}

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

// An MSH image of w x h at p (9-byte header: packed size 0, id 0, the sizes, flags 1: the first
// pixel transparent), pixel i pix(i, seed); returns its bytes.
static size_t msh_put(uint8_t *p, int w, int h, uint8_t seed)
{
    memset(p, 0, 9);
    put_le16(p + 4, (uint16_t)w);
    put_le16(p + 6, (uint16_t)h);
    p[8] = 1;
    for (int i = 0; i < w * h; i++) {
        // The key (pixel 0's) also every 5th pixel, so that some pixels stay unwritten.
        p[9 + i] = i % 5 == 0 ? (uint8_t)(0xC0 + seed % 32) : (uint8_t)(1 + (seed * 31 + i) % 190);
    }
    return 9 + (size_t)w * h;
}

// A library at lib: n u32 slots, slot k at offs[k] (FFFFFFFFh where offs[k] is 0).
static void lib_table(uint8_t *lib, const uint32_t *offs, int n)
{
    for (int k = 0; k < n; k++) {
        put_le32(lib + (size_t)k * 4, offs[k] == 0 ? 0xFFFFFFFFu : offs[k]);
    }
}

#ifndef DECK_MAP_EXITS
// map equal to the raw level at slot of raw: the header, every cell, danim and dressing; the first
// difference on stderr.
static bool level_is(const Raw *raw, int slot, const OML_LEVEL *map)
{
    uint32_t off = le32(raw->bytes + (size_t)slot * 4);
    const uint8_t *p = raw->bytes + off;
    const OML_LEVEL_HEADER *h = &map->h;
    if (h->tile_set != p[0] || h->dress_set != p[1] || h->tnm_set != p[2] ||
        h->danim_count != p[3] || h->dressing_count != p[4] || h->width != p[5] ||
        h->height != p[6] || memcmp(h->unknown_7, p + 7, 3) != 0 ||
        memcmp(h->editor_pointers, p + 10, 12) != 0) {
        fprintf(stderr, "slot %d: the header differs\n", slot);
        return false;
    }
    const uint8_t *c = p + HEADER;
    size_t cells = (size_t)p[5] * p[6];
    for (size_t i = 0; i < cells; i++, c += CELL) {
        const OML_CELL *m = &map->cells[i];
        if (m->tile != c[0] || m->flags != c[1] || m->area != c[2]) {
            fprintf(stderr, "slot %d: cell %zu differs\n", slot, i);
            return false;
        }
    }
    for (size_t i = 0; i < p[3]; i++, c += DANIM) {
        const OML_DANIM *d = &map->danims[i];
        if (d->delay != c[0] || d->frame_count != c[1] || d->frame != (int8_t)c[2] ||
            d->mode != c[3] || d->x != (int16_t)le16(c + 4) || d->y != (int16_t)le16(c + 6) ||
            d->dx != (int16_t)le16(c + 8) || d->dy != (int16_t)le16(c + 10) || d->entry != c[12]) {
            fprintf(stderr, "slot %d: danim %zu differs\n", slot, i);
            return false;
        }
    }
    for (size_t i = 0; i < p[4]; i++, c += DRESSING) {
        const OML_DRESSING *d = &map->dressings[i];
        if (d->x != (int16_t)le16(c) || d->y != (int16_t)le16(c + 2) ||
            d->dx != (int16_t)le16(c + 4) || d->dy != (int16_t)le16(c + 6) || d->entry != c[8]) {
            fprintf(stderr, "slot %d: dressing %zu differs\n", slot, i);
            return false;
        }
    }
    return true;
}
#endif

// The local state with enemy (deck 0) and ours (deck 1) open; NULL names stay NULL.
static OtcState st;

static bool files_open(const char *enemy, const char *ours)
{
    memset(&st, 0, sizeof st);
    if (enemy != NULL) {
        st.enemy_map_file = file_open(enemy, "r");
        if (st.enemy_map_file == NULL) {
            return false;
        }
    }
    if (ours != NULL) {
        st.map_file = file_open(ours, "r");
        if (st.map_file == NULL) {
            return false;
        }
    }
    return true;
}

// MB-2's and MX-4 to MX-6's levels: A (12 x 1, 2 danims, 3 dressings) and A' its equal in size, and
// one cell, one danim or one dressing more.
static const Spec mb_a = {0, 12, 1, 2, 3, 0x11};
static const Spec mb_a2 = {1, 12, 1, 2, 3, 0x22};
static const Spec mb_more = {2, 13, 1, 3, 4, 0x33};
static const Spec mx_cell = {3, 13, 1, 2, 3, 0x44};
static const Spec mx_danim = {4, 12, 1, 3, 3, 0x55};
static const Spec mx_dressing = {5, 12, 1, 2, 4, 0x66};

// The six in one DNG0.OML of the scratch installation, state open on it as deck 0.
static bool mb_setup(const char *leaf, Raw *out)
{
    const Spec specs[] = {mb_a, mb_a2, mb_more, mx_cell, mx_danim, mx_dressing};
    if (!start(leaf)) {
        return false;
    }
    *out = oml_make(specs, COUNT(specs));
    return inst_put("DNG0.OML", out) && content_set_installation(game) &&
           files_open("DNG0.OML", NULL);
}

#ifdef DECK_MAP_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

// MX-1: AD-12 (c): level 1 of a file whose slot 1 is unused (FFFFFFFFh), as DNG0's.
UTEST(map_exit, MX_1_unused_slot)
{
    (void)utest_result;
    const Spec specs[] = {{0, 4, 4, 0, 1, 1}};
    if (!start("mx1")) {
        exit(98);
    }
    Raw r = oml_make(specs, COUNT(specs));
    if (!inst_put("DNG0.OML", &r) || !content_set_installation(game) ||
        !files_open("DNG0.OML", NULL)) {
        exit(98);
    }
    OML_LEVEL *m = map_new();
    marker("MX-1");
    oml_level_read(&st, 0, 1, m);
    returned();
}

// MX-2: level -128, slot 256, past the table.
UTEST(map_exit, MX_2_slot_256)
{
    (void)utest_result;
    const Spec specs[] = {{255, 4, 4, 0, 1, 1}};
    if (!start("mx2")) {
        exit(98);
    }
    Raw r = oml_make(specs, COUNT(specs));
    if (!inst_put("DNG0.OML", &r) || !content_set_installation(game) ||
        !files_open("DNG0.OML", NULL)) {
        exit(98);
    }
    OML_LEVEL *m = map_new();
    marker("MX-2");
    oml_level_read(&st, 0, -128, m);
    returned();
}

// MX-3: a 255 x 86 level, 65,790 bytes of cells, past FFFFh.
UTEST(map_exit, MX_3_cells_past_ffff)
{
    (void)utest_result;
    const Spec specs[] = {{0, 255, 86, 0, 0, 1}};
    if (!start("mx3")) {
        exit(98);
    }
    Raw r = oml_make(specs, COUNT(specs));
    if (!inst_put("DNG0.OML", &r) || !content_set_installation(game) ||
        !files_open("DNG0.OML", NULL)) {
        exit(98);
    }
    OML_LEVEL *m = map_new();
    marker("MX-3");
    oml_level_read(&st, 0, 0, m);
    returned();
}

// MX-4 to MX-6: after A, one record more of a kind with the next allocation failing: that
// buffer's error code.
static void mx_more(const char *leaf, const char *id, int slot)
{
    Raw r;
    if (!mb_setup(leaf, &r)) {
        exit(98);
    }
    OML_LEVEL *m = map_new();
    oml_level_read(&st, 0, 0, m);
    mem_test_fail_alloc(1);
    marker(id);
    oml_level_read(&st, 0, (int16_t)slot, m);
    returned();
}

UTEST(map_exit, MX_4_cells)
{
    (void)utest_result;
    mx_more("mx4", "MX-4", mx_cell.slot);
}

UTEST(map_exit, MX_5_danims)
{
    (void)utest_result;
    mx_more("mx5", "MX-5", mx_danim.slot);
}

UTEST(map_exit, MX_6_dressings)
{
    (void)utest_result;
    mx_more("mx6", "MX-6", mx_dressing.slot);
}

// [DR-1.0.1 #305] T-3.1's exits (CP_305 §4, C-4).

// MX-7 and MX-8: the accessor at -1 and at width x height of a 13 x 13 grid.
static void mx_index(const char *leaf, const char *id, int32_t index)
{
    if (!start(leaf)) {
        exit(98);
    }
    OML_LEVEL *m = grid(13, 13, '.', NULL, 0);
    marker(id);
    (void)deck_oml_cell(m, index, "deck_oml_cell");
    returned();
}

UTEST(map_exit, MX_7_index_below)
{
    (void)utest_result;
    mx_index("mx7", "MX-7", -1);
}

UTEST(map_exit, MX_8_index_past)
{
    (void)utest_result;
    mx_index("mx8", "MX-8", 13 * 13);
}

// MX-9: map_draw_tiles at view_cell 0: its clear starts at index -width - 1.
UTEST(map_exit, MX_9_tiles_at_0)
{
    (void)utest_result;
    static uint8_t tiles[0x249];
    if (!start("mx9")) {
        exit(98);
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    g_otc.map = m;
    marker("MX-9");
    map_draw_tiles(m, tiles, 0);
    returned();
}

// MX-10: 51 danims, the first 50 of delay 0, the 51st of delay 1: danim_ticks[50] would be read.
UTEST(map_exit, MX_10_danim_51)
{
    (void)utest_result;
    if (!start("mx10")) {
        exit(98);
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    OML_DANIM *d = danims_new(m, 51);
    d[50].delay = 1;
    d[50].frame_count = 4;
    g_otc.map = m;
    marker("MX-10");
    combat_anims_step();
    returned();
}

// MX-11: a visible dressing of DRESS slot 1, unused (FFFFFFFFh).
UTEST(map_exit, MX_11_dress_unused)
{
    (void)utest_result;
    static uint8_t dress[16 + 9 + 4];
    if (!start("mx11")) {
        exit(98);
    }
    const uint32_t offs[4] = {16, 0, 0, 0};
    lib_table(dress, offs, 4);
    (void)msh_put(dress + 16, 2, 2, 1);
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    at(m, 5, 5)->flags = 0x04;
    OML_DRESSING *d = dressings_new(m, 1);
    d[0].x = 5;
    d[0].y = 5;
    d[0].entry = 1;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    marker("MX-11");
    map_draw_dressings(m, dress, 2 * 24 + 2);
    returned();
}

// MX-12 and MX-13: a visible danim of TNM slot 1, unused; of slot 0 (3 frames) at frame 3.
static void mx_tnm(const char *leaf, const char *id, uint8_t entry, int8_t frame)
{
    static uint8_t tnm[16 + 2 + 3 * (2 + 9 + 4)];
    if (!start(leaf)) {
        exit(98);
    }
    const uint32_t offs[4] = {16, 0, 0, 0};
    lib_table(tnm, offs, 4);
    put_le16(tnm + 16, 3);
    for (int k = 0; k < 3; k++) {
        uint8_t *p = tnm + 18 + (size_t)k * (2 + 9 + 4);
        put_le16(p, 9 + 4);
        (void)msh_put(p + 2, 2, 2, (uint8_t)k);
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    at(m, 5, 5)->flags = 0x04;
    OML_DANIM *d = danims_new(m, 1);
    d[0].x = 5;
    d[0].y = 5;
    d[0].entry = entry;
    d[0].frame = frame;
    g_otc.view_rect = (RECT){8, 7, 175, 150};
    marker(id);
    map_draw_danims(m, tnm, 2 * 24 + 2);
    returned();
}

UTEST(map_exit, MX_12_tnm_unused)
{
    (void)utest_result;
    mx_tnm("mx12", "MX-12", 1, 0);
}

UTEST(map_exit, MX_13_tnm_frame)
{
    (void)utest_result;
    mx_tnm("mx13", "MX-13", 0, 3);
}

// MX-14 to MX-17: the view re-centred on a map of 12 rows (24 x 12) or 12 columns (12 x 24), from
// view 0: the clamp's loop would never end.
static void mx_view(const char *leaf, const char *id, int w, int h, bool follow)
{
    if (!start(leaf)) {
        exit(98);
    }
    g_otc.map = grid(w, h, '.', NULL, 0);
    g_otc.margin = 2;
    FIGURE_POS pos;
    memset(&pos, 0, sizeof pos);
    pos.x = 5;
    pos.y = 5;
    marker(id);
    if (follow) {
        combat_view_follow(&pos);
    } else {
        combat_view_center(5, 5);
    }
    returned();
}

UTEST(map_exit, MX_14_center_rows)
{
    (void)utest_result;
    mx_view("mx14", "MX-14", 24, 12, false);
}

UTEST(map_exit, MX_15_center_cols)
{
    (void)utest_result;
    mx_view("mx15", "MX-15", 12, 24, false);
}

UTEST(map_exit, MX_16_follow_rows)
{
    (void)utest_result;
    mx_view("mx16", "MX-16", 24, 12, true);
}

UTEST(map_exit, MX_17_follow_cols)
{
    (void)utest_result;
    mx_view("mx17", "MX-17", 12, 24, true);
}

#else

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's DNG*.OML");       \
        }                                                                                          \
    } while (0)

// The sandbox's 12 deck maps.
static const char *const dng_names[] = {"DNG0.OML", "DNG1.OML", "DNG2.OML",  "DNG3.OML",
                                        "DNG4.OML", "DNG5.OML", "DNG6.OML",  "DNG7.OML",
                                        "DNG8.OML", "DNG9.OML", "DNG10.OML", "DNG98.OML"};

// ML-1: every filled slot of the 12 files (slot 128 is level 0's again and never filled):
// returns 0 and the raw decode; the pins of CP_302 §4.
UTEST(map, ML_1_every_level)
{
    SANDBOX_CASE();
    ASSERT_TRUE(start("ml1"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    int levels = 0;
    for (size_t f = 0; f < COUNT(dng_names); f++) {
        Raw raw = art(dng_names[f]);
        ASSERT_TRUE(raw.bytes != NULL);
        ASSERT_TRUE(files_open(dng_names[f], NULL));
        for (int slot = 0; slot < SLOTS; slot++) {
            if (le32(raw.bytes + (size_t)slot * 4) == 0xFFFFFFFFu) {
                continue;
            }
            EXPECT_NE(128, slot);
            OML_LEVEL *m = map_new();
            EXPECT_EQ(N(0), N(oml_level_read(&st, 0, slot_level(slot), m)));
            EXPECT_TRUE(level_is(&raw, slot, m));
            levels++;
            // The pins.
            if (strcmp(dng_names[f], "DNG98.OML") == 0 && slot == 129) {
                EXPECT_EQ(N(36), N(m->cells[185].tile));
            }
            if (strcmp(dng_names[f], "DNG98.OML") == 0 && slot == 0) {
                EXPECT_EQ(N(1), N(m->cells[185].tile));
            }
            if (strcmp(dng_names[f], "DNG5.OML") == 0 && slot == 0) {
                const OML_DRESSING *d = &m->dressings[51];
                EXPECT_EQ(N(15), N(d->x));
                EXPECT_EQ(N(9), N(d->y));
                EXPECT_EQ(N(4), N(d->dx));
                EXPECT_EQ(N(2), N(d->dy));
                EXPECT_EQ(N(13), N(d->entry));
            }
            if (strcmp(dng_names[f], "DNG3.OML") == 0 && slot == 0) {
                EXPECT_EQ(N(1), N(m->h.tile_set));
            }
            if (strcmp(dng_names[f], "DNG0.OML") == 0 && slot == 0) {
                EXPECT_EQ(N(41), N(m->h.dressing_count));
            }
            oml_level_free(m);
        }
        file_close(st.enemy_map_file);
        art_free(&raw);
    }
    EXPECT_EQ(13, levels);
}

// ML-2: deck 0 reads enemy_map_file, deck 1 map_file; slot 255 by levels -127 and 255; the
// 255 x 85 level (65,025 bytes of cells).
UTEST(map, ML_2_files_and_slots)
{
    const Spec enemy[] = {{0, 5, 4, 1, 2, 0x10}, {255, 3, 3, 2, 1, 0x20}, {7, 255, 85, 2, 3, 0x30}};
    const Spec ours[] = {{0, 6, 2, 2, 1, 0x40}};
    ASSERT_TRUE(start("ml2"));
    Raw e = oml_make(enemy, COUNT(enemy));
    Raw o = oml_make(ours, COUNT(ours));
    ASSERT_TRUE(inst_put("DNG1.OML", &e));
    ASSERT_TRUE(inst_put("DNG2.OML", &o));
    ASSERT_TRUE(content_set_installation(game));
    ASSERT_TRUE(files_open("DNG1.OML", "DNG2.OML"));
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, 0, m)));
    EXPECT_TRUE(level_is(&e, 0, m));
    EXPECT_EQ(N(0), N(oml_level_read(&st, 1, 0, m)));
    EXPECT_TRUE(level_is(&o, 0, m));
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, -127, m)));
    EXPECT_TRUE(level_is(&e, 255, m));
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, 255, m)));
    EXPECT_TRUE(level_is(&e, 255, m));
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, 7, m)));
    EXPECT_TRUE(level_is(&e, 7, m));
    EXPECT_EQ(N(65025), N(st.oml_cells_max));
    oml_level_free(m);
    raw_free(&e);
    raw_free(&o);
}

// MB-1: DNG5 then DNG0 on one map, the next allocation failing before the second: no allocation;
// the maxima DNG5's (4293 / 0 / 468); h and cells DNG0's; dressings[51] still DNG5's.
UTEST(map, MB_1_sandbox_reuse)
{
    SANDBOX_CASE();
    ASSERT_TRUE(start("mb1"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    Raw d5 = art("DNG5.OML");
    Raw d0 = art("DNG0.OML");
    ASSERT_TRUE(d5.bytes != NULL && d0.bytes != NULL);
    memset(&st, 0, sizeof st);
    st.enemy_map_file = file_open("DNG5.OML", "r");
    ASSERT_TRUE(st.enemy_map_file != NULL);
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, 0, m)));
    OML_DRESSING d51 = m->dressings[51];
    file_close(st.enemy_map_file);
    st.enemy_map_file = file_open("DNG0.OML", "r");
    ASSERT_TRUE(st.enemy_map_file != NULL);
    size_t live = mem_test_live();
    mem_test_fail_alloc(1);
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, 0, m)));
    mem_test_fail_alloc(0);
    EXPECT_EQ(N(live), N(mem_test_live()));
    const uint8_t *h5 = d5.bytes + le32(d5.bytes);
    EXPECT_EQ(N((size_t)h5[5] * h5[6] * CELL), N(st.oml_cells_max));
    EXPECT_EQ(N((size_t)h5[3] * DANIM), N(st.oml_danims_max));
    EXPECT_EQ(N((size_t)h5[4] * DRESSING), N(st.oml_dressings_max));
    EXPECT_EQ(N(4293), N(st.oml_cells_max));
    EXPECT_EQ(N(0), N(st.oml_danims_max));
    EXPECT_EQ(N(468), N(st.oml_dressings_max));
    EXPECT_TRUE(level_is(&d0, 0, m));
    EXPECT_EQ(0, memcmp(&d51, &m->dressings[51], sizeof d51));
    oml_level_free(m);
    art_free(&d5);
    art_free(&d0);
}

// MB-2: A, then A' of equal sizes with the next allocation failing: it completes; then one more
// cell, danim and dressing: the maxima rise by 3, 13 and 9.
UTEST(map, MB_2_mark)
{
    Raw r;
    ASSERT_TRUE(mb_setup("mb2", &r));
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_a.slot, m)));
    EXPECT_EQ(N(36), N(st.oml_cells_max));
    EXPECT_EQ(N(26), N(st.oml_danims_max));
    EXPECT_EQ(N(27), N(st.oml_dressings_max));
    mem_test_fail_alloc(1);
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_a2.slot, m)));
    mem_test_fail_alloc(0);
    EXPECT_TRUE(level_is(&r, mb_a2.slot, m));
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_more.slot, m)));
    EXPECT_TRUE(level_is(&r, mb_more.slot, m));
    EXPECT_EQ(N(39), N(st.oml_cells_max));
    EXPECT_EQ(N(39), N(st.oml_danims_max));
    EXPECT_EQ(N(36), N(st.oml_dressings_max));
    oml_level_free(m);
    raw_free(&r);
}

// MB-3: a fresh map after the maxima rose: its first read (A) takes buffers of the marks, so the
// larger level next completes with the next allocation failing.
UTEST(map, MB_3_fresh_map)
{
    Raw r;
    ASSERT_TRUE(mb_setup("mb3", &r));
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_more.slot, m)));
    oml_level_free(m);
    m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_a.slot, m)));
    EXPECT_TRUE(level_is(&r, mb_a.slot, m));
    mem_test_fail_alloc(1);
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_more.slot, m)));
    mem_test_fail_alloc(0);
    EXPECT_TRUE(level_is(&r, mb_more.slot, m));
    oml_level_free(m);
    raw_free(&r);
}

// MB-4: [DR-1.0.1 #326] a short read (TA-1.0.1.10 §4.4: each record read over its entry's own
// bytes): A (2 x 1, 2 danims, 1 dressing) read, then B of A's sizes, last in a file cut 4 bytes
// into its second danim: that danim is A's second with its first 4 bytes B's; B's first danim
// whole; the dressing A's.
UTEST(map, MB_4_short_read)
{
    static const Spec a = {1, 2, 1, 2, 1, 0x11};
    static const Spec b = {2, 2, 1, 2, 1, 0x22};
    const Spec specs[] = {a, b};
    ASSERT_TRUE(start("mb4"));
    Raw r = oml_make(specs, COUNT(specs));
    Raw cut = {r.bytes, r.size - (DANIM - 4) - DRESSING};
    ASSERT_TRUE(inst_put("DNG0.OML", &cut));
    ASSERT_TRUE(content_set_installation(game));
    ASSERT_TRUE(files_open("DNG0.OML", NULL));
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)a.slot, m)));
    OML_DANIM a1 = m->danims[1];
    OML_DRESSING a0 = m->dressings[0];
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)b.slot, m)));
    const uint8_t *p = r.bytes + le32(r.bytes + (size_t)b.slot * 4) + HEADER + 2 * CELL;
    OML_DANIM want0;
    world_oml_danim_read(p, &want0);
    uint8_t rec[DANIM];
    world_oml_danim_write(&a1, rec);
    memcpy(rec, p + DANIM, 4);
    OML_DANIM want1;
    world_oml_danim_read(rec, &want1);
    uint8_t got[DANIM];
    uint8_t want[DANIM];
    world_oml_danim_write(&want0, want);
    world_oml_danim_write(&m->danims[0], got);
    EXPECT_EQ(0, memcmp(want, got, DANIM));
    world_oml_danim_write(&want1, want);
    world_oml_danim_write(&m->danims[1], got);
    EXPECT_EQ(0, memcmp(want, got, DANIM));
    EXPECT_TRUE(a0.x == m->dressings[0].x && a0.y == m->dressings[0].y &&
                a0.dx == m->dressings[0].dx && a0.dy == m->dressings[0].dy &&
                a0.entry == m->dressings[0].entry);
    oml_level_free(m);
    raw_free(&r);
}

// MF-1: after a read the map and its three buffers go; a map never read, the map alone.
UTEST(map, MF_1_free)
{
    Raw r;
    ASSERT_TRUE(mb_setup("mf1", &r));
    size_t live = mem_test_live();
    OML_LEVEL *m = map_new();
    EXPECT_EQ(N(0), N(oml_level_read(&st, 0, (int16_t)mb_a.slot, m)));
    EXPECT_EQ(N(live + 4), N(mem_test_live()));
    oml_level_free(m);
    EXPECT_EQ(N(live), N(mem_test_live()));
    m = map_new();
    EXPECT_EQ(N(live + 1), N(mem_test_live()));
    oml_level_free(m);
    EXPECT_EQ(N(live), N(mem_test_live()));
    raw_free(&r);
}

// ------------------------------------------------------- [DR-1.0.1 #305] T-3.1's fixtures

// The screen: a 320 x 200 target without margins (its drawable area its bitmap) with an erase
// stack; CLEAR where nothing is drawn; the view's clip (8, 7)-(175, 150); a TILE block of TILES
// images of TILE bytes.
enum { SW = 320, SH = 200, CLEAR = 0xEE, TILE = 0x249, TILES = 80, PIX = 24 };
static const RECT view_clip = {8, 7, 175, 150};
static const RECT whole = {0, 0, SW - 1, SH - 1};
static DRAWBUF *tgt;
static uint8_t want[SW * SH];
static uint8_t tiles[TILES * TILE];
static uint8_t mask_shape[TILE];

// Tile i: 24 x 24, type 0 (opaque); pixel (r, c) 0 where (r + c + i) % 4 is 0, else
// 1 + (3i + r + 7c) % 255: each tile differs, and a quarter of each masks (MG-3).
static void tiles_make(void)
{
    for (int i = 0; i < TILES; i++) {
        uint8_t *p = tiles + (size_t)i * TILE;
        memset(p, 0, 9);
        put_le16(p + 4, PIX);
        put_le16(p + 6, PIX);
        for (int r = 0; r < PIX; r++) {
            for (int c = 0; c < PIX; c++) {
                p[9 + r * PIX + c] =
                    (r + c + i) % 4 == 0 ? 0 : (uint8_t)(1 + (3 * i + r + 7 * c) % 255);
            }
        }
    }
}

// Both the target and want CLEAR, no update pending.
static void screen_clear(void)
{
    memset(tgt->bits, CLEAR, (size_t)SW * SH);
    for (int i = 0; i < tgt->n_update; i++) {
        tgt->update[i].flag = 0;
    }
    memset(want, CLEAR, sizeof want);
}

// start(leaf), then the target current and clear, the tiles made, g_otc's view_rect, tile_lib and
// mask_shape set, the erase buffer on (1).
static bool screen(const char *leaf)
{
    if (!start(leaf)) {
        return false;
    }
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(SW, SH, 0, 8, 0x400, 10, &pos, &margin);
    if (tgt == NULL) {
        return false;
    }
    drawbuf_select(tgt);
    screen_clear();
    tiles_make();
    g_otc.view_rect = view_clip;
    g_otc.tile_lib = tiles;
    g_otc.mask_shape = mask_shape;
    g_drawbuf_erase_enabled = 1;
    return true;
}

// Nothing saved under or marked dirty: the erase stack empty, no update pending.
static bool untouched(void)
{
    if (tgt->n_erase != 0) {
        return false;
    }
    for (int i = 0; i < tgt->n_update; i++) {
        if (tgt->update[i].flag != 0) {
            return false;
        }
    }
    return true;
}

// The test's MSH blit into want, of an unpacked image (type 0 opaque; type 1 the first pixel's
// colour transparent), clipped to *clip: 0 outside, 1 clipped, 2 whole.
static int blit(const uint8_t *img, int x, int y, const RECT *clip)
{
    int w = le16(img + 4);
    int h = le16(img + 6);
    if ((img[8] & 8) != 0) {
        fprintf(stderr, "the test's blit has a packed image\n");
        exit(98);
    }
    if (x > clip->x2 || x + w - 1 < clip->x1 || y > clip->y2 || y + h - 1 < clip->y1) {
        return 0;
    }
    int result = 2;
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            int px = x + i;
            int py = y + j;
            if (px < clip->x1 || px > clip->x2 || py < clip->y1 || py > clip->y2) {
                result = 1;
                continue;
            }
            uint8_t v = img[9 + j * w + i];
            if ((img[8] & 1) != 0 && v == img[9]) {
                continue;
            }
            want[py * SW + px] = v;
        }
    }
    return result;
}

// The first pixel where the target differs from want, -1 when none; it on stderr.
static long first_diff(void)
{
    for (long i = 0; i < (long)SW * SH; i++) {
        if (tgt->bits[i] != want[i]) {
            fprintf(stderr, "pixel (%ld, %ld) is %02X, want %02X\n", i % SW, i / SW, tgt->bits[i],
                    want[i]);
            return i;
        }
    }
    return -1;
}

// The 24 x 24 block at (x, y) of the target is tile t's pixels.
static bool block_is(int x, int y, int t)
{
    const uint8_t *p = tiles + (size_t)t * TILE + 9;
    for (int r = 0; r < PIX; r++) {
        if (memcmp(tgt->bits + (size_t)(y + r) * SW + x, p + r * PIX, PIX) != 0) {
            return false;
        }
    }
    return true;
}

// A cell's place in the view at (vx, vy): its pixels' top-left corner.
static int cell_px(int x, int vx) { return (x - vx) * PIX + 8; }
static int cell_py(int y, int vy) { return (y - vy) * PIX + 7; }

// The re-centred view (otc-fight.md "Coordinates and the view"): the cell (x - 3, y - 3), row and
// column 3, moved into rows 2 to h - 11 and columns 2 to w - 11, each step moving the row or the
// column the other way.
static void recentre(int w, int h, int x, int y, int *cell, int *row, int *col)
{
    int cx = x - 3;
    int cy = y - 3;
    *row = 3;
    *col = 3;
    while (cy < 2) {
        cy++;
        (*row)--;
    }
    while (cy > h - 11) {
        cy--;
        (*row)++;
    }
    while (cx < 2) {
        cx++;
        (*col)--;
    }
    while (cx > w - 11) {
        cx--;
        (*col)++;
    }
    *cell = cx + cy * w;
}

// A cell that blocks sight (otc-fight.md "Visibility").
static bool opaque(uint8_t f)
{
    return ((f & 0x01) != 0 && (f & 0x10) == 0) || ((f & 0x02) != 0 && (f & 0x20) == 0) ||
           (f & 0x08) != 0;
}

// m's flags, row by row, in a block of malloc's.
static uint8_t *flags_copy(const OML_LEVEL *m)
{
    size_t n = (size_t)m->h.width * m->h.height;
    uint8_t *f = malloc(n);
    if (f == NULL) {
        exit(98);
    }
    for (size_t i = 0; i < n; i++) {
        f[i] = m->cells[i].flags;
    }
    return f;
}

// The test's model of otc-fight.md's "Visibility" on f, a copy of m's flags: with clear, the 9 x 8
// cells from (vx - 1, vy - 1) lose 4 and 80h (map_draw_tiles'); the centre (cx, cy) loses 1 and 8,
// a door gains 20h; the flood over the cells inside the map, the window (vx - 2, vx + 8) x
// (vy - 2, vy + 7) exclusive, not visible and not opaque; the walls: in the 9 x 8, 40h gives 80h
// and a flooded cell 80h to its 8 opaque neighbours; there 80h gives 4; the centre's 1 and 8 back.
// Neighbours in 2D: the cases keep the 9 x 8 and its border inside the map.
static void vis_model(const OML_LEVEL *m, uint8_t *f, int vcell, int cx, int cy, bool clear)
{
    int w = m->h.width;
    int h = m->h.height;
    int vx = vcell % w;
    int vy = vcell / w;
    if (clear) {
        for (int y = vy - 1; y <= vy + 6; y++) {
            for (int x = vx - 1; x <= vx + 7; x++) {
                f[y * w + x] &= (uint8_t)~0x84;
            }
        }
    }
    if (cx < 0 || cy < 0 || cx >= w || cy >= h) {
        exit(98); // a broken fixture: the centre outside the map
    }
    // f holds width x height flags (flags_copy); the analyzer does not tie its size to the header.
    // NOLINTNEXTLINE(clang-analyzer-security.ArrayBound)
    uint8_t c0 = f[cy * w + cx];
    uint8_t *c = &f[cy * w + cx];
    *c = (uint8_t)(*c & ~(c0 & 0x09));
    if ((c0 & 0x02) != 0) {
        *c |= 0x20;
    }
    int *stack = malloc(sizeof(int) * 2 * (4 * (size_t)w * h + 1));
    if (stack == NULL) {
        exit(98);
    }
    int n = 0;
    stack[n++] = cx;
    stack[n++] = cy;
    while (n > 0) {
        int y = stack[--n];
        int x = stack[--n];
        if (x < 0 || y < 0 || x >= w || y >= h) {
            continue;
        }
        uint8_t *p = &f[y * w + x];
        if ((*p & 4) != 0 || opaque(*p) || x <= vx - 2 || x >= vx + 8 || y <= vy - 2 ||
            y >= vy + 7) {
            continue;
        }
        *p |= 4;
        const int dx[4] = {0, 0, -1, 1};
        const int dy[4] = {1, -1, 0, 0};
        for (int k = 0; k < 4; k++) {
            stack[n++] = x + dx[k];
            stack[n++] = y + dy[k];
        }
    }
    free(stack);
    for (int y = vy - 1; y <= vy + 6; y++) {
        for (int x = vx - 1; x <= vx + 7; x++) {
            uint8_t *p = &f[y * w + x];
            if ((*p & 0x40) != 0) {
                *p |= 0x80;
            }
            if ((*p & 4) == 0) {
                continue;
            }
            for (int ny = y - 1; ny <= y + 1; ny++) {
                for (int nx = x - 1; nx <= x + 1; nx++) {
                    if ((nx != x || ny != y) && opaque(f[ny * w + nx])) {
                        f[ny * w + nx] |= 0x80;
                    }
                }
            }
        }
    }
    for (int y = vy - 1; y <= vy + 6; y++) {
        for (int x = vx - 1; x <= vx + 7; x++) {
            if ((f[y * w + x] & 0x80) != 0) {
                f[y * w + x] |= 4;
            }
        }
    }
    *c |= (uint8_t)(c0 & 0x09);
}

// Every cell's flags of m equal f's; the first difference on stderr.
static bool flags_are(const OML_LEVEL *m, const uint8_t *f)
{
    int w = m->h.width;
    for (int i = 0; i < w * m->h.height; i++) {
        if (m->cells[i].flags != f[i]) {
            fprintf(stderr, "cell (%d, %d): flags %02X, want %02X\n", i % w, i / w,
                    m->cells[i].flags, f[i]);
            return false;
        }
    }
    return true;
}

// A figure position at (x, y), size 1 x 1, level 1 and deck 1.
static FIGURE_POS pos_at(int x, int y)
{
    FIGURE_POS p;
    memset(&p, 0, sizeof p);
    p.x = (int16_t)x;
    p.y = (int16_t)y;
    p.width = 1;
    p.height = 1;
    p.level = 1;
    p.deck = 1;
    return p;
}

// ------------------------------------------------------------------- the cell, the view

// MC-1: the accessor's cells: 0, w x h - 1 and 13, the next row's first.
UTEST(map, MC_1_cell_index)
{
    ASSERT_TRUE(start("mc1"));
    OML_LEVEL *m = grid(13, 13, '.', NULL, 0);
    EXPECT_TRUE(deck_oml_cell(m, 0, "MC-1") == &m->cells[0]);
    EXPECT_TRUE(deck_oml_cell(m, 168, "MC-1") == &m->cells[168]);
    EXPECT_TRUE(deck_oml_cell(m, 13, "MC-1") == at(m, 0, 1));
}

// MM-1: the cross at (5, 4) in view (2, 2): four 9-pixel strokes round (X + 20, Y + 19), its
// centre and the pixels past each end untouched; nothing marked.
UTEST(map, MM_1_target_mark)
{
    ASSERT_TRUE(screen("mm1"));
    g_otc.map = grid(24, 16, '.', NULL, 0);
    g_otc.view_cell = 2 * 24 + 2;
    map_draw_target_mark(9, 5, 4);
    const int bx = 3 * PIX;
    const int by = 2 * PIX;
    for (int k = 10; k <= 18; k++) {
        want[(by + 19) * SW + bx + k] = 9;
        want[(by + 19) * SW + bx + k + 12] = 9;
        want[(by + k - 1) * SW + bx + 20] = 9;
        want[(by + k + 11) * SW + bx + 20] = 9;
    }
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(CLEAR), N(tgt->bits[(by + 19) * SW + bx + 20]));
    EXPECT_EQ(N(9), N(g_gfx_color));
    EXPECT_TRUE(untouched());
}

// The view at (vx, vy) of g_otc.map, its row and column 9.
static void view_set(int vx, int vy)
{
    g_otc.view_cell = (int16_t)(vy * g_otc.map->h.width + vx);
    g_otc.view_row = 9;
    g_otc.view_col = 9;
}

// combat_view_center(x, y) from view (vx, vy): kept with row y - vy and column x - vx, or
// re-centred.
static bool center_is(int vx, int vy, int x, int y, bool keep)
{
    int w = g_otc.map->h.width;
    view_set(vx, vy);
    combat_view_center((int16_t)x, (int16_t)y);
    int cell = vy * w + vx;
    int row = y - vy;
    int col = x - vx;
    if (!keep) {
        recentre(w, g_otc.map->h.height, x, y, &cell, &row, &col);
    }
    if (g_otc.view_cell != cell || g_otc.view_row != row || g_otc.view_col != col) {
        fprintf(stderr, "center (%d, %d) from (%d, %d): %d/%d/%d, want %d/%d/%d\n", x, y, vx, vy,
                g_otc.view_cell, g_otc.view_row, g_otc.view_col, cell, row, col);
        return false;
    }
    return true;
}

// combat_view_follow at (x, y) with margin from view (vx, vy): kept (view, row and column
// untouched), or re-centred.
static bool follow_is(int margin, int vx, int vy, int x, int y, bool keep)
{
    int w = g_otc.map->h.width;
    view_set(vx, vy);
    g_otc.margin = (int16_t)margin;
    FIGURE_POS p = pos_at(x, y);
    combat_view_follow(&p);
    int cell = vy * w + vx;
    int row = 9;
    int col = 9;
    if (!keep) {
        recentre(w, g_otc.map->h.height, x, y, &cell, &row, &col);
    }
    if (g_otc.view_cell != cell || g_otc.view_row != row || g_otc.view_col != col) {
        fprintf(stderr, "follow (%d, %d) from (%d, %d): %d/%d/%d, want %d/%d/%d\n", x, y, vx, vy,
                g_otc.view_cell, g_otc.view_row, g_otc.view_col, cell, row, col);
        return false;
    }
    return true;
}

// MV-1: the keep test's bounds on 24 x 16 (rows 2-5, columns 2-13).
UTEST(map, MV_1_center_keep)
{
    ASSERT_TRUE(start("mv1"));
    g_otc.map = grid(24, 16, '.', NULL, 0);
    EXPECT_TRUE(center_is(5, 3, 6, 4, true));
    EXPECT_TRUE(center_is(5, 3, 10, 7, true));
    EXPECT_TRUE(center_is(5, 3, 5, 4, false));
    EXPECT_TRUE(center_is(5, 3, 11, 4, false));
    EXPECT_TRUE(center_is(5, 3, 6, 3, false));
    EXPECT_TRUE(center_is(5, 3, 6, 8, false));
    EXPECT_TRUE(center_is(5, 1, 6, 2, false));
    EXPECT_TRUE(center_is(5, 2, 6, 3, true));
    EXPECT_TRUE(center_is(5, 5, 6, 6, true));
    EXPECT_TRUE(center_is(5, 6, 6, 7, false));
    EXPECT_TRUE(center_is(1, 3, 2, 4, false));
    EXPECT_TRUE(center_is(2, 3, 3, 4, true));
    EXPECT_TRUE(center_is(13, 3, 14, 4, true));
    EXPECT_TRUE(center_is(14, 3, 15, 4, false));
}

// MV-2: the re-centring's values on 24 x 16 from view 0.
UTEST(map, MV_2_recentre)
{
    ASSERT_TRUE(start("mv2"));
    g_otc.map = grid(24, 16, '.', NULL, 0);
    const int xy[3][2] = {{3, 3}, {20, 14}, {8, 4}};
    const int cell[3] = {50, 133, 53};
    const int row[3] = {1, 9, 2};
    const int col[3] = {1, 7, 3};
    for (int k = 0; k < 3; k++) {
        view_set(0, 0);
        combat_view_center((int16_t)xy[k][0], (int16_t)xy[k][1]);
        EXPECT_EQ(N(cell[k]), N(g_otc.view_cell));
        EXPECT_EQ(N(row[k]), N(g_otc.view_row));
        EXPECT_EQ(N(col[k]), N(g_otc.view_col));
    }
}

// MV-3: the follow test's bounds (margin 2 from view (2, 2): x 5-6, y 5); view 0 kept (CP_305
// C-3); its limits on the view plus the margin.
UTEST(map, MV_3_follow)
{
    ASSERT_TRUE(start("mv3"));
    g_otc.map = grid(24, 16, '.', NULL, 0);
    EXPECT_TRUE(follow_is(2, 2, 2, 5, 5, true));
    EXPECT_TRUE(follow_is(2, 2, 2, 6, 5, true));
    EXPECT_TRUE(follow_is(2, 2, 2, 4, 5, false));
    EXPECT_TRUE(follow_is(2, 2, 2, 7, 5, false));
    EXPECT_TRUE(follow_is(2, 2, 2, 5, 4, false));
    EXPECT_TRUE(follow_is(2, 2, 2, 5, 6, false));
    EXPECT_TRUE(follow_is(2, 0, 0, 3, 3, true));
    EXPECT_TRUE(follow_is(1, 0, 0, 2, 2, false));
    EXPECT_EQ(N(50), N(g_otc.view_cell));
    EXPECT_EQ(N(0), N(g_otc.view_row));
    EXPECT_EQ(N(0), N(g_otc.view_col));
    EXPECT_TRUE(follow_is(2, 11, 3, 14, 6, true));
    EXPECT_TRUE(follow_is(2, 12, 3, 15, 6, false));
    EXPECT_TRUE(follow_is(2, 2, 3, 5, 6, true));
    EXPECT_TRUE(follow_is(2, 2, 4, 5, 7, false));
}

// MV-4: 13 rows or 13 columns: the clamp's limits 2-2, no hang.
UTEST(map, MV_4_thirteen)
{
    ASSERT_TRUE(start("mv4"));
    g_otc.map = grid(24, 13, '.', NULL, 0);
    EXPECT_TRUE(center_is(0, 0, 5, 9, false));
    EXPECT_EQ(N(50), N(g_otc.view_cell));
    EXPECT_EQ(N(7), N(g_otc.view_row));
    EXPECT_TRUE(follow_is(2, 0, 0, 5, 9, false));
    g_otc.map = grid(13, 16, '.', NULL, 0);
    EXPECT_TRUE(center_is(0, 0, 9, 5, false));
    EXPECT_EQ(N(2 * 13 + 2), N(g_otc.view_cell));
    EXPECT_EQ(N(7), N(g_otc.view_col));
    EXPECT_TRUE(follow_is(2, 0, 0, 9, 5, false));
}

// ------------------------------------------------------------- the animations, the handler

// MA-1: the three modes' steps, delay 0; the frame against the count as a byte.
UTEST(map, MA_1_anim_step)
{
    ASSERT_TRUE(start("ma1"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    OML_DANIM *d = danims_new(m, 7);
    const uint8_t mode[7] = {0, 0, 1, 1, 3, 3, 0};
    const int8_t frame[7] = {1, 2, 1, 0, 1, 2, 127};
    const uint8_t count[7] = {3, 3, 3, 3, 3, 3, 128};
    for (int k = 0; k < 7; k++) {
        d[k].mode = mode[k];
        d[k].frame = frame[k];
        d[k].frame_count = count[k];
    }
    g_otc.map = m;
    combat_anims_step();
    const int8_t frame2[7] = {2, 0, 0, 1, 2, 1, 0};
    const uint8_t mode2[7] = {0, 0, 1, 3, 3, 1, 0};
    for (int k = 0; k < 7; k++) {
        EXPECT_EQ(N(frame2[k]), N(d[k].frame));
        EXPECT_EQ(N(mode2[k]), N(d[k].mode));
    }
}

// MA-2: the delay against the ticks since the last step (elapsed delay - 1 / delay, 0 / 1, across
// the wrap); the 50th's tick; 51 danims with the 51st delay 0.
UTEST(map, MA_2_anim_delays)
{
    ASSERT_TRUE(start("ma2"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    OML_DANIM *d = danims_new(m, 4);
    const uint8_t delay[4] = {5, 5, 1, 1};
    const uint16_t last[4] = {96, 95, 100, 99};
    for (int k = 0; k < 4; k++) {
        d[k].frame_count = 3;
        d[k].delay = delay[k];
        g_otc.danim_ticks[k] = last[k];
    }
    g_otc.map = m;
    g_timer_ticks = 100;
    combat_anims_step();
    const int8_t frame2[4] = {0, 1, 0, 1};
    const uint16_t last2[4] = {96, 100, 100, 100};
    for (int k = 0; k < 4; k++) {
        EXPECT_EQ(N(frame2[k]), N(d[k].frame));
        EXPECT_EQ(N(last2[k]), N(g_otc.danim_ticks[k]));
    }
    d[0].delay = 4;
    d[0].frame = 0;
    g_otc.danim_ticks[0] = 0xFFFE;
    g_timer_ticks = 2;
    combat_anims_step();
    EXPECT_EQ(N(1), N(d[0].frame));
    EXPECT_EQ(N(2), N(g_otc.danim_ticks[0]));

    m = grid(24, 16, '.', NULL, 0);
    d = danims_new(m, 50);
    for (int k = 0; k < 50; k++) {
        d[k].frame_count = 3;
    }
    d[49].delay = 1;
    g_otc.danim_ticks[49] = 1;
    g_otc.map = m;
    combat_anims_step();
    EXPECT_EQ(N(1), N(d[49].frame));
    EXPECT_EQ(N(2), N(g_otc.danim_ticks[49]));

    m = grid(24, 16, '.', NULL, 0);
    d = danims_new(m, 51);
    for (int k = 0; k < 51; k++) {
        d[k].frame_count = 3;
    }
    g_otc.map = m;
    combat_anims_step();
    EXPECT_EQ(N(1), N(d[50].frame));
}

// MA-3: the spell's animation only while a target is chosen; its delay, anim10's and anim11's
// against their ticks.
UTEST(map, MA_3_spell_and_clouds)
{
    ASSERT_TRUE(start("ma3"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    (void)danims_new(m, 0);
    g_otc.map = m;
    g_otc.spell_anim.frame_count = 3;
    g_otc.anim10.frame_count = 4;
    g_otc.anim10.delay = 0x10;
    g_otc.anim_ticks[0] = 100 - 0x0F;
    g_otc.anim11.frame_count = 3;
    g_otc.anim11.delay = 10;
    g_otc.anim_ticks[1] = 90;
    g_timer_ticks = 100;
    combat_anims_step();
    EXPECT_EQ(N(0), N(g_otc.spell_anim.frame));
    EXPECT_EQ(N(0), N(g_otc.anim10.frame));
    EXPECT_EQ(N(85), N(g_otc.anim_ticks[0]));
    EXPECT_EQ(N(1), N(g_otc.anim11.frame));
    EXPECT_EQ(N(100), N(g_otc.anim_ticks[1]));

    g_otc.target_mode = 1;
    g_timer_ticks = 101;
    combat_anims_step();
    EXPECT_EQ(N(1), N(g_otc.spell_anim.frame));
    EXPECT_EQ(N(1), N(g_otc.anim10.frame));
    EXPECT_EQ(N(101), N(g_otc.anim_ticks[0]));
    EXPECT_EQ(N(1), N(g_otc.anim11.frame));
    EXPECT_EQ(N(100), N(g_otc.anim_ticks[1]));

    g_otc.spell_anim.delay = 3;
    g_otc.spell_anim_tick = 100;
    g_timer_ticks = 102;
    combat_anims_step();
    EXPECT_EQ(N(1), N(g_otc.spell_anim.frame));
    EXPECT_EQ(N(100), N(g_otc.spell_anim_tick));
    g_timer_ticks = 103;
    combat_anims_step();
    EXPECT_EQ(N(2), N(g_otc.spell_anim.frame));
    EXPECT_EQ(N(103), N(g_otc.spell_anim_tick));
}

// Entries F0h-F7h and F8h-FFh of g_palette rotated up by one against old, the rest as old.
static bool rotated(const uint8_t *old)
{
    for (int e = 0; e < 0xF0; e++) {
        for (int c = 0; c < 3; c++) {
            if (g_palette[e * 3 + c] != old[e * 3 + c]) {
                return false;
            }
        }
    }
    for (int run = 0xF0; run <= 0xF8; run += 8) {
        for (int k = 0; k < 8; k++) {
            for (int c = 0; c < 3; c++) {
                if (g_palette[(run + k) * 3 + c] != old[(run + (k + 7) % 8) * 3 + c]) {
                    return false;
                }
            }
        }
    }
    return true;
}

// MT-1: the ticks, the palette on an odd count before, the danims, the music, g_timer_ticked.
UTEST(map, MT_1_tick_handler)
{
    ASSERT_TRUE(start("mt1"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    OML_DANIM *d = danims_new(m, 1);
    d[0].frame_count = 3;
    g_otc.map = m;
    uint8_t pal[768];
    for (int i = 0; i < 768; i++) {
        pal[i] = (uint8_t)((i * 7 + i / 3) & 0x3F);
    }
    video_set_palette(pal);
    g_prefs.music = 1;
    g_otc.song = 7;
    g_otc.ticks = 4;
    g_timer_ticked = 0;
    combat_tick_handler();
    EXPECT_STREQ("play 0", rec_text()); // [DR-1.0.1 #376] MA-1: Mel down, song 7 wraps to 0
    EXPECT_EQ(N(5), N(g_otc.ticks));
    EXPECT_EQ(0, memcmp(g_palette, pal, sizeof pal));
    EXPECT_EQ(0, memcmp(host_dac(), pal, sizeof pal));
    EXPECT_EQ(N(1), N(d[0].frame));
    EXPECT_EQ(N(7), N(g_timer_ticked));
    EXPECT_EQ(N(0), N(g_otc.song));

    uint8_t old[768];
    memcpy(old, g_palette, sizeof old);
    g_otc.song = 6;
    g_timer_ticked = 0;
    g_rec_n = 0; // [DR-1.0.1 #376]
    combat_tick_handler();
    EXPECT_STREQ("play 6", rec_text()); // [DR-1.0.1 #376] MA-1: song 6 kept
    EXPECT_EQ(N(6), N(g_otc.ticks));
    EXPECT_TRUE(rotated(old));
    EXPECT_EQ(N(old[0xF7 * 3]), N(g_palette[0xF0 * 3]));
    EXPECT_EQ(N(old[0xFE * 3 + 2]), N(g_palette[0xFF * 3 + 2]));
    EXPECT_EQ(0, memcmp(host_dac(), g_palette, sizeof g_palette));
    EXPECT_EQ(N(2), N(d[0].frame));
    EXPECT_EQ(N(7), N(g_timer_ticked));
    EXPECT_EQ(N(6), N(g_otc.song));

    memcpy(old, g_palette, sizeof old);
    g_otc.ticks = 0xFFFF;
    g_prefs.music = 0;
    g_otc.song = 7;
    g_rec_n = 0; // [DR-1.0.1 #376]
    combat_tick_handler();
    EXPECT_STREQ("", rec_text()); // [DR-1.0.1 #376] MA-1: music off, no call
    EXPECT_EQ(N(0), N(g_otc.ticks));
    EXPECT_TRUE(rotated(old));
    EXPECT_EQ(0, memcmp(host_dac(), g_palette, sizeof g_palette));
    EXPECT_EQ(N(0), N(d[0].frame));
    EXPECT_EQ(N(7), N(g_otc.song));
}

// [DR-1.0.1 #376] CP_376 D-2, a song that plays (TA-1.0.1.12 §4.10, AD-14): songs 3, 7 and 0 of 12
// ticks each and the library in the case's installation, Mel started in virtual time and song
// played; true when it plays. The record is cleared after.
static bool song_playing(int16_t song)
{
    static const uint8_t lib[2][2] = {{0, 0}, {1, 0}};
    static const int songs[3] = {3, 7, 0};
    for (int i = 0; i < 3; i++) {
        if (!audio_test_write_song(game, songs[i], 12, lib, 2)) {
            return false;
        }
    }
    if (!audio_test_write_library(game, lib, 2) || !content_set_installation(game)) {
        return false;
    }
    sound_init();
    mel_music_play(song);
    g_rec_n = 0;
    return mel_music_is_playing() != 0;
}

// [DR-1.0.1 #376] A second of port time on: a song's 12 ticks have ended.
static void second_later(void) { host_advance_to_ns(host_time_ns() + 1000000000ULL); }

// [DR-1.0.1 #376] MA-2, MA-3 (CP_376 §4, D-2): music on, the fight's song playing: a tick plays
// none and keeps song 7; a second later, the song ended, a tick replays song 3, and song 7 wraps
// to 0. Nothing fakes mel_music_is_playing.
UTEST(map, MT_4_music_playing)
{
    ASSERT_TRUE(start("mt4"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    OML_DANIM *d = danims_new(m, 1);
    d[0].frame_count = 3;
    g_otc.map = m;
    uint8_t pal[768];
    for (int i = 0; i < 768; i++) {
        pal[i] = (uint8_t)((i * 7 + i / 3) & 0x3F);
    }
    video_set_palette(pal);
    g_prefs.music = 1;

    // MA-2: song 3.
    g_otc.song = 3;
    ASSERT_TRUE(song_playing(3));
    combat_tick_handler();
    EXPECT_STREQ("", rec_text());
    EXPECT_EQ(N(3), N(g_otc.song));
    second_later();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    combat_tick_handler();
    EXPECT_STREQ("play 3", rec_text());
    EXPECT_EQ(N(3), N(g_otc.song));
    EXPECT_EQ(N(1), N(mel_music_is_playing()));

    // MA-3: song 7, wrapped only where none plays.
    g_otc.song = 7;
    mel_music_play(7);
    ASSERT_EQ(N(1), N(mel_music_is_playing()));
    g_rec_n = 0;
    combat_tick_handler();
    EXPECT_STREQ("", rec_text());
    EXPECT_EQ(N(7), N(g_otc.song));
    second_later();
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    combat_tick_handler();
    EXPECT_STREQ("play 0", rec_text());
    EXPECT_EQ(N(0), N(g_otc.song));
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    audio_reset();
}

// ------------------------------------------------------------------------ the visibility

// MO-1: each term of the opaque test on both sides.
UTEST(map, MO_1_opaque)
{
    const uint8_t flags[12] = {0x00, 0x01, 0x11, 0x02, 0x22, 0x12,
                               0x08, 0x28, 0x20, 0xC4, 0x31, 0x13};
    const int16_t result[12] = {0, 1, 0, 1, 0, 1, 1, 1, 0, 0, 0, 1};
    for (int k = 0; k < 12; k++) {
        EXPECT_EQ(N(result[k]), N(oml_flags_opaque(flags[k])));
    }
}

// MS-1's picture (x 0-10, y 0-9 of a 24 x 16 level, the rest '#'), the view (2, 2), the active
// figure on (3, 3): its rows, the cells visible (4: v) and in sight (80h: x) after map_draw_tiles.
static const char *const ms1_rows[10] = {"###########", "###########", "##....#####", "##....D...#",
                                         "##....#...#", "##.<###...#", "##/######*#", "#:::::#####",
                                         "###########", "###########"};
static const char *const ms1_seen[10] = {"...........", ".vvvvvv....", ".vvvvvv....", ".vvvvvv....",
                                         ".vvvvvv....", ".vvvvvv....", ".vvvvvv..v.", ".vvvvvv....",
                                         ".vvvvvv....", "..........."};
static const char *const ms1_sight[10] = {
    "...........", ".xxxxxx....", ".x....x....", ".x....x....", ".x....x....",
    ".x.xxxx....", "xx.xxxx..x.", "x.....x....", "xxxxxxx....", "..........."};

// MS-1: the flood through 00h, 11h and the open door; the walls, the closed door and the stairs
// round it, diagonals too; the 41h cell; the hand-drawn picture and the model alike.
UTEST(map, MS_1_visibility_picture)
{
    ASSERT_TRUE(screen("ms1"));
    OML_LEVEL *m = grid(24, 16, '#', ms1_rows, 10);
    uint8_t *f = flags_copy(m);
    vis_model(m, f, 50, 3, 3, true);
    FIGURE_POS pos = pos_at(3, 3);
    g_otc.map = m;
    g_otc.view_cell = 50;
    g_otc.active_pos = &pos;
    map_draw_tiles(m, tiles, 50);
    int wrong = 0;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 24; x++) {
            bool in = y < 10 && x < 11;
            uint8_t flags = flag_of(in ? ms1_rows[y][x] : '#');
            if (in && ms1_seen[y][x] == 'v') {
                flags |= 0x04;
            }
            if (in && ms1_sight[y][x] == 'x') {
                flags |= 0x80;
            }
            if (at(m, x, y)->flags != flags && wrong++ == 0) {
                fprintf(stderr, "MS-1 (%d, %d): %02X, want %02X\n", x, y, at(m, x, y)->flags,
                        flags);
            }
        }
    }
    EXPECT_EQ(0, wrong);
    EXPECT_TRUE(flags_are(m, f));
    free(f);
}

// combat_vis_flood on st over m from (x, y) in the window (x_min, x_max) x (y_min, y_max).
static void flood(OML_LEVEL *m, int x, int y, int x_min, int x_max, int y_min, int y_max)
{
    memset(&st, 0, sizeof st);
    st.map = m;
    st.vis_x_min = (int16_t)x_min;
    st.vis_x_max = (int16_t)x_max;
    st.vis_y_min = (int16_t)y_min;
    st.vis_y_max = (int16_t)y_max;
    combat_vis_flood(&st, (int16_t)x, (int16_t)y);
}

// The cells of m with 4.
static int seen_count(const OML_LEVEL *m)
{
    int n = 0;
    for (int i = 0; i < m->h.width * m->h.height; i++) {
        n += (m->cells[i].flags & 4) != 0;
    }
    return n;
}

static OtcState otc_image;

// MS-2: the window on open floor at view (5, 4), on a local state (g_otc untouched); a wall past
// it in sight but not visible; the flood's map edges (no wrap to the next row) and window bounds.
UTEST(map, MS_2_window)
{
    ASSERT_TRUE(start("ms2"));
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    at(m, 13, 6)->flags = 0x01;
    FIGURE_POS pos = pos_at(7, 6);
    memset(&st, 0, sizeof st);
    st.map = m;
    st.view_cell = 4 * 24 + 5;
    st.active_pos = &pos;
    memcpy(&otc_image, &g_otc, sizeof otc_image);
    combat_vis_update(&st);
    EXPECT_EQ(0, memcmp(&otc_image, &g_otc, sizeof otc_image));
    EXPECT_EQ(N(3), N(st.vis_x_min));
    EXPECT_EQ(N(13), N(st.vis_x_max));
    EXPECT_EQ(N(2), N(st.vis_y_min));
    EXPECT_EQ(N(11), N(st.vis_y_max));
    int wrong = 0;
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 24; x++) {
            uint8_t flags = x >= 4 && x <= 12 && y >= 3 && y <= 10 ? 0x04 : 0x00;
            if (x == 13 && y == 6) {
                flags = 0x81;
            }
            wrong += at(m, x, y)->flags != flags;
        }
    }
    EXPECT_EQ(0, wrong);

    const char *const a[3] = {"######.......", ".############", "#############"};
    m = grid(13, 3, '.', a, 3);
    flood(m, 12, 0, -5, 100, -5, 100);
    EXPECT_EQ(7, seen_count(m));
    EXPECT_EQ(N(0x04), N(at(m, 6, 0)->flags));
    EXPECT_EQ(N(0x04), N(at(m, 12, 0)->flags));
    EXPECT_EQ(N(0x00), N(at(m, 0, 1)->flags));
    const char *const b[3] = {"############.", ".......######", "#############"};
    m = grid(13, 3, '.', b, 3);
    flood(m, 0, 1, -5, 100, -5, 100);
    EXPECT_EQ(7, seen_count(m));
    EXPECT_EQ(N(0x04), N(at(m, 6, 1)->flags));
    EXPECT_EQ(N(0x00), N(at(m, 12, 0)->flags));
    m = grid(13, 3, '.', NULL, 0);
    flood(m, 0, 0, -5, 100, -5, 100);
    EXPECT_EQ(39, seen_count(m));
    m = grid(13, 3, '.', NULL, 0);
    flood(m, 4, 0, 2, 6, -1, 1);
    EXPECT_EQ(3, seen_count(m));
    EXPECT_EQ(N(0x04), N(at(m, 3, 0)->flags));
    EXPECT_EQ(N(0x04), N(at(m, 5, 0)->flags));
    m = grid(13, 3, '.', NULL, 0);
    flood(m, 4, 1, -1, 13, 0, 2);
    EXPECT_EQ(13, seen_count(m));
    EXPECT_EQ(N(0x04), N(at(m, 0, 1)->flags));
    EXPECT_EQ(N(0x04), N(at(m, 12, 1)->flags));
}

// MS-3's level: 24 x 16 floor, column 5 a wall, (5, 5) c.
static OML_LEVEL *ms3_map(char c)
{
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    for (int y = 0; y < 16; y++) {
        at(m, 5, y)->flags = 0x01;
    }
    at(m, 5, 5)->flags = flag_of(c);
    return m;
}

// MS-3: the centre on a wall, stairs and a closed door: 1 and 8 back after the pass, the light
// through them on both sides, the door opened for good (22h); target_mode's centre the target.
UTEST(map, MS_3_centre)
{
    const char centre[3] = {'#', '<', 'D'};
    const uint8_t after[3] = {0x05, 0x0C, 0x26};
    for (int k = 0; k < 3; k++) {
        ASSERT_TRUE(start("ms3"));
        OML_LEVEL *m = ms3_map(centre[k]);
        uint8_t *f = flags_copy(m);
        vis_model(m, f, 50, 5, 5, false);
        FIGURE_POS pos = pos_at(5, 5);
        memset(&st, 0, sizeof st);
        st.map = m;
        st.view_cell = 50;
        st.active_pos = &pos;
        combat_vis_update(&st);
        EXPECT_TRUE(flags_are(m, f));
        EXPECT_EQ(N(after[k]), N(at(m, 5, 5)->flags));
        EXPECT_EQ(N(0x04), N(at(m, 1, 5)->flags));
        EXPECT_EQ(N(0x04), N(at(m, 9, 5)->flags));
        EXPECT_EQ(N(0x00), N(at(m, 0, 5)->flags));
        free(f);
    }
    ASSERT_TRUE(start("ms3"));
    OML_LEVEL *m = ms3_map('#');
    uint8_t *f = flags_copy(m);
    vis_model(m, f, 50, 7, 5, false);
    FIGURE_POS pos = pos_at(3, 5);
    memset(&st, 0, sizeof st);
    st.map = m;
    st.view_cell = 50;
    st.active_pos = &pos;
    st.target_mode = 1;
    st.target_x = 7;
    st.target_y = 5;
    combat_vis_update(&st);
    EXPECT_TRUE(flags_are(m, f));
    EXPECT_EQ(N(0x00), N(at(m, 3, 5)->flags));
    EXPECT_EQ(N(0x04), N(at(m, 7, 5)->flags));
    free(f);
}

// MS-4 (S): DNG0.OML level 0, the figure at S1C1.IPC's record 0, followed from view 0 with margin
// 2, then map_draw_tiles: the view as re-centred, every flag the model's.
UTEST(map, MS_4_sandbox)
{
    SANDBOX_CASE();
    ASSERT_TRUE(screen("ms4"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    Raw ipc = art("S1C1.IPC");
    ASSERT_TRUE(ipc.bytes != NULL && ipc.size >= IPC_POS_SIZE);
    ASSERT_TRUE(files_open("DNG0.OML", NULL));
    OML_LEVEL *m = map_new();
    ASSERT_EQ(N(0), N(oml_level_read(&st, 0, 0, m)));
    FIGURE_POS pos = pos_at((int16_t)le16(ipc.bytes), (int16_t)le16(ipc.bytes + 2));
    g_otc.map = m;
    g_otc.margin = 2;
    g_otc.view_cell = 0;
    g_otc.active_pos = &pos;
    combat_view_follow(&pos);
    int cell = 0;
    int row = 0;
    int col = 0;
    recentre(m->h.width, m->h.height, pos.x, pos.y, &cell, &row, &col);
    EXPECT_EQ(N(cell), N(g_otc.view_cell));
    EXPECT_EQ(N(row), N(g_otc.view_row));
    EXPECT_EQ(N(col), N(g_otc.view_col));
    uint8_t *f = flags_copy(m);
    vis_model(m, f, cell, pos.x, pos.y, true);
    map_draw_tiles(m, tiles, g_otc.view_cell);
    EXPECT_TRUE(flags_are(m, f));
    EXPECT_GT(seen_count(m), 20);
    free(f);
    oml_level_free(m);
    file_close(st.enemy_map_file);
    art_free(&ipc);
}

// ---------------------------------------------------------------------------- the tiles

// MD-1: the 7 x 6 blocks of view (2, 2), each its cell's tile (13 + index % 48), the closet's
// hidden floor (7, 5) tile 0, nothing outside the view; the erase buffer off, nothing marked.
UTEST(map, MD_1_tiles)
{
    ASSERT_TRUE(screen("md1"));
    const char *const rows[7] = {"", "", "", "", "......###", "......#.#", "......###"};
    OML_LEVEL *m = grid(24, 16, '.', rows, 7);
    for (int i = 0; i < 24 * 16; i++) {
        m->cells[i].tile = (uint8_t)(13 + i % 48);
    }
    FIGURE_POS pos = pos_at(3, 3);
    g_otc.map = m;
    g_otc.view_cell = 50;
    g_otc.active_pos = &pos;
    map_draw_tiles(m, tiles, 50);
    for (int r = 0; r < 6; r++) {
        for (int c = 0; c < 7; c++) {
            int x = 2 + c;
            int y = 2 + r;
            int t = x == 7 && y == 5 ? 0 : 13 + (y * 24 + x) % 48;
            (void)blit(tiles + (size_t)t * TILE, 8 + PIX * c, 7 + PIX * r, &whole);
        }
    }
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_TRUE(block_is(152, 127, 13 + (7 * 24 + 8) % 48));
    EXPECT_TRUE(block_is(8 + 5 * PIX, 7 + 3 * PIX, 0));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(untouched());
}

// MD-2: a closed, an open and a locked door, tile 14: 14, 15, 14.
UTEST(map, MD_2_doors)
{
    ASSERT_TRUE(screen("md2"));
    const char *const rows[4] = {"", "", "", "....D/L"};
    OML_LEVEL *m = grid(24, 16, '.', rows, 4);
    for (int x = 4; x <= 6; x++) {
        at(m, x, 3)->tile = 14;
    }
    FIGURE_POS pos = pos_at(3, 4);
    g_otc.map = m;
    g_otc.view_cell = 50;
    g_otc.active_pos = &pos;
    map_draw_tiles(m, tiles, 50);
    EXPECT_TRUE(block_is(56, 31, 14));
    EXPECT_TRUE(block_is(80, 31, 15));
    EXPECT_TRUE(block_is(104, 31, 14));
}

// MD-3's cases: J (8, 8) 41h with tile, R (9, 8), B (8, 9), L (7, 8) and A (8, 7) 41h (visible)
// or 01h (hidden), A's tile; J's drawn tile.
typedef struct JoinCase {
    uint8_t tile;
    bool r, b, l, a;
    uint8_t tile_a, drawn;
} JoinCase;

static const JoinCase joins[] = {
    {1, true, false, false, false, 0x10, 0x08},  {1, true, false, true, false, 0x10, 0x07},
    {1, true, true, false, false, 0x10, 0x01},   {1, false, false, false, false, 0x10, 0x0A},
    {1, false, true, false, false, 0x10, 0x0C},  {1, false, true, false, true, 0x10, 0x05},
    {1, false, true, false, true, 0x11, 0x0C},   {2, false, false, true, false, 0x10, 0x08},
    {2, false, true, false, false, 0x10, 0x08},  {2, false, true, true, false, 0x10, 0x02},
    {3, false, false, false, false, 0x10, 0x0C}, {3, true, false, false, false, 0x10, 0x03},
    {4, false, false, false, false, 0x10, 0x09}, {4, false, true, false, false, 0x10, 0x04},
    {5, false, false, false, false, 0x10, 0x0A}, {5, false, true, false, false, 0x10, 0x0C},
    {5, false, true, false, true, 0x10, 0x05},   {5, true, false, false, false, 0x10, 0x05},
    {6, false, false, false, false, 0x10, 0x0B}, {6, true, false, false, false, 0x10, 0x06},
    {7, false, false, false, false, 0x10, 0x08}, {7, false, false, true, false, 0x10, 0x0A},
    {7, true, false, true, false, 0x10, 0x07},   {0, false, false, false, false, 0x10, 0x00},
    {8, false, false, false, false, 0x10, 0x08}, {0x0B, false, false, false, false, 0x10, 0x0B},
};

// MD-3: the join table's branches, one call each, the active figure outside the window, view
// (5, 5): J's block at (80, 79).
UTEST(map, MD_3_joins)
{
    for (size_t k = 0; k < COUNT(joins); k++) {
        const JoinCase *j = &joins[k];
        ASSERT_TRUE(screen("md3"));
        OML_LEVEL *m = grid(24, 16, '#', NULL, 0);
        at(m, 8, 8)->flags = 0x41;
        at(m, 8, 8)->tile = j->tile;
        at(m, 9, 8)->flags = j->r ? 0x41 : 0x01;
        at(m, 8, 9)->flags = j->b ? 0x41 : 0x01;
        at(m, 7, 8)->flags = j->l ? 0x41 : 0x01;
        at(m, 8, 7)->flags = j->a ? 0x41 : 0x01;
        at(m, 8, 7)->tile = j->tile_a;
        FIGURE_POS pos = pos_at(0, 0);
        g_otc.map = m;
        g_otc.view_cell = 5 * 24 + 5;
        g_otc.active_pos = &pos;
        map_draw_tiles(m, tiles, 5 * 24 + 5);
        if (!block_is(80, 79, j->drawn)) {
            fprintf(stderr, "MD-3 case %zu: tile %u is not drawn %u\n", k, j->tile, j->drawn);
        }
        EXPECT_TRUE(block_is(80, 79, j->drawn));
    }
}

// MD-4: on a 13-wide level the view's 7th column at vx 7 is the next row's first cell (the linear
// walk): (0, 4), 41h, tile 40; (0, 5) hidden, tile 0.
UTEST(map, MD_4_linear_walk)
{
    ASSERT_TRUE(screen("md4"));
    OML_LEVEL *m = grid(13, 13, '.', NULL, 0);
    at(m, 0, 4)->flags = 0x41;
    at(m, 0, 4)->tile = 40;
    FIGURE_POS pos = pos_at(9, 5);
    g_otc.map = m;
    g_otc.view_cell = 3 * 13 + 7;
    g_otc.active_pos = &pos;
    map_draw_tiles(m, tiles, 3 * 13 + 7);
    EXPECT_TRUE(block_is(8, 7, 13));
    EXPECT_TRUE(block_is(152, 7, 40));
    EXPECT_TRUE(block_is(152, 31, 0));
}

// ----------------------------------------------------------------- dressings and danims

// MR-1: a DRESS-style library (entries 0-3: 10 x 6, 30 x 20, 10 x 6, 30 x 20) and dressings (a)
// on visible floor, dx -3; (b) hidden; (c) a visible wall, right and below visible; (d) right
// only; (e) below only; (f) clipped past x 175; (g) the last: (a), (c), (f) and (g) drawn.
UTEST(map, MR_1_dressings)
{
    static uint8_t dress[16 + 2 * (9 + 60) + 2 * (9 + 600)];
    ASSERT_TRUE(screen("mr1"));
    const uint32_t offs[4] = {16, 16 + 69, 16 + 69 + 609, 16 + 69 + 609 + 69};
    lib_table(dress, offs, 4);
    for (int e = 0; e < 4; e++) {
        (void)msh_put(dress + offs[e], e % 2 == 0 ? 10 : 30, e % 2 == 0 ? 6 : 20, (uint8_t)(e + 1));
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    const int lit[][3] = {{4, 3, 0x04}, {6, 4, 0x05}, {7, 4, 0x04}, {6, 5, 0x04}, {3, 5, 0x05},
                          {4, 5, 0x04}, {5, 6, 0x05}, {5, 7, 0x04}, {8, 6, 0x04}, {3, 7, 0x04}};
    for (size_t k = 0; k < COUNT(lit); k++) {
        at(m, lit[k][0], lit[k][1])->flags = (uint8_t)lit[k][2];
    }
    const int ds[7][5] = {{4, 3, -3, 2, 0}, {5, 3, 0, 0, 0},  {6, 4, 5, 3, 1}, {3, 5, 0, 0, 2},
                          {5, 6, 0, 0, 2},  {8, 6, 10, 0, 1}, {3, 7, 1, 1, 3}};
    OML_DRESSING *d = dressings_new(m, 7);
    for (int k = 0; k < 7; k++) {
        d[k].x = (int16_t)ds[k][0];
        d[k].y = (int16_t)ds[k][1];
        d[k].dx = (int16_t)ds[k][2];
        d[k].dy = (int16_t)ds[k][3];
        d[k].entry = (uint8_t)ds[k][4];
    }
    map_draw_dressings(m, dress, 50);
    const int drawn[4] = {0, 2, 5, 6};
    for (int k = 0; k < 4; k++) {
        const int *q = ds[drawn[k]];
        int r =
            blit(dress + offs[q[4]], cell_px(q[0], 2) + q[2], cell_py(q[1], 2) + q[3], &view_clip);
        EXPECT_EQ(N(drawn[k] == 5 ? 1 : 2), N(r));
    }
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(untouched());
}

// MR-2 (S): DNG0.OML level 0's dressings from DRESS0.LIB with every cell visible, view (5, 5):
// each drawn per the test's decode, always (GD-1.0.1 RL-10).
UTEST(map, MR_2_sandbox)
{
    SANDBOX_CASE();
    ASSERT_TRUE(screen("mr2"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    ASSERT_TRUE(files_open("DNG0.OML", NULL));
    OML_LEVEL *m = map_new();
    ASSERT_EQ(N(0), N(oml_level_read(&st, 0, 0, m)));
    ASSERT_EQ(N(0), N(m->h.dress_set));
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/DRESS0.LIB", game_dir());
    Raw lib = {NULL, 0};
    lib.bytes = host_load_file(path, &lib.size);
    ASSERT_TRUE(lib.bytes != NULL);
    int w = m->h.width;
    for (int i = 0; i < w * m->h.height; i++) {
        m->cells[i].flags |= 4;
    }
    int vx = 5;
    int vy = 5;
    map_draw_dressings(m, lib.bytes, (int16_t)(vy * w + vx));
    int shown = 0;
    for (int k = 0; k < m->h.dressing_count; k++) {
        const OML_DRESSING *d = &m->dressings[k];
        uint32_t off = le32(lib.bytes + (size_t)d->entry * 4);
        ASSERT_LT(off, (uint32_t)lib.size);
        shown += blit(lib.bytes + off, cell_px(d->x, vx) + d->dx, cell_py(d->y, vy) + d->dy,
                      &view_clip) != 0;
    }
    EXPECT_GT(shown, 10);
    EXPECT_EQ(N(-1), N(first_diff()));
    host_free(lib.bytes);
    oml_level_free(m);
    file_close(st.enemy_map_file);
}

// MN-1: TNM entry 2 of 3 frames (8 x 8, 10 x 6, 12 x 4): frame 2 the third image (the walk past
// two sizes), 0 and -1 frame 0; a hidden one not drawn.
UTEST(map, MN_1_danims)
{
    static uint8_t tnm[16 + 2 + (2 + 73) + (2 + 69) + (2 + 57)];
    ASSERT_TRUE(screen("mn1"));
    const uint32_t offs[4] = {0, 0, 16, 0};
    lib_table(tnm, offs, 4);
    put_le16(tnm + 16, 3);
    const int fw[3] = {8, 10, 12};
    const int fh[3] = {8, 6, 4};
    uint8_t *img[3];
    uint8_t *p = tnm + 18;
    for (int k = 0; k < 3; k++) {
        put_le16(p, (uint16_t)(9 + fw[k] * fh[k]));
        img[k] = p + 2;
        p += 2 + msh_put(p + 2, fw[k], fh[k], (uint8_t)(k + 1));
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    at(m, 4, 3)->flags = 0x04;
    at(m, 5, 3)->flags = 0x04;
    at(m, 6, 4)->flags = 0x04;
    const int dn[4][5] = {{4, 3, 1, 2, 2}, {5, 3, 0, 0, 0}, {6, 4, -2, 3, -1}, {4, 5, 0, 0, 0}};
    OML_DANIM *d = danims_new(m, 4);
    for (int k = 0; k < 4; k++) {
        d[k].x = (int16_t)dn[k][0];
        d[k].y = (int16_t)dn[k][1];
        d[k].dx = (int16_t)dn[k][2];
        d[k].dy = (int16_t)dn[k][3];
        d[k].frame = (int8_t)dn[k][4];
        d[k].frame_count = 3;
        d[k].entry = 2;
    }
    map_draw_danims(m, tnm, 50);
    (void)blit(img[2], cell_px(4, 2) + 1, cell_py(3, 2) + 2, &view_clip);
    (void)blit(img[0], cell_px(5, 2), cell_py(3, 2), &view_clip);
    (void)blit(img[0], cell_px(6, 2) - 2, cell_py(4, 2) + 3, &view_clip);
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    EXPECT_TRUE(untouched());
}

// MN-2: the clouds (39h, 3Ah) as anim10's frame 3 of a 4-frame 36 x 34 block, centred (-6, -5),
// on a hidden cell and any level; 38h, 3Bh and 0 not; the last (3Ah) clipped; the erase untouched.
UTEST(map, MN_2_clouds)
{
    static uint8_t block[4 * (2 + 1233)];
    static uint8_t tnm[4];
    static COMBAT_EFFECT fx[6] = {{4, 3, 0x39, 1, 5}, {5, 4, 0x3A, 1, 0}, {6, 4, 0x38, 1, 0},
                                  {3, 5, 0x3B, 1, 0}, {2, 2, 0x00, 0, 0}, {8, 7, 0x3A, 1, 0}};
    ASSERT_TRUE(screen("mn2"));
    for (int k = 0; k < 4; k++) {
        put_le16(block + k * 1235, 1233);
        (void)msh_put(block + k * 1235 + 2, 36, 34, (uint8_t)(k + 5));
    }
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    (void)danims_new(m, 0);
    g_otc.effects = fx;
    g_otc.effect_count = 6;
    g_otc.spellanm10 = block;
    g_otc.anim10.frame = 3;
    map_draw_danims(m, tnm, 50);
    const uint8_t *img = block + 3 * 1235 + 2;
    EXPECT_EQ(N(2), N(blit(img, cell_px(4, 2) - 6, cell_py(3, 2) - 5, &view_clip)));
    EXPECT_EQ(N(2), N(blit(img, cell_px(5, 2) - 6, cell_py(4, 2) - 5, &view_clip)));
    EXPECT_EQ(N(1), N(blit(img, cell_px(8, 2) - 6, cell_py(7, 2) - 5, &view_clip)));
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
}

// ------------------------------------------------------------------------- the figures

// MQ-1: the active figure's frame (the order's entry at order_pos), 2 x 1 at (4, 3) in view
// (2, 2): F0h for the player's, F8h for the computer's; nothing at able 0.
UTEST(map, MQ_1_active_frame)
{
    static FIGURE mq_figs[3];
    static COMBAT_ORDER order[3];
    static CHARACTER ch;
    ASSERT_TRUE(screen("mq1"));
    g_otc.map = grid(24, 16, '.', NULL, 0);
    g_otc.view_cell = 50;
    memset(mq_figs, 0, sizeof mq_figs);
    memset(order, 0, sizeof order);
    memset(&ch, 0, sizeof ch);
    mq_figs[1].able = 1;
    order[0].figure = 2;
    order[1].figure = 0;
    order[2].figure = 1;
    g_otc.figures = mq_figs;
    g_otc.figure_count = 3;
    g_otc.init_order = order;
    g_otc.order_pos = 2;
    FIGURE_POS pos = pos_at(4, 3);
    pos.width = 2;
    g_otc.active_pos = &pos;
    g_otc.active = &ch;
    for (int ai = 0; ai < 2; ai++) {
        screen_clear();
        ch.ai = (uint8_t)ai;
        figure_draw_active_frame();
        uint8_t color = ai == 0 ? 0xF0 : 0xF8;
        for (int x = 56; x <= 104; x++) {
            want[31 * SW + x] = color;
            want[55 * SW + x] = color;
        }
        for (int y = 31; y <= 55; y++) {
            want[y * SW + 56] = color;
            want[y * SW + 104] = color;
        }
        EXPECT_EQ(N(-1), N(first_diff()));
    }
    screen_clear();
    mq_figs[1].able = 0;
    figure_draw_active_frame();
    EXPECT_EQ(N(-1), N(first_diff()));
}

// MY-1: the fire shield (flags 2) on a 2 x 2 figure: anim11's frame 2 of a 3-frame 42 x 35 block
// in each cell at (-9, -5); flags 0, 1 and 4 nothing.
UTEST(map, MY_1_overlay)
{
    static uint8_t block[3 * (2 + 1479)];
    ASSERT_TRUE(screen("my1"));
    for (int k = 0; k < 3; k++) {
        put_le16(block + k * 1481, 1479);
        (void)msh_put(block + k * 1481 + 2, 42, 35, (uint8_t)(k + 7));
    }
    g_otc.spellanm11 = block;
    g_otc.anim11.frame = 2;
    FIGURE f;
    memset(&f, 0, sizeof f);
    f.flags = 2;
    f.pos.width = 2;
    f.pos.height = 2;
    figure_draw_overlay(&f, 48, 24);
    const uint8_t *img = block + 2 * 1481 + 2;
    for (int r = 0; r < 2; r++) {
        for (int c = 0; c < 2; c++) {
            (void)blit(img, 48 + PIX * c - 9 + 8, 24 + PIX * r - 5 + 7, &view_clip);
        }
    }
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    const uint8_t none[3] = {0, 1, 4};
    for (int k = 0; k < 3; k++) {
        screen_clear();
        g_drawbuf_erase_enabled = 1;
        f.flags = none[k];
        figure_draw_overlay(&f, 48, 24);
        EXPECT_EQ(N(-1), N(first_diff()));
        EXPECT_EQ(N(1), N(g_drawbuf_erase_enabled));
    }
}

// MK-1: the mask's 0 pixels (0, 300, 575) make the shape's the key (ABh); the rest and both
// headers untouched.
UTEST(map, MK_1_mask)
{
    uint8_t shape[TILE];
    uint8_t mask[TILE];
    uint8_t old[TILE];
    for (int i = 0; i < TILE; i++) {
        shape[i] = (uint8_t)(i * 3 + 1);
        mask[i] = i < 9 ? 0 : 1;
    }
    shape[9] = 0xAB;
    mask[9] = 0;
    mask[9 + 300] = 0;
    mask[9 + 575] = 0;
    memcpy(old, shape, sizeof old);
    icon_mask_with_tile(shape, mask);
    for (int i = 0; i < TILE; i++) {
        uint8_t v = i == 9 + 300 || i == 9 + 575 ? 0xAB : old[i];
        EXPECT_EQ(N(v), N(shape[i]));
    }
}

// The ICON-style library: 6 slots, entry k at 24 + k x ICON_ENTRY: 4 bytes, then frames 0-3 of
// 24 x 24, type 1, seed 4k + f + 1.
enum { ICON_SLOTS = 6, ICON_ENTRY = 4 + 4 * TILE };
static uint8_t icons[ICON_SLOTS * 4 + ICON_SLOTS * ICON_ENTRY];
static uint8_t overlay[3 * (2 + 1479)];
static FIGURE figs[8];
static CHARACTER active_ch;
static FONT *font_one;

// The identity font of tests/space/test_assign.c: a glyph's rows are its character's code, the
// lower half shifted left by 4; height 6, advance 4.
static FONT *font_make(void)
{
    enum { HEIGHT = 6, ADVANCE = 4 };
    uint8_t *b = calloc(98 + (size_t)96 * HEIGHT, 1);
    if (b == NULL) {
        exit(98);
    }
    b[0] = HEIGHT;
    b[1] = 1;
    for (int i = 0; i < 96; i++) {
        b[2 + i] = ADVANCE - 1;
        for (int r = 0; r < HEIGHT; r++) {
            b[98 + (size_t)i * HEIGHT + (size_t)r] =
                (uint8_t)(r < HEIGHT / 2 ? 0x20 + i : (0x20 + i) << 4);
        }
    }
    return (FONT *)b;
}

// The figures' scene: screen(leaf); a 24 x 16 level of visible floor, tile 20 + index % 30, view
// (2, 2), level 1 and deck 1; the icons; no figure; three officers; the active combatant without
// conditions; anim11's block (so that an overlay would show); the identity font.
static OML_LEVEL *figs_scene(const char *leaf)
{
    if (!screen(leaf)) {
        return NULL;
    }
    uint32_t offs[ICON_SLOTS];
    for (int k = 0; k < ICON_SLOTS; k++) {
        offs[k] = ICON_SLOTS * 4 + (uint32_t)k * ICON_ENTRY;
        memset(icons + offs[k], 0x5A, 4);
        for (int f = 0; f < 4; f++) {
            (void)msh_put(icons + offs[k] + 4 + f * TILE, PIX, PIX, (uint8_t)(4 * k + f + 1));
        }
    }
    lib_table(icons, offs, ICON_SLOTS);
    for (int k = 0; k < 3; k++) {
        put_le16(overlay + k * 1481, 1479);
        (void)msh_put(overlay + k * 1481 + 2, 42, 35, (uint8_t)(k + 7));
    }
    g_otc.spellanm11 = overlay;
    OML_LEVEL *m = grid(24, 16, '.', NULL, 0);
    for (int i = 0; i < 24 * 16; i++) {
        m->cells[i].flags = 0x04;
        m->cells[i].tile = (uint8_t)(20 + i % 30);
    }
    g_otc.map = m;
    g_otc.view_cell = 50;
    g_otc.level = 1;
    g_otc.deck = 1;
    memset(figs, 0, sizeof figs);
    g_otc.figures = figs;
    g_otc.figure_count = 0;
    g_otc.officer_count = 3;
    memset(&active_ch, 0, sizeof active_ch);
    g_otc.active = &active_ch;
    if (font_one == NULL) {
        font_one = font_make();
    }
    g_font = font_one;
    return m;
}

// Figure k at (x, y) of the scene's level and deck, alive, its icon slot; the count past it.
static FIGURE *fig_put(int k, int x, int y, uint8_t alive, uint8_t icon)
{
    FIGURE *f = &figs[k];
    memset(f, 0, sizeof *f);
    f->alive = alive;
    f->pos = pos_at(x, y);
    f->pos.icon = icon;
    if (g_otc.figure_count <= k) {
        g_otc.figure_count = (int16_t)(k + 1);
    }
    return f;
}

// The expected icon: slot's frame facing, where tile mask (not -1) has a 0 pixel the frame's key,
// blitted at (x, y)'s place in view (2, 2), clipped; the blit's result.
static int icon_model(int slot, int facing, int x, int y, int mask)
{
    uint8_t shape[TILE];
    memcpy(shape, icons + le32(icons + (size_t)slot * 4) + 4 + (size_t)facing * TILE, TILE);
    if (mask >= 0) {
        for (int i = 0; i < PIX * PIX; i++) {
            if (tiles[(size_t)mask * TILE + 9 + i] == 0) {
                shape[9 + i] = shape[9];
            }
        }
    }
    return blit(shape, cell_px(x, 2), cell_py(y, 2), &g_otc.view_rect);
}

// The digit ch in the identity font in colour 7 with the pen at (x, y).
static void digit_model(int x, int y, char ch)
{
    for (int r = 0; r < 6; r++) {
        uint8_t bits = r < 3 ? (uint8_t)ch : (uint8_t)((uint8_t)ch << 4);
        for (int c = 0; c < 8; c++) {
            if ((bits & (0x80 >> c)) != 0) {
                want[(y + r) * SW + x + c] = 7;
            }
        }
    }
}

// MG-1: the living pass: an invisible figure only with all; another level, another deck, a hidden
// cell, a dead one not; the 6th drawn.
UTEST(map, MG_1_which)
{
    for (int all = 0; all < 2; all++) {
        OML_LEVEL *m = figs_scene("mg1");
        ASSERT_TRUE(m != NULL);
        fig_put(0, 3, 3, 1, 2)->flags = 1;
        fig_put(1, 4, 3, 1, 4)->pos.level = 2;
        fig_put(2, 5, 3, 1, 4)->pos.deck = 0;
        (void)fig_put(3, 6, 3, 1, 4);
        at(m, 6, 3)->flags = 0x00;
        (void)fig_put(4, 3, 5, 0, 4);
        (void)fig_put(5, 5, 5, 1, 3);
        figures_draw_pass(icons, (int16_t)all, 0, 2, 2);
        if (all != 0) {
            (void)icon_model(2, 0, 3, 3, -1);
        }
        (void)icon_model(3, 0, 5, 5, -1);
        EXPECT_EQ(N(-1), N(first_diff()));
        EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
        EXPECT_TRUE(untouched());
    }
}

// MG-2: the dead pass: our officers only (side 0, first below officer_count), slot 0, or 1 when
// unconscious; the fire shield not drawn; a living one not.
UTEST(map, MG_2_dead)
{
    ASSERT_TRUE(figs_scene("mg2") != NULL);
    (void)fig_put(0, 3, 3, 0, 5);
    FIGURE *f = fig_put(1, 4, 3, 0, 5);
    f->first = 1;
    f->unconscious = 1;
    fig_put(2, 5, 3, 0, 5)->first = 2;
    fig_put(3, 6, 3, 0, 5)->first = 3;
    fig_put(4, 3, 5, 0, 5)->side = 1;
    fig_put(5, 4, 5, 0, 5)->flags = 2;
    (void)fig_put(6, 5, 5, 1, 3);
    figures_draw_pass(icons, 0, 1, 2, 2);
    (void)icon_model(0, 0, 3, 3, -1);
    (void)icon_model(1, 0, 4, 3, -1);
    (void)icon_model(0, 0, 5, 3, -1);
    (void)icon_model(0, 0, 4, 5, -1);
    EXPECT_EQ(N(-1), N(first_diff()));
}

// MG-3: facings 0 and 3; masked on cells 02h and 22h with tile + 2, 20h with tile + 1, not on 28h
// or 00h.
UTEST(map, MG_3_masks)
{
    OML_LEVEL *m = figs_scene("mg3");
    ASSERT_TRUE(m != NULL);
    const uint8_t flags[5] = {0x06, 0x26, 0x24, 0x2C, 0x04};
    const int facing[5] = {0, 3, 0, 3, 0};
    const int mask[5] = {22, 23, 23, -1, -1};
    for (int k = 0; k < 5; k++) {
        at(m, 3 + k, 3)->flags = flags[k];
        at(m, 3 + k, 3)->tile = (uint8_t)(20 + k);
        fig_put(k, 3 + k, 3, 1, 2)->pos.facing = (uint8_t)facing[k];
    }
    figures_draw_pass(icons, 0, 0, 2, 2);
    for (int k = 0; k < 5; k++) {
        EXPECT_EQ(N(2), N(icon_model(2, facing[k], 3 + k, 3, mask[k])));
    }
    EXPECT_EQ(N(-1), N(first_diff()));
}

// MG-4: the count of a group of 2 drawn whole: "2" in colour 7 at (X + 8, Y + 7 + 18), + 24 per
// row of a taller figure; none for 1, none when clipped.
UTEST(map, MG_4_count)
{
    ASSERT_TRUE(figs_scene("mg4") != NULL);
    (void)fig_put(0, 3, 3, 2, 2);
    (void)fig_put(1, 5, 3, 1, 3);
    fig_put(2, 4, 5, 2, 4)->pos.height = 2;
    figures_draw_pass(icons, 0, 0, 2, 2);
    (void)icon_model(2, 0, 3, 3, -1);
    digit_model(cell_px(3, 2), cell_py(3, 2) + 18, '2');
    (void)icon_model(3, 0, 5, 3, -1);
    (void)icon_model(4, 0, 4, 5, -1);
    digit_model(cell_px(4, 2), cell_py(5, 2) + 42, '2');
    EXPECT_EQ(N(-1), N(first_diff()));
    EXPECT_EQ(N(7), N(g_gfx_color));
    EXPECT_STREQ("2", g_sprintf_buf);

    ASSERT_TRUE(figs_scene("mg4") != NULL);
    g_otc.view_rect.x2 = 170;
    (void)fig_put(0, 8, 3, 3, 2);
    figures_draw_pass(icons, 0, 0, 2, 2);
    EXPECT_EQ(N(1), N(icon_model(2, 0, 8, 3, -1)));
    EXPECT_EQ(N(-1), N(first_diff()));
}

// MG-5: figures_draw: the dead first, the living on top; the invisible with condition 36h only.
UTEST(map, MG_5_figures)
{
    for (int on = 0; on < 2; on++) {
        ASSERT_TRUE(figs_scene("mg5") != NULL);
        (void)fig_put(0, 4, 4, 1, 3);
        (void)fig_put(1, 4, 4, 0, 5);
        fig_put(2, 6, 4, 1, 2)->flags = 1;
        if (on != 0) {
            active_ch.conditions[3].code = 0x36;
        }
        figures_draw(icons, 50);
        (void)icon_model(0, 0, 4, 4, -1);
        (void)icon_model(3, 0, 4, 4, -1);
        if (on != 0) {
            (void)icon_model(2, 0, 6, 4, -1);
        }
        EXPECT_EQ(N(-1), N(first_diff()));
    }
}

// MW-1: the walker on visible door, rail and plain cells, masked as a figure, without overlay or
// count; nothing on another level, another deck or a hidden cell.
UTEST(map, MW_1_walker)
{
    const uint8_t flags[3] = {0x06, 0x24, 0x04};
    const int facing[3] = {3, 0, 0};
    const int mask[3] = {22, 21, -1};
    for (int k = 0; k < 3; k++) {
        OML_LEVEL *m = figs_scene("mw1");
        ASSERT_TRUE(m != NULL);
        at(m, 4, 3)->flags = flags[k];
        at(m, 4, 3)->tile = 20;
        fig_put(0, 4, 3, 2, 3)->flags = 2;
        g_otc.walker = pos_at(4, 3);
        g_otc.walker.icon = 4;
        g_otc.walker.facing = (uint8_t)facing[k];
        walker_draw(icons, 50);
        EXPECT_EQ(N(2), N(icon_model(4, facing[k], 4, 3, mask[k])));
        EXPECT_EQ(N(-1), N(first_diff()));
        EXPECT_EQ(N(0), N(g_drawbuf_erase_enabled));
    }
    for (int k = 0; k < 3; k++) {
        OML_LEVEL *m = figs_scene("mw1");
        ASSERT_TRUE(m != NULL);
        g_otc.walker = pos_at(4, 3);
        g_otc.walker.icon = 4;
        if (k == 0) {
            g_otc.walker.level = 2;
        } else if (k == 1) {
            g_otc.walker.deck = 0;
        } else {
            at(m, 4, 3)->flags = 0x00;
        }
        walker_draw(icons, 50);
        EXPECT_EQ(N(-1), N(first_diff()));
    }
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_map: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
