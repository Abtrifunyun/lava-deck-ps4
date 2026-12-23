vec3 scene(vec2 at) {
    float grain = 0.5 + 0.5 * sin(at.y * 150.0 + 8.0 * noise(vec2(at.x * 2.5, at.y * 16.0)) + 3.0 * noise(at * 5.0));
    vec3 c = back * (0.78 + 0.32 * grain + 0.2 * noise(at * vec2(1.5, 9.0)));
    vec2 lamp = vec2(aspect * 0.18, 1.0);
    float pool = exp(-length(at - lamp) * 1.4);
    c += first * pool * 0.2;
    for (int i = 0; i < 18; i++) {
        if (pool < 0.08) {
            break;
        }
        float n = float(i);
        vec2 mote = vec2(fract(hash(vec2(n, 1.0)) + time * 0.006 * (hash(vec2(n, 2.0)) - 0.4)) * aspect * 0.7,
                         fract(hash(vec2(n, 3.0)) - time * 0.01 * hash(vec2(n, 4.0))));
        mote += 0.02 * vec2(sin(time * 0.4 + n), cos(time * 0.33 + n * 1.7));
        float glint = smoothstep(0.0045, 0.0, length(at - mote)) * (0.5 + 0.5 * sin(time * 2.0 + n * 3.0));
        c += first * glint * exp(-length(mote - lamp) * 1.1) * 1.1;
    }
    vec2 middle = vec2(aspect * 0.66, 0.34);
    float size = 0.48;
    vec2 away = at - middle;
    float d = length(away);
    float a = atan(away.y, away.x);
    c *= 1.0 - 0.6 * smoothstep(size + 0.12, size + 0.03, length(away + vec2(-0.02, 0.025)));
    if (d < size + 0.065) {
    float platter = smoothstep(size + 0.06, size + 0.057, d) * smoothstep(size + 0.003, size + 0.006, d);
    float dots = smoothstep(0.32, 0.18, abs(fract(a / 6.2831 * 90.0 - time * 0.12) - 0.5)) * smoothstep(0.009, 0.004, abs(d - size - 0.032));
    vec3 metal = vec3(0.42, 0.41, 0.4) * (0.8 + 0.3 * sin(a * 2.0 + 1.0)) + first * 0.08;
    c = mix(c, metal * (0.6 + 0.4 * pow(max(0.0, cos(a - 2.25)), 8.0)) + first * dots * 0.9, platter);
    float grooves = 0.5 + 0.5 * sin(d * 950.0);
    float tracks = smoothstep(0.003, 0.0, abs(fract((d - 0.2) * 8.0) - 0.5) - 0.47) * step(0.2, d);
    vec3 disc = vec3(0.028) + vec3(0.018) * grooves - vec3(0.012) * tracks;
    float sheen = pow(max(0.0, cos(a - 2.25)), 22.0) + pow(max(0.0, cos(a + 0.89)), 22.0);
    disc += (first * 0.5 + 0.08) * sheen * (0.45 + 0.55 * grooves) * smoothstep(0.19, 0.26, d);
    disc += vec3(0.07) * smoothstep(size - 0.012, size, d);
    float spin = a - time * 3.49;
    float wedge = smoothstep(-0.02, 0.02, sin(spin));
    vec3 paper = mix(second, second * 0.7 + first * 0.3, wedge * 0.6);
    paper = mix(paper, first, smoothstep(0.004, 0.0, abs(d - 0.155)));
    float print = step(0.55, fract(spin / 6.2831 * 14.0)) * smoothstep(0.006, 0.0, abs(d - 0.118) - 0.007) * step(0.0, sin(spin * 0.5));
    paper = mix(paper, vec3(0.96, 0.92, 0.86), print * 0.8);
    paper *= 0.9 + 0.1 * sheen;
    disc = mix(disc, paper, smoothstep(0.188, 0.185, d));
    disc = mix(disc, vec3(0.7), smoothstep(0.011, 0.008, d));
    c = mix(c, disc, smoothstep(size, size - 0.003, d));
    }
    vec2 pivot = middle + vec2(0.5, 0.33);
    if (at.y < middle.y + 0.25 || at.x < middle.x + 0.12) {
        return c;
    }
    vec2 tip = middle + 0.4 * vec2(cos(0.95), sin(0.95)) + 0.004 * vec2(sin(time * 0.7), 0.0);
    vec2 along = normalize(tip - pivot);
    float shade = segment(at + vec2(-0.014, 0.018), pivot, tip + along * 0.05);
    c *= 1.0 - 0.45 * smoothstep(0.022, 0.0, shade);
    float arm = segment(at, pivot, tip);
    float head = segment(at, tip, tip + along * 0.055);
    vec3 steel = vec3(0.66, 0.64, 0.62) + first * 0.12;
    c = mix(c, steel * (0.75 + 0.35 * dot(normalize(at - pivot + 0.0001), vec2(-0.7, 0.7))), smoothstep(0.0065, 0.0045, arm));
    c = mix(c, vec3(0.12), smoothstep(0.016, 0.013, head));
    float base = length(at - pivot);
    c = mix(c, steel * 0.5, smoothstep(0.066, 0.062, base));
    c = mix(c, steel * (0.9 + 0.2 * sin(atan(at.y - pivot.y, at.x - pivot.x) * 12.0)), smoothstep(0.036, 0.032, base));
    return c;
}
