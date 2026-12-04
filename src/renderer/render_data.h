#pragma once

// Everything the renderer draws in one frame, built by core/render_frame from
// game state. Plain data; the renderer never reads game state itself.

#include "game/course_definition.h"
#include "game/pixel_icon.h"
#include "game/play_area.h"
#include "game/lighting_loader.h"
#include "game/remote_players.h"
#include "game/scorecard.h"
#include "game/tee_box.h"
#include "game/vignette_strength.h"
#include "physics/tree_body.h"
#include "profiling/profiling.h"
#include "renderer/cart_batch.h"
#include "renderer/god_menu_overlay.h"
#include "renderer/lying_body.h"
#include "renderer/menu_overlay.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/render_mesh.h"

#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

struct render_fences;  // renderer/fence_batch.h
struct render_floodlights;  // renderer/floodlight_batch.h
struct grass_field;   // renderer/grass_field.h
struct render_water;   // renderer/water_batch.h
struct render_hole_signs;  // renderer/hole_sign_batch.h
struct course_map_sheet;   // renderer/course_map_sheet.h

// The golfer's book (core/book.h, renderer/book_overlay.h). A page holds
// lines (a name and its figure, or a heading), skill tiles or passport
// stamps, as many as book_page_lines, book_page_skills and book_page_stamps.
inline constexpr int book_page_lines = 14;
inline constexpr int book_skill_columns = 3;
inline constexpr int book_page_skills = book_skill_columns * 7;
inline constexpr int book_stamp_columns = 2;
inline constexpr int book_page_stamps = book_stamp_columns * 4;
struct render_book_line {
    std::string text;
    std::string value;
    bool heading = false;
};
// A skill's icon and level; pointed at, its tooltip names it and says the rest.
struct render_book_skill {
    pixel_icon icon;
    std::string level;
    std::string name;
    std::vector<std::string> about;
};
// A course played, stamped in the passport: its name over one or two lines,
// then how often, in one of the inks.
struct render_book_stamp {
    std::vector<std::string> lines;
    int ink = 0;
};
struct render_book_page {
    std::string title;
    std::vector<render_book_line> lines;
    std::vector<render_book_skill> skills;
    std::vector<render_book_stamp> stamps;
    int number = 0;  // from 1; 0 past the last page
};
// A bookmark: where a chapter starts, its tooltip `name`.
struct render_book_mark {
    pixel_icon icon;
    std::string name;
    int spread = 0;
};
struct render_book {
    float openness = 0.0f;  // 0 out of view and shut, 1 held open
    render_book_page left;
    render_book_page right;
    std::vector<render_book_mark> marks;  // top to bottom
    int mark = 0;  // the chapter it is open at
    std::optional<glm::vec2> cursor;  // the freed cursor, overlay clip space
};

// One square of the effect shelf (game/effect_shelf.h), its words resolved:
// `icon` names its art (renderer/effect_icons.h), `seconds` is empty while it
// lasts as long as it is equipped, and the hover's tooltip shows the name,
// the description (empty for an item) and what it changes.
struct render_effect_square {
    std::string icon;
    bool harmful = false;
    std::string seconds;
    std::string name;
    std::string description;
    std::vector<std::string> changes;
};

struct render_xp_drop {
    pixel_icon icon;  // its skill's
    std::int64_t xp = 0;
    float progress = 0.0f;  // 0 when it appears, 1 when it disappears
};

// My shot's number over my ball (game/shot_number.h): `label` in a box
// `half_height` high (overlay clip units), `rise` above where the ball is
// seen, at `alpha`; a crit in the crit's colour.
struct render_shot_number {
    glm::vec3 position{0.0f};
    std::string label;
    bool crit = false;
    float half_height = 0.0f;
    float lift = 0.0f;  // clip units over where it lands, falling to none
    float alpha = 1.0f;
};

// A dot of the green's read, at `alpha` (renderer/osd_overlay.h).
struct render_read_dot {
    glm::vec3 position{0.0f};
    float alpha = 0.0f;
};

// A name over another player's head (world position of the tag), coloured
// by what they are to me.
enum class bag_pictogram {
    cart,
    back,
    ground
};

// My bag's club picker open: the clubs' labels in bag order, the one it
// highlights and the one in my hand.
struct render_club_picker {
    std::vector<std::string> labels;
    std::size_t highlighted = 0;
    std::size_t in_hand = 0;
};

// A bag set down: standing at `position` (its bottom, on the ground),
// its pocket facing along `yaw`.
struct render_ground_bag {
    std::string model;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    gear_paint paint;  // its owner's
};

// A bag or club being handled (game/bag_handling.h): its model on its way
// from one frame to another, `t` (0 to 1, eased) of the way along, lifted
// `arc` over the straight way at the middle.
struct render_handled_prop {
    std::string model;
    std::optional<gear_paint> paint;  // a bag's owner's; none for a club
    glm::mat4 from{1.0f};
    glm::mat4 to{1.0f};
    float t = 0.0f;
    float arc = 0.0f;
    float club_loft_degrees = 0.0f;
};

struct render_name_tag {
    glm::vec3 position{0.0f};
    std::string name;
    player_relationship relationship = player_relationship::unknown;
    std::string prompt;  // over the name: their dap offer to me, while I can take it
};

// A shot's flight line, mine or another player's (game/flight_line.h).
struct render_flight_line {
    std::vector<glm::vec3> points;
    glm::vec3 color{0.0f};
    float alpha = 0.0f;
};

// A hole on the course map: its number, placed along its line of play (tee,
// the hole's interior control points, pin), and its tee box, if it has one.
struct render_map_hole {
    std::string number;
    std::vector<glm::vec3> line_of_play;
    std::optional<tee_box> tee;
};

// How the frame's shadows fall (lighting.glsl's `shadow`): blob shadows
// (blob_shadow.vert) and the land's shadow at low sun (sun_shadow).
struct render_shadows {
    float sun_share = 0.0f;    // how much of their shadow the sun casts, 0..1 (sun_shadow_share)
    float night_share = 0.0f;  // a blob's strength with no sun
    float max_stretch = 1.0f;  // the longest a blob is cast, in its widths
    float horizon_softness = 0.0f;  // the land's shadow edge, as a sine of the sun's elevation
};

// A light after dark (lighting.glsl's local_light): its light at `position`,
// falling off to nothing at `radius` metres, in a cone along `direction`
// whose edge is at cos `cone_edge_cos` and that is full inside cos
// `cone_full_cos`. A point light has no direction and cosines -2 and -1.
struct render_light {
    glm::vec3 position{0.0f};
    glm::vec3 color{0.0f};  // times its intensity: past 1 it blooms
    float radius = 0.0f;
    glm::vec3 direction{0.0f};
    float cone_edge_cos = -2.0f;
    float cone_full_cos = -1.0f;
    bool fixed_lamp = false;  // a floodlight's: it never moves, so its beam takes shadows (lamp_shadow_pass.h)
};

// A soft dark ellipse on the ground (blob_shadow.vert): its middle at
// `base` on ground facing `normal`, `radius` wide and `stretch` times that
// long away from the sun, `strength` dark at its middle. Uploaded as nine
// packed floats.
struct render_blob_shadow {
    glm::vec3 base{0.0f};
    glm::vec3 normal{0.0f, 1.0f, 0.0f};
    float stretch = 1.0f;
    float radius = 0.0f;
    float strength = 0.0f;
};

// What the weather does to the frame's sky, haze and ground (lighting.glsl's
// `weather` and `wet`; game/weather_lighting.h). Clear and dry leaves all as it is.
struct render_sky_weather {
    float cover = 0.0f;   // of the sky by cloud, 0..1: hides the sun, moon and stars
    float mottle = 0.0f;  // overcast_mottle
    float rainbow = 0.0f;  // a sun shower's rainbow, 0..1
    // The haze (weather_haze in game/weather_lighting.h).
    float haze_gain = 0.0f;
    float haze_distance_share = 1.0f;
    float haze_grey = 0.0f;
    float wet_albedo = 1.0f;  // the ground's colour kept
    float wet_gloss = 0.0f;
    float wet_gloss_power = 1.0f;
    // How the air scatters the night lights (air_scattering in game/weather_lighting.h).
    float scatter_per_meter = 0.0f;
    float scatter_forwardness = 0.0f;
    // The haze's glow towards the sun and its mist (weather_style's).
    float sun_glow = 0.0f;
    float sun_forwardness = 0.0f;
    float mist = 0.0f;
};

// The scene's light this frame, from the sky clock and the lighting palette
// (core/sky_frame.h). The renderer never sees the clock.
// The colours are the palette's (game/lighting_loader.h, lighting_key).
struct render_lighting {
    glm::vec3 sun_direction{0.0f, 1.0f, 0.0f};  // world space, towards the sun
    glm::vec3 sun_color{0.0f};
    glm::vec3 ambient_sky{0.0f};
    glm::vec3 ambient_ground{0.0f};
    glm::vec3 sky_zenith{0.0f};
    float sky_blend = 0.0f;
    glm::vec3 haze_tint{0.0f};
    glm::vec3 horizon_glow{0.0f};
    float horizon_glow_strength = 0.0f;
    glm::vec3 moon_direction{0.0f, -1.0f, 0.0f};  // world space, towards the moon
    float moon_phase = 0.0f;                      // how much of it is lit: 0 new .. 1 full
    float star_visibility = 0.0f;                 // 0..1 (star_visibility in game/lighting_loader.h)
    render_shadows shadows;
    float night_lights = 0.0f;  // how far the night lights are on, 0..1 (night_light_share)
    glm::vec3 lamp_glow{0.0f};  // a floodlight lamp's face: past 1 when on, none by day
    float beam_near_share = 0.0f;  // night_light_style's
    float beam_core_meters = 0.0f;
    // The mist lying low, under the weather (lighting_key's).
    float mist_height_meters = 0.0f;
    float mist_density = 0.0f;
    // The camcorder's (renderer/camcorder_pass.h).
    float exposure = 0.0f;
    float fade = 0.0f;  // 0..1 to black, bus travel's cut (core/tape_tracking.h)
    glm::vec3 white_balance{0.0f};
    float gain_noise = 0.0f;
    float saturation = 0.0f;
    render_sky_weather weather;
};

// Streaks in a box `size` metres across round `center` that wraps as it
// moves, so it never ends (renderer/weather_renderer.h): `count` of them,
// each at its own place in the box moved by `offset` (wrapped within the
// box), drawn from where it is back along `velocity` (m/s) for
// `streak_seconds`, in `color` lit by the light there is (water drops: the
// sky's light seen through them, so they never glow at night but near a
// lamp), `alpha` opaque at most, fading out nearer the camera than `near_fade` metres and towards
// the box's edge, bobbing `tumble` metres at `tumble_phase` radians.
struct render_streaks {
    int count = 0;
    glm::vec3 center{0.0f};
    glm::vec3 size{1.0f};
    glm::vec3 offset{0.0f};
    glm::vec3 velocity{0.0f};
    float streak_seconds = 0.0f;
    glm::vec3 color{0.0f};
    bool water = false;
    float alpha = 0.0f;
    float near_fade = 0.0f;
    float tumble = 0.0f;
    float tumble_phase = 0.0f;
};

// A lightning strike this frame (core/lightning_frame.h). A random one is
// drawn in the sky: its bolt (none when `bolt` is false) from `direction`
// down to the horizon, `bolt_width` wide and wandering up to `bolt_jitter`
// (radians) by `seed`. A real one has a `point` instead (renderer/world_bolt.h):
// a bolt in the world from `world_height` metres over the point down to it,
// at least `world_width` metres wide, wandering `world_wander` of each
// segment. Both are `bolt_brightness` bright in `color`, the clouds lit
// within `glow_radius` of the sky's top by `glow_strength`, all times
// `flash` (0: none).
struct render_lightning {
    glm::vec3 direction{0.0f, 1.0f, 0.0f};
    std::optional<glm::vec3> point;
    float world_height = 0.0f;
    float world_width = 0.0f;
    float world_wander = 0.0f;
    float flash = 0.0f;
    float seed = 0.0f;
    bool bolt = false;
    float bolt_width = 0.0f;
    float bolt_jitter = 0.0f;
    float bolt_brightness = 0.0f;
    float glow_radius = 1.0f;
    float glow_strength = 0.0f;
    glm::vec3 color{0.0f};
};

// A tree species as drawn this frame (game/tree_season.h): its look's name,
// the share of its crowns in leaf, how far they have turned, how fresh
// their spring green still is, the share they hold withered and how many of
// their leaves are falling.
struct render_tree_species {
    std::string name;
    float foliage = 1.0f;
    float turned = 0.0f;
    float fresh = 0.0f;
    float withered = 0.0f;  // game/tree_season.h's withered_share
    float falling = 0.0f;   // leaves_falling: the share of a full crown falling a day
    float falling_withered = 0.0f;  // the share of those withered
};

// The weather's moving things this frame (core/weather_frame.h): rain, the
// wind's specks and how every flag flies.
struct render_weather {
    render_streaks rain;
    render_streaks specks;
    // A flag streams along `flag_wind` (level, its length unused), `flag_lift`
    // of the way from hanging (0) to straight out (1), its waves at
    // `flag_phase` radians and `flag_flap` of its length.
    glm::vec3 flag_wind{0.0f};
    float flag_lift = 0.0f;
    float flag_phase = 0.0f;
    float flag_flap = 0.0f;
    // What roughens the ponds and bends the grass: the wind at its
    // reference height, level, and the rain shown, 0 .. 1.
    glm::vec3 surface_wind{0.0f};
    float surface_rain = 0.0f;
    render_lightning lightning;
};

// The camcorder's burn-in, two lines in the corner (core/vcr_frame.h).
struct render_datestamp {
    std::string time;
    std::string date;
};

// What the VCR's on-screen display says in its corner.
enum class vcr_tag { none, play, pause };

// The camera and the VCR this frame (core/vcr_frame.h).
struct render_vcr {
    vcr_tag tag = vcr_tag::none;
    // Paused: the scene stays the last frame recorded; the tape keeps playing over it.
    bool still_frame = false;
    bool show_datestamp = false;
    render_datestamp datestamp;
    // Offline play, whatever the datestamp setting: which progress the round is for.
    bool show_offline = false;
    // The visual tour's stop, superimposed like a camcorder's title, and its
    // keys along the bottom; empty when none.
    std::string title;
    std::string keys;
};

// The rangefinder's eyepiece (renderer/eyepiece_pass.h): the scene drawn
// again `magnification` times zoomed in a round view, the rest darkened and greyed.
struct render_eyepiece {
    float magnification = 1.0f;
    float surround_brightness = 1.0f;
    float surround_saturation = 1.0f;
};

struct render_data {
    const std::vector<static_prop>* world_props = nullptr;
    // The hub bus boards: its door swings open (renderer/prop_batch.h bus_door_pose).
    bool bus_doors_open = false;
    // False while the game cannot yet tell (online before its clock is known):
    // the doors then stand at `bus_doors_open` rather than swing to it.
    bool bus_doors_settled = true;
    glm::vec3 camera_position{0.0f};
    glm::vec3 camera_target{0.0f, 0.0f, 1.0f};
    float camera_fov_degrees = 0.0f;
    // What I hold, pinned to the camera, is drawn at this field of view in a
    // pass of its own, so the player's setting never changes how it sits in
    // the frame.
    float viewmodel_fov_degrees = 0.0f;

    render_lighting lighting;
    render_weather weather;
    // This frame's glow floors: the palette's, the ball's and ember's risen at night.
    glow_floors glow;
    // Every light this frame (core/light_frame.h); the renderer keeps the
    // nearest few (renderer/scene_lights.h).
    std::vector<render_light> lights;
    // Blobs under the ball, players and carts, cast on the ground this frame.
    std::vector<render_blob_shadow> blob_shadows;
    // The trees' blobs, re-uploaded only when the revision changes.
    const std::vector<render_blob_shadow>* tree_shadows = nullptr;
    std::uint64_t tree_shadows_revision = 0;

    // Scene. Pointers borrow caches owned by app or game_state that outlive
    // the render call; null means "none this frame".
    const grass_field* grass = nullptr;
    const render_static_mesh* terrain_mesh = nullptr;
    const render_static_mesh* material_overlay_mesh = nullptr;
    // What is drawn behind the course, and the haze the scene fades into.
    const course_backdrop* backdrop = nullptr;
    const std::vector<tree_body>* trees = nullptr;
    // The species the trees are of (tree_shape::species): each one's look
    // by name (the palette's trees) and its season on the course's date.
    std::vector<render_tree_species> tree_species;
    // Instance data for `trees` is re-uploaded only when this changes.
    std::uint64_t trees_revision = 0;
    const render_hole_signs* hole_signs = nullptr;  // one at every tee of the area
    const render_fences* fences = nullptr;          // the course world's fences
    const render_floodlights* floodlights = nullptr;  // along every hole of the area
    const render_water* water = nullptr;            // the ponds' surfaces
    bool camera_underwater = false;                 // the scene is seen from under a pond's surface
    float camera_water_level = 0.0f;                // that surface's height, when camera_underwater
    glm::vec3 area_center{0.0f};
    float area_extent = 0.0f;

    bool show_ball = false;
    glm::vec3 ball_position{0.0f};  // the drawn ball's centre (drawn_ball_center)
    glm::vec3 player_position{0.0f};
    float ball_visual_radius_meters = 0.0f;
    // Every cup is a hole cut into its green this wide and deep.
    float cup_radius_meters = 0.0f;
    float cup_depth_meters = 0.0f;
    float pin_visual_height_meters = 0.0f;
    float flagstick_radius_meters = 0.0f;
    // The hole my ball is in play on (its cup and flag; its tee for the
    // course map); unset while my ball is in my pocket or a cup.
    bool show_hole = false;
    glm::vec3 tee_position{0.0f};
    glm::vec3 pin_position{0.0f};
    // Every tee box of the area.
    const std::vector<tee_box>* tee_boxes = nullptr;
    // The pins of every hole on the course but the one being played (whose
    // pin is `pin_position`): a course is one world, so they stay up in a round.
    std::vector<glm::vec3> pin_markers;
    std::vector<float> pin_marker_heights;  // the flagstick's height of each, in metres
    // The cups whose flag is out, and each flagstick lying beside its cup,
    // from its foot to its tip.
    std::vector<glm::vec3> flags_out;
    std::vector<std::pair<glm::vec3, glm::vec3>> lying_flags;
    // The collectibles that can be claimed now.
    std::vector<render_collectible> collectibles;

    // Over my ball, on the OSD (renderer/osd_overlay.h): what my setup would
    // do (game/address_play.h preview_shot), only its start line. The
    // setup's shape in a word, empty for the stock shot.
    std::vector<glm::vec3> osd_line;
    std::string setup_word;
    // Over my ball: the club in my hands and my shoes on the ground.
    std::optional<render_club_pose> my_club;
    std::optional<render_address_feet> address_feet;

    std::vector<render_flight_line> flight_lines;
    float flight_path_width_share = 0.0f;  // of the target's height

    // Sat at my cart's wheel: the cart HUD shows.
    // Every cart drawn whole in the world, mine too while I sit in it.
    std::vector<render_cart> carts;
    // Bags set down on the ground (renderer/bag_batch.h).
    std::vector<render_ground_bag> ground_bags;
    std::vector<render_handled_prop> handled_props;
    // The god menu's view of what is solid near me (renderer/solid_outline.h).
    std::vector<std::pair<glm::vec3, glm::vec3>> solid_outlines;
    // What I smoke and drink while I use it, held before my eyes.
    std::optional<render_item_use> smoking;
    std::optional<render_item_use> drinking;

    // My figure on foot as others see it, drawn into mirrors and the shadow
    // map (renderer/shadow_casters.h); the main camera looks out of its eyes.
    std::optional<render_remote_avatar> my_figure;
    std::optional<dap_hand_pose> dap_hand;
    // Other players in my room (online).
    std::vector<render_remote_avatar> remote_avatars;
    std::vector<render_lying_body> lying_bodies;  // knocked-out golfers' bodies
    std::vector<render_remote_ball> remote_balls;
    std::vector<render_name_tag> name_tags;
    float avatar_eye_height = 0.0f;

    // HUD. The visual tour shows none of it.
    bool show_hud = true;
    // Which progress this round plays for: offline, or the online room.
    std::string mode_label;
    // Over the ball: the swing clock shows the setup's backswing, its hand
    // there or, while the swipe's meter rises, at the meter, on past the
    // top; red once the swipe left is late, and through a downswing started
    // early or late. Until the swing, the strip of setup keys (a text id).
    bool show_swing_clock = false;
    float swing_backswing = 0.0f;
    float swing_backswing_max = 1.0f;  // past 1, the overswing band
    std::optional<float> swing_meter;
    bool swing_mistimed = false;
    // Where my bag is, as the OSD's pictogram shows it; none before a course.
    std::optional<bag_pictogram> bag_shown;
    // The strip of keys at the bottom (a text id): at address, the setup's;
    // at a cart seat's door, walking in to sit.
    const char* key_hints = nullptr;
    // At my bag: its keys, and with its picker open the picker and its keys.
    bool show_bag_hints = false;
    std::optional<render_club_picker> club_picker;
    // Something in reach that F acts on (game_state.h interact_available).
    bool show_interact_prompt = false;
    // F at another tee with my ball in play: the question asked; empty when none.
    std::string give_up_label;
    std::string selected_club_label;  // short, e.g. "7I"
    std::string selected_club_name;
    std::optional<render_god_menu> god_menu;  // while open (core/god_menu.h)
    // The rangefinder held up (game/rangefinder.h): its eyepiece, its
    // reading and the wind.
    bool show_rangefinder = false;
    std::string rangefinder_distance_label;    // "152", or dashes at the sky
    std::string rangefinder_height_label;      // "+4M", "-7M", "0M"; empty at the sky
    std::string rangefinder_plays_like_label;  // "PLAYS 156M"; empty at the sky
    std::optional<glm::vec3> rangefinder_flag;  // the flagstick's foot, while locked onto it
    bool rangefinder_lock_lit = false;         // the lock ring round the reticle, flashing at first
    render_eyepiece rangefinder_eyepiece;
    std::string rangefinder_wind_label;        // "4.5 M/S"
    // The way the wind blows, radians off straight ahead of the view,
    // positive to the left (as yaw); nullopt in still air.
    std::optional<float> rangefinder_wind_angle;
    bool show_course_map = false;
    // The course map: the XZ outline around every hole's ribbon and zones
    // (play_area::holes_outline) that it turns and fits to its paper, the
    // ground printed on it (built once per course), and each hole's number
    // along its line of play.
    std::vector<glm::vec3> course_map_outline;
    const course_map_sheet* course_map = nullptr;
    std::vector<render_map_hole> map_holes;
    // Metres per world unit, for the map's scale bar.
    float map_meters_per_unit = 1.0f;
    // My bag, when it is not on my back.
    std::optional<glm::vec3> map_bag_position;
    bool show_scorecard = false;
    bool show_course_results = false;
    scorecard_data scorecard;
    // The one notice in the HUD box, for a moment: a refusal (error), or a
    // status such as progress waiting on the server or a rules consequence.
    std::string notice_label;
    message_severity notice_severity = message_severity::status;
    // Why lighting.json or picture.json is not shown (core/look_tuning.h),
    // drawn as the notice with or without the HUD.
    std::string look_notice;
    std::optional<render_book> book;
    std::vector<render_xp_drop> xp_drops;
    // The effect shelf beside the club label, newest first, and the freed
    // mouse's place in overlay clip space while the right button is held on
    // foot: the square under it shows its tooltip (renderer/effect_shelf_overlay.h).
    std::vector<render_effect_square> effect_squares;
    // The coloured screen edges to draw under the HUD (game/vignette_strength.h).
    std::vector<vignette_look> vignettes;
    std::optional<glm::vec2> effect_cursor;
    std::optional<render_shot_number> shot_number;
    // The paces counted so far, popped up ahead of my eyes as a shot's
    // number is (game/pacing.h).
    std::optional<render_shot_number> pace_number;
    // Crouched on a green: its slope's dots on the OSD (game/green_read.h).
    std::vector<render_read_dot> green_read_dots;
    render_startup_menu startup_menu;

    // The tape (renderer/tape_pass.h); looks only, never read by gameplay.
    float clock_seconds = 0.0f;  // since start, wrapped so it keeps its precision
    float tape_tracking = 0.0f;  // 0..1 tracking noise (core/tape_tracking.h)
    render_vcr vcr;

    // Developer overlay (Ctrl).
    bool show_fps = false;
    std::string fps_label;
    const frame_profile* profile_summary = nullptr;  // app-owned overlay average
    std::uint64_t sync_breaches = 0;
};
