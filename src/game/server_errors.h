#pragma once

// The ids the server's reducers fail with, shared with the client, which
// turns them into text from its string table: a new id needs a string there.

// Accounts
inline constexpr const char* error_server_unavailable = "server_unavailable";
inline constexpr const char* error_owner_only = "owner_only";
inline constexpr const char* error_internal_only = "internal_only";
inline constexpr const char* error_invalid_config = "invalid_config";
inline constexpr const char* error_god_disabled = "god_disabled";
inline constexpr const char* error_linking_off = "linking_off";
inline constexpr const char* error_login_rejected = "login_rejected";
inline constexpr const char* error_not_signed_in = "not_signed_in";
inline constexpr const char* error_signed_in_elsewhere = "signed_in_elsewhere";
inline constexpr const char* error_needs_name = "needs_name";
inline constexpr const char* error_has_name = "has_name";
inline constexpr const char* error_invalid_name = "invalid_name";
inline constexpr const char* error_name_taken = "name_taken";
inline constexpr const char* error_too_many_codes = "too_many_codes";
inline constexpr const char* error_guest_cannot_link = "guest_cannot_link";

// Rooms and groups
inline constexpr const char* error_unknown_course = "unknown_course";
inline constexpr const char* error_not_in_room = "not_in_room";
inline constexpr const char* error_group_full = "group_full";
inline constexpr const char* error_not_in_group = "not_in_group";

// Playing
inline constexpr const char* error_too_fast = "too_fast";
inline constexpr const char* error_invalid_motion = "invalid_motion";
inline constexpr const char* error_not_on_hole = "not_on_hole";
inline constexpr const char* error_unknown_hole = "unknown_hole";
inline constexpr const char* error_hole_played = "hole_played";
inline constexpr const char* error_tee_in_use = "tee_in_use";
inline constexpr const char* error_ball_in_cup = "ball_in_cup";
inline constexpr const char* error_ball_in_play = "ball_in_play";
inline constexpr const char* error_too_far = "too_far";
inline constexpr const char* error_wrong_stroke = "wrong_stroke";
inline constexpr const char* error_unknown_club = "unknown_club";
inline constexpr const char* error_invalid_shot = "invalid_shot";
inline constexpr const char* error_unknown_collectible = "unknown_collectible";
inline constexpr const char* error_not_available = "not_available";
inline constexpr const char* error_unknown_item = "unknown_item";
inline constexpr const char* error_not_equipped = "not_equipped";
inline constexpr const char* error_too_soon = "too_soon";
inline constexpr const char* error_unknown_cart = "unknown_cart";
inline constexpr const char* error_seat_taken = "seat_taken";
inline constexpr const char* error_not_in_cart = "not_in_cart";
inline constexpr const char* error_cart_overturned = "cart_overturned";
inline constexpr const char* error_cart_upright = "cart_upright";
inline constexpr const char* error_club_not_in_hand = "club_not_in_hand";
inline constexpr const char* error_bag_on_back = "bag_on_back";
inline constexpr const char* error_flag_changed = "flag_changed";
inline constexpr const char* error_bag_out_of_reach = "bag_out_of_reach";
inline constexpr const char* error_bag_spot_taken = "bag_spot_taken";
inline constexpr const char* error_dap_busy = "dap_busy";
inline constexpr const char* error_dap_offer_gone = "dap_offer_gone";
inline constexpr const char* error_title_not_earned = "title_not_earned";

// Tee times
inline constexpr const char* error_stale_booking = "stale_booking";
inline constexpr const char* error_invalid_slot = "invalid_slot";
inline constexpr const char* error_booking_required = "booking_required";
inline constexpr const char* error_booking_expired = "booking_expired";
inline constexpr const char* error_tee_too_early = "tee_too_early";
inline constexpr const char* error_bus_too_early = "bus_too_early";
inline constexpr const char* error_hub_only = "hub_only";
inline constexpr const char* error_first_tee_required = "first_tee_required";
