//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room 3x3 Sharpen

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec4 n = HOOKED_tex(HOOKED_pos + vec2(0.0, -px.y));
    vec4 s = HOOKED_tex(HOOKED_pos + vec2(0.0,  px.y));
    vec4 e = HOOKED_tex(HOOKED_pos + vec2( px.x, 0.0));
    vec4 w = HOOKED_tex(HOOKED_pos + vec2(-px.x, 0.0));
    vec3 sharp = clamp(c.rgb * 1.6 - (n.rgb + s.rgb + e.rgb + w.rgb) * 0.15, 0.0, 1.0);
    return vec4(sharp, c.a);
}
