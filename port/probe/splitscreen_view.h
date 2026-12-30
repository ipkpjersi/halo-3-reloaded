#pragma once

#include "interface/view_config_types.h"

const s_splitscreen_view_config &splitscreen_view_config(bool widescreen, long count, long screen);
void rasterizer_get_view_title_safe_pixel_bounds(rectangle2d *bounds, bool full_width_split);
// The render pixels left and right (width) and above and below (height) of the centred 16:9 frame that the title-safe
// bounds are taken from; both 0 on a 16:9 display.
void rasterizer_get_area_outside_widescreen_frame(long *width, long *height);
