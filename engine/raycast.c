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

Hit cast_ray_dda(const Map *map, float pos_x, float pos_y, Vec2 ray_dir) {
    Hit hit;
    int map_x = (int)floorf(pos_x);
    int map_y = (int)floorf(pos_y);

    float delta_dist_x = (ray_dir.x == 0.0f) ? INFINITY : fabsf(1.0f / ray_dir.x);
    float delta_dist_y = (ray_dir.y == 0.0f) ? INFINITY : fabsf(1.0f / ray_dir.y);

    int step_x,step_y;
    float side_dist_x, side_dist_y;

    if (ray_dir.x > 0.0f) {
        step_x = 1;
        side_dist_x = (map_x + 1.0f - pos_x) * delta_dist_x;
    } else if (ray_dir.x < 0.0f) {
        step_x = -1;
        side_dist_x = (pos_x - map_x) * delta_dist_x;
    } else {
        step_x = 0;
        side_dist_x = INFINITY;
    }

    if (ray_dir.y > 0.0f) {
        step_y = 1;
        side_dist_y = (map_y + 1.0f - pos_y) * delta_dist_y;
    } else if (ray_dir.y < 0.0f) {
        step_y = -1;
        side_dist_y = (pos_y - map_y) * delta_dist_y;
    } else {
        step_y = 0;
        side_dist_y = INFINITY;
    }

    int side = 0;
    while (true) {
        if (side_dist_x < side_dist_y) {
            side_dist_x += delta_dist_x;
            map_x += step_x;
            side = 0;
        } else {
            side_dist_y += delta_dist_y;
            map_y += step_y;
            side = 1;
        }

        int wall_id = map_get(map, map_x, map_y);
        if (wall_id != 0) {
            float t = (side == 0) 
                ? side_dist_x - delta_dist_x
                : side_dist_y - delta_dist_y;

            hit.perp_dist = t;
            hit.map_x = map_x;
            hit.map_y = map_y;
            hit.side = side;
            hit.wall_id = wall_id;

            if (side == 0) {
                float hit_y = pos_y + ray_dir.y * t;
                hit.wall_x = hit_y - floorf(hit_y);
            } else {
                float hit_x = pos_x + ray_dir.x * t;
                hit.wall_x = hit_x - floorf(hit_x);
            }
            break;
        }
    }

    return hit;
}

Hit cast_ray_vec(const Map *map, float pos_x, float pos_y, Vec2 ray_dir, Vec2 dir) {
    Hit hit;
    bool found_hor = false, found_ver = false;
    bool search_hor = fabsf(ray_dir.y) > 1e-6f;
    bool search_ver = fabsf(ray_dir.x) > 1e-6f;

    float hor_x = 0, hor_y = 0, ver_x = 0, ver_y = 0;
    int hor_cell_x = 0, hor_cell_y = 0, ver_cell_x = 0, ver_cell_y = 0;

    if (search_hor) {
        float next_y = floorf(pos_y) + (ray_dir.y > 0.0f ? 1.0f : 0.0f);
        float next_x = pos_x + (next_y - pos_y) * (ray_dir.x / ray_dir.y);
        float x_step = ray_dir.x / fabsf(ray_dir.y);
        float y_step = ray_dir.y > 0.0f ? 1.0f : -1.0f;

        for (;;) {
            int cx = (int)floorf(next_x);
            int cy = (int)floorf(next_y) + (ray_dir.y < 0.0f ? -1 : 0);
            if (map_get(map, cx, cy) != 0) {
                hor_x = next_x;
                hor_y = next_y;
                hor_cell_x = cx;
                hor_cell_y = cy;
                found_hor = true;
                break;
            }
            next_x += x_step;
            next_y += y_step;
        }
    }

    if (search_ver) {
        float next_x = floorf(pos_x) + (ray_dir.x > 0.0f ? 1.0f : 0.0f);
        float next_y = pos_y + (next_x - pos_x) * (ray_dir.y / ray_dir.x);
        float x_step = ray_dir.x > 0.0f ? 1.0f : -1.0f;
        float y_step = ray_dir.y / fabsf(ray_dir.x);

        for (;;) {
            int cx = (int)floorf(next_x) + (ray_dir.x < 0.0f ? -1 : 0);
            int cy = (int)floorf(next_y);
            if (map_get(map, cx, cy) != 0) {
                ver_x = next_x;
                ver_y = next_y;
                ver_cell_x = cx;
                ver_cell_y = cy;
                found_ver = true;
                break;
            }
            next_x += x_step;
            next_y += y_step;
        }
    }

    float hor_dist = found_hor
        ? distance_between_points(pos_x, pos_y, hor_x, hor_y)
        : FLT_MAX;
    float ver_dist = found_ver
        ? distance_between_points(pos_x, pos_y, ver_x, ver_y)
        : FLT_MAX;

    float hit_x, hit_y;
    if (ver_dist < hor_dist) {
        hit.perp_dist = ver_dist;
        hit.map_x = ver_cell_x;
        hit.map_y = ver_cell_y;
        hit.side = 0;
        hit_x = ver_x;
        hit_y = ver_y;
    } else {
        hit.perp_dist = hor_dist;
        hit.map_x = hor_cell_x;
        hit.map_y = hor_cell_y;
        hit.side = 1;
        hit_x = hor_x;
        hit_y = hor_y;
    }

    hit.wall_id = map_get(map, hit.map_x, hit.map_y);
    hit.wall_x = (hit.side == 0) ? hit_y - floorf(hit_y) : hit_x - floorf(hit_x);

    float ray_len = sqrtf(vec2_dot(ray_dir, ray_dir));
    float dir_len = sqrtf(vec2_dot(dir, dir));
    float cos_angle = vec2_dot(ray_dir, dir) / (ray_len * dir_len);
    hit.perp_dist *= cos_angle;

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
