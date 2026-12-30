#include <math.h>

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

void frame_fill_row(Frame *frame, int y, int x0, int x1, color_t color) {
    if (y < 0 || y >= frame->height) return;

    int start = x0 < x1 ? x0 : x1;
    int end   = x0 < x1 ? x1 : x0;

    if (start < 0) start = 0;
    if (end > frame->width) end = frame->width;
    if (start >= end) return;

    for (int x = start; x < end; x ++) {
        frame_draw_pixel(frame, x, y, color);
    }
}

bool frame_fits_screen(Frame *frame, int x, int y) {
    return x >= 0 && x < frame->width && 
           y >= 0 && y < frame->height;
}

// linear interpoloation formula to blend 2 colors (fog effect)
color_t color_lerp(color_t a, color_t b, float t) {
    uint8_t a_r = (a >> 0) & 0xFF;
    uint8_t a_g = (a >> 8) & 0xFF;
    uint8_t a_b = (a >> 16) & 0xFF;
    uint8_t a_a = (a >> 24) & 0xFF;

    uint8_t b_r = (b >> 0) & 0xFF;
    uint8_t b_g = (b >> 8) & 0xFF;
    uint8_t b_b = (b >> 16) & 0xFF;
    uint8_t b_a = (b >> 24) & 0xFF;

    float _r = a_r + (b_r - a_r) * t;
    float _g = a_g + (b_g - a_g) * t;
    float _b = a_b + (b_b - a_b) * t;
    float _a = a_a + (b_a - a_a) * t;
    _r = fmax(0, fmin(_r, 255));
    _g = fmax(0, fmin(_g, 255));
    _b = fmax(0, fmin(_b, 255));
    _a = fmax(0, fmin(_a, 255));

    return rgba(_r, _g, _b, _a);
}
