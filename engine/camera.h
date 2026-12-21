#ifndef CAMERA_H
#define CAMERA_H

#include "map.h"
#include "vec2.h"

typedef struct {
    float x, y;
    float angle;
    float fov;
    float radius;
    Vec2 dir;
    Vec2 plane;
} Camera;

void camera_rotate(Camera *cam, float delta_angle);
void camera_move(Camera *cam, const Map *map, float forward_step, float strafe_step);
void camera_update_vectors(Camera *cam);

#endif
