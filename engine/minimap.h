#ifndef MINIMAP_H
#define MINIMAP_H

#include "frame.h"
#include "map.h"
#include "camera.h"

typedef struct {
    int             cell_size;
    int             wall_color_count;
    color_t         floor_color;
    color_t         wall_color;
    color_t         player_color;
    const color_t   *wall_colors;

} MinimapStyle;

void minimap_draw(Frame *frame, const Map *map, const Camera *camera,
                  const MinimapStyle *style, int origin_x, int origin_y);

#endif