#pragma once

// Player settings (master and music volume, field of view, ...): which settings exist
// and their ranges come from assets/interface/settings.json; the player's values
// live in their own file next to the save, not in it, because the save is offline
// progress and settings apply online too. A golfer setting (the natural
// shot) is shown with them but kept with the golfer's progress, never in
// that file. A setting is a whole number
// stepped between a minimum and a maximum, or an action carried out from its
// tile (opening the music folder); the settings screen
// (core/settings_menu.h) lists every definition in file order.

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

inline constexpr const char* setting_definitions_path = "interface/settings.json";

// The settings code applies; load_game_content refuses a definitions file
// without them.
inline constexpr const char* setting_master_volume = "master_volume";  // every sound, music included
inline constexpr const char* setting_music_volume = "music_volume";
inline constexpr const char* setting_radio_volume = "radio_volume";  // the cart radio, on top of master
inline constexpr const char* setting_field_of_view = "field_of_view";  // the gameplay camera's, in degrees
inline constexpr const char* setting_mouse_sensitivity = "mouse_sensitivity";  // percent of the tuning's mouse look
inline constexpr const char* setting_fullscreen = "fullscreen";  // 0 windowed, 1 borderless fullscreen
// Which of picture.json's scene_lines presets the picture is drawn at (0 the standard).
inline constexpr const char* setting_scene_resolution = "scene_resolution";
inline constexpr const char* setting_tape_wear = "tape_wear";    // from a fresh tape (min) to a worn one (max)
inline constexpr const char* setting_datestamp = "datestamp";    // 0 off, 1 the camcorder's date and time in the corner
inline constexpr const char* setting_interact_prompt = "interact_prompt";  // 0 off, 1 the F key shown when F would act
inline constexpr const char* setting_handedness = "handedness";  // 0 right-handed, 1 left-handed
// 0 any, else the paint my bag and cart wear (game/gear_paint.h).
inline constexpr const char* setting_favourite_colour = "favourite_colour";
// My shots' tracer: an index into flight_path.colors (game/game_tuning.h).
inline constexpr const char* setting_tracer_colour = "tracer_colour";
// A golfer setting: game/golfer.h natural_shape by its index.
inline constexpr const char* setting_natural_shape = "natural_shape";
// A golfer setting: the title worn, 0 none, else the n-th earned title
// (game/achievements.h earned_titles); its choices are filled in at runtime.
inline constexpr const char* setting_title = "title";

struct setting_definition {
    std::string id;
    std::string label_key;  // string table keys: the tile's title...
    std::string value_key;  // ...and its value, formatted with {value}...
    std::vector<std::string> value_keys;  // ...or one key per step from min to max instead
    int min = 0;
    int max = 0;
    int step = 0;
    int default_value = 0;
    bool golfer = false;  // kept with progress, not in the settings file
    // An action tile instead of a number: what it does (setting_action_*),
    // its value_key shown on it and its hint_key, given {folder}, under the
    // list while it is selected. It has no range and no stored value.
    std::string action;
    std::string hint_key;
    // A list known only at runtime (the titles earned): its shown values,
    // min 0 to max, filled in before the screen shows it ("titles": true).
    bool runtime_values = false;
    std::vector<std::string> value_texts{};
};

// What an action tile does.
inline constexpr const char* setting_action_open_music_folder = "open_music_folder";

// The player's values by setting id. A setting missing here has its default.
using settings_values = std::map<std::string, int>;

// nullopt when the text is not a valid definitions file: every setting
// needs an id, a label, either "value" or "values" (one key per step, the
// range a whole number of steps), min < max, a positive step and a default
// in range, and ids are unique. An action needs an id, a label, a "value"
// and a known "action"; its "hint" is optional.
std::optional<std::vector<setting_definition>> parse_setting_definitions_from_text(const std::string& text);

// Whether `definitions` has every setting the code applies.
bool has_applied_settings(const std::vector<setting_definition>& definitions);

const setting_definition* find_setting(const std::vector<setting_definition>& definitions, const std::string& id);

// The value of `definition`, its default when unset, always in range.
int setting_value(const settings_values& values, const setting_definition& definition);
// Which step from min the value is on (0 at min).
int setting_step_index(const settings_values& values, const setting_definition& definition);
// Where the value sits between min (0) and max (1).
float setting_fraction(const settings_values& values, const setting_definition& definition);
// Moves the value by `steps` steps, clamped to the range.
settings_values adjust_setting(const settings_values& values, const setting_definition& definition, int steps);
// Moves the value by `steps` steps, past either end round to the other.
settings_values cycle_setting(const settings_values& values, const setting_definition& definition, int steps);

// Values for the known settings in the text, clamped to their ranges;
// unknown ids and golfer settings are dropped. nullopt when the text is
// not a settings file.
std::optional<settings_values> parse_settings_from_text(const std::string& text,
                                                        const std::vector<setting_definition>& definitions);
// Every value but the golfer settings'.
std::string settings_to_text(const settings_values& values, const std::vector<setting_definition>& definitions);

// <save_root>/settings.json
std::filesystem::path settings_file_path(const std::filesystem::path& save_root);
// Empty (every default) when the file is missing or unreadable: settings
// are not progress, so a bad file is simply replaced on the next change.
settings_values load_settings(const std::filesystem::path& path, const std::vector<setting_definition>& definitions);
bool write_settings(const std::filesystem::path& path, const settings_values& values,
                    const std::vector<setting_definition>& definitions);
