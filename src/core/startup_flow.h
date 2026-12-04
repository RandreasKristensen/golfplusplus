#pragma once

// Menu flow: main menu, help, settings (core/settings_menu.h), the visual
// tour picker (core/visual_tour.h), the online screens (core/online_menus.h) and the in-round "leave
// the round?" menu, which also opens settings. Turns input
// into state changes plus actions, online requests and UI sounds for app to
// carry out, and builds the menu render data. No SDL and no network: app
// converts the mouse to overlay clip space first, and tells the flow how
// the connection is (online_menu_status). New screens go here.

#include "core/input.h"
#include "game/course_definition.h"
#include "game/game_content.h"
#include "game/golfer.h"
#include "game/hole_data.h"
#include "game/net_types.h"
#include "game/settings.h"
#include "game/text_assets.h"
#include "renderer/menu_overlay.h"
#include "renderer/text_input.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec2.hpp>

// The mouse over a menu this frame, in overlay clip space: where the cursor
// moved to (it selects the tile under it, as hovering), and where the left
// button was pressed.
struct menu_pointer {
    std::optional<glm::vec2> hover;
    std::optional<glm::vec2> click;
};

// The settings screen's place: the selected setting (an index into the
// ones the search matches, BACK after them), the first one shown, and
// what was typed to search.
struct settings_view {
    int selection = 0;
    int scroll = 0;
    std::string search;
};

enum class startup_flow {
    main,
    help,
    settings,
    online_login,          // PLAY ONLINE: signing in, until my account is known
    name_entry,            // a new account picks its name...
    link_code_entry,       // ...or links this login to an account it already has
    link_code_show,        // LINK ANOTHER LOGIN: the code to enter on the other login
    joining,               // join_course sent, waiting for the room
    exit_prompt,           // Escape on the main menu: quit the game? Opens on NO
    natural_shape_picker,  // before a save's first round: its golfer's natural shot
    tour_picker,           // VISUAL TOUR: the course to fly round
    touring,               // the visual tour, until Escape
    playing
};

// Main menu items, top to bottom. LINK ANOTHER LOGIN and SIGN OUT only show
// while signed in.
enum class main_menu_item {
    play_online,
    play_offline,
    visual_tour,
    link_login,
    sign_out,
    help,
    settings,
    quit
};

struct startup_course_option {
    course_definition course;
    int total_par = 0;
    std::optional<render_hole_preview> preview;  // hole 1
    // The holes' playing lengths summed, tee to green along each hole's line
    // of play, in metres: a scorecard's length, not the walk between holes.
    int length_meters = 0;
};

// Everything the menus show, loaded once at startup.
struct startup_catalog {
    std::vector<startup_course_option> courses;
    // What name entry accepts: the font's characters (the server decides
    // which of them a name may use), up to the server's longest name.
    std::string name_chars;
    std::size_t name_max_length = 0;
    std::vector<setting_definition> settings;  // the settings screen's entries
    std::vector<std::string> setting_labels;   // and their names, as shown
};

// How online play is going, as the menus need it. app fills it each frame
// from net_client and game_state::online; the default is a game without
// online play.
struct online_menu_status {
    bool available = false;  // online play is built in and configured
    net_status status = net_status::signed_out;
    bool guest = false;  // signed in anonymously: guests cannot link logins
    std::string failure_id;  // why sign-in or the connection failed; empty when it did not
    std::uint64_t account_id = 0;  // 0 until my account arrives
    std::string name;              // empty until claimed
    std::string room_course_id;    // empty outside a room
    std::string link_code;         // my link code; empty when there is none
    int link_code_minutes_left = 0;
    std::string link_result;       // how the last redeem_link_code went
    std::uint64_t link_results = 0;  // changes with every outcome
    std::vector<reducer_failure> reducer_failures;  // refused this frame
    double clock_seconds = 0.0;  // any running clock: the text cursor blinks with it
};

// Signed in with an account (named or not).
bool signed_in(const online_menu_status& online);

struct startup_flow_state {
    startup_flow flow = startup_flow::main;
    int selection = 0;
    // The course pickers' first row shown (core/menu_controls.h select_course).
    int picker_top_row = 0;
    bool confirm_active = false;
    // 0 = YES, 1 = NO, 2 = SETTINGS, 3 = GIVE UP HOLE (while there is one to
    // give up). Opens on NO so a stray key press never quits a round.
    int confirm_selection = 1;
    // The hole my ball is in play on when the menu opened, which it can give up.
    std::optional<std::size_t> confirm_give_up_hole;
    // The in-round menu shows settings instead.
    bool confirm_settings = false;
    bool confirm_leave_group = false;
    // On a course: the pause menu offers the bus back to the hub, after leave group.
    bool confirm_return_hub = false;
    // The settings screen's, from the main menu or the in-round menu.
    ::settings_view settings_view;
    // The player's settings: app loads them, applies them when a menu
    // reports settings_changed, and saves them. Kept across every screen.
    settings_values settings;
    // Where the music folder is, as its settings tile's hint shows it.
    std::string music_folder;

    // A string table key to show in the screen's message line (errors);
    // empty when none. Cleared when the screen changes.
    std::string message_key;
    // The online screens' text field: a name or a link code.
    text_input_state field;
    // A name, code or link code request was sent and is not answered yet.
    bool waiting = false;
    // When a link code was sent: a change in either means it was answered.
    std::uint64_t account_at_submit = 0;
    std::uint64_t link_results_at_submit = 0;
    course_definition joining_course;
    // The course the natural shot and transport pickers start once picked, and how.
    course_definition picking_for_course;
    play_mode picking_for_play = play_mode::offline;
    // Whether the round starts with my cart (the transport picker's
    // answer; a course without carts has none): app gives it to the game.
    bool takes_cart = true;
    double clock_seconds = 0.0;
};

enum class ui_sound {
    move,
    select,
    back
};

enum class startup_action {
    none,
    quit,
    start_course,
    start_tour
};

// What app asks of net_client for the online screens.
enum class online_request_type {
    begin_silent_login,
    begin_login,
    cancel_login,
    sign_out,
    claim_name,
    redeem_link_code,
    create_link_code,
    join_course,
    leave_room
};

struct online_request {
    online_request_type type = online_request_type::begin_login;
    std::string text;  // claim_name: the name; redeem_link_code: the code; join_course: the course id
};

struct startup_menu_result {
    startup_action action = startup_action::none;
    // Set for start_course and start_tour. The flow stays in the menu until
    // app has started it (see enter_playing, enter_touring), so a course that
    // fails to load keeps the menu.
    course_definition course;
    play_mode play = play_mode::offline;
    // Picked before the course starts (the natural shot picker): app keeps it with progress.
    std::optional<natural_shape> natural;
    std::vector<online_request> requests;
    std::vector<ui_sound> sounds;
    bool settings_changed = false;
    std::string settings_action;  // an action tile chosen (setting_action_*), empty for none
};

struct confirm_menu_result {
    bool leave_group = false;
    bool return_hub = false;
    bool leave_round = false;  // the player confirmed leaving for the main menu
    bool give_up_hole = false;  // the player gave up confirm_give_up_hole
    std::vector<ui_sound> sounds;
    bool settings_changed = false;
    std::string settings_action;  // as startup_menu_result's
};

// Every course, with name entry's rules from the font and the server tuning, and the
// settings screen's entries; no catalog, and the reason, when a course's hole cannot be read.
// A course's length as its scorecard gives it: each hole's tee to green along
// its line of play (the tee, the hole's control points, the pin), summed and
// rounded to whole metres. The walk between holes is not part of it.
int play_length_meters(const std::vector<hole_data>& holes, float meters_per_world_unit);

struct startup_catalog_result {
    std::optional<startup_catalog> catalog;
    std::string error;
};
startup_catalog_result load_startup_catalog(const game_content& content, const text_assets& text);

// `pointer` is this frame's mouse over the menu.
startup_menu_result update_startup_menu(startup_flow_state& state,
                                        const input_state& input,
                                        const menu_pointer& pointer,
                                        const startup_catalog& catalog,
                                        const online_menu_status& online = {});
void enter_playing(startup_flow_state& state);
void enter_touring(startup_flow_state& state);
// Asks for the golfer's natural shot, then starts `course` as `play`
// says; offline Escape returns to the main menu.
void open_natural_shape_picker(startup_flow_state& state, const course_definition& course, play_mode play);
void return_to_main_menu(startup_flow_state& state);
// Back to the online sign-in screen, which shows how the connection is.
void open_online_login(startup_flow_state& state);
// Whether the screen takes typing (a text field, or the settings' search),
// so app turns typing on.
bool wants_text_input(const startup_flow_state& state);

// `give_up_hole`: the hole my ball is in play on, which the menu offers to give up.
void open_confirm_menu(startup_flow_state& state, std::optional<std::size_t> give_up_hole = std::nullopt);
confirm_menu_result update_confirm_menu(startup_flow_state& state,
                                        const input_state& input,
                                        const menu_pointer& pointer,
                                        const startup_catalog& catalog);

render_startup_menu make_startup_menu_render_data(const startup_flow_state& state,
                                                  const startup_catalog& catalog,
                                                  const text_assets& text,
                                                  const online_menu_status& online = {});
render_startup_menu make_confirm_menu_render_data(const startup_flow_state& state,
                                                  const text_assets& text,
                                                  const std::vector<setting_definition>& settings);
