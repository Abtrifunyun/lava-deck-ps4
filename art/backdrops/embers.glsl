vec3 scene(vec2 at) {
    vec3 c = back;
    float horizon = 0.36;
    c = mix(back * 1.35 + first * 0.05, back * 0.6, smoothstep(horizon, 1.0, uv.y));
    float smoke = fbm(vec2(at.x * 1.4 + time * 0.03, at.y * 1.1 - time * 0.09));
    c += mix(first, second, 0.25) * 0.07 * smoke * smoothstep(1.1, horizon, uv.y);
    if (uv.y < horizon) {
        float depth = horizon - uv.y;
        float z = 0.07 / depth;
        vec2 ground = vec2((uv.x - 0.5) * aspect * z * 1.6, z + time * 0.08);
        vec3 crack = cells(ground * 2.2, time * 0.15);
        float seam = exp(-crack.y * 18.0 / (0.6 + z * 0.15));
        float pulse = 0.55 + 0.45 * sin(time * 1.4 + crack.z * 6.2831) * (0.6 + 0.4 * noise(ground * 3.0 + time * 0.4));
        vec3 rock = back * (0.5 + 0.9 * noise(ground * 9.0)) + first * 0.03;
        vec3 hot = mix(first, second, seam * pulse);
        c = rock * (1.0 - seam * 0.6) + hot * seam * pulse * 1.7;
        c += first * (1.0 - crack.x) * 0.05 * pulse;
        c = mix(c, mix(first, back, 0.45), smoothstep(0.05, 0.0, depth));
    }
    c += first * exp(-abs(uv.y - horizon) * 11.0) * 0.32;
    for (int i = 0; i < 3; i++) {
        float n = float(i);
        vec2 orb = vec2(fract(hash(vec2(n, 50.0)) + time * 0.008 * (n + 1.0)) * aspect * 1.2 - 0.1,
                        0.15 + 0.7 * fract(hash(vec2(n, 51.0)) + time * 0.02));
        float size = 0.05 + 0.03 * n;
        c += first * smoothstep(size, size * 0.3, length(at - orb)) * 0.09 * (0.7 + 0.3 * sin(time * 1.3 + n * 2.0));
    }
    float lanes = 26.0;
    float lane = floor(at.x / aspect * lanes);
    for (int k = -2; k <= 2; k++) {
        for (int j = 0; j < 2; j++) {
            float n = lane + float(k);
            vec2 id = vec2(n, float(j) * 7.0);
            float speed = 0.04 + 0.07 * hash(id + vec2(0.0, 1.0));
            float rise = fract(time * speed + hash(id + vec2(0.0, 2.0)));
            vec2 spark = vec2((n + 0.1 + 0.8 * hash(id + vec2(0.0, 3.0))) / lanes * aspect + 0.06 * sin(time * 0.9 + n) * rise
                              + 0.03 * sin(time * 2.3 + n * 4.0) * rise, horizon - 0.1 + rise * 0.95);
            float size = 0.0018 + 0.0035 * hash(id + vec2(0.0, 4.0));
            vec2 away = (at - spark) * vec2(1.0, 1.0 / (1.0 + speed * 30.0));
            float glow = size * size / (dot(away, away) + size * size * 0.2);
            c += mix(second, first, rise) * min(glow, 2.0) * (1.0 - rise) * (0.65 + 0.35 * sin(time * 9.0 + n * 7.0 + float(j))) * 0.9;
        }
    }
    return c;
}
