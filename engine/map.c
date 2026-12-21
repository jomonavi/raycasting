#include <math.h>
#include <stdbool.h>

#include "map.h"
#include "vec2.h"

int map_get(const Map *map, int x, int y) {
    if (!map_is_inbounds(map, x, y)) {
        return MAP_OUT_OF_BOUNDS;
    }
    return map->cells[(y * map->width) + x];
}

bool map_is_wall(const Map *map, float x, float y) {
    return map_get(map, (int)floorf(x), (int)floorf(y)) != 0;
}

bool map_is_inbounds(const Map *map, int x, int y) {
    if ((x < 0 || x >= map->width) || (y < 0 || y >= map->height)) {
        return false;
    }

    return true;
}

bool map_circle_overlaps_wall(const Map *map, float x, float y, float radius) {
    if (radius <= 0) return map_is_wall(map, x, y);

    CircleContact best_contact = map_circle_contact(map, x, y, radius);

    return best_contact.hit;
}

CircleContact map_circle_contact(const Map *map, float x, float y, float radius) {
    CircleContact best = { false, {0, 0}, 0.0f };

    int min_x = (int)floorf(x - radius); 
    int max_x = (int)floorf(x + radius);
    int min_y = (int)floorf(y - radius); 
    int max_y = (int)floorf(y + radius); 
    float radius_sq = radius * radius;
    Vec2 normal;
    float penetration;

    for (int cy = min_y; cy <= max_y; cy ++) {
        for (int cx = min_x; cx <= max_x; cx ++) {
            if (map_get(map, cx, cy) == 0) continue;
            
            // closest point P on the cell square 
            float px = fmaxf(cx, fminf(x, cx + 1));
            float py = fmaxf(cy, fminf(y, cy + 1));

            float dx = x - px;
            float dy = y - py;
            float dist_sqrd = (dx * dx) + (dy * dy);

            if (dist_sqrd >= radius_sq) continue;

            if (dist_sqrd > 0.0f) {
                float dist = sqrtf(dist_sqrd);
                normal = (Vec2){ .x = dx / dist, dy / dist };
                penetration = radius - dist;
            } else {
                // center is inside on on this cell: pick nearest face
                float left   = x - (float)cx;
                float right  = (float)cx + 1.0f - x;
                float top    = y - (float)cy;
                float bottom = (float)cy + 1.0f - y;
                if (left <= right && left <= top && left <= bottom) {
                    normal = (Vec2){ -1.0f, 0.0f};
                    penetration = radius + left;
                } else if (right <= top && right <= bottom) {
                    normal = (Vec2){ 1.0f, 0.0f };
                    penetration = radius + right;
                } else if (top <= bottom) {
                    normal  = (Vec2){ 0.0f, -1.0f };
                    penetration = radius + top;
                } else {
                    normal = (Vec2){ 0.0f, 1.0f };
                    penetration = radius + bottom;
                }
            }

            if (!best.hit || penetration > best.penetration) {
                best = (CircleContact){ true, normal, penetration };
            }
        }
    }

    return best;
}
