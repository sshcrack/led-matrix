/* led-matrix-shader
{
  "family": "speaker",
  "tags": ["music", "speaker", "bass", "neon", "night", "street", "audio-reactive", "beat-driven", "style:hiphop", "style:party", "style:edm", "drop-reactive"],
  "intensity": 0.72,
  "motion": 0.62,
  "music_affinity": 1.0,
  "performance_cost": 0.25,
  "automatic_eligible": true,
  "audio_reactive": true
}
*/

// A sound system set up in a brick alley at night: one big cabinet with a horn
// and a fifteen-inch woofer, two smaller boxes behind it, a tube of pink neon
// on the left and a cyan one on the right, and a wet street that mirrors it
// all. Kicks throw the cone forward and shake the puddles; the horn and the
// side boxes follow mids and highs, a drop floods the wall with light.

#define TAU 6.28318530718
const float GROUND = -0.355;

float hash21(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}
float boxd(vec2 p, vec2 b, float r) { vec2 q = abs(p) - b + r; return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r; }

const vec3 PINK = vec3(1.0, 0.16, 0.48), CYAN = vec3(0.10, 0.74, 0.92), WARM = vec3(1.0, 0.86, 0.70);
float live, kick, bass, mid, treble, beat, drop, px;

// Light on a surface with normal n at p: neon from both sides, a street lamp above.
vec3 lit(vec3 albedo, vec3 n, vec2 p, float gloss) {
    vec3 a = normalize(vec3(-0.62, 0.10, 0.42) - vec3(p, 0.0)), b = normalize(vec3(0.62, 0.10, 0.42) - vec3(p, 0.0)), c = normalize(vec3(-0.25, 0.75, 0.85));
    float neon = 0.80 + 0.45 * beat + 0.6 * drop;
    vec3 col = albedo * (0.07 + PINK * 1.05 * neon * max(dot(n, a), 0.0) + CYAN * 1.0 * neon * max(dot(n, b), 0.0) + WARM * 0.78 * max(dot(n, c), 0.0));
    vec3 e = vec3(0, 0, 1);
    col += gloss * (PINK * neon * pow(max(dot(n, normalize(a + e)), 0.0), 26.0) + CYAN * neon * pow(max(dot(n, normalize(b + e)), 0.0), 26.0) + WARM * 0.9 * pow(max(dot(n, normalize(c + e)), 0.0), 34.0));
    return col;
}

// A driver of radius 1 (unit space q); exc pushes the cone out.
vec3 driver(vec2 q, float exc, vec3 cone, vec2 at) {
    float r = length(q);
    vec2 dir = q / max(r, 1e-4);
    vec3 albedo, n;
    float gloss = 0.25;
    if (r > 0.90) {                                  // metal basket with bolts
        float slope = (r - 0.95) * 9.0;
        n = normalize(vec3(dir * slope, 1.0));
        albedo = vec3(0.46, 0.46, 0.50);
        gloss = 0.7;
        float a = (atan(q.y, q.x) / TAU + 0.0625) * 8.0;
        vec2 bolt = vec2((fract(a) - 0.5) * TAU * 0.95 / 8.0, r - 0.95);
        float d = length(bolt);
        if (d < 0.035) { albedo = vec3(0.08); n = vec3(0, 0, 1); }
    } else if (r > 0.70) {                           // rubber roll
        float t = (r - 0.80) / 0.10;
        n = normalize(vec3(dir * t * (1.35 - 0.6 * exc), 0.75));
        albedo = vec3(0.12, 0.115, 0.13);
        gloss = 0.45;
    } else if (r > 0.27 + 0.03 * exc) {              // paper cone, falling inwards
        float ribs = 0.10 * sin((r - 0.05 * exc) * 62.0) * smoothstep(0.012, 0.004, px);
        n = normalize(vec3(-dir * (1.05 - 0.62 * exc + ribs), 1.0));
        albedo = cone * (0.80 + 0.30 * r) * (0.92 + 0.10 * noise(q * 16.0));
        gloss = 0.22 + 0.25 * exc;
        albedo *= smoothstep(0.24, 0.36, r) * 0.45 + 0.55;
    } else {                                         // dust cap
        float c = r / (0.27 + 0.03 * exc);
        n = normalize(vec3(dir * c * 1.1, 1.0));
        albedo = vec3(0.17, 0.165, 0.19);
        gloss = 1.0;
    }
    vec3 col = lit(albedo, n, at, gloss);
    return col * (r > 0.86 && r < 0.915 ? 0.45 : 1.0);
}

// Cabinet of half size b around the origin, with its edges and corners.
vec3 cabinet(vec2 p, vec2 b, vec2 at) {
    float d = boxd(p, b, 0.018);
    vec2 q = abs(p) - b;
    vec3 n = vec3(0, 0, 1);
    if (d > -0.014) n = normalize(vec3(sign(p) * vec2(q.x > q.y ? 1.0 : 0.0, q.y >= q.x ? 1.0 : 0.0) * 1.1, 1.0));
    vec3 col = lit(vec3(0.17, 0.165, 0.185) * (0.86 + 0.28 * hash21(floor(p * 128.0))), n, at, d > -0.014 ? 0.35 : 0.04);
    vec2 corner = b - abs(p);                        // steel corners
    if (corner.x + corner.y < 0.055) col = lit(vec3(0.52, 0.52, 0.56), normalize(vec3(sign(p) * 0.5, 1.0)), at, 0.9);
    return col;
}

vec3 brickWall(vec2 p) {
    vec2 b = vec2(p.x * 9.5, p.y * 22.0);
    float row = floor(b.y);
    b.x += 0.5 * mod(row, 2.0);
    vec2 id = vec2(floor(b.x), row), f = fract(b);
    float joint = max(step(0.90, f.x), step(0.80, f.y));
    vec3 brick = mix(vec3(0.50, 0.27, 0.22), vec3(0.36, 0.22, 0.24), hash21(id)) * (0.72 + 0.50 * hash21(id + 5.0));
    brick = mix(brick, vec3(0.17, 0.14, 0.16), joint) * (0.65 + 0.6 * noise(p * 5.0 + 3.0));
    float neon = 0.75 + 0.55 * beat + 0.9 * drop;
    float dl = length((p - vec2(-0.415, clamp(p.y, -0.06, 0.36))) * vec2(1.0, 0.8)), dr = length((p - vec2(0.415, clamp(p.y, -0.06, 0.36))) * vec2(1.0, 0.8));
    vec3 light = vec3(0.040, 0.045, 0.085) + PINK * neon * 0.95 * exp(-dl * 5.8) + CYAN * neon * 0.85 * exp(-dr * 5.8);
    light += WARM * 0.32 * exp(-length((p - vec2(0.0, 0.52)) * vec2(1.0, 0.75)) * 4.2);
    return brick * light * 1.6;
}

vec3 tube(vec3 col, vec2 p, float x, vec3 hue) {
    // An upright neon tube bent into a long loop.
    float d = abs(boxd(p - vec2(x, 0.15), vec2(0.030, 0.215), 0.030));
    float on = 0.86 + 0.30 * beat + 0.25 * drop;
    col += hue * exp(-d * 48.0) * 0.55 * on;
    return mix(col, mix(hue, vec3(1.0), 0.55) * on, smoothstep(0.008, 0.003, d));
}

vec3 street(vec2 p) {
    vec3 col = brickWall(p);
    col = tube(col, p, -0.415, PINK);
    col = tube(col, p, 0.415, CYAN);
    // Small boxes behind, left and right.
    for (int i = 0; i < 2; ++i) {
        float side = i == 0 ? -1.0 : 1.0;
        for (int k = 0; k < 2; ++k) {
            vec2 c = vec2(side * 0.345, GROUND + 0.125 + 0.232 * float(k)), q = p - c;
            if (boxd(q, vec2(0.125, 0.114), 0.012) < 0.0) {
                float v = k == 0 ? mid : treble;
                col = cabinet(q, vec2(0.125, 0.114), p);
                vec2 u = q / 0.092;
                if (length(u) < 1.0) col = driver(u, 0.15 + 0.75 * v, vec3(0.30, 0.27, 0.28), p);
                col *= 0.72;
            }
        }
    }
    col *= 1.0 - 0.55 * smoothstep(0.07, -0.01, boxd(p - vec2(0.0, GROUND + 0.395), vec2(0.265, 0.395), 0.02));
    // The main cabinet; it jumps a hair on a kick.
    vec2 m = p - vec2(0.0, GROUND + 0.390 + 0.004 * kick);
    vec2 size = vec2(0.255, 0.390);
    if (boxd(m, size, 0.018) < 0.0) {
        col = cabinet(m, size, p);
        // Horn on top: a flared mouth with a dark throat.
        vec2 h = m - vec2(0.0, 0.262);
        float hd = boxd(h, vec2(0.205, 0.088), 0.02);
        if (hd < 0.0) {
            float in_ = clamp(-hd / 0.075, 0.0, 1.0);
            vec2 g = vec2(h.x / 0.205, h.y / 0.088);
            vec3 n = normalize(vec3(-g * vec2(0.9, 0.9), 0.9));
            col = lit(vec3(0.34, 0.33, 0.37) * (1.0 - 0.80 * in_ * in_), n, p, 0.5 * (1.0 - in_));
            col += WARM * 0.75 * treble * smoothstep(0.7, 1.0, in_);
            if (hd > -0.010) col = lit(vec3(0.56, 0.56, 0.60), normalize(vec3(sign(h) * 0.4, 1.0)), p, 0.9);
            if (abs(abs(h.x) - 0.072) < 0.006) col = lit(vec3(0.40, 0.39, 0.43), vec3(0, 0, 1), p, 0.4);
        }
        // The woofer.
        vec2 w = (m - vec2(0.0, -0.125)) / 0.236;
        if (length(w) < 1.0) col = driver(w, clamp(0.85 * kick + 0.35 * bass, 0.0, 1.15), vec3(0.64, 0.50, 0.36), p);
        else col *= 1.0 - 0.5 * smoothstep(1.12, 1.0, length(w));
        float led = length(m - vec2(0.222, 0.155));
        col += vec3(0.30, 1.0, 0.45) * (smoothstep(0.010, 0.005, led) + 0.25 * exp(-led * 60.0)) * (0.55 + 0.45 * beat);
    }
    return col;
}

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    px = 1.0 / iResolution.y;
    live = step(0.5, iAudioAvailable) * (1.0 - step(0.5, iAudioSilence));
    // Idle: a slow double heartbeat, eased in, so the cone still moves without music.
    float hb = fract(iTime * 0.55);
    float idle = smoothstep(0.0, 0.05, hb) * exp(-hb * 9.0) + 0.6 * smoothstep(0.22, 0.27, hb) * exp(-max(hb - 0.22, 0.0) * 10.0);
    kick = mix(idle * 0.75, clamp(max(iAudioKick, iAudioBass * 0.75), 0.0, 1.0), live);
    bass = mix(0.20, iAudioBass, live);
    mid = mix(0.20 + 0.10 * sin(iTime * 1.7), iAudioMid, live);
    treble = mix(0.15 + 0.08 * sin(iTime * 2.3), iAudioTreble, live);
    beat = mix(0.28 + 0.25 * idle, iAudioBeatStrength, live);
    drop = live * iAudioDrop;

    vec3 col;
    if (uv.y > GROUND) {
        col = street(uv);
    } else {
        // Wet asphalt: a rippled mirror with dry, grainy patches.
        float depth = (GROUND - uv.y) / 0.145;
        float shake = sin(depth * 30.0 - iTime * 16.0) * 0.012 * kick;
        float wave = (noise(vec2(uv.x * 14.0, depth * 9.0 + iTime * 0.5)) - 0.5) * 0.03 * (0.4 + depth) + shake;
        vec3 mir = vec3(0.0);
        for (int i = 0; i < 3; ++i) mir += street(vec2(uv.x + wave, GROUND + (GROUND - uv.y) * (1.55 + 0.35 * float(i)) + 0.004));
        float puddle = smoothstep(0.34, 0.60, noise(vec2(uv.x * 5.0 + 2.0, depth * 2.2)));
        vec3 dry = vec3(0.10, 0.10, 0.125) * (0.65 + 0.7 * hash21(floor(uv * 128.0)));
        dry *= vec3(0.55) + PINK * 1.3 * exp(-abs(uv.x + 0.45) * 5.0) + CYAN * 1.2 * exp(-abs(uv.x - 0.45) * 5.0);
        col = mix(dry + mir * 0.10, mir * 0.27 * vec3(0.92, 0.95, 1.10), 0.30 + 0.62 * puddle);
        col *= 0.55 + 0.45 * smoothstep(0.0, 0.14, depth);
    }
    fragColor = vec4(1.0 - exp(-col * 1.55), 1.0);
}
