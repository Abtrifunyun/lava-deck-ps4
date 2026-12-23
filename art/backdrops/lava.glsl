const float EDGE = 0.42;

void ball(inout float f, inout vec2 g, vec2 at, vec2 middle, float r, vec2 squeeze, float weight) {
    vec2 d = (at - middle) * squeeze;
    float reach = 4.0 * r * r;
    float q = dot(d, d) / reach;
    if (q < 1.0) {
        float k = 1.0 - q;
        f += k * k * k * weight;
        g -= 6.0 * k * k * d * squeeze / reach * weight;
    }
}

vec3 wax(vec3 c, float f, vec2 g, float far) {
    vec3 hot = mix(second, first, smoothstep(0.02, 0.9, uv.y));
    float halo = smoothstep(0.1, EDGE, f) * (1.0 - smoothstep(EDGE, EDGE + 0.04, f));
    c += hot * halo * (0.24 - 0.12 * far) * mix(1.2, 0.65, uv.y);
    float slope = length(g);
    float away = (f - EDGE) / max(slope, 0.001);
    float soft = 0.0016 + 0.006 * far;
    float bridge = smoothstep(EDGE - 0.09, EDGE + 0.01, f) * (1.0 - smoothstep(1.0, 4.0, slope));
    float inside = max(smoothstep(-soft, soft, away), bridge);
    if (inside <= 0.0) {
        return c;
    }
    float h = max(f - EDGE, 0.0004);
    vec3 n = normalize(vec3(-g * 0.028 / sqrt(h * (1.0 - EDGE)) * (1.0 - 0.85 * smoothstep(0.05, 0.4, h)), 1.0));
    float heat = mix(1.32, 0.8, uv.y);
    float under = clamp(dot(n, normalize(vec3(0.0, -0.8, 0.6))) * 0.65 + 0.35, 0.0, 1.0);
    float thin = 1.0 - n.z;
    vec3 col = hot * (0.5 + 0.72 * under) * heat;
    col += mix(hot, vec3(1.0, 0.92, 0.82), 0.3) * thin * thin * (0.3 + 0.5 * under) * heat;
    col *= 1.0 - 0.16 * smoothstep(0.0, 0.45, h);
    col = mix(col, c, far * 0.4);
    return mix(c, col, inside);
}

vec3 drawn(vec2 at) {
    float mid = aspect * 0.5;
    float u = (at.x - mid) / mid;
    vec2 p = vec2(mid + (at.x - mid) * (1.0 + 0.14 * u * u), at.y);
    vec3 c = mix(back * 1.4 + second * 0.12, back * 0.8, smoothstep(0.0, 1.0, uv.y));
    c += second * exp(-length((at - vec2(mid, -0.3)) * vec2(0.55, 1.0)) * 2.0) * 0.5;
    c += second * exp(-length((at - vec2(mid, -0.3)) * vec2(0.55, 1.0)) * 2.0) * 0.12 * (0.5 * music.x + music.y);
    c += first * exp(-(1.0 - uv.y) * 6.0) * 0.05;
    float backF = 0.0, frontF = 0.0;
    vec2 backG = vec2(0.0), frontG = vec2(0.0);
    for (int i = 0; i < 8; i++) {
        vec3 b = blobs[i];
        if (length(p - b.xy) > b.z * 3.6) {
            continue;
        }
        float n = float(i);
        float s = stretch[i];
        float rise = max(s, 0.0), sink = max(-s, 0.0);
        float f = 0.0;
        vec2 g = vec2(0.0);
        vec2 squeeze = vec2(1.0 + 0.1 * rise - 0.12 * sink, 1.0 / (1.0 + 0.22 * rise) + 0.16 * sink);
        ball(f, g, p, b.xy, b.z * 0.8, squeeze, 1.0);
        for (int j = 0; j < 2; j++) {
            float m = float(j);
            float turn = time * (0.1 + 0.05 * m) * (mod(n, 2.0) * 2.0 - 1.0) + n * 1.7 + m * 3.1;
            vec2 side = vec2(cos(turn), sin(turn) * 0.8) * b.z * 0.32 / squeeze;
            ball(f, g, p, b.xy + side, b.z * (0.6 + 0.06 * sin(time * 0.23 + n + m * 2.0)), squeeze, 1.0);
        }
        float pull = smoothstep(0.0, 0.7, rise);
        ball(f, g, p, b.xy - vec2(0.0, b.z * (0.72 + 0.42 * rise) * pull), b.z * 0.42, vec2(1.15, 0.85), 1.0);
        ball(f, g, p, b.xy - vec2(0.0, b.z * (1.0 + 0.8 * rise) * pull), b.z * 0.28, vec2(1.2, 0.8), 1.0);
        if (i < 3) {
            backF += f;
            backG += g;
        } else {
            frontF += f;
            frontG += g;
        }
    }
    for (int i = 8; i < 11; i++) {
        ball(frontF, frontG, p, blobs[i].xy, blobs[i].z, vec2(0.62, 1.2), 1.0);
    }
    float wobble = noise(p * 7.0 + vec2(time * 0.05, -time * 0.11)) - 0.5;
    frontF += wobble * 0.06 * smoothstep(0.2, EDGE, frontF);
    backF += wobble * 0.045 * smoothstep(0.2, EDGE, backF);
    c = wax(c, backF, backG, 1.0);
    c = wax(c, frontF, frontG, 0.0);
    c *= 1.0 - 0.42 * pow(abs(u), 5.0);
    float g1 = (u + 0.74) * 8.0, g2 = (u - 0.83) * 30.0;
    float glint = exp(-g1 * g1) * 0.05 + exp(-g2 * g2) * 0.075;
    c += vec3(1.0, 0.97, 0.95) * glint * (0.55 + 0.45 * uv.y);
    return c;
}

vec4 smoothWax(vec2 st) {
    vec2 size = vec2(textureSize(fieldTex, 0));
    vec2 p = st * size - 0.5;
    vec2 f = fract(p);
    vec2 i = floor(p);
    vec2 w0 = (1.0 - f) * (1.0 - f) * (1.0 - f) / 6.0;
    vec2 w1 = (3.0 * f * f * f - 6.0 * f * f + 4.0) / 6.0;
    vec2 w2 = (-3.0 * f * f * f + 3.0 * f * f + 3.0 * f + 1.0) / 6.0;
    vec2 w3 = f * f * f / 6.0;
    vec2 g0 = w0 + w1, g1 = w2 + w3;
    vec2 h0 = (i - 0.5 + w1 / g0) / size, h1 = (i + 1.5 + w3 / g1) / size;
    return g0.y * (g0.x * textureLod(fieldTex, h0, 0.0) + g1.x * textureLod(fieldTex, vec2(h1.x, h0.y), 0.0)) +
           g1.y * (g0.x * textureLod(fieldTex, vec2(h0.x, h1.y), 0.0) + g1.x * textureLod(fieldTex, h1, 0.0));
}

vec3 fluid(vec2 at) {
    float mid = aspect * 0.5;
    float u = (at.x - mid) / mid;
    vec2 st = vec2(0.5 + 0.5 * u * (1.0 + 0.14 * u * u) / 1.14, uv.y);
    vec3 c = mix(back * 1.4 + second * 0.12, back * 0.8, smoothstep(0.0, 1.0, uv.y));
    c += second * exp(-length((at - vec2(mid, -0.3)) * vec2(0.55, 1.0)) * 2.0) * 0.5;
    c += first * exp(-(1.0 - uv.y) * 6.0) * 0.05;
    vec4 s = smoothWax(st);
    vec2 texel = 1.0 / vec2(textureSize(fieldTex, 0));
    float dx = textureLod(fieldTex, st + vec2(texel.x, 0.0), 0.0).z - textureLod(fieldTex, st - vec2(texel.x, 0.0), 0.0).z;
    float dy = textureLod(fieldTex, st + vec2(0.0, texel.y), 0.0).z - textureLod(fieldTex, st - vec2(0.0, texel.y), 0.0).z;
    vec2 g = vec2(dx / (2.0 * texel.x * aspect), dy / (2.0 * texel.y));
    float wax = s.z;
    float heat = clamp(s.w, 0.0, 1.0);
    vec3 hot = mix(first, second, clamp(0.55 * smoothstep(0.38, 0.72, heat) + 0.6 * (1.0 - smoothstep(0.0, 0.85, uv.y)) - 0.1, 0.0, 1.0));
    float beat = music.y;
    c += second * exp(-length((at - vec2(mid, -0.3)) * vec2(0.55, 1.0)) * 2.0) * 0.12 * (0.5 * music.x + beat);
    float halo = smoothstep(0.08, 0.5, wax) * (1.0 - smoothstep(0.5, 0.56, wax));
    c += hot * halo * 0.22 * mix(1.2, 0.65, uv.y) * (1.0 + beat);
    float slope = length(g);
    float inside = smoothstep(-0.0016, 0.0016, (wax - 0.5) / max(slope, 0.001));
    if (inside > 0.0) {
        float depth = clamp((wax - 0.5) * 2.0, 0.0, 1.0);
        vec3 n = normalize(vec3(-g * 0.012 * (1.0 - 0.85 * smoothstep(0.1, 0.7, depth)), 1.0));
        float lift = mix(1.32, 0.8, uv.y);
        float under = clamp(dot(n, normalize(vec3(0.0, -0.8, 0.6))) * 0.65 + 0.35, 0.0, 1.0);
        float thin = 1.0 - n.z;
        vec3 col = hot * (0.5 + 0.72 * under) * lift;
        col += mix(hot, vec3(1.0, 0.92, 0.82), 0.3) * thin * thin * (0.3 + 0.5 * under) * lift;
        col *= 1.0 - 0.16 * smoothstep(0.2, 0.9, depth);
        col *= 1.0 + 0.15 * beat + 0.06 * music.x;
        c = mix(c, col, inside);
    }
    c *= 1.0 - 0.42 * pow(abs(u), 5.0);
    float g1 = (u + 0.74) * 8.0, g2 = (u - 0.83) * 30.0;
    float glint = exp(-g1 * g1) * 0.05 + exp(-g2 * g2) * 0.075;
    c += vec3(1.0, 0.97, 0.95) * glint * (0.55 + 0.45 * uv.y);
    return c;
}

vec3 scene(vec2 at) {
    return simReady > 0.5 ? fluid(at) : drawn(at);
}
