vec3 sky(vec2 at) {
    float y = at.y;
    vec3 c = mix(back * 1.7 + second * 0.05, back * 0.7, y);
    c += vec3(stars(at, 90.0, 0.014)) * 0.9;
    float shot = floor(time / 7.0);
    float flight = fract(time / 7.0) * 7.0;
    if (flight < 0.9) {
        vec2 start = vec2((0.3 + 0.6 * hash(vec2(shot, 1.0))) * aspect, 0.72 + 0.22 * hash(vec2(shot, 2.0)));
        vec2 way = normalize(vec2(-1.0, -0.38));
        float glide = 1.0 - (1.0 - flight / 0.9) * (1.0 - flight / 0.9);
        vec2 rel = at - start - way * glide * 0.72;
        float along = dot(rel, -way);
        float side = abs(rel.x * way.y - rel.y * way.x);
        c += vec3(0.9, 0.95, 1.0) * smoothstep(0.0025, 0.0, side) * smoothstep(0.3, 0.0, along) * step(0.0, along) * (1.0 - flight / 0.9);
    }
    for (int i = 0; i < 4; i++) {
        float n = float(i);
        float x = at.x * (0.75 + n * 0.18) + time * (0.04 + 0.015 * n);
        float edge = 0.32 + 0.085 * n + 0.14 * fbm(vec2(x * 0.7, n * 4.0 + time * 0.07)) + 0.05 * sin(x * 1.9 + time * 0.3);
        float above = y - edge;
        float curtain = smoothstep(-0.012, 0.012, above) * exp(-max(above, 0.0) * (2.8 + n * 0.8));
        float folds = 0.5 + 0.5 * sin(x * 16.0 + 6.0 * noise(vec2(x * 1.4, time * 0.2 + n)) + 3.0 * noise(vec2(x * 3.1, time * 0.3 - n)));
        float flicker = 0.75 + 0.25 * sin(time * 1.1 + x * 4.0 + n * 2.0);
        vec3 tint = mix(first, second, clamp(above * 3.0 + n * 0.1, 0.0, 1.0));
        c += tint * curtain * (0.25 + 0.75 * folds * folds) * flicker * (0.95 - 0.17 * n);
        c += tint * exp(-abs(above) * 22.0) * 0.14 * flicker;
    }
    return c;
}

vec3 scene(vec2 at) {
    float lake = 0.16;
    float hill = lake + 0.03 + 0.07 * fbm(vec2(at.x * 1.1, 2.0));
    float peaks = 1.0 - 2.0 * abs(fract(at.x * 48.0 + hash(vec2(floor(at.x * 48.0), 4.0)) * 0.3) - 0.5);
    float trees = hill + 0.032 * peaks * (0.5 + 0.5 * noise(vec2(at.x * 12.0, 3.0)));
    float range = lake + 0.05 + 0.17 * pow(fbm(vec2(at.x * 0.8 + 3.0, 5.0)), 1.6);
    if (uv.y >= lake) {
        vec3 c = sky(at);
        if (uv.y < range) {
            float snow = smoothstep(range - 0.05, range - 0.005, uv.y) * smoothstep(0.35, 0.6, noise(vec2(at.x * 30.0, uv.y * 60.0)));
            c = mix(back * 0.55 + first * 0.025, back * 0.9 + mix(first, second, 0.3) * 0.18, snow * 0.8);
            c += first * exp(-(range - uv.y) * 90.0) * 0.12;
        }
        if (uv.y < trees) {
            c = mix(back * 0.2, back * 0.38 + first * 0.03, smoothstep(trees - 0.025, trees, uv.y));
        }
        return c;
    }
    float down = lake - uv.y;
    float wave = 0.005 * sin(at.x * 55.0 + time * 1.6 + down * 220.0) * (0.3 + down * 7.0);
    float mirror = lake + down * 1.5 + wave;
    vec3 c = mirror < trees ? back * 0.16 : mirror < range ? back * 0.45 : sky(vec2(at.x + wave, mirror)) * 0.8;
    c = mix(c, back * 0.3, smoothstep(0.0, lake, down) * 0.35);
    c += vec3(0.7, 0.9, 1.0) * smoothstep(0.002, 0.0, abs(down - 0.001)) * 0.08;
    return c;
}
