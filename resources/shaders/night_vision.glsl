//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Night Vision Boost

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    float luma = dot(c.rgb, vec3(0.299, 0.587, 0.114));
    float boosted = clamp(pow(luma, 0.65) * 1.45, 0.0, 1.0);
    return vec4(boosted * 0.25, boosted * 1.0, boosted * 0.35, c.a);
}
