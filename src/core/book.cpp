#include "core/book.h"

#include "game/mode_dispatch.h"
#include "renderer/book_overlay.h"

#include <algorithm>

namespace {
constexpr float book_open_seconds = 0.4f;
}

bool update_book(book_view& view, const input_state& input, const std::optional<glm::vec2>& cursor, game_state& game,
                 const book_contents& book, const float dt) {
    const bool opening = input.key_k.pressed && !view.open;
    if (input.key_k.pressed) {
        view.open = !view.open;
    }
    if (game.mode != game_mode::walking) {
        view.open = false;
    }
    const int was = view.spread;
    const int last_spread = std::max(0, (static_cast<int>(book.pages.size()) - 1) / 2);
    if (view.open) {
        view.spread += (input.key_e.pressed ? 1 : 0) - (input.key_q.pressed ? 1 : 0);
        if (cursor && input.mouse_left.pressed && view.openness >= 1.0f) {
            const book_layout layout = layout_book(view.openness, book.marks.size(), book_chapter_at(book, view.spread));
            if (const std::optional<std::size_t> mark = book_mark_at(layout, *cursor)) {
                view.spread = book.marks[*mark].spread;
            } else {
                view.spread += book_turn_at(layout, *cursor);
            }
        }
    }
    view.spread = std::clamp(view.spread, 0, last_spread);
    view.openness = std::clamp(view.openness + (view.open ? dt : -dt) / book_open_seconds, 0.0f, 1.0f);
    if (view.open && opening) {
        request_round_history(game, true);
    } else if (view.open && view.spread == last_spread && more_round_history(game)) {
        request_round_history(game, false);
    }
    return view.open && view.spread != was;
}

int book_chapter_at(const book_contents& book, const int spread) {
    int chapter = 0;
    for (std::size_t i = 0; i < book.marks.size(); ++i) {
        if (book.marks[i].spread <= spread) {
            chapter = static_cast<int>(i);
        }
    }
    return chapter;
}

std::optional<render_book> book_render(const book_view& view, const book_contents& book, const std::optional<glm::vec2>& cursor) {
    if (view.openness <= 0.0f) {
        return std::nullopt;
    }
    const auto page_at = [&book](const std::size_t index) {
        return index < book.pages.size() ? book.pages[index] : render_book_page{};
    };
    const std::size_t left = static_cast<std::size_t>(view.spread) * 2;
    return render_book{view.openness, page_at(left), page_at(left + 1), book.marks, book_chapter_at(book, view.spread),
                       view.open ? cursor : std::nullopt};
}
