float ridge(float x, float seed, float tall) {
    float m = fbm(vec2(x, seed));
    return tall * pow(m, 2.0) * 1.8;
}

vec3 scene(vec2 at) {
    float horizon = 0.40;
    vec2 sun = vec2(aspect * 0.5, horizon + 0.14);
    float sunSize = 0.21;
    vec3 sunColor = mix(second, first, smoothstep(sun.y - sunSize, sun.y + sunSize, uv.y));
    vec3 c;
    if (uv.y >= horizon) {
        c = mix(mix(back, second, 0.45), back, smoothstep(horizon, 0.95, uv.y));
        c += vec3(stars(at, 70.0, 0.012)) * smoothstep(horizon + 0.15, 0.85, uv.y) * 0.9;
        float d = length(at - sun);
        float low = clamp((sun.y - uv.y) / sunSize, 0.0, 1.0);
        float gap = step(fract(uv.y * 26.0 + time * 0.3), low * 0.8);
        float disc = smoothstep(sunSize, sunSize - 0.003, d) * (1.0 - gap);
        c += sunColor * exp(-max(d - sunSize, 0.0) * 7.0) * 0.4;
        c = mix(c, sunColor * (1.0 + 0.25 * smoothstep(sun.y - 0.05, sun.y + sunSize, uv.y)), disc);
        float open = 0.3 + 0.7 * smoothstep(0.08, 0.55, abs(at.x - sun.x));
        float farX = at.x * 1.1 + time * 0.012;
        float far = horizon + 0.012 + ridge(farX, 1.0, 0.2) * open;
        float near = horizon + 0.004 + ridge(at.x * 2.0 - time * 0.03, 7.0, 0.11) * (0.5 + 0.5 * open);
        if (uv.y < far) {
            float below = far - uv.y;
            vec2 wire = vec2(farX * 22.0, below * 55.0);
            vec2 off = abs(fract(wire) - 0.5);
            vec2 width = fwidth(wire);
            float mesh = max(1.0 - smoothstep(0.0, width.x * 1.5, 0.5 - off.x), 1.0 - smoothstep(0.0, width.y * 1.5, 0.5 - off.y));
            c = mix(back * 0.7 + second * 0.1, back * 0.95 + second * 0.22, smoothstep(0.0, 0.15, uv.y - horizon));
            c += second * mesh * 0.28 * smoothstep(0.0, 0.05, uv.y - horizon);
            c += mix(second, first, 0.35) * exp(-below * 140.0) * 0.8;
        }
        if (uv.y < near) {
            c = mix(back * 0.45, back * 0.7 + second * 0.15, smoothstep(near - 0.03, near, uv.y));
            c += second * exp(-(near - uv.y) * 160.0) * 0.6;
        }
    } else {
        float depth = horizon - uv.y;
        float z = 0.075 / depth;
        vec2 lines = vec2((uv.x - 0.5) * aspect * z * 3.6, z * 1.1 + fract(time * 0.75));
        vec2 off = abs(fract(lines) - 0.5);
        vec2 width = fwidth(lines);
        float line = max(1.0 - smoothstep(0.0, width.x * 2.2, 0.5 - off.x), 1.0 - smoothstep(0.0, width.y * 2.2, 0.5 - off.y));
        float halo = max(exp(-(0.5 - off.x) / max(width.x, 0.0001) * 0.35), exp(-(0.5 - off.y) / max(width.y, 0.0001) * 0.35));
        float fade = smoothstep(0.0, 0.09, depth);
        c = mix(back * 0.6, back * 1.1 + second * 0.06, smoothstep(0.0, 0.4, depth));
        c += second * (line * 1.4 + halo * 0.35) * fade;
        c += second * exp(-depth * 22.0) * 0.7;
        c += sunColor * exp(-abs(at.x - sun.x) * 5.0) * exp(-depth * 7.0) * 0.35 * (0.8 + 0.2 * sin(z * 6.0 - time * 3.0));
    }
    return c;
}
