//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Sinusoidal Wave Distortion

vec4 hook() {
    vec2 uv = HOOKED_pos;
    float waveX = sin(uv.y * 28.0) * 0.008;
    float waveY = cos(uv.x * 22.0) * 0.005;
    vec2 warped = clamp(uv + vec2(waveX, waveY), vec2(0.0), vec2(1.0));
    return HOOKED_tex(warped);
}
