/* led-matrix-shader
{
  "family": "tunnel",
  "tags": ["music", "tunnel", "depth", "vault", "lamps", "equalizer", "audio-reactive", "geometric", "beat-driven", "showcase", "style:edm", "style:rock"],
  "intensity": 0.86,
  "motion": 0.92,
  "music_affinity": 1.0,
  "performance_cost": 0.38,
  "automatic_eligible": true,
  "audio_reactive": true
}
*/

// Gliding through an old brick vault. Arches of glass lamps span it, and on
// every arch the lamps light up from the floor towards the crown with one band
// of the spectrum. Their light falls on the bricks and lies in long streaks on
// the wet stone floor. Beats run down the tunnel as a wave of brighter arches.

#define TAU 6.28318530718
const float R = 1.55, FLOOR = -0.78, STEP = 3.0;   // vault radius, floor height, arch spacing
const int LAMPS = 9;                               // lamps on half an arch

float hash11(float p) { p = fract(p * 0.1031); p *= p + 33.33; p *= p + p; return fract(p); }
float hash21(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash21(i), hash21(i + vec2(1, 0)), f.x), mix(hash21(i + vec2(0, 1)), hash21(i + vec2(1, 1)), f.x), f.y);
}

float live, beat, drop, travel;

// How far up (0..1) the lamps of arch k burn.
float level(float k) {
    float idle = 0.66 + 0.26 * sin(k * 1.3 + iTime * 0.9);
    float u = 0.5 - 0.5 * cos(mod(k, 10.0) / 10.0 * TAU);
    return clamp(mix(idle, 0.18 + 1.0 * sampleAudioSpectrum(iChannel0, 0.02 + 0.5 * u), live), 0.0, 1.0);
}
vec3 lampColour(float t, float k) {
    vec3 c = mix(vec3(1.0, 0.70, 0.32), vec3(1.0, 0.36, 0.30), smoothstep(0.25, 0.70, t));
    c = mix(c, vec3(0.72, 0.30, 0.95), smoothstep(0.65, 1.0, t));
    return mix(c, vec3(0.30, 0.75, 1.0), 0.75 * drop * step(0.5, fract(k * 0.5)));
}
// Position along the half arch: 0 at the floor, 1 at the crown.
float climb(vec2 p) {
    float foot = asin(FLOOR / R);
    return clamp((atan(p.y, abs(p.x)) - foot) / (TAU * 0.25 - foot), 0.0, 1.0);
}
float pulse(float k) { return 0.80 + 0.55 * beat * exp(-pow(fract(k * 0.17 - iTime * 0.55) - 0.5, 2.0) * 18.0); }

// Light of the wall point p (x, y on the vault, z along it).
vec3 vault(vec3 p, float dist, bool sharp) {
    float t = climb(p.xy), arc = t * 2.4 * R;
    // Bricks; the joints fade before they alias.
    vec2 b = vec2(p.z * 2.4, arc * 4.6 * sign(p.x) + 40.0);
    float row = floor(b.y);
    b.x += 0.5 * mod(row, 2.0);
    float fine = sharp ? exp(-dist * 0.16) : 0.0;
    vec2 f = abs(fract(b) - 0.5);
    float joint = max(smoothstep(0.40, 0.48, f.x), smoothstep(0.34, 0.46, f.y));
    vec3 brick = mix(vec3(0.46, 0.25, 0.19), vec3(0.34, 0.20, 0.22), hash21(vec2(floor(b.x), row))) * (0.80 + 0.45 * hash21(vec2(floor(b.x) + 3.0, row)));
    brick = mix(vec3(0.40, 0.225, 0.20), mix(brick, vec3(0.16, 0.12, 0.13), joint), fine);
    brick *= 0.72 + 0.50 * noise(vec2(p.z * 0.7, arc * 1.3 + 7.0 * step(0.0, p.x)));

    float k0 = floor(p.z / STEP + 0.5);
    vec3 light = vec3(0.075, 0.075, 0.140);
    for (int i = -1; i <= 1; ++i) {
        float k = k0 + float(i), dz = p.z - k * STEP, lv = level(k);
        float reach = smoothstep(lv + 0.85, lv - 0.15, t);
        light += lampColour(min(t, lv), k) * reach * (0.30 + 0.90 * lv) * pulse(k) * 1.15 / (1.0 + dz * dz * 3.4);
    }
    vec3 col = brick * light * 2.1;

    // The arch: a stone rib that carries the lamps.
    float dz = abs(p.z - k0 * STEP), aa = 0.012 + dist * 0.008;
    float rib = smoothstep(0.24 + aa, 0.24 - aa, dz);
    float stones = 0.86 + 0.20 * hash11(floor(t * 13.0) + k0 * 3.0) - 0.30 * fine * smoothstep(0.42, 0.50, abs(fract(t * 13.0) - 0.5));
    col = mix(col, vec3(0.44, 0.38, 0.38) * stones * light * 1.7, rib);
    col *= 1.0 - 0.45 * smoothstep(0.24, 0.30, dz) * smoothstep(0.55, 0.30, dz) * exp(-dist * 0.2);
    // Lamps.
    float n = t * float(LAMPS), id = floor(n), at = (id + 0.5) / float(LAMPS);
    float on = smoothstep(at - 0.10, at + 0.04, level(k0));
    vec2 q = vec2(dz, (fract(n) - 0.5) * 2.4 * R / float(LAMPS));
    float d = length(q);
    vec3 lamp = lampColour(at, k0);
    col += lamp * exp(-d * 9.0) * on * 0.85 * pulse(k0);
    float bulb = smoothstep(0.105 + aa, 0.105 - aa, d);
    col = mix(col, mix(vec3(0.10, 0.08, 0.10), mix(lamp, vec3(1.0, 0.95, 0.84), 0.62) * 1.25, on), bulb);
    return col;
}

float hitVault(vec3 o, vec3 d) {
    float a = dot(d.xy, d.xy), b = dot(o.xy, d.xy), c = dot(o.xy, o.xy) - R * R;
    return (-b + sqrt(max(b * b - a * c, 0.0))) / max(a, 1e-5);
}

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    live = step(0.5, iAudioAvailable) * (1.0 - step(0.5, iAudioSilence));
    beat = mix(0.35, iAudioBeatStrength, live);
    drop = live * iAudioDrop;
    travel = iTime * 0.95;

    vec3 o = vec3(0.16 * sin(iTime * 0.21), -0.12 + 0.03 * sin(iTime * 0.9), travel);
    vec3 d = normalize(vec3(uv + vec2(-0.10 * sin(iTime * 0.21), 0.02), 0.70));
    const vec3 deep = vec3(0.16, 0.19, 0.42);

    float tv = hitVault(o, d), tf = d.y < 0.0 ? (FLOOR - o.y) / d.y : 1e4;
    float t = min(tv, tf);
    vec3 p = o + d * t, col;
    if (tv < tf) {
        col = vault(p, t, true);
    } else {
        // Wet flagstones: a dark stone and the mirrored vault, smeared downwards.
        float fine = exp(-t * 0.20);
        vec2 s = vec2(p.x * 1.7 + 0.5 * mod(floor(p.z * 1.1), 2.0), p.z * 1.1);
        vec2 f = abs(fract(s) - 0.5);
        float joint = max(smoothstep(0.44, 0.49, f.x), smoothstep(0.45, 0.49, f.y)) * fine;
        float tone = 0.75 + 0.5 * hash21(floor(s)) * fine;
        float wet = 0.42 + 0.40 * smoothstep(0.35, 0.65, noise(p.xz * vec2(1.6, 0.9)));
        float ripple = (noise(p.xz * vec2(9.0, 5.0) + iTime * 0.3) - 0.5) * 0.10;
        vec3 sum = vec3(0.0);
        for (int i = 0; i < 4; ++i) {
            vec3 rd = normalize(vec3(d.x + ripple, -d.y * (0.75 + 0.22 * float(i)), d.z));
            float tr = hitVault(p, rd);
            sum += vault(p + rd * tr, t + tr, false) * exp(-(t + tr) * 0.045);
        }
        col = vec3(0.10, 0.09, 0.12) * tone * (0.5 + 0.8 * beat * exp(-abs(p.x))) + sum * 0.25 * wet * (1.0 - 0.55 * joint);
        col *= 1.0 - 0.35 * joint;
    }
    // Cool air at the far end, with daylight in the last opening.
    float fog = 1.0 - exp(-t * 0.045);
    col = mix(col, deep * (0.55 + 0.35 * beat), fog);
    float end = length(uv - vec2(0.10 * sin(iTime * 0.21), -0.02));
    col += vec3(0.42, 0.55, 0.85) * exp(-end * 17.0) * (0.55 + 0.35 * beat);
    fragColor = vec4(1.0 - exp(-col * 1.65), 1.0);
}
