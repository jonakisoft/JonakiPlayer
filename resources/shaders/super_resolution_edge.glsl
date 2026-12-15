//!HOOK LUMA
//!BIND HOOKED
//!DESC Clean-Room Directional Edge Super-Resolution Pre-Pass

vec4 hook() {
    vec2 px = HOOKED_pt;
    float c = HOOKED_tex(HOOKED_pos).x;
    float n = HOOKED_tex(HOOKED_pos + vec2(0.0, -px.y)).x;
    float s = HOOKED_tex(HOOKED_pos + vec2(0.0,  px.y)).x;
    float e = HOOKED_tex(HOOKED_pos + vec2( px.x, 0.0)).x;
    float w = HOOKED_tex(HOOKED_pos + vec2(-px.x, 0.0)).x;
    float nw = HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).x;
    float ne = HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).x;
    float sw = HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).x;
    float se = HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).x;

    float gx = abs((ne + 2.0 * e + se) - (nw + 2.0 * w + sw));
    float gy = abs((sw + 2.0 * s + se) - (nw + 2.0 * n + ne));
    float edgeDir = (gx > gy) ? ((n + s) * 0.5) : ((e + w) * 0.5);
    float ringClampMin = min(min(n, s), min(e, w));
    float ringClampMax = max(max(n, s), max(e, w));
    float refined = clamp(c + (c - edgeDir) * 0.42, ringClampMin, ringClampMax);
    return vec4(refined, 0.0, 0.0, 1.0);
}
