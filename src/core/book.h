#pragma once

// The golfer's book (K), held open in first person while on foot or at the
// wheel, a spread of two pages at a time (core/book_pages.h). Q and E turn
// it; with the cursor freed (right button held, core/effect_cursor.h) a
// click on a bookmark opens its chapter and on a page's outer corner turns
// it. While open both hands hold it, so the left button does nothing else.
// Online, turned to the last spread while older rounds may come, it asks for
// them.

#include "core/book_pages.h"
#include "core/input.h"
#include "game/game_state.h"
#include "renderer/render_data.h"

#include <optional>

#include <glm/vec2.hpp>

struct book_view {
    bool open = false;
    int spread = 0;          // the left page is page 2 * spread + 1
    float openness = 0.0f;   // render_book::openness, rising while open
};

// K opens and shuts it, Q and E turn back and on, and a click with the
// freed `cursor` (overlay clip space) on a bookmark or a corner; anything
// but walking or driving shuts it. It rises and opens, and falls away, over
// book_open_seconds. True when it turned to another spread this frame.
bool update_book(book_view& view, const input_state& input, const std::optional<glm::vec2>& cursor, game_state& game,
                 const book_contents& book, float dt);

// The chapter `spread` is in: the last bookmark at or before it.
int book_chapter_at(const book_contents& book, int spread);

// The spread the book is turned to; nullopt while it is out of view.
std::optional<render_book> book_render(const book_view& view, const book_contents& book, const std::optional<glm::vec2>& cursor);
