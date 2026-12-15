//!HOOK MAIN
//!BIND HOOKED
//!DESC Clean-Room Cinematic 2.35:1 Letterbox Mask

vec4 hook() {
    float aspect = HOOKED_size.x / max(HOOKED_size.y, 1.0);
    float targetAspect = 2.35;
    if (aspect < targetAspect) {
        float visibleH = aspect / targetAspect;
        float bar = (1.0 - visibleH) * 0.5;
        if (HOOKED_pos.y < bar || HOOKED_pos.y > (1.0 - bar)) {
            return vec4(0.0, 0.0, 0.0, 1.0);
        }
    }
    return HOOKED_tex(HOOKED_pos);
}
