#include <stdlib.h>

#include "upng.h"
#include "texture.h"

bool texture_load(Texture *texture, const char *path) {
    upng_t *u = upng_new_from_file(path);
    if (!u) return false;

    upng_decode(u);
    if (upng_get_error(u) != UPNG_EOK ||
        upng_get_format(u) != UPNG_RGBA8) {
        upng_free(u);
        return false;
    }

    int w = (int)upng_get_width(u);
    int h = (int)upng_get_height(u);
    const unsigned char *src = upng_get_buffer(u);
    color_t *pixels = malloc((size_t)w * (size_t)h * sizeof(color_t));
    if (!pixels) {
        upng_free(u);
        return false;
    }

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const unsigned char *p = src + ((size_t)y * w + x) * 4;
            pixels[x * h + y] = (color_t)p[0]
                | ((color_t)p[1] << 8)
                | ((color_t)p[2] << 16)
                | ((color_t)p[3] << 24);
        }
    }
    
    upng_free(u);

    texture->width = w;
    texture->height = h;
    texture->pixels = pixels;

    return true;
}
void texture_free(Texture *texture) {
    free(texture->pixels);
    texture->pixels = NULL;
}
