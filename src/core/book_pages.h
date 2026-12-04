#pragma once

// What the golfer's book (core/book.h) reads, chapter by chapter, each from
// a left page under its bookmark: the golfer's details and every skill's
// icon and level; the statistics; the passport's stamps, one a course
// played, and the best rounds; the achievements; then every round played,
// newest first, as far back as they go (mode_dispatch round_history). Core,
// like the menus: it builds the strings and icons the renderer draws
// (renderer/book_overlay.h).

#include "game/game_state.h"
#include "game/skill_catalog.h"
#include "game/text_assets.h"
#include "renderer/render_data.h"

#include <map>
#include <string>
#include <vector>

// What the pages read besides the game.
struct book_sources {
    const text_assets& text;
    const skill_catalog& skills;
    const std::map<std::string, std::string>& course_names;  // by course id
};

struct book_contents {
    std::vector<render_book_page> pages;
    std::vector<render_book_mark> marks;  // one a chapter, in order
};

book_contents make_book(const game_state& game, const book_sources& sources);
