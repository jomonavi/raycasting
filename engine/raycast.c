#include <float.h>
#include <math.h>

#include "map.h"
#include "raycast.h"

Hit cast_ray_angle(const Map *map, const Camera *cam, int col, int screen_width) {
    float x_intercept, y_intercept;
    float x_step, y_step;
    Hit hit;

    int hor_cell_x = 0, hor_cell_y = 0, ver_cell_x = 0, ver_cell_y = 0;
    float cam_angle = normalize_angle(cam->angle);
    float projection_dist = (screen_width * 0.5f) / tanf(cam->fov * 0.5f);
    float ray_angle = normalize_angle(
        cam_angle + atan2f((float)col - (screen_width * 0.5f), projection_dist)
    );
    float ray_dir_x = cosf(ray_angle);
    float ray_dir_y = sinf(ray_angle);
    bool search_horizontal = fabsf(ray_dir_y) > 1e-6f;
    bool search_vertical   = fabsf(ray_dir_x) > 1e-6f;

    ///////////////////////////////////////////
    // HORIZONTAL RAY-GRID INTERSECTION CODE
    ///////////////////////////////////////////

    // find the x and y coordinates of closest horizontal grid intersection
    y_intercept = floorf(cam->y) + (is_ray_facing_down(ray_angle) ? 1.0f : 0);
    x_intercept = cam->x + (y_intercept - cam->y) / tanf(ray_angle);

    // calculate the increment x_step and y_step
    y_step = 1.0f * (is_ray_facing_up(ray_angle) ? -1 : 1);
    x_step = 1.0f / tanf(ray_angle);
    x_step *= (is_ray_facing_left(ray_angle) && x_step > 0) ? -1 : 1;
    x_step *= (is_ray_facing_right(ray_angle) && x_step < 0) ? -1 : 1;

    float next_hor_touch_x = x_intercept;
    float next_hor_touch_y = y_intercept;
    float hor_wall_hit_x = 0;
    float hor_wall_hit_y = 0;
    bool found_hor_wall_hit = false;

    // increment x_step and y_step until we find a wall.
    while (search_horizontal) {
        float x_to_check = next_hor_touch_x;
        float y_to_check = next_hor_touch_y + (is_ray_facing_up(ray_angle) ? -1 : 0);

        if (map_is_wall(map, x_to_check, y_to_check)) {
            hor_wall_hit_x = next_hor_touch_x;
            hor_wall_hit_y = next_hor_touch_y;
            found_hor_wall_hit = true;
            hor_cell_x = (int)floorf(x_to_check);
            hor_cell_y = (int)floorf(y_to_check);
            break;
        } else {
            next_hor_touch_x += x_step;
            next_hor_touch_y += y_step;
        }
    }

    ///////////////////////////////////////////
    // VERTICAL RAY-GRID INTERSECTION CODE
    ///////////////////////////////////////////

    // find the x and y coordinates of closest vertical grid intersection
    x_intercept = floorf(cam->x) + (is_ray_facing_right(ray_angle) ? 1.0f : 0);
    y_intercept = cam->y + (x_intercept - cam->x) * tanf(ray_angle);

    // calculate the increment x_step and y_step
    x_step = 1.0f * (is_ray_facing_left(ray_angle) ? -1 : 1);
    y_step = 1.0f * tanf(ray_angle);
    y_step *= (is_ray_facing_up(ray_angle) && y_step > 0 ? -1 : 1);
    y_step *= (is_ray_facing_down(ray_angle) && y_step < 0 ? -1 : 1);


    float next_ver_touch_x = x_intercept;
    float next_ver_touch_y = y_intercept;
    float ver_wall_hit_x = 0;
    float ver_wall_hit_y = 0;
    bool found_ver_wall_hit = false;

    while (search_vertical) {
        float x_to_check = next_ver_touch_x + (is_ray_facing_left(ray_angle) ? -1 : 0);
        float y_to_check = next_ver_touch_y;

        if (map_is_wall(map, x_to_check, y_to_check)) {
            ver_wall_hit_x = next_ver_touch_x;
            ver_wall_hit_y = next_ver_touch_y;
            found_ver_wall_hit = true;
            ver_cell_x = (int)floorf(x_to_check);
            ver_cell_y = (int)floorf(y_to_check);
            break;
        } else {
            next_ver_touch_x += x_step;
            next_ver_touch_y += y_step;
        }
    }

    float hor_hit_distance = found_hor_wall_hit 
        ? distance_between_points(cam->x, cam->y, hor_wall_hit_x, hor_wall_hit_y)
        : FLT_MAX;
    float ver_hit_distance = found_ver_wall_hit 
        ? distance_between_points(cam->x, cam->y, ver_wall_hit_x, ver_wall_hit_y)
        : FLT_MAX;

    if (ver_hit_distance < hor_hit_distance) {
        hit.perp_dist = ver_hit_distance * cosf(ray_angle - cam->angle);
        hit.map_x = ver_cell_x;
        hit.map_y = ver_cell_y;
        hit.wall_id = map_get(map, hit.map_x, hit.map_y);
        hit.wall_x = ver_wall_hit_y - floorf(ver_wall_hit_y);
        hit.side = 0;
    } else {
        hit.perp_dist = hor_hit_distance * cosf(ray_angle - cam->angle);
        hit.map_x = hor_cell_x;
        hit.map_y = hor_cell_y;
        hit.wall_id = map_get(map, hit.map_x, hit.map_y);
        hit.wall_x = hor_wall_hit_x - floorf(hor_wall_hit_x);
        hit.side = 1;
    }

    return hit;
}

float normalize_angle(float angle) {
    angle = fmodf(angle, TWO_PI);
    if (angle < 0.0f) {
        angle += TWO_PI;
    }
    return angle;
}

float distance_between_points(float x1, float y1, float x2, float y2) {
    return sqrt((x2 - x1) * (x2 - x1) + (y2 - y1) * (y2 - y1));
}

bool is_ray_facing_down(float angle) {
    return angle > 0 && angle < PI; 
}

bool is_ray_facing_up(float angle) {
    return !is_ray_facing_down(angle);
}

bool is_ray_facing_right(float angle) {
    return angle < 0.5 * PI || angle > 1.5 * PI;
}

bool is_ray_facing_left(float angle) {
    return !is_ray_facing_right(angle);
}
