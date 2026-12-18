#include <SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "camera.h"
#include "frame.h"
#include "map.h"
#include "raycast.h"
#include "vec2.h"

#define SCREEN_WIDTH  640
#define SCREEN_HEIGHT 400
#define MAP_WIDTH  12
#define MAP_HEIGHT 12
#define FOV (60.0f * (PI / 180.0f))

#define WARMUP  50
#define FRAMES  500
#define REPEATS 3

static const int MAP_CELLS[MAP_WIDTH * MAP_HEIGHT] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 2, 2, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 3, 3, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

static color_t pixels[SCREEN_WIDTH * SCREEN_HEIGHT];
static color_t column_pixels[SCREEN_WIDTH * SCREEN_HEIGHT];
static volatile uint64_t sink;

static double now_seconds(void) {
    return (double)SDL_GetPerformanceCounter()
         / (double)SDL_GetPerformanceFrequency();
}

static void fill_column_row(color_t *buf, int width, int height,
                            int x, int y0, int y1, color_t color) {
    int start = y0 < y1 ? y0 : y1;
    int end = y0 < y1 ? y1 : y0;
    if (start < 0) start = 0;
    if (end > height) end = height;
    if (start >= end) return;
    for (int y = start; y < end; y++) {
        buf[y * width + x] = color;
    }
}

static void fill_column_col(color_t *buf, int width, int height,
                            int x, int y0, int y1, color_t color) {
    int start = y0 < y1 ? y0 : y1;
    int end = y0 < y1 ? y1 : y0;
    if (start < 0) start = 0;
    if (end > height) end = height;
    if (start >= end) return;
    for (int y = start; y < end; y++) {
        buf[x * height + y] = color;
    }
}

enum { MODE_ANGLE, MODE_DDA, MODE_VEC };

static void render_frame(Frame *frame, const Map *map, const Camera *cam,
                         int mode, float projection_dist,
                         color_t sky, color_t floor,
                         color_t wall0, color_t wall1) {
    for (int col = 0; col < frame->width; col++) {
        Hit hit;
        if (mode == MODE_ANGLE) {
            hit = cast_ray_angle(map, cam, col, frame->width);
        } else {
            float cameraX = 2.0f * col / frame->width - 1.0f;
            Vec2 ray_dir = vec2_add(cam->dir, vec2_scale(cam->plane, cameraX));
            if (mode == MODE_DDA) {
                hit = cast_ray_dda(map, cam->x, cam->y, ray_dir);
            } else {
                hit = cast_ray_vec(map, cam->x, cam->y, ray_dir, cam->dir);
            }
        }

        float wall_height = projection_dist / hit.perp_dist;
        int center_y = frame->height / 2;
        int wall_top = (int)(center_y - wall_height / 2.0f);
        int wall_bottom = (int)(center_y + wall_height / 2.0f);
        color_t wall_color = (hit.side == 0) ? wall0 : wall1;

        frame_fill_column(frame, col, wall_top, wall_bottom, wall_color);
        frame_fill_column(frame, col, 0, wall_top, sky);
        frame_fill_column(frame, col, wall_bottom, frame->height, floor);
    }
}

static void cast_frame(const Map *map, const Camera *cam, int mode, float *out) {
    for (int col = 0; col < SCREEN_WIDTH; col++) {
        Hit hit;
        if (mode == MODE_ANGLE) {
            hit = cast_ray_angle(map, cam, col, SCREEN_WIDTH);
        } else {
            float cameraX = 2.0f * col / (float)SCREEN_WIDTH - 1.0f;
            Vec2 ray_dir = vec2_add(cam->dir, vec2_scale(cam->plane, cameraX));
            if (mode == MODE_DDA) {
                hit = cast_ray_dda(map, cam->x, cam->y, ray_dir);
            } else {
                hit = cast_ray_vec(map, cam->x, cam->y, ray_dir, cam->dir);
            }
        }
        out[col] = hit.perp_dist;
    }
}

static double bench_cast(int mode, const Map *map, const Camera *cam) {
    static float out[SCREEN_WIDTH];
    double best = 1e30;
    for (int r = 0; r < REPEATS; r++) {
        for (int i = 0; i < WARMUP; i++) {
            cast_frame(map, cam, mode, out);
        }
        double start = now_seconds();
        for (int i = 0; i < FRAMES; i++) {
            cast_frame(map, cam, mode, out);
        }
        double elapsed = now_seconds() - start;
        double per_frame = elapsed * 1000.0 / FRAMES;
        if (per_frame < best) best = per_frame;
    }
    uint64_t sum = 0;
    for (int i = 0; i < SCREEN_WIDTH; i++) {
        sum += (uint64_t)(out[i] * 1000000.0f);
    }
    sink ^= sum;
    return best;
}

typedef struct {
    int top;
    int bottom;
    color_t color;
} Span;

static void build_spans(const Map *map, const Camera *cam, float projection_dist,
                        Span *spans, color_t wall0, color_t wall1) {
    for (int col = 0; col < SCREEN_WIDTH; col++) {
        float cameraX = 2.0f * col / (float)SCREEN_WIDTH - 1.0f;
        Vec2 ray_dir = vec2_add(cam->dir, vec2_scale(cam->plane, cameraX));
        Hit hit = cast_ray_dda(map, cam->x, cam->y, ray_dir);
        float wall_height = projection_dist / hit.perp_dist;
        int center_y = SCREEN_HEIGHT / 2;
        spans[col].top = (int)(center_y - wall_height / 2.0f);
        spans[col].bottom = (int)(center_y + wall_height / 2.0f);
        spans[col].color = (hit.side == 0) ? wall0 : wall1;
    }
}

static void render_layout(color_t *buf, const Span *spans,
                          color_t sky, color_t floor, int column_major) {
    for (int col = 0; col < SCREEN_WIDTH; col++) {
        Span s = spans[col];
        if (column_major) {
            fill_column_col(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, 0, s.top, sky);
            fill_column_col(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, s.top, s.bottom, s.color);
            fill_column_col(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, s.bottom, SCREEN_HEIGHT, floor);
        } else {
            fill_column_row(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, 0, s.top, sky);
            fill_column_row(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, s.top, s.bottom, s.color);
            fill_column_row(buf, SCREEN_WIDTH, SCREEN_HEIGHT, col, s.bottom, SCREEN_HEIGHT, floor);
        }
    }
}

static uint64_t checksum(const color_t *buf) {
    uint64_t sum = 0;
    for (int i = 0; i < SCREEN_WIDTH * SCREEN_HEIGHT; i++) {
        sum += buf[i];
    }
    return sum;
}

static double bench_wall(int mode, Frame *frame, const Map *map, const Camera *cam,
                         float projection_dist, color_t sky, color_t floor,
                         color_t wall0, color_t wall1) {
    double best = 1e30;
    for (int r = 0; r < REPEATS; r++) {
        for (int i = 0; i < WARMUP; i++) {
            render_frame(frame, map, cam, mode, projection_dist, sky, floor, wall0, wall1);
        }
        double start = now_seconds();
        for (int i = 0; i < FRAMES; i++) {
            render_frame(frame, map, cam, mode, projection_dist, sky, floor, wall0, wall1);
        }
        double elapsed = now_seconds() - start;
        double per_frame = elapsed * 1000.0 / FRAMES;
        if (per_frame < best) best = per_frame;
    }
    sink ^= checksum(frame->pixels);
    return best;
}

static double bench_layout(int column_major, const Span *spans,
                           color_t sky, color_t floor) {
    color_t *buf = column_major ? column_pixels : pixels;
    double best = 1e30;
    for (int r = 0; r < REPEATS; r++) {
        for (int i = 0; i < WARMUP; i++) {
            render_layout(buf, spans, sky, floor, column_major);
        }
        double start = now_seconds();
        for (int i = 0; i < FRAMES; i++) {
            render_layout(buf, spans, sky, floor, column_major);
        }
        double elapsed = now_seconds() - start;
        double per_frame = elapsed * 1000.0 / FRAMES;
        if (per_frame < best) best = per_frame;
    }
    sink ^= checksum(buf);
    return best;
}

int main(void) {
    if (SDL_Init(SDL_INIT_TIMER) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    Map map = { MAP_WIDTH, MAP_HEIGHT, MAP_CELLS };
    Camera cam = {
        .x = 2.5f,
        .y = 5.5f,
        .angle = 0.0f,
        .fov = FOV
    };
    camera_update_vectors(&cam);

    Frame frame = {
        .width = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .pixels = pixels
    };

    const color_t sky = rgba(96, 144, 200, 255);
    const color_t floor = rgba(70, 70, 70, 255);
    const color_t wall0 = rgba(200, 200, 200, 255);
    const color_t wall1 = rgba(130, 130, 130, 255);
    const float projection_dist = (SCREEN_WIDTH * 0.5f) / tanf(cam.fov * 0.5f);

    printf("Caster only (%d frames, best of %d, ms/frame):\n", FRAMES, REPEATS);
    printf("  cast_ray_angle  %.4f\n", bench_cast(MODE_ANGLE, &map, &cam));
    printf("  cast_ray_dda    %.4f\n", bench_cast(MODE_DDA, &map, &cam));
    printf("  cast_ray_vec    %.4f\n", bench_cast(MODE_VEC, &map, &cam));

    printf("Full frame (%d frames, best of %d, ms/frame):\n", FRAMES, REPEATS);
    printf("  cast_ray_angle  %.4f\n", bench_wall(MODE_ANGLE, &frame, &map, &cam,
                                               projection_dist, sky, floor, wall0, wall1));
    printf("  cast_ray_dda    %.4f\n", bench_wall(MODE_DDA, &frame, &map, &cam,
                                               projection_dist, sky, floor, wall0, wall1));
    printf("  cast_ray_vec    %.4f\n", bench_wall(MODE_VEC, &frame, &map, &cam,
                                               projection_dist, sky, floor, wall0, wall1));

    static Span spans[SCREEN_WIDTH];
    build_spans(&map, &cam, projection_dist, spans, wall0, wall1);

    printf("Frame layout (%d frames, best of %d, ms/frame):\n", FRAMES, REPEATS);
    printf("  row-major       %.4f\n", bench_layout(0, spans, sky, floor));
    printf("  column-major    %.4f\n", bench_layout(1, spans, sky, floor));

    printf("checksum %llu\n", (unsigned long long)sink);
    SDL_Quit();
    return 0;
}
