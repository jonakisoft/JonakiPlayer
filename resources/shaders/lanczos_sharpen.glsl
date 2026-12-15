//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room 2-Tap Lanczos Lobe Sharpen Post-Resize

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 h = 0.5 * (HOOKED_tex(HOOKED_pos + vec2(px.x, 0.0)).rgb +
                    HOOKED_tex(HOOKED_pos - vec2(px.x, 0.0)).rgb);
    vec3 v = 0.5 * (HOOKED_tex(HOOKED_pos + vec2(0.0, px.y)).rgb +
                    HOOKED_tex(HOOKED_pos - vec2(0.0, px.y)).rgb);
    vec3 d = 0.25 * (HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb +
                     HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).rgb +
                     HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).rgb +
                     HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb);
    vec3 blur = 0.4 * h + 0.4 * v + 0.2 * d;
    vec3 minNb = min(min(h, v), min(c.rgb, d));
    vec3 maxNb = max(max(h, v), max(c.rgb, d));
    vec3 outRgb = clamp(c.rgb + (c.rgb - blur) * 0.55, minNb * 0.96, maxNb * 1.04);
    return vec4(clamp(outRgb, 0.0, 1.0), c.a);
}
