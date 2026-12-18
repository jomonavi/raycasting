#ifndef PLATFORM_H
#define PLATFORM_H

#include <stdbool.h>
#include <SDL.h>

#include "frame.h"

bool  platform_init(const char *title, int width, int height);
void  platform_shutdown(void);
void  platform_poll_events(void);
bool  platform_should_quit(void);
bool  platform_key_down(SDL_Scancode key);
bool  platform_key_pressed(SDL_Scancode key);
float platform_delta_time(void);
void  platform_present(const Frame *frame);

#endif
