#include "core/book_pages.h"

#include "core/titles.h"
#include "game/achievements.h"
#include "game/mode_dispatch.h"
#include "game/statistics.h"
#include "game/text_ids.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <utility>

namespace {
constexpr std::size_t holes_a_line = 9;
// A course's name longer than this goes over two lines of its stamp.
constexpr std::size_t stamp_line_chars = 12;

// Lines kept together on one page: a round's, or a single line.
using book_block = std::vector<render_book_line>;

// One page's worth of a chapter: lines, skill tiles or stamps.
struct book_section {
    std::string title;
    std::vector<book_block> blocks;
    std::vector<render_book_skill> skills;
    std::vector<render_book_stamp> stamps;
};

struct book_chapter {
    const char* mark_icon;
    const char* mark_name;
    std::vector<book_section> sections;
};

std::string decimal(const double value, const char* format) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), format, value);
    return buffer;
}

std::string kilometres(const text_assets& text, const std::int64_t meters) {
    return format_text(text, text_book_km, {{"value", decimal(static_cast<double>(meters) / 1000.0, "%.1f")}});
}

std::string to_par(const text_assets& text, const int strokes, const int par) {
    const int over = strokes - par;
    const std::string relative = over == 0 ? lookup_text(text, text_book_even) : (over > 0 ? "+" : "") + std::to_string(over);
    return format_text(text, text_book_score, {{"strokes", std::to_string(strokes)}, {"to_par", relative}});
}

std::string share(const text_assets& text, const std::int64_t hit, const std::int64_t of) {
    const std::string percent = of > 0 ? std::to_string(hit * 100 / of) : "0";
    return format_text(text, text_book_share, {{"hit", std::to_string(hit)}, {"of", std::to_string(of)}, {"percent", percent}});
}

std::string course_name(const book_sources& sources, const std::string& id) {
    const auto found = sources.course_names.find(id);
    return found != sources.course_names.end() ? found->second : id;
}

void add_line(book_section& section, std::string text, std::string value = {}, const bool heading = false) {
    section.blocks.push_back({render_book_line{std::move(text), std::move(value), heading}});
}

int earned_kinds(const game_state& game) {
    int kinds = 0;
    const std::vector<std::string>& earned = active_progress(game).achievements;
    for (const achievement_definition& definition : game.achievements.achievements) {
        kinds += std::any_of(earned.begin(), earned.end(), [&](const std::string& id) {
                     const std::optional<earned_achievement> found = find_earned(game.achievements, id);
                     return found && found->definition == &definition;
                 })
            ? 1
            : 0;
    }
    return kinds;
}

book_section details_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    const save_data& progress = active_progress(game);
    const golfer_statistics& stats = progress.statistics;
    const std::string name = is_online(game) && !game.online.display_name.empty() ? game.online.display_name
                                                                                   : lookup_text(text, text_book_golfer);
    book_section section{titled_name(text, game.achievements, sources.course_names, name, my_title(game)), {}, {}, {}};
    int total_level = 0;
    for (const skill_definition& skill : sources.skills.skills) {
        total_level += skill_level(sources.skills, progress.skills, skill.id);
    }
    add_line(section, lookup_text(text, text_book_total_level), std::to_string(total_level));
    if (is_online(game)) {
        constexpr double seconds_per_hour = 3600.0;
        add_line(section, lookup_text(text, text_book_hours),
                 decimal(static_cast<double>(statistic_value(stats, stat_seconds_played)) / seconds_per_hour, "%.1f"));
    }
    add_line(section, lookup_text(text, text_book_holes), std::to_string(statistic_value(stats, stat_holes_played)));
    add_line(section, lookup_text(text, text_book_rounds), std::to_string(statistic_value(stats, stat_rounds_completed)));
    add_line(section, lookup_text(text, text_book_courses_played), std::to_string(stats.courses.size()));
    add_line(section, lookup_text(text, text_book_achievements_earned),
             format_text(text, text_book_of,
                         {{"earned", std::to_string(earned_kinds(game))}, {"total", std::to_string(game.achievements.achievements.size())}}));
    return section;
}

book_section skills_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    const save_data& progress = active_progress(game);
    book_section section{lookup_text(text, text_book_skills), {}, {}, {}};
    for (const skill_definition& skill : sources.skills.skills) {
        const int level = skill_level(sources.skills, progress.skills, skill.id);
        render_book_skill tile;
        if (const pixel_icon* icon = find_pixel_icon(game.icons, skill.icon)) {
            tile.icon = *icon;
        }
        tile.level = std::to_string(level);
        tile.name = lookup_text(text, skill_text_key(skill.id).c_str());
        tile.about.push_back(format_text(text, text_book_level, {{"level", std::to_string(level)}}));
        tile.about.push_back(format_text(text, text_book_skill_xp, {{"xp", std::to_string(skill_xp(progress.skills, skill.id))}}));
        if (const std::int64_t next = xp_to_next_level(sources.skills, progress.skills, skill.id); next > 0) {
            tile.about.push_back(format_text(text, text_book_skill_next, {{"xp", std::to_string(next)}, {"level", std::to_string(level + 1)}}));
        }
        section.skills.push_back(std::move(tile));
    }
    return section;
}

book_section statistics_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    const golfer_statistics& stats = active_progress(game).statistics;
    const auto value = [&stats](const char* id) { return statistic_value(stats, id); };
    const auto count = [&](const char* label, const char* id) { return std::make_pair(label, std::to_string(value(id))); };
    book_section section{lookup_text(text, text_book_statistics), {}, {}, {}};
    add_line(section, lookup_text(text, text_book_hole_length), kilometres(text, value(stat_hole_length_m)));
    for (const auto& [label, figure] :
         {count(text_book_holes_in_one, stat_holes_in_one), count(text_book_albatrosses, stat_albatrosses),
          count(text_book_eagles, stat_eagles), count(text_book_birdies, stat_birdies), count(text_book_pars, stat_pars),
          count(text_book_bogeys, stat_bogeys), count(text_book_double_bogeys, stat_double_bogeys)}) {
        add_line(section, lookup_text(text, label), figure);
    }
    add_line(section, lookup_text(text, text_book_fairways), share(text, value(stat_fairways_hit), value(stat_fairway_chances)));
    add_line(section, lookup_text(text, text_book_greens), share(text, value(stat_greens_in_regulation), value(stat_holes_played)));
    const std::int64_t holes = std::max<std::int64_t>(1, value(stat_holes_played));
    add_line(section, lookup_text(text, text_book_putts), decimal(static_cast<double>(value(stat_putts)) / static_cast<double>(holes), "%.2f"));
    add_line(section, lookup_text(text, text_book_longest_drive),
             format_text(text, text_book_m, {{"value", std::to_string(value(stat_longest_drive_cm) / 100)}}));
    add_line(section, lookup_text(text, text_book_longest_putt),
             format_text(text, text_book_m, {{"value", decimal(static_cast<double>(value(stat_longest_putt_holed_cm)) / 100.0, "%.1f")}}));
    add_line(section, lookup_text(text, text_book_balls_lost), std::to_string(value(stat_balls_lost)));
    add_line(section, lookup_text(text, text_book_walked), kilometres(text, value(stat_walked_m)));
    add_line(section, lookup_text(text, text_book_driven), kilometres(text, value(stat_driven_m)));
    add_line(section, lookup_text(text, text_book_carts_tipped), std::to_string(value(stat_carts_tipped)));
    return section;
}

// The courses played, by name.
std::vector<std::pair<std::string, const course_record*>> courses_played(const game_state& game, const book_sources& sources) {
    std::vector<std::pair<std::string, const course_record*>> courses;
    for (const auto& [id, record] : active_progress(game).statistics.courses) {
        courses.emplace_back(course_name(sources, id), &record);
    }
    std::sort(courses.begin(), courses.end());
    return courses;
}

// A long name split at the space nearest its middle.
std::vector<std::string> stamp_name(const std::string& name) {
    const std::size_t middle = name.size() / 2;
    std::size_t split = std::string::npos;
    std::size_t nearest = name.size();
    for (std::size_t i = 0; i < name.size(); ++i) {
        const std::size_t away = i > middle ? i - middle : middle - i;
        if (name[i] == ' ' && away < nearest) {
            split = i;
            nearest = away;
        }
    }
    if (name.size() <= stamp_line_chars || split == std::string::npos) {
        return {name};
    }
    return {name.substr(0, split), name.substr(split + 1)};
}

book_section passport_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    book_section section{lookup_text(text, text_book_passport), {}, {}, {}};
    int ink = 0;
    for (const auto& [name, record] : courses_played(game, sources)) {
        render_book_stamp stamp{stamp_name(name), ink++};
        stamp.lines.push_back(format_text(text, text_book_stamp_rounds, {{"rounds", std::to_string(record->rounds_completed)}}));
        section.stamps.push_back(std::move(stamp));
    }
    if (section.stamps.empty()) {
        add_line(section, lookup_text(text, text_book_no_courses));
    }
    return section;
}

book_section best_rounds_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    book_section section{lookup_text(text, text_book_best_rounds), {}, {}, {}};
    for (const best_round& round : best_rounds_by_length(active_progress(game).statistics)) {
        section.blocks.push_back(
            {render_book_line{format_text(text, text_book_best_round, {{"holes", std::to_string(round.holes)}}),
                              to_par(text, round.strokes, round.par), true},
             render_book_line{course_name(sources, round.course_id), {}, false}});
    }
    if (section.blocks.empty()) {
        add_line(section, lookup_text(text, text_book_no_rounds));
    }
    add_line(section, lookup_text(text, text_book_each_course), {}, true);
    for (const auto& [name, record] : courses_played(game, sources)) {
        add_line(section, name, record->best_round ? std::to_string(*record->best_round) : std::string("-"));
    }
    return section;
}

book_section achievements_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    const achievement_catalog& catalog = game.achievements;
    const std::vector<std::string>& earned = active_progress(game).achievements;
    book_section section{format_text(text, text_book_achievements,
                                     {{"earned", std::to_string(earned_kinds(game))}, {"total", std::to_string(catalog.achievements.size())}}),
                         {}, {}, {}};
    for (const achievement_definition& definition : catalog.achievements) {
        const std::string name = lookup_text(text, ("achievement." + definition.id).c_str());
        const std::string about = lookup_text(text, ("achievement." + definition.id + ".about").c_str());
        std::vector<std::string> courses;
        bool done = false;
        for (const std::string& id : earned) {
            const std::optional<earned_achievement> found = find_earned(catalog, id);
            if (found && found->definition == &definition) {
                done = true;
                if (!found->course_id.empty()) {
                    courses.push_back(course_name(sources, found->course_id));
                }
            }
        }
        book_block block{render_book_line{name, done ? lookup_text(text, text_book_done) : std::string(), done},
                         render_book_line{about, {}, false}};
        for (const std::string& course : courses) {
            block.push_back(render_book_line{format_text(text, text_book_on_course, {{"course", course}}), {}, false});
        }
        section.blocks.push_back(std::move(block));
    }
    return section;
}

std::string strokes_line(const played_round& round, const std::size_t from) {
    std::string line;
    for (std::size_t hole = from; hole < round.strokes.size() && hole < from + holes_a_line; ++hole) {
        line += (line.empty() ? "" : " ") + (round.strokes[hole] > 0 ? std::to_string(round.strokes[hole]) : std::string("-"));
    }
    return line;
}

book_section history_section(const game_state& game, const book_sources& sources) {
    const text_assets& text = sources.text;
    book_section section{lookup_text(text, text_book_history), {}, {}, {}};
    const std::vector<played_round> rounds = round_history(game);
    for (const played_round& round : rounds) {
        int strokes = 0;
        int played = 0;
        for (const int each : round.strokes) {
            strokes += each;
            played += each > 0 ? 1 : 0;
        }
        const bool full = played == static_cast<int>(round.strokes.size());
        const std::string total = full ? std::to_string(strokes)
                                       : format_text(text, text_book_thru, {{"strokes", std::to_string(strokes)},
                                                                            {"holes", std::to_string(played)}});
        book_block block{render_book_line{course_name(sources, round.course_id), total, true}};
        for (std::size_t from = 0; from < round.strokes.size(); from += holes_a_line) {
            block.push_back(render_book_line{strokes_line(round, from), {}, false});
        }
        section.blocks.push_back(std::move(block));
    }
    if (rounds.empty() && !more_round_history(game)) {
        add_line(section, lookup_text(text, text_book_no_rounds));
    }
    if (more_round_history(game)) {
        add_line(section, lookup_text(text, text_book_older_rounds));
    }
    return section;
}

// Each section from a new page: its tiles and stamps as many as a page
// holds, and its blocks each whole on one page where it fits on any, else
// carried on over the next.
void paginate(const book_section& section, std::vector<render_book_page>& pages) {
    constexpr std::size_t lines = static_cast<std::size_t>(book_page_lines);
    render_book_page page{section.title, {}, {}, {}, 0};
    const auto turn = [&pages, &page]() {
        pages.push_back(page);
        page.lines.clear();
        page.skills.clear();
        page.stamps.clear();
    };
    for (const render_book_skill& skill : section.skills) {
        if (page.skills.size() == static_cast<std::size_t>(book_page_skills)) {
            turn();
        }
        page.skills.push_back(skill);
    }
    for (const render_book_stamp& stamp : section.stamps) {
        if (page.stamps.size() == static_cast<std::size_t>(book_page_stamps)) {
            turn();
        }
        page.stamps.push_back(stamp);
    }
    for (const book_block& block : section.blocks) {
        if (!page.lines.empty() && page.lines.size() + block.size() > lines && block.size() <= lines) {
            turn();
        }
        for (const render_book_line& line : block) {
            if (page.lines.size() == lines) {
                turn();
            }
            page.lines.push_back(line);
        }
    }
    pages.push_back(page);
}
}

book_contents make_book(const game_state& game, const book_sources& sources) {
    const std::vector<book_chapter> chapters{
        {"book_details", text_book_details, {details_section(game, sources), skills_section(game, sources)}},
        {"book_statistics", text_book_statistics, {statistics_section(game, sources)}},
        {"book_passport", text_book_passport, {passport_section(game, sources), best_rounds_section(game, sources)}},
        {"book_achievements", text_book_mark_achievements, {achievements_section(game, sources)}},
        {"book_rounds", text_book_history, {history_section(game, sources)}},
    };
    book_contents book;
    for (const book_chapter& chapter : chapters) {
        // A chapter opens on a left page.
        if (book.pages.size() % 2 == 1) {
            book.pages.push_back(render_book_page{});
        }
        render_book_mark mark;
        if (const pixel_icon* icon = find_pixel_icon(game.icons, chapter.mark_icon)) {
            mark.icon = *icon;
        }
        mark.name = lookup_text(sources.text, chapter.mark_name);
        mark.spread = static_cast<int>(book.pages.size()) / 2;
        book.marks.push_back(std::move(mark));
        for (const book_section& section : chapter.sections) {
            paginate(section, book.pages);
        }
    }
    for (std::size_t i = 0; i < book.pages.size(); ++i) {
        book.pages[i].number = static_cast<int>(i) + 1;
    }
    return book;
}
