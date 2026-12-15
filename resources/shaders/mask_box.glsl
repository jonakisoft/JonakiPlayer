//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Lower Corner Box Mask

vec4 hook() {
    vec4 col = HOOKED_tex(HOOKED_pos);
    // Attenuate bottom-right corner overlay region (9% x 7%) smoothly
    if (HOOKED_pos.x > 0.89 && HOOKED_pos.y > 0.91) {
        return vec4(col.rgb * 0.15, col.a);
    }
    return col;
}
