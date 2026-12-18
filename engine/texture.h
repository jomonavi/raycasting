#ifndef TEXTURE_H
#define TEXTURE_H

#include "frame.h"

typedef struct { int width, height; color_t *pixels; } Texture;

bool texture_load(Texture *texture, const char *path);
void texture_free(Texture *texture);

#endif
