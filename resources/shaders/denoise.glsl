//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Spatial Denoise

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 sum = c.rgb;
    float wsum = 1.0;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            if (dx == 0 && dy == 0) continue;
            vec3 s = HOOKED_tex(HOOKED_pos + vec2(float(dx), float(dy)) * px).rgb;
            float diff = length(s - c.rgb);
            float w = exp(-diff * 18.0);
            sum += s * w;
            wsum += w;
        }
    }
    return vec4(sum / wsum, c.a);
}
