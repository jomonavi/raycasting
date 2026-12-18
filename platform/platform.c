#include <stdio.h>
#include <string.h>

#include "platform.h"

#define MAX_DELTA_TIME 0.05f

static SDL_Window *window = NULL;
static SDL_Renderer *renderer = NULL;
static SDL_Texture *texture = NULL;
static bool quit_requested = false;
static Uint32 last_ticks = 0;
static Uint8 keys_current[SDL_NUM_SCANCODES];
static Uint8 keys_previous[SDL_NUM_SCANCODES];

bool platform_init(const char *title, int width, int height) {
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "Error initializing SDL: %s\n", SDL_GetError());
        return false;
    }

    window = SDL_CreateWindow(
        title,
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        width,
        height,
        SDL_WINDOW_RESIZABLE
    );
    if (!window) {
        fprintf(stderr, "Error creating SDL Window: %s\n", SDL_GetError());
        platform_shutdown();
        return false;
    }

    renderer = SDL_CreateRenderer(window, -1, 0);
    if (!renderer) {
        fprintf(stderr, "Error creating SDL Renderer: %s\n", SDL_GetError());
        platform_shutdown();
        return false;
    }

    texture = SDL_CreateTexture(
        renderer,
        SDL_PIXELFORMAT_RGBA32,
        SDL_TEXTUREACCESS_STREAMING,
        width,
        height
    );
    if (!texture) {
        fprintf(stderr, "Error creating SDL Texture: %s\n", SDL_GetError());
        platform_shutdown();
        return false;
    }

    quit_requested = false;
    memset(keys_current, 0, sizeof(keys_current));
    memset(keys_previous, 0, sizeof(keys_previous));
    last_ticks = SDL_GetTicks();
    return true;
}

void platform_shutdown(void) {
    if (texture) SDL_DestroyTexture(texture);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    texture = NULL;
    renderer = NULL;
    window = NULL;
    SDL_Quit();
}

void platform_poll_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            quit_requested = true;
        } else if (event.type == SDL_KEYDOWN &&
                   event.key.keysym.sym == SDLK_ESCAPE) {
            quit_requested = true;
        }
    }

    memcpy(keys_previous, keys_current, sizeof(keys_current));
    const Uint8 *keys = SDL_GetKeyboardState(NULL);
    memcpy(keys_current, keys, sizeof(keys_current));
}

bool platform_should_quit(void) {
    return quit_requested;
}

bool platform_key_down(SDL_Scancode key) {
    return keys_current[key] != 0;
}

bool platform_key_pressed(SDL_Scancode key) {
    return keys_current[key] != 0 && keys_previous[key] == 0;
}

float platform_delta_time(void) {
    Uint32 now = SDL_GetTicks();
    float delta_time = (now - last_ticks) / 1000.0f;
    last_ticks = now;

    if (delta_time > MAX_DELTA_TIME) {
        delta_time = MAX_DELTA_TIME;
    }
    return delta_time;
}

void platform_present(const Frame *frame) {
    SDL_UpdateTexture(
        texture,
        NULL,
        frame->pixels,
        frame->width * (int)sizeof(color_t)
    );
    SDL_RenderCopy(renderer, texture, NULL, NULL);
    SDL_RenderPresent(renderer);
}
