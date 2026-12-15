//!HOOK OUTPUT
//!BIND HOOKED
//!DESC Clean-Room LCD Viewing Angle Gamma/Contrast Compensation

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 corrected = pow(max(c.rgb, vec3(0.0)), vec3(0.88));
    corrected = clamp((corrected - 0.03) * 1.04, 0.0, 1.0);
    return vec4(corrected, c.a);
}
