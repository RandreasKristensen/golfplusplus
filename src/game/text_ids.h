#pragma once

// Keys into the string table (assets/interface/text/en.json) and names of text styles
// (assets/interface/text/styles.json). Tests check that every `text_*` id here exists
// in en.json and every `style_*` id exists in text_styles.json, so keep one
// constant per line in this exact form.
//
// Skill names are looked up as "skill.<skill_id>" (see skill_text_key).

#include <string>

// The browser page after signing in online (not drawn by the game)
inline constexpr const char* text_online_browser_signed_in = "online.browser.signed_in";
inline constexpr const char* text_online_browser_failed = "online.browser.failed";
// Taken out of an online round's room while still connected
inline constexpr const char* text_online_room_lost = "online.room_lost";
// The menu message after a knockout, online or offline.
inline constexpr const char* text_menu_knocked_out = "menu.knocked_out";
// The server's tee_in_use refusal, shown before asking when the tee is taken.
inline constexpr const char* text_online_tee_in_use = "online.error.tee_in_use";
// Teeing up with my ball still in its cup, offline and the server's
// ball_in_cup refusal.
inline constexpr const char* text_ball_in_cup = "online.error.ball_in_cup";
// Teeing up with my ball in play on another hole, not giving it up, offline
// and the server's ball_in_play refusal.
inline constexpr const char* text_ball_in_play = "online.error.ball_in_play";

// Startup menus
inline constexpr const char* text_menu_loading = "menu.loading";
inline constexpr const char* text_menu_main_title = "menu.main.title";
inline constexpr const char* text_menu_main_subtitle = "menu.main.subtitle";
inline constexpr const char* text_menu_main_signed_in = "menu.main.signed_in";
inline constexpr const char* text_menu_main_signed_in_unnamed = "menu.main.signed_in_unnamed";
inline constexpr const char* text_menu_main_footer = "menu.main.footer";
inline constexpr const char* text_menu_main_version = "menu.main.version";
inline constexpr const char* text_menu_main_credits = "menu.main.credits";
inline constexpr const char* text_menu_main_play_online = "menu.main.play_online";
inline constexpr const char* text_menu_main_play_online_hint = "menu.main.play_online.hint";
inline constexpr const char* text_menu_main_play_offline = "menu.main.play_offline";
inline constexpr const char* text_menu_main_play_offline_hint = "menu.main.play_offline.hint";
inline constexpr const char* text_menu_main_visual_tour = "menu.main.visual_tour";
inline constexpr const char* text_menu_main_visual_tour_hint = "menu.main.visual_tour.hint";
inline constexpr const char* text_menu_main_link_login = "menu.main.link_login";
inline constexpr const char* text_menu_main_link_login_hint = "menu.main.link_login.hint";
inline constexpr const char* text_menu_main_sign_out = "menu.main.sign_out";
inline constexpr const char* text_menu_main_sign_out_hint = "menu.main.sign_out.hint";
inline constexpr const char* text_menu_main_help = "menu.main.help";
inline constexpr const char* text_menu_main_help_hint = "menu.main.help.hint";
inline constexpr const char* text_menu_main_settings = "menu.main.settings";
inline constexpr const char* text_menu_main_settings_hint = "menu.main.settings.hint";
inline constexpr const char* text_menu_main_quit = "menu.main.quit";
inline constexpr const char* text_menu_main_quit_hint = "menu.main.quit.hint";
inline constexpr const char* text_menu_help_title = "menu.help.title";
inline constexpr const char* text_menu_help_subtitle = "menu.help.subtitle";
inline constexpr const char* text_menu_help_footer = "menu.help.footer";
inline constexpr const char* text_menu_course_picker_tile = "menu.course_picker.tile";
inline constexpr const char* text_menu_tour_picker_title = "menu.tour_picker.title";
inline constexpr const char* text_menu_tour_picker_subtitle = "menu.tour_picker.subtitle";
inline constexpr const char* text_menu_tour_picker_footer = "menu.tour_picker.footer";
inline constexpr const char* text_menu_tour_picker_playing = "menu.tour_picker.playing";
inline constexpr const char* text_menu_confirm_title = "menu.confirm.title";
inline constexpr const char* text_menu_exit_title = "menu.exit.title";
inline constexpr const char* text_menu_natural_shape_title = "menu.natural_shape.title";
inline constexpr const char* text_menu_natural_shape_subtitle = "menu.natural_shape.subtitle";
inline constexpr const char* text_menu_natural_shape_draw = "menu.natural_shape.draw";
inline constexpr const char* text_menu_natural_shape_draw_hint = "menu.natural_shape.draw_hint";
inline constexpr const char* text_menu_natural_shape_neutral = "menu.natural_shape.neutral";
inline constexpr const char* text_menu_natural_shape_neutral_hint = "menu.natural_shape.neutral_hint";
inline constexpr const char* text_menu_natural_shape_fade = "menu.natural_shape.fade";
inline constexpr const char* text_menu_natural_shape_fade_hint = "menu.natural_shape.fade_hint";
inline constexpr const char* text_menu_transport_cart = "menu.transport.cart";
inline constexpr const char* text_menu_transport_carry = "menu.transport.carry";
inline constexpr const char* text_hub_transport = "hub.transport";
inline constexpr const char* text_hub_transport_hint = "hub.transport_hint";
inline constexpr const char* text_hub_carry_only = "hub.carry_only";
inline constexpr const char* text_menu_confirm_yes = "menu.confirm.yes";
inline constexpr const char* text_menu_confirm_no = "menu.confirm.no";
inline constexpr const char* text_menu_confirm_settings = "menu.confirm.settings";
inline constexpr const char* text_menu_confirm_give_up = "menu.confirm.give_up";
inline constexpr const char* text_menu_settings_title = "menu.settings.title";
inline constexpr const char* text_menu_settings_subtitle = "menu.settings.subtitle";
inline constexpr const char* text_menu_settings_footer = "menu.settings.footer";
inline constexpr const char* text_menu_settings_back = "menu.settings.back";
inline constexpr const char* text_menu_settings_back_hint = "menu.settings.back.hint";
inline constexpr const char* text_menu_settings_search_hint = "menu.settings.search_hint";
inline constexpr const char* text_menu_settings_search = "menu.settings.search";

// The cart radio's display (core/cart_radio.h)
inline constexpr const char* text_radio_playing = "radio.playing";
inline constexpr const char* text_radio_playing_mix = "radio.playing_mix";
inline constexpr const char* text_radio_stopped = "radio.stopped";
inline constexpr const char* text_radio_stopped_mix = "radio.stopped_mix";
inline constexpr const char* text_radio_no_songs = "radio.no_songs";
inline constexpr const char* text_radio_search = "radio.search";

// Online menus
inline constexpr const char* text_menu_online_title = "menu.online.title";
inline constexpr const char* text_menu_online_footer = "menu.online.footer";
inline constexpr const char* text_menu_login_subtitle = "menu.login.subtitle";
inline constexpr const char* text_menu_login_unavailable = "menu.login.unavailable";
inline constexpr const char* text_menu_login_needed = "menu.login.needed";
inline constexpr const char* text_menu_login_browser = "menu.login.browser";
inline constexpr const char* text_menu_login_signing_in = "menu.login.signing_in";
inline constexpr const char* text_menu_login_sign_in = "menu.login.sign_in";
inline constexpr const char* text_menu_login_sign_in_hint = "menu.login.sign_in.hint";
inline constexpr const char* text_menu_login_retry = "menu.login.retry";
inline constexpr const char* text_menu_login_retry_hint = "menu.login.retry.hint";
inline constexpr const char* text_menu_login_cancel = "menu.login.cancel";
inline constexpr const char* text_menu_login_cancel_hint = "menu.login.cancel.hint";
inline constexpr const char* text_menu_login_back = "menu.login.back";
inline constexpr const char* text_menu_login_back_hint = "menu.login.back.hint";
inline constexpr const char* text_menu_name_title = "menu.name.title";
inline constexpr const char* text_menu_name_subtitle = "menu.name.subtitle";
inline constexpr const char* text_menu_name_footer = "menu.name.footer";
inline constexpr const char* text_menu_name_waiting = "menu.name.waiting";
inline constexpr const char* text_menu_name_ok = "menu.name.ok";
inline constexpr const char* text_menu_name_ok_hint = "menu.name.ok.hint";
inline constexpr const char* text_menu_name_have_account = "menu.name.have_account";
inline constexpr const char* text_menu_name_have_account_hint = "menu.name.have_account.hint";
inline constexpr const char* text_menu_link_entry_title = "menu.link_entry.title";
inline constexpr const char* text_menu_link_entry_subtitle = "menu.link_entry.subtitle";
inline constexpr const char* text_menu_link_entry_footer = "menu.link_entry.footer";
inline constexpr const char* text_menu_link_entry_waiting = "menu.link_entry.waiting";
inline constexpr const char* text_menu_link_entry_ok = "menu.link_entry.ok";
inline constexpr const char* text_menu_link_entry_ok_hint = "menu.link_entry.ok.hint";
inline constexpr const char* text_menu_link_entry_back_hint = "menu.link_entry.back.hint";
inline constexpr const char* text_menu_link_code_title = "menu.link_code.title";
inline constexpr const char* text_menu_link_code_subtitle = "menu.link_code.subtitle";
inline constexpr const char* text_menu_link_code_footer = "menu.link_code.footer";
inline constexpr const char* text_menu_link_code_waiting = "menu.link_code.waiting";
inline constexpr const char* text_menu_link_code_expires = "menu.link_code.expires";
inline constexpr const char* text_menu_link_code_done = "menu.link_code.done";
inline constexpr const char* text_menu_link_code_done_hint = "menu.link_code.done.hint";
inline constexpr const char* text_menu_joining_subtitle = "menu.joining.subtitle";
inline constexpr const char* text_menu_joining_message = "menu.joining.message";
inline constexpr const char* text_menu_joining_cancel_hint = "menu.joining.cancel.hint";

// Controls help screen: one key per control, lines separated by '\n'
inline constexpr const char* text_help_wasd = "help.wasd";
inline constexpr const char* text_help_arrows = "help.arrows";
inline constexpr const char* text_help_mouse = "help.mouse";
inline constexpr const char* text_help_key_f = "help.key_f";
inline constexpr const char* text_help_swing = "help.swing";
inline constexpr const char* text_help_space = "help.space";
inline constexpr const char* text_help_shift = "help.shift";
inline constexpr const char* text_help_key_m = "help.key_m";
inline constexpr const char* text_help_tab = "help.tab";
inline constexpr const char* text_help_caps_lock = "help.caps_lock";
inline constexpr const char* text_help_escape = "help.escape";
inline constexpr const char* text_help_key_1 = "help.key_1";
inline constexpr const char* text_help_key_2 = "help.key_2";
inline constexpr const char* text_help_key_p = "help.key_p";
inline constexpr const char* text_help_key_k = "help.key_k";
inline constexpr const char* text_help_key_c = "help.key_c";
inline constexpr const char* text_controls_key_w = "controls.key_w";
inline constexpr const char* text_controls_key_a = "controls.key_a";
inline constexpr const char* text_controls_key_s = "controls.key_s";
inline constexpr const char* text_controls_key_d = "controls.key_d";
inline constexpr const char* text_controls_key_f = "controls.key_f";
inline constexpr const char* text_controls_key_r = "controls.key_r";
inline constexpr const char* text_controls_key_backspace = "controls.key_backspace";
inline constexpr const char* text_controls_key_m = "controls.key_m";
inline constexpr const char* text_controls_key_tab = "controls.key_tab";
inline constexpr const char* text_controls_key_caps_lock = "controls.key_caps_lock";
inline constexpr const char* text_controls_mouse = "controls.mouse";
inline constexpr const char* text_controls_key_1 = "controls.key_1";
inline constexpr const char* text_controls_key_2 = "controls.key_2";
inline constexpr const char* text_controls_key_p = "controls.key_p";
inline constexpr const char* text_controls_key_k = "controls.key_k";
inline constexpr const char* text_controls_key_c = "controls.key_c";
inline constexpr const char* text_controls_key_escape = "controls.key_escape";

// HUD
inline constexpr const char* text_hud_fps = "hud.fps";
// The swing clock's hours: the backswing from address (6) to the top (12).
inline constexpr const char* text_hud_address_hints = "hud.address_hints";
// At my bag: its keys; the picker's keys; why my ball cannot be addressed.
inline constexpr const char* text_hud_bag_hints = "hud.bag_hints";
inline constexpr const char* text_hud_picker_hints = "hud.picker_hints";
inline constexpr const char* text_hud_picker_row = "hud.picker_row";
inline constexpr const char* text_hud_picker_row_highlighted = "hud.picker_row_highlighted";
inline constexpr const char* text_hud_picker_row_in_hand = "hud.picker_row_in_hand";
inline constexpr const char* text_hud_picker_row_both = "hud.picker_row_both";
inline constexpr const char* text_hud_bag_on_back = "hud.bag_on_back";
inline constexpr const char* text_hud_seat_door_drive = "hud.seat_door_drive";
inline constexpr const char* text_hud_seat_door_ride = "hud.seat_door_ride";
inline constexpr const char* text_hud_seat_taken = "hud.seat_taken";
inline constexpr const char* text_hud_bag_spot_taken = "hud.bag_spot_taken";
// The setup's shape at address (game/shot_ability.h setup_word): a height
// and a curve, or the stock shot.
inline constexpr const char* text_hud_setup_word_stock = "hud.setup_word.stock";
inline constexpr const char* text_hud_setup_word_punch = "hud.setup_word.punch";
inline constexpr const char* text_hud_setup_word_high = "hud.setup_word.high";
inline constexpr const char* text_hud_setup_word_fade = "hud.setup_word.fade";
inline constexpr const char* text_hud_setup_word_draw = "hud.setup_word.draw";
inline constexpr const char* text_hud_setup_word_flop = "hud.setup_word.flop";
inline constexpr const char* text_hud_setup_word_pair = "hud.setup_word.pair";
inline constexpr const char* text_hud_swing_six = "hud.swing.six";
inline constexpr const char* text_hud_swing_nine = "hud.swing.nine";
inline constexpr const char* text_hud_swing_twelve = "hud.swing.twelve";
// The rangefinder: its reading and unit, the reading at the sky, its flag lock and the wind.
inline constexpr const char* text_hud_rangefinder = "hud.rangefinder";
inline constexpr const char* text_hud_rangefinder_unit = "hud.rangefinder.unit";
inline constexpr const char* text_hud_rangefinder_none = "hud.rangefinder.none";
inline constexpr const char* text_hud_rangefinder_flag = "hud.rangefinder.flag";
inline constexpr const char* text_hud_rangefinder_wind = "hud.rangefinder.wind";
// The height of what it reads over the ground under me, signed up or down hill.
inline constexpr const char* text_hud_rangefinder_height = "hud.rangefinder.height";
inline constexpr const char* text_hud_rangefinder_uphill = "hud.rangefinder.uphill";
inline constexpr const char* text_hud_rangefinder_downhill = "hud.rangefinder.downhill";
// The distance it plays like on the slope.
inline constexpr const char* text_hud_rangefinder_plays_like = "hud.rangefinder.plays_like";
// The effect shelf (game/effect_text.h): a square's minutes left and the hidden
// count, and the lines saying what an effect changes.
inline constexpr const char* text_hud_effect_minutes = "hud.effect_minutes";
inline constexpr const char* text_hud_effect_more = "hud.effect_more";
inline constexpr const char* text_hud_effect_more_many = "hud.effect_more_many";
inline constexpr const char* text_effect_change_percent = "effect.change.percent";
inline constexpr const char* text_effect_change_flat = "effect.change.flat";
inline constexpr const char* text_effect_target_walk_speed = "effect.target.walk_speed";
inline constexpr const char* text_effect_target_cart_top_speed = "effect.target.cart_top_speed";
inline constexpr const char* text_effect_target_cart_uphill = "effect.target.cart_uphill";
inline constexpr const char* text_effect_target_cart_drift = "effect.target.cart_drift";
inline constexpr const char* text_effect_target_shot_spread = "effect.target.shot_spread";
inline constexpr const char* text_effect_target_shot_club_speed = "effect.target.shot_club_speed";
inline constexpr const char* text_effect_target_all_xp = "effect.target.all_xp";
inline constexpr const char* text_effect_target_skill_xp = "effect.target.skill_xp";
inline constexpr const char* text_hud_xp_drop = "hud.xp_drop";
inline constexpr const char* text_hud_shot_number = "hud.shot_number";
inline constexpr const char* text_hud_paces = "hud.paces";
// A shot lost in water, as the ball goes back
inline constexpr const char* text_hud_water_penalty = "hud.water_penalty";
inline constexpr const char* text_hud_ball_hit_penalty = "hud.ball_hit_penalty";
// F at another tee with my ball in play: asks before giving its hole up.
inline constexpr const char* text_hud_give_up = "hud.give_up";
inline constexpr const char* text_hud_mode_online = "hud.mode.online";
inline constexpr const char* text_hud_mode_reconnecting = "hud.mode.reconnecting";

// The weather's kinds (game/weather.h) and the compass points the wind comes from
inline constexpr const char* text_weather_clear = "weather.clear";
inline constexpr const char* text_weather_cloudy = "weather.cloudy";
inline constexpr const char* text_weather_light_fog = "weather.light_fog";
inline constexpr const char* text_weather_fog = "weather.fog";
inline constexpr const char* text_weather_light_rain = "weather.light_rain";
inline constexpr const char* text_weather_rain = "weather.rain";
inline constexpr const char* text_weather_heavy_rain = "weather.heavy_rain";
inline constexpr const char* text_weather_thunderstorm = "weather.thunderstorm";
inline constexpr const char* text_weather_sun_shower = "weather.sun_shower";
inline constexpr const char* text_compass_n = "compass.n";
inline constexpr const char* text_compass_ne = "compass.ne";
inline constexpr const char* text_compass_e = "compass.e";
inline constexpr const char* text_compass_se = "compass.se";
inline constexpr const char* text_compass_s = "compass.s";
inline constexpr const char* text_compass_sw = "compass.sw";
inline constexpr const char* text_compass_w = "compass.w";
inline constexpr const char* text_compass_nw = "compass.nw";

// The god menu (core/god_menu.h)
inline constexpr const char* text_god_title = "god.title";
inline constexpr const char* text_god_time = "god.time";
inline constexpr const char* text_god_weather = "god.weather";
inline constexpr const char* text_god_cloud = "god.cloud";
inline constexpr const char* text_god_rain = "god.rain";
inline constexpr const char* text_god_fog = "god.fog";
inline constexpr const char* text_god_thunder = "god.thunder";
inline constexpr const char* text_god_wind = "god.wind";
inline constexpr const char* text_god_wind_direction = "god.wind_direction";
inline constexpr const char* text_god_wetness = "god.wetness";
inline constexpr const char* text_god_solids = "god.solids";
inline constexpr const char* text_god_profiler = "god.profiler";
inline constexpr const char* text_god_strike = "god.strike";
inline constexpr const char* text_god_dazed = "god.dazed";
inline constexpr const char* text_god_knocked_out = "god.knocked_out";
inline constexpr const char* text_god_on = "god.on";
inline constexpr const char* text_god_off = "god.off";
inline constexpr const char* text_god_hours = "god.hours";
inline constexpr const char* text_god_speed = "god.speed";
inline constexpr const char* text_god_percent = "god.percent";
inline constexpr const char* text_god_keys = "god.keys";
inline constexpr const char* text_god_online = "god.online";

// Tuning the look live (core/look_tuning.h); its rows' labels are in
// assets/picture/tuning_panel.json.
inline constexpr const char* text_look_title = "look.title";
inline constexpr const char* text_look_keys = "look.keys";
inline constexpr const char* text_look_failed = "look.failed";
inline constexpr const char* text_look_lighting = "look.lighting";
inline constexpr const char* text_look_picture = "look.picture";
inline constexpr const char* text_look_unreadable = "look.unreadable";
inline constexpr const char* text_look_not_json = "look.not_json";
inline constexpr const char* text_look_not_valid = "look.not_valid";
inline constexpr const char* text_look_unwritten = "look.unwritten";

// The camcorder's datestamp and the VCR's on-screen display (core/vcr_frame.h)
inline constexpr const char* text_camcorder_datestamp_time = "camcorder.datestamp.time";
inline constexpr const char* text_camcorder_datestamp_date = "camcorder.datestamp.date";
inline constexpr const char* text_camcorder_am = "camcorder.am";
inline constexpr const char* text_camcorder_pm = "camcorder.pm";
inline constexpr const char* text_camcorder_offline = "camcorder.offline";
inline constexpr const char* text_camcorder_month_jan = "camcorder.month.jan";
inline constexpr const char* text_camcorder_month_feb = "camcorder.month.feb";
inline constexpr const char* text_camcorder_month_mar = "camcorder.month.mar";
inline constexpr const char* text_camcorder_month_apr = "camcorder.month.apr";
inline constexpr const char* text_camcorder_month_may = "camcorder.month.may";
inline constexpr const char* text_camcorder_month_jun = "camcorder.month.jun";
inline constexpr const char* text_camcorder_month_jul = "camcorder.month.jul";
inline constexpr const char* text_camcorder_month_aug = "camcorder.month.aug";
inline constexpr const char* text_camcorder_month_sep = "camcorder.month.sep";
inline constexpr const char* text_camcorder_month_oct = "camcorder.month.oct";
inline constexpr const char* text_camcorder_month_nov = "camcorder.month.nov";
inline constexpr const char* text_camcorder_month_dec = "camcorder.month.dec";
inline constexpr const char* text_vcr_play = "vcr.play";
inline constexpr const char* text_vcr_pause = "vcr.pause";

// Hole signs at the tees
inline constexpr const char* text_hole_sign_number = "hole_sign.number";
inline constexpr const char* text_hole_sign_par = "hole_sign.par";
inline constexpr const char* text_hole_sign_length = "hole_sign.length";
inline constexpr const char* text_hole_sign_bay = "hole_sign.bay";
inline constexpr const char* text_hole_sign_target = "hole_sign.target";

// The course map (held up with M)
inline constexpr const char* text_course_map_hole_number = "course_map.hole_number";
inline constexpr const char* text_course_map_scale = "course_map.scale";
inline constexpr const char* text_course_map_north = "course_map.north";

// Skills panel
// The book (core/book.h).
inline constexpr const char* text_book_details = "book.details";
inline constexpr const char* text_book_golfer = "book.golfer";
inline constexpr const char* text_book_total_level = "book.total_level";
inline constexpr const char* text_book_courses_played = "book.courses_played";
inline constexpr const char* text_book_achievements_earned = "book.achievements_earned";
inline constexpr const char* text_book_of = "book.of";
inline constexpr const char* text_book_skill_xp = "book.skill_xp";
inline constexpr const char* text_book_skill_next = "book.skill_next";
inline constexpr const char* text_book_stamp_rounds = "book.stamp_rounds";
inline constexpr const char* text_book_each_course = "book.each_course";
inline constexpr const char* text_book_mark_achievements = "book.mark_achievements";
inline constexpr const char* text_book_statistics = "book.statistics";
inline constexpr const char* text_book_skills = "book.skills";
inline constexpr const char* text_book_passport = "book.passport";
inline constexpr const char* text_book_achievements = "book.achievements";
inline constexpr const char* text_book_history = "book.history";
inline constexpr const char* text_book_hours = "book.hours";
inline constexpr const char* text_book_holes = "book.holes";
inline constexpr const char* text_book_rounds = "book.rounds";
inline constexpr const char* text_book_hole_length = "book.hole_length";
inline constexpr const char* text_book_holes_in_one = "book.holes_in_one";
inline constexpr const char* text_book_albatrosses = "book.albatrosses";
inline constexpr const char* text_book_eagles = "book.eagles";
inline constexpr const char* text_book_birdies = "book.birdies";
inline constexpr const char* text_book_pars = "book.pars";
inline constexpr const char* text_book_bogeys = "book.bogeys";
inline constexpr const char* text_book_double_bogeys = "book.double_bogeys";
inline constexpr const char* text_book_fairways = "book.fairways";
inline constexpr const char* text_book_greens = "book.greens";
inline constexpr const char* text_book_putts = "book.putts";
inline constexpr const char* text_book_longest_drive = "book.longest_drive";
inline constexpr const char* text_book_longest_putt = "book.longest_putt";
inline constexpr const char* text_book_balls_lost = "book.balls_lost";
inline constexpr const char* text_book_walked = "book.walked";
inline constexpr const char* text_book_driven = "book.driven";
inline constexpr const char* text_book_carts_tipped = "book.carts_tipped";
inline constexpr const char* text_book_best_rounds = "book.best_rounds";
inline constexpr const char* text_book_best_round = "book.best_round";
inline constexpr const char* text_book_score = "book.score";
inline constexpr const char* text_book_even = "book.even";
inline constexpr const char* text_book_share = "book.share";
inline constexpr const char* text_book_km = "book.km";
inline constexpr const char* text_book_m = "book.m";
inline constexpr const char* text_book_level = "book.level";
inline constexpr const char* text_book_no_courses = "book.no_courses";
inline constexpr const char* text_book_done = "book.done";
inline constexpr const char* text_book_on_course = "book.on_course";
inline constexpr const char* text_book_thru = "book.thru";
inline constexpr const char* text_book_no_rounds = "book.no_rounds";
inline constexpr const char* text_book_older_rounds = "book.older_rounds";
// A title by a name (game/achievements.h): "title.<achievement id>" is its words.
inline constexpr const char* text_title_before = "title.before";
inline constexpr const char* text_title_after = "title.after";
inline constexpr const char* text_title_joined = "title.joined";
inline constexpr const char* text_menu_settings_title_none = "menu.settings.title_none";

// Scorecard
inline constexpr const char* text_scorecard_title = "scorecard.title";
inline constexpr const char* text_scorecard_results_title = "scorecard.results_title";
inline constexpr const char* text_scorecard_header_hole = "scorecard.header.hole";
inline constexpr const char* text_scorecard_header_par = "scorecard.header.par";
inline constexpr const char* text_scorecard_header_score = "scorecard.header.score";
inline constexpr const char* text_scorecard_header_relative = "scorecard.header.relative";
inline constexpr const char* text_scorecard_out = "scorecard.out";
inline constexpr const char* text_scorecard_in = "scorecard.in";
inline constexpr const char* text_scorecard_total = "scorecard.total";
inline constexpr const char* text_scorecard_results_hint = "scorecard.results_hint";
inline constexpr const char* text_scorecard_results_hint_online = "scorecard.results_hint_online";
inline constexpr const char* text_scorecard_even = "scorecard.even";
inline constexpr const char* text_scorecard_over = "scorecard.over";
inline constexpr const char* text_scorecard_under = "scorecard.under";
inline constexpr const char* text_scorecard_waiting_for_group = "scorecard.waiting_for_group";

// Text styles
inline constexpr const char* style_title = "title";
inline constexpr const char* style_subtitle = "subtitle";
inline constexpr const char* style_footer = "footer";
inline constexpr const char* style_corner_note = "corner_note";
inline constexpr const char* style_body = "body";
inline constexpr const char* style_input = "input";
inline constexpr const char* style_error = "error";
inline constexpr const char* style_link_code = "link_code";
inline constexpr const char* style_tile_label = "tile_label";
inline constexpr const char* style_tile_hint = "tile_hint";
inline constexpr const char* style_tile_label_small = "tile_label_small";
inline constexpr const char* style_tile_hint_small = "tile_hint_small";
inline constexpr const char* style_card_name = "card_name";
inline constexpr const char* style_card_figures = "card_figures";
inline constexpr const char* style_card_detail = "card_detail";
inline constexpr const char* style_heading = "heading";
inline constexpr const char* style_control_key = "control_key";
inline constexpr const char* style_hud_mode = "hud_mode";
inline constexpr const char* style_name_tag = "name_tag";
inline constexpr const char* style_name_tag_group = "name_tag_group";
inline constexpr const char* style_hud_scale = "hud_scale";
inline constexpr const char* style_hud_club = "hud_club";
inline constexpr const char* style_hud_club_name = "hud_club_name";
inline constexpr const char* style_effect_seconds = "effect_seconds";
inline constexpr const char* style_god_title = "god_title";
inline constexpr const char* style_god_label = "god_label";
inline constexpr const char* style_god_live = "god_live";
inline constexpr const char* style_god_held = "god_held";
inline constexpr const char* style_god_note = "god_note";
inline constexpr const char* style_xp_drop = "xp_drop";
inline constexpr const char* style_shot_number = "shot_number";
inline constexpr const char* style_shot_number_crit = "shot_number_crit";
inline constexpr const char* style_rangefinder = "rangefinder";
inline constexpr const char* style_rangefinder_unit = "rangefinder_unit";
inline constexpr const char* style_rangefinder_tag = "rangefinder_tag";
inline constexpr const char* style_rangefinder_wind = "rangefinder_wind";
inline constexpr const char* style_rangefinder_height = "rangefinder_height";
inline constexpr const char* style_hole_sign_number = "hole_sign_number";
inline constexpr const char* style_way_sign_number = "way_sign_number";
inline constexpr const char* style_prop_board = "prop_board";
inline constexpr const char* style_hole_sign_detail = "hole_sign_detail";
inline constexpr const char* style_course_map_hole_number = "course_map_hole_number";
inline constexpr const char* style_course_map_scale = "course_map_scale";
inline constexpr const char* style_book_title = "book_title";
inline constexpr const char* style_book_heading = "book_heading";
inline constexpr const char* style_book_line = "book_line";
inline constexpr const char* style_book_value = "book_value";
inline constexpr const char* style_book_number = "book_number";
inline constexpr const char* style_book_stamp = "book_stamp";
inline constexpr const char* style_scorecard_title = "scorecard_title";
inline constexpr const char* style_scorecard_subtitle = "scorecard_subtitle";
inline constexpr const char* style_scorecard_header = "scorecard_header";
inline constexpr const char* style_scorecard_row = "scorecard_row";
inline constexpr const char* style_scorecard_row_current = "scorecard_row_current";
inline constexpr const char* style_scorecard_total = "scorecard_total";
inline constexpr const char* style_scorecard_hint = "scorecard_hint";
inline constexpr const char* style_datestamp = "datestamp";
inline constexpr const char* style_vcr_tag = "vcr_tag";
inline constexpr const char* style_tour_title = "tour_title";
inline constexpr const char* style_burn_in_shadow = "burn_in_shadow";
inline constexpr const char* style_debug_fps = "debug_fps";
inline constexpr const char* style_debug_profile = "debug_profile";

inline std::string season_text_key(const std::string& season) {
    return "hub.season." + season;
}
inline std::string skill_text_key(const std::string& skill_id) {
    return "skill." + skill_id;
}

// Online failures arrive as ids: the server's reducer errors
// (game/server_errors.h) and the bridge's own
// (net_failure_* in game/net_types.h). Tests check each has a string.
inline std::string online_error_text_key(const std::string& error_id) {
    return "online.error." + error_id;
}

// What a link code redemption did (link_result_* in game/net_types.h, the
// my_link_status view).
inline std::string online_link_text_key(const std::string& result_id) {
    return "online.link." + result_id;
}

inline constexpr const char* text_hub_book_title = "hub.book_title";
inline constexpr const char* text_hub_bus_title = "hub.bus_title";
inline constexpr const char* text_hub_bus_board_hub = "hub.bus_board_hub";
inline constexpr const char* text_hub_departures_title = "hub.departures_title";
inline constexpr const char* text_hub_departure_row = "hub.departure_row";
inline constexpr const char* text_hub_departure_more = "hub.departure_more";
inline constexpr const char* text_hub_distance_board = "hub.distance_board";
inline constexpr const char* text_hub_no_booking = "hub.no_booking";
inline constexpr const char* text_hub_booking = "hub.booking";
inline constexpr const char* text_hub_completed = "hub.completed";
inline constexpr const char* text_hub_expired = "hub.expired";
inline constexpr const char* text_dap_hint = "hud.dap";
inline constexpr const char* text_dap_offer = "hud.dap_offer";
inline constexpr const char* text_hub_pending = "hub.pending";
inline constexpr const char* text_hub_slot_elapsed = "hub.slot_elapsed";
inline constexpr const char* text_hub_slot_full = "hub.slot_full";
inline constexpr const char* text_hub_count = "hub.count";
inline constexpr const char* text_hub_count_unknown = "hub.count_unknown";
inline constexpr const char* text_hub_count_updating = "hub.count_updating";
inline constexpr const char* text_hub_count_old = "hub.count_old";
inline constexpr const char* text_hub_own_slot = "hub.own_slot";
inline constexpr const char* text_hub_list_pending = "hub.list_pending";
inline constexpr const char* text_hub_list_failed = "hub.list_failed";
inline constexpr const char* text_hub_list_timeout = "hub.list_timeout";
inline constexpr const char* text_hub_courses = "hub.courses";
inline constexpr const char* text_hub_cancel = "hub.cancel";
inline constexpr const char* text_hub_return = "hub.return";
inline constexpr const char* text_hub_start_hint = "hub.start_hint";
inline constexpr const char* text_hub_book_hint = "hub.book_hint";
inline constexpr const char* text_hub_bus_hint = "hub.bus_hint";
inline constexpr const char* text_hub_warmup_hint = "hub.warmup_hint";
inline constexpr const char* text_hub_travel = "hub.travel";
inline constexpr const char* text_hub_leave_group = "hub.leave_group";
inline constexpr const char* text_online_error_booking_required = "online.error.booking_required";
inline constexpr const char* text_online_error_booking_expired = "online.error.booking_expired";
inline constexpr const char* text_online_error_first_tee_required = "online.error.first_tee_required";
inline constexpr const char* text_hub_started = "hub.started";
inline constexpr const char* text_hub_time_tomorrow = "hub.time_tomorrow";
inline constexpr const char* text_hub_book_today = "hub.book_today";
inline constexpr const char* text_hub_book_tomorrow = "hub.book_tomorrow";


inline constexpr const char* text_hub_course_figures = "hub.course_figures";
inline constexpr const char* text_hub_course_detail = "hub.course_detail";
inline constexpr const char* text_hub_course_detail_carry_only = "hub.course_detail_carry_only";
inline constexpr const char* text_hub_course_time = "hub.course_time";
inline constexpr const char* text_hub_slot_there = "hub.slot_there";
inline constexpr const char* text_hub_part_night = "hub.part.night";
inline constexpr const char* text_hub_part_dawn = "hub.part.dawn";
inline constexpr const char* text_hub_part_sunrise = "hub.part.sunrise";
inline constexpr const char* text_hub_part_morning = "hub.part.morning";
inline constexpr const char* text_hub_part_midday = "hub.part.midday";
inline constexpr const char* text_hub_part_afternoon = "hub.part.afternoon";
inline constexpr const char* text_hub_part_sunset = "hub.part.sunset";
inline constexpr const char* text_hub_part_dusk = "hub.part.dusk";
