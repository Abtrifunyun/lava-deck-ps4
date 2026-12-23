vec3 bokeh(vec2 at) {
    vec3 c = mix(back * 1.25, back * 0.75, uv.y);
    c += second * exp(-abs(uv.y - 0.3) * 6.0) * 0.1;
    vec2 band = vec2(at.x / aspect * 10.0, (uv.y - 0.12) / 0.62 * 5.0);
    vec2 home = floor(band);
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 cell = home + vec2(float(x), float(y));
            if (cell.y < 0.0 || cell.y > 4.0 || hash(cell + vec2(40.0, 0.0)) < 0.3) {
                continue;
            }
            vec2 spot = vec2((cell.x + hash(cell + vec2(1.0, 7.0))) / 10.0 * aspect + 0.015 * sin(time * 0.15 + cell.x),
                             0.12 + (cell.y + hash(cell + vec2(2.0, 3.0))) / 5.0 * 0.62);
            float r = 0.03 + 0.065 * hash(cell + vec2(3.0, 5.0));
            float d = length(at - spot);
            float disc = smoothstep(r, r * 0.88, d);
            float edge = disc - smoothstep(r * 0.94, r * 0.78, d);
            float pick = hash(cell + vec2(4.0, 9.0));
            vec3 tint = pick < 0.55 ? first : pick < 0.85 ? second : vec3(1.0, 0.36, 0.3);
            float flicker = 0.75 + 0.25 * sin(time * (0.4 + hash(cell + vec2(6.0, 1.0))) + cell.x * 2.0);
            c += tint * (disc * 0.2 + edge * 0.12) * flicker;
        }
    }
    return c;
}

vec3 scene(vec2 at) {
    vec2 grid = at * vec2(15.0, 9.0);
    vec2 cell = floor(grid);
    vec2 inCell = fract(grid) - 0.5;
    vec2 jitter = (hash2(cell) - 0.5) * 0.5;
    float size = 0.14 + 0.2 * hash(cell + 3.0);
    float there = step(0.5, hash(cell + 9.0));
    vec2 rel = (inCell - jitter) * vec2(1.0, 0.62);
    float d = length(rel);
    float bead = smoothstep(size, size * 0.85, d) * there;
    float rim = (smoothstep(size, size * 0.9, d) - smoothstep(size * 0.9, size * 0.55, d)) * there;
    float column = floor(at.x * 12.0);
    float live = step(0.35, hash(vec2(column, 13.0)));
    float speed = 0.05 + 0.09 * hash(vec2(column, 11.0));
    float steps = time * speed * 12.0 + hash(vec2(column, 12.0)) * 12.0;
    float eased = floor(steps) + smoothstep(0.15, 0.75, fract(steps));
    float fall = 1.2 - fract(eased / 12.0) * 1.4;
    float lane = fract(at.x * 12.0) - 0.5 + 0.08 * sin(at.y * 24.0 + column * 3.0);
    vec2 slide = vec2(lane * 1.1, (at.y - fall) * 11.0);
    float runner = smoothstep(0.3, 0.24, length(slide)) * live;
    float runnerRim = (smoothstep(0.3, 0.27, length(slide)) - smoothstep(0.27, 0.16, length(slide))) * live;
    float trail = smoothstep(0.05, 0.0, abs(lane)) * smoothstep(0.0, 0.02, at.y - fall) * smoothstep(0.3, 0.0, at.y - fall) * live;
    vec2 bend = -rel * bead * 0.9 / 15.0 - vec2(lane, at.y - fall) * runner * 0.12;
    vec3 c = bokeh(at + bend * 2.5);
    float wet = clamp(bead + runner + trail * 0.4, 0.0, 1.0);
    c = mix(c, c * 1.3 + 0.025, wet * 0.55);
    c = mix(c, c * 0.45, clamp(rim + runnerRim, 0.0, 1.0) * 0.6);
    c += vec3(0.9, 0.94, 1.0) * smoothstep(0.07, 0.0, length(rel + vec2(size * 0.3, -size * 0.35))) * there * 0.3;
    c = mix(c, back * 1.1, 0.16 * smoothstep(0.3, 1.0, uv.y));
    return c;
}
