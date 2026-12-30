#include <math.h>

#include "minimap.h"
#include "frame.h"
#include "map.h"

void minimap_draw(Frame *frame, const Map *map, const Camera *camera,
                  const MinimapStyle *style, int origin_x, int origin_y) {
    for (int cy = 0; cy < map->height; cy ++) {
        color_t color;
        for (int cx = 0; cx < map->width; cx ++) {
            int wall_id = map_get(map, cx, cy);

            if (wall_id == 0) {
                color = style->floor_color;
            } else if (style->wall_colors &&
                       wall_id > 0 &&
                       wall_id < style->wall_color_count) {
                color = style->wall_colors[wall_id];
            } else {
                color = style->wall_color;
            }

            int px_x0 = origin_x + cx * style->cell_size;
            int px_y0 = origin_y + cy * style->cell_size;
            for (int px_y = 0; px_y < style->cell_size; px_y++) {
                for (int px_x = 0; px_x < style->cell_size; px_x++) {
                    frame_draw_pixel(frame, px_x0 + px_x, px_y0 + px_y, color);
                }
            }
        }
    }

    float cam_x = origin_x + (camera->x * style->cell_size);
    float cam_y = origin_y + (camera->y * style->cell_size);
    frame_draw_pixel(frame, roundf(cam_x), roundf(cam_y), style->player_color);

    float arrow_len = style->cell_size * 2.0f;
    for (int t = 0; t < arrow_len; t ++) {
        frame_draw_pixel(frame, (int)roundf(cam_x + camera->dir.x * t),
                         (int)roundf(cam_y + camera->dir.y * t),
                         style->player_color);
    }
}
