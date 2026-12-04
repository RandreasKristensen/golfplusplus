#pragma once

// A golfer's title as it reads (game/achievements.h): its words from
// "title.<achievement id>", the course named for one earned on a course, and
// the name with the title before or after it in quotes, or joined straight
// onto it, as "title.before", "title.after" and "title.joined" put it.

#include "game/achievements.h"
#include "game/text_assets.h"

#include <map>
#include <string>

// The title's words; empty for none or an id no achievement gives a title.
std::string title_words(const text_assets& text, const achievement_catalog& catalog,
                        const std::map<std::string, std::string>& course_names, const std::string& title);

// `name` wearing `title`; the name alone without one.
std::string titled_name(const text_assets& text, const achievement_catalog& catalog,
                        const std::map<std::string, std::string>& course_names, const std::string& name,
                        const std::string& title);
