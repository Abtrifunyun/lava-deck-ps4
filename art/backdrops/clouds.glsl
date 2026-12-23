float ridge(float x, float n) {
    return noise(vec2(x, n * 7.0)) * 0.7 + noise(vec2(x * 2.7, n * 7.0 + 3.0)) * 0.3;
}

vec3 scene(vec2 at) {
    float horizon = 0.3;
    vec3 haze = mix(back, second, 0.3);
    vec3 c = mix(haze, second * 0.86, smoothstep(horizon, 1.05, uv.y));
    vec2 sun = vec2(aspect * 0.8, 0.84);
    float sunAway = length(at - sun);
    c += first * exp(-sunAway * 2.2) * 0.32;
    c = mix(c, vec3(1.0, 0.98, 0.93), exp(-sunAway * 14.0) * 0.65);
    if (uv.y > horizon) {
        float up = uv.y - horizon + 0.012;
        float dist = 0.16 / up;
        vec2 p = vec2((at.x - aspect * 0.5) * dist, dist) * 2.6 + vec2(time * 0.02, time * 0.03);
        vec2 warp = vec2(noise(p * 0.45 + 3.0), noise(p * 0.45 + 9.0)) * 0.8;
        float body = fbm(p + warp);
        float lit = fbm(p + warp + vec2(0.09, -0.07));
        float shape = smoothstep(0.47, 0.6, body);
        float shade = clamp((body - lit) * 6.0 + 0.35, 0.0, 1.0);
        vec3 cloud = mix(vec3(1.0, 0.995, 0.98), mix(second, back, 0.25) * 0.74, shade * 0.8);
        cloud += first * (1.0 - shade) * 0.14 * exp(-sunAway * 1.0);
        float far = smoothstep(1.0, 4.5, dist);
        c = mix(c, mix(cloud, haze, far * 0.85), shape * (1.0 - far * 0.55));
    }
    vec3 green = vec3(0.56, 0.68, 0.5);
    vec3 lands[3] = vec3[3](mix(haze, second, 0.35), mix(mix(back, green, 0.4), haze, 0.45), mix(back, green, 0.55));
    for (int i = 0; i < 3; i++) {
        float n = float(i);
        float drift = time * (0.0015 + 0.004 * n * n);
        float x = at.x * (1.8 - 0.4 * n) + drift * 3.0 + n * 11.0;
        float top = horizon + 0.012 - 0.09 * n + (0.04 + 0.05 * n) * ridge(x, n);
        float edge = smoothstep(top + 0.002, top - 0.002, uv.y);
        float below = clamp((top - uv.y) / (0.12 + 0.05 * n), 0.0, 1.0);
        float slope = ridge(x + 0.05, n) - ridge(x - 0.05, n);
        vec3 land = lands[i] * (1.0 + 0.1 * n * clamp(slope * 6.0, -1.0, 1.0)) * (1.0 - 0.1 * n * below);
        land = mix(land, vec3(1.0, 0.97, 0.9), 0.12 * (1.0 - below) * n);
        c = mix(c, land, edge);
    }
    for (int i = 0; i < 6; i++) {
        float n = float(i);
        float near = hash(vec2(n, 12.0));
        float trip = time * (0.012 + 0.03 * near) + hash(vec2(n, 9.0)) * 3.0;
        vec2 bird = vec2((fract(trip / 3.0) * 1.3 - 0.15) * aspect, 0.5 + 0.35 * hash(vec2(n, 13.0)) + 0.015 * sin(time * 0.5 + n));
        float beat = sin(time * (9.0 - 3.0 * near) + n * 1.3);
        float effort = 0.3 + 0.7 * smoothstep(-0.3, 0.5, sin(time * 0.6 + n * 2.1));
        float size = 0.004 + 0.012 * near;
        float flap = (beat * effort + 0.35 * (1.0 - effort)) * size * 0.55;
        vec2 p = at - bird - vec2(0.0, size * 0.2 * sin(time * 7.0 + n * 1.3 + 1.2) * effort);
        float wing = min(segment(p, vec2(-size, flap), vec2(0.0, 0.0)), segment(p, vec2(size, flap), vec2(0.0, 0.0)));
        float thick = 0.0006 + 0.0012 * near;
        c = mix(c, mix(haze * 0.75, back * 0.3, near), smoothstep(thick, thick * 0.4, wing) * 0.85);
    }
    return c;
}
