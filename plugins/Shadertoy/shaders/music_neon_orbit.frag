/* led-matrix-shader
{
  "family": "orbital",
  "tags": ["music", "neon", "space", "black-hole", "audio-reactive", "beat-driven", "showcase", "style:edm", "style:party"],
  "intensity": 0.78,
  "motion": 0.85,
  "music_affinity": 1.0,
  "performance_cost": 0.34,
  "automatic_eligible": true,
  "audio_reactive": true
}
*/

// A black hole and its glowing disc. Light bends round the hole, so the far
// side of the disc shows above and below the shadow. Every radius of the disc
// follows its own band of the spectrum, kicks send a hot wave outward through
// it, and a drop fires the jets. A small planet circles further out.

#define TAU 6.28318530718

float hash21(vec2 p) { p = fract(p * vec2(123.34, 345.45)); p += dot(p, p + 34.345); return fract(p.x * p.y); }
float noise(vec2 p, float wrap) {      // periodic in x
    vec2 i = floor(p), f = fract(p);
    f = f * f * (3.0 - 2.0 * f);
    float x0 = mod(i.x, wrap), x1 = mod(i.x + 1.0, wrap);
    return mix(mix(hash21(vec2(x0, i.y)), hash21(vec2(x1, i.y)), f.x), mix(hash21(vec2(x0, i.y + 1.0)), hash21(vec2(x1, i.y + 1.0)), f.x), f.y);
}

const float IN = 2.7, OUT = 8.4;
float live, beat, kick, drop, phase;

// Light and opacity of the disc at distance r, angle a (both in its plane).
vec4 disc(float r, float a) {
    float t = (r - IN) / (OUT - IN);
    if (t < 0.0 || t > 1.0) return vec4(0.0);
    // Two copies of the swirl fade over each other, so it winds up for ever
    // without tearing at the inner edge.
    float speed = 3.4 * pow(r / IN, -1.5), swirl = 0.0;
    for (int i = 0; i < 2; ++i) {
        float cycle = iTime * 0.11 + 0.5 * float(i), age = fract(cycle);
        float turn = a / TAU + 0.5 - speed * (age - 0.5) * 9.0 / TAU;
        float n = 0.62 * noise(vec2(turn * 9.0, r * 2.3 + 17.0 * floor(cycle)), 9.0) + 0.38 * noise(vec2(turn * 22.0, r * 5.2 + 9.0), 22.0);
        swirl += n * (1.0 - abs(2.0 * age - 1.0));
    }
    float idle = 0.42 + 0.18 * sin(t * 9.0 - iTime * 1.1);
    float band = mix(idle, sampleAudioSpectrum(iChannel0, 0.03 + 0.62 * t), live);
    float wave = exp(-pow((t - phase * 1.25) * 6.5, 2.0)) * (0.35 + 0.9 * kick);
    float streak = smoothstep(0.24, 0.82, swirl);
    float bright = (0.22 + 1.05 * streak) * (0.50 + 0.85 * band + 0.75 * wave + 0.5 * drop);
    vec3 hot = vec3(1.0, 0.93, 0.80), gold = vec3(1.0, 0.56, 0.18), rose = vec3(0.92, 0.20, 0.42), violet = vec3(0.38, 0.18, 0.86);
    vec3 col = mix(hot, gold, smoothstep(0.0, 0.22, t));
    col = mix(col, rose, smoothstep(0.20, 0.58, t));
    col = mix(col, violet, smoothstep(0.55, 1.0, t));
    float edge = smoothstep(0.0, 0.05, t) * smoothstep(1.0, 0.62, t);
    return vec4(col * bright * edge * mix(1.7, 0.75, t), edge * (0.30 + 0.62 * streak));
}

// stars 0..1: bent light would draw them as rings close to the hole.
vec3 sky(vec3 d, float stars) {
    vec2 p = vec2(atan(d.x, d.z), asin(clamp(d.y, -1.0, 1.0)));
    float n = noise(p * 2.6 + 3.0, 97.0) * 0.6 + noise(p * 6.5 + 9.0, 97.0) * 0.4;
    vec3 col = vec3(0.010, 0.012, 0.035) + vec3(0.13, 0.05, 0.20) * smoothstep(0.45, 0.85, n) + vec3(0.02, 0.07, 0.13) * smoothstep(0.55, 0.20, n);
    for (int i = 0; i < 2; ++i) {
        vec2 g = p * (15.0 + 11.0 * float(i)), cell = floor(g);
        float seed = hash21(cell + 7.0 * float(i));
        vec2 at = 0.25 + 0.5 * vec2(hash21(cell + 1.7), hash21(cell + 5.1));
        col += mix(vec3(0.7, 0.8, 1.0), vec3(1.0, 0.8, 0.6), hash21(cell + 9.0)) * step(0.83, seed) * smoothstep(0.24, 0.0, length(fract(g) - at)) * (0.7 + 0.3 * sin(iTime * (0.5 + seed * 2.0) + seed * 50.0)) * stars;
    }
    return col;
}

void mainImage(out vec4 fragColor, in vec2 fragCoord) {
    vec2 uv = (fragCoord - 0.5 * iResolution.xy) / iResolution.y;
    live = step(0.5, iAudioAvailable) * (1.0 - step(0.5, iAudioSilence));
    beat = mix(0.30 + 0.10 * sin(iTime * 1.3), iAudioBeatStrength, live);
    kick = mix(0.25, iAudioKick, live);
    drop = live * iAudioDrop;
    phase = mix(fract(iTime * 0.45), iAudioBeatPhase, live);

    // Camera a little above the disc, rolled and drifting slowly.
    float roll = -0.30 + 0.06 * sin(iTime * 0.11);
    uv = mat2(cos(roll), -sin(roll), sin(roll), cos(roll)) * uv;
    float lift = 0.235 + 0.075 * sin(iTime * 0.09), swing = iTime * 0.03;
    vec3 eye = 17.5 * vec3(sin(swing) * cos(lift), sin(lift), cos(swing) * cos(lift));
    vec3 fwd = -normalize(eye), right = normalize(cross(fwd, vec3(0, 1, 0))), up = cross(right, fwd);
    vec3 v = normalize(fwd * 1.05 + uv.x * right + uv.y * up), p = eye;

    float pa = iTime * 0.16 + 0.9;
    vec3 planet = vec3(cos(pa) * 9.8, 0.35, sin(pa) * 9.8);

    vec3 col = vec3(0.0);
    float through = 1.0, closest = 1e3;
    vec3 hv = cross(p, v);
    float h2 = dot(hv, hv);
    bool gone = false;
    for (int i = 0; i < 110; ++i) {
        float r2 = dot(p, p), r = sqrt(r2);
        closest = min(closest, r);
        if (r < 1.02) { gone = true; break; }
        if (r > 24.0 && dot(p, v) > 0.0) break;
        float dt = clamp(0.11 * (r - 0.6), 0.05, 0.9);
        vec3 was = p;
        v += -1.5 * h2 * p / (r2 * r2 * r) * dt;
        p += v * dt;
        // Planet: a small shaded ball lit by the disc.
        vec3 to = planet - was;
        float along = clamp(dot(to, v) / dot(v, v), 0.0, dt);
        vec3 off = was + v * along - planet;
        float miss = length(off);
        if (miss < 0.80) {
            vec3 n = normalize(off - normalize(v) * sqrt(max(0.64 - miss * miss, 0.0)));
            float sun = max(dot(n, -normalize(planet)), 0.0);
            vec3 ball = mix(vec3(0.10, 0.34, 0.44), vec3(0.42, 0.72, 0.70), smoothstep(0.35, 0.65, noise(vec2(n.y * 5.0 + 3.0, n.x * 2.0 + 4.0), 31.0)));
            float a = smoothstep(0.80, 0.70, miss) * through;
            col += a * (ball * (0.10 + 1.25 * sun * vec3(1.0, 0.72, 0.55)) + vec3(0.25, 0.45, 0.60) * pow(miss / 0.80, 5.0) * 0.45);
            through *= 1.0 - smoothstep(0.80, 0.70, miss);
        }
        if (was.y * p.y < 0.0) {        // through the plane of the disc
            vec3 at = mix(was, p, was.y / (was.y - p.y));
            float rr = length(at.xz);
            vec4 d = disc(rr, atan(at.z, at.x));
            // The side turning towards us is brighter and bluer.
            vec3 flow = normalize(vec3(-at.z, 0.0, at.x));
            float doppler = 1.0 - 0.62 * dot(flow, normalize(v)) * sqrt(IN / max(rr, IN));
            d.rgb *= pow(doppler, 2.2) * mix(vec3(1.08, 0.92, 0.80), vec3(0.92, 1.0, 1.18), smoothstep(0.7, 1.5, doppler));
            col += through * d.rgb;
            through *= 1.0 - d.a;
        }
        // Jets along the axis.
        float axis = length(p.xz);
        col += through * vec3(0.30, 0.55, 1.0) * exp(-axis * axis * 3.2) * exp(-abs(p.y) * 0.30) * dt * (0.018 + 0.10 * beat * live + 0.85 * drop);
        if (through < 0.02) break;
    }
    if (!gone) {
        col += through * sky(normalize(v), smoothstep(6.0, 10.0, closest));
        col += through * vec3(1.0, 0.74, 0.46) * exp(-pow((closest - 1.55) * 5.5, 2.0)) * (0.55 + 0.5 * beat);   // photon ring
    }
    col = 1.0 - exp(-col * 1.25);
    fragColor = vec4(pow(col, vec3(0.92)), 1.0);
}
