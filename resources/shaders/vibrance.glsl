//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Adaptive Vibrance

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    float mx = max(c.r, max(c.g, c.b));
    float mn = min(c.r, min(c.g, c.b));
    float sat = mx - mn;
    float avg = (c.r + c.g + c.b) / 3.0;
    float boost = (1.0 - sat) * 0.45;
    vec3 res = clamp(mix(vec3(avg), c.rgb, 1.0 + boost), 0.0, 1.0);
    return vec4(res, c.a);
}
