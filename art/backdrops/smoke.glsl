vec3 scene(vec2 at) {
    vec2 rel = at - vec2(aspect * 0.64, 0.56);
    vec3 c = mix(back * 0.95, back * 0.6, uv.y);
    float core = exp(-length(rel * vec2(0.8, 1.0)) * 2.6);
    c += mix(second, first, 0.7) * core * 0.32;
    c += mix(first, vec3(1.0), 0.6) * exp(-length(rel) * 16.0) * 0.35;
    vec2 w = vec2(fbm(at * 0.8 + vec2(time * 0.02, 0.0)), fbm(at * 0.8 + vec2(4.7, 1.3) - time * 0.015)) - 0.5;
    float travel = time * 0.016;
    for (int i = 0; i < 3; i++) {
        float n = float(i);
        float phase = fract(travel + n / 3.0);
        float lap = mod(floor(travel + n / 3.0) * 3.0 + n, 31.0);
        float zoom = 3.2 * pow(0.16, phase);
        vec2 p = rel * zoom + vec2(lap * 7.31, lap * 2.93);
        float f = fbm(p + w * (0.7 + 1.5 * phase));
        float ridge = pow(1.0 - abs(f * 2.0 - 1.0), 6.0 - 3.5 * phase);
        float body = smoothstep(0.45, 0.85, f);
        float fade = smoothstep(0.0, 0.3, phase) * smoothstep(1.0, 0.75, phase);
        vec3 tint = mix(mix(second, back, 0.45) * 0.7, mix(first, vec3(1.0), 0.18), phase);
        float lit = (0.35 + 1.4 * core) * mix(0.45, 1.3, phase);
        c *= 1.0 - fade * phase * smoothstep(0.42, 0.18, f) * 0.6;
        c += tint * (ridge * 0.5 + body * 0.22) * lit * fade;
    }
    for (int i = 0; i < 2; i++) {
        float n = float(i);
        float phase = fract(travel * 1.6 + n * 0.5);
        float lap = mod(floor(travel * 1.6 + n * 0.5) * 2.0 + n, 31.0);
        float zoom = 3.0 * pow(0.25, phase);
        float fade = smoothstep(0.0, 0.25, phase) * smoothstep(1.0, 0.8, phase);
        c += mix(first, vec3(1.0), 0.5) * stars(rel * zoom + lap * 11.7, 14.0, 0.12) * fade * (0.3 + 0.9 * phase);
    }
    return c;
}
