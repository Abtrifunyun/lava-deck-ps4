vec3 scene(vec2 at) {
    vec2 centre = vec2(aspect * 0.5, 0.5);
    float turn = time * 0.025;
    vec2 p = mat2(cos(turn), -sin(turn), sin(turn), cos(turn)) * (at - centre) * 1.35;
    float t = time * 0.07;
    vec2 q = vec2(fbm(p + vec2(0.0, t)), fbm(p + vec2(5.2, 1.3) - t));
    vec3 dyes[3] = vec3[3](first, second, vec3(1.0, 0.82, 0.42));
    float lamp = exp(-length((at - centre - vec2(0.12, 0.08)) * vec2(0.8, 1.0)) * 1.3);
    vec3 c = back * (0.25 + 0.5 * lamp);
    vec2 away = vec2(0.022, -0.03);
    for (int i = 0; i < 3; i++) {
        float n = float(i);
        float scale = 1.1 + 0.3 * n;
        vec2 lp = p * scale + 2.8 * q + vec2(n * 3.7, -n * 2.1) + t * (0.6 + 0.35 * n);
        float f = fbm(lp);
        float g = fbm(lp - away * (1.0 + n) * scale);
        float edge = 0.5 + 0.025 * n + 0.035 * step(1.5, n);
        c *= 1.0 - 0.5 * smoothstep(edge - 0.04, edge + 0.06, g);
        float inside = smoothstep(edge, edge + 0.012, f);
        float rim = smoothstep(edge - 0.025, edge, f) * (1.0 - inside);
        float deep = smoothstep(edge, edge + 0.22, f);
        vec3 dye = dyes[i] * (0.6 + 0.5 * deep) * (0.65 + 0.6 * lamp);
        float relief = clamp((f - g) * 9.0, -1.0, 1.0);
        dye *= 1.0 + 0.35 * relief;
        dye += vec3(1.0, 0.96, 0.9) * smoothstep(0.25, 0.9, relief) * smoothstep(edge + 0.1, edge, f) * 0.35;
        c = mix(c, back * 0.1, rim * 0.85);
        c = mix(c, dye, inside * 0.95);
    }
    vec2 drift = p * 2.2 + vec2(time * 0.03, -time * 0.05) + q * 0.6;
    vec3 bubble = cells(drift, time * 0.2);
    float size = 0.18 + 0.12 * fract(bubble.z * 7.0);
    float inside = smoothstep(size, size - 0.02, bubble.x) * step(0.55, bubble.z);
    float rim = inside * smoothstep(size - 0.06, size - 0.015, bubble.x);
    c = mix(c, c * 1.3 + vec3(1.0, 0.95, 0.85) * 0.06, inside * 0.7);
    c += vec3(1.0, 0.95, 0.85) * rim * 0.22;
    float lens = length((uv - 0.5) * vec2(aspect, 1.0));
    return c * smoothstep(1.25, 0.5, lens);
}
