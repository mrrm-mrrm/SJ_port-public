// [DR-1.0.1 #162] space.view (TA-1.0.1.6 §4.6, §8, AD-6, AD-8; GD-1.0.1 PD-67, RL-1, RL-4; coding
// plan CP_162 §4): game/space's view projection, view_project_object, view_project_nearby,
// view_project_sun, view_project_planet, view_sort_insert, view_draw_star and combat_arcs_update
// (SJ_decomp src/sf3/CODE_04E5.c, CODE_0FC6.c and SF3's disassembly; docs/game/sf3-travel.md "The
// view", "Quirks"; docs/formats/SMALL.md; CP_162 C-1 to C-9's readings written in as literals).
//
// Every case starts from the program image (begin) ([maintenance #389] no hook), a 320 x 200 target
// current, and crafted raw images of chosen sizes (MSH.md's header; the payload never read). tw is
// a World apart from g_world (its ship's heading, view and view_last_yoffset set per row); the rule
// functions' rows end asserting g_world (every byte 5Ah) and g_sf3 unchanged (RF-1). The expected
// values are the docs' and the disassembly's literals, fix_asin's entries from src/common/fixmath.c
// ([256] 85, [512] 256 and the others named at their rows), the fields of P4.11's S1.GSF and
// S5.GSF, P7.04's P704TB.GSF and P7.01's grapple_loot TEMP.GSF; nothing expected is computed by
// src/.
//
// Built a second time with SPACE_VIEW_EXITS as test_space_view_exits, whose view_exit cases end the
// process; CTest runs each through tests/app/expect_exit.cmake. Each case writes its marker "<ID>
// ok" to stderr before its fatal call, and "returned" and exit 99 after it. main refuses to run
// without SDL's dummy video driver, which keeps every fatal's box on stderr.
//
// [maintenance #389] space_unported and its test hook are gone with the last stub (TA-1.0.1.6 §4.8,
// §4.9; coding plan CP_389 D-2): the hook, its log or count and the checks that read it go. The
// paragraphs above that name the hook or a stub describe the file before #389.

// getenv is the C library's; MSVC's CRT asks for its _s form, which is not portable C (TA-1.0.1
// AD-24). Defined before the first include.
#define _CRT_SECURE_NO_WARNINGS

#include "engine/content/content.h"
#include "engine/draw/draw.h"
#include "engine/files/files.h"
#include "engine/mem/mem.h"
#include "engine/mem/mem_test.h"
#include "engine/proc/proc.h"
#include "engine/tick/tick.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/space/space.h"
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

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
// Every compared value as one integer type, which utest prints on any compiler.
#define N(x) ((long long)(x))

enum { W = 320, H = 200, IMG_MAX = 40, IMG_SIZE = 16 };

// ---------------------------------------------------------------------------------- the start

static World tw;
static SPACE_OBJECT viewer;
static VIEW_SPRITE spr;
static uint8_t *imgs[9];
static DRAWBUF *tgt;

// The crafted images: a header each (MSH.md: +4 width, +6 height), from a pool reset by begin.
static uint8_t img_pool[IMG_MAX][IMG_SIZE];
static size_t img_n;

static uint8_t *img(uint16_t w, uint16_t h)
{
    if (img_n >= IMG_MAX) {
        exit(98);
    }
    uint8_t *p = img_pool[img_n++];
    memset(p, 0, IMG_SIZE);
    p[4] = (uint8_t)w;
    p[5] = (uint8_t)(w >> 8);
    p[6] = (uint8_t)h;
    p[7] = (uint8_t)(h >> 8);
    return p;
}

// imgs: nine distinct images of w x h.
static void imgs_all(uint16_t w, uint16_t h)
{
    for (size_t i = 0; i < COUNT(imgs); i++) {
        imgs[i] = img(w, h);
    }
}

#ifndef SPACE_VIEW_EXITS
// The globals' sentinels as begin left them (the exits build reads none).
static World world_before;
static Sf3SceneState sf3_before;
#endif

// [maintenance #389] The program image, a 320 x 200 target current, tw, viewer and spr zero, nine
// 16 x 16 images, the globals' sentinels.
static void begin(void)
{
    if (!host_init(true)) {
        exit(98);
    }
    tick_reset();
    draw_reset();
    mem_reset();
    world_reset();
    shared_reset();
    space_reset();
    util_reset();
    POINT pos = {0, 0};
    POINT margin = {0, 0};
    tgt = drawbuf_create(W, H, 0, 50, 0, 0, &pos, &margin);
    if (tgt == NULL) {
        exit(98);
    }
    drawbuf_select(tgt);
    memset(&tw, 0, sizeof tw);
    memset(&viewer, 0, sizeof viewer);
    memset(&spr, 0, sizeof spr);
    img_n = 0;
    imgs_all(16, 16);
    memset(&g_world, 0x5A, sizeof g_world);
#ifndef SPACE_VIEW_EXITS
    memcpy(&world_before, &g_world, sizeof world_before);
    memcpy(&sf3_before, &g_sf3, sizeof sf3_before);
#endif
}

// An object of kind at (x, y) of cell (0, 0), square (0, 0).
static SPACE_OBJECT ob(uint8_t kind, int32_t x, int32_t y)
{
    SPACE_OBJECT o;
    memset(&o, 0, sizeof o);
    o.kind = kind;
    o.pos.x = x;
    o.pos.y = y;
    return o;
}

static int16_t vo(SPACE_OBJECT *o) { return view_project_object(&tw, &viewer, o, &spr, imgs); }

#ifndef SPACE_VIEW_EXITS

// The pattern a row leaves in spr before its call.
static void sprite_fill(VIEW_SPRITE *sp)
{
    sp->x = 0x1111;
    sp->w = 0x2222;
    sp->h = 0x3333;
    sp->y = 0x4444;
    sp->mode = 0x5555;
    sp->dist = 0x66666666;
    sp->image = img_pool[IMG_MAX - 1];
}

// spr holds the pattern but for dist.
static bool sprite_kept(int32_t dist)
{
    return spr.x == 0x1111 && spr.w == 0x2222 && spr.h == 0x3333 && spr.y == 0x4444 &&
           spr.mode == 0x5555 && spr.dist == dist && spr.image == img_pool[IMG_MAX - 1];
}

// What every rule function's case ends with (RF-1): the globals as begin left them, no stub.
static void end(int *utest_result)
{
    EXPECT_EQ(0, memcmp(&world_before, &g_world, sizeof world_before));
    EXPECT_EQ(0, memcmp(&sf3_before, &g_sf3, sizeof sf3_before));
}

#define END() end(utest_result)

// A visible sprite's fields.
#define SPRITE_IS(dist_, x_, y_, w_, h_, mode_, image_)                                            \
    do {                                                                                           \
        EXPECT_EQ(N(dist_), N(spr.dist));                                                          \
        EXPECT_EQ(N(x_), N(spr.x));                                                                \
        EXPECT_EQ(N(y_), N(spr.y));                                                                \
        EXPECT_EQ(N(w_), N(spr.w));                                                                \
        EXPECT_EQ(N(h_), N(spr.h));                                                                \
        EXPECT_EQ(N(mode_), N(spr.mode));                                                          \
        EXPECT_TRUE(spr.image == (image_));                                                        \
    } while (0)

// ------------------------------------------------------------- VO: view_project_object

// VO-1: the sun (kind 2) at (-1068, 704) with the viewer in square (9, 9): no common frame, dist
// 1279 (S1.GSF's sun_dist), sx -151 beyond the view: 0, only dist written.
UTEST(view, VO_1_kind_2_offset)
{
    begin();
    viewer.pos.sys_x = 9;
    viewer.pos.sys_y = 9;
    SPACE_OBJECT o = ob(2, -1068, 704);
    o.size = 2000;
    sprite_fill(&spr);
    EXPECT_EQ(0, vo(&o));
    EXPECT_TRUE(sprite_kept(1279));
    END();
}

// VO-2: TEMP.GSF's ship (-422, 187) heading 697 and enemy (-642, 220) heading 412 size 2160 in one
// cell: dist 222 (its enemy_dist), pushed by 21, bearing 10 (mode 3, image 2), x 73, 34 x 34; a
// neighbouring cell below at x 0 is 15536 (viewer x 15000: 536), above -15536 (viewer -15000:
// 536); another square takes the sys (3, 4): 5.
UTEST(view, VO_2_common_frame)
{
    begin();
    tw.dgroup.ship_obj.heading = 697;
    viewer.pos.x = -422;
    viewer.pos.y = 187;
    viewer.pos.cell_y = -200;
    viewer.pos.sys_x = 729;
    viewer.pos.sys_y = 1895;
    SPACE_OBJECT o = ob(0, -642, 220);
    o.pos.cell_y = -200;
    o.pos.sys_x = 729;
    o.pos.sys_y = 1895;
    o.heading = 412;
    o.size = 2160;
    EXPECT_EQ(1, vo(&o));
    SPRITE_IS(222, 73, 7, 34, 34, 3, imgs[2]);
    static const struct {
        int32_t vx, cell_x, sys_x;
        int32_t want;
    } rows[3] = {{15000, -1, 0, 536}, {-15000, 1, 0, 536}, {0, 0, 3, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        viewer.pos.x = rows[i].vx;
        SPACE_OBJECT n = ob(0, 0, 0);
        n.pos.cell_x = rows[i].cell_x;
        n.pos.sys_x = rows[i].sys_x;
        n.pos.sys_y = rows[i].sys_x != 0 ? 4 : 0;
        sprite_fill(&spr);
        (void)vo(&n);
        EXPECT_EQ(N(rows[i].want), N(spr.dist));
        END();
    }
}

// VO-3: a ship at (0, 1000): w's heading 0 and view 0 visible ahead; view 200h behind (0, dist
// only); the viewer's own heading 200h with w's 0 still visible (w's rotation).
UTEST(view, VO_3_rotation)
{
    static const struct {
        int16_t heading, view, viewer_heading, want;
    } rows[3] = {{0, 0, 0, 1}, {0, 0x200, 0, 0}, {0, 0, 0x200, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.ship_obj.heading = rows[i].heading;
        tw.dgroup.ship_obj.view = rows[i].view;
        viewer.heading = rows[i].viewer_heading;
        SPACE_OBJECT o = ob(0, 0, 1000);
        sprite_fill(&spr);
        EXPECT_EQ(N(rows[i].want), N(vo(&o)));
        if (rows[i].want != 0) {
            SPRITE_IS(1000, 8, 7, 1, 1, 3, imgs[8]);
        } else {
            EXPECT_TRUE(sprite_kept(1000));
        }
        END();
    }
}

// VO-4: Z 0 (at (5, 0)) is not drawn; Z 1 (at (0, 1)) pushed out to m 401: 1000 x 1000 images give
// 97 x 97.
UTEST(view, VO_4_z)
{
    begin();
    imgs_all(1000, 1000);
    SPACE_OBJECT o = ob(0, 5, 0);
    sprite_fill(&spr);
    EXPECT_EQ(0, vo(&o));
    EXPECT_TRUE(sprite_kept(5));
    o = ob(0, 0, 1);
    EXPECT_EQ(1, vo(&o));
    SPRITE_IS(1, 8, 7, 97, 97, 3, imgs[8]);
    END();
}

// VO-5: the push-out and the thresholds on 1000 x 1000 images: a ship at 399 pushed (m 21: 5), at
// 400 not (scale 1: 0, made 1); a debris at 165 not drawn, 166 drawn, 399 not pushed; the sun and
// a planet at 400 not drawn, 401 drawn; a ship at Z 20 (m 21: 5) and Z 10 (m 41: 10).
UTEST(view, VO_5_push_out)
{
    static const struct {
        uint8_t kind;
        int32_t y;
        int16_t want, w;
    } rows[11] = {{0, 399, 1, 5}, {0, 400, 1, 1}, {1, 165, 0, 0}, {1, 166, 1, 1},
                  {1, 399, 1, 1}, {2, 400, 0, 0}, {2, 401, 1, 7}, {3, 400, 0, 0},
                  {3, 401, 1, 1}, {0, 20, 1, 5},  {0, 10, 1, 10}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        imgs_all(1000, 1000);
        SPACE_OBJECT o = ob(rows[i].kind, 0, rows[i].y);
        sprite_fill(&spr);
        EXPECT_EQ(N(rows[i].want), N(vo(&o)));
        EXPECT_EQ(N(rows[i].y), N(spr.dist));
        if (rows[i].want != 0) {
            EXPECT_EQ(N(rows[i].w), N(spr.w));
        } else {
            EXPECT_TRUE(sprite_kept(rows[i].y));
        }
        END();
    }
}

// [DR-1.0.1 #171] VO-5c: after a push-out the threshold is 400, strictly (TA-1.0.1.6 §4.6,
// CP_162 C-1): a ship at (2, 3) (dist 3, heading 0: X 2, Z 3) is pushed by m 21, 31, ... until
// m 111 puts it at (222, 333), isqrt 160173 = 400, not above 400: 0, only dist written (the
// audit's DEL-8a8f1ffa keeps the far threshold 165 and shows it).
UTEST(view, VO_5c_pushed_to_400)
{
    begin();
    imgs_all(1000, 1000);
    SPACE_OBJECT o = ob(0, 2, 3);
    sprite_fill(&spr);
    EXPECT_EQ(0, vo(&o));
    EXPECT_TRUE(sprite_kept(3));
    END();
}

// [DR-1.0.1 #171] VO-5d: the push-out tests the unrotated distance (TA-1.0.1.6 §4.6: dist first,
// then the loop while it is below 400): a ship at (-93, 389), dist isqrt 159970 = 399, seen with
// w's heading 3FEh (r 2), whose rotation (X -89, Z 390) is 400 long, is pushed by m 21 and shown
// (sx -22, within the 80 columns): 1, dist 399 (the audit's LOOPE-ddf54ff8 and LOOPS-adf8cb72 take
// the rotated 400 and do not push: 0).
UTEST(view, VO_5d_rotated_400)
{
    begin();
    imgs_all(1000, 1000);
    tw.dgroup.ship_obj.heading = 0x3FE;
    SPACE_OBJECT o = ob(0, -93, 389);
    sprite_fill(&spr);
    EXPECT_EQ(1, vo(&o));
    EXPECT_EQ(N(399), N(spr.dist));
    END();
}

// [DR-1.0.1 #162 cycle 2] VO-5b: the push-out's dist != 0 term: the sun (kind 2) at (0, 65536)
// wraps dx^2 + dy^2 to 0, so dist is 0 with Z 65536 ahead; not pushed (every (Z m)^2 would wrap to
// 0 too, a loop without end), not above 400: 0, dist 0, the rest of the sprite untouched.
UTEST(view, VO_5b_dist_zero)
{
    begin();
    SPACE_OBJECT o = ob(2, 0, 65536);
    o.size = 2000;
    sprite_fill(&spr);
    EXPECT_EQ(0, vo(&o));
    EXPECT_TRUE(sprite_kept(0));
    END();
}

// VO-6: the scale's clamps on debris: at 450 (scale 8192) size 1 gives 1, size 2 4 (2048 wide: 1
// made 1, 2); at 2000 (1843) size 2's fix_mul 0 is made 1 (8192 wide: 2); a ship's w and h 0 are
// made 1.
UTEST(view, VO_6_scale_clamps)
{
    static const struct {
        uint8_t kind;
        int32_t y;
        int16_t size;
        uint16_t iw;
        int16_t w;
    } rows[4] = {
        {1, 450, 1, 2048, 1}, {1, 450, 2, 2048, 2}, {1, 2000, 2, 8192, 2}, {0, 1000, 0, 16, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        imgs_all(rows[i].iw, rows[i].iw);
        SPACE_OBJECT o = ob(rows[i].kind, 0, rows[i].y);
        o.size = rows[i].size;
        EXPECT_EQ(1, vo(&o));
        EXPECT_EQ(N(rows[i].w), N(spr.w));
        EXPECT_EQ(N(rows[i].w), N(spr.h));
        END();
    }
}

// VO-7: the view's edges on debris 4096 wide (w 1 before the clamp) at Z 1000: sx -80 (sx + w
// -79) drawn, -81 not; sx 80 (sx - w 79) drawn, 81 not.
UTEST(view, VO_7_edges)
{
    static const struct {
        int32_t x;
        int16_t want, sx;
    } rows[4] = {{-800, 1, -72}, {-810, 0, 0}, {800, 1, 88}, {810, 0, 0}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        imgs_all(4096, 4096);
        SPACE_OBJECT o = ob(1, rows[i].x, 1000);
        sprite_fill(&spr);
        EXPECT_EQ(N(rows[i].want), N(vo(&o)));
        if (rows[i].want != 0) {
            EXPECT_EQ(N(rows[i].sx), N(spr.x));
        } else {
            EXPECT_EQ(N(0x1111), N(spr.x));
        }
        END();
    }
}

// VO-8: the sun's image by its width (scale 4096 from size 4552 at 1000: w and h image 0's, 5
// high): 7 image 4 at 7 x 7; 8 image 3; 9 image 3; 10 image 2; 12 image 2; 13 image 1; 14 image 0.
UTEST(view, VO_8_sun_images)
{
    static const struct {
        uint16_t iw;
        int16_t index, w, h;
    } rows[7] = {{7, 4, 7, 7},   {8, 3, 8, 5},   {9, 3, 9, 5},  {10, 2, 10, 5},
                 {12, 2, 12, 5}, {13, 1, 13, 5}, {14, 0, 14, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        imgs[0] = img(rows[i].iw, 5);
        for (int k = 1; k < 5; k++) {
            imgs[k] = img((uint16_t)(100 + k), (uint16_t)(50 + k));
        }
        SPACE_OBJECT o = ob(2, 0, 1000);
        o.size = 4552;
        EXPECT_EQ(1, vo(&o));
        SPRITE_IS(1000, 8, 7, rows[i].w, rows[i].h, 1, imgs[rows[i].index]);
        END();
    }
}

// VO-9: a ship straight ahead (a 0, r 0) by its heading: 1Fh bearing 0 (image 8, mode 3), 20h 1 (7,
// 1), 1DFh 7 (1, 1), 1E0h 8 (0, 3), 3A0h 15 (7, 3).
UTEST(view, VO_9_bearing)
{
    static const struct {
        int16_t heading, index, mode;
    } rows[5] = {{0x1F, 8, 3}, {0x20, 7, 1}, {0x1DF, 1, 1}, {0x1E0, 0, 3}, {0x3A0, 7, 3}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_OBJECT o = ob(0, 0, 1000);
        o.heading = rows[i].heading;
        EXPECT_EQ(1, vo(&o));
        SPRITE_IS(1000, 8, 7, 1, 1, rows[i].mode, imgs[rows[i].index]);
        END();
    }
}

// VO-10: the other kinds' images at (0, 1000): a debris' frame 0 image 0, 8 image 4, 9 image 4
// mirrored; a planet's frame 7; an effect's frame 0, 4, 8 through 0155 (4, 0, 4) with
// unknown_24 1 mirrored, y + w's view_last_yoffset 3; kind 6 image 0.
UTEST(view, VO_10_kinds)
{
    static const struct {
        uint8_t kind;
        int16_t frame, u24, index, mode, y;
    } rows[8] = {{1, 0, 0, 0, 1, 7},  {1, 8, 0, 4, 1, 7},  {1, 9, 0, 4, 3, 7},  {3, 7, 0, 7, 1, 7},
                 {4, 0, 0, 4, 1, 10}, {4, 4, 0, 0, 1, 10}, {4, 8, 1, 4, 3, 10}, {6, 0, 0, 0, 1, 7}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.dgroup.view_last_yoffset = 3;
        SPACE_OBJECT o = ob(rows[i].kind, 0, 1000);
        o.frame = rows[i].frame;
        o.unknown_24 = rows[i].u24;
        EXPECT_EQ(1, vo(&o));
        SPRITE_IS(1000, 8, rows[i].y, 1, 1, rows[i].mode, imgs[rows[i].index]);
        EXPECT_EQ(N(3), N(tw.dgroup.view_last_yoffset));
        END();
    }
}

// VO-11: x = sx + 8, y = alt + 7: a debris at (100, 1000) alt 5: dist 1004, x 18, y 12.
UTEST(view, VO_11_sprite)
{
    begin();
    SPACE_OBJECT o = ob(1, 100, 1000);
    o.alt = 5;
    EXPECT_EQ(1, vo(&o));
    SPRITE_IS(1004, 18, 12, 1, 1, 1, imgs[0]);
    END();
}

// VO-12: a ship's offsets at bearing 3 (heading C0h: g_ship_offsets[3] (-16, 4), g_ship_yoffsets[3]
// -5) on 40 x 20 images: scale 4096 (size 4552) w = width, h = height: x 8 - 16, y 7 + 4,
// view_last_yoffset -5; scale 4095 (4551) 39 x 19: x by LDIV(40 << 12, 39) = 4201 (-15), y and the
// last yoffset by LDIV(20 << 12, w 39) = 2100 (the divide quirk: 7, -9); kind 5 none.
UTEST(view, VO_12_offsets)
{
    static const struct {
        uint8_t kind;
        int16_t size, x, y, w, h, yoff;
    } rows[3] = {
        {0, 4552, -8, 11, 40, 20, -5}, {0, 4551, -7, 14, 39, 19, -9}, {5, 4552, 8, 7, 40, 20, 77}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        imgs_all(40, 20);
        g_ship_offsets[3].dx = -16;
        g_ship_offsets[3].dy = 4;
        g_ship_yoffsets[3] = -5;
        tw.dgroup.view_last_yoffset = 77;
        SPACE_OBJECT o = ob(rows[i].kind, 0, 1000);
        o.heading = 0xC0;
        o.size = rows[i].size;
        EXPECT_EQ(1, vo(&o));
        SPRITE_IS(1000, rows[i].x, rows[i].y, rows[i].w, rows[i].h, 1, imgs[5]);
        EXPECT_EQ(N(rows[i].yoff), N(tw.dgroup.view_last_yoffset));
        END();
    }
}

// ------------------------------------------------------------- VN, VS: nearby and the sun

// VN-1: a debris whose sys_x or sys_y differs from the viewer's (5, 5) in its high or its low word:
// 0, the sprite untouched.
UTEST(view, VN_1_square)
{
    static const int32_t rows[4][2] = {{5 + 0x10000, 5}, {6, 5}, {5, 5 + 0x10000}, {5, 6}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        viewer.pos.sys_x = 5;
        viewer.pos.sys_y = 5;
        SPACE_OBJECT o = ob(1, 0, 1000);
        o.pos.sys_x = rows[i][0];
        o.pos.sys_y = rows[i][1];
        sprite_fill(&spr);
        EXPECT_EQ(0, view_project_nearby(&tw, &viewer, &o, &spr, imgs));
        EXPECT_TRUE(sprite_kept(0x66666666));
        END();
    }
}

// VN-2: cells 1 and -1 away on either axis projected (dist written); 2 and -2 not (0, untouched); a
// difference of 80000000h passes (Borland's labs).
UTEST(view, VN_2_cells)
{
    static const struct {
        int32_t dx, dy;
        bool projected;
    } rows[9] = {{1, 0, true},   {-1, 0, true}, {0, 1, true},   {0, -1, true},       {2, 0, false},
                 {-2, 0, false}, {0, 2, false}, {0, -2, false}, {INT32_MIN, 0, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_OBJECT o = ob(1, 0, 1000);
        o.pos.cell_x = rows[i].dx;
        o.pos.cell_y = rows[i].dy;
        sprite_fill(&spr);
        int16_t r = view_project_nearby(&tw, &viewer, &o, &spr, imgs);
        if (rows[i].projected) {
            EXPECT_NE(N(0x66666666), N(spr.dist));
        } else {
            EXPECT_EQ(0, r);
            EXPECT_TRUE(sprite_kept(0x66666666));
        }
        END();
    }
}

// VS-1: the sun from the viewer's sys: S1.GSF's (1068, -704) 1279, P704TB's (611, -189) 639,
// TEMP's (729, 1895) 2030, none drawn at heading 0; from (0, -1000) straight ahead on a local scene
// state's 16 x 16 sun images: scale 1799, w 7: image 4 at 7 x 7, mode 1, x 8, y 7.
UTEST(view, VS_1_sun)
{
    static const struct {
        int32_t sx, sy, dist;
        int16_t want;
    } rows[4] = {
        {1068, -704, 1279, 0}, {611, -189, 639, 0}, {729, 1895, 2030, 0}, {0, -1000, 1000, 1}};
    static Sf3SceneState ts;
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        memset(&ts, 0, sizeof ts);
        for (int k = 0; k < 5; k++) {
            ts.sun_images[k] = img(16, 16);
        }
        viewer.pos.sys_x = rows[i].sx;
        viewer.pos.sys_y = rows[i].sy;
        sprite_fill(&spr);
        EXPECT_EQ(N(rows[i].want), N(view_project_sun(&tw, &ts, &viewer, &spr)));
        EXPECT_EQ(N(rows[i].dist), N(spr.dist));
        if (rows[i].want != 0) {
            SPRITE_IS(1000, 8, 7, 7, 7, 1, ts.sun_images[4]);
        }
        END();
    }
}

// ------------------------------------------------------------- VP: view_project_planet

static PLANET planet;

// Planet 2 of the viewer's square (sys (7, 8)), unknown_24 u24.
static void planet_at(int16_t u24)
{
    memset(&planet, 0, sizeof planet);
    planet.index = 2;
    planet.unknown_24 = u24;
    planet.pos.sys_x = 7;
    planet.pos.sys_y = 8;
    viewer.pos.sys_x = 7;
    viewer.pos.sys_y = 8;
}

// VP-1: another square on either axis: images[2] set is freed and cleared, NULL stays; 0, the
// sprite untouched, day_update_forced kept.
UTEST(view, VP_1_other_square)
{
    for (int axis = 0; axis < 2; axis++) {
        for (int set = 1; set >= 0; set--) {
            begin();
            planet_at(1);
            if (axis == 0) {
                planet.pos.sys_x = 6;
            } else {
                planet.pos.sys_y = 9;
            }
            imgs[2] = set != 0 ? mem_alloc("planet", 16) : NULL;
            size_t live = mem_test_live();
            sprite_fill(&spr);
            EXPECT_EQ(0, view_project_planet(&tw, &viewer, &planet, &spr, imgs));
            EXPECT_TRUE(imgs[2] == NULL);
            EXPECT_EQ(N(set != 0 ? live - 1 : live), N(mem_test_live()));
            EXPECT_TRUE(sprite_kept(0x66666666));
            EXPECT_EQ(N(0), N(tw.dgroup.day_update_forced));
            END();
        }
    }
}

// VP-2: the same square with images[2] set (no load, forced kept), the viewer at cell (0, -200):
// the planet 200 ahead pushed by 21: unknown_24 0 (size 0: scale 21, w 1), 1 (330: 1470, w 5);
// at w's heading 512 behind: 0 with dist 200. [DR-1.0.1 #162 cycle 2] unknown_24 8, the sizes'
// last in range, no fatal: 330 as 1's.
UTEST(view, VP_2_same_square)
{
    static const struct {
        int16_t u24, heading, want, w;
    } rows[4] = {{0, 0, 1, 1}, {1, 0, 1, 5}, {1, 512, 0, 0}, {8, 0, 1, 5}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        planet_at(rows[i].u24);
        viewer.pos.cell_y = -200;
        tw.dgroup.ship_obj.heading = rows[i].heading;
        uint8_t *kept = imgs[2];
        sprite_fill(&spr);
        EXPECT_EQ(N(rows[i].want), N(view_project_planet(&tw, &viewer, &planet, &spr, imgs)));
        EXPECT_TRUE(imgs[2] == kept);
        EXPECT_EQ(N(0), N(tw.dgroup.day_update_forced));
        EXPECT_EQ(N(200), N(spr.dist));
        if (rows[i].want != 0) {
            SPRITE_IS(200, 8, 7, rows[i].w, rows[i].w, 1, kept);
        } else {
            EXPECT_TRUE(sprite_kept(200));
        }
        END();
    }
}

static const char *game_dir(void)
{
    const char *dir = getenv("SJPORT_GAME_DIR");
    return dir != NULL && dir[0] != '\0' ? dir : NULL;
}

// VP-3 (sandbox): the same square without images[2]: ART/PLANET2.MSH's bytes loaded there,
// day_update_forced 1, g_sprintf_buf "planet2".
UTEST(view, VP_3_load)
{
    if (game_dir() == NULL) {
        UTEST_SKIP("SJPORT_GAME_DIR is not set: the case needs the sandbox's PLANET2.MSH");
    }
    begin();
    files_reset();
    files_set_places(NULL);
    ASSERT_TRUE(content_set_installation(game_dir()));
    planet_at(1);
    imgs[2] = NULL;
    (void)view_project_planet(&tw, &viewer, &planet, &spr, imgs);
    ASSERT_TRUE(imgs[2] != NULL);
    char path[1100];
    snprintf(path, sizeof path, "%s/ART/PLANET2.MSH", game_dir());
    size_t n = 0;
    uint8_t *want = host_load_file(path, &n);
    ASSERT_TRUE(want != NULL);
    ASSERT_GT(N(n), N(9));
    EXPECT_EQ(0, memcmp(want, imgs[2], n));
    host_free(want);
    EXPECT_EQ(N(1), N(tw.dgroup.day_update_forced));
    EXPECT_STREQ("planet2", g_sprintf_buf);
    mem_free_wrapper(imgs[2], NULL);
    END();
}

// ------------------------------------------------------------- SO: view_sort_insert

static VIEW_SPRITE sprites[VIEW_SPRITES_MAX];
static int16_t order[54];

// order: the n entries given, then -1 to the 54th.
static void order_set(const int16_t *v, size_t n)
{
    for (size_t i = 0; i < COUNT(order); i++) {
        order[i] = i < n ? v[i] : -1;
    }
}

static bool order_is(const int16_t *v, size_t n)
{
    bool ok = true;
    for (size_t i = 0; i < COUNT(order); i++) {
        ok = ok && order[i] == (i < n ? v[i] : -1);
    }
    return ok;
}

// SO-1: an empty list takes index 3 first; records 5000, 3000, 1000 in order: 5001 first, 3001
// before 3000, 3000 before the old 3000, 2999 after it, 999 last (the third compared).
UTEST(view, SO_1_insert)
{
    begin();
    memset(sprites, 0, sizeof sprites);
    order_set(NULL, 0);
    view_sort_insert(sprites, 1234, order, 3);
    static const int16_t one[1] = {3};
    EXPECT_TRUE(order_is(one, 1));
    sprites[0].dist = 5000;
    sprites[1].dist = 3000;
    sprites[2].dist = 1000;
    static const int16_t base[3] = {0, 1, 2};
    static const struct {
        int16_t dist;
        int16_t want[4];
    } rows[5] = {{5001, {3, 0, 1, 2}},
                 {3001, {0, 3, 1, 2}},
                 {3000, {0, 3, 1, 2}},
                 {2999, {0, 1, 3, 2}},
                 {999, {0, 1, 2, 3}}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        order_set(base, 3);
        view_sort_insert(sprites, rows[i].dist, order, 3);
        EXPECT_TRUE(order_is(rows[i].want, 4));
    }
    END();
}

// SO-2: the low word sign-extended, compared as a signed long: (int16) -25536 goes after a record
// of 40000 (the quirk), 0 before a record of -1, -1 after a record of 65535.
UTEST(view, SO_2_low_word)
{
    static const struct {
        int32_t stored;
        int16_t dist;
        bool after;
    } rows[3] = {{40000, -25536, true}, {-1, 0, false}, {65535, -1, true}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        memset(sprites, 0, sizeof sprites);
        sprites[0].dist = rows[i].stored;
        static const int16_t one[1] = {0};
        order_set(one, 1);
        view_sort_insert(sprites, rows[i].dist, order, 5);
        static const int16_t after[2] = {0, 5};
        static const int16_t before[2] = {5, 0};
        EXPECT_TRUE(order_is(rows[i].after ? after : before, 2));
        END();
    }
}

// SO-3: 53 entries and the -1: inserted first, the old 53 at 1-53, no -1 left.
UTEST(view, SO_3_full)
{
    begin();
    memset(sprites, 0, sizeof sprites);
    int16_t v[53];
    for (int i = 0; i < 53; i++) {
        v[i] = (int16_t)(i % VIEW_SPRITES_MAX);
    }
    order_set(v, 53);
    view_sort_insert(sprites, 1, order, 32);
    EXPECT_EQ(N(32), N(order[0]));
    bool ok = true;
    for (int i = 0; i < 53; i++) {
        ok = ok && order[i + 1] == v[i];
    }
    EXPECT_TRUE(ok);
    END();
}

// [DR-1.0.1 #162 cycle 2] SO-4: the entry guard's last record read by the walk: order {32}, record
// 32 at 5000, a nearer 1000 goes after it, no fatal.
UTEST(view, SO_4_last_record)
{
    begin();
    memset(sprites, 0, sizeof sprites);
    sprites[32].dist = 5000;
    static const int16_t one[1] = {32};
    order_set(one, 1);
    view_sort_insert(sprites, 1000, order, 7);
    static const int16_t want[2] = {32, 7};
    EXPECT_TRUE(order_is(want, 2));
    END();
}

// ------------------------------------------------------------- ST: view_draw_star

static SPACE_STAR star;

// A star at (x, y) of the viewer's cell, row sy, colour 0Bh; the target cleared to EEh, the
// drawing colour 3.
static void star_at(int32_t x, int32_t y, int16_t sy)
{
    memset(&star, 0, sizeof star);
    star.pos.x = x;
    star.pos.y = y;
    star.y = sy;
    star.color = 0x0B;
    memset(tgt->bits, 0xEE, (size_t)W * H);
    gfx_set_color(3);
}

// The pixels that are not EEh.
static int drawn(void)
{
    int c = 0;
    for (size_t i = 0; i < (size_t)W * H; i++) {
        c += tgt->bits[i] != 0xEE ? 1 : 0;
    }
    return c;
}

// ST-1: g_world's heading 40h, the star at (4, 1000) row 3: X by separate shifts -380 (one shift
// of the sum: -379), Z 925: column 47 (48), row 10, colour 0Bh.
UTEST(view, ST_1_shifts)
{
    begin();
    g_world.dgroup.ship_obj.heading = 0x40;
    star_at(4, 1000, 3);
    view_draw_star(&viewer, &star);
    EXPECT_EQ(1, drawn());
    EXPECT_EQ(N(0x0B), N(tgt->bits[10 * W + 47]));
    EXPECT_EQ(N(0x0B), N(g_gfx_color & 0xFF));
}

// ST-2: heading 0: Z 165 none, 166 the centre column 88; Z -500 none; at Z 1000 x -810 (column 7)
// none, -800 (8) drawn, 790 (167) drawn, 800 (168) none; the colour unchanged when none.
UTEST(view, ST_2_limits)
{
    static const struct {
        int32_t x, y;
        int col;
    } rows[7] = {{0, 165, -1},    {0, 166, 88},     {0, -500, -1},  {-810, 1000, -1},
                 {-800, 1000, 8}, {790, 1000, 167}, {800, 1000, -1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        g_world.dgroup.ship_obj.heading = 0;
        star_at(rows[i].x, rows[i].y, 0);
        view_draw_star(&viewer, &star);
        if (rows[i].col < 0) {
            EXPECT_EQ(0, drawn());
            EXPECT_EQ(N(3), N(g_gfx_color & 0xFF));
        } else {
            EXPECT_EQ(1, drawn());
            EXPECT_EQ(N(0x0B), N(tgt->bits[7 * W + rows[i].col]));
        }
    }
}

// ST-3: g_world's heading 100h turns a star at (1000, 0) to the centre (column 88), the viewer's
// own heading 0 aside (at g_world's 0 it is not drawn); a star in the cell below at (100, 0) seen
// from (0, 15000) is 536 ahead (15536: the 50000 quirk): column 106.
UTEST(view, ST_3_heading_and_cell)
{
    begin();
    g_world.dgroup.ship_obj.heading = 0x100;
    star_at(1000, 0, 0);
    view_draw_star(&viewer, &star);
    EXPECT_EQ(N(0x0B), N(tgt->bits[7 * W + 88]));
    g_world.dgroup.ship_obj.heading = 0;
    star_at(1000, 0, 0);
    view_draw_star(&viewer, &star);
    EXPECT_EQ(0, drawn());
    viewer.pos.y = 15000;
    star_at(100, 0, 0);
    star.pos.cell_y = -1;
    view_draw_star(&viewer, &star);
    EXPECT_EQ(1, drawn());
    EXPECT_EQ(N(0x0B), N(tgt->bits[7 * W + 106]));
}

// ------------------------------------------------------------- AR: combat_arcs_update

// tw's ship and enemy at the given positions and headings, then the call.
static void arcs(const SPACE_POS *ship, int16_t ship_heading, const SPACE_POS *enemy,
                 int16_t enemy_heading)
{
    tw.dgroup.ship_obj.pos = *ship;
    tw.dgroup.ship_obj.heading = ship_heading;
    tw.dgroup.enemy_obj.pos = *enemy;
    tw.dgroup.enemy_obj.heading = enemy_heading;
    combat_arcs_update(&tw);
}

#define ARCS_ARE(fa, efa, eb)                                                                      \
    do {                                                                                           \
        EXPECT_EQ(N(fa), N(tw.game.fire_arc));                                                     \
        EXPECT_EQ(N(efa), N(tw.game.enemy_fire_arc));                                              \
        EXPECT_EQ(N(eb), N(tw.game.enemy_bearing));                                                \
    } while (0)

// AR-1: the four saves' geometry and their fields: S1.GSF (4, 4, 344) at heading 512, S5.GSF (3, 4,
// 344) at 0, P704TB.GSF (3, 4, 318), TEMP.GSF (1, 3, 299) in one cell (228 apart, doubled).
UTEST(view, AR_1_saves)
{
    static const struct {
        SPACE_POS ship, enemy;
        int16_t sh, eh;
        uint8_t fa, efa;
        int16_t eb;
    } rows[4] = {
        {{0, 0, 0, -200, 1068, -704}, {0, 0, 0, 0, 0, 0}, 512, 0, 4, 4, 344},
        {{0, 0, 0, -72, 1068, -704}, {0, 0, 0, 0, 0, 0}, 0, 0, 3, 4, 344},
        {{0, 0, 0, -72, 611, -189}, {0, 0, 0, 0, 0, 0}, 0, 0, 3, 4, 318},
        {{-422, 187, 0, -200, 729, 1895}, {-642, 220, 0, -200, 729, 1895}, 697, 412, 1, 3, 299}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        arcs(&rows[i].ship, rows[i].sh, &rows[i].enemy, rows[i].eh);
        ARCS_ARE(rows[i].fa, rows[i].efa, rows[i].eb);
        END();
    }
}

// AR-2: (-399, 2) doubled (dist_approx 398 below 400): bearing 266; (-400, 2) not: 256 (fix_asin
// [510] 242 against [512] 256).
UTEST(view, AR_2_doubling)
{
    static const struct {
        int32_t x;
        int16_t eb;
    } rows[2] = {{-399, 266}, {-400, 256}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_POS s = {0, 0, 0, 0, 0, 0};
        SPACE_POS e = {rows[i].x, 2, 0, 0, 0, 0};
        arcs(&s, 0, &e, 0);
        ARCS_ARE(3, 4, rows[i].eb);
        END();
    }
}

// AR-3: the enemy straight north (a 0): our heading's bands 381h/380h 1/4, 281h/280h 4/2,
// 181h/180h 2/3, 81h/80h 3/1; the enemy's heading's 27Fh/280h 1/4, 37Fh/380h 4/2, 7Fh/80h 2/3,
// 17Fh/180h 3/1.
UTEST(view, AR_3_bands)
{
    static const struct {
        int16_t sh, eh;
        uint8_t fa, efa;
    } rows[16] = {{0x381, 0, 1, 2}, {0x380, 0, 4, 2}, {0x281, 0, 4, 2}, {0x280, 0, 2, 2},
                  {0x181, 0, 2, 2}, {0x180, 0, 3, 2}, {0x81, 0, 3, 2},  {0x80, 0, 1, 2},
                  {0, 0x27F, 1, 1}, {0, 0x280, 1, 4}, {0, 0x37F, 1, 4}, {0, 0x380, 1, 2},
                  {0, 0x7F, 1, 2},  {0, 0x80, 1, 3},  {0, 0x17F, 1, 3}, {0, 0x180, 1, 1}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_POS s = {0, 0, 0, 0, 0, 0};
        SPACE_POS e = {0, 1000, 0, 0, 0, 0};
        arcs(&s, rows[i].sh, &e, rows[i].eh);
        ARCS_ARE(rows[i].fa, rows[i].efa, 512);
        END();
    }
}

// AR-4: the quadrants (bearing + 200h): dy below 0 with dx -500, 0, 500: 200h - a (75, 0, 949);
// dx below 0, dy 0 or more: a + 400h (437 at (-500, 1000), 256 at (-1000, 0)); both 0 or more: a
// (587, 768).
UTEST(view, AR_4_quadrants)
{
    static const struct {
        int32_t x, y;
        uint8_t fa, efa;
        int16_t eb;
    } rows[7] = {{-500, -1000, 2, 1, 75}, {0, -1000, 2, 1, 0},   {500, -1000, 2, 1, 949},
                 {-500, 1000, 1, 2, 437}, {-1000, 0, 3, 4, 256}, {500, 1000, 1, 2, 587},
                 {1000, 0, 4, 3, 768}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        SPACE_POS s = {0, 0, 0, 0, 0, 0};
        SPACE_POS e = {rows[i].x, rows[i].y, 0, 0, 0, 0};
        arcs(&s, 0, &e, 0);
        ARCS_ARE(rows[i].fa, rows[i].efa, rows[i].eb);
        END();
    }
}

// AR-5: the enemy 100000h squares east: LXLSH(dx, 12) wraps to 0, q 0: bearing 200h.
UTEST(view, AR_5_wrap)
{
    begin();
    SPACE_POS s = {0, 0, 0, 0, 0, 0};
    SPACE_POS e = {0, 0, 0, 0, 0x100000, 0};
    arcs(&s, 0, &e, 0);
    ARCS_ARE(1, 2, 512);
    END();
}

// AR-6: GD-1.0.1 PD-67: our ship on the enemy's point (one cell, and two squares wrapping to 0
// through the 50000 quirk's cell): the arcs and the bearing keep their values (2, 3, 123), no
// fatal.
UTEST(view, AR_6_distance_0)
{
    static const struct {
        SPACE_POS ship, enemy;
    } rows[2] = {{{5, 5, 1, 1, 2, 2}, {5, 5, 1, 1, 2, 2}},
                 {{15536, 0, 0, 0, 0, 0}, {0, 0, -1, 0, 0, 0}}};
    for (size_t i = 0; i < COUNT(rows); i++) {
        begin();
        tw.game.fire_arc = 2;
        tw.game.enemy_fire_arc = 3;
        tw.game.enemy_bearing = 123;
        arcs(&rows[i].ship, 0x100, &rows[i].enemy, 0x200);
        ARCS_ARE(2, 3, 123);
        END();
    }
}

#else

// ---------------------------------------------------- suite view_exit: one process for each case

// The marker proves the case ran to this point, whatever the exit code says.
static void mark(const char *id)
{
    fprintf(stderr, "%s ok\n", id);
    fflush(stderr);
}

// After a call that must have been fatal.
static void fatal_returned(void)
{
    fprintf(stderr, "returned\n");
    fflush(stderr);
    exit(99);
}

static void exit_begin(void)
{
    begin();
    shutdown_init();
}

// A visible object at (0, 1000) of kind and frame.
static SPACE_OBJECT ahead(uint8_t kind, int16_t frame)
{
    SPACE_OBJECT o = ob(kind, 0, 1000);
    o.frame = frame;
    return o;
}

// X-1: a ship at bearing 0 (image 8) with images[8] NULL.
UTEST(view_exit, X_1_image_null)
{
    (void)utest_result;
    exit_begin();
    imgs[8] = NULL;
    SPACE_OBJECT o = ahead(0, 0);
    mark("X-1");
    (void)vo(&o);
    fatal_returned();
}

// X-2: an effect of frame 9, past 0155's 9.
UTEST(view_exit, X_2_effect_frame_9)
{
    (void)utest_result;
    exit_begin();
    SPACE_OBJECT o = ahead(4, 9);
    mark("X-2");
    (void)vo(&o);
    fatal_returned();
}

// X-3: a debris of frame 10, past the 5 images.
UTEST(view_exit, X_3_debris_frame_10)
{
    (void)utest_result;
    exit_begin();
    SPACE_OBJECT o = ahead(1, 10);
    mark("X-3");
    (void)vo(&o);
    fatal_returned();
}

// X-4: a planet of frame 8, past the 8 images.
UTEST(view_exit, X_4_planet_frame_8)
{
    (void)utest_result;
    exit_begin();
    SPACE_OBJECT o = ahead(3, 8);
    mark("X-4");
    (void)vo(&o);
    fatal_returned();
}

// X-5: a ship whose image is 0 wide, where its offset divides by the width.
UTEST(view_exit, X_5_width_0)
{
    (void)utest_result;
    exit_begin();
    imgs_all(0, 16);
    SPACE_OBJECT o = ahead(0, 0);
    mark("X-5");
    (void)vo(&o);
    fatal_returned();
}

// X-6: a ship whose image is 0 high, where its offset divides by the height.
UTEST(view_exit, X_6_height_0)
{
    (void)utest_result;
    exit_begin();
    imgs_all(16, 0);
    SPACE_OBJECT o = ahead(0, 0);
    mark("X-6");
    (void)vo(&o);
    fatal_returned();
}

// X-7: planet index 8, past the 8 images.
UTEST(view_exit, X_7_planet_index_8)
{
    (void)utest_result;
    exit_begin();
    PLANET p;
    memset(&p, 0, sizeof p);
    p.index = 8;
    mark("X-7");
    (void)view_project_planet(&tw, &viewer, &p, &spr, imgs);
    fatal_returned();
}

// X-8: a planet of the viewer's square with unknown_24 9, past the 9 sizes.
UTEST(view_exit, X_8_planet_size_9)
{
    (void)utest_result;
    exit_begin();
    PLANET p;
    memset(&p, 0, sizeof p);
    p.index = 2;
    p.unknown_24 = 9;
    mark("X-8");
    (void)view_project_planet(&tw, &viewer, &p, &spr, imgs);
    fatal_returned();
}

static VIEW_SPRITE sprites[VIEW_SPRITES_MAX];
static int16_t order[54];

// X-9: 54 entries without a -1.
UTEST(view_exit, X_9_order_full)
{
    (void)utest_result;
    exit_begin();
    memset(sprites, 0, sizeof sprites);
    for (int i = 0; i < 54; i++) {
        sprites[i % VIEW_SPRITES_MAX].dist = 1000;
        order[i] = (int16_t)(i % VIEW_SPRITES_MAX);
    }
    mark("X-9");
    view_sort_insert(sprites, 1, order, 0);
    fatal_returned();
}

// X-10: an entry 33, past the 33 records.
UTEST(view_exit, X_10_entry_33)
{
    (void)utest_result;
    exit_begin();
    memset(sprites, 0, sizeof sprites);
    for (int i = 0; i < 54; i++) {
        order[i] = -1;
    }
    order[0] = 33;
    mark("X-10");
    view_sort_insert(sprites, 1, order, 0);
    fatal_returned();
}

#endif

UTEST_STATE();

// A real box waits for OK: the fatal paths need SDL's dummy video driver, which CTest sets.
int main(int argc, const char *const argv[])
{
    const char *driver = getenv("SDL_VIDEO_DRIVER");
    if (driver == NULL || strcmp(driver, "dummy") != 0) {
        fprintf(stderr, "test_space_view: run with SDL_VIDEO_DRIVER=dummy, so that no real "
                        "message box opens (tests/CMakeLists.txt)\n");
        return 1;
    }
    return utest_main(argc, argv);
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
