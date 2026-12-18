#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>

#include "camera.h"
#include "frame.h"
#include "map.h"
#include "platform.h"
#include "raycast.h"

#define SCREEN_WIDTH  640
#define SCREEN_HEIGHT 400
#define WINDOW_TITLE  "Raycasting - Demo 1: Basic"

#define MAP_WIDTH  12
#define MAP_HEIGHT 12

#define MOVE_SPEED      3.0f    /* map cells per second */
#define TURN_SPEED      2.0f    /* radians per second */
#define FOV             (60.0f * (PI / 180.0f))
enum RaycastMode { RAYCAST_ANGLE, RAYCAST_DDA, RAYCAST_VEC };

static int raycasting_mode = RAYCAST_DDA;
static color_t frame_pixels[SCREEN_WIDTH * SCREEN_HEIGHT];
static const int MAP_CELLS[MAP_WIDTH * MAP_HEIGHT] = {
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 2, 2, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 3, 3, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
};

static bool hits_match(Hit a, Hit b);
static void verify_raycasters(const Map *map, const Camera *cam, const Frame *frame);

int main(void) {
    Map map = { MAP_WIDTH, MAP_HEIGHT, MAP_CELLS };
    Camera camera = {
        .x = 2.5f,
        .y = 5.5f,
        .angle = 0.0f,
        .fov = FOV
    };
    camera_update_vectors(&camera);
    Frame frame = {
        .width = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .pixels = frame_pixels
    };

    verify_raycasters(&map, &camera, &frame);

    const color_t sky_color       = rgba(96, 144, 200, 255);
    const color_t floor_color     = rgba(70, 70, 70, 255);
    const color_t wall_side_0     = rgba(200, 200, 200, 255); /* x-side / vertical line */
    const color_t wall_side_1     = rgba(130, 130, 130, 255); /* y-side / horizontal line */

    const float projection_dist = (SCREEN_WIDTH * 0.5f) / tanf(camera.fov * 0.5f);

    if (!platform_init(WINDOW_TITLE, SCREEN_WIDTH, SCREEN_HEIGHT)) {
        return EXIT_FAILURE;
    }

    while (!platform_should_quit()) {
        platform_poll_events();
        float delta_time = platform_delta_time();

        if (platform_key_pressed(SDL_SCANCODE_T)) {
            raycasting_mode = (raycasting_mode + 1) % 3;
            const char *name = raycasting_mode == RAYCAST_ANGLE ? "angle" :
                               raycasting_mode == RAYCAST_DDA ? "dda" : "vec";
            fprintf(stderr, "Raycast mode: %s\n", name);
        }

        float forward_input =
            (platform_key_down(SDL_SCANCODE_W) ? 1.0f : 0.0f) -
            (platform_key_down(SDL_SCANCODE_S) ? 1.0f : 0.0f);
        float strafe_input =
            (platform_key_down(SDL_SCANCODE_D) ? 1.0f : 0.0f) -
            (platform_key_down(SDL_SCANCODE_A) ? 1.0f : 0.0f);
        float turn_input =
            (platform_key_down(SDL_SCANCODE_RIGHT) ? 1.0f : 0.0f) -
            (platform_key_down(SDL_SCANCODE_LEFT) ? 1.0f : 0.0f);

        camera_move(&camera, &map,
                    forward_input * MOVE_SPEED * delta_time,
                    strafe_input * MOVE_SPEED * delta_time);
        camera_rotate(&camera, turn_input * TURN_SPEED * delta_time);

        for (int col = 0; col < frame.width; col ++) {
            float screen_x_coord_for_col = 2.0f * col / frame.width - 1.0f;
            Vec2 ray_dir = vec2_add(camera.dir, vec2_scale(camera.plane, screen_x_coord_for_col));
            // Hit hit = cast_ray_dda(&map, camera.x, camera.y, ray_dir);
            // Hit hit = cast_ray_angle(&map, &camera, col, frame.width);
            Hit hit;
            switch (raycasting_mode) {
                case RAYCAST_ANGLE:
                    hit = cast_ray_angle(&map, &camera, col, frame.width);
                    break;
                case RAYCAST_DDA:
                    hit = cast_ray_dda(&map, camera.x, camera.y, ray_dir);
                    break;
                case RAYCAST_VEC:
                    hit = cast_ray_vec(&map, camera.x, camera.y, ray_dir, camera.dir);
                    break;
                }
            float wall_height = projection_dist / hit.perp_dist;
            int center_y = frame.height / 2;
            int wall_top = (int)(center_y - (wall_height / 2.0f));
            int wall_bottom = (int)(center_y + (wall_height / 2.0f));
            color_t wall_color = (hit.side == 0) ? wall_side_0 : wall_side_1;

            frame_fill_column(&frame, col, wall_top, wall_bottom, wall_color);
            frame_fill_column(&frame, col, 0, wall_top, sky_color);
            frame_fill_column(&frame, col, wall_bottom, frame.height, floor_color);
        }

        platform_present(&frame);
    }

    platform_shutdown();

    return EXIT_SUCCESS;
}

static bool hits_match(Hit a, Hit b) {
    return a.map_x == b.map_x &&
           a.map_y == b.map_y &&
           a.side == b.side &&
           a.wall_id == b.wall_id &&
           fabsf(a.perp_dist - b.perp_dist) < 1e-3f &&
           fabsf(a.wall_x - b.wall_x) < 1e-3f;
}

static void verify_raycasters(const Map *map, const Camera *cam, const Frame *frame) {
    int mismatches = 0;

    for (int col = 0; col < frame->width; col++) {
        float cameraX = 2.0f * col / frame->width - 1.0f;
        Vec2 ray_dir = vec2_add(cam->dir, vec2_scale(cam->plane, cameraX));

        Hit ha = cast_ray_angle(map, cam, col, frame->width);
        Hit hd = cast_ray_dda(map, cam->x, cam->y, ray_dir);
        Hit hv = cast_ray_vec(map, cam->x, cam->y, ray_dir, cam->dir);

        if (!hits_match(ha, hd) || !hits_match(ha, hv)) {
            if (mismatches < 5) {
                fprintf(stderr,
                    "col %d: a(%.4f %d,%d s%d) d(%.4f %d,%d s%d) v(%.4f %d,%d s%d)\n",
                    col,
                    ha.perp_dist, ha.map_x, ha.map_y, ha.side,
                    hd.perp_dist, hd.map_x, hd.map_y, hd.side,
                    hv.perp_dist, hv.map_x, hv.map_y, hv.side);
            }
            mismatches++;
        }
    }

    fprintf(stderr, "Raycast check: %d columns, %d mismatches\n",
            frame->width, mismatches);
}
