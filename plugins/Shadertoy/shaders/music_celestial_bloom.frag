/* led-matrix-shader
{
  "family": "celestial",
  "tags": ["music", "ambient", "scenic", "organic", "bloom", "flower", "lotus", "water", "night", "audio-reactive", "soft", "showcase", "style:chill", "style:acoustic"],
  "intensity": 0.66,
  "motion": 0.55,
  "music_affinity": 0.96,
  "performance_cost": 0.36,
  "automatic_eligible": true,
  "audio_reactive": true
}
*/

// A lotus glowing on a still pond at night. Three rows of petals open around a
// golden heart; the flower, the far bank and the moon mirror in the water.
// Bass opens the petals, each outer petal stretches with its own band, kicks
// send rings over the water and onsets light the fireflies.

#define TAU 6.28318530718
const float WATER = -0.13;   // where the flower meets the pond

float hash11(float p) { p = fract(p * 0.1031); p *= p + 33.33; p *= p + p; return fract(p); }
float hash21(vec2 p) { p = fract(p * vec2(127.1, 311.7)); p += dot(p, p + 31.23); return fract(p.x * p.y); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}

struct Music { float live, bass, onset, beat, kick, drop; };

// One pointed petal rooted at the origin, leaning by `angle` from upright.
void petal(inout vec4 acc, vec2 p, float angle, float len, float wide, vec3 base, vec3 tip, float shade, float heart) {
    float c = cos(angle), s = sin(angle);
    vec2 q = vec2(c * p.x - s * p.y, s * p.x + c * p.y);
    float t = q.y / len;
    if (t < -0.02 || t > 1.02) return;
    q.x -= sin(angle) * len * 0.16 * t * t;                       // tips curl up again
    float half_w = wide * pow(max(sin(3.14159 * pow(clamp(t, 0.0, 1.0), 0.78)), 0.0), 0.85) * (1.0 - 0.18 * t);
    float d = abs(q.x) - half_w, aa = 1.1 / iResolution.y;
    float cover = smoothstep(aa, -aa, d);
    if (cover <= 0.0) return;
    float u = clamp(q.x / max(half_w, 1e-4), -1.0, 1.0);
    vec3 col = mix(base, tip, smoothstep(0.15, 1.0, t));
    col *= shade * (0.70 + 0.30 * (1.0 - u * u)) * (0.94 + 0.06 * cos(u * 13.0));
    col += vec3(1.0, 0.86, 0.80) * 0.30 * smoothstep(0.62, 0.98, abs(u)) * smoothstep(0.1, 0.5, t);   // lit rim
    col *= mix(0.52, 1.0, smoothstep(0.0, 0.42, t));                                                  // folds into the heart
    col += vec3(1.0, 0.55, 0.22) * heart * exp(-t * 3.6);                                             // light through the petal
    acc = vec4(mix(acc.rgb, col, cover), max(acc.a, cover));
}

vec4 lotus(vec2 p, Music m) {
    vec4 acc = vec4(0.0);
    p.y -= WATER - 0.012;
    float open = 0.88 + 0.16 * m.bass + 0.08 * m.drop + 0.02 * sin(iTime * 0.6);
    float heart = 0.40 + 0.55 * m.beat + 0.5 * m.drop;
    const vec3 rose = vec3(0.80, 0.16, 0.42), pink = vec3(1.0, 0.50, 0.66), cream = vec3(1.0, 0.80, 0.80);
    for (int i = 0; i < 9; ++i) {          // back row, wide open
        int k = i < 5 ? i : 13 - i;        // from the sides towards the middle
        float a = (float(k) - 4.0) / 4.0;
        float band = m.live * sampleAudioSpectrum(iChannel0, 0.03 + 0.5 * abs(a));
        petal(acc, p, a * 1.28 * open, 0.335 + 0.075 * band - 0.035 * abs(a), 0.066, rose * 0.72, mix(rose, pink, 0.7), 0.72, heart * 0.6);
    }
    for (int i = 0; i < 6; ++i) {          // middle row
        int k = i < 3 ? i : 8 - i;
        float a = (float(k) - 2.5) / 2.5;
        petal(acc, p, a * 0.92 * open, 0.30 + 0.015 * m.beat, 0.070, rose * 0.95, pink, 0.90, heart * 0.9);
    }
    float glow = exp(-dot(p - vec2(0, 0.10), p - vec2(0, 0.10)) * 130.0);
    acc.rgb = mix(acc.rgb, vec3(1.0, 0.78, 0.32), glow * (0.55 + 0.45 * m.beat) * acc.a);
    for (int i = 0; i < 5; ++i) {          // inner cup
        int k = i < 2 ? i : 6 - i;
        float a = (float(k) - 2.0) / 2.0;
        petal(acc, p, a * 0.56 * open, 0.215, 0.060, pink, cream, 0.98, heart * 1.3);
    }
    for (int i = 0; i < 4; ++i) {          // front petals lying towards the water
        float a = i < 2 ? (i == 0 ? -1.0 : 1.0) : (i == 2 ? -0.36 : 0.36);
        petal(acc, p + vec2(0.0, 0.004), a * 1.22, i < 2 ? 0.235 : 0.135, i < 2 ? 0.050 : 0.062, pink * 0.92, cream, 1.0, heart * 0.7);
    }
    return acc;
}

// Everything above the water: sky, moon, far bank.
vec3 above(vec2 p) {
    vec3 col = mix(vec3(0.10, 0.09, 0.24), vec3(0.012, 0.020, 0.075), smoothstep(-0.10, 0.50, p.y));
    vec2 moon = p - vec2(0.27, 0.31);
    float d = length(moon);
    col += vec3(0.30, 0.34, 0.55) * exp(-d * 7.0) * 0.8;
    float disc = smoothstep(0.066, 0.056, d);
    col = mix(col, vec3(0.98, 0.95, 0.84) * (0.86 + 0.14 * smoothstep(0.35, 0.65, noise(moon * 38.0))), disc);
    vec2 g = p * 23.0, cell = floor(g);
    float seed = hash21(cell);
    col += vec3(0.75, 0.80, 1.0) * step(0.90, seed) * smoothstep(0.34, 0.05, length(fract(g) - 0.5)) * smoothstep(0.02, 0.2, p.y) * (1.0 - disc) * (0.45 + 0.3 * sin(iTime * (0.6 + seed) + seed * 40.0));
    // Thin clouds, then two rows of trees in the mist.
    float cloud = smoothstep(0.50, 0.78, noise(vec2(p.x * 3.0 + iTime * 0.012, p.y * 11.0)));
    col = mix(col, vec3(0.20, 0.19, 0.36), cloud * 0.45 * smoothstep(0.0, 0.25, p.y));
    float back = 0.00 + 0.055 * noise(vec2(p.x * 7.0, 1.0)) + 0.025 * noise(vec2(p.x * 26.0, 2.0));
    col = mix(col, vec3(0.070, 0.095, 0.19), smoothstep(0.004, -0.004, p.y - back));
    float side = smoothstep(0.10, 0.50, abs(p.x));
    float front = -0.07 + 0.17 * side * (0.55 + 0.45 * noise(vec2(p.x * 9.0, 5.0))) + 0.035 * noise(vec2(p.x * 40.0, 7.0));
    col = mix(col, vec3(0.022, 0.048, 0.085), smoothstep(0.004, -0.004, p.y - front));
    col += vec3(0.13, 0.15, 0.27) * exp(-abs(p.y + 0.06) * 22.0) * 0.75;
    return col;
}

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    Music m;
    m.live = step(0.5, iAudioAvailable) * (1.0 - step(0.5, iAudioSilence));
    m.bass = mix(0.30 + 0.12 * sin(iTime * 0.5), iAudioBass, m.live);
    m.onset = mix(0.15, iAudioOnset, m.live);
    m.beat = mix(0.32 + 0.12 * sin(iTime * 0.9), iAudioBeatStrength, m.live);
    m.kick = mix(0.25, iAudioKick, m.live);
    m.drop = m.live * iAudioDrop;
    float phase = mix(fract(iTime * 0.35), iAudioBeatPhase, m.live);

    vec3 col;
    float line = -0.075;                       // far edge of the pond
    if (uv.y > line) {
        col = above(uv);
    } else {
        float depth = (line - uv.y) / (0.5 + line);
        float persp = 1.0 / (0.10 + depth);
        vec2 w = vec2(uv.x * persp, persp * 3.0);
        float wave = noise(vec2(w.x * 3.0, w.y * 5.0 + iTime * 0.35)) - 0.5;
        // Rings that spread from the flower with every beat.
        vec2 e = vec2(uv.x, (uv.y - WATER) * 2.7);
        float r = length(e);
        float ring = 0.0;
        for (int i = 0; i < 3; ++i) {
            float at = 0.13 + 0.20 * (phase + float(i));
            ring += exp(-pow((r - at) * 34.0, 2.0)) * (1.0 - (phase + float(i)) / 3.0);
        }
        vec2 q = vec2(uv.x + wave * 0.035 * (0.3 + depth) + ring * 0.008, 2.0 * line - uv.y);
        col = above(q + vec2(0.0, wave * 0.02)) * mix(0.72, 0.42, depth) + vec3(0.006, 0.020, 0.038);
        // Moonlight breaks into dashes below the moon.
        float path = exp(-pow((uv.x - 0.27) / (0.05 + 0.07 * depth), 2.0));
        col += vec3(0.62, 0.64, 0.66) * path * smoothstep(0.60, 0.80, noise(vec2(w.x * 2.0, w.y * 9.0 - iTime * 0.8))) * 0.55;
        col += vec3(0.55, 0.40, 0.62) * ring * (0.10 + 0.34 * m.kick);
        // Lily pads.
        for (int i = 0; i < 7; ++i) {
            float f = float(i);
            vec2 c = vec2(-0.44 + 0.147 * f + 0.05 * hash11(f + 3.0), i % 2 == 0 ? -0.33 - 0.10 * hash11(f + 9.0) : -0.21 - 0.05 * hash11(f + 1.0));
            c.y += 0.003 * sin(iTime * 0.7 + f * 2.0);
            float size = mix(0.055, 0.105, (line - c.y) / 0.42);
            vec2 d = (uv - c) / vec2(size, size * 0.36);
            float a = atan(d.y, d.x), rr = length(d);
            float notch = smoothstep(0.10, 0.20, abs(atan(sin(a - 0.9 - f), cos(a - 0.9 - f))) - 0.06 / max(rr, 0.1));
            float pad = smoothstep(1.06, 0.96, rr) * notch;
            vec3 leaf = mix(vec3(0.05, 0.17, 0.13), vec3(0.16, 0.36, 0.22), 0.5 + 0.5 * d.y) * (0.82 + 0.18 * cos(a * 9.0));
            leaf += vec3(0.24, 0.36, 0.34) * smoothstep(0.80, 0.98, rr) * step(0.0, d.y);
            leaf += vec3(0.75, 0.28, 0.30) * exp(-length(uv - vec2(0, WATER)) * 6.5) * (0.35 + 0.4 * m.beat);
            col = mix(col * (1.0 - 0.45 * smoothstep(1.35, 1.0, length(d + vec2(0, 0.35)))), leaf, pad);
        }
        // The flower's own reflection.
        vec2 rp = vec2(uv.x + wave * 0.05 * (0.4 + 2.0 * (WATER - uv.y)), 2.0 * WATER - uv.y - 0.012);
        if (uv.y < WATER) {
            vec4 mir = lotus(rp, m);
            col = mix(col, mir.rgb * vec3(0.55, 0.50, 0.68), mir.a * 0.62 * exp(-(WATER - uv.y) * 3.2));
        }
    }
    // Soft light round the flower, then the flower itself.
    float halo = exp(-length((uv - vec2(0, 0.0)) * vec2(1.0, 1.15)) * 5.2);
    col += vec3(0.62, 0.20, 0.42) * halo * (0.30 + 0.35 * m.beat + 0.4 * m.drop);
    vec4 flower = lotus(uv, m);
    col = mix(col, flower.rgb, flower.a);

    // Fireflies.
    for (int i = 0; i < 14; ++i) {
        float f = float(i);
        vec2 c = vec2(hash11(f + 1.0) - 0.5, -0.20 + 0.52 * hash11(f + 21.0));
        c += 0.06 * vec2(sin(iTime * (0.23 + 0.2 * hash11(f)) + f * 2.1), cos(iTime * (0.31 + 0.2 * hash11(f + 5.0)) + f));
        float blink = 0.35 + 0.65 * pow(0.5 + 0.5 * sin(iTime * (0.9 + hash11(f + 7.0)) + f * 3.0), 2.0);
        float d = length(uv - c);
        col += vec3(1.0, 0.86, 0.38) * (smoothstep(0.009, 0.003, d) + 0.22 * exp(-d * 75.0)) * blink * (0.65 + 0.7 * m.onset);
    }
    fragColor = vec4(clamp(col, 0.0, 1.0), 1.0);
}
