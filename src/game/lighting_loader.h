#pragma once

// The scene's light and colours from assets/picture/lighting.json: art
// direction for the renderer, loaded by app like picture.json, so not part
// of game_content. The light is keyed on the sun's elevation, not the clock,
// so dusk lasts as long as it would at the course's latitude; the colours
// are what each thing is, whatever the light.

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include <glm/vec3.hpp>

inline constexpr const char* lighting_path = "picture/lighting.json";

// The light at one sun elevation. A surface takes the sky's light from
// above and the ground's from below (blended by how it faces), plus the sun
// as much as it faces it; what lights an unlit thing is the sky's plus the
// sun's, so the noon key's two add up to 1.
struct lighting_key {
    float sun_elevation_deg = 0.0f;
    glm::vec3 sun_color{0.0f};       // the light along the sun
    glm::vec3 ambient_sky{0.0f};     // the light from the sky above
    glm::vec3 ambient_ground{0.0f};  // the light bounced up from the ground
    glm::vec3 sky_zenith{0.0f};      // the sky overhead
    // How far the course's sky panorama gives way to a sky shading from the
    // haze at the horizon to sky_zenith (0 the panorama as drawn).
    float sky_blend = 0.0f;
    glm::vec3 haze_tint{0.0f};  // multiplies the course's haze colour
    // The sky's glow along the horizon towards the sun, and how strongly it
    // shows (0..1).
    glm::vec3 horizon_glow{0.0f};
    float horizon_glow_strength = 0.0f;
    // The camcorder (renderer/camcorder_pass.h): what its iris lets in on top
    // of metering, the white it is set to (multiplies the picture), how far
    // it has raised gain (0..1, gain-up noise) and how much colour it keeps.
    float exposure = 0.0f;
    glm::vec3 white_balance{0.0f};
    float gain_noise = 0.0f;
    float saturation = 0.0f;
    // The mist lying low (lighting.glsl's mist_depth): it takes mist_density
    // of the light per metre on the area's lowest ground (by Koschmieder,
    // a visibility there of 3.912 / mist_density metres), thinning by e every
    // mist_height_meters up.
    float mist_height_meters = 0.0f;
    float mist_density = 0.0f;
};

// What the sky shows whatever the light (backdrop.frag): the sun, the moon
// and the stars, sized in degrees of sky so they look the same at any
// resolution, aspect and field of view.
struct sky_style {
    float sun_radius_deg = 0.0f;
    float sun_brightness = 0.0f;  // the disc, far past white for the camcorder to clip, bloom and smear
    float sun_halo_radius_deg = 0.0f;  // the sun's glare fades out this far from its centre
    float sun_halo_strength = 0.0f;    // 0..1
    float moon_radius_deg = 0.0f;
    glm::vec3 moon_color{0.0f};
    float moon_earthshine = 0.0f;   // how much of moon_color its dark side shows, 0..1
    float glow_width_deg = 0.0f;    // the horizon glow fades out this far round from the sun
    float glow_height_deg = 0.0f;   // and this far up from the horizon
    float star_spacing_deg = 0.0f;  // the sky is cut into cells this wide, each holding at most one star
    float star_density = 0.0f;      // the share of cells with a star, 0..1
    float star_radius_deg = 0.0f;   // never drawn smaller than a pixel
    float star_brightness = 0.0f;   // the brightest star, 0..1
    float star_twinkle = 0.0f;      // how much a star dims as it twinkles, 0..1
    float star_twinkle_hz = 0.0f;
    // The stars fade in as the sun sinks from stars_appear_deg to
    // stars_full_deg, and out towards the horizon below star_horizon_fade_deg.
    float stars_appear_deg = 0.0f;
    float stars_full_deg = 0.0f;
    float star_horizon_fade_deg = 0.0f;
    // The panorama's clouds (brighter than its mean by cloud_threshold, fully
    // by cloud_threshold + cloud_softness) catch the low sun as far as the
    // horizon glow shows: tinted towards the glow's colour, cloud_sun_gain
    // bright, within cloud_sun_width_deg of the sun, and multiplied by
    // cloud_shade away from it.
    float cloud_threshold = 0.0f;
    float cloud_softness = 0.0f;
    float cloud_sun_gain = 0.0f;
    float cloud_sun_width_deg = 0.0f;
    glm::vec3 cloud_shade{0.0f};
    // The cloud deck the sky's cover (game/weather_lighting.h) draws over the
    // panorama: noise on a ceiling over the camera, cloud_deck_scale cells
    // per unit of it across (a unit is as far as the ceiling is high),
    // drifting cloud_deck_drift units a second. Cloud wherever the noise is
    // over a threshold from cloud_deck_clear with no cover (none) to
    // cloud_deck_full under full cover, fully cloud cloud_deck_softness
    // past it. Its edges are cloud_deck_top times as bright as the sky
    // overhead, its thick middles cloud_deck_base of that.
    float cloud_deck_scale = 0.0f;
    float cloud_deck_drift = 0.0f;
    float cloud_deck_clear = 0.0f;
    float cloud_deck_full = 0.0f;
    float cloud_deck_softness = 0.0f;
    float cloud_deck_top = 0.0f;
    float cloud_deck_base = 0.0f;
    // A sun shower's rainbow, a ring round the point opposite the sun: the
    // primary rainbow_radius_deg out and rainbow_width_deg wide, red outside;
    // the secondary further out and wider, its colours reversed,
    // rainbow_secondary_share as bright. At its brightest it adds
    // rainbow_brightness of the sun's light; the sky inside the primary is
    // lighter by rainbow_inner_glow of the sun's light, and between the two
    // darker by rainbow_band_darkening (Alexander's band). It needs the sun
    // up: none with it on or below the horizon, full from
    // rainbow_sun_full_deg above it.
    float rainbow_radius_deg = 0.0f;
    float rainbow_width_deg = 0.0f;
    float rainbow_secondary_radius_deg = 0.0f;
    float rainbow_secondary_width_deg = 0.0f;
    float rainbow_secondary_share = 0.0f;
    float rainbow_brightness = 0.0f;
    float rainbow_inner_glow = 0.0f;
    float rainbow_band_darkening = 0.0f;
    float rainbow_sun_full_deg = 0.0f;
};

// What the weather (game/weather.h) does to the light (game/weather_lighting.h)
// and the ground. The sky's cover fades in and out over fade_seconds as
// drawn. Under full cover the sun keeps overcast_sun of its light and
// overcast_shadows of its shadows, overcast_scatter of the light it loses
// coming down from the whole sky; the sky's light, the haze and the sky
// turn overcast_grey of the way to grey, the sky overhead overcast_sky
// times overcast_sky_brightness times the clear sky's brightness there,
// in place of at least overcast_sky_blend of the sky panorama, keeping
// overcast_mottle of the panorama's clouds' contrast; the
// horizon's glow keeps overcast_glow; the haze adds overcast_haze and is full
// by overcast_haze_distance of its distance; the camcorder opens up by
// overcast_exposure and keeps overcast_saturation of its colour. Rain at
// its heaviest keeps rain_light of the light, darkens the clouds by
// rain_mottle where the panorama's are bright, adds rain_haze, shortens the haze to rain_haze_distance and
// adds rain_gain_noise. The thickest fog takes the sun's light like
// fog_cover of cloud, adds fog_haze (in which the sky fades), shortens the haze to
// fog_haze_distance and greys it fog_grey of the way. Soaked ground keeps
// wet_albedo of its colour and shines with wet_gloss, as sharp as
// wet_gloss_power. The air scatters the night lights' light towards the
// eye as thick as its visibility says: clear_visibility_meters in clear
// air, rain_visibility_meters in the heaviest rain, fog_visibility_meters
// in the thickest fog, each keeping on forwards as much as its
// *_forwardness (Henyey-Greenstein's g).
// The haze glows with the sun looking towards it, sun_glow_at_sun of the
// sun's light looking straight at it, spreading round the sky as far as
// sun_glow_spread (1 - Henyey-Greenstein's g: 1 even all round, small held
// close to the sun; make_render_sky_weather turns the two into g and its
// average, so the glare at the sun stays put as the spread changes); and there is always
// some mist: the haze grows with distance from its square (mist 0) towards
// straight (mist 1), the same at its full distance either way. The thickest
// fog adds fog_mist_density and the heaviest rain rain_mist_density to the
// low mist's density on the lowest ground (lighting_key::mist_density).
struct weather_style {
    float fade_seconds = 0.0f;
    float overcast_sun = 0.0f;
    float overcast_shadows = 0.0f;
    float overcast_scatter = 0.0f;
    float overcast_grey = 0.0f;
    glm::vec3 overcast_sky{0.0f};
    float overcast_sky_brightness = 0.0f;
    float overcast_sky_blend = 0.0f;
    float overcast_mottle = 0.0f;
    float overcast_glow = 0.0f;
    float overcast_haze = 0.0f;
    float overcast_haze_distance = 0.0f;
    float overcast_exposure = 0.0f;
    float overcast_saturation = 0.0f;
    float rain_light = 0.0f;
    float rain_mottle = 0.0f;
    float rain_haze = 0.0f;
    float rain_haze_distance = 0.0f;
    float rain_gain_noise = 0.0f;
    float fog_cover = 0.0f;
    float fog_haze = 0.0f;
    float fog_haze_distance = 0.0f;
    float fog_grey = 0.0f;
    float wet_albedo = 0.0f;
    float wet_gloss = 0.0f;
    float wet_gloss_power = 0.0f;
    float clear_visibility_meters = 0.0f;
    float clear_forwardness = 0.0f;
    float rain_visibility_meters = 0.0f;
    float rain_forwardness = 0.0f;
    float fog_visibility_meters = 0.0f;
    float fog_forwardness = 0.0f;
    float sun_glow_at_sun = 0.0f;
    float sun_glow_spread = 0.0f;
    float mist = 0.0f;
    float fog_mist_density = 0.0f;
    float rain_mist_density = 0.0f;
};

// Rain as drawn (renderer/weather_renderer.h): up to max_drops streaks in a
// volume_size box that wraps round the camera, max_drops of them at rain
// amount 1 and amount^drop_power of them at less (heavy rain far denser than
// light), falling from light_fall_speed
// towards heavy_fall_speed at amount 1 and blown by the wind at wind_height metres. A streak is as long as the
// drop falls in streak_seconds, light_alpha to heavy_alpha opaque, in
// `color` lit by the light there is, fading out nearer than near_fade
// metres and towards the box's edge.
struct rain_style {
    int max_drops = 0;
    float drop_power = 0.0f;
    float volume_size = 0.0f;
    float light_fall_speed = 0.0f;
    float heavy_fall_speed = 0.0f;
    float wind_height = 0.0f;
    float streak_seconds = 0.0f;
    float light_alpha = 0.0f;
    float heavy_alpha = 0.0f;
    float near_fade = 0.0f;
    glm::vec3 color{0.0f};
};

// The wind as drawn. Every flag hangs at flag_calm_speed (m/s at its height)
// and below, streams straight out at flag_full_speed and above, flapping
// from flag_calm_hz to flag_full_hz, its waves flag_flap of its length.
// Bits of grass and leaf (`speck_color`) blow past in a speck_volume_size
// box round the camera with the wind at speck_height metres: max_specks of
// them at speck_full_speed and up, speck_calm_share of that in calm, each a
// streak as long as it moves in speck_seconds, tumbling speck_tumble metres
// up and down, fading out nearer the camera than speck_near_fade metres.
struct wind_style {
    float flag_calm_speed = 0.0f;
    float flag_full_speed = 0.0f;
    float flag_calm_hz = 0.0f;
    float flag_full_hz = 0.0f;
    float flag_flap = 0.0f;
    int max_specks = 0;
    float speck_volume_size = 0.0f;
    float speck_height = 0.0f;
    float speck_full_speed = 0.0f;
    float speck_calm_share = 0.0f;
    float speck_seconds = 0.0f;
    float speck_tumble = 0.0f;
    float speck_near_fade = 0.0f;
    glm::vec3 speck_color{0.0f};
};

// The 3D ground by surface: the terrain and ponds.
struct ground_colors {
    glm::vec3 fairway{0.0f};
    glm::vec3 fairway_edge{0.0f};  // the fairway shades towards this at its edge
    glm::vec3 rough{0.0f};
    glm::vec3 heavy_rough{0.0f};  // long grass, its seed heads lighter and drier
    glm::vec3 green{0.0f};
    glm::vec3 bunker{0.0f};
    glm::vec3 water{0.0f};
    glm::vec3 backdrop{0.0f};    // the plain under and around the course
    glm::vec3 pond_bed{0.0f};    // the mud a pond's floor turns to away from its banks
    glm::vec3 cart_path{0.0f};   // a cart path's top (renderer/cart_path_mesh.h)
};

// How the printed maps of a course look (the course map and the hole signs'
// faces): the paper, the ink of each surface and of what is marked over it.
// Their own palette, never the 3D ground's colours.
struct map_inks {
    glm::vec3 paper{0.0f};
    glm::vec3 paper_shadow{0.0f};  // under the course map's sheet
    glm::vec3 fold{0.0f};          // its creases
    glm::vec3 fairway{0.0f};
    glm::vec3 rough{0.0f};
    glm::vec3 heavy_rough{0.0f};
    glm::vec3 green{0.0f};
    glm::vec3 bunker{0.0f};
    glm::vec3 water{0.0f};
    glm::vec3 tree{0.0f};          // a tree's crown
    glm::vec3 tree_shadow{0.0f};   // under it, to the lower right
    glm::vec3 tree_outline{0.0f};  // round a tree or a wood
    glm::vec3 tee{0.0f};  // a tee box
    glm::vec3 cart_path{0.0f};
    glm::vec3 fence{0.0f};
    glm::vec3 flagstick{0.0f};
    glm::vec3 flag{0.0f};
    glm::vec3 marker_outline{0.0f};  // round the marks
    glm::vec3 ball{0.0f};
    glm::vec3 player{0.0f};
    glm::vec3 bag{0.0f};
    // How far another hole's fairway, rough and green fade towards the paper
    // on a hole sign's map, 0..1.
    float other_hole_fade = 0.0f;
};

// The ball, tee boxes, cups and flags, aim dots and collectibles: lost balls,
// most in the ball's white, a share of them in one of the paints.
struct marker_colors {
    glm::vec3 ball{0.0f};
    glm::vec3 tee_grout{0.0f};
    glm::vec3 tee_tile{0.0f};
    glm::vec3 tee_mat{0.0f};
    std::vector<glm::vec3> collectible_paints;
    float collectible_paint_share = 0.0f;
    glm::vec3 cup{0.0f};
    glm::vec3 pin_pole{0.0f};
    glm::vec3 flag{0.0f};
};

// Other players: every figure's clothes, a shirt per player and a cap per
// group (picked by id), and their balls, tinted towards their shirt. A
// golfer's bag and cart are painted alike in their colour
// (game/gear_paint.h): the bag in a dark shade of it, the cart in a faded one.
struct figure_colors {
    glm::vec3 trousers{0.0f};
    glm::vec3 skin{0.0f};
    glm::vec3 cap{0.0f};  // out of a group
    glm::vec3 shoes{0.0f};
    std::vector<glm::vec3> shirts;
    std::vector<glm::vec3> group_caps;
    glm::vec3 ball{0.0f};
    float ball_shirt_share = 0.0f;
    std::vector<glm::vec3> bag_paints;   // one per favourite colour
    std::vector<glm::vec3> cart_paints;  // the same colours' carts
};

// The least light some things show, 0..1, so they stay readable when the
// light is gone: the ball, cup, flag and what glows of itself.
struct glow_floors {
    float ball = 0.0f;
    float cup = 0.0f;
    float pin_pole = 0.0f;
    float flag = 0.0f;
    float ember = 0.0f;
    float flight_path = 0.0f;
    float window = 0.0f;  // a lit window's glass
    float display = 0.0f;  // a lit dot on a display (the cart radio's face)
};

struct scene_colors {
    ground_colors ground;
    map_inks map;
    marker_colors markers;
    figure_colors figures;
    glow_floors glow;
};

// Shadows: a soft dark blob under the ball cast along the sun
// (core/light_frame.h, blob_shadow.vert), blobs at the feet of players,
// carts and trees, the shadow map of trees, floodlights, players and carts
// (renderer/shadow_map_pass.h) and
// the land's shadow behind hills at low sun (lighting.glsl's sun_shadow).
struct shadow_style {
    float blob_strength = 0.0f;  // how dark a blob is at its middle, 0..1
    // A blob's share of its strength with no sun: the faint dark under
    // things at night, 0..1.
    float night_share = 0.0f;
    // The sun's shadows fade in as it rises from sun_fade_start_deg to sun_fade_full_deg.
    float sun_fade_start_deg = 0.0f;
    float sun_fade_full_deg = 0.0f;
    float max_stretch = 0.0f;    // a blob is never cast longer than this many times its width, 1..16
    float contact_reach = 0.0f;  // metres: the night blob fades out as a thing rises this far off the ground
    float horizon_softness_deg = 0.0f;  // degrees of sun over which the land's shadow edge fades
    // What casts a blob: the drawn ball, its radius times ball_radius_scale,
    // cast along the sun. A player (player_radius) and a cart (cart_radius)
    // only darken the ground at their foot, foot_share of blob_strength dark
    // by day, their shadow the shadow map's; a tree likewise, always that
    // faint, tree_radius_share of its crown's radius wide.
    float ball_radius_scale = 0.0f;
    float player_radius = 0.0f;
    float cart_radius = 0.0f;
    float tree_radius_share = 0.0f;
    float foot_share = 0.0f;
    float pole_radius = 0.0f;  // a floodlight pole's blob at its foot
    // The shadow map: map_resolution texels square over map_extent
    // metres of ground, centred on the camera position; map_strength of the sun the shadow takes away (faded in like
    // the blobs), its edge blurred over map_softness texels, and faded out
    // over the outer map_edge_fade of the map.
    int map_resolution = 0;
    float map_extent = 0.0f;
    float map_strength = 0.0f;
    float map_softness = 0.0f;
    float map_edge_fade = 0.0f;
    // The map of the swaying trees is drawn again once a crown has moved this many of its texels (a calm day never).
    float map_pose_texels = 0.0f;
    // ... and once the sun has turned this many degrees (a 40 m caster's shadow under a sun 5 degrees up is 460 m
    // long: 0.02 degrees shifts its end a quarter of a texel).
    float map_sun_degrees = 0.0f;
};

// The sun's shafts in the haze (renderer/sun_shaft_pass.h): the shadows of
// trees, floodlights, players and carts on the shadow map take the sun's
// glow out of the haze they fall through, each ray stepped `steps` times out
// to reach_meters (the sky's rays and the far ground's end there); the pass
// is skipped when the most it could take is under min_glow. The same pass
// steps the beams of the `lamps` floodlights nearest the camera through
// their own shadow maps of the trees and floodlights (renderer/lamp_shadow_pass.h),
// lamp_map_resolution texels square, seen from lamp_near_meters out so a
// lamp's own head casts nothing.
struct shaft_style {
    int steps = 0;
    float reach_meters = 0.0f;
    float min_glow = 0.0f;
    int lamps = 0;
    int lamp_map_resolution = 0;
    float lamp_near_meters = 0.0f;
};

// A pond's water as drawn (renderer/water_renderer.h, water.frag). What lies
// under the surface is seen through the path the light takes in the water:
// each colour channel is absorbed per metre (red fastest), and what it loses
// is replaced by the water's own scatter_color, lit by the light there is,
// so deep water converges to that colour; no path counts for more than
// max_path_meters. The wind roughens the surface as the Beaufort scale says:
// a mirror below calm_wind_meters_per_second (still keeping
// calm_ripple_share of its ripples), no reflection left whole from
// rough_wind_meters_per_second (both at the wind's 10 m reference). Waves
// grow over the open water upwind of a point, full from full_fetch_meters,
// so the upwind shore stays glassy; gusts sweep patches of gust_cell_meters
// across with the wind, leaving gust_share of the waves between them. At
// full roughness the waves slope ripple_slope, ripple_wavelength_meters long
// for the longest, moving ripple_speed m/s, with fine ripples too small to
// draw tilting it by fine_slope more; the drawn waves fade by
// ripple_fade_meters into the fine ones, so far water blurs rather than
// flattening. Rain rings each cell of rain_ring_meters, sloping
// rain_ring_slope at the heaviest. The view through wobbles by
// refraction_pixels at most. The sun glints off the waves with
// glint_strength times the sun, in a lobe glint_sharpness sharp. The
// falls back on the sky. From under the surface the same absorption and
// scatter fog the view along its path, the sun's light shimmers on what lies
// under the surface in caustics (caustic_strength times the sun, patterns
// caustic_cell_meters across), and the view wobbles by wobble_height_share
// of the picture height. Within shore_soft_meters of a pond's outline the
// reflection gives way to the water's own light, as shallow water and a wet
// bank show, so the mirrored bank never meets the real one at a hard line.
struct water_style {
    float absorption_red = 0.0f;
    float absorption_green = 0.0f;
    float absorption_blue = 0.0f;
    glm::vec3 scatter_color{0.0f};
    float max_path_meters = 0.0f;
    float ripple_slope = 0.0f;
    float ripple_wavelength_meters = 0.0f;
    float ripple_speed = 0.0f;
    float ripple_fade_meters = 0.0f;
    float fine_slope = 0.0f;
    float calm_wind_meters_per_second = 0.0f;
    float rough_wind_meters_per_second = 0.0f;
    float calm_ripple_share = 0.0f;
    float full_fetch_meters = 0.0f;
    float gust_cell_meters = 0.0f;
    float gust_share = 0.0f;
    float rain_ring_slope = 0.0f;
    float rain_ring_meters = 0.0f;
    float refraction_pixels = 0.0f;
    float glint_strength = 0.0f;
    float glint_sharpness = 0.0f;
    float caustic_strength = 0.0f;
    float caustic_cell_meters = 0.0f;
    float wobble_height_share = 0.0f;
    float shore_soft_meters = 0.0f;
};

// The grass as drawn (terrain.frag). Fairways and greens are one even colour
// with fine tufts fixed in the world: fibre_*_meters across, each varying the
// colour by fibre_*_shade of it and tilting the light by fibre_*_slope (a
// green's finer and calmer than a fairway's, both calmer than the rough);
// tufts finer than a pixel fade out, and the wet shine dulls by what they
// would have shown. The night lights' light on the ground rolls off towards
// lamp_light_cap, so lamps overlapping on a pale green light it without
// clipping it white. The rough varies in patches patch_meters across
// by patch_share of its colour, as real turf does with soil and wear. Near
// the eye the rough stands up in blades (renderer/grass_renderer.h): tufts
// tuft_spacing_meters apart, blade_height_meters tall (the rough's first
// cut), blade_width_meters wide at the root (drawn at least blade_min_pixels
// wide, as much fainter as it is thinner, so blades finer than a pixel do not
// shimmer as the eye moves), thinning out by reach_meters,
// and beyond in `rings` rings in all, each twice as far out with its tufts
// twice as far apart and twice as wide, thinning into the next;
// the wind bends them by up to blade_sway of their height; each is
// base_shade of the rough's colour at its root and tip_shade at its tip.
// Heavy rough's blades stand heavy_blade_share times as tall. Every number
// here shows live when lighting.json is saved.
struct grass_style {
    float fibre_fairway_meters = 0.0f;
    float fibre_fairway_shade = 0.0f;
    float fibre_fairway_slope = 0.0f;
    float fibre_green_meters = 0.0f;
    float fibre_green_shade = 0.0f;
    float fibre_green_slope = 0.0f;
    float lamp_light_cap = 0.0f;
    float patch_meters = 0.0f;
    float patch_share = 0.0f;
    float tuft_spacing_meters = 0.0f;
    float blade_height_meters = 0.0f;
    float blade_width_meters = 0.0f;
    float blade_min_pixels = 0.0f;
    float reach_meters = 0.0f;
    float blade_sway = 0.0f;
    float base_shade = 0.0f;
    float tip_shade = 0.0f;
    float heavy_blade_share = 0.0f;
    float rings = 0.0f;
};

// How a tree species is drawn (renderer/tree_model.h), by its name in
// assets/play/tuning/trees.json: its crown's shape (round, oval, cone for a
// spruce, umbrella for a pine's flat top, weeping, or a bush's dome from
// the ground); the trunk's share of its height below the crown and its
// thickness as a share of the crown's radius; how many stems rise from the
// ground (1 for a tree); how its branches grow (space colonization): how far
// the trunk leads up the crown (apical dominance, 1 a spruce's single leader),
// how much they bend toward the light and droop under their weight, the
// spacing of their ends (twig_spacing, of the crown's radius) and the pipe
// model's exponent (Leonardo's rule, r^n = sum of the children's r^n); how
// many leaf clumps sit at the branch ends, each clump's size as a share of
// the crown's radius, how far a clump hangs (weeping), and how much taller
// than wide a grown one stands; how its fine twigs zig-zag (oak, beech) and
// hang as whips (birch, willow), and the haze of the finest twigs round them
// (dense on birch and clipped hedges, sparse on a weeping willow's whips); how much of the sun behind a leaf shines
// through it (thin broadleaves about 15%, needles less); its bark, the haze
// of its fine twigs and buds, its leaves fresh in spring, in summer, turned
// and withered (kept through winter: game/tree_season.h).
enum class crown_shape : std::uint8_t {
    round,
    oval,
    cone,
    umbrella,
    weeping,
    dome
};

struct tree_look {
    std::string name;
    crown_shape shape = crown_shape::round;
    float trunk_share = 0.0f;
    float trunk_radius = 0.0f;
    int stems = 0;
    float apical_dominance = 0.0f;
    float light_bend = 0.0f;
    float branch_droop = 0.0f;
    float twig_spacing = 0.0f;
    float pipe_exponent = 0.0f;
    int clumps = 0;
    float clump_size = 0.0f;
    float droop = 0.0f;
    float aspect = 0.0f;
    float twig_kink = 0.0f;
    float twig_hang = 0.0f;
    float twig_haze = 0.0f;
    float shine_through = 0.0f;
    glm::vec3 bark{0.0f};
    glm::vec3 twig{0.0f};
    glm::vec3 spring{0.0f};
    glm::vec3 summer{0.0f};
    glm::vec3 autumn{0.0f};
    glm::vec3 withered{0.0f};
};

// Where a tree is drawn as an image of its own grown model, a view grid
// baked per species and variant (renderer/tree_impostor.h): `azimuths` views
// round the tree at each of `elevations_degrees` (in the model's unit frame,
// rising, at most eight), each `tile_pixels` square. A run of trees is drawn so
// once its image is off from the model by at most `max_error_pixels` of the
// pass's own picture: that error is `radius_error` of the crown's radius plus
// `wind_error` of the tree's height per m/s of wind (the pose warp's reach).
struct tree_impostor_style {
    int azimuths = 0;
    std::vector<float> elevations_degrees;
    int tile_pixels = 0;
    float radius_error = 0.0f;
    float wind_error = 0.0f;
    float max_error_pixels = 0.0f;
    // Whole trees are drawn depth first once their crowns would cover the picture this many times over: by day,
    // and with the night lights on, when every pixel lit twice costs far more.
    float depth_first_coverage = 0.0f;
    float depth_first_coverage_lamps = 0.0f;
};

// Leaves falling from the crowns (renderer/falling_leaf.h), presentation only:
// how many a crown holds per square metre of its footprint (leaf area index
// over one leaf's area), a leaf's size, how fast it falls and how far and how
// often it flutters, how long it lies on the ground, how many more fall per m/s
// of wind, and the most drawn per tree and per pass. A leaf is drawn only where
// it covers at least `min_pixels` of the pass's picture.
struct falling_leaf_style {
    float leaves_per_square_meter = 0.0f;
    float leaf_size_meters = 0.0f;
    float fall_speed = 0.0f;
    float flutter_seconds = 0.0f;
    float flutter_meters = 0.0f;
    float lie_seconds = 0.0f;
    float wind_factor = 0.0f;
    int most_per_tree = 0;
    int most_per_pass = 0;
    float min_pixels = 0.0f;
};

// A light after dark: its colour times its intensity (past 1 blooms), and how
// far it reaches in metres.
struct night_light {
    glm::vec3 color{0.0f};
    float intensity = 0.0f;
    float radius = 0.0f;
};

// The lights that come on after dark (core/light_frame.h): round the ball, a
// cart's headlight and the floodlights' lamps (game/floodlights.h); the glow
// floors the ball and the cigarette's ember rise to, and how bright a lamp's
// face glows in the floodlight's colour, past 1 so the camcorder blooms and
// smears them. A surface takes a light as its reach says; the air (and the
// rain in it) takes it as a real lamp's, by the inverse square of the
// distance, as bright as a surface's at beam_near_share of its reach and
// softened over beam_core_meters, the lamp's housing: bright at the lamp,
// faint down its beam.
struct night_light_style {
    // The lights come on as the sun sinks from on_deg to full_deg.
    float on_deg = 0.0f;
    float full_deg = 0.0f;
    float ball_glow = 0.0f;
    float ember_glow = 0.0f;
    night_light ball;
    night_light headlight;
    float headlight_cone_deg = 0.0f;  // half the cone's width, to its edge
    float headlight_soft_deg = 0.0f;  // how far in from its edge it is full
    float headlight_pitch_deg = 0.0f;  // tipped down from level
    float headlight_forward = 0.0f;    // metres ahead of the driver
    float headlight_height = 0.0f;     // metres off the ground
    night_light floodlight;
    float floodlight_cone_deg = 0.0f;  // half the cone's width, to its edge
    float floodlight_soft_deg = 0.0f;  // how far in from its edge it is full
    float lamp_glow = 0.0f;
    float beam_near_share = 0.0f;
    float beam_core_meters = 0.0f;
};

// Lightning in a thunderstorm (core/lightning_frame.h): strikes_per_minute
// at full thunder, at random, each flashing for flash_seconds in a few
// pulses pulse_seconds long. bolt_share of them are bolts down to the
// horizon from a top between top_min_deg and top_max_deg up, the rest flash
// inside the cloud only. A strike is near_meters to far_meters away, its
// thunder heard after the sound covers that at sound_speed m/s: the close
// clap within close_meters, the far rumble beyond. As drawn
// (assets/picture/shaders/backdrop.frag), its bolt is bolt_width_deg wide,
// wandering up to bolt_jitter_deg either way, bolt_brightness bright in
// `color`, lighting the clouds within glow_radius_deg of its top by
// glow_strength. A real strike's bolt is drawn in the world instead
// (renderer/world_bolt.h): from world_bolt_height_meters up down to the
// golfer, never narrower than world_bolt_width_meters, its channel wandering
// world_bolt_wander of each of its segments' length.
struct lightning_style {
    float strikes_per_minute = 0.0f;
    float flash_seconds = 0.0f;
    float pulse_seconds = 0.0f;
    float bolt_share = 0.0f;
    float top_min_deg = 0.0f;
    float top_max_deg = 0.0f;
    float near_meters = 0.0f;
    float far_meters = 0.0f;
    float close_meters = 0.0f;
    float sound_speed = 0.0f;
    float bolt_width_deg = 0.0f;
    float bolt_jitter_deg = 0.0f;
    float bolt_brightness = 0.0f;
    float glow_radius_deg = 0.0f;
    float glow_strength = 0.0f;
    float world_bolt_height_meters = 0.0f;
    float world_bolt_width_meters = 0.0f;
    float world_bolt_wander = 0.0f;
    glm::vec3 color{0.0f};
};

// The ground's coarser stand-ins (renderer/render_mesh_lod.h). Each chunk of
// the ground gets `levels` index lists, each fewer triangles than the last
// and off the full ground by at most `finest_error_meters`, then
// `error_ratio` times as much for each level further, with every vertex
// colour, normal and sky value off by at most `attribute_error`. Mirrors
// of water draw a chunk as its coarsest level whose error spans at most
// `mirror_max_error_pixels` of the mirror's picture, 0 meaning the full ground;
// the picture and zoom always draw the full ground. The levels are made when a
// course loads.
inline constexpr int max_terrain_lod_levels = 6;
struct terrain_lod_style {
    int levels = 0;
    float finest_error_meters = 0.0f;
    float error_ratio = 0.0f;
    float attribute_error = 0.0f;
    float mirror_max_error_pixels = 0.0f;
};

struct lighting_palette {
    std::vector<lighting_key> keys;  // by rising sun elevation
    sky_style sky;
    scene_colors colors;
    shadow_style shadows;
    shaft_style shafts;
    water_style water;
    grass_style grass;
    terrain_lod_style terrain_lod;
    std::vector<tree_look> trees;
    tree_impostor_style tree_impostor;
    falling_leaf_style falling_leaves;
    night_light_style night_lights;
    weather_style weather;
    rain_style rain;
    wind_style wind;
    lightning_style lightning;
};

// nullopt unless every field is present (the sky's clouds, the shadows',
// night lights', weather's, rain's and wind's numbers within the ranges
// lighting_fields.h gives them, map_resolution a power of two), every colour is three numbers in
// 0..1, every glow, sky_blend, horizon_glow_strength, gain_noise,
// saturation and sky share in 0..1, exposure within 0.1..8, the sun's
// brightness within 1..64,
// every sky angle within 0..90 (the stars' sun elevations within -90..0, the
// full one below the appearing one), and the keys rise strictly in sun
// elevation within -90..90.
std::optional<lighting_palette> parse_lighting_from_text(const std::string& text);
std::optional<lighting_palette> load_lighting(const std::string& asset_root);
