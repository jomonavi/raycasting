#ifndef VEC2_H
#define VEC2_H

typedef struct { float x, y; } Vec2;

Vec2 vec2_add(Vec2 a, Vec2 b);
Vec2 vec2_scale(Vec2 v, float s);
Vec2 vec2_rotate(Vec2 v, float angle);
float vec2_dot(Vec2 a, Vec2 b);
float vec2_cross(Vec2 a, Vec2 b);

#endif
