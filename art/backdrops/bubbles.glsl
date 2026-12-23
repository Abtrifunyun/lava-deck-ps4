vec3 bubble(vec3 c, vec2 at, vec2 middle, float r, float n, float soft, float amount) {
    float jiggle = 0.05 * sin(time * 3.1 + n * 1.7);
    vec2 rel = (at - middle) / r * vec2(1.0 + jiggle, 1.0 - jiggle);
    float d2 = dot(rel, rel);
    if (d2 > (1.0 + soft) * (1.0 + soft)) {
        return c;
    }
    float angle = atan(rel.y, rel.x);
    float d = sqrt(d2) * (1.0 + 0.035 * sin(angle * 3.0 + time * 2.2 + n));
    float rim = smoothstep(0.72 - soft, 0.98, d) * smoothstep(1.0 + soft, 0.96 - soft * 0.5, d);
    float film = d * d * 2.2 + 0.12 * rel.y + 0.06 * rel.x + time * 0.25 + n * 0.37;
    vec3 rainbow = 0.5 + 0.5 * cos(6.2831 * (film + vec3(0.0, 0.33, 0.67)));
    vec3 tint = mix(rainbow, mix(first, second, hash(vec2(n, 11.0))), 0.4);
    float inside = smoothstep(1.0 + soft, 1.0 - soft, d);
    float sharp = 1.0 / (1.0 + soft * 3.0);
    c = mix(c, tint, (0.05 * inside + rim * 0.8 * sharp) * amount);
    c += vec3(1.0) * smoothstep(0.3 + soft, 0.0, length(rel - vec2(-0.38, 0.4))) * 0.75 * sharp * amount;
    c += vec3(1.0) * smoothstep(0.14 + soft, 0.0, length(rel - vec2(0.45, -0.42))) * 0.4 * sharp * amount;
    return c;
}

vec3 layer(vec3 c, vec2 at, float lanes, float seed, float small, float big, float speed, float soft, float amount, float chance) {
    float lane = floor(at.x / aspect * lanes);
    for (int k = -1; k <= 1; k++) {
        float n = lane + float(k) + seed;
        if (hash(vec2(n, 6.0)) > chance) {
            continue;
        }
        float r = small + big * hash(vec2(n, 7.0));
        float y = fract(time * speed * (0.6 + 0.8 * hash(vec2(n, 8.0))) + hash(vec2(n, 9.0))) * (1.0 + 4.0 * r) - 2.0 * r;
        vec2 middle = vec2((lane + float(k) + 0.3 + 0.4 * hash(vec2(n, 10.0))) / lanes * aspect + min(r * 0.6, 0.05) * sin(time * 0.7 + n * 3.0), y);
        c = bubble(c, at, middle, r, n, soft, amount * smoothstep(1.05, 0.85, y));
    }
    return c;
}

vec3 scene(vec2 at) {
    vec3 c = mix(mix(back, first, 0.14), mix(back, second, 0.2), clamp(uv.x + 0.25 * sin(time * 0.12 + uv.y * 2.5), 0.0, 1.0));
    c = mix(c, back * 0.7, 0.35 * (1.0 - uv.y));
    vec2 light = vec2(aspect * 0.78, 1.05);
    c += mix(first, vec3(1.0), 0.4) * exp(-length(at - light) * 2.2) * 0.18;
    for (int i = 0; i < 6; i++) {
        float n = float(i);
        float r = 0.07 + 0.08 * hash(vec2(n, 30.0));
        vec2 spot = vec2(hash(vec2(n, 31.0)) * aspect, fract(hash(vec2(n, 32.0)) + time * 0.004) * 1.3 - 0.15);
        c += mix(first, second, hash(vec2(n, 33.0))) * smoothstep(r, r * 0.1, length(at - spot)) * 0.06;
    }
    vec3 far = layer(c, at, 30.0, 0.0, 0.006, 0.012, 0.012, 0.12, 1.0, 0.8);
    c = mix(c, far, 0.5);
    c = layer(c, at, 17.0, 100.0, 0.025, 0.055, 0.03, 0.0, 1.0, 0.75);
    c = layer(c, at, 5.0, 200.0, 0.13, 0.11, 0.07, 0.45, 0.42, 0.45);
    return c;
}
