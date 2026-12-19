#ifndef TEXTURE_H
#define TEXTURE_H

#include "frame.h"

typedef struct { int width, height; color_t *pixels; } Texture;

bool texture_load(Texture *texture, const char *path);
void texture_free(Texture *texture);
void texture_free_loop(Texture *wall_textures, int count);
color_t texture_shade(color_t c, float factor);

#endif
