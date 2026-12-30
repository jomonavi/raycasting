#ifndef FRAME_H
#define FRAME_H

#include <stdint.h>
#include <stdbool.h>

#define RGBA32(r, g, b, a) \
    ((color_t)(((uint32_t)(a) << 24) | ((uint32_t)(b) << 16) | \
               ((uint32_t)(g) << 8) | (uint32_t)(r)))

typedef uint32_t color_t;
typedef struct {
    int width, height;
    color_t *pixels;
} Frame;

color_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a);
color_t color_lerp(color_t a, color_t b, float t);
void frame_clear(Frame *frame, color_t color);
void frame_draw_pixel(Frame *frame, int x, int y, color_t color);
void frame_fill_column(Frame *frame, int x, int y0, int y1, color_t color);
void frame_fill_row(Frame *frame, int y, int x0, int x1, color_t color);
bool frame_fits_screen(Frame *frame, int x, int y);

#endif
