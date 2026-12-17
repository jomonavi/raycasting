#include <math.h>

#include "vec2.h"

Vec2 vec2_add(Vec2 a, Vec2 b) {
    return (Vec2){(a.x + b.x), (a.y + b.y)};
}

Vec2 vec2_scale(Vec2 v, float s) {
    return (Vec2){(v.x * s), (v.y * s)};
}

Vec2 vec2_rotate(Vec2 v, float angle) {
    float c = cosf(angle);
    float s = sinf(angle);

    float x = (v.x * c) - (v.y * s);
    float y = (v.x * s) + (v.y * c);

    return (Vec2){x, y};
}

float vec2_dot(Vec2 a, Vec2 b) {
    return (a.x * b.x) + (a.y * b.y);
}

float vec2_cross(Vec2 a, Vec2 b) {
    return (a.x * b.y) - (a.y * b.x);
}
