#pragma once

// What game code and the network client (src/net/) share, so neither depends
// on the other. Game code pushes net_commands and reads online_view, the way
// it pushes audio_events: it never talks to the network itself.

#include "game/bag_place.h"
#include "game/ball_kind.h"
#include "game/place_definition.h"
#include "game/effects.h"
#include "game/flight_cursor.h"
#include "game/golfer.h"
#include "game/golf_cart.h"
#include "game/loadout.h"
#include "game/movement_step.h"
#include "game/save_data.h"
#include "game/sent_setup.h"
#include "game/spare_ball.h"
#include "game/shot_simulation.h"
#include "physics/cart_dynamics.h"
#include "physics/vector_math.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

// Picked from the menu, fixed until the player returns to it. Offline uses
// the local save; online uses progress from the server. They never mix.
enum class play_mode {
    offline,
    online
};

enum class motion_mode {
    idle,
    walk,
    cart,     // at the wheel of their own cart
    ride,     // in the passenger seat of another player's cart
    address,  // stood over their ball, setting the shot up
    swing     // swinging: since this motion's server time
};

// The mode a coded number (a row, a reducer argument) names, or nullopt.
inline std::optional<motion_mode> motion_mode_from_index(const int index) {
    return index >= 0 && index <= static_cast<int>(motion_mode::swing) ? std::optional<motion_mode>(static_cast<motion_mode>(index))
                                                                       : std::nullopt;
}

// Whether a player in `mode` is at their ball setting up a shot.
inline bool at_ball(const motion_mode mode) {
    return mode == motion_mode::address || mode == motion_mode::swing;
}

// Whether a player in `mode` is sat in a cart, driving it or riding along.
inline bool in_cart(const motion_mode mode) {
    return mode == motion_mode::cart || mode == motion_mode::ride;
}

// Where a player is and how they are moving: enough for others to carry the
// movement on between updates (extrapolate_motion).
struct net_motion {
    motion_mode mode = motion_mode::idle;
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    float speed = 0.0f;      // world units/s along yaw; negative walks backwards
    float turn_rate = 0.0f;  // rad/s, positive turns towards +X like yaw
    // Not sent: getting on or off a cart road changes the intent, so the
    // server judges each stretch's road XP on one kind of ground.
    bool on_road = false;
    double client_time = 0.0;  // monotonic motion id, echoed by the server
    sent_setup setup;          // at_ball: the setup they stand to; else none
    bool crouched = false;     // on foot: crouched reading the green (game/green_read.h)
};

// Where `motion` carries a player after `seconds` at its speed and turn
// rate, keeping its height. Clients draw others with it; the server pays
// movement XP for the path it traces.
inline glm::vec3 extrapolate_motion(const net_motion& motion, const float seconds) {
    if (std::abs(motion.turn_rate) < 0.0001f) {
        return motion.position + yaw_direction(motion.yaw) * (motion.speed * seconds);
    }
    // The arc a constant speed and turn rate trace from yaw to yaw + turn.
    const float radius = motion.speed / motion.turn_rate;
    const float start = motion.yaw;
    const float end = motion.yaw + motion.turn_rate * seconds;
    return motion.position + glm::vec3(std::cos(start) - std::cos(end), 0.0f, std::sin(end) - std::sin(start)) * radius;
}

enum class net_command_type {
    motion,
    take_shot,
    tee_up,
    place_practice_ball,
    claim_collectible,
    use_item,
    offer_dap,
    accept_dap,
    pick_up_ball,
    play_ball,
    open_tee_book,
    book_tee,
    cancel_tee,
    take_bus,
    return_to_hub,
    start_booked_round,
    leave_group,
    give_up_hole,
    board_cart,
    leave_cart,
    right_cart,
    set_flag,
    god_strike,
    place_bag,
    take_club,
    set_golfer,
    ride_motion,
    take_wheel,
    leave_wheel,
    open_round_history
};

// The server's reducers that net_commands call, by name: a refusal
// (reducer_failure) names the one it came from.
inline constexpr const char* reducer_update_motion = "update_motion";
inline constexpr const char* reducer_take_shot = "take_shot";
inline constexpr const char* reducer_tee_up = "tee_up";
inline constexpr const char* reducer_place_practice_ball = "place_practice_ball";
inline constexpr const char* reducer_claim_collectible = "claim_collectible";
inline constexpr const char* reducer_offer_dap = "offer_dap";
inline constexpr const char* reducer_accept_dap = "accept_dap";
inline constexpr const char* reducer_use_item = "use_item";
inline constexpr const char* reducer_pick_up_ball = "pick_up_ball";
inline constexpr const char* reducer_play_ball = "play_ball";
inline constexpr const char* reducer_give_up_hole = "give_up_hole";
inline constexpr const char* reducer_leave_group = "leave_group";
inline constexpr const char* reducer_take_wheel = "take_wheel";
inline constexpr const char* reducer_leave_wheel = "leave_wheel";
inline constexpr const char* reducer_board_cart = "board_cart";
inline constexpr const char* reducer_leave_cart = "leave_cart";
inline constexpr const char* reducer_right_cart = "right_cart";
inline constexpr const char* reducer_set_flag = "set_flag";
inline constexpr const char* reducer_god_strike = "god_strike";
inline constexpr const char* reducer_place_bag = "place_bag";
inline constexpr const char* reducer_take_club = "take_club";
inline constexpr const char* reducer_set_golfer = "set_golfer";
inline constexpr const char* reducer_update_ride = "update_ride";
// Answered by the tee book alone: the client numbers each request (net_client).
inline constexpr const char* reducer_open_tee_book = "open_tee_book";

// A golfer as their player row has them (set_golfer): their hand, natural
// shape (natural_shape_unset until picked) and favourite colour (the
// favourite_colour setting's value: 0 picks one by account, game/gear_paint.h).
struct golfer_row {
    handedness hand = handedness::right;
    std::uint8_t natural = natural_shape_unset;
    std::uint8_t colour = 0;
    std::string title;  // an earned achievement giving a title, empty for none
};
inline bool operator==(const golfer_row& a, const golfer_row& b) {
    return a.hand == b.hand && a.natural == b.natural && a.colour == b.colour && a.title == b.title;
}
inline bool operator!=(const golfer_row& a, const golfer_row& b) {
    return !(a == b);
}

// One outbound intent. Only the fields named for its type are meaningful.
struct net_command {
    net_command_type type = net_command_type::motion;
    // motion: the fixed steps taken since the last (first_step on, the first
    // on foot from `start`), and where they leave me (`motion`).
    std::vector<move_run> runs;
    std::uint64_t first_step = 0;
    std::int64_t first_time_ms = 0;  // the shared-clock time of the first step (game/step_timeline.h)
    glm::vec3 start{0.0f};
    std::uint64_t last_step = 0;  // local only: my last fixed step at this motion
    glm::vec3 placed{0.0f};       // local only: predicted_motion::placed
    std::optional<cart_state> cart_prediction;  // local only: the state when this motion was queued
    net_motion motion;           // motion; ride_motion: my cart's driver's seat as I drive it
    shot_setup shot;             // take_shot
    int stroke = 0;              // take_shot: the stroke this shot is, from 1
    std::vector<int> flags_out;  // take_shot: the holes whose flag I have out
    std::size_t hole_index = 0;  // tee_up, set_flag
    bool flag_out = false;       // set_flag
    bool knock_out = false;      // god_strike: knock me out, not daze me
    bag_place bag;               // place_bag: where to
    std::string club_id;         // take_club
    golfer_row golfer;           // set_golfer
    bool give_up = false;        // tee_up: giving up the hole my ball is in play on
    std::string collectible_id;  // claim_collectible
    std::string item_id;         // use_item
    std::string course_id;       // book/list (open_tee_book: the client gives each its own request number)
    std::int64_t scheduled_at = 0; // UTC microseconds, book_tee
    std::uint64_t room_id = 0;     // booking/travel/leave: room where intent originated
    std::uint64_t reservation_id = 0; // expected current booking (0: none)
    std::uint64_t target_account = 0; // offer_dap: whom; accept_dap: whose offer
    bool takes_cart = false;       // book_tee: my cart or my bag on my back for the round
    std::uint64_t cart_owner = 0;  // board_cart: whose cart's passenger seat; right_cart: whose cart
    std::uint64_t ball_id = 0;     // play_ball: the spare to play; pick_up_ball: the spare to lift, 0 the ball in play
    std::uint64_t before_id = 0;   // open_round_history: the rounds before this row (0: the newest)
    std::uint64_t request_id = 0;  // open_round_history: my number for the request
};

// Where the connection to the server is.
enum class net_status {
    signed_out,
    signing_in,
    waiting_for_browser,
    connecting,
    connected,
    failed  // see net_client::failure()
};

// The server's tables, views and reducers as this game knows them. The
// module reports its own (the server_protocol view) and the client plays
// only on a server with the same, else asks for an update
// (net_failure_outdated_game). Bump it with every change to the module's
// tables, views or reducers; the server_protocol view itself never changes.
inline constexpr std::uint32_t protocol_version = 41;
inline constexpr const char* online_hub_course = "practice_ground";

// The failure ids the bridge and the client give (src/net/stdb_bridge.h,
// net_client), besides the server's (server_errors.h). One per line: a test
// reads them.
inline constexpr const char* net_failure_not_connected = "not_connected";
inline constexpr const char* net_failure_sign_in_cancelled = "sign_in_cancelled";
inline constexpr const char* net_failure_sign_in_timed_out = "sign_in_timed_out";
inline constexpr const char* net_failure_browser_failed = "browser_failed";
inline constexpr const char* net_failure_sign_in_failed = "sign_in_failed";
inline constexpr const char* net_failure_no_stored_sign_in = "no_stored_sign_in";
inline constexpr const char* net_failure_connect_failed = "connect_failed";
inline constexpr const char* net_failure_connection_rejected = "connection_rejected";
inline constexpr const char* net_failure_connection_lost = "connection_lost";
inline constexpr const char* net_failure_subscription_failed = "subscription_failed";
inline constexpr const char* net_failure_request_failed = "request_failed";
inline constexpr const char* net_failure_outdated_game = "outdated_game";
inline constexpr const char* net_failure_content_mismatch = "content_mismatch";
// The server knocked me out (a ball or lightning): it has ended my presence and
// my session, and the game returns to the menu with a message.
inline constexpr const char* net_failure_knocked_out = "knocked_out";

// A reducer the server refused, with its server_errors.h id.
struct reducer_failure {
    std::string reducer;
    std::string error;
};

// What redeem_link_code did (the my_link_status view). One per line: a test
// reads them.
inline constexpr const char* link_result_linked = "linked";
inline constexpr const char* link_result_invalid_code = "invalid_code";
inline constexpr const char* link_result_too_many_attempts = "too_many_attempts";
inline constexpr const char* link_result_same_account = "same_account";
inline constexpr const char* link_result_has_progress = "has_progress";

// Link codes: what create_link_code makes and redeem_link_code takes.
inline constexpr int link_code_length = 8;
// No 0/O or 1/I, which are easy to mix up when typed from the screen.
inline constexpr const char* link_code_alphabet = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";

// The persistent course world I am in; population is uncapped.
// Book rows use UTC microseconds and the explicit world id.
struct tee_slot_info {
    std::uint64_t slot_id = 0;
    std::string course_id;
    std::uint32_t world_id = 0;
    std::uint64_t room_id = 0;
    std::int64_t scheduled_at = 0;
    int booked_count = 0;
};
struct tee_reservation_info {
    std::uint64_t reservation_id = 0;
    std::uint64_t slot_id = 0;
    std::int64_t started_at = 0;
    bool grouped = false;
    bool completed = false;
    std::uint64_t revision = 0;
    std::string course_id;
    std::uint32_t world_id = 0;
    std::uint64_t room_id = 0;
    std::int64_t scheduled_at = 0;
    bool takes_cart = false;  // chosen with the booking: my own cart for the round
};
// One booked group on the hub's departure board: when it leaves, where to and
// who is in it (server rows, the next `server.departure_board_rows`).
struct departure_info {
    std::uint64_t slot_id = 0;
    std::string course_id;
    std::int64_t scheduled_at = 0;
    std::vector<std::string> names;
};

struct online_room {
    std::uint64_t room_id = 0;
    std::string course_id;
    int player_count = 0;
    std::uint32_t world_id = 1;
    place_kind kind = place_kind::course;
};

// Server times are microseconds since the Unix epoch, on the server's clock.
inline float server_seconds_between(const std::int64_t earlier, const std::int64_t later) {
    return static_cast<float>(static_cast<double>(later - earlier) / 1000000.0);
}

// A player in my room, me included: their room_member, player and
// avatar_motion rows.
struct room_player {
    std::string name;
    // As a golfer (their player row): their hand, natural shape (unset
    // until picked) and favourite colour.
    handedness hand = handedness::right;
    std::uint8_t natural_shape = natural_shape_unset;
    std::uint8_t favourite_colour = 0;
    std::string title;  // an earned achievement giving a title, empty for none
    std::uint64_t group_id = 0;  // 0: none
    std::vector<int> round_strokes;    // per hole this round, 0: not played
    bool round_started = false;
    // Where the server last accepted them, and when (server time).
    std::optional<net_motion> motion;
    std::int64_t motion_at = 0;
};

// A player's ball (the ball row): in play on its hole, or in its cup until
// they pick it up.
struct room_ball {
    int hole = 0;
    glm::vec3 position{0.0f};
    int stroke_count = 0;
    bool in_cup = false;
    ball_kind kind = ball_kind::scored;
    int tee_mat = -1;
};

// A tee is in use while another player's ball waits on it: they teed up on
// that hole and have not hit their tee shot. Nobody else tees up there until
// then: the server's tee_up refuses it, and the client before asking.
inline bool tee_in_use(const std::map<std::uint64_t, room_ball>& balls, const std::uint64_t me, const int hole,
    const bool practice_ground = false) {
    for (const auto& [account_id, ball] : balls) {
        if (account_id != me && (practice_ground ? ball.tee_mat : ball.hole) == hole && ball.stroke_count == 0 && !ball.in_cup && (ball.kind == ball_kind::scored || practice_ground)) {
            return true;
        }
    }
    return false;
}

// A shot the server played (a shot_event row): every client plays it from
// these inputs (its record, the golfer as the server played them, the
// flags then), and it rests where the server says.
struct room_shot {
    std::uint64_t account_id = 0;
    int hole = 0;
    int stroke = 0;
    shot_record record;
    golfer_profile golfer;
    std::vector<int> flags_out;
    glm::vec3 rest{0.0f};
    bool holed = false;
};

// A ball in flight met a golfer or a cart (a ball_contact_event row): the
// shot it belongs to and the contact, which every client replays it with
// (replay_contacts) in `index` order.
struct room_contact {
    std::uint64_t account_id = 0;  // the shooter
    int hole = 0;
    int stroke = 0;
    int index = 0;
    flight_contact contact;
};

// A player's bag in my room and the club in their hand (a player_bag row).
struct room_bag {
    bag_place place;
    std::string club_in_hand;
};

// A player's golf cart in my room (a golf_cart row), mine included: where
// it was parked or last driven (game/golf_cart.h cart_pose), and who rides
// in either seat, and which motion placed it.
struct room_cart {
    glm::vec3 position{0.0f};
    float yaw = 0.0f;
    std::uint64_t passenger = 0;  // 0: nobody
    cart_condition condition = cart_condition::upright;
    std::uint64_t driver = 0;
    double motion_id = 0.0;
};

// The cart I ride in as its driver drives it, for me alone (my ride_motion
// row): their motion at its wheel, sent far more often than their room
// motion, and when the server had it.
struct room_ride {
    std::uint64_t owner = 0;
    net_motion motion;
    std::int64_t motion_at = 0;
};

// A golf_cart row's condition as sent (cart_condition's number), or nullopt
// when it is none.
inline std::optional<cart_condition> cart_condition_from_number(const std::uint8_t number) {
    if (number > static_cast<std::uint8_t>(cart_condition::sunk)) {
        return std::nullopt;
    }
    return static_cast<cart_condition>(number);
}

// Lightning struck a golfer in my room (a lightning_strike_event row): where
// the bolt came down, for the sky to draw. The outcome is in the rows it made.
struct room_strike {
    std::uint64_t account_id = 0;
    glm::vec3 position{0.0f};
};

// Another player's use of an item the server accepted (an item_use_event row).
struct room_item_use {
    std::uint64_t account_id = 0;
    std::string item_id;
};

// The latest server data the game reads in online mode. Only ever filled from
// the server (net_client, and receive_online_progress in game/mode_dispatch.h).
// A persistent paired row, never an event to replay on subscription.
struct room_dap {
    std::uint64_t id = 0;
    std::uint64_t first = 0;
    std::uint64_t second = 0;
    std::int64_t started_at = 0; // server UTC microseconds
    glm::vec3 first_position{0.0f};
    glm::vec3 second_position{0.0f};
};

// An open dap offer, keyed by its asker: one each, replaced by their next.
struct room_dap_offer {
    std::uint64_t asker = 0;
    std::uint64_t target = 0;
    std::uint64_t room = 0;
    std::int64_t expires_at = 0; // server UTC microseconds
};

struct online_view {
    std::map<std::uint64_t, room_dap> daps;
    std::map<std::uint64_t, room_dap_offer> dap_offers;
    net_status status = net_status::signed_out;
    std::uint64_t account_id = 0;  // 0 until my account arrives
    std::string display_name;      // empty until claimed
    // My player row's golfer, as the server keeps it with my account; nullopt
    // until the row arrives. Read from my own subscription, never my room's.
    std::optional<golfer_row> golfer;
    std::optional<tee_reservation_info> reservation;
    std::map<std::uint64_t, tee_slot_info> tee_slots;
    std::vector<departure_info> departures;  // by time; the board's
    // The tee book's booked counts (`tee_slots`: a row only for a booked time) for
    // `book_course_id`, as the server last confirmed them by answering the latest
    // open_tee_book request. Counts of another course, or from an older request,
    // never appear; a course never answered has no counts, which is not zero.
    std::string book_course_id;
    bool book_ready = false;  // `tee_slots` are confirmed counts for `book_course_id`
    // The server still follows that course for me, so `tee_slots` change as its
    // rows do. False once it follows another: they are the last confirmed, kept
    // for the book to show as old.
    bool book_live = false;
    // How many answers and refusals of the latest request have arrived this
    // session; a menu compares them with their values when it asked. A refusal
    // leaves the last counts as they were; `book_error` is its server_errors.h id.
    std::uint64_t book_answers = 0;
    std::uint64_t book_refusals = 0;
    std::string book_error;
    std::optional<online_room> room;
    // Counts changes to my ball row and my spares, which a ball request waits on.
    std::uint64_t ball_updates = 0;
    bool room_ready = false;  // the current room subscription has applied
    // Everyone in my room by account id, me included; their balls; how many
    // players each group has; their carts.
    std::map<std::uint64_t, room_player> players;
    std::map<std::uint64_t, room_ball> balls;
    // Every player's spares in my room by row id (practice_ball rows).
    std::map<std::uint64_t, spare_ball> spare_balls;
    std::map<std::uint64_t, int> group_sizes;
    std::map<std::uint64_t, room_cart> carts;  // by owner
    // The bodies lying in my room by row id (body rows): knocked-out golfers,
    // whoever they are, until they expire.
    std::map<std::uint64_t, fallen_body> bodies;
    std::map<std::uint64_t, loadout> loadouts;  // by account, as their player_loadout rows have it
    std::map<std::uint64_t, room_bag> bags;     // by account
    std::optional<room_ride> ride;              // riding in another's cart: its driver's ride_motion to me
    std::vector<int> flags_out;                 // the holes whose flag is out in my room
    // Shots, others' item uses and refused gameplay reducers that arrived
    // and the game has not taken yet, oldest first.
    std::vector<room_shot> shots;
    std::vector<room_contact> contacts;
    std::vector<room_item_use> item_uses;
    std::vector<room_strike> strikes;
    std::vector<reducer_failure> refusals;
    // The server's clock now, as near as this client can tell (from its own
    // avatar_motion rows); 0 until known.
    std::int64_t server_now = 0;
    // The timed effects of what I used, as the server runs them.
    std::vector<active_effect> effects;
    save_data progress;  // my online progress, shaped like the offline save
    bool progress_received = false;  // false until the server's first snapshot
    // Collectibles claimed but not answered yet, oldest first: not offered
    // again until the progress shows them claimed or the claim is refused.
    std::vector<std::string> pending_claims;
    // My round history as far as the book has read it (my_round_history, a
    // page at a time), by row id: newer rounds have larger ids. A page the
    // view lets go of stays here until the session ends.
    std::map<std::uint64_t, played_round> history;
    std::uint64_t history_request = 0;   // my latest open_round_history's number, 0 none
    std::uint64_t history_answered = 0;  // the request my_history_page answers
    std::uint64_t history_before = 0;    // that page's before_id (0: the newest)
};
