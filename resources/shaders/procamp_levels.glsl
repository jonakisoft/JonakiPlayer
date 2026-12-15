//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Procamp Contrast & Gamma Enhance

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 gammaAdj = pow(clamp(c.rgb, 0.0, 1.0), vec3(0.94));
    vec3 contrastAdj = clamp((gammaAdj - 0.5) * 1.12 + 0.5, 0.0, 1.0);
    return vec4(contrastAdj, c.a);
}
