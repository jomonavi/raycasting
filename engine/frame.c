#include "frame.h"

void frame_draw_pixel(Frame *frame, int x, int y, color_t color) {
    if (frame_fits_screen(frame, x, y)) {
        frame->pixels[(frame->width * y) + x] = color;
    }
}

color_t rgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a) {
    return (uint32_t)((uint32_t)a << 24) | ((uint32_t)b << 16) |
           ((uint32_t)g << 8) | (uint32_t)r;
}

void frame_clear(Frame *frame, color_t color) {
    for (int i = 0; i < (frame->width * frame->height); i ++) {
        frame->pixels[i] = color;
    }
}

void frame_fill_column(Frame *frame, int x, int y0, int y1, color_t color) {
    int start = y0 < y1 ? y0 : y1;
    int end   = y0 < y1 ? y1 : y0;

    if (start < 0) start = 0;
    if (end > frame->height) end = frame->height;
    if (start >= end) return;

    for (int y = start; y < end; y ++) {
        frame_draw_pixel(frame, x, y, color);
    }
}

bool frame_fits_screen(Frame *frame, int x, int y) {
    return x >= 0 && x < frame->width && 
           y >= 0 && y < frame->height;
}
