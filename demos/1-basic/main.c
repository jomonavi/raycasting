#include <SDL.h>
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>

#include "camera.h"
#include "frame.h"
#include "map.h"
#include "raycast.h"

#define SCREEN_WIDTH  640
#define SCREEN_HEIGHT 400
#define WINDOW_TITLE  "Raycasting - Demo 1: Basic"

#define MAP_WIDTH  12
#define MAP_HEIGHT 12

#define MOVE_SPEED      3.0f    /* map cells per second */
#define TURN_SPEED      2.0f    /* radians per second */
#define MAX_DELTA_TIME  0.05f   /* clamp dt after a stall */
#define FOV             (60.0f * (PI / 180.0f))

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;
static bool running = false;
static color_t frame_pixels[SCREEN_WIDTH * SCREEN_HEIGHT];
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

static bool initialize_window(Frame *frame);
static void destroy_window(void);
static void process_input(void);
static float update(Uint32 *last_ticks);

int main(void) {
    Map map = { MAP_WIDTH, MAP_HEIGHT, MAP_CELLS };
    Camera camera = {
        .x = 2.5f,
        .y = 5.5f,
        .angle = 0.0f,
        .fov = FOV
    };
    camera_update_vectors(&camera);
    Frame frame = {
        .width = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .pixels = frame_pixels
    };

    const color_t sky_color       = rgba(96, 144, 200, 255);
    const color_t floor_color     = rgba(70, 70, 70, 255);
    const color_t wall_side_0     = rgba(200, 200, 200, 255); /* x-side / vertical line */
    const color_t wall_side_1     = rgba(130, 130, 130, 255); /* y-side / horizontal line */

    const float projection_dist = (SCREEN_WIDTH * 0.5f) / tanf(camera.fov * 0.5f);

    running = initialize_window(&frame);
    Uint32 last_ticks = SDL_GetTicks();

    while (running) {
        float delta_time = update(&last_ticks);
        
        process_input();

        const Uint8 *keys = SDL_GetKeyboardState(NULL);

        float forward_input =
            (keys[SDL_SCANCODE_W] ? 1.0f : 0.0f) -
            (keys[SDL_SCANCODE_S] ? 1.0f : 0.0f);
        float strafe_input =
            (keys[SDL_SCANCODE_D] ? 1.0f : 0.0f) -
            (keys[SDL_SCANCODE_A] ? 1.0f : 0.0f);
        float turn_input =
            (keys[SDL_SCANCODE_RIGHT] ? 1.0f : 0.0f) -
            (keys[SDL_SCANCODE_LEFT] ? 1.0f : 0.0f);

        camera_move(&camera, &map,
                    forward_input * MOVE_SPEED * delta_time,
                    strafe_input * MOVE_SPEED * delta_time);
        camera_rotate(&camera, turn_input * TURN_SPEED * delta_time);

        for (int col = 0; col < frame.width; col ++) {
            float screen_x_coord_for_col = 2.0f * col / frame.width - 1.0f;
            // Vec2 ray_dir = vec2_add(camera.dir, vec2_scale(camera.plane, screen_x_coord_for_col));
            // Hit hit = cast_ray_dda(&map, camera.x, camera.y, ray_dir);
            Hit hit = cast_ray_angle(&map, &camera, col, frame.width);
            float wall_height = projection_dist / hit.perp_dist;
            int center_y = frame.height / 2;
            int wall_top = (int)(center_y - (wall_height / 2.0f));
            int wall_bottom = (int)(center_y + (wall_height / 2.0f));
            color_t wall_color = (hit.side == 0) ? wall_side_0 : wall_side_1;

            frame_fill_column(&frame, col, wall_top, wall_bottom, wall_color);
            frame_fill_column(&frame, col, 0, wall_top, sky_color);
            frame_fill_column(&frame, col, wall_bottom, frame.height, floor_color);
        }

        SDL_UpdateTexture(texture, 
                          NULL, 
                          frame.pixels, 
                          (frame.width * (int)sizeof(color_t)));
        SDL_RenderCopy(renderer, texture, NULL, NULL);
        SDL_RenderPresent(renderer);

    }

    destroy_window();

    return EXIT_SUCCESS;
}

static bool initialize_window(Frame *frame) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "Error initializing SDL.\n");
        return false;
    }

    window = SDL_CreateWindow(
        WINDOW_TITLE,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        frame->width,
        frame->height,
        SDL_WINDOW_RESIZABLE
    );
    if (!window) {
        fprintf(stderr, "Error creating SDL Window.\n");
        return false;
    }

    renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) {
        fprintf(stderr, "Error creating SDL Renderer.\n");
        return false;
    }

    texture = SDL_CreateTexture(renderer,
                                SDL_PIXELFORMAT_RGBA32,
                                SDL_TEXTUREACCESS_STREAMING,
                                frame->width,
                                frame->height);
    if (!texture) {
        fprintf(stderr, "Error creating SDL Texture.\n");
        return false;
    }

    return true;
}

static void destroy_window(void) {
    // free(frame->pixels);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
}

static void process_input(void) {
    SDL_Event event;

    while (SDL_PollEvent(&event)) {
        switch(event.type) {
            case SDL_QUIT: {
                running = false;
                break;
            }
            case SDL_KEYDOWN: {
                if (event.key.keysym.sym == SDLK_ESCAPE)
                    running = false;
                break;
            }
            case SDL_KEYUP: {
                break;
            }
        }
    }
}

static float update(Uint32 *last_ticks) {
    Uint32 now = SDL_GetTicks();
    float delta_time = (now - *last_ticks) / 1000.f;
    *last_ticks = now;

    delta_time = delta_time > MAX_DELTA_TIME ? MAX_DELTA_TIME : delta_time;

    return delta_time;
}
