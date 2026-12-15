//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room BT.601 to BT.709 Color Matrix

vec4 hook() {
    vec4 c = HOOKED_tex(HOOKED_pos);
    float y  =  0.2990 * c.r + 0.5870 * c.g + 0.1140 * c.b;
    float cb = -0.1687 * c.r - 0.3313 * c.g + 0.5000 * c.b;
    float cr =  0.5000 * c.r - 0.4187 * c.g - 0.0813 * c.b;

    float r = clamp(y + 1.5748 * cr, 0.0, 1.0);
    float g = clamp(y - 0.1873 * cb - 0.4681 * cr, 0.0, 1.0);
    float b = clamp(y + 1.8556 * cb, 0.0, 1.0);
    return vec4(r, g, b, c.a);
}
