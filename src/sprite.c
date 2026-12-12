/* Indexed-palette animated pixel sprites (`PIXYSPR1`) and half-block rendering. */
#include "sprite.h"

#include <string.h>

static uint16_t read_u16(const unsigned char *at) {
    return (uint16_t)(((uint16_t)at[0] << 8) | at[1]);
}

bool pixy_sprite_is_pixel(const unsigned char *data, size_t len) {
    return data && len >= PIXY_SPRITE_HEADER && memcmp(data, PIXY_SPRITE_MAGIC, 8) == 0;
}

bool pixy_sprite_parse(const unsigned char *data, size_t len, PixyPixelSprite *out) {
    if (!pixy_sprite_is_pixel(data, len) || !out) return false;
    uint16_t width = read_u16(data + 8);
    uint16_t height = read_u16(data + 10);
    uint16_t frames = read_u16(data + 12);
    uint16_t palette = read_u16(data + 14);
    if (width == 0 || width > PIXY_SPRITE_MAX_DIM || height == 0 || height > PIXY_SPRITE_MAX_DIM ||
        frames == 0 || frames > PIXY_SPRITE_MAX_FRAMES || palette == 0 || palette > 255)
        return false;

    size_t pal_bytes = (size_t)palette * 3u;
    size_t delay_bytes = (size_t)frames * 2u;
    size_t pixel_bytes = (size_t)width * (size_t)height * (size_t)frames;
    size_t total = PIXY_SPRITE_HEADER + pal_bytes + delay_bytes + pixel_bytes;
    if (len < total) return false;

    out->width = width;
    out->height = height;
    out->frame_count = frames;
    out->palette_count = palette;
    out->palette = data + PIXY_SPRITE_HEADER;
    out->delays = out->palette + pal_bytes;
    out->pixels = out->delays + delay_bytes;
    return true;
}

uint16_t pixy_sprite_delay_ms(const PixyPixelSprite *spr, uint16_t frame) {
    if (!spr || frame >= spr->frame_count) return 100;
    uint16_t ms = read_u16(spr->delays + (size_t)frame * 2u);
    return ms < 16 ? 16 : ms;
}

uint16_t pixy_sprite_frame_at(const PixyPixelSprite *spr, uint64_t elapsed_ms,
                              uint64_t *next_ms_out) {
    if (!spr || spr->frame_count <= 1) {
        if (next_ms_out) *next_ms_out = 0;
        return 0;
    }
    uint64_t total = 0;
    for (uint16_t i = 0; i < spr->frame_count; i++) total += pixy_sprite_delay_ms(spr, i);
    if (total == 0) total = 1;
    uint64_t cursor = elapsed_ms % total;
    for (uint16_t i = 0; i < spr->frame_count; i++) {
        uint64_t delay = pixy_sprite_delay_ms(spr, i);
        if (cursor < delay) {
            if (next_ms_out) *next_ms_out = delay - cursor;
            return i;
        }
        cursor -= delay;
    }
    if (next_ms_out) *next_ms_out = pixy_sprite_delay_ms(spr, 0);
    return 0;
}

void pixy_sprite_frame_rgba(const PixyPixelSprite *spr, uint16_t frame, unsigned char *rgba) {
    size_t count = (size_t)spr->width * (size_t)spr->height;
    const unsigned char *src = spr->pixels + (size_t)frame * count;
    for (size_t i = 0; i < count; i++) {
        unsigned char idx = src[i];
        unsigned char *dst = rgba + i * 4u;
        if (idx == 0 || idx > spr->palette_count) {
            dst[0] = 0;
            dst[1] = 0;
            dst[2] = 0;
            dst[3] = 0;
        } else {
            const unsigned char *rgb = spr->palette + (size_t)(idx - 1u) * 3u;
            dst[0] = rgb[0];
            dst[1] = rgb[1];
            dst[2] = rgb[2];
            dst[3] = 255;
        }
    }
}

static unsigned char sample_index(const PixyPixelSprite *spr, const unsigned char *frame,
                                  uint16_t x, uint16_t y, uint16_t dst_w, uint16_t dst_h) {
    uint16_t sx = (uint16_t)(((uint32_t)x * spr->width) / dst_w);
    uint16_t sy = (uint16_t)(((uint32_t)y * spr->height) / dst_h);
    if (sx >= spr->width) sx = (uint16_t)(spr->width - 1u);
    if (sy >= spr->height) sy = (uint16_t)(spr->height - 1u);
    unsigned char idx = frame[(size_t)sy * spr->width + sx];
    return idx <= spr->palette_count ? idx : 0;
}

bool pixy_sprite_render_blocks(const PixyPixelSprite *spr, uint16_t frame, uint16_t cols,
                               uint16_t rows, PixyBuf *out) {
    if (!spr || frame >= spr->frame_count || cols == 0 || rows == 0) return false;
    uint16_t pix_h = (uint16_t)(rows * 2u);
    const unsigned char *pixels =
        spr->pixels + (size_t)frame * (size_t)spr->width * (size_t)spr->height;

    for (uint16_t row = 0; row < rows; row++) {
        if (row && !pixy_buf_add(out, "\n", 1)) return false;
        int cur_fg = -1;
        int cur_bg = -1;
        for (uint16_t col = 0; col < cols; col++) {
            unsigned char top = sample_index(spr, pixels, col, (uint16_t)(row * 2u), cols, pix_h);
            unsigned char bot =
                sample_index(spr, pixels, col, (uint16_t)(row * 2u + 1u), cols, pix_h);
            if (top == 0 && bot == 0) {
                if (cur_fg >= 0 || cur_bg >= 0) {
                    if (!pixy_buf_str(out, "\033[0m")) return false;
                    cur_fg = -1;
                    cur_bg = -1;
                }
                if (!pixy_buf_add(out, " ", 1)) return false;
                continue;
            }
            int want_fg = -1;
            int want_bg = -1;
            const char *glyph = " ";
            if (top != 0 && bot == 0) {
                want_fg = top;
                glyph = "\xE2\x96\x80"; /* ▀ */
            } else if (top == 0 && bot != 0) {
                want_fg = bot;
                glyph = "\xE2\x96\x84"; /* ▄ */
            } else if (top == bot) {
                want_fg = top;
                glyph = "\xE2\x96\x88"; /* █ */
            } else {
                want_fg = top;
                want_bg = bot;
                glyph = "\xE2\x96\x80"; /* ▀ */
            }
            if (want_fg != cur_fg || want_bg != cur_bg) {
                if ((cur_fg >= 0 && want_fg < 0) || (cur_bg >= 0 && want_bg < 0)) {
                    if (!pixy_buf_str(out, "\033[0m")) return false;
                    cur_fg = -1;
                    cur_bg = -1;
                }
                if (want_fg >= 0 && want_fg != cur_fg) {
                    const unsigned char *rgb = spr->palette + (size_t)(want_fg - 1) * 3u;
                    if (!pixy_buf_fmt(out, "\033[38;2;%u;%u;%um", rgb[0], rgb[1], rgb[2]))
                        return false;
                    cur_fg = want_fg;
                }
                if (want_bg >= 0 && want_bg != cur_bg) {
                    const unsigned char *rgb = spr->palette + (size_t)(want_bg - 1) * 3u;
                    if (!pixy_buf_fmt(out, "\033[48;2;%u;%u;%um", rgb[0], rgb[1], rgb[2]))
                        return false;
                    cur_bg = want_bg;
                }
            }
            if (!pixy_buf_str(out, glyph)) return false;
        }
        if (cur_fg >= 0 || cur_bg >= 0) {
            if (!pixy_buf_str(out, "\033[0m")) return false;
        }
    }
    return true;
}
