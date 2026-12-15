//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Edge Sharpen

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 nw = HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb;
    vec3 n  = HOOKED_tex(HOOKED_pos + vec2( 0.0,  -px.y)).rgb;
    vec3 ne = HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).rgb;
    vec3 w  = HOOKED_tex(HOOKED_pos + vec2(-px.x,  0.0)).rgb;
    vec3 e  = HOOKED_tex(HOOKED_pos + vec2( px.x,  0.0)).rgb;
    vec3 sw = HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).rgb;
    vec3 s  = HOOKED_tex(HOOKED_pos + vec2( 0.0,   px.y)).rgb;
    vec3 se = HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb;

    vec3 gx = -nw - 2.0 * w - sw + ne + 2.0 * e + se;
    vec3 gy = -nw - 2.0 * n - ne + sw + 2.0 * s + se;
    float edge = clamp(length(gx) + length(gy), 0.0, 1.0);
    vec3 blur = (n + s + e + w) * 0.25;
    vec3 res = clamp(c.rgb + (c.rgb - blur) * (0.45 + 0.85 * edge), 0.0, 1.0);
    return vec4(res, c.a);
}
