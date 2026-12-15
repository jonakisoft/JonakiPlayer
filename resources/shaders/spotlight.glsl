//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Radial Spotlight Vignette

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec2 uv = HOOKED_pos * 2.0 - 1.0;
    float r = length(uv);
    float falloff = smoothstep(1.25, 0.35, r);
    return vec4(c.rgb * mix(0.45, 1.06, falloff), c.a);
}
