// [DR-1.0.1 #241] game/space: OVL12, the CREW menu and the bridge crew (TA-1.0.1.8 §4.1, §4.2,
// §4.4, §4.6, AD-1, AD-4, AD-17, AD-18; GD-1.0.1 RL-1, PD-62, AC-31, Q-15; IP-1.0.1.8 T-4.8; coding
// plan CP_241 D-1 to D-3): crew_menu, bridge_crew_screen (ASSIGN OFFICERS), bridge_position_assign
// and position_holder_name, with the strings only they read (g_position_names is
// space_internal.h's: two readers). GD:PD-62: the list's rows, "%-s %-22.22s" of a position and
// its holder, are drawn by C3's text_draw_tabbed, which stops at the string's end (TA-1.0.1.3
// AD-12 (h)), so a '~' in the captain's name draws nothing past its row; no code here. SJ_decomp
// src/sf3/OVL12.c (OVL12:0000-0D39) and SF3's disassembly (linear 58C00-59939);
// docs/game/sf3-crew.md "The CREW menu", "The bridge crew", "Quirks".
#include "game/space/space.h"
#include "space_internal.h"

#include "engine/draw/draw.h"
#include "engine/gui/gui.h"
#include "engine/input/input.h"
#include "engine/mem/mem.h"
#include "engine/proc/proc.h"
#include "engine/text/text.h"
#include "engine/tick/tick.h"
#include "engine/trace/trace.h"
#include "engine/util/util.h"
#include "game/shared/shared.h"
#include "game/world/world.h"

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

_Static_assert(__STDC_VERSION__ >= 201710L, "TA-1.0.1 AD-1: C17");

// Every buffer call below is bounded; the analyzer asks for Annex K's _s functions, which are not
// portable C (TA-1.0.1 AD-24).
// NOLINTBEGIN(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)

// OVL12's strings under their original names with their DGROUP offsets (SF3.bin; CP_241 F-11).
SPACE_STRING(str_bridge_unassigned, 11, "UNASSIGNED");                              /* 1D24 */
SPACE_STRING(str_bridge_select_fmt, 11, "Select %-s");                              /* 1D2F */
SPACE_STRING(str_bridge_helmsman_caster, 35, "The Helmsman must be a Spellcaster"); /* 1D3A */
SPACE_STRING(str_bridge_job_vacant_fmt, 29, "The %-s's job is now vacant.");        /* 1D5D */
SPACE_STRING(str_bridge_row_fmt, 13, "%-s %-22.22s");                               /* 1D7A */
SPACE_STRING(str_bridge_row_block, 12, "selct Offcr");                              /* 1D87 */
SPACE_STRING(str_bridge_exit, 6, "E^XIT");                                          /* 1D93 */
SPACE_STRING(str_bridge_change, 8, "^CHANGE");                                      /* 1D99 */
SPACE_STRING(str_bridge_guiup, 11, "~guiup.msh");                                   /* 1DA1 */
SPACE_STRING(str_bridge_guidown, 13, "~guidown.msh");                               /* 1DAC */
SPACE_STRING(str_bridge_citadel, 8, "citadel");                                     /* 1DB9 */
SPACE_STRING(str_bridge_ship_image_fmt, 9, "shp%ds%d");                             /* 1DC1 */
SPACE_STRING(str_stat_btn, 5, "stat");                                              /* 1DCA */
SPACE_STRING(str_crew_select_view, 25, "Select Character to View");                 /* 1DCF */
SPACE_STRING(str_crew_select_bridge, 19, "Select Bridge Crew");                     /* 1DE8 */
SPACE_STRING(str_no_job, 19, "DO NOT HAVE A JOB.");                                 /* 1DFB */

// CP_241 F-1-F-8 (D-1): the CREW menu's colour, the sheet's corner, the value of STAT's group and
// its cases, the error codes; the sizes of the title and the row blocks; the classes a helmsman
// may have; the box (x, y, w, h) with its layer, fill, frame, mark, title and close mark; the
// slider's record, scale and gadget; the buttons; the list; the passthrough, the events and keys
// the loops read; the enemy images and the citadel's picture; EASY's speed and the reverse limit;
// the save buffer's bytes (C3§4.2) and VIEW JOB's two sizes.
enum {
    CM_COLOR = 0x20,
    CM_SHEET_X = 0xB0,
    CM_SHEET_Y = 0x17,
    CM_GROUP_STAT = 100,
    CM_K_VIEW = 0,
    CM_K_OFFICERS = 1,
    CM_K_CREW = 2,
    CM_K_JOB = 3,
    CM_K_EXIT = 4,
    CM_ERR_STAT = 0x1D5,
    CM_ERR_ROW = 0xB1,
    CM_ERR_CITADEL = 0x1B0,
    CM_ERR_SHP = 0x1B8,
    CM_TITLE_BUF = 90,
    CM_WORD_BUF = 20,
    CM_ROW_BLOCK = 100,
    CM_CLASS_CLERIC = 0x01,
    CM_CLASS_MAGE = 0x20,
    CM_HELMSMAN = 2,
    CM_SECOND_HELMSMAN = 3,
    CM_BOX_X = 0x46,
    CM_BOX_Y = 0x1E,
    CM_BOX_W = 0xAF,
    CM_BOX_H = 0x52,
    CM_LAYER_DX = 0xCD,
    CM_LAYER_DY = 0x73,
    CM_FRAME_D = 2,
    CM_FRAME_DW = 0x1B,
    CM_FRAME_DH = 4,
    CM_MARK_CLOSE_DY = 0x6E,
    CM_TITLE_W = 0xB9,
    CM_TITLE_DX = 4,
    CM_TITLE_DY = 5,
    CM_SLIDER_MAX_D = 0x22,
    CM_SLIDER_PAGE = 6,
    CM_SLIDER_DX = 9,
    CM_CONTROL_DY = 0x0E,
    CM_CONTROL_DH = 0x21,
    CM_SLIDER_W = 0x0F,
    CM_SLIDER_FLAGS = 5,
    CM_ID_EXIT = 0x14,
    CM_ID_CHANGE = 0x15,
    CM_ID_UP = 0x16,
    CM_ID_DOWN = 0x17,
    CM_ID_LIST = 0x3E9,
    CM_ID_SLIDER = 0x3EA,
    CM_GROUP_BOX = 0x3EB,
    CM_EXIT_DX = 5,
    CM_CHANGE_DX = 0x4A,
    CM_ARROW_DX = 0xB7,
    CM_BUTTON_DY = 0x0C,
    CM_UP_DY = 0x10,
    CM_DOWN_DY = 5,
    CM_EXIT_W = 0x1E,
    CM_CHANGE_W = 0x28,
    CM_BUTTON_H = 0x0F,
    CM_ARROW_W = 0x0F,
    CM_ARROW_H = 7,
    CM_LIST_DX = 5,
    CM_LIST_COLOR = 0x1E,
    CM_LIST_MARKED = 1,
    CM_LIST_CURRENT = 0x14,
    CM_LIST_CURRENT_MARKED = 4,
    CM_LIST_BAR = 0x1E,
    CM_LIST_FONT = 1,
    CM_TYPE_SLIDER = 2,
    CM_TYPE_LIST = 4,
    CM_PASSTHROUGH = 7,
    CM_KEY_ESC = 0x1B,
    CM_EV_RIGHT_RELEASE = 4,
    CM_EV_KEY = 6,
    CM_KEY_UP = -0x48,
    CM_KEY_DOWN = -0x50,
    CM_IN_COMBAT = 1,
    CM_IMAGES = 9,
    CM_PICTURE_CITADEL = 'b',
    CM_EASY_SPEED = 8,
    CM_REVERSE_MAX = 2,
    CM_SAVE_BYTES = 24000,
    CM_JOB_BUF_SIZE = 22000,
    CM_UNPACK_SIZE = 0x36B0
};
_Static_assert(sizeof g_sf3.enemy_ship_images / sizeof g_sf3.enemy_ship_images[0] == CM_IMAGES,
               "6A8E");
_Static_assert(sizeof g_party.crew_positions == BRIDGE_POSITIONS, "14A2");
_Static_assert(sizeof g_party.crew / sizeof g_party.crew[0] == 10, "crew");
_Static_assert((CM_LAYER_DX + 1) * (CM_LAYER_DY + 1) <= CM_SAVE_BYTES, "layer");
_Static_assert(CM_JOB_BUF_SIZE <= CM_SAVE_BYTES, "VIEW JOB's buffer");

// The buttons lose their redraw-on-select bit (flags & FFF7h); CHANGE is drawn as the default
// (state bit 1); the slider's state bit 0 is set while its knob is dragged.
#define CM_BUTTON_FLAGS_KEEP 0xFFF7u
#define CM_DEFAULT_STATE 0x0002u
#define CM_SLIDER_DRAGGING 0x0001u

// A value's low 16 bits as the original's signed word (sf3_menus.c's menus_s16).
static int16_t crewmenu_s16(int32_t v)
{
    uint16_t u = (uint16_t)(uint32_t)v;
    return u < 0x8000u ? (int16_t)u : (int16_t)((int32_t)u - 0x10000);
}

// A byte as the original's signed char.
static int16_t crewmenu_s8(uint8_t v) { return v < 0x80u ? (int16_t)v : (int16_t)(v - 0x100); }

// x + d in 16 bits, as the original's coordinates.
static int16_t crewmenu_at(int16_t x, int32_t d) { return crewmenu_s16((int32_t)x + d); }

// AD-17 (c) (CP_241 F-9): a position outside 0-5, which the original read and wrote past its
// tables with, is FATAL_PORT before the first access (both callers pass 0-5).
static void crewmenu_pos_ok(int16_t pos, const char *fn)
{
    if (pos < 0 || pos >= BRIDGE_POSITIONS) {
        proc_fatal(FATAL_PORT, 0, fn);
    }
}

// --------------------------------------------------------------------- position_holder_name

// TA-1.0.1.8 §4.4, AD-4 (CP_241 F-4): the name of party's officer at bridge position pos, reading
// only party. The position's byte 0: "UNASSIGNED"; else the first of the 10 records whose id, as
// an unsigned word, equals the byte: its name, returned as is (26 bytes, every caller reading at
// most 22); none: "UNASSIGNED". A record of id above 255 never matches. FATAL_PORT
// "position_holder_name" for pos outside 0-5, before the read (AD-17 (c)). The string returned
// for UNASSIGNED is never written (space_internal.h).
// Original: SF3 position_holder_name (OVL12:0000)
char *position_holder_name(PARTY *party, int16_t pos)
{
    SJ_TRACE_FN();
    crewmenu_pos_ok(pos, "position_holder_name");
    uint16_t id = party->crew_positions[pos];
    if (id == 0) {
        return (char *)str_bridge_unassigned;
    }
    for (int i = 0; i < (int)(sizeof party->crew / sizeof party->crew[0]); i++) {
        if ((uint16_t)party->crew[i].id == id) {
            return party->crew[i].name;
        }
    }
    return (char *)str_bridge_unassigned;
}

// ------------------------------------------------------------------- bridge_position_assign

// Row pos of the box: "%-s %-22.22s" of the position's name and its holder in its 100-byte block.
static void bridge_row(char **rows, int16_t pos)
{
    snprintf(rows[pos], CM_ROW_BLOCK, str_bridge_row_fmt, g_position_names[pos],
             position_holder_name(&g_party, pos));
}

// CP_241 F-5: position j vacated: its name copied up to its first space or NUL ("CAPTAIN", "1ST",
// "HELMSMAN", "2nd", "NAVIGATOR", "LOOKOUT"), "The %-s's job is now vacant." in 20h, its THAC0,
// level and id 0, its row rewritten.
static void bridge_vacate(char **rows, int16_t j)
{
    char word[CM_WORD_BUF];
    snprintf(word, sizeof word, "%s", g_position_names[j]);
    char *at = word;
    while (*at != '\0' && *at != ' ') {
        at++;
    }
    *at = '\0';
    char text[CM_TITLE_BUF];
    snprintf(text, sizeof text, str_bridge_job_vacant_fmt, word);
    gui_message_box(text, CM_COLOR, 0, 0);
    g_party.position_thac0[j] = 0;
    g_party.position_level[j] = 0;
    g_party.crew_positions[j] = 0;
    bridge_row(rows, j);
}

// TA-1.0.1.8 §4.6 (CP_241 F-5; GD:RL-1): fills bridge position pos of g_party, rows the box's six
// row blocks. The picker titled "Select %-s" of the position's name; none chosen (-1): nothing.
// Positions 2 and 3 (HELMSMAN, 2nd HELMSMAN) take only class_bits 1 or 20h exactly: else "The
// Helmsman must be a Spellcaster" in 20h and nothing else (a multi-class caster refused). The
// first position j in 0-5 other than pos whose byte equals the member's id (as unsigned words) is
// vacated (bridge_vacate); none: spare_crew - 1 (16-bit), also when pos already had an officer or
// holds this member (the sailor's place not given back: the kept quirk). Then pos takes the
// member's THAC0's low byte, level and id's low byte, and its row is rewritten. A member of id 0
// matches the first other empty position: its box shows and pos stays UNASSIGNED (kept).
// FATAL_PORT "bridge_position_assign" for pos outside 0-5, before the first read (AD-17 (c)).
// Original: SF3 bridge_position_assign (OVL12:0068)
void bridge_position_assign(int16_t pos, char **rows)
{
    SJ_TRACE_FN();
    crewmenu_pos_ok(pos, "bridge_position_assign");
    char title[CM_TITLE_BUF];
    snprintf(title, sizeof title, str_bridge_select_fmt, g_position_names[pos]);
    int16_t i = crew_select(g_party.crew, title, 0);
    if (i == -1) {
        return;
    }
    const CHARACTER *c = &g_party.crew[i];
    if ((pos == CM_HELMSMAN || pos == CM_SECOND_HELMSMAN) && c->class_bits != CM_CLASS_CLERIC &&
        c->class_bits != CM_CLASS_MAGE) {
        gui_message_box(str_bridge_helmsman_caster, CM_COLOR, 0, 0);
        return;
    }
    int16_t j = 0;
    while (j < BRIDGE_POSITIONS &&
           ((uint16_t)g_party.crew_positions[j] != (uint16_t)c->id || j == pos)) {
        j++;
    }
    if (j == BRIDGE_POSITIONS) {
        g_party.spare_crew = crewmenu_s16((int32_t)g_party.spare_crew - 1);
    } else {
        bridge_vacate(rows, j);
    }
    g_party.position_thac0[pos] = (uint8_t)(uint16_t)c->thac0;
    g_party.position_level[pos] = c->level;
    g_party.crew_positions[pos] = (uint8_t)(uint16_t)c->id;
    bridge_row(rows, pos);
}

// ----------------------------------------------------------------------- bridge_crew_screen

// ASSIGN OFFICERS on bridge_crew_screen's stack (D-1): the six row blocks, the list's one mark
// word, the done word, the row the last pass ended on, the scale, the records and controls, the
// frame, the buttons, the layer over g_save_buffer, one event and one result kept across the
// passes (AD-17 (d): zeroed once, which no read can tell from the original's unset words).
typedef struct BridgeBox {
    char *rows[BRIDGE_POSITIONS];
    int16_t mark, done;
    int32_t last; // [DR-1.0.1 #275] a row (CP_275 D-16)
    GUI_SCALE scale;
    GUI_SLIDER slider_rec;
    GUI_LIST list_rec;
    GADGET frame, list, slider;
    GADGET *buttons;
    GFX_LAYER layer;
    INPUT_EVENT ev;
    GUI_RESULT res;
} BridgeBox;

// CP_241 F-6, F-8: the enemy's nine images, each loaded one freed and cleared (in combat at the
// open).
static void bridge_images_free(void)
{
    for (int i = 0; i < CM_IMAGES; i++) {
        if (g_sf3.enemy_ship_images[i] != NULL) {
            mem_free_wrapper(g_sf3.enemy_ship_images[i], NULL);
            g_sf3.enemy_ship_images[i] = NULL;
        }
    }
}

// CP_241 F-8: in combat at the close, the citadel's picture 'b' loads CITADEL into [0]
// (error_exit 1B0h), any other shp<picture>s<0-8> into [0]-[8] (the picture an unsigned byte;
// error_exit 1B8h), through g_sprintf_buf.
static void bridge_images_reload(void)
{
    uint8_t picture = g_world.game.enemy.picture;
    if (picture == CM_PICTURE_CITADEL) {
        g_sf3.enemy_ship_images[0] = msh_load(str_bridge_citadel);
        if (g_sf3.enemy_ship_images[0] == NULL) {
            error_exit(CM_ERR_CITADEL);
        }
        return;
    }
    for (int i = 0; i < CM_IMAGES; i++) {
        snprintf(g_sprintf_buf, sizeof g_sprintf_buf, str_bridge_ship_image_fmt, (int)picture, i);
        g_sf3.enemy_ship_images[i] = msh_load(g_sprintf_buf);
        if (g_sf3.enemy_ship_images[i] == NULL) {
            error_exit(CM_ERR_SHP);
        }
    }
}

// CP_241 F-6: in combat (1) the enemy's images freed; the six "selct Offcr" blocks (NULL:
// error_exit(0B1h)) with their rows; the save buffer pushed, the cursor hidden, the erase stack
// restored (AD-18: emptied); (46h, 1Eh)-(113h, 91h) saved through a layer over g_save_buffer of
// its 24,000 bytes (TA-1.0.1.8 §4.1); (48h, 20h)-(111h, 75h) filled in the face colour, framed
// (dark, light, 1), (46h, 1Eh)-(113h, 77h) marked; the title B9h wide at (4Ah, 23h).
static void bridge_open(BridgeBox *b, const char *title)
{
    if (g_world.dgroup.combat_state == CM_IN_COMBAT) {
        bridge_images_free();
    }
    for (int16_t i = 0; i < BRIDGE_POSITIONS; i++) {
        b->rows[i] = mem_alloc(str_bridge_row_block, CM_ROW_BLOCK);
        if (b->rows[i] == NULL) {
            error_exit(CM_ERR_ROW);
        }
        bridge_row(b->rows, i);
    }
    save_buffer_push();
    mouse_hide();
    drawbuf_erase_restore();
    b->layer.pixels = g_save_buffer;
    b->layer.size = CM_SAVE_BYTES;
    gfx_layer_save(CM_BOX_X, CM_BOX_Y, CM_BOX_X + CM_LAYER_DX, CM_BOX_Y + CM_LAYER_DY, &b->layer);
    b->frame.x = CM_BOX_X + CM_FRAME_D;
    b->frame.y = CM_BOX_Y + CM_FRAME_D;
    b->frame.w = CM_BOX_W + CM_FRAME_DW;
    b->frame.h = CM_BOX_H + CM_FRAME_DH;
    RECT r = {b->frame.x, b->frame.y, crewmenu_at(b->frame.x, b->frame.w - 1),
              crewmenu_at(b->frame.y, b->frame.h - 1)};
    gfx_set_color(g_gui_color_face);
    gfx_fill_rect(&r);
    gui_draw_frame(&b->frame, g_gui_color_dark, g_gui_color_light, 1);
    r.x1 = crewmenu_at(r.x1, -CM_FRAME_D);
    r.y1 = crewmenu_at(r.y1, -CM_FRAME_D);
    r.x2 = crewmenu_at(r.x2, CM_FRAME_D);
    r.y2 = crewmenu_at(r.y2, CM_FRAME_D);
    drawbuf_mark_dirty(&r);
    gui_draw_title(CM_TITLE_W, CM_BOX_X + CM_TITLE_DX, CM_BOX_Y + CM_TITLE_DY, title);
}

// A created button of the box's group, its redraw-on-select bit cleared.
static GADGET *bridge_button(int16_t id, int16_t x, int16_t y, int16_t w, int16_t h, int16_t hotkey,
                             const char *label)
{
    GADGET *g = gui_button_create(id, CM_GROUP_BOX, x, y, w, h, hotkey, label);
    g->flags &= CM_BUTTON_FLAGS_KEEP;
    return g;
}

// CP_241 F-6: the slider record 0-30h, scale page 6 over the six rows; the slider 3EAh at (FEh,
// 2Ch) 0Fh x 31h in the face colour + 2, flags 5 (x + w + 9: beside the list, under the arrows'
// column, as crew_select's); EXIT 14h (4Bh, 64h) 1Eh x 0Fh 'X', CHANGE 15h (90h, 64h) 28h x 0Fh
// 'C' drawn as the default, UP 16h (FDh, 60h) and DOWN 17h (FDh, 6Bh) 0Fh x 7 'U' and 'D' with the
// GUIUP and GUIDOWN images, chained in that order; the list in the normal font at (4Bh, 2Ch) AFh x
// 31h in the face colour, its colours 1Eh, 1, 14h, 4, bar 1Eh, font 1, its marks one word; chained
// list, slider, EXIT.
static void bridge_controls(BridgeBox *b)
{
    b->slider_rec.min = 0;
    b->slider_rec.max = CM_BOX_H - CM_SLIDER_MAX_D;
    b->slider_rec.knob_start = 0;
    b->scale.page = CM_SLIDER_PAGE;
    gui_slider_scale_init(&b->scale, BRIDGE_POSITIONS, &b->slider_rec);
    b->slider.id = CM_ID_SLIDER;
    b->slider.type = CM_TYPE_SLIDER;
    b->slider.x = CM_BOX_X + CM_BOX_W + CM_SLIDER_DX;
    b->slider.y = CM_BOX_Y + CM_CONTROL_DY;
    b->slider.w = CM_SLIDER_W;
    b->slider.color = crewmenu_at(g_gui_color_face, 2);
    b->slider.h = CM_BOX_H - CM_CONTROL_DH;
    b->slider.flags |= CM_SLIDER_FLAGS;
    b->slider.data = &b->slider_rec;

    int16_t row_y = CM_BOX_Y + CM_BOX_H - CM_BUTTON_DY;
    GADGET *exit_button = bridge_button(CM_ID_EXIT, CM_BOX_X + CM_EXIT_DX, row_y, CM_EXIT_W,
                                        CM_BUTTON_H, 'X', str_bridge_exit);
    GADGET *change = bridge_button(CM_ID_CHANGE, CM_BOX_X + CM_CHANGE_DX, row_y, CM_CHANGE_W,
                                   CM_BUTTON_H, 'C', str_bridge_change);
    exit_button->next = change;
    change->state |= CM_DEFAULT_STATE;
    GADGET *up = bridge_button(CM_ID_UP, CM_BOX_X + CM_ARROW_DX, CM_BOX_Y + CM_BOX_H - CM_UP_DY,
                               CM_ARROW_W, CM_ARROW_H, 'U', str_bridge_guiup);
    change->next = up;
    GADGET *down =
        bridge_button(CM_ID_DOWN, CM_BOX_X + CM_ARROW_DX, CM_BOX_Y + CM_BOX_H - CM_DOWN_DY,
                      CM_ARROW_W, CM_ARROW_H, 'D', str_bridge_guidown);
    up->next = down;
    b->buttons = exit_button;

    b->list_rec.color = CM_LIST_COLOR;
    b->list_rec.color_marked = CM_LIST_MARKED;
    b->list_rec.color_current = CM_LIST_CURRENT;
    b->list_rec.color_current_marked = CM_LIST_CURRENT_MARKED;
    b->list_rec.bar_color = CM_LIST_BAR;
    b->list_rec.font = CM_LIST_FONT;
    font_set(g_font_normal);
    b->list_rec.row_height = (int16_t)(g_font->height + 2);
    b->list_rec.top = 0;
    b->list_rec.current = 0;
    b->list_rec.marks = &b->mark;
    b->list_rec.count = BRIDGE_POSITIONS;
    b->list_rec.items = b->rows;
    b->list.id = CM_ID_LIST;
    b->list.type = CM_TYPE_LIST;
    b->list.x = CM_BOX_X + CM_LIST_DX;
    b->list.y = CM_BOX_Y + CM_CONTROL_DY;
    b->list.w = CM_BOX_W;
    b->list.h = CM_BOX_H - CM_CONTROL_DH;
    b->list.flags = 0;
    b->list.color = g_gui_color_face;
    b->list.data = &b->list_rec;
    b->list.next = &b->slider;
    b->slider.next = b->buttons;
}

// CP_241 F-7: CHANGE, or a chosen row (Enter, a double click): the mark the current row, the
// current row's position assigned (bridge_position_assign), the dispatcher reset with the list
// and the list's chain drawn.
static void bridge_choose(BridgeBox *b)
{
    // [DR-1.0.1 #275] The list's 16-bit mark word and bridge_position_assign's 16-bit pos take the
    // row of a 10-row list: lossless (CP_275 D-15 (e), D-16).
    b->mark = (int16_t)b->list_rec.current;
    bridge_position_assign((int16_t)b->list_rec.current, b->rows);
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
    gui_draw_controls(&b->list);
}

// CP_241 F-7: the slider: not dragged, the list follows the knob; dragged, an event (its result
// unread), the slider's handler and the list following until the drag ends, then the dispatcher
// reset with the list.
static void bridge_slider(BridgeBox *b)
{
    if ((b->slider.state & CM_SLIDER_DRAGGING) == 0) {
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
        return;
    }
    while ((b->slider.state & CM_SLIDER_DRAGGING) != 0) {
        (void)input_get(&b->ev);
        (void)gui_slider_handle(&b->slider, &b->res, &b->ev);
        gui_slider_scroll_list(&b->scale, &b->slider_rec, &b->list);
    }
    (void)gui_dispatch(&b->list, NULL, NULL, -1);
}

// CP_241 F-7: the dispatch loop of one pass: DOWN and UP rewrite the event to the Down and Up
// keys (type 6, -50h and -48h) and dispatch it again (the list's, which returns 0: AD-17 (e));
// EXIT done with the mark -1; CHANGE, and the list with a value (Enter, a double click),
// bridge_choose (the list with value 0 nothing); the slider bridge_slider; any other id nothing.
// Each but the arrows ends the loop.
static void bridge_dispatch(BridgeBox *b)
{
    while (gui_dispatch(&b->list, &b->res, &b->ev, b->list.id) != 0) {
        uint16_t id = (uint16_t)b->res.id;
        if (id == CM_ID_DOWN || id == CM_ID_UP) {
            b->ev.type = CM_EV_KEY;
            b->ev.code = (int16_t)(id == CM_ID_DOWN ? CM_KEY_DOWN : CM_KEY_UP);
            continue;
        }
        switch (id) {
        case CM_ID_EXIT:
            b->done = 1;
            b->mark = -1;
            break;
        case CM_ID_CHANGE:
            bridge_choose(b);
            break;
        case CM_ID_LIST:
            if (b->res.value != 0) {
                bridge_choose(b);
            }
            break;
        case CM_ID_SLIDER:
            bridge_slider(b);
            break;
        default:
            break;
        }
        break;
    }
}

// CP_241 F-8: our ship recomputed: ship_crew_update with the World's maneuver penalty (its byte
// signed), EASY (difficulty 0) the maneuver 0; ship_speed_update with the speed penalty (its byte
// unsigned; a draw only for a ship whose party is 0, which ours never is: helms 6, 8, 13 and above
// 13 draw from g_rand), EASY a speed below 8 (signed byte) 8; reverse_speed_max the speed (signed
// byte) up to 2.
static void bridge_ship_update(void)
{
    SHIP *ship = &g_world.game.ship;
    ship_crew_update(&g_world, &g_party, ship, (int16_t)g_world.game.maneuver_penalty);
    if (g_prefs.difficulty == 0) {
        ship->maneuver = 0;
    }
    ship_speed_update(&g_party, ship, (int16_t)g_world.game.speed_penalty, &g_rand);
    if (g_prefs.difficulty == 0 && crewmenu_s8(ship->speed) < CM_EASY_SPEED) {
        ship->speed = CM_EASY_SPEED;
    }
    int16_t speed = crewmenu_s8(ship->speed);
    g_world.dgroup.reverse_speed_max = (int16_t)(speed > CM_REVERSE_MAX ? CM_REVERSE_MAX : speed);
}

// CP_241 F-8: the blocks and the buttons freed, the cursor erased, the dispatcher reset, the
// layer restored, the save buffer popped, (46h, 1Eh)-(113h, 8Ch) marked (5 rows short of the
// layer: kept, nothing of the box lies there), saving 1, the cursor drawn; in combat the enemy's
// images reloaded; our ship recomputed.
static void bridge_close(BridgeBox *b)
{
    for (int i = 0; i < BRIDGE_POSITIONS; i++) {
        mem_free(b->rows[i], NULL);
    }
    gui_controls_free(b->buttons);
    mouse_cursor_erase();
    (void)gui_dispatch(NULL, NULL, NULL, -1);
    gfx_layer_restore(&b->layer);
    save_buffer_pop();
    RECT r = {CM_BOX_X, CM_BOX_Y, CM_BOX_X + CM_LAYER_DX, CM_BOX_Y + CM_MARK_CLOSE_DY};
    drawbuf_mark_dirty(&r);
    g_drawbuf_erase_enabled = 1;
    mouse_cursor_draw();
    if (g_world.dgroup.combat_state == CM_IN_COMBAT) {
        bridge_images_reload();
    }
    bridge_ship_update();
}

// TA-1.0.1.8 §4.1, §4.6 (CP_241 F-6-F-10; D-1, D-2; GD:RL-1, PD-62): ASSIGN OFFICERS, titled
// title; unused is never read. The keyboard to the BIOS (7); the box (bridge_open) and its
// controls (bridge_controls) drawn, the cursor shown, the update ended, the dispatcher reset with
// the list. Once per tick until EXIT, ESC or a right release (those two at once, without the
// pass's update end): the update opened; with an event's code or g_gui_state the dispatch loop
// (bridge_dispatch), then the slider synced to the list when the result was not the slider's and
// the current row moved; the update ended. Then the close (bridge_close) and the keyboard back
// (0). Every change CHANGE made is stored at once, so ESC keeps it. AD-18 (F-10, as the code
// reads): the open empties the erase stack, and the arrows' MSH labels are drawn by C3's
// gui_button_draw_label, which turns saving off first, so the box pushes no save-under record
// whatever saving was at the open and the arrows stay drawn. error_exit B1h (a row block), 1B0h
// (no CITADEL) and 1B8h (a missing SHP image).
// Original: SF3 bridge_crew_screen (OVL12:024E)
void bridge_crew_screen(char *title, int16_t unused)
{
    SJ_TRACE_FN();
    (void)unused;
    (void)kbd_set_passthrough(CM_PASSTHROUGH);
    BridgeBox box;
    memset(&box, 0, sizeof box);
    BridgeBox *b = &box;
    bridge_open(b, title);
    bridge_controls(b);
    gui_draw_controls(&b->list);
    mouse_show();
    screen_update_end();
    (void)gui_dispatch(&b->list, NULL, NULL, -1);

    while (b->done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        int16_t code = 0;
        if (input_get(&b->ev) != 0) {
            code = b->ev.code;
            if (code == CM_KEY_ESC || b->ev.type == CM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's update end
            }
        }
        if (code != 0 || g_gui_state != 0) {
            bridge_dispatch(b);
            if ((uint16_t)b->res.id != CM_ID_SLIDER && b->list_rec.current != b->last) {
                gui_slider_sync(&b->scale, &b->slider, &b->list);
            }
            b->last = b->list_rec.current;
        }
        screen_update_end();
    }
    bridge_close(b);
    (void)kbd_set_passthrough(0);
}

// ---------------------------------------------------------------------------------- crew_menu

// CP_241 F-2 (TA-1.0.1.8 §4.1's sheet rule): VIEW CREWMEMBER. While the picker "Select Character
// to View" gives a member (0-9): the panel redrawn, the member's spell_lock 1 in a fight
// (combat_state not 0, 2 too), else 0; its sheet at (B0h, 17h) with flags 0 and labels in 20h; the
// panel and the menu's buttons redrawn. The next dispatch after the sheet is the picker's reset
// (crew_select), and the picker's -1 leaves to the menu's reset, so no reset is added.
static void crewmenu_view(void)
{
    int16_t i;
    while ((i = crew_select(g_party.crew, str_crew_select_view, 0)) != -1) {
        button_panel_redraw();
        g_party.crew[i].spell_lock = (uint8_t)(g_world.dgroup.combat_state != 0 ? 1 : 0);
        (void)char_sheet_screen(CM_SHEET_X, CM_SHEET_Y, &g_party.crew[i], 0, CM_COLOR);
        button_panel_redraw();
        gui_redraw_buttons(g_panel_last_button->next);
    }
}

// CP_241 F-3: VIEW JOB. No active mission: "DO NOT HAVE A JOB." in 20h. Else the save buffer
// pushed (its 24,000 bytes allocated when NULL: TA-1.0.1.4 AD-8), the unpack ids 0, the unpack
// buffer pointed at g_save_buffer with 22,000 bytes, mission_text_show, the ids 0 again, the
// buffer back with the constant 14,000 bytes, not the size it had (the kept quirk), the save
// buffer popped.
static void crewmenu_job(void)
{
    if (g_world.game.mission.active == 0) {
        gui_message_box(str_no_job, CM_COLOR, 0, 0);
        return;
    }
    save_buffer_push();
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    uint8_t *keep = g_unpack_buf;
    g_unpack_buf = g_save_buffer;
    g_unpack_buf_size = CM_JOB_BUF_SIZE;
    mission_text_show();
    g_unpack_buf_id = 0;
    g_unpack_last_id = 0;
    g_unpack_buf = keep;
    g_unpack_buf_size = CM_UNPACK_SIZE;
    save_buffer_pop();
}

// TA-1.0.1.8 §4.6 (CP_241 F-1-F-3, F-9; D-1, D-2): the panel's CREW menu (sysmenu_run's button 3).
// STAT.BTN (NULL: error_exit(1D5h), which the port's btn_load never gives) chained after the
// panel's last button, the dispatcher reset with the screen's chain, STAT drawn. Once per tick:
// the screen's update opened, the animations with g_prefs.button_anims; ESC or a right release
// leave at once (without the update's end); with an event's code or g_gui_state, a dispatch of
// value 100 (32-bit) gives k = id - STAT's first id (16-bit, unsigned): 0 VIEW CREWMEMBER
// (crewmenu_view), 1 ASSIGN OFFICERS bridge_crew_screen("Select Bridge Crew", 0), 2 ASSIGN CREW
// crew_assign_dialog, 3 VIEW JOB (crewmenu_job), 4 EXIT; any k (above 4: nothing) then resets the
// dispatcher; any other value is another panel button: its id returned, the menu left. Leaving:
// the panel's next NULL, the dispatcher reset, STAT freed, the panel redrawn. Returns that id,
// else 0. FATAL_PORT "crew_menu" for no panel button at the chaining, before the write
// (sysmenu_run refuses it first; nothing clears it later). The event and the result are zeroed
// once (AD-17 (d)).
// Original: SF3 crew_menu (OVL12:0A9C)
int16_t crew_menu(void)
{
    SJ_TRACE_FN();
    GADGET *stat = btn_load(str_stat_btn);
    if (stat == NULL) {
        error_exit(CM_ERR_STAT);
    }
    if (g_panel_last_button == NULL) {
        proc_fatal(FATAL_PORT, 0, "crew_menu");
    }
    g_panel_last_button->next = stat;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_redraw_buttons(stat);
    int16_t done = 0;
    int16_t result = 0;
    INPUT_EVENT ev;
    memset(&ev, 0, sizeof ev);
    GUI_RESULT res;
    memset(&res, 0, sizeof res);
    while (done == 0) {
        do {
            game_poll();
        } while (g_timer_ticked == 0);
        screen_update_begin();
        if (g_prefs.button_anims != 0) {
            gui_update_anims(g_screen_buttons);
        }
        int16_t code = 0;
        if (input_get(&ev) != 0) {
            code = ev.code;
            if (code == CM_KEY_ESC || ev.type == CM_EV_RIGHT_RELEASE) {
                break; // straight to the close, without this pass's update end
            }
        }
        if ((code != 0 || g_gui_state != 0) &&
            gui_dispatch(g_screen_buttons, &res, &ev, stat->id) != 0) {
            if (res.value == CM_GROUP_STAT) {
                switch ((uint16_t)((uint16_t)res.id - (uint16_t)stat->id)) {
                case CM_K_VIEW:
                    crewmenu_view();
                    break;
                case CM_K_OFFICERS:
                    bridge_crew_screen((char *)str_crew_select_bridge, 0);
                    break;
                case CM_K_CREW:
                    crew_assign_dialog();
                    break;
                case CM_K_JOB:
                    crewmenu_job();
                    break;
                case CM_K_EXIT:
                    done = 1;
                    break;
                default:
                    break;
                }
                (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
            } else {
                result = res.id;
                done = 1;
            }
        }
        screen_update_end();
    }
    g_panel_last_button->next = NULL;
    (void)gui_dispatch(g_screen_buttons, NULL, NULL, -1);
    gui_controls_free(stat);
    button_panel_redraw();
    return result;
}

// NOLINTEND(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
