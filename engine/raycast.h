#ifndef RAYCAST_H
#define RAYCAST_H

#include <stdbool.h>

#include "map.h"
#include "camera.h"
#include "vec2.h"

#define PI 3.14159265
#define TWO_PI 6.28318530

typedef struct {
    float perp_dist; // perpendcular (fisheye-corrected) distance in map units
    int map_x;       // grid cell x that was hit
    int map_y;       // grid cell y that was hit
    int side;        // 0 = vertical grid line (x-side), 1 = horizontal grid line (y-side)
    int wall_id;     // map cell value (>0 for a wall, or MAP_OUT_OF_BOUNDS if ray left the map)
    float wall_x;    // fractional hit offset along the wall in [0.0, 1.0)
} Hit;

Hit cast_ray_angle(const Map *map, const Camera *cam, int col, int screen_width);
Hit cast_ray_dda(const Map *map, float pos_x, float pos_y, Vec2 ray_dir);
Hit cast_ray_vec(const Map *map, float pos_x, float pos_y, Vec2 ray_dir, Vec2 dir);
float distance_between_points(float x1, float y1, float x2, float y2);
float normalize_angle(float angle);
bool is_ray_facing_down(float angle);
bool is_ray_facing_up(float angle);
bool is_ray_facing_right(float angle);
bool is_ray_facing_left(float angle);

#endif
