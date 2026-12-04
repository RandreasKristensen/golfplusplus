#pragma once

// The C API of golf++'s connection to its SpacetimeDB server, implemented in
// Rust (net/client_bridge, whose src/ffi.rs declares the same types: keep
// both in the same order and layout). Plain data only. Strings are UTF-8
// with a length, not NUL-terminated; strings the bridge hands out stay valid
// until the next stdb_poll. Everything runs on the thread that calls
// stdb_frame_tick, and no call blocks. Only src/net/ includes this.

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct stdb_client stdb_client;

typedef struct stdb_string {
    const char* data;
    size_t len;
} stdb_string;

typedef struct stdb_config {
    stdb_string server_uri;
    stdb_string database;
    stdb_string auth_issuer;
    stdb_string auth_client_id;
    stdb_string auth_scopes;
    stdb_string auth_authorization_endpoint;
    stdb_string auth_token_endpoint;
    // What the browser shows after signing in, and after a sign-in that did
    // not finish (from the game's string table).
    stdb_string page_signed_in;
    stdb_string page_failed;
    bool anonymous;  // connect without signing in (servers with allow_anonymous only)
} stdb_config;

typedef enum stdb_login_method {
    STDB_LOGIN_BROWSER = 0,
    STDB_LOGIN_ANONYMOUS = 1
} stdb_login_method;

typedef enum stdb_event_kind {
    STDB_EVENT_LOGIN_WAITING_FOR_BROWSER = 0,
    STDB_EVENT_LOGIN_FAILED = 1,
    STDB_EVENT_SIGNED_IN = 2,
    STDB_EVENT_CONNECTED = 3,
    STDB_EVENT_DISCONNECTED = 4,
    STDB_EVENT_SUBSCRIPTION_APPLIED = 5,
    STDB_EVENT_SUBSCRIPTION_FAILED = 6,
    STDB_EVENT_ROW = 7,
    STDB_EVENT_REDUCER_FAILED = 8
} stdb_event_kind;

typedef enum stdb_table {
    STDB_TABLE_PLAYER = 0,
    STDB_TABLE_MY_SKILLS = 1,
    STDB_TABLE_MY_GOLFER_PROGRESS = 2,
    STDB_TABLE_MY_COMPLETED_COURSES = 3,
    STDB_TABLE_MY_COLLECTED = 4,
    STDB_TABLE_MY_WORLD_FLAGS = 5,
    STDB_TABLE_ROOM = 6,
    STDB_TABLE_ROOM_MEMBER = 7,
    STDB_TABLE_GOLF_GROUP = 8,
    STDB_TABLE_AVATAR_MOTION = 9,
    STDB_TABLE_BALL = 10,
    STDB_TABLE_SHOT_EVENT = 11,
    STDB_TABLE_ITEM_USE_EVENT = 12,
    STDB_TABLE_MY_ACCOUNT = 13,
    STDB_TABLE_MY_LINK_CODE = 14,
    STDB_TABLE_MY_LINK_STATUS = 15,
    STDB_TABLE_SERVER_PROTOCOL = 16,
    STDB_TABLE_GOLF_CART = 17,
    STDB_TABLE_PLAYER_LOADOUT = 18,
    STDB_TABLE_RUNNING_EFFECT = 19,
    STDB_TABLE_PLAYER_BAG = 20,
    STDB_TABLE_GREEN_FLAG = 21,
    STDB_TABLE_RIDE_MOTION = 22,
    STDB_TABLE_SERVER_CONTENT_HASH = 23,
    STDB_TABLE_TEE_SLOT = 24,
    STDB_TABLE_MY_TEE_RESERVATION = 25,
    STDB_TABLE_DAP = 27,
    STDB_TABLE_PRACTICE_BALL = 28,
    STDB_TABLE_DEPARTURE_BOARD = 29,
    STDB_TABLE_BODY = 30,
    STDB_TABLE_MY_KNOCKOUT_NOTICE = 31,
    STDB_TABLE_BALL_CONTACT_EVENT = 32,
    STDB_TABLE_LIGHTNING_STRIKE_EVENT = 33,
    STDB_TABLE_DAP_OFFER = 34,
    STDB_TABLE_MY_STATISTICS = 35,
    STDB_TABLE_MY_COURSE_RECORDS = 36,
    STDB_TABLE_MY_ACHIEVEMENTS = 37,
    STDB_TABLE_MY_ROUND_HISTORY = 38,
    STDB_TABLE_MY_HISTORY_PAGE = 39,
    STDB_TABLE_MY_TEE_BOOK_STATUS = 26
} stdb_table;

typedef enum stdb_row_change {
    STDB_ROW_INSERT = 0,
    STDB_ROW_UPDATE = 1,  // the row's new value; rows are keyed by their primary key
    STDB_ROW_DELETE = 2
} stdb_row_change;

typedef struct stdb_player {  // also my_account
    uint64_t account_id;
    stdb_string display_name;
    bool online;
    uint8_t hand;           // handedness in game/shot_setup.h
    uint8_t natural_shape;  // natural_shape in game/golfer.h, or natural_shape_unset
    uint8_t favourite_colour;  // game/gear_paint.h, 0 for none
    stdb_string title;         // an earned achievement giving a title (game/achievements.h), empty for none
} stdb_player;

// My progress, through the my_* views: my permanent golfer's.
typedef struct stdb_golfer_skill {  // my_skills
    uint64_t id;
    uint64_t golfer_id;
    stdb_string skill_id;
    int64_t xp;
} stdb_golfer_skill;

typedef struct stdb_golfer_progress {  // my_golfer_progress
    uint64_t golfer_id;
    uint64_t account_id;
    uint32_t scope_id;
    int32_t holes_completed;
} stdb_golfer_progress;

typedef struct stdb_completed_course {  // my_completed_courses
    uint64_t id;
    uint64_t golfer_id;
    stdb_string course_id;
} stdb_completed_course;

typedef struct stdb_collected {  // my_collected
    uint64_t id;
    uint64_t golfer_id;
    stdb_string collectible_id;
    bool repeatable;
    int32_t claim_count;
    int32_t claimed_at_holes_completed;  // -1: never
} stdb_collected;

typedef struct stdb_world_flag {  // my_world_flags
    uint64_t id;
    uint64_t golfer_id;
    stdb_string flag;
} stdb_world_flag;

typedef struct stdb_golfer_statistic {  // my_statistics
    uint64_t id;
    uint64_t golfer_id;
    stdb_string statistic_id;
    int64_t value;
} stdb_golfer_statistic;

typedef struct stdb_golfer_course {  // my_course_records
    uint64_t id;
    uint64_t golfer_id;
    stdb_string course_id;
    int32_t holes_played;
    int32_t rounds_completed;
    int32_t best_round;  // 0: no full card yet
    int32_t best_round_par;
    int32_t round_holes;
} stdb_golfer_course;

typedef struct stdb_achievement {  // my_achievements
    uint64_t id;
    uint64_t account_id;
    stdb_string achievement_id;
} stdb_achievement;

typedef struct stdb_round_history {  // my_round_history: a page, newest first
    uint64_t id;
    uint64_t golfer_id;
    stdb_string course_id;
    const int32_t* strokes;  // per hole, 0: not played
    size_t strokes_count;
} stdb_round_history;

typedef struct stdb_history_page {  // my_history_page: the page my_round_history holds
    uint64_t before_id;
    uint64_t request_id;
} stdb_history_page;

typedef struct stdb_room {
    uint64_t room_id;
    stdb_string course_id;
    int32_t player_count;
    uint32_t world_id;
    uint8_t kind;
} stdb_room;

typedef struct stdb_room_member {
    uint64_t account_id;
    uint64_t room_id;
    uint64_t group_id;  // 0: none
    const int32_t* round_strokes;  // per hole this round, 0: not played
    size_t round_strokes_count;
    bool round_started;
} stdb_room_member;

typedef struct stdb_golf_group {
    uint64_t group_id;
    uint64_t room_id;
    int32_t member_count;
} stdb_golf_group;

// A setup at address as sent (game/sent_setup.h).
typedef struct stdb_setup {
    uint16_t aim;
    int16_t face_open;
    int8_t ball_position;
    uint16_t backswing;
} stdb_setup;

typedef struct stdb_motion {
    uint8_t mode;  // motion_mode in game/net_types.h
    float x;
    float y;
    float z;
    float yaw;
    float speed;
    float turn_rate;
    double client_time;
    stdb_setup setup;  // avatar motion only
    bool crouched;     // avatar motion only
} stdb_motion;

// A run of fixed steps with the same input (game/movement_step.h move_run).
typedef struct stdb_move_run {
    uint8_t kind;  // move_kind
    uint16_t steps;
    int8_t forward;
    int8_t side;
    bool run;
    bool jump;
    uint16_t yaw;
    int16_t steer;
    bool paced;
    bool crouched;
} stdb_move_run;

// The fixed steps a motion carries: numbered on from first_step, the first
// on foot taken from start_*.
typedef struct stdb_steps {
    uint64_t first_step;
    int64_t first_time_ms;  // the shared-clock time of the first step (game/step_timeline.h)
    float start_x;
    float start_y;
    float start_z;
    const stdb_move_run* runs;
    size_t run_count;
} stdb_steps;

typedef struct stdb_avatar_motion {
    uint64_t account_id;
    uint64_t room_id;
    stdb_motion motion;
    int64_t server_time_micros;
} stdb_avatar_motion;

typedef struct stdb_ride_motion {
    uint64_t rider;
    uint64_t owner;
    stdb_motion motion;
    int64_t server_time_micros;
} stdb_ride_motion;

typedef struct stdb_ball {
    uint64_t account_id;
    uint64_t room_id;
    int32_t hole;
    float x;
    float y;
    float z;
    int32_t stroke_count;
    int64_t last_shot_at;  // UTC milliseconds
    bool in_cup;
    uint8_t kind;
    int32_t tee_mat;
} stdb_ball;

// One of a golfer's spare balls (the practice_ball table, game/spare_ball.h).
typedef struct stdb_practice_ball {
    uint64_t id;
    uint64_t account_id;
    uint64_t room_id;
    float x;
    float y;
    float z;
    bool in_cup;
    int64_t placed_at;  // server microseconds
} stdb_practice_ball;

// A knocked-out golfer lying in the room (the body table, game/fallen_body.h).
typedef struct stdb_body {
    uint64_t id;
    uint64_t account_id;
    uint64_t room_id;
    float x;  // the middle of the lying body, on the ground
    float y;
    float z;
    float yaw;  // the way their head points
    int64_t fell_at;  // server microseconds
    int64_t expires_at;
    bool bag_on_back;
    uint8_t colour;  // favourite colour, game/gear_paint.h
    uint8_t hand;    // handedness in game/shot_setup.h
} stdb_body;

typedef struct stdb_golf_cart {
    uint64_t owner;
    uint64_t room_id;
    float x;
    float y;
    float z;
    float yaw;
    uint64_t passenger;  // 0: nobody
    uint8_t condition;   // cart_condition (physics/cart_dynamics.h)
    uint64_t driver;
    double motion_id;
} stdb_golf_cart;

// A setup to play (game/shot_setup.h), and the holes whose flag the
// client has out.
typedef struct stdb_shot {
    int32_t stroke;
    float aim_angle;
    float face_open;
    float ball_position;
    float backswing;
    float strike_timing;
    stdb_string club_id;
    int64_t shot_at;  // UTC milliseconds, on the server's clock as the client estimates it
    const int32_t* flags_out;
    size_t flags_out_count;
} stdb_shot;

// What moved that a shot could meet (game/shot_snapshot.h snapshot_entry).
typedef struct stdb_snapshot_entry {
    uint8_t kind;  // snapshot_kind
    float x;
    float y;
    float z;
    float yaw;
    bool shooter;
    uint64_t account;  // a person's; 0 for anyone else
} stdb_snapshot_entry;

// A golfer's level in a skill, as a shot used it.
typedef struct stdb_skill_level {
    stdb_string skill_id;
    int32_t level;
} stdb_skill_level;

typedef struct stdb_shot_event {
    uint64_t room_id;
    uint64_t account_id;
    int32_t hole;
    stdb_shot shot;
    uint8_t hand;           // handedness
    uint8_t natural_shape;  // the golfer's as the server played it
    float spread_scale;     // likewise
    float club_speed_scale;  // likewise
    const stdb_skill_level* levels;  // likewise, before the shot
    size_t levels_count;
    uint64_t seed;
    const stdb_snapshot_entry* snapshot;
    size_t snapshot_count;
    float start_x;
    float start_y;
    float start_z;
    float rest_x;
    float rest_y;
    float rest_z;
    bool holed;
} stdb_shot_event;

// A ball in flight met a golfer or a cart (the ball_contact_event table,
// game/flight_cursor.h flight_contact): shot (account_id, hole, stroke), contact `index`.
typedef struct stdb_ball_contact {
    uint64_t room_id;
    uint64_t account_id;  // the shooter
    int32_t hole;
    int32_t stroke;
    int32_t index;
    int32_t step;
    uint8_t kind;  // snapshot_kind
    float x;
    float y;
    float z;
    float yaw;
    bool shooter;
    uint64_t account;
    float time;
    float speed_mps;
    float height_m;
} stdb_ball_contact;

// Lightning struck a golfer (the lightning_strike_event table): where the
// bolt came down in room `room_id`.
typedef struct stdb_lightning_strike {
    uint64_t room_id;
    uint64_t account_id;
    float x;
    float y;
    float z;
} stdb_lightning_strike;

typedef struct stdb_dap {
    uint64_t id;
    uint64_t room_id;
    uint64_t first;
    uint64_t second;
    int64_t started_at;
    float first_x;
    float first_y;
    float first_z;
    float second_x;
    float second_y;
    float second_z;
} stdb_dap;

typedef struct stdb_dap_offer {
    uint64_t asker;
    uint64_t room_id;
    uint64_t target;
    int64_t expires_at;
} stdb_dap_offer;

typedef struct stdb_item_use_event {
    uint64_t room_id;
    uint64_t account_id;
    stdb_string item_id;
} stdb_item_use_event;

typedef struct stdb_loadout_mount {
    stdb_string mount;
    stdb_string item_id;
} stdb_loadout_mount;

typedef struct stdb_player_loadout {
    uint64_t account_id;
    stdb_string cart;
    const stdb_loadout_mount* cart_mounts;
    size_t cart_mounts_count;
    stdb_string smokable;
    stdb_string drinkable;
    stdb_string bag;
} stdb_player_loadout;

typedef struct stdb_player_bag {
    uint64_t account_id;
    uint64_t room_id;
    uint8_t place;  // bag_where in game/bag_place.h
    uint8_t seat;   // cart_seat
    uint64_t cart_owner;  // whose cart, 0 their own
    float x;
    float y;
    float z;
    float yaw;
    stdb_string club_in_hand;
} stdb_player_bag;

typedef struct stdb_green_flag {
    uint64_t id;
    uint64_t room_id;
    int32_t hole;
} stdb_green_flag;

typedef struct stdb_running_effect {
    uint64_t id;
    uint64_t account_id;
    uint8_t source_kind;  // effect_source_kind in game/effects.h
    stdb_string source_id;  // an item id or an event effect id
    stdb_string target;
    uint8_t bucket;    // effect_bucket in game/effects.h
    float value;
    uint8_t duration;  // effect_duration
    float seconds;
    int64_t started_at_ms;  // UTC milliseconds
    int64_t ends_at_ms;
} stdb_running_effect;

typedef struct stdb_link_code {
    stdb_string code;
    int64_t expires_at_micros;
} stdb_link_code;

typedef struct stdb_link_status {
    stdb_string result;
    int64_t at_micros;
} stdb_link_status;

// The my_knockout_notice view: this connection's session ended because the
// golfer was knocked out.
typedef struct stdb_knockout_notice {
    int64_t at_micros;
} stdb_knockout_notice;

typedef struct stdb_server_protocol {
    uint32_t version;  // protocol_version in game/net_types.h
} stdb_server_protocol;

typedef struct stdb_server_content {
    uint64_t hash;
} stdb_server_content;

typedef struct stdb_tee_slot {
    uint64_t slot_id;
    stdb_string course_id;
    uint32_t world_id;
    uint64_t room_id;
    int64_t scheduled_at;
    int32_t booked_count;
} stdb_tee_slot;
typedef struct stdb_tee_reservation {
    uint64_t reservation_id;
    uint64_t slot_id;
    int64_t started_at;
    bool grouped;
    bool completed;
    uint64_t revision;
    stdb_string course_id;
    uint32_t world_id;
    uint64_t room_id;
    int64_t scheduled_at;
    bool takes_cart;
} stdb_tee_reservation;
typedef struct stdb_departure {
    uint64_t slot_id;
    stdb_string course_id;
    int64_t scheduled_at;
    stdb_string names;  // the group's names, one per line
} stdb_departure;
typedef struct stdb_tee_book_status {
    stdb_string course_id;
    int64_t server_now;
    uint64_t request_id;  // the open_tee_book request this answers
} stdb_tee_book_status;

typedef union stdb_row {
    stdb_tee_slot tee_slot;
    stdb_tee_reservation tee_reservation;
    stdb_departure departure;
    stdb_tee_book_status tee_book_status;
    stdb_player player;
    stdb_golfer_skill golfer_skill;
    stdb_golfer_progress golfer_progress;
    stdb_completed_course completed_course;
    stdb_collected collected;
    stdb_world_flag world_flag;
    stdb_golfer_statistic golfer_statistic;
    stdb_golfer_course golfer_course;
    stdb_achievement achievement;
    stdb_round_history round_history;
    stdb_history_page history_page;
    stdb_room room;
    stdb_room_member room_member;
    stdb_golf_group golf_group;
    stdb_avatar_motion avatar_motion;
    stdb_ball ball;
    stdb_practice_ball practice_ball;
    stdb_body body;
    stdb_knockout_notice knockout_notice;
    stdb_shot_event shot_event;
    stdb_ball_contact ball_contact;
    stdb_lightning_strike lightning_strike;
    stdb_item_use_event item_use_event;
    stdb_dap dap;
    stdb_dap_offer dap_offer;
    stdb_link_code link_code;
    stdb_link_status link_status;
    stdb_server_protocol server_protocol;
    stdb_server_content server_content;
    stdb_golf_cart golf_cart;
    stdb_player_loadout player_loadout;
    stdb_running_effect running_effect;
    stdb_player_bag player_bag;
    stdb_green_flag green_flag;
    stdb_ride_motion ride_motion;
} stdb_row;

// One thing that happened. Only the fields named for its kind are set.
//
// LOGIN_FAILED and DISCONNECTED say why as "id: detail", the id one of:
// sign_in_cancelled, sign_in_timed_out, browser_failed, sign_in_failed,
// no_stored_sign_in, connect_failed, connection_rejected (the server refused
// the login), connection_lost. A DISCONNECTED the game asked for has no text.
// SUBSCRIPTION_FAILED says "subscription_failed: detail"; REDUCER_FAILED the
// server's id, or "request_failed: detail" / "not_connected" from the bridge.
typedef struct stdb_event {
    stdb_event_kind kind;
    // LOGIN_FAILED, DISCONNECTED, SUBSCRIPTION_FAILED: why (above).
    // REDUCER_FAILED: the server's error id (server_errors.h), or the bridge's.
    // CONNECTED: the identity, in hex.
    stdb_string text;
    stdb_string reducer;            // REDUCER_FAILED: which
    uint32_t subscription;          // SUBSCRIPTION_*: the stdb_subscribe handle
    uint64_t request;               // REDUCER_FAILED: the request number the call was given, 0 for none
    stdb_login_method login_method; // SIGNED_IN
    bool retrying;                  // DISCONNECTED: the bridge signs in again by itself
    stdb_table table;               // ROW
    stdb_row_change change;         // ROW
    stdb_row row;                   // ROW
} stdb_event;

// Every struct's size and field offset as the bridge lays them out, in the
// order net_client's layout check lists them. Writes up to `max` values and
// returns how many there are.
size_t stdb_layout(size_t* out, size_t max);

stdb_client* stdb_create(const stdb_config* config);
void stdb_destroy(stdb_client* client);

// Signs in and connects: anonymously when configured so, else silently with
// a stored sign-in or (unless `silent_only`) through the system browser.
// False when already signing in or connected.
bool stdb_begin_login(stdb_client* client, bool silent_only);
// Abandons signing in and any connection the game has not accepted, with
// their events, keeping the stored sign-in.
void stdb_cancel_login(stdb_client* client);
// Disconnects, keeping the stored sign-in; retires the session's queued
// events, then queues DISCONNECTED.
void stdb_disconnect(stdb_client* client);
// Disconnects and forgets the stored sign-in.
void stdb_sign_out(stdb_client* client);

// Advances sign-in and the connection and runs its callbacks. Returns 1 while
// connected, else 0.
int32_t stdb_frame_tick(stdb_client* client);
// Copies up to `max` events into `out`; returns how many.
size_t stdb_poll(stdb_client* client, stdb_event* out, size_t max);

// Subscribes to SQL queries. Returns a handle (0 when not connected);
// SUBSCRIPTION_APPLIED or SUBSCRIPTION_FAILED follows with it.
uint32_t stdb_subscribe(stdb_client* client, const stdb_string* queries, size_t count);
void stdb_unsubscribe(stdb_client* client, uint32_t subscription);

// Reducers. A failure arrives as REDUCER_FAILED.
void stdb_claim_name(stdb_client* client, const char* name, size_t len);
void stdb_join_course(stdb_client* client, const char* course_id, size_t len);
void stdb_leave_room(stdb_client* client, uint64_t expected_room);
// `request` is the caller's number for this request; the module returns it with its
// answer (stdb_tee_book_status) and a refusal carries it (stdb_event::request).
void stdb_open_tee_book(stdb_client*, uint64_t room_id, const char* course_id, size_t len, uint64_t request);
void stdb_book_tee(stdb_client*, uint64_t room_id, uint64_t expected_booking, const char* course_id, size_t len, int64_t scheduled_at, bool takes_cart);
void stdb_cancel_tee(stdb_client*, uint64_t room_id, uint64_t reservation_id);
void stdb_take_bus(stdb_client*, uint64_t room_id, uint64_t reservation_id);
void stdb_return_to_hub(stdb_client*, uint64_t room_id);
void stdb_start_booked_round(stdb_client*, uint64_t room_id, uint64_t reservation_id);
void stdb_leave_group(stdb_client*, uint64_t room_id, uint64_t reservation_id);
// False if the SDK could not enqueue it; motion remains due in the game.
bool stdb_update_motion(stdb_client* client, uint64_t expected_room, const stdb_motion* motion, const stdb_steps* steps);
void stdb_update_ride(stdb_client* client, uint64_t expected_room, const stdb_motion* motion);
void stdb_tee_up(stdb_client* client, uint64_t expected_room, int32_t hole_index, bool give_up);
void stdb_give_up_hole(stdb_client* client, uint64_t expected_room);
// `ball_id` 0: the ball in play; else the spare to lift.
void stdb_pick_up_ball(stdb_client* client, uint64_t expected_room, uint64_t ball_id);
void stdb_play_ball(stdb_client* client, uint64_t expected_room, uint64_t spare_id);
void stdb_place_practice_ball(stdb_client* client, uint64_t expected_room, float x, float y, float z);
void stdb_take_wheel(stdb_client* client, uint64_t expected_room);
void stdb_leave_wheel(stdb_client* client, uint64_t expected_room);
void stdb_board_cart(stdb_client* client, uint64_t expected_room, uint64_t owner);
void stdb_leave_cart(stdb_client* client, uint64_t expected_room);
void stdb_right_cart(stdb_client* client, uint64_t expected_room, uint64_t owner);
void stdb_take_shot(stdb_client* client, uint64_t expected_room, const stdb_shot* shot);
void stdb_set_flag(stdb_client* client, uint64_t expected_room, int32_t hole, bool out);
void stdb_god_strike(stdb_client* client, uint64_t expected_room, bool knock_out);
void stdb_place_bag(stdb_client* client, uint64_t expected_room, uint8_t place, uint8_t seat, uint64_t cart_owner, float x, float y, float z, float yaw);
void stdb_take_club(stdb_client* client, uint64_t expected_room, const char* club_id, size_t len);
void stdb_set_golfer(stdb_client* client, uint8_t hand, uint8_t natural_shape, uint8_t favourite_colour, const char* title,
                     size_t title_len);
void stdb_offer_dap(stdb_client* client, uint64_t expected_room, uint64_t target);
// My book's history turns to the rounds before `before_id` (0: the newest);
// my_history_page answers with `request_id`.
void stdb_open_round_history(stdb_client* client, uint64_t before_id, uint64_t request_id);
void stdb_accept_dap(stdb_client* client, uint64_t expected_room, uint64_t asker);
void stdb_use_item(stdb_client* client, uint64_t expected_room, const char* item_id, size_t len);
void stdb_claim_collectible(stdb_client* client, uint64_t expected_room, const char* collectible_id, size_t len);
void stdb_create_link_code(stdb_client* client);
void stdb_redeem_link_code(stdb_client* client, const char* code, size_t len);

#ifdef __cplusplus
}
#endif
