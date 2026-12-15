//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Smooth Deband

vec4 hook() {
    vec2 px = HOOKED_pt * 2.0;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 s1 = HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb;
    vec3 s2 = HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb;
    vec3 s3 = HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).rgb;
    vec3 s4 = HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).rgb;
    vec3 avg = (s1 + s2 + s3 + s4) * 0.25;
    float diff = length(c.rgb - avg);
    float w = smoothstep(0.03, 0.0, diff);
    float dither = (fract(sin(dot(HOOKED_pos * 1024.0, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) / 255.0;
    vec3 res = clamp(mix(c.rgb, avg, w * 0.65) + dither, 0.0, 1.0);
    return vec4(res, c.a);
}
