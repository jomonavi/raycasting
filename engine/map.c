#include <stdbool.h>
#include <math.h>
#include "map.h"

int map_get(const Map *map, int x, int y) {
    if (!map_is_inbounds(map, x, y)) {
        return MAP_OUT_OF_BOUNDS;
    }
    return map->cells[(y * map->width) + x];
}

bool map_is_wall(const Map *map, float x, float y) {
    if (!map_is_inbounds(map, (int)x, (int)y)) {
        return true;
    }

    return map_get(map, (int)x, (int)y) != 0;
}

bool map_is_inbounds(const Map *map, int x, int y) {
    if ((x < 0 || x >= map->width) || (y < 0 || y >= map->height)) {
        return false;
    }

    return true;
}
