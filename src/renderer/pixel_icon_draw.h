#pragma once

// A pixel icon (game/pixel_icon.h) drawn from overlay quads: the skills' on
// their XP drops and in the book, and the book's bookmarks. GL-free.

#include "game/pixel_icon.h"
#include "renderer/overlay_batch.h"
#include "renderer/ui_rect.h"

// `icon` filling `box` (overlay clip space), one quad a run of a colour
// along a row. With `shadow`, a dark copy one of its pixels down and right
// goes under it, so it reads on paper.
void draw_pixel_icon(overlay_batch& batch, const pixel_icon& icon, const ui_rect& box, float alpha = 1.0f, bool shadow = false);
