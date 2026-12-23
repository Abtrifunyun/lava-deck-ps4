float caustic(vec2 p, float t) {
    vec2 w = p + 0.45 * vec2(noise(p * 0.8 + t * 0.25), noise(p * 0.8 + 7.0 - t * 0.25));
    return exp(-cells(w, t).y * 18.0);
}

vec3 scene(vec2 at) {
    float horizon = 0.42;
    vec3 fog = back * 0.7 + second * 0.1;
    vec3 c = mix(fog, mix(back, second, 0.55) * 1.1, smoothstep(horizon - 0.08, 1.0, uv.y));
    vec2 sun = vec2(aspect * 0.4, 1.7);
    vec2 toSun = at - sun;
    float angle = atan(toSun.x, -toSun.y);
    float rays = noise(vec2(angle * 11.0 + time * 0.04, time * 0.07)) + 0.7 * noise(vec2(angle * 27.0 - time * 0.06, 5.0 + time * 0.09));
    rays = pow(clamp(rays / 1.7, 0.0, 1.0), 3.0) * smoothstep(horizon - 0.15, 1.0, uv.y);
    c += mix(first, second, 0.3) * rays * 0.55;
    if (uv.y > 0.7) {
        float up = uv.y - 0.62;
        vec2 s = vec2((at.x - aspect * 0.5) / up, 1.0 / up) * 0.35 + vec2(time * 0.03, -time * 0.05);
        float web = caustic(s * 2.2, time * 0.7);
        float near = smoothstep(0.72, 1.0, uv.y);
        c += mix(first, vec3(1.0), 0.3) * pow(web, 1.5) * near * 0.55;
        c += first * near * near * 0.12;
    }
    float floorAt = horizon - 0.006 * sin(at.x * 3.0);
    if (uv.y < floorAt) {
        float dist = 0.32 / (floorAt - uv.y + 0.0001);
        float haze = 1.0 - exp(-dist * 0.42);
        vec2 f = vec2((at.x - aspect * 0.5) * dist, dist);
        float dunes = 0.5 + 0.5 * sin(f.y * 7.0 + 2.5 * noise(f * 1.3) + f.x * 1.5);
        vec3 sand = mix(back * 0.9, mix(first, second, 0.5) * 0.42, 0.45 + 0.2 * dunes);
        float light = 0.0;
        if (haze < 0.96) {
            vec2 p = f * 2.6;
            light = caustic(p + vec2(time * 0.08, 0.0), time * 0.8) + 0.7 * caustic(p * 1.45 + vec2(-time * 0.05, time * 0.04) + 9.0, time * 0.65 + 2.0);
            light = pow(light * 0.6, 1.7);
        }
        vec3 ground = sand * (0.55 + 0.35 * dunes) + first * light * 0.95;
        c = mix(ground, mix(fog, c, 0.6), haze);
    }
    for (int i = 0; i < 2; i++) {
        float n = float(i);
        float dist = 2.6 - 1.5 * n;
        float base = horizon - 0.32 / dist;
        float rise = (0.55 - 0.2 * n) / dist * max(fbm(vec2(at.x * (1.4 + 1.2 * n) + n * 21.0, n * 3.0)) - 0.47, 0.0) * 2.6;
        if (rise > 0.002 && uv.y > base && uv.y < base + rise + 0.004) {
            float top = smoothstep(base + rise + 0.003, base + rise - 0.002, uv.y);
            vec3 rock = mix(back * 0.38, second * 0.1, 0.5) * (0.75 + 0.5 * noise(at * vec2(14.0, 30.0)));
            rock += mix(first, second, 0.4) * 0.12 * smoothstep(base, base + rise, uv.y);
            c = mix(c, mix(rock, fog, 1.0 - exp(-dist * 0.42)), top);
        }
    }
    for (int i = 0; i < 4; i++) {
        float n = float(i);
        float root = aspect * (0.74 + 0.07 * n + 0.02 * hash(vec2(n, 2.0)));
        float sway = sin(time * 0.6 + n * 1.9 + uv.y * 3.0) * 0.04 * uv.y;
        float x = root + sway + 0.02 * sin(uv.y * 9.0 + n);
        float tall = 0.55 + 0.35 * hash(vec2(n, 3.0));
        float width = 0.016 * (1.0 - uv.y / tall) + 0.003;
        float blade = smoothstep(width, width * 0.2, abs(at.x - x)) * smoothstep(tall, tall - 0.04, uv.y);
        float edge = smoothstep(width * 0.2, width, at.x - x);
        vec3 kelp = mix(back * 0.2, fog, 0.25) + mix(first, second, 0.5) * 0.12 * edge * (1.0 - uv.y * 0.5);
        c = mix(c, kelp, blade * 0.94);
    }
    float lanes = 30.0;
    float lane = floor(at.x / aspect * lanes);
    for (int k = -1; k <= 1; k++) {
        for (int j = 0; j < 2; j++) {
            float n = lane + float(k);
            vec2 id = vec2(n, float(j) * 9.0 + 5.0);
            float depth = 0.3 + 0.7 * hash(id);
            vec2 speck = vec2((n + 0.15 + 0.7 * hash(id + vec2(0.0, 1.0))) / lanes * aspect + 0.02 * sin(time * 0.3 + n + float(j)),
                              fract(hash(id + vec2(0.0, 2.0)) - time * 0.012 * depth));
            float size = 0.0012 + 0.0034 * depth * depth;
            c += vec3(0.85, 0.95, 1.0) * smoothstep(size, 0.0, length(at - speck)) * 0.65 * depth;
        }
    }
    return c;
}
