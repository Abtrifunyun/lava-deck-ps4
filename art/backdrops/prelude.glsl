#version 300 es
precision highp float;
precision highp int;
uniform float time, aspect, strength, calm;
uniform vec3 back, first, second;
uniform vec3 blobs[11];
uniform float stretch[11];
uniform sampler2D noiseTex;
uniform sampler2D fieldTex;
uniform float simReady;
uniform vec2 music;
in vec2 uv;
out vec4 color;

float hash(vec2 p) {
    return texelFetch(noiseTex, ivec2(floor(p + 0.5)) & 255, 0).r;
}

vec2 hash2(vec2 p) {
    return texelFetch(noiseTex, ivec2(floor(p + 0.5)) & 255, 0).gb;
}

float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    return textureLod(noiseTex, (i + f * f * (3.0 - 2.0 * f) + 0.5) / 256.0, 0.0).a;
}

float fbm(vec2 p) {
    float total = 0.0, part = 0.5;
    for (int i = 0; i < 4; i++) {
        total += part * noise(p);
        p = mat2(1.6, 1.2, -1.2, 1.6) * p + 17.1;
        part *= 0.5;
    }
    return total;
}

vec3 cells(vec2 p, float t) {
    vec2 i = floor(p), f = fract(p);
    float near = 8.0, next = 8.0, id = 0.0;
    for (int y = -1; y <= 1; y++) {
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(float(x), float(y));
            vec2 o = 0.5 + 0.42 * sin(t + 6.2831 * hash2(i + g));
            float d = length(g + o - f);
            if (d < near) {
                next = near;
                near = d;
                id = hash(i + g);
            } else if (d < next) {
                next = d;
            }
        }
    }
    return vec3(near, next - near, id);
}

float segment(vec2 p, vec2 a, vec2 b) {
    vec2 pa = p - a, ba = b - a;
    return length(pa - ba * clamp(dot(pa, ba) / dot(ba, ba), 0.0, 1.0));
}

float stars(vec2 at, float density, float amount) {
    vec2 cell = floor(at * density);
    float h = hash(cell);
    float twinkle = 0.55 + 0.45 * sin(time * (1.0 + 2.0 * hash(cell + 7.0)) + h * 40.0);
    vec2 spot = fract(at * density) - 0.5 - (hash2(cell + 3.0) - 0.5) * 0.6;
    return step(1.0 - amount, h) * smoothstep(0.12, 0.0, length(spot)) * twinkle;
}

vec3 finish(vec3 c) {
    vec2 q = uv - 0.5;
    float list = smoothstep(0.66, 0.5, uv.x) * smoothstep(0.03, 0.1, uv.x);
    c = mix(c, back, calm * 0.22 * list);
    c = mix(back, c, strength);
    c *= 1.0 - 0.35 * dot(q, q);
    c += (hash(gl_FragCoord.xy + floor(fract(time * 7.0) * 91.0)) - 0.5) / 128.0;
    return c;
}
