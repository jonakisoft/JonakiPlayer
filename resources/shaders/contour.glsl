//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Sobel Contour Outline

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    const vec3 luma = vec3(0.2126, 0.7152, 0.0722);
    float tl = dot(HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb, luma);
    float tc = dot(HOOKED_tex(HOOKED_pos + vec2( 0.0,  -px.y)).rgb, luma);
    float tr = dot(HOOKED_tex(HOOKED_pos + vec2( px.x, -px.y)).rgb, luma);
    float ml = dot(HOOKED_tex(HOOKED_pos + vec2(-px.x,  0.0)).rgb, luma);
    float mr = dot(HOOKED_tex(HOOKED_pos + vec2( px.x,  0.0)).rgb, luma);
    float bl = dot(HOOKED_tex(HOOKED_pos + vec2(-px.x,  px.y)).rgb, luma);
    float bc = dot(HOOKED_tex(HOOKED_pos + vec2( 0.0,   px.y)).rgb, luma);
    float br = dot(HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb, luma);
    float gx = -tl - 2.0 * ml - bl + tr + 2.0 * mr + br;
    float gy = -tl - 2.0 * tc - tr + bl + 2.0 * bc + br;
    float edge = clamp(sqrt(gx * gx + gy * gy) * 1.4, 0.0, 1.0);
    return vec4(clamp(mix(c.rgb, vec3(edge), 0.75), 0.0, 1.0), c.a);
}
