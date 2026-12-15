//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room 3x3 Gaussian Soften

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 acc = c.rgb * 0.40;
    acc += HOOKED_tex(HOOKED_pos + vec2(0.0, -px.y)).rgb * 0.15;
    acc += HOOKED_tex(HOOKED_pos + vec2(0.0,  px.y)).rgb * 0.15;
    acc += HOOKED_tex(HOOKED_pos + vec2( px.x, 0.0)).rgb * 0.15;
    acc += HOOKED_tex(HOOKED_pos + vec2(-px.x, 0.0)).rgb * 0.15;
    return vec4(clamp(acc, 0.0, 1.0), c.a);
}
