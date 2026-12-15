//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Spherical Barrel Distortion

vec4 hook() {
    vec2 centered = HOOKED_pos * 2.0 - 1.0;
    float r2 = dot(centered, centered);
    float k = 0.22;
    vec2 warped = centered * (1.0 + k * r2) / (1.0 + k);
    vec2 uv = warped * 0.5 + 0.5;
    if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) {
        return vec4(0.0, 0.0, 0.0, 1.0);
    }
    return HOOKED_tex(uv);
}
