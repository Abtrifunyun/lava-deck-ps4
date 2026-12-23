vec2 dropAt(float n, float drop) {
    return vec2(hash(vec2(n, drop)) * aspect, 0.45 + 1.1 * hash(vec2(drop, n + 5.0)));
}

vec4 surface(vec2 p, float clear) {
    float sx = sin(p.x * 6.0 + time * 0.9), cx = cos(p.x * 6.0 + time * 0.9);
    float sy = sin(p.y * 5.0 - time * 0.7), cy = cos(p.y * 5.0 - time * 0.7);
    float w = p.x * 13.0 - p.y * 9.0 + time * 1.6;
    vec4 s = vec4(0.05 * sx * sy + 0.03 * sin(w), 0.3 * cx * sy + 0.39 * cos(w), 0.25 * sx * cy - 0.27 * cos(w), 0.0);
    if (clear <= 0.0) {
        return s;
    }
    for (int i = 0; i < 10; i++) {
        float n = float(i);
        float clock = time / (3.0 + 3.0 * hash(vec2(n, 21.0))) + hash(vec2(n, 22.0));
        float age = fract(clock);
        vec2 away = p - dropAt(n, floor(clock));
        float dist = length(away) + 0.0001;
        float ring = dist - age * 0.55;
        float fade = (1.0 - age) * (1.0 - age) * 0.09 * exp(-ring * ring * 2600.0) * clear;
        float wave = sin(ring * 110.0);
        s.x += fade * wave;
        s.yz += fade * (110.0 * cos(ring * 110.0) - 5200.0 * ring * wave) * away / dist;
        s.w += fade * wave;
    }
    return s;
}

vec3 scene(vec2 at) {
    float horizon = 1.2;
    float edge = 1.67;
    float depth = 0.5 / max(horizon - uv.y, 0.001);
    if (depth > edge) {
        float above = (uv.y - (horizon - 0.5 / edge)) / 0.1;
        vec3 wall = back * 0.5 + second * 0.05;
        float coping = smoothstep(0.0, 0.05, above) * smoothstep(0.32, 0.26, above);
        vec3 c = mix(wall, mix(vec3(0.82, 0.96, 0.78) * 0.5, second, 0.3), coping);
        c += first * 0.08 * smoothstep(0.3, 0.0, above);
        for (int i = 0; i < 5; i++) {
            float n = float(i);
            vec2 lamp = vec2(aspect * (0.1 + 0.2 * n + 0.05 * hash(vec2(n, 40.0))), horizon - 0.5 / edge + 0.06 + 0.04 * hash(vec2(n, 41.0)));
            c += mix(first, vec3(1.0), 0.4) * exp(-length(at - lamp) * 90.0) * 0.6 * step(0.32, above);
        }
        return c;
    }
    vec2 p = vec2((at.x - aspect * 0.5) * depth + aspect * 0.5, depth);
    float clear = smoothstep(1.6, 0.9, depth);
    vec4 s = surface(p, clear);
    vec3 normal = normalize(vec3(-s.yz * 0.02, 1.0));
    float focus = clamp(s.w * 32.0, -0.5, 0.9);
    vec2 bottom = p * 7.0 + normal.xy * 1.3;
    vec2 tile = abs(fract(bottom) - 0.5);
    float blur = fwidth(bottom.x) + fwidth(bottom.y);
    float grout = smoothstep(0.455 - blur, 0.475 + blur, max(tile.x, tile.y));
    grout = mix(grout, 0.12, smoothstep(0.05, 0.25, blur));
    float shade = noise(floor(bottom) * 3.7) * 0.18;
    vec3 floorColor = mix(mix(back, second, 0.75) * (0.85 + shade), mix(second, vec3(0.85, 1.0, 0.8), 0.55) * 0.62, grout * 0.8);
    vec2 w = p * 4.5 + normal.xy * 1.5;
    float web = exp(-cells(w + vec2(time * 0.06, 0.0), time * 0.9).y * 14.0) * clear;
    vec3 c = floorColor * (0.8 + 0.5 * max(focus, 0.0)) * (1.0 - 0.2 * max(-focus, 0.0));
    c += first * (web * 0.5 + max(focus, 0.0) * 0.25);
    c = mix(c, mix(back, second, 0.45) * 0.45, smoothstep(0.45, 1.65, depth) * 0.6);
    vec3 point = vec3(p, 0.0);
    vec3 view = normalize(vec3(aspect * 0.5, -0.1, 0.42) - point);
    float fresnel = 0.03 + 0.97 * pow(1.0 - max(dot(normal, view), 0.0), 5.0);
    vec3 sky = back * 0.5 + first * 0.06;
    c = mix(c, sky, fresnel * 0.85);
    vec3 rough = normalize(vec3(-s.yz * 0.1, 1.0));
    vec3 light = normalize(vec3(aspect * 0.64, 3.4, 1.0) - point);
    vec3 mirror = reflect(-light, rough);
    float spec = pow(max(dot(mirror, view), 0.0), 600.0);
    float sheen = pow(max(dot(reflect(-light, normal), view), 0.0), 40.0);
    c += vec3(0.92, 1.0, 0.88) * (spec * 1.2 + sheen * 0.12);
    for (int i = 0; i < 10; i++) {
        float n = float(i);
        float clock = time / (3.0 + 3.0 * hash(vec2(n, 21.0))) + hash(vec2(n, 22.0));
        float age = fract(clock);
        if (age > 0.06 && age < 0.9) {
            continue;
        }
        vec2 hit = dropAt(n, floor(clock) + step(0.9, age));
        vec2 onScreen = vec2((hit.x - aspect * 0.5) / hit.y + aspect * 0.5, horizon - 0.5 / hit.y);
        float near = 1.0 / hit.y;
        if (age >= 0.9) {
            float fall = (age - 0.9) / 0.1;
            fall *= fall;
            vec2 head = onScreen + vec2(0.0, (1.0 - fall) * 0.3 * near);
            float streak = smoothstep(0.0012 * near + 0.0008, 0.0, abs(at.x - head.x)) * step(head.y, at.y) * smoothstep(0.07 * near, 0.0, at.y - head.y);
            c += vec3(0.9, 1.0, 0.85) * streak * 0.5;
        } else {
            float flash = 1.0 - age / 0.06;
            vec2 squash = (at - onScreen) * vec2(1.0, hit.y * 1.6);
            c += vec3(0.95, 1.0, 0.9) * exp(-length(squash) * 120.0 / near) * flash * 0.9;
        }
    }
    return c;
}
