#pragma once

// My room's rows as the game reads them (game_state::online): its members
// with their names, golfers, motion, balls, spare balls, bodies lying, carts, loadouts and bags, my
// ride_motion row (written straight through, as it comes often), its
// groups and greens' flags, and the shots played and items used in it. net_client hands every row of the room subscription here.
// Also the estimate of the server's clock, taken from my own avatar_motion
// rows: the server stamps them when it accepts my motion.

#include "game/game_state.h"
#include "net/stdb_bridge.h"

#include <cstdint>
#include <map>
#include <optional>
#include <string>

// The server's clock from this client's: server time minus local time. Each
// of my avatar_motion rows arrives after the server stamped it, so every
// sample is at most the true offset; the largest is the closest.
class server_clock {
public:
    void sample(std::int64_t server_time, std::int64_t local_now);
    // 0 until the first sample.
    std::int64_t now(std::int64_t local_now) const;

private:
    std::optional<std::int64_t> offset_;
};

class room_rows {
public:
    // A row of my room, or a player row (their names). False for rows of
    // other tables.
    bool apply(const stdb_event& event, std::uint64_t my_account, std::int64_t local_now, server_clock& clock,
               game_state& state);
    void begin(std::uint64_t room, game_state& state);
    void ready(game_state& state);
    // Writes what changed into state.online (players, balls, carts, loadouts, bags, flags, group sizes).
    void publish(game_state& state);
    // Out of the room: none of its rows apply any more.
    void clear(game_state& state);

private:
    struct member {
        std::uint64_t group_id = 0;
        std::vector<int> round_strokes;
        bool round_started = false;
    };
    struct motion {
        net_motion value;
        std::int64_t at = 0;
    };
    struct named {
        std::string name;
        handedness hand = handedness::right;
        std::uint8_t natural_shape = natural_shape_unset;
        std::uint8_t favourite_colour = 0;
        std::string title;
    };

    std::map<std::uint64_t, member> members_;
    std::map<std::uint64_t, named> names_;
    std::map<std::uint64_t, motion> motions_;
    std::map<std::uint64_t, room_dap> daps_;
    std::map<std::uint64_t, room_dap_offer> dap_offers_;  // by asker
    std::map<std::uint64_t, room_ball> balls_;
    std::map<std::uint64_t, spare_ball> spares_;  // practice_ball rows by id
    std::map<std::uint64_t, fallen_body> bodies_;  // body rows by id
    std::map<std::uint64_t, room_cart> carts_;
    std::map<std::uint64_t, loadout> loadouts_;
    std::map<std::uint64_t, room_bag> bags_;
    std::map<std::uint64_t, int> flags_;  // green_flag rows by id: their hole
    std::map<std::uint64_t, int> group_sizes_;
    std::uint64_t room_id_ = 0;
    bool ready_ = false;
    std::optional<room_ride> ride_;
    std::vector<room_shot> shots_;
    std::vector<room_contact> contacts_;
    std::vector<room_item_use> item_uses_;
    std::vector<room_strike> strikes_;
    bool changed_ = false;
};
