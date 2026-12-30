#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "platform.h"
#include "frame.h"
#include "map.h"
#include "city_1897.h"
#include "camera.h"
#include "raycast.h"
#include "vec2.h"
#include "texture.h"
#include "minimap.h"

#define SCREEN_WIDTH  1200
#define SCREEN_HEIGHT 800
#define WINDOW_TITLE  "Raycasting - Demo 34: Floor Casting"

#define MOVE_SPEED    3.0F /*MAP CELLS PER SECOND */
#define TURN_SPEED    2.0F /*RADIANS PER SECOND */
#define FOV           (60.0f * (PI / 180.0f))
#define CAM_RADIUS    0.25f

#define FOG_CONSTANT 14.0f

static color_t frame_pixels[SCREEN_WIDTH * SCREEN_HEIGHT];
static const color_t minimap_wall_colors[10] = {
    [1] = RGBA32(138, 62, 40, 255),   /* laterite wall */
    [2] = RGBA32(179, 90, 52, 255),   /* laterite fluted */
    [3] = RGBA32(111, 48, 42, 255),   /* palace relief */
    [4] = RGBA32(201, 183, 144, 255), /* palace banded */
    [7] = RGBA32(74, 48, 32, 255),    /* carved wood */
    [8] = RGBA32(155, 132, 69, 255),  /* woven mat */
    [9] = RGBA32(199, 154, 69, 255),  /* brass accent */
};   
static Texture wall_textures[9];
static const char *TEXTURE_FILES[9] = {
    "laterite_wall.png", "laterite_fluted.png", "palace_relief.png",
    "palace_banded.png", "courtyard_earth.png", "thatch_roof.png",
    "carved_wood.png", "woven_mat.png", "brass_accent.png"
};
static bool show_minimap = true;
static void render_floor(Frame *frame, const Camera *camera,
                         const Texture *floor_tex, float projection_dist,
                         color_t fog_color);

int main(void) {
    Map map = { MAP_WIDTH, MAP_HEIGHT, MAP_CELLS };
    Camera camera = {
        .x      = MAP_SPAWN_X,
        .y      = MAP_SPAWN_Y,
        .angle  = MAP_SPAWN_ANGLE,
        .radius = CAM_RADIUS,
        .fov    = FOV 
    };
    Frame frame = {
        .width  = SCREEN_WIDTH,
        .height = SCREEN_HEIGHT,
        .pixels = frame_pixels
    };

    camera_update_vectors(&camera);

    const color_t sky_color   = rgba(96, 144, 200, 255);
    // const color_t floor_color = rgba(70, 70, 70, 255);
    const color_t fog_color   = rgba(96, 144, 200, 255);
    const MinimapStyle minimap_style = {
        .cell_size = 4,
        .floor_color = rgba(36, 30, 24, 255),
        .wall_color = rgba(138, 62, 40, 255),
        .player_color = rgba(235, 235, 225, 255),
        .wall_colors = minimap_wall_colors,
        .wall_color_count = 10
    };

    const float projection_dist = (SCREEN_WIDTH * 0.5f) / tanf(camera.fov * 0.5f);

    if (!platform_init(WINDOW_TITLE, SCREEN_WIDTH, SCREEN_HEIGHT)) {
        return EXIT_FAILURE;
    }

    // load my texture files and pack structs with pixels
    for (int i = 0; i < 9; i ++) {
        char path[256];

        snprintf(path, sizeof(path), "../assets/textures/%s", TEXTURE_FILES[i]);

        if (!texture_load(&wall_textures[i], path)) {
            for (int j = 0; j < i; j ++) texture_free(&wall_textures[j]);

            platform_shutdown();
            return EXIT_FAILURE;
        }
    }

    while(!platform_should_quit()) {
        platform_poll_events();
        if (platform_key_pressed(SDL_SCANCODE_M)) show_minimap = !show_minimap;

        float delta_time = platform_delta_time();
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
                    strafe_input *MOVE_SPEED * delta_time);
        camera_rotate(&camera, turn_input * TURN_SPEED * delta_time);

        frame_clear(&frame, sky_color);
        render_floor(&frame, &camera, &wall_textures[4], projection_dist, fog_color);

        for (int col = 0; col < frame.width; col ++) {
            float screen_x_cord_for_col = 2.0f * col / frame.width - 1.0f;
            Vec2 ray_dir = vec2_add(camera.dir, vec2_scale(camera.plane, screen_x_cord_for_col));
            Hit hit = cast_ray_dda(&map, camera.x, camera.y, ray_dir);

            float wall_height = projection_dist / hit.perp_dist;
            int center_y = frame.height / 2;
            int wall_top = (int)(center_y - (wall_height / 2.0f));
            int wall_bottom = (int)(center_y + (wall_height / 2.0f)); 
            
            // Texture Painting
            Texture *texture = &wall_textures[hit.wall_id - 1];
            int start = wall_top < 0 ? 0 : wall_top;
            int end = wall_bottom > frame.height ? frame.height : wall_bottom;
            if (start < end) {
                int tex_x = (int)(hit.wall_x * texture->width);
                if (tex_x < 0) tex_x = 0;
                if (tex_x >= texture->width) tex_x = texture->width - 1;

                if (hit.side == 0 && ray_dir.x > 0.0f) {
                    tex_x = texture->width - tex_x - 1;
                }
                if (hit.side == 1 && ray_dir.y < 0.0f)  {
                    tex_x = texture->width - tex_x - 1;
                }

                float tex_step = (float)texture->height / wall_height;
                float tex_pos = ((float)start - center_y + wall_height / 2.0f) * tex_step;

                float fog_t = fmin(1.0f, hit.perp_dist / FOG_CONSTANT);
                for (int y = start; y < end; y ++) {
                    int tex_y = (int)tex_pos;
                    if (tex_y < 0) tex_y = 0;
                    if (tex_y >= texture->height) tex_y = texture->height - 1;

                    // shade texture based on hit side
                    color_t color = texture->pixels[tex_x * texture->height + tex_y];
                    if (hit.side == 1) color = texture_shade(color, 0.7f);

                    // add fog effect based on fog t calculated above
                    color = color_lerp(color, fog_color, fog_t);

                    frame_draw_pixel(&frame, col, y, color);

                    tex_pos += tex_step;
                }
            }

            // frame_fill_column(&frame, col, 0, wall_top, sky_color);
            // frame_fill_column(&frame, col, wall_bottom, frame.height, floor_color);         
        }

        if (show_minimap) {
            minimap_draw(&frame, &map, &camera, &minimap_style, 10, 10);
        }

        platform_present(&frame);
    }

    return EXIT_SUCCESS;
}

static void render_floor(Frame *frame, const Camera *camera,
                         const Texture *floor_tex, float projection_dist,
                         color_t fog_color) {
    int center_y = frame->height / 2;
    float pos_z = 0.5f * projection_dist;
    Vec2 left  = { camera->dir.x - camera->plane.x,
                   camera->dir.y - camera->plane.y };
    Vec2 right = { camera->dir.x + camera->plane.x,
                   camera->dir.y + camera->plane.y };

    for (int y = center_y + 1; y < frame->height; y ++) {
        int p = y - center_y;
        float row_distance = pos_z / p;
        float fog_t = fminf(1.0f, row_distance / FOG_CONSTANT);
        float step_x = row_distance * (right.x - left.x) / frame->width;
        float step_y = row_distance * (right.y - left.y) / frame->width;
        float world_x = camera->x + row_distance * left.x;
        float world_y = camera->y + row_distance * left.y;

        for (int x = 0; x < frame->width; x ++) {
            int cell_x = (int)floorf(world_x);
            int cell_y = (int)floorf(world_y);
            float fx = world_x - cell_x; 
            float fy = world_y - cell_y;
            int tex_x = (int)(fx * floor_tex->width);
            int tex_y = (int)(fy * floor_tex->height);
            
            if (tex_x < 0) tex_x = 0;
            if (tex_x >= frame->width) tex_x = frame->width - 1;

            if (tex_y < 0) tex_y = 0;
            if (tex_y >= frame->height) tex_y = frame->height - 1;

            color_t color = floor_tex->pixels[tex_x * floor_tex->height + tex_y];
            color = color_lerp(color, fog_color, fog_t);

            frame_draw_pixel(frame, x, y, color);

            world_x += step_x;
            world_y += step_y;
        }
    }
}
