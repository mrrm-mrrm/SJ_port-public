// [DR-1.0.1 #34] host's picture: the screen copy, the DAC, the 4:3 rectangle, the present and
// the shots (TA-1.0.1.1 §4.1 Picture, AD-6; TA-1.0.1 AD-13; GD:RL-11; coding plan CP_34 S2).
// Port-only code: the DAC's 6-bit components and wrapping index are the VGA DAC's behind the
// original's video_dac_write (SJ_decomp docs/platform/video.md, Hardware touched), and the 6-to-8
// bit scaling is SJ_decomp tools/dosbox_ctl.py's render_mode13.
#include "host/host.h"
#include "host_internal.h"

#include <string.h>

enum { HOST_SCREEN_W = 320, HOST_SCREEN_H = 200 };

// Both live for the process and start at 0 (black indices, black DAC).
static uint8_t host_screen_copy[HOST_SCREEN_W * HOST_SCREEN_H];
static uint8_t host_dac_copy[256 * 3];
// SDL_PIXELFORMAT_XRGB8888 of each DAC entry, rebuilt per written entry.
static uint32_t host_xrgb[256];
static SDL_Texture *host_texture;
// An SDL call of the refresh failed and was logged; reset by the next refresh that succeeds.
static bool host_refresh_failing;

uint8_t host_dac_rgb8(uint8_t component)
{
    return (uint8_t)(((unsigned)(component & 0x3Fu) * 255u) / 63u);
}

HostRect host_picture_rect(int out_w, int out_h)
{
    // 64-bit, so 4 * out_h cannot overflow.
    int64_t ow = out_w < 0 ? 0 : out_w;
    int64_t oh = out_h < 0 ? 0 : out_h;
    int64_t w;
    int64_t h;
    if (3 * ow <= 4 * oh) {
        w = ow;
        h = 3 * ow / 4;
    } else {
        h = oh;
        w = 4 * oh / 3;
    }
    HostRect rect = {(int)((ow - w) / 2), (int)((oh - h) / 2), (int)w, (int)h};
    return rect;
}

bool host_picture_create(SDL_Renderer *renderer)
{
    host_texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_XRGB8888,
                                     SDL_TEXTUREACCESS_STREAMING, HOST_SCREEN_W, HOST_SCREEN_H);
    if (host_texture == NULL) {
        host_log("host_init: SDL_CreateTexture failed: %s", SDL_GetError());
        return false;
    }
    // SDL3's default is linear; AD-13 samples nearest-neighbour, so nothing is smoothed.
    if (!SDL_SetTextureScaleMode(host_texture, SDL_SCALEMODE_NEAREST)) {
        host_log("host_init: SDL_SetTextureScaleMode failed: %s", SDL_GetError());
        host_picture_destroy();
        return false;
    }
    host_refresh_failing = false;
    return true;
}

void host_picture_destroy(void)
{
    if (host_texture != NULL) {
        SDL_DestroyTexture(host_texture);
        host_texture = NULL;
    }
}

// Logs the first failure of a run of failed refreshes (debug), never one per frame.
static void host_refresh_failed(const char *what)
{
    if (!host_refresh_failing) {
        host_log("host_present: %s failed: %s", what, SDL_GetError());
        host_refresh_failing = true;
    }
}

// [DR-1.0.1 #35] The refresh's drawing, without the present (CP_35 S5): false when nothing was
// drawn.
static bool host_picture_draw(void)
{
    if (host_sdl_renderer == NULL || host_texture == NULL) {
        return false;
    }
    int out_w = 0;
    int out_h = 0;
    if (!SDL_GetCurrentRenderOutputSize(host_sdl_renderer, &out_w, &out_h)) {
        host_refresh_failed("SDL_GetCurrentRenderOutputSize");
        return false;
    }
    HostRect rect = host_picture_rect(out_w, out_h);
    if (rect.w <= 0 || rect.h <= 0) {
        return false; // minimized: the copy is kept and drawn at the next refresh
    }

    void *pixels = NULL;
    int pitch = 0;
    if (!SDL_LockTexture(host_texture, NULL, &pixels, &pitch)) {
        host_refresh_failed("SDL_LockTexture");
        return false;
    }
    for (int y = 0; y < HOST_SCREEN_H; y++) {
        uint32_t *row = (uint32_t *)((uint8_t *)pixels + (size_t)y * (size_t)pitch);
        const uint8_t *src = &host_screen_copy[y * HOST_SCREEN_W];
        for (int x = 0; x < HOST_SCREEN_W; x++) {
            row[x] = host_xrgb[src[x]];
        }
    }
    SDL_UnlockTexture(host_texture);

    SDL_FRect dst = {(float)rect.x, (float)rect.y, (float)rect.w, (float)rect.h};
    if (!SDL_SetRenderDrawColor(host_sdl_renderer, 0, 0, 0, SDL_ALPHA_OPAQUE) ||
        !SDL_RenderClear(host_sdl_renderer) ||
        !SDL_RenderTexture(host_sdl_renderer, host_texture, NULL, &dst)) {
        host_refresh_failed("drawing");
        return false;
    }
    return true;
}

// [DR-1.0.1 #35] Draw, then present (CP_35 S5).
void host_picture_refresh(void)
{
    if (!host_picture_draw()) {
        return;
    }
    if (!SDL_RenderPresent(host_sdl_renderer)) {
        host_refresh_failed("drawing");
        return;
    }
    host_refresh_failing = false;
}

// [DR-1.0.1 #35] SDL_RenderReadPixels is valid only before the present, so the read-back draws
// again (CP_35 S5, D-12).
SDL_Surface *host_picture_read_back(void)
{
    if (!host_picture_draw()) {
        return NULL;
    }
    SDL_Surface *read = SDL_RenderReadPixels(host_sdl_renderer, NULL);
    SDL_Surface *rgb = NULL;
    if (read == NULL) {
        host_log("host_picture_read_back: SDL_RenderReadPixels failed: %s", SDL_GetError());
    } else {
        rgb = SDL_ConvertSurface(read, SDL_PIXELFORMAT_RGB24);
        if (rgb == NULL) {
            host_log("host_picture_read_back: SDL_ConvertSurface failed: %s", SDL_GetError());
        }
        SDL_DestroySurface(read);
    }
    if (SDL_RenderPresent(host_sdl_renderer)) {
        host_refresh_failing = false;
    } else {
        host_refresh_failed("drawing");
    }
    return rgb;
}

void host_present(const uint8_t screen[64000])
{
    // memmove: a caller may pass host_screen() itself. (The analyzer asks for Annex K's memmove_s,
    // which is not portable C: TA-1.0.1 AD-24.)
    // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.DeprecatedOrUnsafeBufferHandling)
    memmove(host_screen_copy, screen, sizeof host_screen_copy);
    host_picture_refresh();
}

void host_set_dac(int first, int count, const uint8_t *rgb6)
{
    if (count <= 0 || rgb6 == NULL) {
        return;
    }
    // D-2: the VGA DAC keeps 6 bits per component and its index wraps at 256, so no write leaves
    // the table.
    for (int i = 0; i < count; i++) {
        unsigned entry = ((unsigned)first + (unsigned)i) & 0xFFu;
        const uint8_t *src = &rgb6[(size_t)i * 3];
        uint8_t *dac = &host_dac_copy[entry * 3];
        dac[0] = (uint8_t)(src[0] & 0x3Fu);
        dac[1] = (uint8_t)(src[1] & 0x3Fu);
        dac[2] = (uint8_t)(src[2] & 0x3Fu);
        host_xrgb[entry] = ((uint32_t)host_dac_rgb8(dac[0]) << 16) |
                           ((uint32_t)host_dac_rgb8(dac[1]) << 8) | host_dac_rgb8(dac[2]);
    }
    host_picture_refresh();
}

const uint8_t *host_screen(void) { return host_screen_copy; }

const uint8_t *host_dac(void) { return host_dac_copy; }

bool host_save_shot(const char *png_path)
{
    // D-3: SDL 3.4.18's SDL_SavePNG writes a palette PNG or 8-bit RGBA, never RGB alone; every
    // pixel's RGB is render_mode13's and its alpha FFh.
    SDL_Surface *surface = SDL_CreateSurface(HOST_SCREEN_W, HOST_SCREEN_H, SDL_PIXELFORMAT_RGBA32);
    if (surface == NULL) {
        host_log("host_save_shot: SDL_CreateSurface failed: %s", SDL_GetError());
        return false;
    }
    for (int y = 0; y < HOST_SCREEN_H; y++) {
        uint8_t *row = (uint8_t *)surface->pixels + (size_t)y * (size_t)surface->pitch;
        const uint8_t *src = &host_screen_copy[y * HOST_SCREEN_W];
        for (int x = 0; x < HOST_SCREEN_W; x++) {
            const uint8_t *dac = &host_dac_copy[src[x] * 3];
            row[x * 4 + 0] = host_dac_rgb8(dac[0]);
            row[x * 4 + 1] = host_dac_rgb8(dac[1]);
            row[x * 4 + 2] = host_dac_rgb8(dac[2]);
            row[x * 4 + 3] = 0xFF;
        }
    }
    bool saved = SDL_SavePNG(surface, png_path);
    if (!saved) {
        host_log("host_save_shot: SDL_SavePNG(%s) failed: %s", png_path != NULL ? png_path : "?",
                 SDL_GetError());
    }
    SDL_DestroySurface(surface);
    return saved;
}
