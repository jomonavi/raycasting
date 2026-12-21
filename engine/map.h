#ifndef MAP_H
#define MAP_H

#include "vec2.h"
#include <stdbool.h>

#define MAP_OUT_OF_BOUNDS (-1)   // map_get() returns this for any cell outside the map

typedef struct {
    int width;
    int height;
    const int *cells;            // flat row-major: cells[y * width + x], 0 = empty, >0 = wall id
} Map;
typedef struct {
    bool hit;
    Vec2 normal;                 /* unit vector pointing out of the wall into free space */
    float penetration;           /* radius - distance to closest wall point */
} CircleContact;

int map_get(const Map *map, int x, int y);
bool map_is_wall(const Map *map, float x, float y);
bool map_is_inbounds(const Map *map, int x, int y);
bool map_circle_overlaps_wall(const Map *map, float x, float y, float radius);
CircleContact map_circle_contact(const Map *map, float x, float y, float radius);

#endif
