/* Indexed-palette animated pixel sprites (`PIXYSPR1`). */
#ifndef PIXY_SPRITE_H
#define PIXY_SPRITE_H

#include "pixy.h"

#define PIXY_SPRITE_MAGIC "PIXYSPR1"
#define PIXY_SPRITE_HEADER 16
#define PIXY_SPRITE_MAX_DIM 256u
#define PIXY_SPRITE_MAX_FRAMES 256u
#define PIXY_SPRITE_DEFAULT_COLS 24u
#define PIXY_SPRITE_DEFAULT_ROWS 12u

typedef struct {
    uint16_t width;
    uint16_t height;
    uint16_t frame_count;
    uint16_t palette_count;
    const unsigned char *palette;
    const unsigned char *delays;
    const unsigned char *pixels;
} PixyPixelSprite;

bool pixy_sprite_is_pixel(const unsigned char *data, size_t len);
bool pixy_sprite_parse(const unsigned char *data, size_t len, PixyPixelSprite *out);
uint16_t pixy_sprite_delay_ms(const PixyPixelSprite *spr, uint16_t frame);
uint16_t pixy_sprite_frame_at(const PixyPixelSprite *spr, uint64_t elapsed_ms,
                              uint64_t *next_ms_out);
void pixy_sprite_frame_rgba(const PixyPixelSprite *spr, uint16_t frame, unsigned char *rgba);
bool pixy_sprite_render_blocks(const PixyPixelSprite *spr, uint16_t frame, uint16_t cols,
                               uint16_t rows, PixyBuf *out);

#endif /* PIXY_SPRITE_H */
