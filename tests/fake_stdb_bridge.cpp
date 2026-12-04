#include "fake_stdb_bridge.h"

#include "net/net_client.h"

#include <utility>

struct stdb_client {};

namespace {
stdb_client the_client;

void record(const std::string& name, const std::string& text = {}, const std::int64_t number = 0) {
    fake_stdb_bridge::call call;
    call.name = name;
    call.text = text;
    call.number = number;
    fake_bridge().calls.push_back(std::move(call));
}

std::string text_of(const char* data, const std::size_t len) {
    return data != nullptr ? std::string(data, len) : std::string();
}
}

fake_stdb_bridge& fake_bridge() {
    static fake_stdb_bridge bridge;
    return bridge;
}

void fake_stdb_bridge::reset() {
    *this = fake_stdb_bridge{};
}

std::vector<std::string> fake_stdb_bridge::call_names() const {
    std::vector<std::string> names;
    for (const call& c : calls) {
        names.push_back(c.name);
    }
    return names;
}

online_config fake_online_config() {
    online_config config;
    config.server_uri = "http://localhost:3000";
    config.database = "golfpp";
    config.anonymous = true;
    return config;
}

stdb_event fake_event(const stdb_event_kind kind) {
    stdb_event event{};
    event.kind = kind;
    return event;
}

void queue_event(const stdb_event& event) {
    fake_bridge().events.push_back(event);
}

stdb_event row_event(const stdb_table table, const stdb_row_change change, const stdb_row& row) {
    stdb_event event{};
    event.kind = STDB_EVENT_ROW;
    event.table = table;
    event.change = change;
    event.row = row;
    return event;
}

stdb_event server_protocol_event(const std::uint32_t version) {
    stdb_row row{};
    row.server_protocol.version = version;
    return row_event(STDB_TABLE_SERVER_PROTOCOL, STDB_ROW_INSERT, row);
}

stdb_event server_content_event(const std::uint64_t hash) {
    stdb_row row{};
    row.server_content.hash = hash;
    return row_event(STDB_TABLE_SERVER_CONTENT_HASH, STDB_ROW_INSERT, row);
}

stdb_string fake_text(const std::string& text) {
    const std::string& kept = fake_bridge().texts.emplace_back(text);
    return stdb_string{kept.data(), kept.size()};
}

extern "C" {
size_t stdb_layout(size_t* out, const size_t max) {
    std::vector<std::size_t> layout = stdb_header_layout();
    if (fake_bridge().wrong_layout) {
        layout[layout.size() / 2] += 4;
    }
    for (std::size_t i = 0; i < layout.size() && i < max && out != nullptr; ++i) {
        out[i] = layout[i];
    }
    return layout.size();
}

stdb_client* stdb_create(const stdb_config* config) {
    record("stdb_create", text_of(config->server_uri.data, config->server_uri.len), config->anonymous ? 1 : 0);
    return &the_client;
}

void stdb_destroy(stdb_client*) {
    record("stdb_destroy");
}

bool stdb_begin_login(stdb_client*, const bool silent_only) {
    record("stdb_begin_login", {}, silent_only ? 1 : 0);
    if (fake_bridge().busy) {
        return false;
    }
    fake_bridge().busy = true;
    return true;
}

void stdb_cancel_login(stdb_client*) {
    record("stdb_cancel_login");
    fake_bridge().busy = false;
}

void stdb_disconnect(stdb_client*) {
    record("stdb_disconnect");
    fake_bridge().busy = false;
}

void stdb_sign_out(stdb_client*) {
    record("stdb_sign_out");
    fake_bridge().busy = false;
}

int32_t stdb_frame_tick(stdb_client*) {
    return fake_bridge().connected ? 1 : 0;
}

size_t stdb_poll(stdb_client*, stdb_event* out, const size_t max) {
    std::size_t count = 0;
    std::deque<stdb_event>& events = fake_bridge().events;
    while (count < max && !events.empty()) {
        const stdb_event& event = events.front();
        if (event.kind == STDB_EVENT_LOGIN_FAILED || (event.kind == STDB_EVENT_DISCONNECTED && !event.retrying)) {
            fake_bridge().busy = false;
        }
        out[count++] = event;
        events.pop_front();
    }
    return count;
}

uint32_t stdb_subscribe(stdb_client*, const stdb_string* queries, const size_t count) {
    std::vector<std::string> sql;
    for (std::size_t i = 0; i < count; ++i) {
        sql.push_back(text_of(queries[i].data, queries[i].len));
    }
    fake_bridge().subscriptions.push_back(std::move(sql));
    return static_cast<uint32_t>(fake_bridge().subscriptions.size());
}

void stdb_unsubscribe(stdb_client*, const uint32_t subscription) {
    fake_bridge().unsubscribed.push_back(subscription);
}

void stdb_claim_name(stdb_client*, const char* name, const size_t len) {
    record("stdb_claim_name", text_of(name, len));
}

void stdb_join_course(stdb_client*, const char* course_id, const size_t len) {
    record("stdb_join_course", text_of(course_id, len));
}

void stdb_leave_room(stdb_client*, uint64_t) {
    record("stdb_leave_room");
}

void stdb_open_tee_book(stdb_client*, uint64_t room, const char* course, size_t len, uint64_t request) {
    record("stdb_open_tee_book", text_of(course, len), static_cast<int64_t>(room));
    fake_bridge().calls.back().extra = request;
}
void stdb_book_tee(stdb_client*, uint64_t, uint64_t booking, const char* course, size_t len, int64_t at, bool takes_cart) {
    record("stdb_book_tee", text_of(course, len), static_cast<int64_t>(booking));
    fake_bridge().calls.back().flag = takes_cart;
    fake_bridge().calls.back().extra = static_cast<std::uint64_t>(at);
}
void stdb_cancel_tee(stdb_client*, uint64_t, uint64_t booking) { record("stdb_cancel_tee", {}, static_cast<int64_t>(booking)); }
void stdb_take_bus(stdb_client*, uint64_t, uint64_t booking) { record("stdb_take_bus", {}, static_cast<int64_t>(booking)); }
void stdb_return_to_hub(stdb_client*, uint64_t room) { record("stdb_return_to_hub", {}, static_cast<int64_t>(room)); }
void stdb_start_booked_round(stdb_client*, uint64_t, uint64_t booking) { record("stdb_start_booked_round", {}, static_cast<int64_t>(booking)); }
void stdb_leave_group(stdb_client*, uint64_t, uint64_t booking) { record("stdb_leave_group", {}, static_cast<int64_t>(booking)); }

bool stdb_update_motion(stdb_client*, uint64_t, const stdb_motion* motion, const stdb_steps* steps) {
    record("stdb_update_motion");
    fake_bridge().calls.back().motion = *motion;
    fake_bridge().calls.back().first_step = steps->first_step;
    fake_bridge().calls.back().first_time_ms = steps->first_time_ms;
    fake_bridge().calls.back().runs.assign(steps->runs, steps->runs + steps->run_count);
    return fake_bridge().connected;
}

void stdb_update_ride(stdb_client*, uint64_t, const stdb_motion* motion) {
    record("stdb_update_ride");
    fake_bridge().calls.back().motion = *motion;
}

void stdb_tee_up(stdb_client*, uint64_t, const int32_t hole_index, const bool give_up) {
    record("stdb_tee_up", {}, hole_index);
    fake_bridge().calls.back().flag = give_up;
}

void stdb_give_up_hole(stdb_client*, uint64_t) {
    record("stdb_give_up_hole");
}

void stdb_pick_up_ball(stdb_client*, uint64_t, const uint64_t ball_id) {
    record("stdb_pick_up_ball", {}, static_cast<std::int64_t>(ball_id));
}

void stdb_play_ball(stdb_client*, uint64_t, const uint64_t spare_id) {
    record("stdb_play_ball", {}, static_cast<std::int64_t>(spare_id));
}

void stdb_take_wheel(stdb_client*, uint64_t) { record("stdb_take_wheel"); }
void stdb_leave_wheel(stdb_client*, uint64_t) { record("stdb_leave_wheel"); }

void stdb_offer_dap(stdb_client*, uint64_t, const uint64_t target) { record("stdb_offer_dap", {}, static_cast<std::int64_t>(target)); }
void stdb_accept_dap(stdb_client*, uint64_t, const uint64_t asker) { record("stdb_accept_dap", {}, static_cast<std::int64_t>(asker)); }

void stdb_board_cart(stdb_client*, uint64_t, const uint64_t owner) {
    record("stdb_board_cart", {}, static_cast<std::int64_t>(owner));
}

void stdb_leave_cart(stdb_client*, uint64_t) {
    record("stdb_leave_cart");
}

void stdb_right_cart(stdb_client*, uint64_t, const uint64_t owner) {
    record("stdb_right_cart", {}, static_cast<std::int64_t>(owner));
}

void stdb_take_shot(stdb_client*, uint64_t, const stdb_shot* shot) {
    record("stdb_take_shot");
    fake_bridge().calls.back().shot = *shot;
    fake_bridge().calls.back().club_id = text_of(shot->club_id.data, shot->club_id.len);
    fake_bridge().calls.back().flags_out.assign(shot->flags_out, shot->flags_out + shot->flags_out_count);
}

void stdb_set_flag(stdb_client*, uint64_t, const int32_t hole, const bool out) {
    record("stdb_set_flag", {}, hole);
    fake_bridge().calls.back().flag = out;
}

void stdb_god_strike(stdb_client*, uint64_t, const bool knock_out) {
    record("stdb_god_strike");
    fake_bridge().calls.back().flag = knock_out;
}

void stdb_place_bag(stdb_client*, uint64_t, const uint8_t place, const uint8_t seat, const uint64_t cart_owner, const float x, const float y,
                    const float z, const float yaw) {
    record("stdb_place_bag", {}, place * 256 + seat);
    fake_stdb_bridge::call& call = fake_bridge().calls.back();
    call.extra = cart_owner;
    call.position[0] = x;
    call.position[1] = y;
    call.position[2] = z;
    call.position[3] = yaw;
}

void stdb_take_club(stdb_client*, uint64_t, const char* club_id, const size_t len) {
    record("stdb_take_club", text_of(club_id, len));
}

void stdb_set_golfer(stdb_client*, const uint8_t hand, const uint8_t natural_shape, const uint8_t favourite_colour,
                     const char* title, const size_t title_len) {
    record("stdb_set_golfer", text_of(title, title_len), hand * 256 + natural_shape);
    fake_bridge().calls.back().extra = favourite_colour;
}

void stdb_open_round_history(stdb_client*, const uint64_t before_id, const uint64_t request_id) {
    record("stdb_open_round_history", {}, before_id);
    fake_bridge().calls.back().extra = request_id;
}

void stdb_use_item(stdb_client*, uint64_t, const char* item_id, const size_t len) {
    record("stdb_use_item", text_of(item_id, len));
}

void stdb_claim_collectible(stdb_client*, uint64_t, const char* collectible_id, const size_t len) {
    record("stdb_claim_collectible", text_of(collectible_id, len));
}

void stdb_create_link_code(stdb_client*) {
    record("stdb_create_link_code");
}

void stdb_redeem_link_code(stdb_client*, const char* code, const size_t len) {
    record("stdb_redeem_link_code", text_of(code, len));
}
}

extern "C" void stdb_place_practice_ball(stdb_client*, uint64_t room, float x, float y, float z) {
    record("stdb_place_practice_ball", {}, static_cast<std::int64_t>(room));
    auto& call = fake_bridge().calls.back();
    call.position[0] = x; call.position[1] = y; call.position[2] = z;
}
