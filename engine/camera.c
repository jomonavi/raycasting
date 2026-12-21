#include <math.h>

#include "camera.h"
#include "map.h"
#include "vec2.h"

void camera_rotate(Camera *cam, float delta_angle) {
    if (delta_angle != 0.0f) {
        cam->angle += delta_angle;
        camera_update_vectors(cam);
    }
}

void camera_move(Camera *cam, const Map *map, float forward_step, float strafe_step) {
    float forward_x = cosf(cam->angle) * forward_step;
    float forward_y = sinf(cam->angle) * forward_step;

    float strafe_x = -sinf(cam->angle) * strafe_step;
    float strafe_y = cosf(cam->angle) * strafe_step;

    Vec2 move = { forward_x + strafe_x, forward_y + strafe_y };
    float new_cam_x = cam->x + move.x;
    float new_cam_y = cam->y + move.y;

    if (cam->radius <= 0.0f) {
        if (!map_is_wall(map, new_cam_x, new_cam_y)) {
            cam->x = new_cam_x;
            cam->y = new_cam_y;

        }
        
        return;
    }

    for (int try = 0; try < 4; try ++) {
        new_cam_x = cam->x + move.x;
        new_cam_y = cam->y + move.y;
        CircleContact contact = map_circle_contact(map, new_cam_x, new_cam_y, cam->radius);
        if (!contact.hit) {
            cam->x = new_cam_x;
            cam->y = new_cam_y;

            return;
        }
        float into = vec2_dot(move, contact.normal);
        if (into < 0.0f) {
            move = vec2_add(move, vec2_scale(contact.normal, -into));
        } else {
            break;
        }
    }
}

void camera_update_vectors(Camera *cam) {
    float half_fov_scale = tanf(cam->fov * 0.5f);
    cam->dir  = (Vec2){cosf(cam->angle), sinf(cam->angle)};
    // cam-> plane is perpendicular to dir, so we can just use the math trick
    // of flipping their Xs and Ys. 
    // it is equivalent to:
    // cam->plane = vec2_scale(vec2_rotate(cam->dir, pi/2), tanf(cam->fov * 0.5f))
    cam->plane = (Vec2){ 
        (-cam->dir.y * half_fov_scale),
        (cam->dir.x * half_fov_scale) };
}
