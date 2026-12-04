#pragma once

// The golfer's book (render_data::book, core/book.h) held open in the lower
// middle of the view, a little left of centre: two paper pages in a dark
// cover, its bookmarks stacked down its right side. As `openness` goes from
// 0 to 1 it rises into view shut, then its cover opens to the left. A page
// has a title, then lines of a name and its figure, skill tiles or passport
// stamps, and its number; the text and bookmarks show only once it lies
// open. The freed cursor on a skill or a bookmark shows its tooltip. GL-free.

#include "game/text_assets.h"
#include "renderer/overlay_batch.h"
#include "renderer/render_data.h"
#include "renderer/ui_rect.h"

#include <cstddef>
#include <optional>
#include <vector>

#include <glm/vec2.hpp>

// Where the book's parts stand at `openness` (overlay clip space). The left
// page has no width while the cover is shut; the bookmarks stand out right
// of the cover, `current` the furthest.
struct book_layout {
    ui_rect cover;
    ui_rect left_page;
    ui_rect right_page;
    std::vector<ui_rect> marks;
};
book_layout layout_book(float openness, std::size_t mark_count = 0, int current = -1);

// The skill tile or stamp at `index` on `page`'s box.
ui_rect book_skill_tile(const ui_rect& page, int index);
ui_rect book_stamp(const ui_rect& page, int index);

// What `point` is on in the open book: a bookmark, or a page's outer corner,
// which turns back (-1) or on (1).
std::optional<std::size_t> book_mark_at(const book_layout& layout, glm::vec2 point);
int book_turn_at(const book_layout& layout, glm::vec2 point);

void draw_book(overlay_batch& batch, const text_assets& text, const render_book& book);
