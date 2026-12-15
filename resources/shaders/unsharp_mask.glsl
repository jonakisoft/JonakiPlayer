//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Unsharp Mask

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 blur = c.rgb * 0.25;
    blur += (HOOKED_tex(HOOKED_pos + vec2( px.x,  0.0)).rgb +
             HOOKED_tex(HOOKED_pos + vec2(-px.x,  0.0)).rgb +
             HOOKED_tex(HOOKED_pos + vec2( 0.0,  px.y)).rgb +
             HOOKED_tex(HOOKED_pos + vec2( 0.0, -px.y)).rgb) * 0.125;
    blur += (HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb +
             HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).rgb +
             HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).rgb +
             HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb) * 0.0625;
    vec3 detail = c.rgb - blur;
    vec3 outCol = clamp(c.rgb + detail * 1.15, 0.0, 1.0);
    return vec4(outCol, c.a);
}
