//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Adaptive Local Contrast Sharpen

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 n = HOOKED_tex(HOOKED_pos + vec2(0.0, -px.y)).rgb;
    vec3 s = HOOKED_tex(HOOKED_pos + vec2(0.0,  px.y)).rgb;
    vec3 e = HOOKED_tex(HOOKED_pos + vec2( px.x, 0.0)).rgb;
    vec3 w = HOOKED_tex(HOOKED_pos + vec2(-px.x, 0.0)).rgb;
    vec3 localAvg = (n + s + e + w) * 0.25;
    float edgeMag = length(c.rgb - localAvg);
    float gain = mix(0.25, 0.95, clamp(edgeMag * 4.5, 0.0, 1.0));
    vec3 sharp = clamp(c.rgb + (c.rgb - localAvg) * gain, 0.0, 1.0);
    return vec4(sharp, c.a);
}
