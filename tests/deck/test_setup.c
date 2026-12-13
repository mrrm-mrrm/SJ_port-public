// [DR-1.0.1 #302] deck.setup (TA-1.0.1.10 §4.1, §4.3, §4.11, §8, AD-4, AD-8, AD-12; GD-1.0.1 PD-6,
// RL-1, RL-10; coding plan CP_302 §4, D-1 to D-5, D-8, D-11): game/deck's set-up, otc_main to
// combat_loop's call, combat_init and the functions it calls (SJ_decomp src/otc OVL00-OVL02;
// docs/game/otc-combat.md "The set-up", docs/formats/OML.md, LOCATIONS.md "IPC", LIB.md).
// [DR-1.0.1 #303] otc_main runs to its exec in a landing, the hook acting at "combat_loop", and
// CI-1's shutdown pass runs the ported combat_cleanup (coding plan CP_303 §4: OM-1, CI-1).
// [DR-1.0.1 #305] CI-1 runs the ported tick handler, CI-4 the ported view's follow (coding plan
// CP_305 §4: CI-1, CI-4). [DR-1.0.1 #309] combat_init runs the ported combat_initiative_roll, so
// CI-1, CI-4b and CI-5 check the order and its 29 draws; otc_main runs into the ported combat_loop,
// whose first combat_weapon_get (in its first turn) is OM-1's action and sets over (coding plan
// CP_309 §4: CI-1, CI-4b, CI-5, OM-1). [DR-1.0.1 #310] combat_init runs the ported
// crew_file_ac_update, whose reads of T-5.2's combat_item_read stub are counted apart from the log
// and checked against the test's model with each record's DEX entry (coding plan CP_310 §4: CI-1,
// CI-4, OM-1). [DR-1.0.1 #313] combat_item_read and combat_weapon_get are ported: the model reads
// the sandbox's ITEMS.ITM with char_combat_ac_update's rule, and OM-1's action is at the first
// "ai_turn", in a sandbox whose able first-turn combatants are all the computer's (coding plan
// CP_313 §4, R-1). [DR-1.0.1 #320] ai_turn is ported, so no stub lies on the first turn's path:
// OM-1's action is at the pause box, opened by an F10 pushed before otc_main, at its first call
// after combat_loop's start, and the loop returns after that poll, before the roll (coding plan
// CP_320 D-14).
//
// Every case starts from the program images, in virtual time on a fixed clock, with shutdown_init
// ([maintenance #389] no hook). Its scratch folder holds the save folder, the current game and an
// installation of the test's own files (little-endian, per OML.md, LOCATIONS.md and LIB.md); the
// "sandbox" cases take the sandbox's installation and copies of its current-game files instead
// (SJPORT_GAME_DIR, read at run time; skipped without it). The current game's records are written
// through game/world's codecs; BOARD.CRW goes to the hand-off store. The rule functions run on a
// local OtcState, PARTY and stream, and every such case checks g_otc, g_party and g_rand unchanged
// (TA-1.0.1.10 §4.11). The expectations come from the test's reads of the files' raw bytes and its
// own Borland model (s * 015A4E35h + 1, the draw (s >> 16) & 7FFFh); nothing expected is computed
// by src/. OM-1 alone runs in real time, in a process of its own (CTest deck.setup_OM_1,
// DECK_SETUP_REAL_TIME): virtual time has no mouse for otc_main's mouse_set_position and cursor.
//
// Built a second time with DECK_SETUP_EXITS as test_deck_setup_exits, whose setup_exit cases end
// the process; CTest runs each through tests/app/expect_exit.cmake and matches its stderr. Each
// writes "<ID> ok" before its call and "returned" after it, then exits 99 (98: a broken fixture);
// a sandbox case prints "SKIPPED:" and exits 0 without SJPORT_GAME_DIR. main refuses to run without
// SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [DR-1.0.1 #376] SE-1-SE-3 (TA-1.0.1.12 §4.10, §10 T-3.4, AD-14; GD-1.0.1 RL-14, §13; coding plan
// CP_376 §4): the call hook's record, set by start, holds every call Mel reports; start also brings
// Mel down. combat_init plays song 3 with PREFS.DAT's music on and none with it off; CI-1's
// lib_init starts Mel, so the sandbox's own song plays in virtual time and the tick handler's
// playing branch plays none; combat_init's Ctrl+S handler stops the music and the effects, and on
// again leaves the effects off, the next tick replaying song 3.
//
// [maintenance #389] deck_unported and its test hook are gone with the last stub (TA-1.0.1.10
// §4.12; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

// [DR-1.0.1 #376]
#include "audio/audio.h"
#include "audio/audio_test.h"
#include "engine/anim/anim.h"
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

#include <setjmp.h>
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

enum {
    // OML.md's and LIB.md's sizes.
    SLOTS = 256,
    TABLE = SLOTS * 4,
    HEADER = 22,
    CELL = 3,
    FRAME_HEADER = 9,
    // The test's ITEMS.ITM: records 0 to ITEMS_N - 1.
    ITEMS_N = 120,
    // The THAC0 of a warrior (class 4) at level 0 and 5 (shared.rules TH-1).
    THAC0_L0 = 20,
    THAC0_L5 = 16,
    PRESET_THAC0 = 99,
    PRESET_AI = 7,
    // The IPC files' records.
    IPC_N = 25,
    SEED = 0x2468
};

static const HostDateTime clock_1993 = {1993, 6, 1, 8, 0, 0, 0};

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

#ifndef DECK_SETUP_EXITS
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

// ----------------------------------------------------------------------------- the set-up

typedef struct Fixture {
    char root[PATH_LEN];
    char save[PATH_LEN];
    char current[PATH_LEN];
    char game[PATH_LEN];
} Fixture;

static Fixture fx;

// OM-1's own process (deck.setup_OM_1, DECK_SETUP_REAL_TIME set): real time, so that the host
// has a mouse, which virtual time, one-way for the process, takes away (host_mouse_present).
static bool real_time(void) { return getenv("DECK_SETUP_REAL_TIME") != NULL; }

// Every module the functions touch at its program image, virtual time at 0 on the fixed clock (but
// in real_time's process); leaf's scratch folder made with the save folder, the
// current game and an empty installation folder, the places set and no BOARD.CRW in the hand-off
// store. [maintenance #389]
static void pool_free_all(void);

static bool start(const char *leaf)
{
    pool_free_all();
    if (!host_init(true)) {
        return false;
    }
    if (!real_time()) {
        host_use_virtual_time(&clock_1993, NULL, NULL);
    }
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
    text_reset();
    anim_reset();
    gui_reset();
    world_reset();
    shared_reset();
    util_reset();
    deck_reset();
    audio_reset(); // [DR-1.0.1 #376] Mel down (CP_376 D-2), the record cleared and the hook set
    rec_start();
    memset(&fx, 0, sizeof fx);
    snprintf(fx.root, sizeof fx.root, "%s/%s", SCRATCH, leaf);
    snprintf(fx.save, sizeof fx.save, "%s/save", fx.root);
    snprintf(fx.current, sizeof fx.current, "%s/current", fx.root);
    snprintf(fx.game, sizeof fx.game, "%s/game", fx.root);
    if (!host_remove_tree(fx.root) || !host_make_dirs(fx.save) || !host_make_dirs(fx.current) ||
        !host_make_dirs(fx.game)) {
        return false;
    }
    FilesPlaces places = {fx.save, fx.current};
    files_set_places(&places);
    (void)files_unlink("BOARD.CRW");
    return true;
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

#ifndef DECK_SETUP_EXITS
static uint16_t le16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}
#endif

static void put_le16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void put_le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// ------------------------------------------------------------------------------- the files

typedef struct Raw {
    uint8_t *bytes;
    size_t size;
} Raw;

// Every Raw block is also held here until raw_free or the next case's start, so that a failed
// ASSERT's early return leaks nothing past its case.
enum { POOL_MAX = 64 };
static uint8_t *pool[POOL_MAX];

static void pool_free_all(void)
{
    for (size_t i = 0; i < POOL_MAX; i++) {
        free(pool[i]);
        pool[i] = NULL;
    }
}

static Raw raw_new(size_t size)
{
    Raw r = {calloc(size == 0 ? 1 : size, 1), size};
    if (r.bytes == NULL) {
        exit(98);
    }
    for (size_t i = 0; i < POOL_MAX; i++) {
        if (pool[i] == NULL) {
            pool[i] = r.bytes;
            return r;
        }
    }
    exit(98);
}

static void raw_free(Raw *r)
{
    for (size_t i = 0; i < POOL_MAX; i++) {
        if (pool[i] == r->bytes) {
            pool[i] = NULL;
        }
    }
    free(r->bytes);
    r->bytes = NULL;
}

// name through the game's namespace (the current game or the hand-off store), in 32 KB writes.
static bool put(const char *name, const void *bytes, size_t n)
{
    FILEOBJ *f = file_open(name, "w");
    if (f == NULL) {
        return false;
    }
    const uint8_t *p = bytes;
    size_t done = 0;
    while (done < n) {
        size_t k = n - done < 0x8000 ? n - done : 0x8000;
        if (file_write(f, p + done, (uint32_t)k) != k) {
            file_close(f);
            return false;
        }
        done += k;
    }
    file_close(f);
    return true;
}

#ifndef DECK_SETUP_EXITS
// The bytes of name as the game reads them; size 0 and NULL when it cannot be opened.
static Raw get(const char *name)
{
    Raw r = {NULL, 0};
    FILEOBJ *f = file_open(name, "r");
    if (f == NULL) {
        return r;
    }
    r = raw_new(files_open_length(f));
    size_t done = 0;
    while (done < r.size) {
        size_t k = r.size - done < 0x8000 ? r.size - done : 0x8000;
        uint16_t got = file_read(f, r.bytes + done, (uint32_t)k);
        done += got;
        if (got != k) {
            break;
        }
    }
    r.size = done;
    file_close(f);
    return r;
}
#endif

// name in the scratch installation (content_set_installation(fx.game) after the last).
static bool inst_put(const char *name, const void *bytes, size_t n)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", fx.game, name);
    return host_save_file(path, bytes, n);
}

// The sandbox's rel; NULL bytes when missing.
static Raw sand(const char *rel)
{
    char path[PATH_LEN];
    snprintf(path, sizeof path, "%s/%s", game_dir(), rel);
    Raw r = {NULL, 0};
    void *b = host_load_file(path, &r.size);
    if (b != NULL) {
        r = raw_new(r.size);
        memcpy(r.bytes, b, r.size);
        host_free(b);
    }
    return r;
}

#ifndef DECK_SETUP_EXITS
// [DR-1.0.1 #310] GD-1.0.1 PD-63's DEX entries, DEX 0-18 (SJ_decomp OVL03.c's
// g_combat_dex_ac_adjust).
static const int8_t dex_entry[19] = {0, -5, -5, -4, -3, -2, -1, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 4};

// [DR-1.0.1 #313] The model's read of item id over buf (88h bytes): the sandbox's ITEMS.ITM bytes
// at id x 88h as far as the file holds them, the rest kept (as combat_item_read's short read).
static void item_model_read(const Raw *itm, int16_t id, uint8_t *buf, ITEM *it)
{
    long at = (long)id * ITEM_SIZE;
    for (long k = 0; k < ITEM_SIZE; k++) {
        if (at >= 0 && (size_t)(at + k) < itm->size) {
            buf[k] = itm->bytes[at + k];
        }
    }
    world_item_read(buf, it);
}

// [DR-1.0.1 #313] An 8-bit add of the armour class (char_combat_ac_update's).
static int8_t ac_add_model(int8_t ac, int8_t a, int8_t b)
{
    uint8_t v = (uint8_t)((uint8_t)ac + (uint8_t)a + (uint8_t)b);
    return (int8_t)(v < 0x80 ? v : v - 0x100);
}

// [DR-1.0.1 #310] crew_file_ac_update's model (CP_310 §4): over count records of f at offset, n a
// record's nonzero item ids; with n and a race other than 6, the record as written holds the
// armour class of its readied (40h) entries among items[i]'s first n, then the DEX entry (above 18
// the DEX-18 entry: GD-1.0.1 PD-63). [DR-1.0.1 #313] The entries read from the sandbox's ITEMS.ITM
// over one buffer, zeroed per record, with char_combat_ac_update's rule (CP_313 §4): the first
// armour (9) adds ac_base + ac_magic and ends pass 1; the first readied weapon (0Ah), unless
// two-handed (traits 40h), lets the first readied shield (0Fh) add; then every readied type but 9,
// 0Ah, 0Eh and 0Fh adds; each add 8-bit. The speed effect's conditions are not modelled (only the
// armour class is checked). The records modelled returned; *ac_ok cleared at the first record that
// holds another ac_bonus.
static long ac_model(FILEOBJ *f, int16_t count, COMBAT_ITEM **items, int32_t offset, bool *ac_ok)
{
    Raw itm = sand("ART/ITEMS.ITM");
    if (itm.bytes == NULL) {
        *ac_ok = false;
        return -1;
    }
    long modelled = 0;
    for (int16_t i = 0; i < count; i++) {
        uint8_t rec[CHARACTER_SIZE];
        memset(rec, 0, sizeof rec);
        if (f == NULL || file_seek(f, (int32_t)i * CHARACTER_SIZE + offset, 0) != 0 ||
            file_read(f, rec, CHARACTER_SIZE) != CHARACTER_SIZE) {
            *ac_ok = false;
            raw_free(&itm);
            return -1;
        }
        CHARACTER c;
        world_character_read(rec, &c);
        int n = 0;
        for (int j = 0; j < 16; j++) {
            n += c.item_ids[j] != 0 ? 1 : 0;
        }
        if (n == 0 || c.race == 6) {
            continue;
        }
        modelled++;
        uint8_t buf[ITEM_SIZE];
        memset(buf, 0, sizeof buf);
        ITEM it;
        int8_t ac = 0;
        const COMBAT_ITEM *e = items[i];
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type == 9) {
                ac = ac_add_model(ac, it.ac_base, it.ac_magic);
                break;
            }
        }
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type != 0x0A) {
                continue;
            }
            if ((it.traits & 0x40) == 0) {
                for (int k = 0; k < n; k++) {
                    if ((e[k].flags & 0x40) == 0) {
                        continue;
                    }
                    item_model_read(&itm, e[k].id, buf, &it);
                    if (it.type == 0x0F) {
                        ac = ac_add_model(ac, it.ac_base, it.ac_magic);
                        break;
                    }
                }
            }
            break;
        }
        for (int j = 0; j < n; j++) {
            if ((e[j].flags & 0x40) == 0) {
                continue;
            }
            item_model_read(&itm, e[j].id, buf, &it);
            if (it.type != 9 && it.type != 0x0A && it.type != 0x0F && it.type != 0x0E) {
                ac = ac_add_model(ac, it.ac_base, it.ac_magic);
            }
        }
        int dex = c.abilities[5] > 18 ? 18 : c.abilities[5];
        ac = ac_add_model(ac, dex_entry[dex], 0);
        if (c.ac_bonus != ac) {
            fprintf(stderr, "record %d at %ld: ac_bonus %d, the model's %d\n", i, (long)offset,
                    c.ac_bonus, ac);
            *ac_ok = false;
        }
    }
    raw_free(&itm);
    return modelled;
}
#endif

// The sandbox's file rel as name in the current game.
static bool sand_current(const char *rel, const char *name)
{
    Raw r = sand(rel);
    bool ok = r.bytes != NULL && put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// ----------------------------------------------------------------------------- the records

// A warrior (class 4) of hp, level and icon, its THAC0 and ai at sentinels.
static CHARACTER chr(int16_t hp, uint8_t level, uint8_t icon)
{
    CHARACTER c;
    memset(&c, 0, sizeof c);
    c.hp = hp;
    c.hp_max = hp;
    c.level = level;
    c.class_bits = 4;
    c.icon = icon;
    c.thac0 = PRESET_THAC0;
    c.ai = PRESET_AI;
    snprintf(c.name, sizeof c.name, "HP%d LV%d", hp, level);
    return c;
}

// n records, after the count word when word is not negative.
static Raw crw_bytes(const CHARACTER *cs, size_t n, int word)
{
    size_t head = word < 0 ? 0 : 2;
    Raw r = raw_new(head + n * CHARACTER_SIZE);
    if (word >= 0) {
        put_le16(r.bytes, (uint16_t)word);
    }
    for (size_t i = 0; i < n; i++) {
        world_character_write(&cs[i], r.bytes + head + i * CHARACTER_SIZE);
    }
    return r;
}

static bool crw_put(const char *name, const CHARACTER *cs, size_t n, int word)
{
    Raw r = crw_bytes(cs, n, word);
    bool ok = put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// n records record(i), after the count word when word is not negative.
typedef CHARACTER (*RecordFn)(int i);

static bool crw_gen(const char *name, int n, int word, RecordFn record)
{
    size_t head = word < 0 ? 0 : 2;
    Raw r = raw_new(head + (size_t)n * CHARACTER_SIZE);
    if (word >= 0) {
        put_le16(r.bytes, (uint16_t)word);
    }
    for (int i = 0; i < n; i++) {
        CHARACTER c = record(i);
        world_character_write(&c, r.bytes + head + (size_t)i * CHARACTER_SIZE);
    }
    bool ok = put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// Living warriors of level 1 and icon 9 (ours) or 30 (theirs).
static CHARACTER chr_ours(int i)
{
    (void)i;
    return chr(1, 1, 9);
}

static CHARACTER chr_theirs(int i)
{
    (void)i;
    return chr(1, 1, 30);
}

// The item id of quantity q: flags 0103h (no 40h), 2 charges, its effects a pattern of id.
static ITEM item(int16_t id, int8_t q)
{
    ITEM it;
    memset(&it, 0, sizeof it);
    it.id = id;
    it.quantity = q;
    it.flags = 0x0103;
    it.charges = 2;
    for (int k = 0; k < 5; k++) {
        it.effects[k].unknown_0[0] = (uint8_t)(id + k);
        it.effects[k].effect = (uint8_t)(id * 3 + k);
        it.effects[k].flags = (uint8_t)k;
    }
    snprintf(it.name, sizeof it.name, "ITEM %d", id);
    return it;
}

// The test's ITEMS.ITM in the scratch installation: record k is item(k, k % 40 + 1).
static bool items_put(void)
{
    Raw r = raw_new((size_t)ITEMS_N * ITEM_SIZE);
    for (int k = 0; k < ITEMS_N; k++) {
        ITEM it = item((int16_t)k, (int8_t)(k % 40 + 1));
        world_item_write(&it, r.bytes + (size_t)k * ITEM_SIZE);
    }
    bool ok = inst_put("ITEMS.ITM", r.bytes, r.size);
    raw_free(&r);
    return ok;
}

// A .PIM of blocks 16-ITEM blocks, all empty but the given (block, slot, id, quantity).
typedef struct Slot {
    int block, slot;
    int16_t id;
    int8_t q;
} Slot;

static bool pim_put(const char *name, int blocks, const Slot *s, size_t n)
{
    Raw r = raw_new((size_t)blocks * 16 * ITEM_SIZE);
    ITEM empty;
    memset(&empty, 0, sizeof empty);
    for (int k = 0; k < blocks * 16; k++) {
        world_item_write(&empty, r.bytes + (size_t)k * ITEM_SIZE);
    }
    for (size_t i = 0; i < n; i++) {
        ITEM it = item(s[i].id, s[i].q);
        world_item_write(&it, r.bytes + ((size_t)s[i].block * 16 + (size_t)s[i].slot) * ITEM_SIZE);
    }
    bool ok = put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

#ifndef DECK_SETUP_EXITS
// ---------------------------------------------------------------------------- Borland's model

static int16_t m_draw(uint32_t *s)
{
    *s = *s * 0x015A4E35u + 1u;
    return (int16_t)((*s >> 16) & 0x7FFF);
}

static uint32_t m_after(uint32_t seed, int n)
{
    for (int i = 0; i < n; i++) {
        (void)m_draw(&seed);
    }
    return seed;
}

static int8_t m_refill(uint32_t *s) { return (int8_t)((int32_t)m_draw(s) * 5 / 0x8000 + 15); }

static uint8_t m_facing(uint32_t *s) { return (uint8_t)(((int32_t)m_draw(s) << 2) / 0x8000); }

// A level as the model reads it: the raw header's size and its cells.
typedef struct Lvl {
    const uint8_t *cells;
    int w, h;
} Lvl;

static Lvl lvl_of(const Raw *oml, int slot)
{
    const uint8_t *p = oml->bytes + le32(oml->bytes + (size_t)slot * 4);
    Lvl l = {p + HEADER, p[5], p[6]};
    return l;
}

// GD-1.0.1 RL-1 as OML.md and CP_302 C-2 read it: up to 30 tries of x, y in 6..size; an open cell
// has an area and no flags; one found on the 30th try is a miss. The draws counted into *draws.
static int m_open_cell(const Lvl *l, uint32_t *seed, int16_t *x, int16_t *y, int *draws)
{
    int tries = 0;
    bool found = false;
    int16_t cx = 0;
    int16_t cy = 0;
    while (!found && tries < 30) {
        tries++;
        cx = (int16_t)((l->w - 6) * (int32_t)m_draw(seed) / 0x8000 + 6);
        cy = (int16_t)((l->h - 6) * (int32_t)m_draw(seed) / 0x8000 + 6);
        *draws += 2;
        const uint8_t *c = l->cells + ((size_t)cx + (size_t)cy * (size_t)l->w) * CELL;
        found = c[2] != 0 && c[1] == 0;
    }
    if (tries < 30) {
        *x = cx;
        *y = cy;
        return 1;
    }
    return 0;
}

// ---------------------------------------------------------------- the rule functions' locals

static OtcState otc_before;
static PARTY party_before;
static BorlandRand rand_before;

// g_otc, g_party and g_rand as they are, with sentinels in g_rand and g_otc.
static void globals_snap(void)
{
    g_rand.seed = 0x13572468u;
    g_otc.round = 0x55;
    memcpy(&otc_before, &g_otc, sizeof otc_before);
    memcpy(&party_before, &g_party, sizeof party_before);
    rand_before = g_rand;
}

// TA-1.0.1.10 §4.11: a rule function leaves the three alone.
static bool globals_kept(void)
{
    return memcmp(&otc_before, &g_otc, sizeof otc_before) == 0 &&
           memcmp(&party_before, &g_party, sizeof party_before) == 0 &&
           rand_before.seed == g_rand.seed;
}
#endif

// ---------------------------------------------------------------------------- the test's OML

// A w x h level of the given cells (w * h * 3 bytes) at each slot of slots, no danims or
// dressings.
static Raw oml_cells(const int *slots, const uint8_t *const *cells, size_t n, uint8_t w, uint8_t h)
{
    size_t level = HEADER + (size_t)w * h * CELL;
    Raw r = raw_new(TABLE + n * level);
    memset(r.bytes, 0xFF, TABLE);
    for (size_t i = 0; i < n; i++) {
        size_t at = TABLE + i * level;
        put_le32(r.bytes + (size_t)slots[i] * 4, (uint32_t)at);
        r.bytes[at + 5] = w;
        r.bytes[at + 6] = h;
        memcpy(r.bytes + at + HEADER, cells[i], (size_t)w * h * CELL);
    }
    return r;
}

// Cells of w x h: all area 0 but each (x, y, flags) of the list, area 1.
typedef struct Open {
    int x, y;
    uint8_t flags;
} Open;

static uint8_t *cells_make(int w, int h, const Open *o, size_t n)
{
    uint8_t *c = calloc((size_t)w * (size_t)h * CELL, 1);
    if (c == NULL) {
        exit(98);
    }
    for (int i = 0; i < w * h; i++) {
        c[i * CELL] = (uint8_t)(i & 0x3F); // a tile, never read
    }
    for (size_t i = 0; i < n; i++) {
        uint8_t *p = c + ((size_t)o[i].x + (size_t)o[i].y * (size_t)w) * CELL;
        p[1] = o[i].flags;
        p[2] = 1;
    }
    return c;
}

// ------------------------------------------------------------------------- the test's ICON0

// An entry's four frames' sizes.
typedef struct IconSpec {
    uint16_t w[4], h[4];
} IconSpec;

// ICON0.LIB of n entries: the u32 offsets, then each entry's 4-byte header (its index) and four
// frames of a 9-byte header (w at +4, h at +6) and w * h pixels, all a pattern.
static Raw icon0_make(const IconSpec *e, size_t n)
{
    size_t total = n * 4;
    for (size_t i = 0; i < n; i++) {
        total += 4;
        for (int k = 0; k < 4; k++) {
            total += FRAME_HEADER + (size_t)e[i].w[k] * e[i].h[k];
        }
    }
    Raw r = raw_new(total);
    size_t at = n * 4;
    for (size_t i = 0; i < n; i++) {
        put_le32(r.bytes + i * 4, (uint32_t)at);
        for (int b = 0; b < 4; b++) {
            r.bytes[at + (size_t)b] = (uint8_t)(i * 4 + (size_t)b);
        }
        at += 4;
        for (int k = 0; k < 4; k++) {
            uint8_t *p = r.bytes + at;
            for (int b = 0; b < FRAME_HEADER; b++) {
                p[b] = (uint8_t)(0x90 + k + b);
            }
            put_le16(p + 4, e[i].w[k]);
            put_le16(p + 6, e[i].h[k]);
            size_t px = (size_t)e[i].w[k] * e[i].h[k];
            for (size_t b = 0; b < px; b++) {
                p[FRAME_HEADER + b] = (uint8_t)(i * 7 + (size_t)k * 3 + b + 1);
            }
            at += FRAME_HEADER + px;
        }
    }
    return r;
}

#ifndef DECK_SETUP_EXITS
// icon_lib_load's block of ids from the raw library: count + 1 offsets (the last 0), each id's
// entry header and 4 frames; *size its 16-bit size.
static Raw icon_block_expected(const Raw *lib, const uint8_t *ids, int count, uint16_t *size)
{
    uint16_t sz = (uint16_t)(count * 8 + 0x14);
    for (int i = 0; i < count; i++) {
        const uint8_t *f = lib->bytes + le32(lib->bytes + (size_t)ids[i] * 4) + 4;
        sz = (uint16_t)(sz + 0x28 + le16(f + 4) * le16(f + 6) * 4);
    }
    Raw r = raw_new(sz);
    size_t pos = (size_t)(count + 1) * 4;
    for (int i = 0; i < count && (size_t)i * 4 + 4 <= sz; i++) {
        put_le32(r.bytes + (size_t)i * 4, (uint32_t)pos);
        const uint8_t *src = lib->bytes + le32(lib->bytes + (size_t)ids[i] * 4);
        size_t n = 4;
        const uint8_t *f = src + 4;
        for (int k = 0; k < 4; k++) {
            size_t px = (size_t)le16(f + 4) * le16(f + 6);
            n += FRAME_HEADER + px;
            f += FRAME_HEADER + px;
        }
        if ((size_t)i * 4 + 4 > sz || pos + n > sz) {
            break;
        }
        memcpy(r.bytes + pos, src, n);
        pos += n;
    }
    *size = sz;
    return r;
}
#endif

// ------------------------------------------------------------------------ the test's icon block

// The block figure_size_from_icon reads: 3 entries, offsets 16, 20, 24, sizes (1, 1), (2, 1),
// (1, 2).
static uint8_t icon_block[28];

static void icon_block_set(void)
{
    memset(icon_block, 0, sizeof icon_block);
    static const uint16_t wh[3][2] = {{1, 1}, {2, 1}, {1, 2}};
    for (int i = 0; i < 3; i++) {
        put_le32(icon_block + i * 4, (uint32_t)(16 + i * 4));
        put_le16(icon_block + 16 + i * 4, wh[i][0]);
        put_le16(icon_block + 16 + i * 4 + 2, wh[i][1]);
    }
    put_le32(icon_block + 12, 0);
}

// ---------------------------------------------------------------------------- the test's IPC

// S<t>C<c>.IPC of IPC_N records: x = 10 c + n + t, y = 40 + n, then -127.
static Raw ipc_make(int t, int c)
{
    Raw r = raw_new((size_t)IPC_N * IPC_POS_SIZE);
    for (int n = 0; n < IPC_N; n++) {
        IPC_POS p = {(int16_t)(10 * c + n + t), (int16_t)(40 + n), -127};
        world_ipc_pos_write(&p, r.bytes + (size_t)n * IPC_POS_SIZE);
    }
    return r;
}

static bool ipc_put(int t, int c)
{
    char name[16];
    snprintf(name, sizeof name, "S%dC%d.IPC", t, c);
    Raw r = ipc_make(t, c);
    bool ok = inst_put(name, r.bytes, r.size);
    raw_free(&r);
    return ok;
}

#ifndef DECK_SETUP_EXITS
// Record n of a raw IPC.
static int16_t ipc_x(const Raw *ipc, int n)
{
    return (int16_t)le16(ipc->bytes + (size_t)n * IPC_POS_SIZE);
}

static int16_t ipc_y(const Raw *ipc, int n)
{
    return (int16_t)le16(ipc->bytes + (size_t)n * IPC_POS_SIZE + 2);
}
#endif

// ------------------------------------------------------------------------ the placement's crews

// PF-1/PF-2's crews: BOARD.CRW 10 officers (3 dead) and 7 sailors (12 dead); OPCREW.CRW 19
// (2 and 9 dead). Icons 9 officers, 20 sailors, 30 the enemy.
static CHARACTER pf_ours(int i)
{
    return chr((int16_t)(i == 3 || i == 12 ? 0 : 1), 1, (uint8_t)(i < 10 ? 9 : 20));
}

static CHARACTER pf_theirs(int i) { return chr((int16_t)(i == 2 || i == 9 ? 0 : 1), 1, 30); }

static bool pf_crews(void)
{
    return crw_gen("BOARD.CRW", 17, -1, pf_ours) && crw_gen("OPCREW.CRW", 19, 19, pf_theirs);
}

#ifndef DECK_SETUP_EXITS
// The expected figures of pf_crews: side, first, members, alive, icon slot.
typedef struct FigWant {
    uint8_t side, first, members, alive, slot;
} FigWant;

static const FigWant pf_want[23] = {
    {0, 0, 1, 1, 0},  {0, 1, 1, 1, 0},  {0, 2, 1, 1, 0}, {0, 3, 1, 0, 0}, {0, 4, 1, 1, 0},
    {0, 5, 1, 1, 0},  {0, 6, 1, 1, 0},  {0, 7, 1, 1, 0}, {0, 8, 1, 1, 0}, {0, 9, 1, 1, 0},
    {0, 10, 5, 4, 1}, {0, 15, 2, 2, 1}, {1, 0, 1, 1, 2}, {1, 1, 1, 1, 2}, {1, 2, 1, 0, 2},
    {1, 3, 1, 1, 2},  {1, 4, 1, 1, 2},  {1, 5, 1, 1, 2}, {1, 6, 1, 1, 2}, {1, 7, 1, 1, 2},
    {1, 8, 5, 4, 2},  {1, 13, 5, 5, 2}, {1, 18, 1, 1, 2}};

#endif

static FIGURE pf_figures[80];

// A local state for the placement: the icon block, slots 9 -> 0, 20 -> 1, 30 -> 2, the given
// counts and types, deck 0, phase 0.
static void pf_state(OtcState *s, int16_t officers, int16_t crew, int16_t enemy, int16_t ship,
                     int16_t enemy_ship)
{
    memset(s, 0, sizeof *s);
    memset(pf_figures, 0, sizeof pf_figures);
    icon_block_set();
    s->icon_lib = icon_block;
    s->icon_slots[9] = 0;
    s->icon_slots[20] = 1;
    s->icon_slots[30] = 2;
    s->officer_count = officers;
    s->crew_count = crew;
    s->enemy_count = enemy;
    s->ship_type = ship;
    s->enemy_ship_type = enemy_ship;
    s->figures = pf_figures;
}

#ifndef DECK_SETUP_EXITS
// The figures of pf_want placed from ours and theirs from seed: each one's IPC record its place in
// its side (from 1), its facing the model's draw, deck and level 0, the slot's size. The model's
// end into *seed.
static bool pf_figures_are(const OtcState *s, const Raw *ours, const Raw *theirs, uint32_t *seed)
{
    static const int16_t wh[3][2] = {{1, 1}, {2, 1}, {1, 2}};
    bool ok = s->figure_count == 23;
    for (int k = 0; ok && k < 23; k++) {
        const FigWant *w = &pf_want[k];
        const FIGURE *f = &s->figures[k];
        int n = w->side == 0 ? k + 1 : k - 12 + 1;
        const Raw *ipc = w->side == 0 ? ours : theirs;
        uint8_t facing = m_facing(seed);
        ok = f->side == w->side && f->first == w->first && f->members == w->members &&
             f->alive == w->alive && f->able == w->alive && f->unconscious == 0 && f->flags == 0 &&
             f->pos.icon == w->slot && f->pos.x == ipc_x(ipc, n) && f->pos.y == ipc_y(ipc, n) &&
             f->pos.facing == facing && f->pos.deck == 0 && f->pos.level == 0 &&
             f->pos.width == wh[w->slot][0] && f->pos.height == wh[w->slot][1];
        if (!ok) {
            fprintf(stderr, "figure %d differs\n", k);
        }
    }
    return ok;
}
#endif

#ifdef DECK_SETUP_EXITS

// ------------------------------------------------------------------------ exit paths (CTest)

// Each case ends the process in its call: CTest checks the exit code 1 and the stderr
// (tests/CMakeLists.txt). 99 means the exit did not come; 98 a broken fixture.

static void marker(const char *id) { fprintf(stderr, "%s ok\n", id); }

static void returned(void)
{
    fprintf(stderr, "returned\n");
    exit(99);
}

static void need_sandbox(void)
{
    if (game_dir() == NULL) {
        fprintf(stderr, "SKIPPED: SJPORT_GAME_DIR is not set\n");
        exit(0);
    }
}

// The sandbox's installation and current game, lib_init(3) and the mode.
static void sandbox_lib(const char *leaf)
{
    need_sandbox();
    if (!start(leaf) || !content_set_installation(game_dir()) ||
        !sand_current("DEFAULT.CRW", "DEFAULT.CRW") ||
        !sand_current("DEFAULT.PTY", "DEFAULT.PTY") ||
        !sand_current("DEFAULT.PIM", "DEFAULT.PIM") || !sand_current("CREW.PIM", "CREW.PIM") ||
        !sand_current("DEFAULT.CRW", "OPCREW.CRW")) {
        exit(98);
    }
    lib_init(3);
    shutdown_init();
    video_load_mode();
}

// X-1: AD-12 (a): DNG11.OML, the enemy's map, is no file.
UTEST(setup_exit, X_1_enemy_map)
{
    (void)utest_result;
    sandbox_lib("x1");
    marker("X-1");
    combat_init(1, 12, 0);
    returned();
}

// X-2: our map is no file: 1BFh.
UTEST(setup_exit, X_2_our_map)
{
    (void)utest_result;
    sandbox_lib("x2");
    marker("X-2");
    combat_init(12, 1, 0);
    returned();
}

// X-3: an installation of the fonts and the files combat_init opens before OPARLY.BTN: its fatal.
UTEST(setup_exit, X_3_oparly)
{
    (void)utest_result;
    need_sandbox();
    if (!start("x3")) {
        exit(98);
    }
    // [DR-1.0.1 #326] OMAIN.BTN's 15 button shapes too: btn_load reads them, and without them the
    // run stopped at ATTK.MSH's fatal before OPARLY.BTN (the STDERR_HAS row checked only "X-3 ok").
    static const char *const names[] = {
        "TINY.FNT", "NORMAL.FNT", "LARGE.FNT", "OH.PCX",   "BWOOD.MSH",  "ITEMS.ITM",
        "OPOH.MSH", "OMAIN.BTN",  "ATTK.MSH",  "BACK.MSH", "CAST.MSH",   "DFND.MSH",
        "END.MSH",  "FLEE.MSH",   "GURD.MSH",  "HEAL.MSH", "OPREF2.MSH", "QUIK.MSH",
        "TALK.MSH", "TURN.MSH",   "USE.MSH",   "VIEW.MSH", "WAIT.MSH"};
    for (size_t i = 0; i < COUNT(names); i++) {
        char rel[64];
        snprintf(rel, sizeof rel, "ART/%s", names[i]);
        Raw r = sand(rel);
        if (r.bytes == NULL || !inst_put(names[i], r.bytes, r.size)) {
            exit(98);
        }
        raw_free(&r);
    }
    if (!content_set_installation(fx.game)) {
        exit(98);
    }
    lib_init(3);
    shutdown_init();
    video_load_mode();
    marker("X-3");
    combat_init(1, 1, 0);
    returned();
}

// The placement's state on the test's installation: S5C0/C1 and S3C0/C1, the crews of pf_crews
// unless crews is false.
static void place_setup(const char *leaf, OtcState *s, bool crews)
{
    if (!start(leaf) || !ipc_put(5, 0) || !ipc_put(5, 1) || !content_set_installation(fx.game) ||
        (crews && !pf_crews())) {
        exit(98);
    }
    pf_state(s, 10, 17, 19, 3, 5);
}

static PARTY x_party;
static BorlandRand x_rng;

// X-4: our IPC (deck 0: S12C0) is no file: 151h.
UTEST(setup_exit, X_4_our_ipc)
{
    (void)utest_result;
    OtcState s;
    place_setup("x4", &s, true);
    s.enemy_ship_type = 12;
    marker("X-4");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-5: no BOARD.CRW: 155h.
UTEST(setup_exit, X_5_no_board)
{
    (void)utest_result;
    OtcState s;
    place_setup("x5", &s, false);
    marker("X-5");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-6: S12C0.IPC in the save folder, no S12C1: 1A8h after our side.
UTEST(setup_exit, X_6_enemy_ipc)
{
    (void)utest_result;
    OtcState s;
    place_setup("x6", &s, true);
    Raw r = ipc_make(12, 0);
    if (!put("S12C0.IPC", r.bytes, r.size)) {
        exit(98);
    }
    raw_free(&r);
    s.enemy_ship_type = 12;
    marker("X-6");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-7: no OPCREW.CRW: 1AEh.
UTEST(setup_exit, X_7_no_opcrew)
{
    (void)utest_result;
    OtcState s;
    place_setup("x7", &s, true);
    if (files_unlink("OPCREW.CRW") != 0) {
        exit(98);
    }
    marker("X-7");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-8: the walk at type 12: 209h.
UTEST(setup_exit, X_8_walker_ipc)
{
    (void)utest_result;
    OtcState s;
    place_setup("x8", &s, true);
    s.phase = 0x32;
    s.enemy_ship_type = 12;
    marker("X-8");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-9: AD-12 (c): 48 icons and a new one.
UTEST(setup_exit, X_9_icons_full)
{
    (void)utest_result;
    if (!start("x9")) {
        exit(98);
    }
    CHARACTER c = chr(1, 1, 200);
    if (!crw_put("BOARD.CRW", &c, 1, -1)) {
        exit(98);
    }
    static uint8_t ids[48];
    for (int i = 0; i < 48; i++) {
        ids[i] = (uint8_t)(100 + i);
    }
    g_otc.icon_id_count = 48;
    marker("X-9");
    (void)crew_icons_collect("BOARD.CRW", 1, ids, 0);
    returned();
}

// The test's ICON0.LIB of n entries, each frame (1 x 1) but frame 1 (1 x h1).
static void icon0_setup(const char *leaf, size_t n, uint16_t h1)
{
    if (!start(leaf)) {
        exit(98);
    }
    IconSpec *e = calloc(n, sizeof *e);
    if (e == NULL) {
        exit(98);
    }
    for (size_t i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) {
            e[i].w[k] = 1;
            e[i].h[k] = 1;
        }
    }
    e[0].h[1] = h1;
    Raw r = icon0_make(e, n);
    free(e);
    if (!inst_put("ICON0.LIB", r.bytes, r.size) || !content_set_installation(fx.game)) {
        exit(98);
    }
    raw_free(&r);
}

// X-10: id 48, past the slots.
UTEST(setup_exit, X_10_icon_48)
{
    (void)utest_result;
    icon0_setup("x10", 49, 1);
    uint8_t ids[1] = {48};
    marker("X-10");
    icon_lib_load(ids, 1);
    returned();
}

// X-19: [DR-1.0.1 #326] 49 ids (0-47, then 0 again) on a library of 49: the 49th slot is past the
// 48 (FATAL_PORT before any slot is written past them).
UTEST(setup_exit, X_19_count_49)
{
    (void)utest_result;
    icon0_setup("x19", 49, 1);
    uint8_t ids[49];
    for (int i = 0; i < 48; i++) {
        ids[i] = (uint8_t)i;
    }
    ids[48] = 0;
    marker("X-19");
    icon_lib_load(ids, 49);
    returned();
}

// X-11: IL-2's entry with frame 1 1 x 22: one byte past the block.
UTEST(setup_exit, X_11_block_plus_one)
{
    (void)utest_result;
    icon0_setup("x11", 1, 22);
    uint8_t ids[1] = {0};
    marker("X-11");
    icon_lib_load(ids, 1);
    returned();
}

// X-12: FS-1's block of 2 entries, icon 2.
UTEST(setup_exit, X_12_size_past_entries)
{
    (void)utest_result;
    if (!start("x12")) {
        exit(98);
    }
    static uint8_t lib[20];
    put_le32(lib, 12);
    put_le32(lib + 4, 16);
    put_le16(lib + 12, 1);
    put_le16(lib + 14, 1);
    put_le16(lib + 16, 2);
    put_le16(lib + 18, 3);
    FIGURE_POS pos;
    memset(&pos, 0, sizeof pos);
    pos.icon = 2;
    marker("X-12");
    figure_size_from_icon(&pos, lib);
    returned();
}

// X-13: 19 officers, 19 crew and 8 enemies: 27 figures of 26.
UTEST(setup_exit, X_13_figures_past_max)
{
    (void)utest_result;
    OtcState s;
    if (!start("x13") || !ipc_put(5, 0) || !ipc_put(5, 1) || !content_set_installation(fx.game)) {
        exit(98);
    }
    if (!crw_gen("BOARD.CRW", 19, -1, chr_ours) || !crw_gen("OPCREW.CRW", 8, 8, chr_theirs)) {
        exit(98);
    }
    pf_state(&s, 19, 19, 8, 3, 5);
    marker("X-13");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-14: a record of icon 48.
static CHARACTER x14_ours(int i) { return chr(1, 1, (uint8_t)(i == 4 ? 48 : 9)); }

UTEST(setup_exit, X_14_icon_48)
{
    (void)utest_result;
    OtcState s;
    place_setup("x14", &s, false);
    if (!crw_gen("BOARD.CRW", 17, -1, x14_ours)) {
        exit(98);
    }
    marker("X-14");
    combat_place_figures(&x_party, &s, &x_rng);
    returned();
}

// X-15: level 1 of a file whose slot 1 is unused, as DNG0's.
UTEST(setup_exit, X_15_unused_slot)
{
    (void)utest_result;
    if (!start("x15")) {
        exit(98);
    }
    static const Open open[1] = {{7, 7, 0}};
    uint8_t *c = cells_make(10, 8, open, 1);
    const int slots[1] = {0};
    const uint8_t *cells[1] = {c};
    Raw r = oml_cells(slots, cells, 1, 10, 8);
    free(c);
    if (!inst_put("DNG0.OML", r.bytes, r.size) || !content_set_installation(fx.game)) {
        exit(98);
    }
    FILEOBJ *f = file_open("DNG0.OML", "r");
    if (f == NULL) {
        exit(98);
    }
    int16_t x = 0;
    int16_t y = 0;
    marker("X-15");
    (void)oml_random_open_cell(f, 1, &x, &y, &x_rng);
    returned();
}

// BC's current game for X-16 and X-17: 10 officers, 2 sailors, empty .PIMs.
static void bc_min_setup(const char *leaf)
{
    if (!start(leaf)) {
        exit(98);
    }
    PARTY p;
    memset(&p, 0, sizeof p);
    for (int i = 0; i < 10; i++) {
        p.crew[i] = chr(1, 1, 9);
    }
    static uint8_t pty[PARTY_SIZE];
    world_party_write(&p, pty);
    CHARACTER sailors[2] = {chr(1, 1, 20), chr(1, 1, 20)};
    if (!put("DEFAULT.PTY", pty, sizeof pty) || !crw_put("DEFAULT.CRW", sailors, 2, 2) ||
        !pim_put("DEFAULT.PIM", 10, NULL, 0) || !pim_put("CREW.PIM", 2, NULL, 0)) {
        exit(98);
    }
}

static OtcState x_state;

// X-16: AD-12 (c): crew_items' allocation fails.
UTEST(setup_exit, X_16_crew_items)
{
    (void)utest_result;
    bc_min_setup("x16");
    mem_test_fail_alloc(1);
    marker("X-16");
    board_crew_build(&x_party, &x_state, &x_rng);
    returned();
}

// X-17: sailor_index's allocation fails.
UTEST(setup_exit, X_17_sailor_index)
{
    (void)utest_result;
    bc_min_setup("x17");
    mem_test_fail_alloc(2);
    marker("X-17");
    board_crew_build(&x_party, &x_state, &x_rng);
    returned();
}

// X-18: the enemy's list's allocation fails.
UTEST(setup_exit, X_18_enemy_items)
{
    (void)utest_result;
    if (!start("x18") || !items_put() || !content_set_installation(fx.game)) {
        exit(98);
    }
    CHARACTER c = chr(1, 1, 30);
    if (!crw_put("OPCREW.CRW", &c, 1, 1)) {
        exit(98);
    }
    x_state.items_file = file_open("ITEMS.ITM", "c");
    if (x_state.items_file == NULL) {
        exit(98);
    }
    mem_test_fail_alloc(1);
    marker("X-18");
    (void)enemy_items_load(&x_state, "OPCREW.CRW", &x_rng);
    returned();
}

#else

#define SANDBOX_CASE()                                                                             \
    do {                                                                                           \
        if (game_dir() == NULL) {                                                                  \
            UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox");                  \
        }                                                                                          \
    } while (0)

// --------------------------------------------------------------------- BC: board_crew_build

// The BC current game: officers 0 (hp 0) and 1 at level 5, the rest level 0; DEFAULT.CRW's count
// word 1 and 4 records (hp 1 hp_max 0 level 5, hp 0 level 5, hp 5/7 level 0, hp 2/1 level 5);
// DEFAULT.PIM officer 0's slots 0, 2, 3 (59, 60, 61), officer 1's 0 and 5 (62, 63), officer 9's
// 15 (70); CREW.PIM record 0's slots 0 and 4 (100, 60), 1's 0 (101), 2's 1 (102), 3's 15 (103).
static PARTY bc_party;
static CHARACTER bc_sailors[4];
static const Slot bc_officer_items[] = {{0, 0, 59, 3}, {0, 2, 60, 4}, {0, 3, 61, 5},
                                        {1, 0, 62, 6}, {1, 5, 63, 7}, {9, 15, 70, 1}};
static const Slot bc_sailor_items[] = {
    {0, 0, 100, 1}, {0, 4, 60, 9}, {1, 0, 101, 2}, {2, 1, 102, 3}, {3, 15, 103, 4}};

static bool bc_setup(const char *leaf)
{
    if (!start(leaf)) {
        return false;
    }
    memset(&bc_party, 0, sizeof bc_party);
    bc_party.sailor_count = 4;
    for (int i = 0; i < 10; i++) {
        bc_party.crew[i] =
            chr((int16_t)(i == 0 ? 0 : 1), (uint8_t)(i < 2 ? 5 : 0), (uint8_t)(9 + i));
        bc_party.crew[i].spell_lock = 0;
        for (int j = 0; j < 16; j++) {
            bc_party.crew[i].item_ids[j] = 0x77;
        }
    }
    bc_sailors[0] = chr(1, 5, 20);
    bc_sailors[0].hp_max = 0;
    bc_sailors[1] = chr(0, 5, 21);
    bc_sailors[2] = chr(5, 0, 22);
    bc_sailors[2].hp_max = 7;
    bc_sailors[3] = chr(2, 5, 23);
    bc_sailors[3].hp_max = 1;
    static uint8_t pty[PARTY_SIZE];
    world_party_write(&bc_party, pty);
    return put("DEFAULT.PTY", pty, sizeof pty) && crw_put("DEFAULT.CRW", bc_sailors, 4, 1) &&
           pim_put("DEFAULT.PIM", 10, bc_officer_items, COUNT(bc_officer_items)) &&
           pim_put("CREW.PIM", 4, bc_sailor_items, COUNT(bc_sailor_items));
}

static PARTY bc_out;
static OtcState bc_s;
static BorlandRand bc_rng;

// board_crew_build on the locals from SEED, the globals snapped.
static void bc_run(void)
{
    memset(&bc_out, 0, sizeof bc_out);
    memset(&bc_s, 0, sizeof bc_s);
    bc_rng.seed = SEED;
    globals_snap();
    board_crew_build(&bc_out, &bc_s, &bc_rng);
}

// BC-1: officer 0 (hp 0) ai 1 and its level not summed; officer 1 ai 0, summed; every officer's
// spell_lock 1 and THAC0 the warrior's; 10 officers.
UTEST(setup, BC_1_officers)
{
    ASSERT_TRUE(bc_setup("bc1"));
    bc_run();
    EXPECT_EQ(N(1), N(bc_out.crew[0].ai));
    for (int i = 1; i < 10; i++) {
        EXPECT_EQ(N(0), N(bc_out.crew[i].ai));
    }
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(1), N(bc_out.crew[i].spell_lock));
        EXPECT_EQ(N(i < 2 ? THAC0_L5 : THAC0_L0), N(bc_out.crew[i].thac0));
    }
    EXPECT_EQ(N(10), N(bc_s.officer_count));
    // Officer 1's 5 and the living sailors' 5 + 0 + 5.
    EXPECT_EQ(N(15), N(bc_s.crew_levels));
}

// BC-2: DEFAULT.CRW read past its count word to its 4th record: crew 13, the living's levels.
UTEST(setup, BC_2_sailors)
{
    ASSERT_TRUE(bc_setup("bc2"));
    bc_run();
    EXPECT_EQ(N(13), N(bc_s.crew_count));
    EXPECT_EQ(N(15), N(bc_s.crew_levels));
}

// BC-3: officer 0's block holds its 3 items in slot order; the sailors' blocks their own records'
// items; sailor_index 0, 2, 3 at 10-12, 0 for the officers.
UTEST(setup, BC_3_blocks)
{
    ASSERT_TRUE(bc_setup("bc3"));
    bc_run();
    const COMBAT_ITEM *o0 = bc_s.crew_items[0];
    EXPECT_EQ(N(59), N(o0[0].id));
    EXPECT_EQ(N(60), N(o0[1].id));
    EXPECT_EQ(N(61), N(o0[2].id));
    EXPECT_EQ(N(100), N(bc_s.crew_items[10][0].id));
    EXPECT_EQ(N(60), N(bc_s.crew_items[10][1].id));
    EXPECT_EQ(N(102), N(bc_s.crew_items[11][0].id));
    EXPECT_EQ(N(103), N(bc_s.crew_items[12][0].id));
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(bc_s.sailor_index[i]));
    }
    EXPECT_EQ(N(0), N(bc_s.sailor_index[10]));
    EXPECT_EQ(N(2), N(bc_s.sailor_index[11]));
    EXPECT_EQ(N(3), N(bc_s.sailor_index[12]));
}

// BC-4: ids 60-62 refilled by the model in officer then slot order, 59 and 63 the file's; flags
// without 40h; charges and effects copied; item_ids every slot's id, officer 9's slot 15 last.
UTEST(setup, BC_4_officer_items)
{
    ASSERT_TRUE(bc_setup("bc4"));
    bc_run();
    uint32_t m = SEED;
    int8_t q60 = m_refill(&m);
    int8_t q61 = m_refill(&m);
    int8_t q62 = m_refill(&m);
    const COMBAT_ITEM *o0 = bc_s.crew_items[0];
    const COMBAT_ITEM *o1 = bc_s.crew_items[1];
    EXPECT_EQ(N(3), N(o0[0].quantity));
    EXPECT_EQ(N(q60), N(o0[1].quantity));
    EXPECT_EQ(N(q61), N(o0[2].quantity));
    EXPECT_EQ(N(q62), N(o1[0].quantity));
    EXPECT_EQ(N(62), N(o1[0].id));
    EXPECT_EQ(N(63), N(o1[1].id));
    EXPECT_EQ(N(7), N(o1[1].quantity));
    EXPECT_EQ(N(70), N(bc_s.crew_items[9][0].id));
    ITEM want = item(60, 4);
    EXPECT_EQ(N(0x0103), N(o0[1].flags));
    EXPECT_EQ(N(2), N(o0[1].charges));
    EXPECT_EQ(0, memcmp(o0[1].effects, want.effects, sizeof want.effects));
    static const int16_t ids0[16] = {59, 0, 60, 61};
    for (int j = 0; j < 16; j++) {
        EXPECT_EQ(N(ids0[j]), N(bc_out.crew[0].item_ids[j]));
        EXPECT_EQ(N(j == 15 ? 70 : 0), N(bc_out.crew[9].item_ids[j]));
        EXPECT_EQ(N(0), N(bc_out.crew[4].item_ids[j]));
    }
    EXPECT_EQ(N(63), N(bc_out.crew[1].item_ids[5]));
}

// BC-5: a sailor's id 60: flags | 40h, the file's quantity, no draw.
UTEST(setup, BC_5_sailor_items)
{
    ASSERT_TRUE(bc_setup("bc5"));
    bc_run();
    const COMBAT_ITEM *s0 = bc_s.crew_items[10];
    EXPECT_EQ(N(0x0143), N(s0[1].flags));
    EXPECT_EQ(N(9), N(s0[1].quantity));
    EXPECT_EQ(N(0x0143), N(s0[0].flags));
}

// BC-6: BOARD.CRW is 13 records, no count word: the officers as in party, then records 0, 2 and 3
// with ai 1 and the warrior's THAC0, record 0's hp_max the model's 1-3, 7 and 1 kept; the stream
// ends after the 4 draws.
UTEST(setup, BC_6_board)
{
    ASSERT_TRUE(bc_setup("bc6"));
    bc_run();
    Raw b = get("BOARD.CRW");
    ASSERT_EQ(N(13 * CHARACTER_SIZE), N(b.size));
    uint8_t rec[CHARACTER_SIZE];
    for (int i = 0; i < 10; i++) {
        world_character_write(&bc_out.crew[i], rec);
        EXPECT_EQ(0, memcmp(rec, b.bytes + (size_t)i * CHARACTER_SIZE, CHARACTER_SIZE));
    }
    uint32_t m = m_after(SEED, 3);
    int16_t hp_max0 = (int16_t)((int32_t)m_draw(&m) * 3 / 0x8000 + 1);
    static const int from[3] = {0, 2, 3};
    for (int k = 0; k < 3; k++) {
        CHARACTER want = bc_sailors[from[k]];
        want.ai = 1;
        want.thac0 = want.level == 5 ? THAC0_L5 : THAC0_L0;
        if (k == 0) {
            want.hp_max = hp_max0;
        }
        world_character_write(&want, rec);
        EXPECT_EQ(0, memcmp(rec, b.bytes + (size_t)(10 + k) * CHARACTER_SIZE, CHARACTER_SIZE));
    }
    EXPECT_EQ(N(m), N(bc_rng.seed));
    raw_free(&b);
}

// BC-7: TA-1.0.1.10 §4.11.
UTEST(setup, BC_7_locals)
{
    ASSERT_TRUE(bc_setup("bc7"));
    bc_run();
    EXPECT_TRUE(globals_kept());
}

// --------------------------------------------------------------------- EI: enemy_items_load

static OtcState ei_s;
static BorlandRand ei_rng;
static char opcrew_name[] = "OPCREW.CRW";

// The test's ITEMS.ITM open in the local state, its fields at sentinels.
static bool ei_setup(const char *leaf)
{
    if (!start(leaf) || !items_put() || !content_set_installation(fx.game)) {
        return false;
    }
    memset(&ei_s, 0, sizeof ei_s);
    ei_s.items_file = file_open("ITEMS.ITM", "c");
    ei_s.enemy_levels = 77;
    ei_s.enemy_count = 5;
    ei_s.enemy_items = (COMBAT_ITEM **)&ei_s;
    ei_s.enemy_talks = 1;
    ei_rng.seed = SEED;
    globals_snap();
    return ei_s.items_file != NULL;
}

// EI-1: no file, then an empty file: NULL, 0, returns 0, levels 0.
UTEST(setup, EI_1_no_file)
{
    ASSERT_TRUE(ei_setup("ei1"));
    EXPECT_EQ(N(0), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_TRUE(ei_s.enemy_items == NULL);
    EXPECT_EQ(N(0), N(ei_s.enemy_count));
    EXPECT_EQ(N(0), N(ei_s.enemy_levels));
    ASSERT_TRUE(put("OPCREW.CRW", "", 0));
    ei_s.enemy_levels = 77;
    ei_s.enemy_count = 5;
    ei_s.enemy_items = (COMBAT_ITEM **)&ei_s;
    EXPECT_EQ(N(0), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_TRUE(ei_s.enemy_items == NULL);
    EXPECT_EQ(N(0), N(ei_s.enemy_count));
    EXPECT_EQ(N(0), N(ei_s.enemy_levels));
    EXPECT_EQ(N(SEED), N(ei_rng.seed));
}

// EI-2: a count word of 0.
UTEST(setup, EI_2_count_0)
{
    ASSERT_TRUE(ei_setup("ei2"));
    ASSERT_TRUE(put("OPCREW.CRW", "\0\0", 2));
    EXPECT_EQ(N(0), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_TRUE(ei_s.enemy_items == NULL);
    EXPECT_EQ(N(0), N(ei_s.enemy_count));
}

// EI-3: count 3 of 4 records: record 0's 200h clears enemy_talks; the levels of hp 1, not hp 0;
// returns 2, count 3, the 4th unread. Then 200h on record 1 alone: enemy_talks stays 1.
UTEST(setup, EI_3_count_and_undead)
{
    ASSERT_TRUE(ei_setup("ei3"));
    CHARACTER c[4] = {chr(1, 5, 30), chr(0, 5, 30), chr(1, 2, 30), chr(1, 9, 30)};
    c[0].creature_bits = 0x200;
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 4, 3));
    EXPECT_EQ(N(2), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_EQ(N(0), N(ei_s.enemy_talks));
    EXPECT_EQ(N(3), N(ei_s.enemy_count));
    EXPECT_EQ(N(7), N(ei_s.enemy_levels));
    item_lists_free(ei_s.enemy_items, ei_s.enemy_count);
    c[0].creature_bits = 0xFDFF;
    c[1].creature_bits = 0x200;
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 4, 3));
    ei_s.enemy_talks = 1;
    EXPECT_EQ(N(2), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_EQ(N(1), N(ei_s.enemy_talks));
    item_lists_free(ei_s.enemy_items, ei_s.enemy_count);
}

// EI-4: each block the ITEMS.ITM records, flags | 40h, 60-62 refilled by the model, 59 and 63 the
// file's; the 3rd record's block; a record without items a block; the stream's end.
UTEST(setup, EI_4_items)
{
    ASSERT_TRUE(ei_setup("ei4"));
    CHARACTER c[4] = {chr(1, 1, 30), chr(1, 1, 30), chr(1, 1, 30), chr(1, 1, 30)};
    c[0].item_ids[0] = 59;
    c[0].item_ids[3] = 60;
    c[0].item_ids[15] = 61;
    c[1].item_ids[2] = 62;
    c[1].item_ids[4] = 63;
    c[2].item_ids[7] = 100;
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 4, 4));
    EXPECT_EQ(N(4), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    uint32_t m = SEED;
    int8_t q60 = m_refill(&m);
    int8_t q61 = m_refill(&m);
    int8_t q62 = m_refill(&m);
    COMBAT_ITEM **l = ei_s.enemy_items;
    EXPECT_EQ(N(59), N(l[0][0].id));
    EXPECT_EQ(N(59 % 40 + 1), N(l[0][0].quantity));
    EXPECT_EQ(N(60), N(l[0][1].id));
    EXPECT_EQ(N(q60), N(l[0][1].quantity));
    EXPECT_EQ(N(61), N(l[0][2].id));
    EXPECT_EQ(N(q61), N(l[0][2].quantity));
    EXPECT_EQ(N(62), N(l[1][0].id));
    EXPECT_EQ(N(q62), N(l[1][0].quantity));
    EXPECT_EQ(N(63), N(l[1][1].id));
    EXPECT_EQ(N(63 % 40 + 1), N(l[1][1].quantity));
    EXPECT_EQ(N(100), N(l[2][0].id));
    EXPECT_EQ(N(0x0143), N(l[2][0].flags));
    EXPECT_EQ(N(2), N(l[2][0].charges));
    ITEM want = item(100, 21);
    EXPECT_EQ(0, memcmp(l[2][0].effects, want.effects, sizeof want.effects));
    EXPECT_TRUE(l[3] != NULL);
    EXPECT_EQ(N(m), N(ei_rng.seed));
    item_lists_free(ei_s.enemy_items, ei_s.enemy_count);
}

// EI-5: 144 records (C8): count 144, the sums over all, the 144th block, the living.
static CHARACTER ei5_record(int i)
{
    CHARACTER c = chr((int16_t)(i % 4 == 3 ? 0 : 1), 1, 30);
    c.item_ids[0] = (int16_t)(i == 143 ? 101 : 100);
    return c;
}

UTEST(setup, EI_5_144)
{
    ASSERT_TRUE(ei_setup("ei5"));
    ASSERT_TRUE(crw_gen("OPCREW.CRW", 144, 144, ei5_record));
    EXPECT_EQ(N(108), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_EQ(N(144), N(ei_s.enemy_count));
    EXPECT_EQ(N(108), N(ei_s.enemy_levels));
    EXPECT_EQ(N(101), N(ei_s.enemy_items[143][0].id));
    item_lists_free(ei_s.enemy_items, ei_s.enemy_count);
}

// EI-6: TA-1.0.1.10 §4.11.
UTEST(setup, EI_6_locals)
{
    ASSERT_TRUE(ei_setup("ei6"));
    CHARACTER c[2] = {chr(1, 1, 30), chr(1, 1, 30)};
    c[0].item_ids[0] = 60;
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 2, 2));
    EXPECT_EQ(N(2), N(enemy_items_load(&ei_s, opcrew_name, &ei_rng)));
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------------ IC: crew_icons_collect

static char board_name[] = "BOARD.CRW";

// IC-1: offset 0, icons 7, 13h, 7, 9: [12h, 13h, 7, 9], 4; then offset 2, icons 9 and 21: 21
// appended, 5 (the count not reset, no second 12h, 13h).
UTEST(setup, IC_1_collect)
{
    ASSERT_TRUE(start("ic1"));
    CHARACTER ours[4] = {chr(1, 1, 7), chr(1, 1, 0x13), chr(1, 1, 7), chr(1, 1, 9)};
    CHARACTER theirs[2] = {chr(1, 1, 9), chr(1, 1, 21)};
    ASSERT_TRUE(crw_put("BOARD.CRW", ours, 4, -1));
    ASSERT_TRUE(crw_put("OPCREW.CRW", theirs, 2, 2));
    uint8_t ids[48];
    memset(ids, 0xEE, sizeof ids);
    EXPECT_EQ(N(4), N(crew_icons_collect(board_name, 4, ids, 0)));
    static const uint8_t want[5] = {0x12, 0x13, 7, 9, 21};
    EXPECT_EQ(0, memcmp(ids, want, 4));
    EXPECT_EQ(N(0xEE), N(ids[4]));
    EXPECT_EQ(N(5), N(crew_icons_collect(opcrew_name, 2, ids, 2)));
    EXPECT_EQ(0, memcmp(ids, want, 5));
    EXPECT_EQ(N(5), N(g_otc.icon_id_count));
}

// IC-2: 47 icons and a new one: index 47 written, 48.
UTEST(setup, IC_2_last_index)
{
    ASSERT_TRUE(start("ic2"));
    CHARACTER c = chr(1, 1, 200);
    ASSERT_TRUE(crw_put("BOARD.CRW", &c, 1, -1));
    uint8_t ids[48];
    for (int i = 0; i < 48; i++) {
        ids[i] = (uint8_t)(100 + i);
    }
    g_otc.icon_id_count = 47;
    EXPECT_EQ(N(48), N(crew_icons_collect(board_name, 1, ids, 0)));
    EXPECT_EQ(N(200), N(ids[47]));
}

// --------------------------------------------------------------------- IL: icon_lib_load

// IL-1: ids [12h, 13h, 9, 0Dh] of the sandbox's ICON0.LIB: the block the test builds; the slots.
UTEST(setup, IL_1_sandbox)
{
    SANDBOX_CASE();
    ASSERT_TRUE(start("il1"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    Raw lib = sand("ICON0.LIB");
    ASSERT_TRUE(lib.bytes != NULL);
    uint8_t ids[4] = {0x12, 0x13, 9, 0x0D};
    icon_lib_load(ids, 4);
    uint16_t size = 0;
    Raw want = icon_block_expected(&lib, ids, 4, &size);
    ASSERT_TRUE(g_otc.icon_lib != NULL);
    EXPECT_EQ(0, memcmp(g_otc.icon_lib, want.bytes, size));
    EXPECT_EQ(N(0), N(le32((const uint8_t *)g_otc.icon_lib + 16)));
    EXPECT_EQ(N(0), N(g_otc.icon_slots[0x12]));
    EXPECT_EQ(N(1), N(g_otc.icon_slots[0x13]));
    EXPECT_EQ(N(2), N(g_otc.icon_slots[9]));
    EXPECT_EQ(N(3), N(g_otc.icon_slots[0x0D]));
    EXPECT_EQ(N(0xFF), N(g_otc.icon_slots[0]));
    EXPECT_EQ(N(0xFF), N(g_otc.icon_slots[1]));
    EXPECT_EQ(N(0), N(g_otc.icon_slots[4]));
    raw_free(&want);
    raw_free(&lib);
}

// The test's ICON0.LIB of n entries, each frame 1 x 1 but entry 0's frame 1 (1 x h1).
static bool icon0_setup(const char *leaf, size_t n, uint16_t h1, Raw *out)
{
    if (!start(leaf)) {
        return false;
    }
    IconSpec *e = calloc(n, sizeof *e);
    if (e == NULL) {
        return false;
    }
    for (size_t i = 0; i < n; i++) {
        for (int k = 0; k < 4; k++) {
            e[i].w[k] = 1;
            e[i].h[k] = 1;
        }
    }
    e[0].h[1] = h1;
    *out = icon0_make(e, n);
    free(e);
    return inst_put("ICON0.LIB", out->bytes, out->size) && content_set_installation(fx.game);
}

// IL-2: frame 0 1 x 1, frame 1 1 x 21: the writes end on the block's last byte (72).
UTEST(setup, IL_2_block_fits)
{
    Raw lib;
    ASSERT_TRUE(icon0_setup("il2", 1, 21, &lib));
    uint8_t ids[1] = {0};
    icon_lib_load(ids, 1);
    uint16_t size = 0;
    Raw want = icon_block_expected(&lib, ids, 1, &size);
    EXPECT_EQ(N(72), N(size));
    EXPECT_EQ(0, memcmp(g_otc.icon_lib, want.bytes, size));
    EXPECT_NE(N(0), N(((const uint8_t *)g_otc.icon_lib)[71]));
    raw_free(&want);
    raw_free(&lib);
}

// IL-3: 48 entries, ids 0 and 47: icon_slots[47] its slot.
UTEST(setup, IL_3_id_47)
{
    Raw lib;
    ASSERT_TRUE(icon0_setup("il3", 48, 1, &lib));
    uint8_t ids[2] = {0, 47};
    icon_lib_load(ids, 2);
    EXPECT_EQ(N(0), N(g_otc.icon_slots[0]));
    EXPECT_EQ(N(1), N(g_otc.icon_slots[47]));
    raw_free(&lib);
}

// IL-4: [DR-1.0.1 #326] the block's size comes from the first frames of ids[0..count - 1] alone:
// entry 0's frames 1 x 7, entry 1's 1 x 1, and ids {0, 1} with count 1. The size is 1 * 8 + 14h +
// 28h + 1 * 7 * 4 = 96; the copy (2 offsets, the entry's header, four frames of 9 + 7 bytes) ends
// at 8 + 4 + 4 * 16 = 76, the last frame's last pixel on byte 75.
UTEST(setup, IL_4_size_from_count_ids)
{
    ASSERT_TRUE(start("il4"));
    IconSpec e[2];
    for (int k = 0; k < 4; k++) {
        e[0].w[k] = 1;
        e[0].h[k] = 7;
        e[1].w[k] = 1;
        e[1].h[k] = 1;
    }
    Raw lib = icon0_make(e, 2);
    ASSERT_TRUE(inst_put("ICON0.LIB", lib.bytes, lib.size) && content_set_installation(fx.game));
    uint8_t ids[2] = {0, 1};
    icon_lib_load(ids, 1);
    uint16_t size = 0;
    Raw want = icon_block_expected(&lib, ids, 1, &size);
    EXPECT_EQ(N(96), N(size));
    ASSERT_TRUE(g_otc.icon_lib != NULL);
    EXPECT_EQ(0, memcmp(g_otc.icon_lib, want.bytes, size));
    EXPECT_EQ(N(8), N(le32((const uint8_t *)g_otc.icon_lib)));
    EXPECT_NE(N(0), N(((const uint8_t *)g_otc.icon_lib)[75]));
    EXPECT_EQ(N(0), N(g_otc.icon_slots[0]));
    raw_free(&want);
    raw_free(&lib);
}

// --------------------------------------------------------------- FS, IP, SP, FL: the helpers

// FS-1: a block of 2 entries, (1, 1) and (2, 3).
UTEST(setup, FS_1_size)
{
    ASSERT_TRUE(start("fs1"));
    static uint8_t lib[20];
    put_le32(lib, 12);
    put_le32(lib + 4, 16);
    put_le16(lib + 12, 1);
    put_le16(lib + 14, 1);
    put_le16(lib + 16, 2);
    put_le16(lib + 18, 3);
    FIGURE_POS pos;
    memset(&pos, 0x33, sizeof pos);
    pos.icon = 0;
    figure_size_from_icon(&pos, lib);
    EXPECT_EQ(N(1), N(pos.width));
    EXPECT_EQ(N(1), N(pos.height));
    EXPECT_EQ(N(0x33), N(pos.facing));
    EXPECT_EQ(N(0x3333), N(pos.x));
    EXPECT_EQ(N(0x3333), N(pos.y));
    EXPECT_EQ(N(0x3333), N(pos.deck));
    EXPECT_EQ(N(0x3333), N(pos.level));
    pos.icon = 1;
    figure_size_from_icon(&pos, lib);
    EXPECT_EQ(N(2), N(pos.width));
    EXPECT_EQ(N(3), N(pos.height));
    EXPECT_EQ(N(1), N(pos.icon));
}

// IP-1: 3 records: index 2 its x and y, 1; index 3 past the end, 0 and 0 (D-8).
UTEST(setup, IP_1_record)
{
    ASSERT_TRUE(start("ip1"));
    Raw r = ipc_make(5, 0);
    ASSERT_TRUE(inst_put("S5C0.IPC", r.bytes, 3 * IPC_POS_SIZE));
    ASSERT_TRUE(content_set_installation(fx.game));
    FILEOBJ *f = file_open("S5C0.IPC", "r");
    ASSERT_TRUE(f != NULL);
    FIGURE_POS pos;
    memset(&pos, 0x33, sizeof pos);
    EXPECT_EQ(N(1), N(ipc_pos_read(&pos, 2, f)));
    EXPECT_EQ(N(ipc_x(&r, 2)), N(pos.x));
    EXPECT_EQ(N(ipc_y(&r, 2)), N(pos.y));
    EXPECT_EQ(N(0x3333), N(pos.deck));
    EXPECT_EQ(N(1), N(ipc_pos_read(&pos, 3, f)));
    EXPECT_EQ(N(0), N(pos.x));
    EXPECT_EQ(N(0), N(pos.y));
    file_close(f);
    raw_free(&r);
}

// SP-1: entries 10 and 11 of the sandbox's SPELLANM.LIB: n * s + 2n bytes from the entry + 2,
// then 4 zero bytes; the two differ.
UTEST(setup, SP_1_spellanm)
{
    SANDBOX_CASE();
    ASSERT_TRUE(start("sp1"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    Raw lib = sand("SPELLANM.LIB");
    ASSERT_TRUE(lib.bytes != NULL && lib.size > 12 * 4);
    g_otc.spellanm_file = file_open("SPELLANM.LIB", "c");
    ASSERT_TRUE(g_otc.spellanm_file != NULL);
    const uint8_t *blocks[2];
    size_t sizes[2];
    for (int i = 0; i < 2; i++) {
        size_t live = mem_test_live();
        const uint8_t *b = spellanm_load((int16_t)(10 + i));
        EXPECT_EQ(N(live + 1), N(mem_test_live()));
        const uint8_t *e = lib.bytes + le32(lib.bytes + (size_t)(10 + i) * 4);
        size_t n = le16(e);
        size_t bytes = n * le16(e + 2) + 2 * n;
        EXPECT_EQ(0, memcmp(b, e + 2, bytes));
        static const uint8_t zero[4] = {0};
        EXPECT_EQ(0, memcmp(b + bytes, zero, 4));
        blocks[i] = b;
        sizes[i] = bytes;
    }
    EXPECT_TRUE(sizes[0] != sizes[1] ||
                memcmp(blocks[0], blocks[1], sizes[0] < sizes[1] ? sizes[0] : sizes[1]) != 0);
    file_close(g_otc.spellanm_file);
    raw_free(&lib);
}

// FL-1: NULL, nothing; 2 blocks and the list, 3 freed; count 0, the list alone.
UTEST(setup, FL_1_free)
{
    ASSERT_TRUE(start("fl1"));
    size_t live = mem_test_live();
    item_lists_free(NULL, 3);
    EXPECT_EQ(N(live), N(mem_test_live()));
    COMBAT_ITEM **l = mem_alloc("t", 2 * sizeof(COMBAT_ITEM *));
    ASSERT_TRUE(l != NULL);
    l[0] = mem_alloc("t", 27);
    l[1] = mem_alloc("t", 53);
    EXPECT_EQ(N(live + 3), N(mem_test_live()));
    item_lists_free(l, 2);
    EXPECT_EQ(N(live), N(mem_test_live()));
    l = mem_alloc("t", 2 * sizeof(COMBAT_ITEM *));
    ASSERT_TRUE(l != NULL);
    item_lists_free(l, 0);
    EXPECT_EQ(N(live), N(mem_test_live()));
}

// ------------------------------------------------------------ OR: oml_random_open_cell

// A 10 x 8 level at slot 0 (and at 129 when other is not NULL), the file open.
static Raw or_raw;
static FILEOBJ *or_file;

static bool or_setup(const char *leaf, const Open *open, size_t n, const Open *other, size_t m)
{
    if (!start(leaf)) {
        return false;
    }
    uint8_t *c0 = cells_make(10, 8, open, n);
    uint8_t *c1 = cells_make(10, 8, other, m);
    const int slots[2] = {0, 129};
    const uint8_t *cells[2] = {c0, c1};
    or_raw = oml_cells(slots, cells, other != NULL ? 2 : 1, 10, 8);
    free(c0);
    free(c1);
    if (!inst_put("DNG0.OML", or_raw.bytes, or_raw.size) || !content_set_installation(fx.game)) {
        return false;
    }
    or_file = file_open("DNG0.OML", "r");
    globals_snap();
    return or_file != NULL;
}

// The first seed from 1 whose model, on lvl, finds a cell on exactly try `tries` (0: never) at
// (x, y) when x is not negative.
static uint32_t seed_where(const Lvl *l, int tries, int x, int y)
{
    for (uint32_t s = 1; s < 2000000u; s++) {
        uint32_t m = s;
        int16_t cx = -1;
        int16_t cy = -1;
        int draws = 0;
        int found = m_open_cell(l, &m, &cx, &cy, &draws);
        bool hit_try = tries == 0 ? found == 0 && draws == 60 : found == 1 && draws == 2 * tries;
        if (hit_try && (x < 0 || (cx == x && cy == y))) {
            return s;
        }
    }
    return 0;
}

// OR-1: one open cell (8, 7) and (7, 6) area 1 flags 1, the rest area 0: a first-try seed finds it
// in 2 draws; a seed whose first try is (7, 6) goes on; one whose first is an area-0 cell too.
UTEST(setup, OR_1_open_cell)
{
    static const Open open[2] = {{8, 7, 0}, {7, 6, 1}};
    ASSERT_TRUE(or_setup("or1", open, 2, NULL, 0));
    Lvl l = lvl_of(&or_raw, 0);
    uint32_t s = seed_where(&l, 1, 8, 7);
    ASSERT_NE(N(0), N(s));
    BorlandRand rng = {s};
    int16_t x = -1;
    int16_t y = -1;
    EXPECT_EQ(N(1), N(oml_random_open_cell(or_file, 0, &x, &y, &rng)));
    EXPECT_EQ(N(8), N(x));
    EXPECT_EQ(N(7), N(y));
    EXPECT_EQ(N(m_after(s, 2)), N(rng.seed));
    // A seed whose first try is (7, 6) (flags 1) and one whose first is an area-0 cell: neither
    // is taken; both end at (8, 7) after more draws.
    for (uint32_t t = 1; t < 100000u; t++) {
        uint32_t m = t;
        int16_t fx0 = (int16_t)(4 * (int32_t)m_draw(&m) / 0x8000 + 6);
        int16_t fy0 = (int16_t)(2 * (int32_t)m_draw(&m) / 0x8000 + 6);
        if (!(fx0 == 7 && fy0 == 6)) {
            continue;
        }
        m = t;
        int16_t mx = -1;
        int16_t my = -1;
        int draws = 0;
        int found = m_open_cell(&l, &m, &mx, &my, &draws);
        rng.seed = t;
        x = -1;
        y = -1;
        EXPECT_EQ(N(found), N(oml_random_open_cell(or_file, 0, &x, &y, &rng)));
        EXPECT_TRUE(draws > 2);
        EXPECT_EQ(N(m), N(rng.seed));
        if (found) {
            EXPECT_EQ(N(8), N(x));
            EXPECT_EQ(N(7), N(y));
        }
        break;
    }
    EXPECT_TRUE(globals_kept());
}

// OR-2: a seed whose first hit is try 29: 1 after 58 draws; try 30: 0, x and y untouched, 60.
UTEST(setup, OR_2_try_29_30)
{
    static const Open open[1] = {{8, 7, 0}};
    ASSERT_TRUE(or_setup("or2", open, 1, NULL, 0));
    Lvl l = lvl_of(&or_raw, 0);
    uint32_t s29 = seed_where(&l, 29, 8, 7);
    ASSERT_NE(N(0), N(s29));
    BorlandRand rng = {s29};
    int16_t x = -1;
    int16_t y = -1;
    EXPECT_EQ(N(1), N(oml_random_open_cell(or_file, 0, &x, &y, &rng)));
    EXPECT_EQ(N(8), N(x));
    EXPECT_EQ(N(7), N(y));
    EXPECT_EQ(N(m_after(s29, 58)), N(rng.seed));
    // Try 30's hit: the 29 tries before it miss and the 30th's cell is (8, 7).
    uint32_t s30 = 0;
    for (uint32_t s = 1; s30 == 0 && s < 4000000u; s++) {
        uint32_t m = s;
        int16_t mx = -1;
        int16_t my = -1;
        int draws = 0;
        if (m_open_cell(&l, &m, &mx, &my, &draws) != 0) {
            continue;
        }
        uint32_t k = m_after(s, 58);
        int16_t cx = (int16_t)(4 * (int32_t)m_draw(&k) / 0x8000 + 6);
        int16_t cy = (int16_t)(2 * (int32_t)m_draw(&k) / 0x8000 + 6);
        if (cx == 8 && cy == 7) {
            s30 = s;
        }
    }
    ASSERT_NE(N(0), N(s30));
    rng.seed = s30;
    x = -1;
    y = -2;
    EXPECT_EQ(N(0), N(oml_random_open_cell(or_file, 0, &x, &y, &rng)));
    EXPECT_EQ(N(-1), N(x));
    EXPECT_EQ(N(-2), N(y));
    EXPECT_EQ(N(m_after(s30, 60)), N(rng.seed));
}

// OR-3: no open cell: 0 after 60 draws.
UTEST(setup, OR_3_none)
{
    static const Open open[1] = {{8, 7, 1}};
    ASSERT_TRUE(or_setup("or3", open, 1, NULL, 0));
    BorlandRand rng = {SEED};
    int16_t x = -1;
    int16_t y = -1;
    EXPECT_EQ(N(0), N(oml_random_open_cell(or_file, 0, &x, &y, &rng)));
    EXPECT_EQ(N(-1), N(x));
    EXPECT_EQ(N(m_after(SEED, 60)), N(rng.seed));
}

// OR-4: level -1 reads slot 129's cells, not slot 0's.
UTEST(setup, OR_4_level_minus_1)
{
    static const Open slot0[1] = {{6, 6, 0}};
    static const Open slot129[1] = {{9, 7, 0}};
    ASSERT_TRUE(or_setup("or4", slot0, 1, slot129, 1));
    Lvl l = lvl_of(&or_raw, 129);
    uint32_t s = seed_where(&l, 1, 9, 7);
    ASSERT_NE(N(0), N(s));
    BorlandRand rng = {s};
    int16_t x = -1;
    int16_t y = -1;
    EXPECT_EQ(N(1), N(oml_random_open_cell(or_file, -1, &x, &y, &rng)));
    EXPECT_EQ(N(9), N(x));
    EXPECT_EQ(N(7), N(y));
}

// OR-5: TA-1.0.1.10 §4.11.
UTEST(setup, OR_5_locals)
{
    static const Open open[1] = {{8, 7, 0}};
    ASSERT_TRUE(or_setup("or5", open, 1, NULL, 0));
    BorlandRand rng = {SEED};
    int16_t x = -1;
    int16_t y = -1;
    (void)oml_random_open_cell(or_file, 0, &x, &y, &rng);
    EXPECT_TRUE(globals_kept());
}

// ----------------------------------------------------------- CD: citadel_defenders_scatter

// 2 ours, then theirs enemy figures at sentinels, the enemy's map with slot 129 of open's cells.
static OtcState cd_s;
static FIGURE cd_figs[16];

static bool cd_setup(const char *leaf, int theirs, const Open *open, size_t n)
{
    if (!or_setup(leaf, open, 0, open, n)) {
        return false;
    }
    memset(&cd_s, 0, sizeof cd_s);
    memset(cd_figs, 0, sizeof cd_figs);
    cd_s.enemy_map_file = or_file;
    cd_s.figures = cd_figs;
    cd_s.figure_count = (int16_t)(2 + theirs);
    for (int i = 0; i < 2 + theirs; i++) {
        cd_figs[i].side = (uint8_t)(i < 2 ? 0 : 1);
        cd_figs[i].pos.x = (int16_t)(100 + i);
        cd_figs[i].pos.y = (int16_t)(200 + i);
        cd_figs[i].pos.level = 3;
    }
    globals_snap();
    return true;
}

static const Open cd_open[6] = {{6, 6, 0}, {7, 6, 0}, {9, 7, 0}, {8, 6, 0}, {6, 7, 0}, {9, 6, 1}};

// CD-1: 10 enemy figures: none moved, no draw; 11: the first 10 (from index 2) at the model's
// cells, level -1; the 11th and ours unchanged.
UTEST(setup, CD_1_scatter)
{
    ASSERT_TRUE(cd_setup("cd1", 10, cd_open, COUNT(cd_open)));
    BorlandRand rng = {SEED};
    citadel_defenders_scatter(&cd_s, &rng);
    EXPECT_EQ(N(SEED), N(rng.seed));
    for (int i = 0; i < 12; i++) {
        EXPECT_EQ(N(100 + i), N(cd_figs[i].pos.x));
        EXPECT_EQ(N(3), N(cd_figs[i].pos.level));
    }
    ASSERT_TRUE(cd_setup("cd1b", 11, cd_open, COUNT(cd_open)));
    rng.seed = SEED;
    citadel_defenders_scatter(&cd_s, &rng);
    Lvl l = lvl_of(&or_raw, 129);
    uint32_t m = SEED;
    for (int i = 0; i < 13; i++) {
        int16_t x = (int16_t)(100 + i);
        int16_t y = (int16_t)(200 + i);
        int16_t level = 3;
        if (i >= 2 && i < 12) {
            int draws = 0;
            if (m_open_cell(&l, &m, &x, &y, &draws) != 0) {
                level = -1;
            } else {
                x = (int16_t)(100 + i);
                y = (int16_t)(200 + i);
            }
        }
        EXPECT_EQ(N(x), N(cd_figs[i].pos.x));
        EXPECT_EQ(N(y), N(cd_figs[i].pos.y));
        EXPECT_EQ(N(level), N(cd_figs[i].pos.level));
    }
    EXPECT_EQ(N(m), N(rng.seed));
    EXPECT_TRUE(globals_kept());
}

// CD-2: no open cell at slot 129: none moved, 600 draws.
UTEST(setup, CD_2_no_cell)
{
    static const Open shut[1] = {{6, 6, 1}};
    ASSERT_TRUE(cd_setup("cd2", 11, shut, 1));
    BorlandRand rng = {SEED};
    citadel_defenders_scatter(&cd_s, &rng);
    for (int i = 0; i < 13; i++) {
        EXPECT_EQ(N(100 + i), N(cd_figs[i].pos.x));
        EXPECT_EQ(N(3), N(cd_figs[i].pos.level));
    }
    EXPECT_EQ(N(m_after(SEED, 600)), N(rng.seed));
}

// ------------------------------------------------------------ PF: combat_place_figures

static PARTY pf_party;

// The test's installation (S5C0/C1, S3C0/C1) and pf_crews.
static bool pf_setup(const char *leaf)
{
    memset(&pf_party, 0, sizeof pf_party);
    pf_party.crew[0].icon = 9;
    return start(leaf) && ipc_put(5, 0) && ipc_put(5, 1) && ipc_put(3, 0) && ipc_put(3, 1) &&
           content_set_installation(fx.game) && pf_crews();
}

// PF-1: types 1-11 and 99 on the sandbox's IPC files, deck 0: figure n of a side at S<t>C0 /
// S<t>C1 record n; the model's facings; 12 + 11; type 99 goes on into the scatter on DNG98's slot
// 129.
UTEST(setup, PF_1_types)
{
    SANDBOX_CASE();
    ASSERT_TRUE(start("pf1"));
    ASSERT_TRUE(content_set_installation(game_dir()));
    ASSERT_TRUE(pf_crews());
    static const int types[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 99};
    for (size_t t = 0; t < COUNT(types); t++) {
        char rel[32];
        snprintf(rel, sizeof rel, "ART/S%dC0.IPC", types[t]);
        Raw ours = sand(rel);
        snprintf(rel, sizeof rel, "ART/S%dC1.IPC", types[t]);
        Raw theirs = sand(rel);
        ASSERT_TRUE(ours.bytes != NULL && theirs.bytes != NULL);
        OtcState s;
        pf_state(&s, 10, 17, 19, 1, (int16_t)types[t]);
        Raw dng = {NULL, 0};
        if (types[t] == 99) {
            dng = sand("ART/DNG98.OML");
            s.enemy_map_file = file_open("DNG98.OML", "r");
            ASSERT_TRUE(s.enemy_map_file != NULL);
        }
        BorlandRand rng = {SEED};
        globals_snap();
        combat_place_figures(&pf_party, &s, &rng);
        uint32_t m = SEED;
        if (types[t] != 99) {
            EXPECT_TRUE(pf_figures_are(&s, &ours, &theirs, &m));
        } else {
            // The scatter moves the enemy's first 10; the rest as placed.
            FIGURE placed[23];
            memcpy(placed, s.figures, sizeof placed);
            Lvl l = lvl_of(&dng, 129);
            uint32_t k = m_after(SEED, 23);
            for (int i = 12; i < 22; i++) {
                int16_t x = 0;
                int16_t y = 0;
                int draws = 0;
                if (m_open_cell(&l, &k, &x, &y, &draws) != 0) {
                    EXPECT_EQ(N(x), N(s.figures[i].pos.x));
                    EXPECT_EQ(N(y), N(s.figures[i].pos.y));
                    EXPECT_EQ(N(-1), N(s.figures[i].pos.level));
                    placed[i].pos.x = ipc_x(&theirs, i - 11);
                    placed[i].pos.y = ipc_y(&theirs, i - 11);
                    placed[i].pos.level = 0;
                }
            }
            memcpy(s.figures, placed, sizeof placed);
            EXPECT_TRUE(pf_figures_are(&s, &ours, &theirs, &m));
            m = k;
            file_close(s.enemy_map_file);
            raw_free(&dng);
        }
        EXPECT_EQ(N(m), N(rng.seed));
        EXPECT_TRUE(globals_kept());
        raw_free(&ours);
        raw_free(&theirs);
    }
}

// PF-2: the same crews on the test's S5: officer 9 single, record 10 starts a group of 5, the 6th
// (15) the next; the enemy's record 7 single, 8 a group; hp 0 and 1 counted.
UTEST(setup, PF_2_groups)
{
    ASSERT_TRUE(pf_setup("pf2"));
    OtcState s;
    pf_state(&s, 10, 17, 19, 3, 5);
    BorlandRand rng = {SEED};
    globals_snap();
    combat_place_figures(&pf_party, &s, &rng);
    Raw ours = ipc_make(5, 0);
    Raw theirs = ipc_make(5, 1);
    uint32_t m = SEED;
    EXPECT_TRUE(pf_figures_are(&s, &ours, &theirs, &m));
    EXPECT_EQ(N(m), N(rng.seed));
    EXPECT_EQ(N(0), N(s.figures[23].side | s.figures[23].members | s.figures[23].pos.x));
    // [DR-1.0.1 #326] Slots left of side 1 by an earlier fight: the officers' figures are side 0.
    pf_state(&s, 10, 17, 19, 3, 5);
    for (int i = 0; i < 10; i++) {
        s.figures[i].side = 1;
    }
    rng.seed = SEED;
    combat_place_figures(&pf_party, &s, &rng);
    for (int i = 0; i < 10; i++) {
        EXPECT_EQ(N(0), N(s.figures[i].side));
    }
    raw_free(&ours);
    raw_free(&theirs);
}

// PF-3: 56 crew and 144 enemies: ours 19 placed and the 20th counted; the enemy's first at slot
// 19, 19 placed; slot 38 side 1 and first 63, the rest 0; slot 39 zero; count 40 (GD §13).
UTEST(setup, PF_3_twenty)
{
    ASSERT_TRUE(start("pf3") && ipc_put(5, 0) && ipc_put(5, 1) &&
                content_set_installation(fx.game));
    ASSERT_TRUE(crw_gen("BOARD.CRW", 56, -1, chr_ours));
    ASSERT_TRUE(crw_gen("OPCREW.CRW", 144, 144, chr_theirs));
    OtcState s;
    pf_state(&s, 10, 56, 144, 3, 5);
    BorlandRand rng = {SEED};
    combat_place_figures(&pf_party, &s, &rng);
    EXPECT_EQ(N(40), N(s.figure_count));
    for (int k = 0; k < 19; k++) {
        EXPECT_EQ(N(0), N(s.figures[k].side));
        EXPECT_EQ(N(k < 10 ? k : 10 + (k - 10) * 5), N(s.figures[k].first));
    }
    EXPECT_EQ(N(1), N(s.figures[19].side));
    EXPECT_EQ(N(0), N(s.figures[19].first));
    for (int k = 19; k < 38; k++) {
        int j = k - 19;
        EXPECT_EQ(N(1), N(s.figures[k].side));
        EXPECT_EQ(N(j < 8 ? j : 8 + (j - 8) * 5), N(s.figures[k].first));
        EXPECT_EQ(N(j < 8 ? 1 : 5), N(s.figures[k].members));
    }
    FIGURE z;
    memset(&z, 0, sizeof z);
    z.side = 1;
    z.first = 63;
    EXPECT_EQ(0, memcmp(&z, &s.figures[38], sizeof z));
    memset(&z, 0, sizeof z);
    EXPECT_EQ(0, memcmp(&z, &s.figures[39], sizeof z));
    EXPECT_EQ(N(m_after(SEED, 38)), N(rng.seed));
}

// PF-4: phase 32h, no BOARD.CRW: the walker at S5C0 record 1, facing 0, the captain's icon's slot
// and size; no draw.
UTEST(setup, PF_4_walker)
{
    ASSERT_TRUE(start("pf4") && ipc_put(5, 0) && content_set_installation(fx.game));
    memset(&pf_party, 0, sizeof pf_party);
    pf_party.crew[0].icon = 20;
    OtcState s;
    pf_state(&s, 10, 17, 19, 3, 5);
    s.phase = 0x32;
    memset(&s.walker, 0x33, sizeof s.walker);
    BorlandRand rng = {SEED};
    globals_snap();
    combat_place_figures(&pf_party, &s, &rng);
    Raw ipc = ipc_make(5, 0);
    EXPECT_EQ(N(ipc_x(&ipc, 1)), N(s.walker.x));
    EXPECT_EQ(N(ipc_y(&ipc, 1)), N(s.walker.y));
    EXPECT_EQ(N(0), N(s.walker.facing));
    EXPECT_EQ(N(0), N(s.walker.deck));
    EXPECT_EQ(N(0), N(s.walker.level));
    EXPECT_EQ(N(1), N(s.walker.icon));
    EXPECT_EQ(N(2), N(s.walker.width));
    EXPECT_EQ(N(1), N(s.walker.height));
    EXPECT_EQ(N(SEED), N(rng.seed));
    EXPECT_EQ(N(0), N(s.figure_count));
    EXPECT_TRUE(globals_kept());
    raw_free(&ipc);
}

// PF-5: deck 1, ship 3, enemy 5: ours from S3C1, the enemy from S3C0, the walker from S3C1 (the
// kept code, RL-4).
UTEST(setup, PF_5_our_deck)
{
    ASSERT_TRUE(pf_setup("pf5"));
    OtcState s;
    pf_state(&s, 10, 17, 19, 3, 5);
    s.deck = 1;
    BorlandRand rng = {SEED};
    combat_place_figures(&pf_party, &s, &rng);
    Raw ours = ipc_make(3, 1);
    Raw theirs = ipc_make(3, 0);
    uint32_t m = SEED;
    EXPECT_TRUE(pf_figures_are(&s, &ours, &theirs, &m));
    pf_state(&s, 10, 17, 19, 3, 5);
    s.deck = 1;
    s.phase = 0x32;
    combat_place_figures(&pf_party, &s, &rng);
    EXPECT_EQ(N(ipc_x(&ours, 1)), N(s.walker.x));
    EXPECT_EQ(N(ipc_y(&ours, 1)), N(s.walker.y));
    raw_free(&ours);
    raw_free(&theirs);
}

// PF-6: 18 officers, 18 crew and 8 enemies: 26 figures of 26, no fatal; icon 47's slot read.
static CHARACTER pf6_ours(int i) { return chr(1, 1, (uint8_t)(i == 17 ? 47 : 9)); }

UTEST(setup, PF_6_max_and_icon_47)
{
    ASSERT_TRUE(start("pf6") && ipc_put(5, 0) && ipc_put(5, 1) &&
                content_set_installation(fx.game));
    ASSERT_TRUE(crw_gen("BOARD.CRW", 18, -1, pf6_ours));
    ASSERT_TRUE(crw_gen("OPCREW.CRW", 8, 8, chr_theirs));
    OtcState s;
    pf_state(&s, 18, 18, 8, 3, 5);
    s.icon_slots[47] = 2;
    BorlandRand rng = {SEED};
    combat_place_figures(&pf_party, &s, &rng);
    EXPECT_EQ(N(26), N(s.figure_count));
    EXPECT_EQ(N(2), N(s.figures[17].pos.icon));
    EXPECT_EQ(N(1), N(s.figures[25].side));
    EXPECT_EQ(N(7), N(s.figures[25].first));
}

// PF-7: TA-1.0.1.10 §4.11 (g_sprintf_buf the scratch).
UTEST(setup, PF_7_locals)
{
    ASSERT_TRUE(pf_setup("pf7"));
    OtcState s;
    pf_state(&s, 10, 17, 19, 3, 5);
    BorlandRand rng = {SEED};
    globals_snap();
    combat_place_figures(&pf_party, &s, &rng);
    EXPECT_TRUE(globals_kept());
}

// ------------------------------------------------------------- CI, OM: combat_init, otc_main

// The sandbox as installation; its current game's files copied, OPCREW.CRW as DEFAULT.CRW unless
// opcrew is false, PREFS.DAT music `music`.
static bool sandbox_setup(const char *leaf, bool opcrew, uint8_t music)
{
    if (!start(leaf) || !content_set_installation(game_dir())) {
        return false;
    }
    PREFS p = {music, 1, 1, 1, 2, 3};
    uint8_t prefs[PREFS_SIZE];
    world_prefs_write(&p, prefs);
    return sand_current("DEFAULT.CRW", "DEFAULT.CRW") &&
           sand_current("DEFAULT.PTY", "DEFAULT.PTY") &&
           sand_current("DEFAULT.PIM", "DEFAULT.PIM") && sand_current("CREW.PIM", "CREW.PIM") &&
           put("PREFS.DAT", prefs, sizeof prefs) &&
           (!opcrew || sand_current("DEFAULT.CRW", "OPCREW.CRW"));
}

// lib_init(3)'s engine and the mode, a key queued, the seed SEED.
static void ci_lib(void)
{
    lib_init(3);
    shutdown_init();
    video_load_mode();
    HostInput key;
    memset(&key, 0, sizeof key);
    key.kind = HOST_KEY;
    key.scan = 0x1E;
    key.down = true;
    (void)host_push_input(&key);
    (void)kbd_poll();
    g_rand.seed = SEED;
    g_rec_n = 0; // [DR-1.0.1 #376] lib_init's init cleared
}

// [DR-1.0.1 #376] The tick service run until the tick handler has run once more (SE-3).
static void ci_tick(void)
{
    uint16_t ticks = g_otc.ticks;
    for (int i = 0; i < 20 && g_otc.ticks == ticks; i++) {
        timer_run_ticks();
    }
}

// The sandbox's 65 draws of combat_init(1, 1, x) (6 officers' and 30 enemies' refills, 29
// facings) from SEED.
enum { SANDBOX_DRAWS = 65 };

// [DR-1.0.1 #309] combat_initiative_roll is ported: no third name (CP_309 §4 CI-1). [DR-1.0.1 #310]
// crew_file_ac_update is ported: no name, its reads ac_model's (CP_310 §4).

// [DR-1.0.1 #309] The order after combat_init's roll (CP_309 §4 CI-1): count entries holding each
// figure once, the initiatives nondecreasing, each figure's the model's draw from seed (rand(100)
// for figure i at draw i), flags 0, order_pos 0. Equal initiatives' order is deck.turn's.
static bool order_rolled(int count, uint32_t seed)
{
    int seen[64];
    if (count > (int)COUNT(seen) || g_otc.init_order == NULL || g_otc.order_pos != 0) {
        return false;
    }
    uint8_t want[64];
    for (int i = 0; i < count; i++) {
        want[i] = (uint8_t)((int32_t)m_draw(&seed) * 100 / 0x8000);
        seen[i] = 0;
    }
    for (int j = 0; j < count; j++) {
        const COMBAT_ORDER *e = &g_otc.init_order[j];
        if (e->figure >= count || seen[e->figure]++ != 0 || e->flags != 0 ||
            e->initiative != want[e->figure] ||
            (j > 0 && g_otc.init_order[j - 1].initiative > e->initiative)) {
            fprintf(stderr, "order entry %d: figure %d, initiative %d, flags %d\n", j, e->figure,
                    e->initiative, e->flags);
            return false;
        }
    }
    return true;
}

// CI-1: combat_init(1, 1, 0), music on, a key queued: the state CP_302 §4 lists. [DR-1.0.1 #305]
// Then the tick handler until g_otc.ticks is 2: F0h-FFh rotated once, the song still 3 (CP_305
// §4 CI-1). [DR-1.0.1 #376] SE-1, SE-3 (CP_376 §4): the record of combat_init and the ticks; then
// Ctrl+S twice, a tick after each.
UTEST(setup, CI_1_init)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("ci1", true, 1));
    ci_lib();
    Raw opcrew = get("OPCREW.CRW"); // [DR-1.0.1 #303]
    ASSERT_TRUE(opcrew.bytes != NULL && opcrew.size > 2);
    EXPECT_NE(N(0), N(g_input_count));
    g_timer_ticked = 1; // [DR-1.0.1 #326]
    combat_init(1, 1, 0);
    // [DR-1.0.1 #376] SE-1: with PREFS.DAT's music on, song 3 played, the sandbox's own.
    EXPECT_STREQ("play 3", rec_text());
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    // [DR-1.0.1 #326] The colours 30h/34h/3Dh, a buffer with no erase records, OPARLY.BTN's
    // chain, and no tick pending.
    EXPECT_EQ(N(0x30), N(g_gui_color_light));
    EXPECT_EQ(N(0x34), N(g_gui_color_face));
    EXPECT_EQ(N(0x3D), N(g_gui_color_dark));
    EXPECT_TRUE(g_otc.drawbuf != NULL && g_otc.drawbuf->erase == NULL &&
                g_otc.drawbuf->erase_buf == NULL);
    EXPECT_TRUE(g_otc.parley_buttons != NULL);
    EXPECT_EQ(N(0), N(g_timer_ticked));
    EXPECT_EQ(N(3), N(g_otc.view_row));
    EXPECT_EQ(N(3), N(g_otc.view_col));
    EXPECT_EQ(N(0), N(g_otc.view_cell));
    EXPECT_EQ(N(2), N(g_otc.margin));
    EXPECT_EQ(N(8), N(g_otc.view_rect.x1));
    EXPECT_EQ(N(7), N(g_otc.view_rect.y1));
    EXPECT_EQ(N(0xAF), N(g_otc.view_rect.x2));
    EXPECT_EQ(N(0x96), N(g_otc.view_rect.y2));
    EXPECT_TRUE(g_otc.drawbuf != NULL && g_drawbuf_current == g_otc.drawbuf);
    Raw bwood = sand("ART/BWOOD.MSH");
    ASSERT_TRUE(bwood.bytes != NULL);
    EXPECT_EQ(0, memcmp(g_otc.bwood, bwood.bytes, bwood.size));
    EXPECT_TRUE(g_otc.items_file != NULL && g_otc.map_file != NULL &&
                g_otc.enemy_map_file != NULL && g_otc.spellanm_file != NULL);
    EXPECT_TRUE(g_otc.board_file != NULL && g_otc.opcrew_file != NULL);
    Raw dng0 = sand("ART/DNG0.OML");
    ASSERT_TRUE(dng0.bytes != NULL && dng0.size > TABLE);
    const uint8_t *h = dng0.bytes + le32(dng0.bytes);
    EXPECT_EQ(N(h[0]), N(g_otc.map->h.tile_set));
    EXPECT_EQ(N(h[1]), N(g_otc.map->h.dress_set));
    EXPECT_EQ(N(h[2]), N(g_otc.map->h.tnm_set));
    EXPECT_EQ(N(h[5]), N(g_otc.map->h.width));
    EXPECT_EQ(N(h[6]), N(g_otc.map->h.height));
    EXPECT_EQ(N(h[4]), N(g_otc.map->h.dressing_count));
    char names[3][32];
    snprintf(names[0], sizeof names[0], "TILE%d.LIB", h[0]);
    snprintf(names[1], sizeof names[1], "DRESS%d.LIB", h[1]);
    snprintf(names[2], sizeof names[2], "TNM%d.LIB", h[2]);
    void *const libs[3] = {g_otc.tile_lib, g_otc.dress_lib, g_otc.tnm_lib};
    for (int i = 0; i < 3; i++) {
        Raw lib = sand(names[i]);
        ASSERT_TRUE(lib.bytes != NULL);
        EXPECT_EQ(0, memcmp(libs[i], lib.bytes, lib.size));
        raw_free(&lib);
    }
    EXPECT_EQ(N(100), N(g_otc.effect_max));
    EXPECT_EQ(N(0), N(g_otc.effect_count));
    EXPECT_TRUE(g_otc.effects != NULL);
    EXPECT_EQ(N(0x10), N(g_otc.anim10.delay));
    EXPECT_EQ(N(4), N(g_otc.anim10.frame_count));
    EXPECT_EQ(N(10), N(g_otc.anim11.delay));
    EXPECT_EQ(N(3), N(g_otc.anim11.frame_count));
    EXPECT_TRUE(g_otc.spellanm10 != NULL && g_otc.spellanm11 != NULL);
    EXPECT_EQ(N(40), N(g_otc.crew_count));
    EXPECT_EQ(N(10), N(g_otc.officer_count));
    EXPECT_EQ(N(110), N(g_otc.crew_levels));
    EXPECT_EQ(N(30), N(g_otc.enemy_count));
    EXPECT_EQ(N(60), N(g_otc.enemy_levels));
    EXPECT_EQ(N(9), N(g_otc.icon_id_count));
    static const uint8_t ids[9] = {0x12, 0x13, 9, 7, 0x0A, 0x0C, 8, 0x0B, 0x0D};
    for (int i = 0; i < 9; i++) {
        EXPECT_EQ(N(i), N(g_otc.icon_slots[ids[i]]));
    }
    EXPECT_EQ(N(1), N(g_otc.phase));
    EXPECT_TRUE(g_otc.panel == g_otc.main_buttons);
    EXPECT_EQ(N(29), N(g_otc.figure_count));
    EXPECT_TRUE(order_rolled(29, m_after(SEED, SANDBOX_DRAWS))); // [DR-1.0.1 #309]
    EXPECT_EQ(N(3), N(g_otc.song));
    EXPECT_EQ(N(1), N(g_otc.enemy_talks));
    EXPECT_EQ(N(0), N(g_otc.refusal));
    EXPECT_EQ(N(0), N(g_timer_suspended));
    EXPECT_EQ(N(1), N(g_hotkey_count));
    EXPECT_EQ(N(0x13), N(g_hotkeys[0]));
    EXPECT_EQ(N(0), N(g_input_count));
    bool ac_ok = true; // [DR-1.0.1 #313] the records modelled, not the reads
    long modelled = ac_model(g_otc.board_file, g_otc.crew_count, g_otc.crew_items, 0, &ac_ok) +
                    ac_model(g_otc.opcrew_file, g_otc.enemy_count, g_otc.enemy_items, 2, &ac_ok);
    EXPECT_TRUE(modelled > 0);
    EXPECT_TRUE(ac_ok);
    // [DR-1.0.1 #310] OPCREW.CRW as the open handle holds it, its armour classes written (checked
    // by ac_model), which the store's copy shows only at the close.
    ASSERT_TRUE(opcrew.size < 0x10000u && file_seek(g_otc.opcrew_file, 0, 0) == 0 &&
                file_read(g_otc.opcrew_file, opcrew.bytes, (uint32_t)opcrew.size) ==
                    (uint16_t)opcrew.size);
    EXPECT_EQ(N(m_after(SEED, SANDBOX_DRAWS + 29)), N(g_rand.seed)); // [DR-1.0.1 #309]
    uint8_t pal[768];
    memcpy(pal, g_palette, sizeof pal);
    for (int i = 0; i < 20 && g_otc.ticks < 2; i++) {
        timer_run_ticks();
    }
    ASSERT_EQ(N(2), N(g_otc.ticks));
    for (int run = 0xF0; run <= 0xF8; run += 8) {
        for (int k = 0; k < 8; k++) {
            int from = run + (k + 7) % 8;
            for (int c = 0; c < 3; c++) {
                EXPECT_EQ(N(pal[from * 3 + c]), N(g_palette[(run + k) * 3 + c]));
            }
        }
    }
    EXPECT_EQ(0, memcmp(pal, g_palette, 0xF0 * 3));
    EXPECT_EQ(N(3), N(g_otc.song));
    // [DR-1.0.1 #376] SE-1: the song plays, so the handler's ticks played none.
    EXPECT_STREQ("play 3", rec_text());
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    // [DR-1.0.1 #376] SE-3 (GD-1.0.1 §13): combat_init's hotkey handler at Ctrl+S stops the music
    // and turns the effects off; a tick plays none; Ctrl+S again turns the music on and leaves the
    // effects off; the next tick, none playing, plays song 3 again.
    ASSERT_EQ(N(1), N(g_prefs.sound));
    g_rec_n = 0;
    g_hotkeys_hit = 1;
    hotkeys_call_handler();
    EXPECT_STREQ("stop", rec_text());
    EXPECT_EQ(N(0), N(g_prefs.music));
    EXPECT_EQ(N(0), N(g_prefs.sound));
    EXPECT_EQ(N(0), N(mel_music_is_playing()));
    g_rec_n = 0;
    ci_tick();
    EXPECT_EQ(N(3), N(g_otc.ticks));
    EXPECT_STREQ("", rec_text());
    g_hotkeys_hit = 1;
    hotkeys_call_handler();
    EXPECT_STREQ("", rec_text());
    EXPECT_EQ(N(1), N(g_prefs.music));
    EXPECT_EQ(N(0), N(g_prefs.sound));
    ci_tick();
    EXPECT_EQ(N(4), N(g_otc.ticks));
    EXPECT_STREQ("play 3", rec_text());
    EXPECT_EQ(N(1), N(mel_music_is_playing()));
    g_hotkeys_hit = 0;
    // [DR-1.0.1 #303] The pass runs the ported combat_cleanup: no stub's name, OPCREW.CRW's 30
    // living kept as they were, no TTEMP.CRW left (CP_303 §4 CI-1).
    shutdown_run_all();
    Raw after = get("OPCREW.CRW");
    ASSERT_TRUE(after.bytes != NULL);
    EXPECT_EQ(N(opcrew.size), N(after.size));
    EXPECT_EQ(0, memcmp(opcrew.bytes, after.bytes, opcrew.size));
    EXPECT_EQ(N(30), N(le16(after.bytes)));
    Raw ttemp = get("TTEMP.CRW");
    EXPECT_TRUE(ttemp.bytes == NULL);
    raw_free(&after);
    raw_free(&opcrew);
    raw_free(&bwood);
    raw_free(&dng0);
    audio_reset(); // [DR-1.0.1 #376] Mel down after the case (CP_374 R-1)
}

// CI-2: (1, 1, 100), music off: enemy_talks 0, refusal 100, song 0. [DR-1.0.1 #376] SE-2: no
// call, none playing.
UTEST(setup, CI_2_refusal)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("ci2", true, 0));
    ci_lib();
    combat_init(1, 1, 100);
    EXPECT_EQ(N(0), N(g_otc.enemy_talks));
    EXPECT_EQ(N(100), N(g_otc.refusal));
    EXPECT_EQ(N(0), N(g_otc.song));
    EXPECT_STREQ("", rec_text());               // [DR-1.0.1 #376]
    EXPECT_EQ(N(0), N(mel_music_is_playing())); // [DR-1.0.1 #376]
}

// CI-3: g_otc all 5Ah but icon_id_count, the 3 maxima and drawbuf_pos/margin: the cluster's
// fields it does not write are 0; ai_door_side (the first after it), msg_lines and ai_path[23]
// still 5Ah.
UTEST(setup, CI_3_cluster)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("ci3", true, 1));
    ci_lib();
    memset(&g_otc, 0x5A, sizeof g_otc);
    g_otc.icon_id_count = 0;
    g_otc.oml_cells_max = 0;
    g_otc.oml_danims_max = 0;
    g_otc.oml_dressings_max = 0;
    memset(&g_otc.drawbuf_pos, 0, sizeof g_otc.drawbuf_pos);
    memset(&g_otc.drawbuf_margin, 0, sizeof g_otc.drawbuf_margin);
    combat_init(1, 1, 0);
    EXPECT_EQ(N(0), N(g_otc.loot));
    EXPECT_EQ(N(0), N(g_otc.negotiated));
    EXPECT_EQ(N(0), N(g_otc.talk_result));
    EXPECT_EQ(N(0), N(g_otc.target_x));
    EXPECT_EQ(N(0), N(g_otc.over));
    EXPECT_EQ(N(0), N(g_otc.round));
    EXPECT_EQ(N(0), N(g_otc.ticks));
    EXPECT_EQ(N(0), N(g_otc.weapon_name[30]));
    EXPECT_EQ(N(0), N(g_otc.icon_slots[47]));
    EXPECT_EQ(N(0x5A5A), N((uint16_t)g_otc.ai_door_side));
    EXPECT_EQ(N(0x5A5A), N((uint16_t)g_otc.msg_lines));
    EXPECT_EQ(N(0x5A), N(g_otc.ai_path[23]));
}

// [DR-1.0.1 #305] The view's follow from view_cell, margin m (otc-fight.md "Coordinates and the
// view"; CP_305 C-2): kept while (x, y) lies more than m inside it and the view plus m within 2 to
// w - 11 and h - 11, row and col then untouched; else the top-left cell (x - 3, y - 3) clamped to
// those limits, row and col 3 less what the clamp moved.
static void follow_model(int w, int h, int m, int x, int y, int *cell, int *row, int *col)
{
    int vx = *cell % w;
    int vy = *cell / w;
    bool keep = vx + m < x && x < vx + 7 - m && vy + m < y && y < vy + 6 - m && vy + m >= 2 &&
                vy + m <= h - 11 && vx + m >= 2 && vx + m <= w - 11;
    if (keep) {
        return;
    }
    int cx = x - 3;
    int cy = y - 3;
    *row = 3 - (cy < 2 ? 2 - cy : 0) + (cy > h - 11 ? cy - (h - 11) : 0);
    *col = 3 - (cx < 2 ? 2 - cx : 0) + (cx > w - 11 ? cx - (w - 11) : 0);
    cy = cy < 2 ? 2 : (cy > h - 11 ? h - 11 : cy);
    cx = cx < 2 ? 2 : (cx > w - 11 ? w - 11 : cx);
    *cell = cy * w + cx;
}

// CI-4: OPCREW.CRW of 3 records, id 60 each, all hp 0: the walk (phase 32h, no enemy, its file
// NULL, its items kept, the walk's panel), the walker at S1C0 record 1 with crew[0]'s icon; 9
// draws; one living: phase 1 and the initiative. [DR-1.0.1 #305] The walk's log is
// crew_file_ac_update alone, and the view follows the walker from view 0, margin 2 (CP_305 §4).
// [DR-1.0.1 #309] The initiative is the ported roll: each figure once in the order (CP_309 §4).
// [DR-1.0.1 #310] The walk's log is empty, crew_file_ac_update's reads our side's model's (CP_310
// §4).
UTEST(setup, CI_4_all_dead)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("ci4", false, 1));
    CHARACTER c[3] = {chr(0, 1, 0x0D), chr(0, 1, 0x0D), chr(0, 1, 0x0D)};
    for (int i = 0; i < 3; i++) {
        c[i].item_ids[0] = 60;
    }
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 3, 3));
    ci_lib();
    combat_init(1, 1, 0);
    EXPECT_EQ(N(0x32), N(g_otc.phase));
    EXPECT_EQ(N(0), N(g_otc.enemy_count));
    EXPECT_TRUE(g_otc.opcrew_file == NULL);
    EXPECT_TRUE(g_otc.enemy_items != NULL);
    EXPECT_TRUE(g_otc.panel == g_otc.walk_buttons);
    Raw ipc = sand("ART/S1C0.IPC");
    ASSERT_TRUE(ipc.bytes != NULL);
    EXPECT_EQ(N(ipc_x(&ipc, 1)), N(g_otc.walker.x));
    EXPECT_EQ(N(ipc_y(&ipc, 1)), N(g_otc.walker.y));
    EXPECT_EQ(N(0), N(g_otc.walker.facing));
    EXPECT_EQ(N(1), N(g_otc.walker.width));
    EXPECT_EQ(N(1), N(g_otc.walker.height));
    EXPECT_EQ(N(g_otc.icon_slots[g_party.crew[0].icon]), N(g_otc.walker.icon));
    EXPECT_TRUE(g_otc.active_pos == &g_otc.walker);
    EXPECT_TRUE(g_otc.active == &g_party.crew[0]);
    bool ac_ok = true; // [DR-1.0.1 #313] the records modelled, not the reads
    long modelled = ac_model(g_otc.board_file, g_otc.crew_count, g_otc.crew_items, 0, &ac_ok);
    EXPECT_TRUE(modelled > 0);
    EXPECT_TRUE(ac_ok);
    Raw dng0 = sand("ART/DNG0.OML");
    ASSERT_TRUE(dng0.bytes != NULL && dng0.size > TABLE);
    const uint8_t *h = dng0.bytes + le32(dng0.bytes);
    EXPECT_EQ(N(h[5]), N(g_otc.map->h.width));
    EXPECT_EQ(N(h[6]), N(g_otc.map->h.height));
    int cell = 0;
    int row = 3;
    int col = 3;
    follow_model(h[5], h[6], 2, ipc_x(&ipc, 1), ipc_y(&ipc, 1), &cell, &row, &col);
    EXPECT_EQ(N(cell), N(g_otc.view_cell));
    EXPECT_EQ(N(row), N(g_otc.view_row));
    EXPECT_EQ(N(col), N(g_otc.view_col));
    raw_free(&dng0);
    EXPECT_EQ(N(m_after(SEED, 9)), N(g_rand.seed));
    raw_free(&ipc);

    ASSERT_TRUE(sandbox_setup("ci4b", false, 1));
    c[2].hp = 1;
    ASSERT_TRUE(crw_put("OPCREW.CRW", c, 3, 3));
    ci_lib();
    combat_init(1, 1, 0);
    EXPECT_EQ(N(1), N(g_otc.phase));
    ASSERT_TRUE(g_otc.figure_count > 1);
    int once[64] = {0};
    ASSERT_TRUE(g_otc.figure_count <= (int16_t)COUNT(once));
    for (int j = 0; j < g_otc.figure_count; j++) {
        uint8_t f = g_otc.init_order[j].figure;
        ASSERT_TRUE(f < g_otc.figure_count);
        EXPECT_EQ(N(1), N(++once[f]));
    }
    EXPECT_EQ(N(0), N(g_otc.order_pos));
}

// CI-5: combat_init(1, 99, 100): the enemy's map DNG98; the enemy at S99C1's records; the first
// 10 of its 13 figures at the model's cells of slot 129, level -1; the stream 65 + the scatter's.
// [DR-1.0.1 #309] Then the roll's 29 (CP_309 §4 CI-5).
UTEST(setup, CI_5_citadel)
{
    SANDBOX_CASE();
    ASSERT_TRUE(sandbox_setup("ci5", true, 1));
    ci_lib();
    combat_init(1, 99, 100);
    Raw dng = sand("ART/DNG98.OML");
    Raw theirs = sand("ART/S99C1.IPC");
    ASSERT_TRUE(dng.bytes != NULL && dng.size > TABLE && theirs.bytes != NULL &&
                theirs.size >= 14 * IPC_POS_SIZE);
    const uint8_t *h = dng.bytes + le32(dng.bytes);
    EXPECT_EQ(N(h[5]), N(g_otc.map->h.width));
    EXPECT_EQ(N(h[6]), N(g_otc.map->h.height));
    EXPECT_EQ(N(29), N(g_otc.figure_count));
    Lvl l = lvl_of(&dng, 129);
    uint32_t m = m_after(SEED, SANDBOX_DRAWS);
    for (int i = 16; i < 29; i++) {
        int16_t x = ipc_x(&theirs, i - 15);
        int16_t y = ipc_y(&theirs, i - 15);
        int16_t level = 0;
        if (i < 26) {
            int16_t cx = 0;
            int16_t cy = 0;
            int draws = 0;
            if (m_open_cell(&l, &m, &cx, &cy, &draws) != 0) {
                x = cx;
                y = cy;
                level = -1;
            }
        }
        EXPECT_EQ(N(1), N(g_otc.figures[i].side));
        EXPECT_EQ(N(x), N(g_otc.figures[i].pos.x));
        EXPECT_EQ(N(y), N(g_otc.figures[i].pos.y));
        EXPECT_EQ(N(level), N(g_otc.figures[i].pos.level));
    }
    EXPECT_EQ(N(m_after(m, 29)), N(g_rand.seed)); // [DR-1.0.1 #309]
    raw_free(&dng);
    raw_free(&theirs);
}

// [DR-1.0.1 #303] What OM-1's hook saw at "combat_loop", as the cursor is freed after: its checks
// against MOU2.MSH's bytes, and g_mouse_hide_count. [DR-1.0.1 #309] At the first
// "combat_weapon_get" in combat_loop's first turn, which also sets over, so the loop returns
// before its first poll; the first active's ai and the figure count (CP_309 §4 OM-1).
// [DR-1.0.1 #313] At the first "ai_turn" instead (CP_313 §4, R-1). [DR-1.0.1 #320] At the pause
// box's first call after combat_loop's start (om1_pause; CP_320 D-14); the first active's ai is
// dropped, DT-15 covering the first turn's start.
static Raw om_mou2;
static bool om_seen;
static bool om_cursor_ok;
static int16_t om_hide_count;
static int16_t om_figures;

// [DR-1.0.1 #310] combat_init's armour classes by ac_model at the first turn, the files still
// open. [DR-1.0.1 #313] The records modelled, not the reads.
static long om_modelled;
static bool om_ac_ok;

static void om1_at_loop(void)
{
    om_seen = true;
    om_ac_ok = true;
    om_modelled = ac_model(g_otc.board_file, g_otc.crew_count, g_otc.crew_items, 0, &om_ac_ok) +
                  ac_model(g_otc.opcrew_file, g_otc.enemy_count, g_otc.enemy_items, 2, &om_ac_ok);
    g_otc.over = 1;
    om_figures = g_otc.figure_count;
    DrawTestCursor cur;
    draw_test_cursor(&cur);
    om_cursor_ok = g_otc.mouse_cursor_image != NULL &&
                   memcmp(g_otc.mouse_cursor_image, om_mou2.bytes, om_mou2.size) == 0 &&
                   cur.width == (int16_t)le16(om_mou2.bytes + 4) &&
                   cur.height == (int16_t)le16(om_mou2.bytes + 6) &&
                   cur.bits == g_otc.mouse_cursor_image + 9;
    om_hide_count = g_mouse_hide_count;
}

// [DR-1.0.1 #320] OM-1's trigger (CP_320 D-14, R-1): F10's record (type 6, code -44h, as kbd_poll
// makes it) in the ring's last slot. game_poll's F10 test reads every record of the ring, read or
// not (input_find_event), and input_flush keeps the records (only the indices go to 0), so the
// record survives combat_init's flush; the loop's records start at slot 0. A key pushed through
// host would reach only the BIOS buffer, which that flush clears before a kbd_poll moves it.
static void om1_f10(void)
{
    INPUT_EVENT *ev = &g_input_queue[49];
    memset(ev, 0, sizeof *ev);
    ev->type = 6;
    ev->code = -0x44;
}

// [DR-1.0.1 #320] The pause box in gui_pause_box's place (CP_320 D-14): at its first call after
// combat_loop's start (the cursor set and loop_start's first turn begun, g_otc.active set),
// om1_at_loop, whose over ends the loop after this poll, before the roll; before that, F10 again.
static void om1_pause(char *text, int16_t color, int16_t dx, int16_t dy)
{
    (void)text;
    (void)color;
    (void)dx;
    (void)dy;
    if (om_seen) {
        return;
    }
    if (g_otc.mouse_cursor_image != NULL && g_otc.active != NULL) {
        om1_at_loop();
        return;
    }
    om1_f10();
}

static void om1_go(void) { otc_main(1, 1, 0); }

// [DR-1.0.1 #313] OM-1's sandbox (CP_313 R-1): DEFAULT.PTY's officers at hp 0 (board_crew_build
// gives a dead officer ai 1, and the turns skip a figure with able 0) and OPCREW.CRW's records at
// ai 1, so that every able first-turn combatant is the computer's and the first stub is ai_turn.
static bool om1_sandbox(void)
{
    Raw pty = get("DEFAULT.PTY");
    Raw opc = get("OPCREW.CRW");
    bool ok = pty.bytes != NULL && pty.size >= PARTY_SIZE && opc.bytes != NULL && opc.size >= 2;
    if (ok) {
        PARTY p;
        world_party_read(pty.bytes, &p);
        for (size_t k = 0; k < COUNT(p.crew); k++) {
            p.crew[k].hp = 0;
        }
        world_party_write(&p, pty.bytes);
        for (size_t at = 2; at + CHARACTER_SIZE <= opc.size; at += CHARACTER_SIZE) {
            CHARACTER c;
            world_character_read(opc.bytes + at, &c);
            c.ai = 1;
            world_character_write(&c, opc.bytes + at);
        }
        ok = put("DEFAULT.PTY", pty.bytes, pty.size) && put("OPCREW.CRW", opc.bytes, opc.size);
    }
    raw_free(&pty);
    raw_free(&opc);
    return ok;
}

// fn in a landing (test_parley.c's run_landed, less the code): true when it ended there.
static bool run_landed(void (*fn)(void))
{
    jmp_buf landing;
    proc_begin_dispatch(&landing);
    if (setjmp(landing) != 0) {
        proc_begin_dispatch(NULL);
        return true;
    }
    fn();
    proc_begin_dispatch(NULL);
    return false;
}

// OM-1: otc_main(1, 1, 0) to its exec (CP_303 §4 OM-1): SF3 with mode 2; the log; the cursor
// MOU2.MSH's bytes and set from them at combat_loop; one hide since (combat_cleanup's, with a
// mouse); g_unpack_buf_size 0; the mouse at (150, 100); the seed brand_time's, 65 draws on, the
// clean-up drawing none; the fonts loaded. [DR-1.0.1 #309] The log ends in combat_loop's first
// turn: "combat_weapon_get", then the two "combat_effect_at" of a player's combatant; the seed is
// 65 + the roll's figure_count draws on (CP_309 §4 OM-1). It runs in real time in its own process,
// deck.setup_OM_1, as virtual time has no mouse; the plan's fixed clock gives way to the seed's
// search over the call's times (as space.screen's SM-1). [DR-1.0.1 #310] combat_init's
// "crew_file_ac_update" names give way to its reads of combat_item_read, ac_model's, all before the
// first turn (CP_310 §4 OM-1). [DR-1.0.1 #313] om1_sandbox's officers dead and enemies the
// computer's: the log is the first turn's "ai_turn" alone, the first active the computer's; the
// armour classes ac_model's (CP_313 §4, R-1). [DR-1.0.1 #320] The action at the pause box
// (om1_pause): the loop returns after its first poll, so the log is empty and the first active's
// ai is dropped; the seed is still 65 + the roll's figure_count draws on, the roll being
// combat_init's, and the loop's first turn draws none before that poll (CP_320 D-14).
UTEST(setup, OM_1_main)
{
    SANDBOX_CASE();
    if (!real_time()) {
        UTEST_SKIP("OM-1 runs in its own process: deck.setup_OM_1 (DECK_SETUP_REAL_TIME)");
    }
    ASSERT_TRUE(sandbox_setup("om1", true, 1));
    ASSERT_TRUE(om1_sandbox()); // [DR-1.0.1 #313]
    om_mou2 = sand("ART/MOU2.MSH");
    ASSERT_TRUE(om_mou2.bytes != NULL && om_mou2.size > 9);
    om_seen = false;
    om_cursor_ok = false;
    tick_set_pause_box(om1_pause); // [DR-1.0.1 #320]
    om1_f10();
    g_unpack_buf_size = 0x1234;
    int32_t t0 = brand_time(NULL);
    bool landed = run_landed(om1_go);
    int32_t t1 = brand_time(NULL);
    ASSERT_TRUE(landed);
    const ModuleRequest *next = proc_next();
    EXPECT_EQ(N(MODULE_SF3), N(next->module));
    EXPECT_EQ(N(2), N(next->sf3_start_mode));
    EXPECT_EQ(N(0), N(next->otc_our_type));
    EXPECT_EQ(N(0), N(next->otc_enemy_type));
    EXPECT_EQ(N(0), N(next->otc_refusal));
    EXPECT_EQ(N(0), N(next->exit_code));
    EXPECT_TRUE(om_seen);
    EXPECT_TRUE(om_modelled > 0); // [DR-1.0.1 #310]
    EXPECT_TRUE(om_ac_ok);
    EXPECT_EQ(N(29), N(om_figures));
    EXPECT_TRUE(om_cursor_ok);
    EXPECT_EQ(N(om_hide_count + 1), N(g_mouse_hide_count));
    EXPECT_EQ(N(0), N(g_unpack_buf_size));
    EXPECT_EQ(N(150), N(g_mouse_x));
    EXPECT_EQ(N(100), N(g_mouse_y));
    bool seeded = false;
    for (int32_t t = t0; t <= t1 && !seeded; t++) {
        seeded = g_rand.seed == m_after((uint16_t)t, SANDBOX_DRAWS + om_figures);
    }
    EXPECT_TRUE(seeded);
    EXPECT_TRUE(g_font_tiny != NULL && g_font_normal != NULL && g_font_large != NULL);
    raw_free(&om_mou2);
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_deck_setup: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
