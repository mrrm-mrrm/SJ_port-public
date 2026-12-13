// [DR-1.0.1 #162] game/space: the view's projection (TA-1.0.1.6 §4.1, §4.2, §4.6, AD-1, AD-5, AD-6,
// AD-8; GD-1.0.1 PD-19, PD-67, RL-1, RL-4; IP-1.0.1.6 §1; coding plan CP_162 D-1 to D-5):
// view_project_object, view_project_nearby, view_project_sun, view_project_planet, view_sort_insert
// and combat_arcs_update, rule functions of TA-1.0.1.6 §4.6, and view_draw_star, with
// g_view_kind4_images, g_planet_view_sizes and str_planet0, the tables only they read (TA-1.0.1.6
// §4.2). SJ_decomp src/sf3/CODE_04E5.c, CODE_0FC6.c and SF3's disassembly (linear 14E7C-156EE,
// 161A4-163BC, 16A69-16CC4, 2386F-23BDC); docs/game/sf3-travel.md "The view", "Quirks";
// docs/game/sf3-combat.md "Drawing the fight"; docs/formats/SMALL.md (offset.dat, yoffset.dat);
// docs/platform/util.md (dist_approx); docs/analysis/rtl.md (LXMUL@, LXLSH@, LXRSH@, LDIV@, labs).
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// The tables and the string, each under its original name with its DGROUP offset (TA-1.0.1.6
// §4.2; CP_162 D-1): these functions are their only readers. g_view_kind4_images maps an effect's
// frame to its image (0155), g_planet_view_sizes a planet's unknown_24 to its view size (0DBC);
// str_planet0 is the planet image's name, its digit at [6].
static const uint8_t g_view_kind4_images[9] = {4, 3, 2, 1, 0, 1, 2, 3, 4}; /* 0155 */
_Static_assert(sizeof g_view_kind4_images / sizeof g_view_kind4_images[0] == 9, "0155");
static const int16_t g_planet_view_sizes[9] = {0,     0x14A, 0x14A, 0x14A, 0x14A,
                                               0x14A, 0x14A, 0x14A, 0x14A}; /* 0DBC */
_Static_assert(sizeof g_planet_view_sizes / sizeof g_planet_view_sizes[0] == 9, "0DBC");
SPACE_STRING(str_planet0, 8, "planet0"); /* 0FFA */

// The object kinds (sf3-travel.md "The view"): 0 a ship, 1 a debris, 2 the sun, 3 a planet, 4 an
// effect, 5 a ship's other images; each kind's last image index its guard checks (CP_162 C-9):
// the debris' 5 images take frame >> 1, the planets' 8 their frame, the effects' table its 9.
enum {
    KIND_SHIP = 0,
    KIND_DEBRIS = 1,
    KIND_SUN = 2,
    KIND_PLANET = 3,
    KIND_EFFECT = 4,
    KIND_SHIP_ALT = 5,
    DEBRIS_FRAME_LAST = 9,
    PLANET_LAST = 7,
    KIND4_FRAME_LAST = 8,
    PLANET_SIZE_LAST = 8
};

// The projection (CP_162 C-1, C-2): the threshold for kinds 2 and 3 and for a pushed object (400),
// the others' (165); the push-out's first multiplier and its step; the size's numerator (384000h);
// the screen scale (100) and the visible half-width (80 columns); the sprite's offsets from the
// view's corner (8, 7); kind 2's widths that choose its 5 images and the smallest's 7 x 7; the
// bearing's 16 directions folded on 9 images (+ 20h, SAR 6; 8 the mirror line); the sizes'
// smallest 1 and the size below which an object is not scaled (2).
enum {
    NEAR_THRESHOLD = 400,
    FAR_THRESHOLD = 165,
    PUSH_FIRST = 21,
    PUSH_STEP = 10,
    SIZE_NUMERATOR = 0x384000,
    SCREEN_SCALE = 100,
    SCREEN_HALF = 80,
    SPRITE_X0 = 8,
    SPRITE_Y0 = 7,
    SUN_W_4 = 8,
    SUN_W_3 = 10,
    SUN_W_2 = 13,
    SUN_W_1 = 14,
    SUN_SMALLEST = 7,
    BEARING_ROUND = 0x20,
    BEARING_SHIFT = 6,
    BEARING_MIRROR = 8,
    SIZE_MIN = 1,
    SIZE_SCALED = 2,
    MODE_PLAIN = 1,
    MODE_MIRRORED = 3
};

// The sun's and the planets' local objects (CP_162 C-5, C-6): the sun's size 2000; the planet
// image's load error (76Fh) and the name's digit; the order list's 54 words (the frame's
// ORDER_MAX); the stars' column offset (58h) and the view's columns (8-A7h); the arcs' bands (80h,
// 180h, 280h, 380h); the angles (1024 to the circle) and the fixed point (4096 is 1.0); the
// MSH header's width and height (MSH.md "Layout").
enum {
    SUN_SIZE = 2000,
    ERROR_PLANET_LOAD = 0x76F,
    PLANET_DIGIT = 6,
    ORDER = 54,
    STAR_X0 = 0x58,
    VIEW_COL_FIRST = 8,
    VIEW_COL_LAST = 0xA7,
    BAND_1 = 0x80,
    BAND_2 = 0x180,
    BAND_3 = 0x280,
    BAND_4 = 0x380,
    ANGLE_MASK = 0x3FF,
    ANGLE_HALF = 0x200,
    ANGLE_FULL = 0x400,
    FIX_SHIFT = 12,
    MSH_WIDTH = 4,
    MSH_HEIGHT = 6,
    NEAR_CELLS = 2
};

// The 16- and 32-bit wraps the original's registers make, without an implementation-defined
// conversion (CODE_GUIDELINE; as sf3_move.c's).
static int16_t view_s16(uint16_t v)
{
    return v < 0x8000u ? (int16_t)v : (int16_t)((int32_t)v - 0x10000);
}

static int32_t view_s32(uint32_t v) { return v < 0x80000000u ? (int32_t)v : -(int32_t)~v - 1; }

static int32_t view_add(int32_t a, int32_t b) { return view_s32((uint32_t)a + (uint32_t)b); }

static int32_t view_sub(int32_t a, int32_t b) { return view_s32((uint32_t)a - (uint32_t)b); }

// LXMUL@: the low 32 bits of the product.
static int32_t view_mul(int32_t a, int32_t b) { return view_s32((uint32_t)a * (uint32_t)b); }

// LXLSH@ by 12: the low 32 bits of the shift, through uint32_t.
static int32_t view_shl12(int32_t v) { return view_s32((uint32_t)v << FIX_SHIFT); }

// LXRSH@ by 12: arithmetic, rounding down, on the unsigned bits (no implementation-defined shift).
static int32_t view_sar12(int32_t v)
{
    uint32_t u = (uint32_t)v;
    uint32_t r = (u >> FIX_SHIFT) | ((u & 0x80000000u) != 0u ? 0xFFF00000u : 0u);
    return view_s32(r);
}

// LDIV@, signed and truncating as C's, for a divisor the caller knows nonzero; 80000000h / -1, the
// original's divide error, wraps (GD:RL-4; as sf3_move.c's move_div).
static int32_t view_ldiv(int32_t a, int32_t b)
{
    if (b == -1) {
        return view_s32(0u - (uint32_t)a);
    }
    return a / b;
}

// Within the neighbour cells: Borland's labs of the 32-bit difference below 2, where
// labs(-2^31) stays negative and passes (GD:RL-1; as sf3_move.c's move_near).
static bool view_near(int32_t a, int32_t b)
{
    int32_t diff = view_sub(a, b);
    return diff == INT32_MIN || (diff > -NEAR_CELLS && diff < NEAR_CELLS);
}

// An MSH header word, little-endian.
static uint16_t view_u16(const uint8_t *img, int off)
{
    return (uint16_t)(img[off] | (img[off + 1] << 8));
}

// GD:RL-4 (AD-8; CP_162 C-9): a read the original made through NULL, past a table or with a zero
// divisor is FATAL_PORT with the function's name.
static _Noreturn void view_fault(const char *name) { proc_fatal(FATAL_PORT, 0, name); }

// The original's isqrt_long of the 32-bit wrapped sum of LXMUL's squares, as a signed long (at
// most 65535).
static int32_t view_dist(int32_t dx, int32_t dy)
{
    return view_s32(isqrt_long((uint32_t)dx * (uint32_t)dx + (uint32_t)dy * (uint32_t)dy));
}

// CP_162 C-2, C-8: the bearing of (dx, dy) at distance d (nonzero): q the low word of
// LDIV(LXLSH(dx, 12), d), sign-extended; a = -fix_asin(-q) for a negative q, else fix_asin(q);
// with quadrants (combat_arcs_update): dy below 0, 200h - a; else dx below 0, a + 400h; 16-bit.
static int16_t view_asin(int32_t dx, int32_t d)
{
    int16_t q = view_s16((uint16_t)(uint32_t)view_ldiv(view_shl12(dx), d));
    if (q < 0) {
        return view_s16((uint16_t)(0u - (uint16_t)fix_asin((uint16_t)(0u - (uint16_t)q))));
    }
    return fix_asin((uint16_t)q);
}

static int16_t view_bearing(int32_t dx, int32_t dy, int32_t d)
{
    int16_t a = view_asin(dx, d);
    if (dy < 0) {
        return view_s16((uint16_t)(ANGLE_HALF - (uint16_t)a));
    }
    if (dx < 0) {
        return view_s16((uint16_t)((uint16_t)a + ANGLE_FULL));
    }
    return a;
}

// CP_162 C-3: a kind-0 sprite's divisions by the image's width, height and the scale between them;
// GD:RL-4 (AD-8 (b)): a divisor of 0 (an image of width or height 0) is FATAL_PORT.
static int32_t view_offset_div(int32_t a, int32_t b)
{
    if (b == 0) {
        view_fault("view_project_object");
    }
    return view_ldiv(a, b);
}

// CP_162 C-3: a kind-0 sprite moved by its ship type's offsets for bearing b (0-15), scaled to the
// sprite: x by the width's scale (the image wider: LDIV(width << 12, w), else LDIV(w << 12,
// width)); y and view_last_yoffset by the height's (the image taller: LDIV(height << 12, w), the
// width as the divisor: SMALL.md's quirk, GD:RL-1; else LDIV(h << 12, height)); 16-bit adds.
static void view_ship_offsets(World *w, VIEW_SPRITE *sprite, uint16_t sw, uint16_t sh, int16_t b)
{
    uint16_t width = view_u16(sprite->image, MSH_WIDTH);
    uint16_t height = view_u16(sprite->image, MSH_HEIGHT);
    int32_t t = sw < width ? view_offset_div(view_shl12(width), view_s16(sw))
                           : view_offset_div(view_shl12(view_s16(sw)), width);
    int32_t dx = view_offset_div(view_shl12(g_ship_offsets[b].dx), t);
    sprite->x = view_s16((uint16_t)((uint16_t)sprite->x + (uint16_t)(uint32_t)dx));
    t = sh < height ? view_offset_div(view_shl12(height), view_s16(sw))
                    : view_offset_div(view_shl12(view_s16(sh)), height);
    int32_t dy = view_offset_div(view_shl12(g_ship_offsets[b].dy), t);
    sprite->y = view_s16((uint16_t)((uint16_t)sprite->y + (uint16_t)(uint32_t)dy));
    w->dgroup.view_last_yoffset =
        view_s16((uint16_t)(uint32_t)view_offset_div(view_shl12(g_ship_yoffsets[b]), t));
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-1 to C-3, C-9, D-2): obj in the view of viewer.
// Kinds 2 and 3 take obj's x, y as the offset (threshold 400), the others their common frame
// (threshold 165); sprite->dist = isqrt_long(dx^2 + dy^2) first, whatever follows. Rotated by
// r = (400h - (w's ship heading + view)) & 3FFh, never the viewer's: X = LXRSH(dx cos + dy sin,
// 12), Z = LXRSH(dy cos - dx sin, 12); Z at most 0 returns 0. Nearer than 400 (not 0, not kind 1)
// X and Z are pushed out by m = 21, 31, ... until 400 or more (threshold 400). Visible above the
// threshold: the image (kinds 0, 5 by the bearing from obj's heading, 16 directions on 9 images,
// mode 3 for b 0 and 8-15; kind 1 frame >> 1, odd mode 3; kind 3 the frame; kind 4
// g_view_kind4_images[frame], unknown_24 mode 3; others 0), the scale 384000h / dist (times size
// by fix_mul from size 2; times m), the image's width and height scaled, sx = 100 X / Z within
// 80 columns either side; kind 2's image by its width; the sprite filled and 1 returned. GD:RL-4
// (AD-8; C-9): a frame past its kind's table, an image NULL where its size is read and a kind-0
// image of width or height 0 are FATAL_PORT.
// Original: SF3 view_project_object (CODE_04E5:000C)
int16_t view_project_object(World *w, SPACE_OBJECT *viewer, SPACE_OBJECT *obj, VIEW_SPRITE *sprite,
                            uint8_t **images)
{
    SJ_TRACE_FN();
    int32_t ax = 0;
    int32_t ay = 0;
    int32_t bx = 0;
    int32_t by = 0;
    int32_t threshold = FAR_THRESHOLD;
    if (obj->kind == KIND_SUN || obj->kind == KIND_PLANET) {
        bx = obj->pos.x;
        by = obj->pos.y;
        threshold = NEAR_THRESHOLD;
    } else {
        space_pos_common_frame(&viewer->pos, &obj->pos, &ax, &ay, &bx, &by);
    }
    int32_t dx = view_sub(bx, ax);
    int32_t dy = view_sub(by, ay);
    int32_t dist = view_dist(dx, dy);
    sprite->dist = dist;
    const SPACE_OBJECT *ship = &w->dgroup.ship_obj;
    uint16_t r =
        (uint16_t)(ANGLE_FULL - (uint16_t)((uint16_t)ship->heading + (uint16_t)ship->view)) &
        ANGLE_MASK;
    int32_t c = fix_cos((int16_t)r);
    int32_t s = fix_sin((int16_t)r);
    int32_t x = view_sar12(view_add(view_mul(dx, c), view_mul(dy, s)));
    int32_t z = view_sar12(view_sub(view_mul(dy, c), view_mul(dx, s)));
    if (z <= 0) {
        return 0;
    }
    int16_t m = 0;
    if (dist < NEAR_THRESHOLD && dist != 0 && obj->kind != KIND_DEBRIS) {
        // The original's first store of x 11 is overwritten before any read (dead).
        int32_t x0 = x;
        int32_t z0 = z;
        threshold = NEAR_THRESHOLD;
        m = PUSH_FIRST - PUSH_STEP;
        while (dist < NEAR_THRESHOLD) {
            m = (int16_t)(m + PUSH_STEP);
            z = view_mul(z0, m);
            x = view_mul(x0, m);
            dist = view_dist(z, x);
        }
    }
    if (!(threshold < dist)) {
        return 0;
    }
    int16_t mode = MODE_PLAIN;
    uint16_t index = 0;
    int16_t b = 0;
    switch (obj->kind) {
    case KIND_SHIP:
    case KIND_SHIP_ALT: {
        int16_t a = view_asin(x, dist);
        uint16_t t = (uint16_t)(((uint16_t)obj->heading + r) & ANGLE_MASK);
        t = (uint16_t)((t + (uint16_t)(ANGLE_FULL - (uint16_t)a)) & ANGLE_MASK);
        t = (uint16_t)((t + BEARING_ROUND) & ANGLE_MASK);
        b = (int16_t)(t >> BEARING_SHIFT);
        if (b == 0 || b >= BEARING_MIRROR) {
            mode = MODE_MIRRORED;
        }
        index = (uint16_t)(b < BEARING_MIRROR ? BEARING_MIRROR - b : b - BEARING_MIRROR);
        break;
    }
    case KIND_DEBRIS:
        if ((uint16_t)obj->frame > DEBRIS_FRAME_LAST) {
            view_fault("view_project_object");
        }
        index = (uint16_t)obj->frame >> 1;
        if (((uint16_t)obj->frame & 1u) != 0) {
            mode = MODE_MIRRORED;
        }
        break;
    case KIND_PLANET:
        if ((uint16_t)obj->frame > PLANET_LAST) {
            view_fault("view_project_object");
        }
        index = (uint16_t)obj->frame;
        break;
    case KIND_EFFECT:
        if ((uint16_t)obj->frame > KIND4_FRAME_LAST) {
            view_fault("view_project_object");
        }
        index = g_view_kind4_images[(uint16_t)obj->frame];
        if (obj->unknown_24 != 0) {
            mode = MODE_MIRRORED;
        }
        break;
    default:
        break;
    }
    // The original's dist 0 -> 1 is dead: dist is above the threshold here.
    int16_t scale = view_s16((uint16_t)(uint32_t)(SIZE_NUMERATOR / dist));
    if (scale < SIZE_MIN) {
        scale = SIZE_MIN; // dead: dist at most 65535 gives 56 or more
    }
    if (obj->size < SIZE_SCALED) {
        scale = SIZE_MIN;
    } else {
        scale = fix_mul(scale, obj->size);
        if (scale < SIZE_MIN) {
            scale = SIZE_MIN;
        }
    }
    if (m != 0) {
        scale = view_s16((uint16_t)((uint16_t)m * (uint16_t)scale));
    }
    const uint8_t *img = images[index];
    if (img == NULL) {
        view_fault("view_project_object");
    }
    uint16_t sh = (uint16_t)fix_mul(view_s16(view_u16(img, MSH_HEIGHT)), scale);
    uint16_t sw = (uint16_t)fix_mul(view_s16(view_u16(img, MSH_WIDTH)), scale);
    int16_t sx = view_s16((uint16_t)(uint32_t)view_ldiv(view_mul(x, SCREEN_SCALE), z));
    if (!(view_s16((uint16_t)((uint16_t)sx + sw)) > -SCREEN_HALF &&
          view_s16((uint16_t)((uint16_t)sx - sw)) < SCREEN_HALF)) {
        return 0;
    }
    if (obj->kind == KIND_SUN) {
        int16_t ws = view_s16(sw);
        if (ws < SUN_W_4) {
            index = 4;
            sw = SUN_SMALLEST;
            sh = SUN_SMALLEST;
        } else if (ws < SUN_W_3) {
            index = 3;
        } else if (ws < SUN_W_2) {
            index = 2;
        } else if (ws < SUN_W_1) {
            index = 1;
        } else {
            index = 0;
        }
    } else {
        if (view_s16(sw) < SIZE_MIN) {
            sw = SIZE_MIN;
        }
        if (view_s16(sh) < SIZE_MIN) {
            sh = SIZE_MIN;
        }
    }
    sprite->mode = mode;
    sprite->image = images[index];
    sprite->x = view_s16((uint16_t)((uint16_t)sx + SPRITE_X0));
    sprite->w = view_s16(sw);
    sprite->h = view_s16(sh);
    sprite->y = view_s16((uint16_t)((uint16_t)obj->alt + SPRITE_Y0));
    if (obj->kind == KIND_EFFECT) {
        sprite->y =
            view_s16((uint16_t)((uint16_t)sprite->y + (uint16_t)w->dgroup.view_last_yoffset));
    }
    if (obj->kind == KIND_SHIP) {
        view_ship_offsets(w, sprite, sw, sh, b);
    }
    return 1;
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-4, D-3): view_project_object when obj is in viewer's
// system square (both sys 32-bit equal) and within one cell on each axis (Borland's labs below 2,
// 80000000h passing); else 0, the sprite untouched.
// Original: SF3 view_project_nearby (CODE_0FC6:386F)
int16_t view_project_nearby(World *w, SPACE_OBJECT *viewer, SPACE_OBJECT *obj, VIEW_SPRITE *sprite,
                            uint8_t **images)
{
    SJ_TRACE_FN();
    const SPACE_POS *a = &viewer->pos;
    const SPACE_POS *o = &obj->pos;
    if (a->sys_x != o->sys_x || a->sys_y != o->sys_y || !view_near(a->cell_x, o->cell_x) ||
        !view_near(a->cell_y, o->cell_y)) {
        return 0;
    }
    return view_project_object(w, viewer, obj, sprite, images);
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-6, C-9, D-3): planet in viewer's view. In another
// system square (either sys differing, 32-bit) its loaded image is freed and cleared, 0 returned,
// the sprite untouched. In the same square: without its image, w's day_update_forced 1 and
// "planet<index>" loaded through g_sprintf_buf (NULL: the original's error_exit(76Fh)); then a
// kind-3 object at (-cell_x, -cell_y) of viewer's cell, square and cells viewer's, size
// g_planet_view_sizes[unknown_24], frame its index, projected. GD:RL-4 (AD-8; C-9): an index past
// the 8 images and an unknown_24 past the 9 sizes are FATAL_PORT before the read.
// Original: SF3 view_project_planet (CODE_0FC6:392B)
int16_t view_project_planet(World *w, SPACE_OBJECT *viewer, PLANET *planet, VIEW_SPRITE *sprite,
                            uint8_t **images)
{
    SJ_TRACE_FN();
    uint16_t index = (uint16_t)planet->index;
    if (index > PLANET_LAST) {
        view_fault("view_project_planet");
    }
    const SPACE_POS *v = &viewer->pos;
    if (planet->pos.sys_x != v->sys_x || planet->pos.sys_y != v->sys_y) {
        if (images[index] != NULL) {
            mem_free_wrapper(images[index], NULL);
            images[index] = NULL;
        }
        return 0;
    }
    if ((uint16_t)planet->unknown_24 > PLANET_SIZE_LAST) {
        view_fault("view_project_planet");
    }
    SPACE_OBJECT local;
    memset(&local, 0, sizeof local);
    local.size = g_planet_view_sizes[(uint16_t)planet->unknown_24];
    if (images[index] == NULL) {
        w->dgroup.day_update_forced = 1;
        memcpy(g_sprintf_buf, str_planet0, sizeof str_planet0);
        g_sprintf_buf[PLANET_DIGIT] = (char)('0' + index);
        images[index] = msh_load(g_sprintf_buf);
        if (images[index] == NULL) {
            error_exit(ERROR_PLANET_LOAD);
        }
    }
    local.pos.x = view_s32(0u - (uint32_t)v->cell_x);
    local.pos.y = view_s32(0u - (uint32_t)v->cell_y);
    local.pos.cell_x = v->cell_x;
    local.pos.cell_y = v->cell_y;
    local.pos.sys_x = v->sys_x;
    local.pos.sys_y = v->sys_y;
    local.kind = KIND_PLANET;
    local.frame = (int16_t)index;
    return view_project_object(w, viewer, &local, sprite, images);
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-5, D-3): the sun (square (0, 0)) as a kind-2 object of
// size 2000 at (-sys_x, -sys_y), its cells and square viewer's, projected with s's sun_images.
// Original: SF3 view_project_sun (CODE_0FC6:3B32)
int16_t view_project_sun(World *w, Sf3SceneState *s, SPACE_OBJECT *viewer, VIEW_SPRITE *sprite)
{
    SJ_TRACE_FN();
    SPACE_OBJECT local;
    memset(&local, 0, sizeof local);
    const SPACE_POS *v = &viewer->pos;
    local.pos.x = view_s32(0u - (uint32_t)v->sys_x);
    local.pos.y = view_s32(0u - (uint32_t)v->sys_y);
    local.pos.cell_x = v->cell_x;
    local.pos.cell_y = v->cell_y;
    local.pos.sys_x = v->sys_x;
    local.pos.sys_y = v->sys_y;
    local.size = SUN_SIZE;
    local.kind = KIND_SUN;
    return view_project_object(w, viewer, &local, sprite, s->sun_images);
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-7, C-9, D-4): index into the order list (54 words, -1
// ended, far to near) before the first record whose distance is not above dist sign-extended
// (32-bit signed: the caller's low word is the quirk, GD:RL-1); the rest moves up one word, the
// 54th dropping. GD:RL-4 (AD-8; C-9): a list with no -1 in its 54 words and an entry past the 33
// records are FATAL_PORT before the read.
// Original: SF3 view_sort_insert (CODE_04E5:14C4)
void view_sort_insert(VIEW_SPRITE *sprites, int16_t dist, int16_t *order, int16_t index)
{
    SJ_TRACE_FN();
    int i = 0;
    for (;; i++) {
        if (i >= ORDER) {
            view_fault("view_sort_insert");
        }
        if (order[i] == -1) {
            break;
        }
        if ((uint16_t)order[i] >= VIEW_SPRITES_MAX) {
            view_fault("view_sort_insert");
        }
        if (sprites[order[i]].dist <= (int32_t)dist) {
            break;
        }
    }
    memmove(&order[i + 1], &order[i], (size_t)(ORDER - 1 - i) * sizeof order[0]);
    order[i] = index;
}

// CP_162 C-7, D-4: one background star: viewer's and star's common frame, rotated by 400h minus
// g_world's ship heading (unmasked: the frame has added the view), each product shifted alone (X =
// LXRSH(dx cos, 12) + LXRSH(dy sin, 12), Z = LXRSH(dy cos, 12) - LXRSH(dx sin, 12)); more than 165
// ahead, column c = 100 X / Z + 58h (16-bit); within 8-A7h one pixel of its colour at (c, y + 7) on
// the current target (the row unclipped: TA-1.0.1.3 AD-12 (a)). Draws only.
// Original: SF3 view_draw_star (CODE_04E5:1334)
void view_draw_star(SPACE_OBJECT *viewer, SPACE_STAR *star)
{
    SJ_TRACE_FN();
    int32_t ax = 0;
    int32_t ay = 0;
    int32_t bx = 0;
    int32_t by = 0;
    space_pos_common_frame(&viewer->pos, &star->pos, &ax, &ay, &bx, &by);
    int32_t dx = view_sub(bx, ax);
    int32_t dy = view_sub(by, ay);
    int16_t angle = view_s16((uint16_t)(ANGLE_FULL - (uint16_t)g_world.dgroup.ship_obj.heading));
    int32_t c = fix_cos(angle);
    int32_t s = fix_sin(angle);
    int32_t x = view_add(view_sar12(view_mul(dx, c)), view_sar12(view_mul(dy, s)));
    int32_t z = view_sub(view_sar12(view_mul(dy, c)), view_sar12(view_mul(dx, s)));
    if (z <= FAR_THRESHOLD) {
        return;
    }
    int16_t col =
        view_s16((uint16_t)((uint16_t)(uint32_t)view_ldiv(view_mul(x, SCREEN_SCALE), z) + STAR_X0));
    if (col < VIEW_COL_FIRST || col > VIEW_COL_LAST) {
        return;
    }
    gfx_set_color(star->color);
    gfx_put_pixel(col, view_s16((uint16_t)((uint16_t)star->y + SPRITE_Y0)));
}

// A bearing's arc relative to a heading (CP_162 C-8): 1 within 80h ahead, 4 to 180h, 2 to 280h, 3
// to 380h, 1 again.
static uint8_t view_arc(uint16_t v)
{
    if (v < BAND_1 || v >= BAND_4) {
        return 1;
    }
    if (v < BAND_2) {
        return 4;
    }
    if (v < BAND_3) {
        return 2;
    }
    return 3;
}

// TA-1.0.1.6 §4.6's rule function (CP_162 C-8, D-5): w's ship's and enemy's common frame (present
// or not), d = dist_approx(dx, dy), below 400 (signed) the offsets doubled (32-bit) and d again;
// the bearing a (C-2's, with its quadrants); fire_arc by (a + 400h - our heading) & 3FFh,
// enemy_fire_arc by (a + the enemy's heading + 200h) & 3FFh, enemy_bearing (a + 200h) & 3FFh.
// GD-1.0.1 PD-67 (owner answer on #162, "Keep last arcs"): a distance of 0 after the doubling,
// where the original divided by 0 ("Divide error"; our ship on the enemy's or the wreck's point, or
// the 50000 quirk), writes nothing: the arcs and the bearing keep the values they had.
// Original: SF3 combat_arcs_update (CODE_04E5:1BF9)
void combat_arcs_update(World *w)
{
    SJ_TRACE_FN();
    WorldDgroup *d = &w->dgroup;
    int32_t ax = 0;
    int32_t ay = 0;
    int32_t bx = 0;
    int32_t by = 0;
    space_pos_common_frame(&d->ship_obj.pos, &d->enemy_obj.pos, &ax, &ay, &bx, &by);
    int32_t dx = view_sub(bx, ax);
    int32_t dy = view_sub(by, ay);
    int32_t dist = dist_approx(dx, dy);
    if (dist < NEAR_THRESHOLD) {
        dx = view_mul(dx, 2);
        dy = view_mul(dy, 2);
        dist = dist_approx(dx, dy);
    }
    if (dist == 0) {
        // [DR-1.0.1 #162] GD-1.0.1 PD-67: the arcs and the bearing kept.
        return;
    }
    uint16_t a = (uint16_t)view_bearing(dx, dy, dist);
    SF3_GAME *game = &w->game;
    game->fire_arc =
        view_arc((uint16_t)((a + ANGLE_FULL - (uint16_t)d->ship_obj.heading) & ANGLE_MASK));
    game->enemy_fire_arc =
        view_arc((uint16_t)((a + (uint16_t)d->enemy_obj.heading + ANGLE_HALF) & ANGLE_MASK));
    game->enemy_bearing = (int16_t)((a + ANGLE_HALF) & ANGLE_MASK);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
