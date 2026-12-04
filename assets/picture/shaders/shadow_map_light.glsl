// Reading the shadow map of trees, floodlights, players and carts
// (renderer/shadow_map_pass.h), for the ground and tee boxes it falls on and
// the haze it darkens, and the poles of the flagsticks' own exact shadows.
// x: how much sun their shadow takes away, 0 with no map; y: its taps'
// spread, in map widths; z: its depth bias; w: the share of the map's
// half-width its edge fades over.

uniform sampler2DShadow u_shadow_map;
uniform vec4 u_shadow;
uniform mat4 u_shadow_to_world;  // the map's coordinates (0..1, and depth) to the world

// A flagstick's pole is far thinner than a texel of the map, so the map never
// holds it; its shadow is worked out here instead (renderer/flagstick_shadow.h
// does the same arithmetic on the CPU for tests, line for line). A point is in
// the pole's shadow where the ray from it to the sun passes close to the pole.
// The shadow is as wide as the pole is drawn, at every distance, however far
// past the map's reach: the pole's real radius, or half a pixel where that is
// wider, the pixel measured on the receiving surface itself, in the way the
// shadow's edge faces (from the screen derivatives of its world position), so
// each pass, and a shadow lying across a grazing view, gets a shadow a pixel thick.
const int max_flagsticks = 32;  // renderer/flagstick_shadow.h's max_shadow_flagsticks

layout(std140) uniform flagstick_shadows {
    vec4 flagstick_header;                // x: how many poles stand; y: a pole's real radius
    vec4 flagstick_pole[max_flagsticks];  // xyz: its foot; w: its height
};

// From the nearest point of the pole standing up from the origin to the point `from` (relative to the
// pole's foot) plus `t` along `sun`.
vec3 pole_connection(vec3 from, vec3 sun, float height, float t) {
    vec3 at = from + sun * t;
    return vec3(at.x, at.y - clamp(at.y, 0.0, height), at.z);
}

// The shortest such connection for the ray from `from` towards `sun` (t >= 0): the distance is convex in
// t, so it is least at the best level with the pole's side (clamped to where the ray is beside it) or at
// the best against either end. Its direction is the way the distance grows as the point moves.
vec3 pole_ray_connection(vec3 from, vec3 sun, float height) {
    float along = from.x * sun.x + from.z * sun.z;
    float level_squared = max(sun.x * sun.x + sun.z * sun.z, 1.0e-6);
    float rise = max(sun.y, 1.0e-4);
    float low = max(-from.y / rise, 0.0);
    float high = max((height - from.y) / rise, 0.0);
    vec3 best = pole_connection(from, sun, height, clamp(-along / level_squared, low, high));
    vec3 lower = pole_connection(from, sun, height, max(-(along + from.y * sun.y), 0.0));
    if (dot(lower, lower) < dot(best, best)) {
        best = lower;
    }
    vec3 upper = pole_connection(from, sun, height, max(-(along + (from.y - height) * sun.y), 0.0));
    if (dot(upper, upper) < dot(best, best)) {
        best = upper;
    }
    return best;
}

// How much of the sun the poles take away from the world point `point`, 0..1.
float flagstick_cover(vec3 point) {
    vec3 sun = sun_direction.xyz;
    int count = min(int(flagstick_header.x), max_flagsticks);
    if (count == 0 || sun.y <= 0.0) {
        return 0.0;
    }
    float level = sqrt(sun.x * sun.x + sun.z * sun.z);
    vec3 across = level > 1.0e-4 ? vec3(sun.z, 0.0, -sun.x) / level : vec3(1.0, 0.0, 0.0);
    vec3 pixel_dx = dFdx(point);
    vec3 pixel_dy = dFdy(point);
    float radius = flagstick_header.y;
    // The most a pixel is across in any way, to rule out the poles too far to reach.
    float widest = length(pixel_dx) + length(pixel_dy);
    float farthest = max(radius, 0.5 * widest) + 0.5 * widest;
    float cover = 0.0;
    for (int i = 0; i < count; ++i) {
        vec4 pole = flagstick_pole[i];
        vec3 from = point - pole.xyz;
        float flat_squared = from.x * from.x + from.z * from.z;
        // Out of reach: above the pole's top, or further across than the ray can come back.
        float reach = max(pole.w + farthest - from.y, 0.0) * level / sun.y + farthest;
        if (from.y > pole.w + farthest || flat_squared > reach * reach) {
            continue;
        }
        // The pole's own surface is never in its shadow.
        if (flat_squared <= radius * radius && from.y >= 0.0 && from.y <= pole.w) {
            continue;
        }
        vec3 connection = pole_ray_connection(from, sun, pole.w);
        float gap = length(connection);
        // One pixel across the way the shadow's edge faces here; the shadow is as wide as half of it at least,
        // soft over all of it, so its pixels sum to its width wherever it falls.
        vec3 facing = gap > 1.0e-5 ? connection / gap : across;
        float pixel = abs(dot(pixel_dx, facing)) + abs(dot(pixel_dy, facing));
        float half_width = max(radius, 0.5 * pixel);
        float edge = clamp((gap - (half_width - 0.5 * pixel)) / max(pixel, 1.0e-5), 0.0, 1.0);
        cover = max(cover, 1.0 - edge * edge * (3.0 - 2.0 * edge));
    }
    return cover;
}

// How much sun the map's casters let through to `coords` (where on the map, and
// the depth there, 0..1), 0..1: four soft taps on a turned square, each
// already a 2x2 filtered test.
float shadow_map_taps(vec3 coords) {
    if (u_shadow.x <= 0.0) {
        return 1.0;
    }
    vec2 from_middle = abs(coords.xy * 2.0 - 1.0);
    float inside = (1.0 - smoothstep(1.0 - u_shadow.w, 1.0, max(from_middle.x, from_middle.y))) *
        step(0.0, coords.z) * step(coords.z, 1.0);
    float depth = coords.z - u_shadow.z;
    float spread = u_shadow.y;
    float lit = 0.25 * (texture(u_shadow_map, vec3(coords.xy + vec2(-0.4, -1.0) * spread, depth)) +
                        texture(u_shadow_map, vec3(coords.xy + vec2(1.0, -0.4) * spread, depth)) +
                        texture(u_shadow_map, vec3(coords.xy + vec2(-1.0, 0.4) * spread, depth)) +
                        texture(u_shadow_map, vec3(coords.xy + vec2(0.4, 1.0) * spread, depth)));
    return 1.0 - u_shadow.x * inside * (1.0 - lit);
}

// How much sun reaches `coords`: the map's casters' shadow and the flagsticks' poles'.
float shadow_map_light(vec3 coords) {
    float light = shadow_map_taps(coords);
    if (u_shadow.x <= 0.0 || flagstick_header.x < 0.5) {
        return light;
    }
    vec3 world = (u_shadow_to_world * vec4(coords, 1.0)).xyz;
    return light * (1.0 - u_shadow.x * flagstick_cover(world));
}
