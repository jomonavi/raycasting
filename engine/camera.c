#include <math.h>

#include "camera.h"
#include "map.h"

void camera_rotate(Camera *cam, float delta_angle) {
    cam->angle += delta_angle;
}

void camera_move(Camera *cam, const Map *map, float forward_step, float strafe_step) {
    float forward_x = cos(cam->angle) * forward_step;
    float forward_y = sin(cam->angle) * forward_step;

    float strafe_x = -sin(cam->angle) * strafe_step;
    float strafe_y = cos(cam->angle) * strafe_step;

    float new_cam_x = cam->x + forward_x + strafe_x;
    float new_cam_y = cam->y + forward_y + strafe_y;

    if (!map_is_wall(map, new_cam_x, new_cam_y)) {
        cam->x = new_cam_x;
        cam->y = new_cam_y;
    }
}
