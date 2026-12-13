//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Limited Range (16-235 to 0-255)

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 mapped = clamp((c.rgb - vec3(16.0 / 255.0)) * (255.0 / 219.0), 0.0, 1.0);
    return vec4(mapped, c.a);
}
