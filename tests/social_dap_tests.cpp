#include "doctest.h"
#include "test_support.h"
#include "game/dap_rules.h"
#include "game/social_dap.h"
#include "game/hub_flow.h"
#include "game/interactables.h"
#include "game/online_play.h"
#include "game/progress_rules.h"
#include "game/server_errors.h"
#include "game/text_ids.h"
#include "core/render_frame.h"
#include "renderer/dap_pose.h"
#include "renderer/hud_overlay.h"
#include "renderer/remote_avatar_batch.h"
#include "renderer/world_marker_batch.h"
#include "net/room_rows.h"
#include <glm/gtc/matrix_transform.hpp>

namespace {
game_state social_game() {
    auto state = started_game(fixture_hub_course());
    state.play = play_mode::online; state.mode = game_mode::walking;
    state.online.room = online_room{7, online_hub_course, 2, 1}; state.online.room_ready = true;
    state.online.account_id = 1; state.online.server_now = 10000000;
    state.player.position = glm::vec3(0); state.player.yaw = 0;
    state.world.collectibles.clear(); state.world.hole_starts.clear(); state.world.hub.reset();
    state.area.bus.reset(); state.bag.where = bag_where::on_ground; state.bag.position = glm::vec3(100);
    state.online.players[1].motion = net_motion{};
    net_motion other; other.position = glm::vec3(0,0,1.2f); other.yaw = glm::pi<float>();
    state.online.players[2].motion = other;
    return state;
}
room_dap paired(const game_state& state) {
    return {9, 1, 2, state.online.server_now, state.player.position, state.online.players.at(2).motion->position};
}
glm::vec2 screen(const glm::vec3& eye, const glm::vec3& front, const glm::vec3& point, const float aspect) {
    const auto matrix = glm::perspective(glm::radians(60.0f), aspect, 0.01f, 100.0f) * glm::lookAt(eye,eye+front,world_up);
    const auto clip = matrix * glm::vec4(point,1);
    CHECK(clip.w > 0.0f);
    return glm::vec2(clip) / clip.w;
}
}
TEST_CASE("dap server boundary rejects self room distance and busy participants") {
    const auto tuning = shipped_content().tuning;
    dap_participant a{1,7,glm::vec3(0),motion_mode::walk,false};
    dap_participant b{2,7,glm::vec3(0,0,tuning.dap.reach_meters),motion_mode::idle,false};
    CHECK(check_dap(a,b,tuning).empty());
    b.position.z += 0.001f; CHECK(check_dap(a,b,tuning)==error_too_far);
    b.position.z = 1; b.position.y = 10; CHECK(check_dap(a,b,tuning)==error_too_far);
    b.position.y = 0; b.account = 1; CHECK(check_dap(a,b,tuning)==error_not_available);
    b.account = 2; b.room = 8; CHECK(check_dap(a,b,tuning)==error_not_in_room); b.room = 7;
    for (const auto mode : {motion_mode::address,motion_mode::swing,motion_mode::cart,motion_mode::ride}) {
        b.mode=mode; CHECK(check_dap(a,b,tuning)==error_dap_busy);
        CHECK(check_dap(b,a,tuning)==error_not_available);
    }
    b.mode=motion_mode::walk; a.busy=true; CHECK(check_dap(a,b,tuning)==error_not_available);
    a.busy=false; b.busy=true; CHECK(check_dap(a,b,tuning)==error_dap_busy);
    const std::int64_t start=10000000;
    const auto duration=static_cast<std::int64_t>(tuning.dap.seconds*1000000.0f);
    CHECK(dap_running(start,start,tuning.dap)); CHECK(dap_running(start,start+duration-1,tuning.dap));
    CHECK(!(dap_running(start,start+duration,tuning.dap))); CHECK(!(dap_running(start,start-1,tuning.dap)));
}
TEST_CASE("dap offer stands until its expiry and only its target, still in reach and free, can accept it") {
    const auto tuning = shipped_content().tuning;
    const std::int64_t now=10000000;
    const room_dap_offer offer{1,2,7,dap_offer_expiry(now,tuning.dap)};
    CHECK(offer.expires_at-now==static_cast<std::int64_t>(tuning.dap.offer_seconds*1000000.0f));
    CHECK(dap_offer_open(offer,offer.expires_at-1)); CHECK(!dap_offer_open(offer,offer.expires_at));
    dap_participant asker{1,7,glm::vec3(0),motion_mode::idle,false};
    dap_participant target{2,7,glm::vec3(0,0,1),motion_mode::walk,false};
    CHECK(check_dap_accept(offer,target,asker,now,tuning).empty());
    CHECK(check_dap_accept(offer,target,asker,offer.expires_at,tuning)==error_dap_offer_gone);  // expired
    dap_participant stranger=target; stranger.account=3;
    CHECK(check_dap_accept(offer,stranger,asker,now,tuning)==error_dap_offer_gone);  // not theirs to answer
    CHECK(check_dap_accept(offer,asker,target,now,tuning)==error_dap_offer_gone);    // the asker cannot answer it
    target.position.z=tuning.dap.reach_meters+0.01f;
    CHECK(check_dap_accept(offer,target,asker,now,tuning)==error_too_far);           // walked away: declined
    target.position.z=1; asker.mode=motion_mode::address;
    CHECK(check_dap_accept(offer,target,asker,now,tuning)==error_dap_busy);          // the asker got busy since
    asker.mode=motion_mode::idle; target.busy=true;
    CHECK(check_dap_accept(offer,target,asker,now,tuning)==error_not_available);
}
TEST_CASE("dap F offers without holding anyone and F on a standing offer to me accepts it") {
    auto state = social_game();
    REQUIRE(nearest_interactable(state)); CHECK(nearest_interactable(state)->kind==interactable_kind::dap);
    request_dap(state,2); REQUIRE(state.dap_pending); CHECK(!state.dap_pending->accept);
    REQUIRE(!state.net_commands.empty()); CHECK(state.net_commands.back().type==net_command_type::offer_dap);
    CHECK(state.net_commands.back().target_account==2); CHECK(!dap_holds_movement(state));
    const auto start=state.player.position;
    game_input input; input.forward_held=true; update_game(state,input,0.1f);
    CHECK(state.player.position!=start);  // asking never holds the asker
    state.online.dap_offers[1]=room_dap_offer{1,2,7,dap_offer_expiry(state.online.server_now,state.tuning.dap)};
    reconcile_dap(state); CHECK(!state.dap_pending);
    CHECK(!dap_available(state,2));  // my offer stands: no prompt to send it again
    state.online.server_now=state.online.dap_offers[1].expires_at;
    CHECK(dap_available(state,2));   // lapsed: free to ask again, no cooldown

    auto target=social_game();
    target.online.dap_offers[2]=room_dap_offer{2,1,7,dap_offer_expiry(target.online.server_now,target.tuning.dap)};
    REQUIRE(dap_offer_to_me(target,2)); CHECK(!dap_holds_movement(target));
    const auto before=target.player.position;
    update_game(target,input,0.1f);
    CHECK(target.player.position!=before);  // an unanswered offer never holds its target
    target.player.position=before;
    target.online.server_now=target.online.dap_offers[2].expires_at; CHECK(!dap_offer_to_me(target,2));
    target.online.server_now-=1;
    request_dap(target,2); REQUIRE(target.dap_pending); CHECK(target.dap_pending->accept);
    CHECK(target.net_commands.back().type==net_command_type::accept_dap); CHECK(target.net_commands.back().target_account==2);
    CHECK(dap_holds_movement(target));
}
TEST_CASE("dap offer to me shows over its asker only while I can take it") {
    auto game=social_game();
    game.remote_avatars[2].position=game.online.players[2].motion->position;
    game.online.players[2].name="ARNE";
    refresh_static_anchor_cache(game);
    const auto prompt=[&]() -> std::string {
        const auto data=make_render_data(game,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
        CHECK(data.name_tags.size()==1); return data.name_tags.empty() ? std::string("missing") : data.name_tags[0].prompt;
    };
    CHECK(prompt().empty());
    game.online.dap_offers[2]=room_dap_offer{2,1,7,dap_offer_expiry(game.online.server_now,game.tuning.dap)};
    CHECK(prompt()==format_text(shipped_text_assets(),text_dap_offer,{{"name","ARNE"}}));
    CHECK(prompt().find("ARNE")!=std::string::npos);
    const auto data=make_render_data(game,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
    const auto view_proj=glm::perspective(glm::radians(60.0f),4.0f/3.0f,0.01f,100.0f)*
        glm::lookAt(glm::vec3(0,1.5f,-1.5f),glm::vec3(0,1.5f,1.2f),world_up);
    for (const overlay_grid grid : {overlay_grid{640,480},overlay_grid{854,480},overlay_grid{1120,480}}) {
        overlay_batch batch; batch.grid=grid; draw_hud(batch,shipped_text_assets(),data,view_proj);
        CHECK(batch.truncated_text_count==0);
    }
    game.online.players[2].motion->position.z=game.tuning.dap.reach_meters/game.tuning.scale.meters_per_world_unit+0.1f;
    CHECK(prompt().empty());  // out of reach
    game.online.players[2].motion->position.z=1.2f; game.online.dap_offers[2].target=3;
    CHECK(prompt().empty());  // offered to someone else
    game.online.dap_offers[2].target=1; game.online.server_now=game.online.dap_offers[2].expires_at;
    CHECK(prompt().empty());  // lapsed
}
TEST_CASE("dap uses nearest F pending acknowledgement refusal and session guards without offline progress") {
    auto state = social_game();
    REQUIRE(nearest_interactable(state)); CHECK(nearest_interactable(state)->kind==interactable_kind::dap);
    state.ball=my_ball{0,glm::vec3(20,0,20),3,ball_place::at_rest,ball_kind::scored};
    state.online.balls[1]=room_ball{0,state.ball->position,3,false,ball_kind::scored};
    const auto revision=state.terrain_render_revision;
    state.online.effects.push_back(active_effect{item_source("boost"),{"xp.social",effect_bucket::increased,1.0f,effect_duration::seconds,10},0,100000});
    const auto saved=state.save.skills;
    state.online.dap_offers[2]=room_dap_offer{2,1,7,dap_offer_expiry(state.online.server_now,state.tuning.dap)};
    request_dap(state,2); REQUIRE(state.dap_pending); REQUIRE(!state.net_commands.empty());
    CHECK(state.net_commands.back().type==net_command_type::accept_dap); CHECK(state.net_commands.back().target_account==2);
    CHECK(state.ball->strokes==3); CHECK(state.ball->position==glm::vec3(20,0,20));
    CHECK(state.terrain_render_revision==revision); CHECK(state.online.effects.size()==1);
    CHECK(state.net_commands.back().room_id==7); CHECK(!(nearest_interactable(state)));
    const auto count=state.net_commands.size(); request_dap(state,2); CHECK(state.net_commands.size()==count);
    state.online.refusals.push_back({reducer_accept_dap,error_too_far}); update_online_play(state,0);
    CHECK(!(state.dap_pending)); CHECK(state.save.skills.size()==saved.size()); CHECK(state.online.progress.skills.empty());
    request_dap(state,2); state.online.daps[9]=paired(state); state.online.dap_offers.clear(); reconcile_dap(state);
    CHECK(!(state.dap_pending)); CHECK(dap_holds_movement(state));
    const auto pose=state.player.position; const auto ball=state.ball; const auto strokes=state.round->strokes;
    game_input input; input.forward_held=true; update_game(state,input,0.05f);
    CHECK(state.player.position==pose); CHECK(state.ball.has_value()==ball.has_value()); CHECK(state.round->strokes==strokes);
    state.online.server_now+=static_cast<std::int64_t>(state.tuning.dap.seconds*1000000.0f);
    REQUIRE(dap_available(state,2)); request_dap(state,2);
    CHECK(state.net_commands.back().type==net_command_type::offer_dap); state.dap_pending.reset();
    state.hub_flow.ball_request=net_command_type::tee_up; CHECK(!(dap_available(state,2))); state.hub_flow.ball_request.reset();
    state.hub_flow.travel_course="elsewhere"; CHECK(!(active_dap(state,1))); CHECK(!(dap_available(state,2)));
    state.hub_flow.travel_course.clear(); state.play=play_mode::offline; state.net_commands.clear(); request_dap(state,2);
    CHECK(state.net_commands.empty()); CHECK(state.save.skills.size()==saved.size());
}
TEST_CASE("dap paired row is a snapshot with matching partners time and no replay after expiry or teardown") {
    auto first=social_game(); auto second=social_game(); second.online.account_id=2;
    room_rows a,b; server_clock clock;
    a.begin(7,first); b.begin(7,second);
    stdb_row row{}; row.dap={9,7,1,2,10000000,0,0,0,0,0,1.2f};
    stdb_event event{}; event.table=STDB_TABLE_DAP; event.change=STDB_ROW_INSERT; event.row=row;
    CHECK(a.apply(event,1,0,clock,first)); CHECK(b.apply(event,2,0,clock,second));
    a.ready(first); b.ready(second);
    REQUIRE(first.online.daps.size()==1); REQUIRE(second.online.daps.size()==1);
    CHECK(first.online.daps.at(9).second==2); CHECK(second.online.daps.at(9).first==1);
    CHECK(first.online.daps.at(9).started_at==second.online.daps.at(9).started_at);
    first.online.server_now=20000000; CHECK(!(active_dap(first,1)));
    CHECK(first.save.skills.empty()); CHECK(first.online.progress.skills.empty());
    event.change=STDB_ROW_DELETE; a.apply(event,1,0,clock,first); a.publish(first); CHECK(first.online.daps.empty());
    b.clear(second); CHECK(second.online.daps.empty()); CHECK(!(second.dap_pending));
    event.row.dap.room_id=8; a.apply(event,1,0,clock,first); a.publish(first); CHECK(first.online.daps.empty());
}
TEST_CASE("dap pending partner departure timeout and travel always release presentation") {
    auto state=social_game(); request_dap(state,2); state.online.players.erase(2); reconcile_dap(state); CHECK(!(state.dap_pending));
    state=social_game(); request_dap(state,2); state.online.server_now+=10000000; reconcile_dap(state); CHECK(!(state.dap_pending));
    state=social_game(); state.online.daps[9]=paired(state); REQUIRE(active_dap(state,1));
    state.online.players.erase(2); CHECK(!(active_dap(state,1)));
    clear_online_presentation(state); CHECK(state.online.daps.empty());
}
TEST_CASE("dap Social award uses each recipient's own effective XP and keeps input progress immutable") {
    const auto reward=shipped_content().rewards.dap;
    CHECK(reward.skill_id=="social"); CHECK(reward.xp>0);
    save_data before;
    active_effect boost{item_source("test"), {"xp.social",effect_bucket::increased,1.0f,effect_duration::seconds,10},0,10000};
    const auto first=award_xp(before,reward,{{boost},1000});
    const auto second=award_xp(before,reward,{{},1000});
    REQUIRE(first.awarded.size()==1); REQUIRE(second.awarded.size()==1);
    CHECK(first.awarded[0].xp==reward.xp*2); CHECK(second.awarded[0].xp==reward.xp);
    CHECK(before.skills.empty());
    CHECK(dap_award_key(9,1)=="dap:9:1");
    CHECK(dap_award_key(9,1)!=dap_award_key(9,2));
    CHECK(dap_award_key(9,1)!=dap_award_key(10,1));
}
TEST_CASE("dap slap sounds once per pair from the contact, never for a pair first seen after it") {
    auto state=social_game(); state.online.daps[9]=paired(state);
    const auto contact=dap_contact_at(state.online.daps[9].started_at,state.tuning.dap);
    const auto slaps=[&] {
        return std::count_if(state.audio_events.begin(),state.audio_events.end(),[](const audio_event& e) { return e.type==audio_event_type::dap_slap; });
    };
    state.online.server_now=contact-1; sound_daps(state); CHECK(slaps()==0);
    state.online.server_now=contact; sound_daps(state); REQUIRE(slaps()==1);
    const auto slap=std::find_if(state.audio_events.begin(),state.audio_events.end(),[](const audio_event& e) { return e.type==audio_event_type::dap_slap; });
    CHECK(near(glm::distance(slap->position,dap_contact_point(state.online.daps[9],state.tuning)),0.0f));
    state.online.server_now+=10000; sound_daps(state); CHECK(slaps()==1);
    state.audio_events.clear(); state.online.daps.erase(9); sound_daps(state); CHECK(state.daps_heard.empty());
    auto late=social_game(); late.online.daps[10]=paired(late);
    late.online.server_now=static_cast<std::int64_t>(late.online.daps[10].started_at+late.tuning.dap.seconds*late.tuning.dap.release_share*1000000.0f)+1;
    sound_daps(late); CHECK(late.audio_events.empty());
}
TEST_CASE("dap offer rows are room scoped snapshots keyed by their asker") {
    auto state=social_game(); room_rows rows; server_clock clock;
    rows.begin(7,state);
    stdb_row row{}; row.dap_offer={2,7,1,20000000};
    stdb_event event{}; event.table=STDB_TABLE_DAP_OFFER; event.change=STDB_ROW_INSERT; event.row=row;
    CHECK(rows.apply(event,1,0,clock,state)); rows.ready(state);
    REQUIRE(state.online.dap_offers.size()==1); CHECK(state.online.dap_offers.at(2).target==1);
    CHECK(state.online.dap_offers.at(2).expires_at==20000000); CHECK(dap_offer_to_me(state,2));
    event.row.dap_offer.target=3; event.change=STDB_ROW_UPDATE; rows.apply(event,1,0,clock,state); rows.publish(state);
    REQUIRE(state.online.dap_offers.size()==1); CHECK(!dap_offer_to_me(state,2));
    event.change=STDB_ROW_DELETE; rows.apply(event,1,0,clock,state); rows.publish(state); CHECK(state.online.dap_offers.empty());
    event.change=STDB_ROW_INSERT; event.row.dap_offer.room_id=8; rows.apply(event,1,0,clock,state); rows.publish(state);
    CHECK(state.online.dap_offers.empty());
}
TEST_CASE("dap right hands slap palm to palm, thumbs up, fingers at the partner, on screen in all three views") {
    const auto tuning=shipped_content().tuning;
    const float distance=1.2f;
    for (const auto yaw : {0.0f,1.2f,-2.1f}) {
        const auto front=yaw_direction(yaw);
        const auto left=yaw_left(front);
        const room_dap pair{9,1,2,10000000,glm::vec3(0),front*distance};
        const auto now=dap_contact_at(pair.started_at,tuning.dap);
        const auto a=paired_dap_pose(pair,1,now,tuning);
        const auto b=paired_dap_pose(pair,2,now,tuning);
        CHECK(near(glm::distance(a.palm,b.palm),a.size.palm.z));  // surfaces touch, never overlap
        CHECK(near(glm::distance((a.palm+b.palm)*0.5f,dap_contact_point(pair,tuning)),0.0f));
        CHECK(glm::dot(b.palm-a.palm,left)>0);  // my right hand on my right of theirs
        CHECK(glm::dot(a.facing,left)>0.99f); CHECK(glm::dot(b.facing,a.facing)<-0.99f);  // palm to palm
        CHECK(glm::dot(a.fingers,front)>0.99f); CHECK(glm::dot(b.fingers,front)<-0.99f);
        CHECK(glm::dot(a.thumb_side,world_up)>0.99f); CHECK(glm::dot(b.thumb_side,world_up)>0.99f);
        // Raised and swung in with the fingers already at the partner; hanging at rest, on the right.
        const auto raised=paired_dap_pose(pair,1,static_cast<std::int64_t>(pair.started_at+tuning.dap.windup_share*tuning.dap.seconds*1000000.0f),tuning);
        CHECK(glm::dot(raised.fingers,front)>0.99f); CHECK(raised.grip==0.0f);
        const auto at_start=paired_dap_pose(pair,1,pair.started_at,tuning);
        CHECK(glm::dot(at_start.wrist-pair.first_position,left)<0);
        CHECK(glm::dot(at_start.fingers,world_up)<-0.99f);
        const auto eye_height=world_up*tuning.camera.walking_eye_height;
        const auto middle=(pair.first_position+pair.second_position)*0.5f;
        for (const auto aspect : {4.0f/3.0f,16.0f/9.0f,21.0f/9.0f}) {
            for (const bool first : {true,false}) {
                const auto eye=(first?pair.first_position:pair.second_position)+eye_height;
                const auto facing=first?front:-front;
                const auto& me=first?a:b; const auto& them=first?b:a;
                const auto mine=screen(eye,facing,me.palm,aspect);
                const auto theirs=screen(eye,facing,them.palm,aspect);
                CHECK(std::abs(mine.x)<0.1f); CHECK(mine.y<0); CHECK(mine.y>-1);
                CHECK(std::abs(theirs.x)<0.1f); CHECK(theirs.y<0); CHECK(theirs.y>-1);
                CHECK(mine.x>theirs.x);  // each sees their own hand on their right
                const auto thumb=screen(eye,facing,me.palm+me.thumb_side*me.size.palm.x,aspect);
                CHECK(thumb.y>mine.y);  // thumb up: a hand drawn upside down fails
                CHECK(glm::dot(me.fingers,me.palm-eye)>0);  // my fingers point away, at theirs
            }
            // An observer at the first's left side sees the two palms together, thumbs up.
            const auto eye=middle+left*2.8f+eye_height;
            const auto mine=screen(eye,-left,a.palm,aspect);
            const auto theirs=screen(eye,-left,b.palm,aspect);
            CHECK(glm::distance(mine,theirs)<0.05f); CHECK(std::abs(mine.x)<0.1f);
            CHECK(screen(eye,-left,a.palm+a.thumb_side*a.size.palm.x,aspect).y>mine.y);
            CHECK(screen(eye,-left,b.palm+b.thumb_side*b.size.palm.x,aspect).y>theirs.y);
            CHECK(screen(eye,-left,a.palm+a.fingers*a.size.palm.y,aspect).x<mine.x);  // the first stands on its right, fingers pointing left at the second
        }
    }
}
TEST_CASE("dap hand is seven blocks joined end to end, its fingers and thumb curled round the other's after the slap") {
    const auto tuning=shipped_content().tuning;
    const auto& t=tuning.dap;
    const room_dap pair{9,1,2,0,glm::vec3(0),glm::vec3(0,0,1.2f)};
    const auto at=[&](const float share) { return paired_dap_pose(pair,1,static_cast<std::int64_t>(share*t.seconds*1000000.0f),tuning); };
    CHECK(at(t.contact_share-0.01f).grip==0.0f);
    CHECK(near(at(t.clasp_share).grip,1.0f));
    CHECK(near(at(t.release_share-0.01f).grip,1.0f));
    CHECK(at(1.0f).grip==0.0f);
    for (const float share : {t.contact_share-0.01f,t.clasp_share}) {
        const auto pose=at(share);
        const auto blocks=dap_hand_blocks(pose);
        // Each finger and thumb block starts inside the one before: no gaps at a bent joint.
        for (const std::size_t i : {std::size_t{1},std::size_t{2},std::size_t{3},std::size_t{5},std::size_t{6}}) {
            const auto start=blocks[i].centre-blocks[i].along*blocks[i].half.y;
            const auto before_end=blocks[i-1].centre+blocks[i-1].along*blocks[i-1].half.y;
            CHECK(glm::distance(start,before_end)<blocks[i].half.z*1.01f+blocks[i-1].half.z);
        }
        const auto palm_reach=[&](const dap_hand_block& block) { return glm::dot(block.centre+block.along*block.half.y-pose.palm,pose.facing); };
        if (pose.grip==0.0f) {
            CHECK(std::abs(palm_reach(blocks[3]))<1e-4f);  // open: the finger tip in the palm's plane
        } else {
            CHECK(palm_reach(blocks[3])>pose.size.palm.z);  // gripped: round the other's hand
            CHECK(palm_reach(blocks[6])>pose.size.palm.z*0.5f);
        }
    }
    prop_batch hand;
    append_dap_hand(hand,at(t.clasp_share),glm::vec3(1),glm::vec3(0.5f),false);
    CHECK(hand.instances(false,prop_mesh::quad).size()==7U*6U);
    CHECK(hand.instances(false,prop_mesh::cylinder).empty()); CHECK(hand.instances(false,prop_mesh::sphere).empty());
}
TEST_CASE("dap hand is swung in fastest at the contact, held, then let fall") {
    const auto tuning=shipped_content().tuning;
    const auto& t=tuning.dap;
    const room_dap pair{9,1,2,0,glm::vec3(0),glm::vec3(0,0,1.2f)};
    const auto at=[&](const float share) {
        return paired_dap_pose(pair,1,static_cast<std::int64_t>(share*t.seconds*1000000.0f),tuning).wrist;
    };
    const float step=0.01f;
    const auto speed=[&](const float share) { return glm::distance(at(share),at(share-step))/(step*t.seconds); };
    const float swing_mid=(t.windup_share+t.contact_share)*0.5f;
    CHECK(speed(t.contact_share)>2.0f*speed(swing_mid));
    CHECK(speed(t.contact_share)*tuning.scale.meters_per_world_unit>2.0f);  // metres a second into the contact
    CHECK(glm::distance(at(t.contact_share),at(t.release_share))<1e-4f);
    CHECK(glm::distance(at(1.0f),at(0.0f))<1e-4f);
    // Drawn back before the swing: below the shoulder, behind it and out to the right.
    const auto pose=paired_dap_pose(pair,1,static_cast<std::int64_t>(t.windup_share*t.seconds*1000000.0f),tuning);
    CHECK(pose.wrist.z<pose.shoulder.z); CHECK(pose.wrist.y<pose.shoulder.y);
    CHECK(glm::dot(pose.wrist-pose.shoulder,yaw_left(glm::vec3(0,0,1)))<0);
}
TEST_CASE("dap arm bends at the elbow, the same limb drawn by a figure and in first person") {
    const auto tuning=shipped_content().tuning;
    const room_dap pair{9,1,2,0,glm::vec3(0),glm::vec3(0,0,1.2f)};
    const auto pose=paired_dap_pose(pair,1,dap_contact_at(0,tuning.dap),tuning);
    // Bent: the elbow below the shoulder-to-wrist line and out to the right.
    const auto middle=0.5f*(pose.shoulder+pose.wrist);
    CHECK(glm::distance(pose.elbow,middle)>0.05f); CHECK(pose.elbow.y<middle.y);
    CHECK(glm::dot(pose.elbow-middle,yaw_left(glm::vec3(0,0,1)))<0);
    // Hanging at rest it is straight.
    const auto rest=paired_dap_pose(pair,1,0,tuning);
    CHECK(near(glm::distance(rest.elbow,0.5f*(rest.shoulder+rest.wrist)),0.0f));
    render_remote_avatar figure; figure.carried_club_model="club_iron"; figure.crouch=0.5f;
    pose_for_dap(figure,pose,pair.first_position);
    REQUIRE(figure.dap); CHECK(!figure.reach);
    CHECK(figure.carried_club_model.empty()); CHECK(figure.crouch==0.0f);
    render_remote_avatar plain; plain.position=figure.position; plain.yaw=figure.yaw;
    world_marker_batch dapping, standing;
    append_remote_avatar(dapping,figure,tuning.camera.walking_eye_height,0.05f,test_scene_colors());
    append_remote_avatar(standing,plain,tuning.camera.walking_eye_height,0.05f,test_scene_colors());
    CHECK(dapping.instances(prop_mesh::cylinder).size()==standing.instances(prop_mesh::cylinder).size()+1);  // upper arm and forearm
    CHECK(dapping.instances(prop_mesh::sphere).size()==standing.instances(prop_mesh::sphere).size()+1);      // the elbow
    prop_batch drawn_by_figure, first_person;
    append_dap_hand(drawn_by_figure,pose,glm::vec3(1),glm::vec3(0.5f),false);
    append_dap_hand(first_person,pose,glm::vec3(1),glm::vec3(0.5f),true);
    CHECK(first_person.instances(false,prop_mesh::cylinder).size()==2);
    CHECK(first_person.instances(false,prop_mesh::sphere).size()==1);
    CHECK(drawn_by_figure.instances(false,prop_mesh::cylinder).empty());
    // The first-person shoulder is the figure's: right of a figure facing +z, at its shoulder height.
    const float h=tuning.camera.walking_eye_height*1.08f;
    CHECK(pose.shoulder.x<0); CHECK(near(pose.shoulder.y,0.78f*h)); CHECK(near(pose.arm_radius,0.045f*h));
}
TEST_CASE("dap hint and Social icon and XP display fit supported aspect ratios") {
    auto game=social_game();
    game.online.progress.skills["social"].xp=50;
    refresh_static_anchor_cache(game);
    const auto data=make_render_data(game,shipped_text_assets(),shipped_content().skills,render_meshes{},test_props(),60,true);
    REQUIRE(data.key_hints); CHECK(std::string(data.key_hints)==text_dap_hint);
    for (const overlay_grid grid : {overlay_grid{640,480},overlay_grid{854,480},overlay_grid{1120,480}}) {
        overlay_batch batch; batch.grid=grid; draw_hud(batch,shipped_text_assets(),data,glm::mat4(1));
        CHECK(batch.truncated_text_count==0);
    }
}

TEST_CASE("dap assembled local partner and observer frames use the same server timeline") {
    auto game=social_game(); game.online.daps[9]=paired(game);
    game.online.server_now=dap_contact_at(game.online.daps[9].started_at,game.tuning.dap);
    game.hand=handedness::left; game.online.players[1].hand=handedness::left;
    game.remote_avatars[2].position=game.online.players[2].motion->position;
    game.remote_avatars[2].mode=motion_mode::cart; // a stale presentation must yield to the accepted on-foot pair
    refresh_static_anchor_cache(game);
    const auto frame=make_render_data(game,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
    REQUIRE(frame.dap_hand); REQUIRE(frame.remote_avatars.size()==1); REQUIRE(frame.remote_avatars[0].dap);
    CHECK(!frame.remote_avatars[0].seated);
    REQUIRE(frame.my_figure); REQUIRE(frame.my_figure->dap); CHECK(frame.my_figure->dap->wrist==frame.dap_hand->wrist);
    auto before=game; before.online.daps.clear();
    const auto unchanged=make_render_data(before,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
    CHECK(frame.camera_position==unchanged.camera_position);
    CHECK(frame.camera_target==unchanged.camera_target);
    auto partner=game; partner.online.account_id=2; partner.hand=handedness::right;
    partner.player.position=game.online.players[2].motion->position;
    partner.player.yaw=glm::pi<float>(); partner.remote_avatars.clear(); partner.remote_avatars[1].position=glm::vec3(0);
    const auto other=make_render_data(partner,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
    REQUIRE(other.dap_hand); REQUIRE(other.remote_avatars.size()==1); REQUIRE(other.remote_avatars[0].dap);
    CHECK(near(glm::distance(frame.dap_hand->palm,frame.remote_avatars[0].dap->palm),frame.dap_hand->size.palm.z));
    CHECK(other.dap_hand->palm==frame.remote_avatars[0].dap->palm);
    CHECK(other.remote_avatars[0].dap->palm==frame.dap_hand->palm);
    auto observer=game; observer.online.account_id=3; observer.remote_avatars[1].position=glm::vec3(0);
    const auto seen=make_render_data(observer,shipped_text_assets(),game.skills,render_meshes{},test_props(),60,true);
    CHECK(!(seen.dap_hand)); REQUIRE(seen.remote_avatars.size()==2);
    REQUIRE(seen.remote_avatars[0].dap); REQUIRE(seen.remote_avatars[1].dap);
    CHECK(seen.remote_avatars[0].dap->palm==frame.dap_hand->palm);
    CHECK(seen.remote_avatars[1].dap->palm==frame.remote_avatars[0].dap->palm);
}
TEST_CASE("dap reward loader requires a positive reward and a listed earned Social skill") {
    const std::string base=R"({"shot_xp":{"skills":["golf_swing"],"xp":25},"movement_xp":{"walking":{"skill":"fitness","meters_per_xp":10},"cart_on_road":{"skill":"cart_driving","meters_per_xp":20}})";
    CHECK(!(parse_rewards_from_text(base+"}").has_value()));
    CHECK(!(parse_rewards_from_text(base+R"(,"dap_xp":{"skill":"social","xp":0}})").has_value()));
    CHECK(parse_rewards_from_text(base+R"(,"dap_xp":{"skill":"social","xp":10}})").has_value());
    CHECK(!(parse_rewards_from_text(base+R"(,"dap_xp":{"skill":"","xp":10}})").has_value()));
    auto skills=shipped_content().skills; auto rewards=shipped_content().rewards;
    for(auto& skill:skills.skills) { if(skill.id=="social") { skill.retired=true; } }
    CHECK(unpayable_skill(skills,rewards,game_state{}.items)=="social");
}
