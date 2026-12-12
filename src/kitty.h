/* Kitty graphics protocol detection and native animation encoding. */
#ifndef PIXY_KITTY_H
#define PIXY_KITTY_H

#include "pixy.h"
#include "sprite.h"

bool pixy_kitty_supported(long timeout_ms);
uint32_t pixy_kitty_image_id(const char *pack, const char *name, uint16_t cols, uint16_t rows);
bool pixy_kitty_encode(const PixyPixelSprite *spr, uint32_t image_id, uint16_t cols, uint16_t rows,
                       PixyBuf *out);
bool pixy_kitty_encode_frame(const PixyPixelSprite *spr, uint16_t frame, uint32_t image_id,
                             uint16_t cols, uint16_t rows, PixyBuf *out);

#endif /* PIXY_KITTY_H */
