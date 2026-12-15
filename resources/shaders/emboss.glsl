//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Emboss Relief

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec3 tl = HOOKED_tex(HOOKED_pos + vec2(-px.x, -px.y)).rgb;
    vec3 br = HOOKED_tex(HOOKED_pos + vec2( px.x,  px.y)).rgb;
    vec3 diff = (br - tl) * 1.5 + vec3(0.5);
    float lum = dot(diff, vec3(0.299, 0.587, 0.114));
    return vec4(vec3(clamp(lum, 0.0, 1.0)), c.a);
}
