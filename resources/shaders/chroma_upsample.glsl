//!HOOK CHROMA
//!BIND HOOKED
//!DESC Clean-Room Bilateral Chroma Upsample Refinement

vec4 hook() {
    vec2 px = HOOKED_pt;
    vec4 c = HOOKED_tex(HOOKED_pos);
    vec2 uv0 = c.xy;
    vec2 uvN = HOOKED_tex(HOOKED_pos + vec2(0.0, -px.y)).xy;
    vec2 uvS = HOOKED_tex(HOOKED_pos + vec2(0.0,  px.y)).xy;
    vec2 uvE = HOOKED_tex(HOOKED_pos + vec2( px.x, 0.0)).xy;
    vec2 uvW = HOOKED_tex(HOOKED_pos + vec2(-px.x, 0.0)).xy;
    vec2 crisp = clamp(uv0 + (uv0 - 0.25 * (uvN + uvS + uvE + uvW)) * 0.3, vec2(-0.5), vec2(1.0));
    return vec4(crisp, c.zw);
}
