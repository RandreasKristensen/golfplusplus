#include "doctest.h"

#include "core/book.h"
#include "core/titles.h"
#include "game/mode_dispatch.h"
#include "game/pixel_icon.h"
#include "game/progress_rules.h"
#include "game/text_ids.h"
#include "renderer/book_overlay.h"

#include "book_fixture.h"
#include "test_support.h"

#include <string>
#include <vector>

namespace {
book_contents book_of(const game_state& game) {
    return make_book(game, book_sources{shipped_text_assets(), shipped_content().skills, game.course_names});
}

// The first page with `title`, its index; -1 when none.
int page_titled(const std::vector<render_book_page>& pages, const std::string& title) {
    for (std::size_t i = 0; i < pages.size(); ++i) {
        if (pages[i].title == title) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

input_state pressed(button_state input_state::*key) {
    input_state input;
    (input.*key).pressed = true;
    (input.*key).is_down = true;
    return input;
}

// The middle of the part of bookmark `index` standing out of the cover.
glm::vec2 on_mark(const book_contents& book, const int spread, const std::size_t index) {
    const book_layout layout = layout_book(1.0f, book.marks.size(), book_chapter_at(book, spread));
    return glm::vec2((rect_right(layout.cover) + rect_right(layout.marks[index])) * 0.5f, layout.marks[index].center.y);
}
}

TEST_CASE("the book's chapters each open on a left page under a bookmark: details and skills, statistics, passport, "
          "achievements, rounds") {
    game_state game = busy_book_game(0);
    const std::vector<std::string> course_ids{shipped_content().courses[0].id, shipped_content().courses[1].id};
    game.save.rounds = {played_round{course_ids[0], {4, 5, 3}}, played_round{course_ids[1], {4, 0, 0}}};
    const book_contents book = book_of(game);
    const text_assets& text = shipped_text_assets();
    REQUIRE(book.marks.size() == 5U);
    for (const render_book_mark& mark : book.marks) {
        CHECK(!mark.icon.rows.empty());
        CHECK(!mark.name.empty());
    }
    // Details on the left, every skill's tile on the right.
    CHECK(book.marks[0].spread == 0);
    CHECK(book.pages[0].title == titled_name(text, game.achievements, game.course_names, lookup_text(text, text_book_golfer), my_title(game)));
    CHECK(book.pages[1].title == lookup_text(text, text_book_skills));
    REQUIRE(book.pages[1].skills.size() == shipped_content().skills.skills.size());
    for (const render_book_skill& skill : book.pages[1].skills) {
        CHECK(!skill.icon.rows.empty());
        CHECK(!skill.about.empty());
    }
    const auto chapter_opens = [&](const std::size_t mark, const std::string& title) {
        const std::size_t page = static_cast<std::size_t>(book.marks[mark].spread) * 2;
        REQUIRE(page < book.pages.size());
        CHECK(book.pages[page].title == title);
    };
    chapter_opens(1, lookup_text(text, text_book_statistics));
    chapter_opens(2, lookup_text(text, text_book_passport));
    chapter_opens(4, lookup_text(text, text_book_history));
    for (std::size_t i = 1; i < book.marks.size(); ++i) {
        CHECK(book.marks[i].spread > book.marks[i - 1].spread);
    }
    // Every course played has a stamp, the best rounds follow.
    const int passport = page_titled(book.pages, lookup_text(text, text_book_passport));
    std::size_t stamps = 0;
    for (const render_book_page& page : book.pages) {
        stamps += page.stamps.size();
    }
    CHECK(stamps == game.save.statistics.courses.size());
    CHECK(page_titled(book.pages, lookup_text(text, text_book_best_rounds)) > passport);

    const render_book_page& rounds = book.pages[static_cast<std::size_t>(book.marks[4].spread) * 2];
    REQUIRE(rounds.lines.size() == 4U);
    // The newer round, left after one hole, then the older, finished.
    CHECK(rounds.lines[0].text == game.course_names.at(course_ids[1]));
    CHECK(rounds.lines[0].value == format_text(text, text_book_thru, {{"strokes", "4"}, {"holes", "1"}}));
    CHECK(rounds.lines[1].text == "4 - -");
    CHECK(rounds.lines[2].text == game.course_names.at(course_ids[0]));
    CHECK(rounds.lines[2].value == "12");
    for (std::size_t i = 0; i < book.pages.size(); ++i) {
        CHECK(book.pages[i].number == static_cast<int>(i) + 1);
        CHECK(book.pages[i].lines.size() <= static_cast<std::size_t>(book_page_lines));
        CHECK(book.pages[i].stamps.size() <= static_cast<std::size_t>(book_page_stamps));
    }
}

TEST_CASE("a long history pages on, each round whole on one page") {
    const book_contents book = book_of(busy_book_game(30));
    const std::string title = lookup_text(shipped_text_assets(), text_book_history);
    int round_lines = 0;
    for (const render_book_page& page : book.pages) {
        if (page.title != title) {
            continue;
        }
        // A round is its course and two lines of nine holes: never split.
        CHECK(page.lines.size() % 3 == 0U);
        round_lines += static_cast<int>(page.lines.size());
    }
    CHECK(round_lines == 30 * 3);
}

TEST_CASE("K opens the book, Q and E turn it within its pages, and it shuts off foot") {
    game_state game = busy_book_game(0);
    const book_contents book = book_of(game);
    const int last_spread = (static_cast<int>(book.pages.size()) - 1) / 2;
    book_view view;
    CHECK(!update_book(view, pressed(&input_state::key_k), std::nullopt, game, book, 0.1f));
    CHECK(view.open);
    CHECK(view.openness > 0.0f);
    CHECK(update_book(view, pressed(&input_state::key_e), std::nullopt, game, book, 0.1f));
    CHECK(view.spread == 1);
    for (int i = 0; i < last_spread + 3; ++i) {
        update_book(view, pressed(&input_state::key_e), std::nullopt, game, book, 0.1f);
    }
    CHECK(view.spread == last_spread);
    CHECK(!update_book(view, pressed(&input_state::key_e), std::nullopt, game, book, 0.1f));  // the last spread: no turn, no sound
    update_book(view, pressed(&input_state::key_q), std::nullopt, game, book, 0.1f);
    CHECK(view.spread == last_spread - 1);
    CHECK(view.openness == 1.0f);
    REQUIRE(book_render(view, book, std::nullopt).has_value());

    game.mode = game_mode::addressing;
    update_book(view, input_state{}, std::nullopt, game, book, 0.1f);
    CHECK(!view.open);
    update_book(view, input_state{}, std::nullopt, game, book, 1.0f);
    CHECK(view.openness == 0.0f);
    CHECK(!book_render(view, book, std::nullopt).has_value());
}

TEST_CASE("with the cursor freed, a bookmark opens its chapter and a page's outer corner turns it") {
    game_state game = busy_book_game(30);
    const book_contents book = book_of(game);
    book_view view{true, 0, 1.0f};
    const input_state click = pressed(&input_state::mouse_left);

    // The rounds' bookmark, then the statistics'.
    CHECK(update_book(view, click, on_mark(book, view.spread, 4), game, book, 0.0f));
    CHECK(view.spread == book.marks[4].spread);
    CHECK(book_render(view, book, std::nullopt)->mark == 4);
    update_book(view, click, on_mark(book, view.spread, 1), game, book, 0.0f);
    CHECK(view.spread == book.marks[1].spread);

    // A bookmark's part under the cover is not there to point at.
    const book_layout layout = layout_book(1.0f, book.marks.size(), 1);
    CHECK(!book_mark_at(layout, glm::vec2(rect_right(layout.cover) - 0.01f, layout.marks[3].center.y)).has_value());

    // The right page's outer corner on, the left page's back.
    const glm::vec2 right_corner(rect_right(layout.right_page) - 0.01f, rect_bottom(layout.right_page) + 0.01f);
    const glm::vec2 left_corner(rect_left(layout.left_page) + 0.01f, rect_bottom(layout.left_page) + 0.01f);
    update_book(view, click, right_corner, game, book, 0.0f);
    CHECK(view.spread == book.marks[1].spread + 1);
    update_book(view, click, left_corner, game, book, 0.0f);
    update_book(view, click, left_corner, game, book, 0.0f);
    CHECK(view.spread == book.marks[1].spread - 1);

    // Nothing without the click, nor in the middle of a page.
    CHECK(!update_book(view, input_state{}, right_corner, game, book, 0.0f));
    CHECK(!update_book(view, click, layout.right_page.center, game, book, 0.0f));

    // The cursor reaches the drawing only while the book is open.
    CHECK(book_render(view, book, glm::vec2(0.0f))->cursor.has_value());
}

TEST_CASE("online the book asks for older rounds a page at a time as it is turned to the last") {
    game_state game = busy_book_game(0);
    game.play = play_mode::online;
    const int page_rounds = game.tuning.server.history_page_rounds;
    REQUIRE(page_rounds > 0);
    // The newest page, unasked: a full one, so older rounds may come.
    for (int id = 100; id < 100 + page_rounds; ++id) {
        game.online.history[static_cast<std::uint64_t>(id)] = played_round{"links", {4}};
    }
    CHECK(more_round_history(game));
    CHECK(round_history(game).front().course_id == "links");
    request_round_history(game, false);
    REQUIRE(game.net_commands.size() == 1U);
    CHECK(game.net_commands.back().type == net_command_type::open_round_history);
    CHECK(game.net_commands.back().before_id == 100U);
    CHECK(game.net_commands.back().request_id == 1U);
    // Nothing more is asked while that one is on its way.
    request_round_history(game, false);
    CHECK(game.net_commands.size() == 1U);
    CHECK(more_round_history(game));
    // Its answer holds fewer than a page: the history ends there.
    game.online.history[42] = played_round{"links", {5}};
    game.online.history_answered = 1;
    game.online.history_before = 100;
    CHECK(!more_round_history(game));
    CHECK(round_history(game).back().strokes == std::vector<int>{5});
}

TEST_CASE("the book rises from below the view shut, then opens left of a spine left of centre, its bookmarks stacked "
          "down its right") {
    const book_layout hidden = layout_book(0.0f);
    CHECK(rect_top(hidden.cover) < -1.0f);
    CHECK(hidden.left_page.half_size.x == 0.0f);
    const book_layout risen = layout_book(0.5f);
    CHECK(rect_top(risen.cover) < 1.0f);
    CHECK(rect_bottom(risen.cover) > -1.0f);
    CHECK(risen.left_page.half_size.x == 0.0f);
    const book_layout open = layout_book(1.0f, 5, 2);
    const float spine = rect_right(open.left_page);
    CHECK(near(rect_left(open.right_page), spine));
    CHECK(spine < 0.0f);
    CHECK(rect_left(open.left_page) < -0.2f);
    CHECK(rect_left(open.cover) > -1.0f);
    CHECK(rect_bottom(open.cover) > -1.0f);
    REQUIRE(open.marks.size() == 5U);
    for (std::size_t i = 0; i < open.marks.size(); ++i) {
        CHECK(rect_right(open.marks[i]) > rect_right(open.cover));
        CHECK(rect_right(open.marks[i]) < 1.0f);
        CHECK(rect_top(open.marks[i]) <= rect_top(open.right_page));
        CHECK(rect_bottom(open.marks[i]) >= rect_bottom(open.right_page));
        if (i > 0) {
            CHECK(rect_top(open.marks[i]) < rect_bottom(open.marks[i - 1]));
        }
    }
    // The chapter it is open at stands out furthest.
    CHECK(rect_right(open.marks[2]) > rect_right(open.marks[1]));
}

TEST_CASE("a pixel icon is rows of one width, every mark but '.' a colour") {
    const auto icon = [](const std::string& rows, const std::string& colors) {
        return parse_pixel_icon_from_text(R"({"about": "a", "ai_generated": true, "rows": )" + rows + R"(, "colors": )" + colors + "}");
    };
    const std::optional<pixel_icon> good = icon(R"(["#.", ".+"])", R"({"#": [1, 0, 0], "+": [0, 1, 0]})");
    REQUIRE(good.has_value());
    CHECK(pixel_icon_width(*good) == 2);
    CHECK(pixel_icon_height(*good) == 2);
    CHECK(good->ai_generated);
    CHECK(!icon(R"(["#.", "."])", R"({"#": [1, 0, 0]})").has_value());
    CHECK(!icon(R"(["#+"])", R"({"#": [1, 0, 0]})").has_value());
    CHECK(!icon(R"([])", R"({"#": [1, 0, 0]})").has_value());
    CHECK(!parse_pixel_icon_from_text(R"({"rows": ["#"], "colors": {"#": [1, 0, 0]}})").has_value());
}

TEST_CASE("every skill and every bookmark has its icon in the assets, and each says who drew it") {
    const game_content& content = shipped_content();
    for (const skill_definition& skill : content.skills.skills) {
        CHECK(find_pixel_icon(content.icons, skill.icon) != nullptr);
    }
    for (const render_book_mark& mark : book_of(busy_book_game(0)).marks) {
        CHECK(!mark.icon.rows.empty());
    }
    // The icons drawn in the 2026-12-04 workshop are AI-drawn, and say so.
    for (const auto& [id, icon] : content.icons) {
        CHECK(icon.ai_generated);
    }
}

TEST_CASE("titles read before, after or joined onto the name, in their own words") {
    const text_assets& text = shipped_text_assets();
    const achievement_catalog& catalog = shipped_content().achievements;
    const game_state game = busy_book_game(0);
    const std::string& course = shipped_content().courses.front().id;
    const auto titled = [&](const std::string& title) { return titled_name(text, catalog, game.course_names, "RANDREAS", title); };
    CHECK(titled("birdies_50") == "\"BIRDMAN\" RANDREAS");
    CHECK(titled("hole_in_one") == "\"HOLE-OUT\" RANDREAS");
    CHECK(titled("under_par:" + course) == "RANDREAS \"OF " + game.course_names.at(course) + "\"");
    CHECK(titled("skill_99") == "RANDREASMAXXING");
    CHECK(titled("golf_swing_50") == "STICK RANDREAS");
    CHECK(titled("") == "RANDREAS");
    CHECK(titled("first_hole") == "RANDREAS");  // earned, but gives no title
}

TEST_CASE("a skill's level earns MAXXING at 99 in any skill, STICK at 50 in Golf Swing only") {
    const skill_catalog& skills = shipped_content().skills;
    const achievement_catalog& catalog = shipped_content().achievements;
    const auto xp_at = [&skills](const std::string& skill_id, const int level) {
        return find_skill(skills, skill_id) != nullptr ? skills.curves.at(find_skill(skills, skill_id)->curve).level_xp[static_cast<std::size_t>(level - 1)]
                                                       : 0;
    };
    save_data fit;
    fit.skills["fitness"].xp = xp_at("fitness", 60);
    CHECK(apply_achievements(fit, skills, catalog).achievements.empty());

    save_data swinger;
    swinger.skills["golf_swing"].xp = xp_at("golf_swing", 50);
    CHECK((apply_achievements(swinger, skills, catalog).achievements == std::vector<std::string>{"golf_swing_50"}));

    save_data maxed;
    maxed.skills["social"].xp = xp_at("social", 99);
    CHECK((apply_achievements(maxed, skills, catalog).achievements == std::vector<std::string>{"skill_99"}));
}
