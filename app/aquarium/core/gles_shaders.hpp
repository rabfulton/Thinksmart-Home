#pragma once

namespace aquarium::shaders {

inline constexpr const char *kFullscreenVert = R"GLSL(#version 300 es
precision mediump float;
out vec2 vUV;
void main() {
    vUV = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));
    gl_Position = vec4(vUV.x * 2.0 - 1.0, 1.0 - vUV.y * 2.0, 0.0, 1.0);
}
)GLSL";

inline constexpr const char *kZeroFrag = R"GLSL(#version 300 es
precision mediump float;
out vec4 outColor;
void main() {
    outColor = vec4(0.0);
}
)GLSL";

inline constexpr const char *kCopyFrag = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
in vec2 vUV;
uniform highp vec4 uScreen;  // w, h, time, hasStaticBg (0 or 1)
uniform vec4 uBiome;         // biomeId, 0, 0, 0
uniform sampler2D uSrc;      // bgTex
uniform sampler2D uLayer;    // staticBgTex (premultiplied HDR)
uniform sampler2D uCausticTex;
out vec4 outColor;
void main() {
    vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    vec3 bg = texture(uSrc, uv).rgb;
    if (uScreen.w < 0.5) {
        outColor = vec4(bg, 1.0);
        return;
    }
    int biomeId = int(uBiome.x + 0.5);
    vec2 luv = uv;
    if (biomeId == 5) {
        float h = clamp(1.0 - vUV.y, 0.0, 1.0);
        luv.x = clamp(luv.x + sin(uScreen.z * 0.54 + vUV.y * 3.0) * 0.0028 * h * h, 0.001, 0.999);
    }
    vec4 s = texture(uLayer, luv);
    vec3 fg = s.rgb;
    if (biomeId == 4 && s.a > 0.002) {
        // Gentle underwater sunlight drift on the distant hazy reef wall (no flat Voronoi web).
        float shimmer = 0.5 + 0.5 * sin(vUV.x * 11.0 - vUV.y * 4.0 + uScreen.z * 0.55);
        fg *= (0.93 + 0.11 * shimmer);
    }
    outColor = vec4(fg + bg * (1.0 - s.a), 1.0);
}
)GLSL";

inline constexpr const char *kStaticLayerFrag = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
in vec2 vUV;
uniform highp vec4 uScreen;  // w, h, time, layerRole (0=bg, 1=fg)
uniform vec4 uBiome;         // biomeId, 0, 0, 0
uniform sampler2D uLayer;
uniform sampler2D uCausticTex;
out vec4 outColor;
void main() {
    int biomeId = int(uBiome.x + 0.5);
    vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    if (biomeId == 5 && uScreen.w < 0.5) {
        float h = clamp(1.0 - vUV.y, 0.0, 1.0);
        uv.x = clamp(uv.x + sin(uScreen.z * 0.54 + vUV.y * 3.0) * 0.0028 * h * h, 0.001, 0.999);
    }
    vec4 s = texture(uLayer, uv);
    if (s.a < 0.002) {
        outColor = vec4(0.0);
        return;
    }
    vec3 rgb = s.rgb;
    if (biomeId == 4) {
        float caust = texture(uCausticTex, vUV * vec2(5.4, 3.8) + vec2(uScreen.z * 0.028, -uScreen.z * 0.020)).r;
        float strength = uScreen.w > 0.5 ? 0.18 : 0.08;
        rgb *= (0.92 + strength * caust);
    }
    outColor = vec4(rgb, s.a);
}
)GLSL";

// Half-res background water pass (mediump + hardware noise texture lookups for Adreno 506).
inline constexpr const char *kBackgroundFrag = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
in vec2 vUV;
out vec4 outColor;

uniform highp vec4 uScreen;   // w, h, time, unused
uniform highp vec4 uCamera;   // cx, cy, viewW, viewH
uniform vec4 uSettings;       // waterR, waterG, waterB, worldW
uniform vec4 uBiome;          // biomeId, p0/seed, p1, p2/rockBaked
uniform sampler2D uNoiseField;
uniform sampler2D uRockGeo;
uniform sampler2D uRockBg;

const mat2 rotOct = mat2(0.80, 0.60, -0.60, 0.80);

float texNoise(highp vec2 q) {
    return texture(uNoiseField, q * (1.0 / 16.0)).r;
}
float softNoise(highp vec2 q) {
    float n0 = texture(uNoiseField, q * (1.0 / 16.0)).r;
    float n1 = texture(uNoiseField, (rotOct * q * 2.03 + vec2(17.1, 31.7)) * (1.0 / 16.0)).r;
    return 0.64 * n0 + 0.36 * n1;
}
vec3 gnoiseD(highp vec2 q) {
    vec3 t = texture(uNoiseField, q * (1.0 / 16.0)).gba;
    return vec3(t.x, (t.yz * 2.0 - 1.0) * 1.25);
}
void reefWavesFast(highp vec2 sp, highp float t, float fine, out vec3 waves, out vec2 gradH) {
    const vec3 weights = vec3(0.54, 0.32, 0.14);
    const mat2 m2 = mat2(0.85, 0.45, -0.45, 0.85);
    vec3 s1 = gnoiseD(sp * vec2(1.15, 1.55) + vec2(t * 0.22, -t * 0.34));
    vec3 s2 = gnoiseD((rotOct * sp) * vec2(2.35, 1.95) + vec2(-t * 0.28, t * 0.24));
    vec3 s3 = fine > 0.0 ? gnoiseD(sp * vec2(4.6, 3.8) + vec2(t * 0.42, t * 0.36)) : vec3(0.5, 0.0, 0.0);
    waves = vec3(s1.x, s2.x, mix(0.5, s3.x, fine));
    gradH = s1.yz * weights.x + (transpose(m2) * s2.yz) * weights.y + (s3.yz * (1.8 * fine)) * weights.z;
}

float mangroveSunBreath(highp float t) {
    return 0.75 + 0.25 * cos(t * 0.0295);
}
float mangroveRays(highp vec2 q, highp float t, out float path, out float refract) {
    float y = q.y;
    float sun = uBiome.z + 0.09 + 0.009 * sin(0.61 * t) + 0.005 * sin(1.27 * t);
    path = q.x - sun + (0.28 + 0.031 * sin(0.71 * t)) * y;
    float angle = path / (0.39 + y);
    refract = angle + 0.011 * sin(angle * 22.0 + 1.45 * t);
    float n = texNoise(vec2(refract * 12.0 + 0.29 * sin(0.86 * t), t * 0.33));
    float slit = texNoise(vec2(refract * 54.0 + 0.42 * sin(1.34 * t + angle * 13.0), t * 0.51));
    float s = 0.54 * n + 0.46 * slit;
    return (s * s * s) * exp(-angle * angle * 14.0) * mangroveSunBreath(t);
}
vec3 mangroveWater(highp vec2 q, highp float t) {
    float y = q.y, x = q.x - 0.53;
    float path, refract;
    float rays = mangroveRays(q, t, path, refract);
    float sun = mangroveSunBreath(t);
    float mist = texNoise(q * vec2(8.0, 5.0) + vec2(0.023 * t, 0.006 * t));
    float gap = exp(-x * x * 14.0) * (0.75 + 0.47 * mist);
    vec3 water = vec3(0.003, 0.011, 0.006) + mix(vec3(0.041, 0.114, 0.031), vec3(0.002, 0.051, 0.042),
        smoothstep(0.09, 0.67, y)) * gap * mix(0.78, 1.0, sun);
    water += vec3(0.34, 0.32, 0.06) * exp(-path * path * 26.0 - 5.2 * y) * mix(0.60, 1.0, sun);
    if (y < 0.31) {
        highp vec2 roof = vec2(x * 18.0, y * 21.0) / (1.0 - y * 2.4);
        float wave = texNoise(roof * vec2(1.6, 3.7) + t * 0.12);
        roof += vec2(0.13 * sin(t * 0.34 + roof.x), 0.17 * sin(t * 0.51 + roof.x * 2.5)) + 0.42 * wave;
        float broad = texNoise(roof);
        float leaves = texNoise(roof * vec2(4.0, 6.0) - t * 0.053);
        float glass = 0.56 * broad + 0.44 * leaves;
        float hole = exp(-path * path * 104.0);
        float shine = smoothstep(0.60, 0.78, glass + 0.12 * hole);
        vec3 canopy = mix(vec3(0.001, 0.009, 0.004), vec3(0.086, 0.16, 0.014), smoothstep(0.35, 0.69, glass));
        canopy += vec3(0.88, 1.0, 0.48) * shine * (0.51 + 2.5 * hole * mix(0.55, 1.0, sun));
        float veil = 1.0 - smoothstep(0.01, 0.29, y + 0.09 * (glass - 0.5));
        water = mix(water, canopy, veil * 0.93);
        water += vec3(1.6, 1.25, 0.56) * hole * exp(-y * 19.0) * (0.18 + 1.9 * shine) * mix(0.55, 1.0, sun);
    }
    float bank = 2.0 * x;
    float horizon = 675.0 - 122.0 * bank * bank + 18.0 * sin(q.x * 23.4);
    float level = y * 1125.0 - horizon;
    if (level > 0.0) {
        highp vec2 bed = vec2(x * uSettings.w, level * 2.1) / (level * 0.0025 + 0.46);
        float ripples = texNoise(bed * 0.019);
        float flecks = texNoise(bed * 0.123 + 2.0 * ripples);
        float dapple = texNoise(vec2(35.0 * refract, level * 0.023));
        float pool = rays * (0.21 + 1.65 * smoothstep(0.28, 0.78, dapple));
        vec3 mud = mix(vec3(0.0009, 0.0018, 0.001), vec3(0.012, 0.008, 0.002), ripples * ripples);
        mud += vec3(0.063, 0.035, 0.006) * pool;
        mud *= 0.35 + 0.95 * flecks;
        water = mix(water, mud, smoothstep(0.0, 218.0, level));
    }
    water += vec3(1.0, 0.86, 0.32) * rays * exp(-2.75 * y) * 1.08 * (1.0 - 0.94 * smoothstep(0.0, 234.0, level));
    return water * mix(vec3(1.0), uSettings.rgb, 0.14);
}

vec3 kelpWater(highp vec2 q, highp float t, out float sunlight) {
    float y = clamp(q.y, 0.0, 1.0);
    float sun = uBiome.z + 0.115 + 0.012 * sin(0.13 * t);
    float x = q.x - sun;
    float centre = q.x - 0.5 + 0.05 * sin(6.0 * y);
    float mist = texNoise(q * vec2(9.0, 4.0) + vec2(0.021 * t, 0.0));
    float window = exp(-centre * centre * 16.0) * (0.48 + 0.76 * mist);
    vec3 water = mix(vec3(0.0003, 0.008, 0.008), vec3(0.0002, 0.056, 0.013), window);
    water += vec3(0.0003, 0.092, 0.115) * window * exp(-24.0 * (y - 0.63) * (y - 0.63));
    water *= 1.0 - 0.97 * smoothstep(0.52, 0.95, y);
    float ray = (x + 0.27 * y) / (0.115 + y);
    float a = ray + 0.021 * sin(ray * 7.0 + 0.29 * t);
    float broad = texNoise(vec2(a * 5.0, t * 0.13));
    float slits = texNoise(vec2(a * 26.0, t * 0.21));
    float shafts = 0.52 * broad + 0.48 * slits;
    float s2 = shafts * shafts;
    float scatter = exp(-ray * ray * 1.12 - 4.25 * y);
    vec3 light = vec3(0.004, 0.45, 0.21) * scatter * (0.035 + 4.1 * s2 * s2);
    light += vec3(0.084, 0.51, 0.005) * exp(-15.0 * (x + 0.26) * (x + 0.26) - 5.0 * y) * (0.25 + 1.35 * slits * slits);
    water += light;
    if (y < 0.52) {
        highp vec2 roof = vec2((q.x - 0.5) * 15.0, y * 12.0) / (1.18 - y * 1.3);
        roof.x += 0.27 * sin(q.x * 11.0 + 0.37 * t);
        roof.y += 0.22 * sin(roof.x * 2.1 + t * 0.28);
        float clusters = texNoise(roof);
        float leaves = texNoise(roof * vec2(4.8, 4.0) + vec2(0.08 * t, 0.0));
        float hole = exp(-x * x * 82.0 - 5.0 * y);
        float veil = 1.0 - smoothstep(0.14, 0.52, y);
        float cover = 0.58 * clusters + 0.42 * leaves + 0.22 - 0.23 * hole - 0.89 * y;
        float shade = smoothstep(0.41, 0.56, cover) * veil;
        float edge = 1.0 - smoothstep(0.008, 0.10, abs(cover - 0.46));
        float invL = 1.0 - leaves;
        vec3 leaf = mix(vec3(0.001, 0.008, 0.001), vec3(0.065, 0.14, 0.001), invL * invL * invL);
        water = mix(water, leaf, shade * 0.96);
        float fleck = smoothstep(0.42, 0.82, leaves);
        water += vec3(1.1, 1.28, 0.055) * edge * fleck * veil * exp(-3.2 * y) * 2.4;
        water += vec3(0.24, 0.88, 0.66) * hole * exp(-12.0 * y) * (1.0 - shade) * (0.65 + 4.2 * shafts);
        water += vec3(2.9, 3.4, 2.7) * exp(-x * x * 710.0 - y * 25.0);
    }
    float ripple = 0.5 + 0.5 * sin(39.0 * a + 0.33 * t);
    float streak = 0.55 * ripple * ripple + 0.95 * slits;
    float lanes = smoothstep(0.38, 0.9, broad) * 0.68 + 0.32;
    float fan = lanes * (streak * streak * streak) * exp(-ray * ray * 0.73 - 5.6 * y);
    water += mix(vec3(0.15, 0.84, 0.046), vec3(0.025, 0.86, 1.0), smoothstep(-0.83, -0.26, ray)) * fan * 1.48;
    sunlight = light.g + fan;
    return water * mix(vec3(1.0), uSettings.rgb, 0.13);
}

void main() {
    highp float t = uScreen.z;
    int biomeId = int(uBiome.x + 0.5);
    highp vec2 world = uCamera.xy + (vUV - 0.5) * uCamera.zw;
    highp vec2 q = world / vec2(max(1.0, uSettings.w), 1125.0);
    float depth = clamp(q.y, 0.0, 1.0);
    float vignette = clamp(1.0 - dot(vUV - 0.5, vUV - 0.5) * 0.85, 0.3, 1.0);

    if (biomeId == 7) {
        outColor = vec4(mangroveWater(q, t) * vignette, 1.0);
        return;
    }
    if (biomeId == 5) {
        float sunlight = 0.0;
        vec3 w = kelpWater(q, t, sunlight);
        outColor = vec4(w * vignette, sunlight);
        return;
    }
    if (biomeId == 4) {
        float horizonWave = 0.007 * sin(q.x * 9.0 + t * 0.48) + 0.0035 * cos(q.x * 19.0 - t * 0.62);
        float surfH = 0.195 + horizonWave;
        float gap = surfH - depth;
        float pixelHeight = fwidth(q.y) * 0.28;
        float surfContrast = 0.0, surfHVal = 0.0, surfDist = 0.0, surfFootprint = 0.0;
        highp vec2 surfSp = vec2(0.0);
        if (gap > 0.016) {
            surfHVal = gap + 0.016;
            surfDist = 0.24 / surfHVal;
            surfSp = vec2((q.x - 0.5) * surfDist * 1.95, surfDist * 1.12);
            surfFootprint = length(surfSp) * pixelHeight / surfHVal;
            surfContrast = (1.0 - smoothstep(1.38, 7.25, surfDist)) * (1.0 - smoothstep(0.07, 0.27, surfFootprint));
        }
        vec3 c = vec3(0.0);
        if (surfContrast < 0.999) {
            float waterDepth = clamp((depth - 0.18) / 0.82, 0.0, 1.0);
            vec3 water = mix(vec3(0.006, 0.115, 0.225), vec3(0.003, 0.068, 0.168), smoothstep(0.0, 0.50, waterDepth));
            water = mix(water, vec3(0.0015, 0.034, 0.096), smoothstep(0.45, 1.0, waterDepth));
            float haze = texNoise(q * vec2(4.2, 3.4) + vec2(t * 0.016, -t * 0.009));
            water += vec3(0.002, 0.015, 0.026) * haze * (1.0 - waterDepth * 0.65);
            if (depth > 0.17) {
                float shafts = 0.0;
                float depthAtt = exp(-waterDepth * 1.95);
                for (int i = 0; i < 4; ++i) {
                    float fi = float(i);
                    float sx = 0.14 + fi * 0.235 + 0.024 * sin(t * 0.18 + fi * 1.9);
                    float ray = q.x - sx - (depth - 0.15) * 0.11;
                    float spread = 0.0042 + waterDepth * 0.020;
                    shafts += exp(-ray * ray / spread) * depthAtt * (0.70 + 0.30 * sin(ray * 34.0 + t * 0.52 + fi * 2.1));
                }
                water += vec3(0.014, 0.075, 0.105) * shafts * smoothstep(0.17, 0.30, depth);
            }
            c = water + vec3(0.004, 0.027, 0.042) * (1.0 - smoothstep(0.0, 0.044, abs(gap)));
        }
        if (surfContrast > 0.0) {
            // Fast 5-tap prebaked-gradient liquid-mirror ocean surface (runs inside half-res bgFbo at 15 Hz).
            float h = surfHVal;
            float fine = 1.0 - smoothstep(0.018, 0.086, surfFootprint);
            const vec3 weights = vec3(0.54, 0.32, 0.14);
            vec3 waves;
            vec2 gradH;
            reefWavesFast(surfSp, t, fine, waves, gradH);
            float waveH = dot(waves, weights);
            vec3 wN = normalize(vec3(-gradH.x * 2.4, -1.0, -gradH.y * 1.9));
            vec3 viewDir = normalize(vec3((q.x - 0.5) * 1.25, -max(0.08, h * 2.8), 1.0));
            vec3 refl = reflect(viewDir, wN);

            float reefPattern = texNoise(surfSp * vec2(1.1, 0.85) + refl.xz * 1.9 + vec2(2.4, 5.1));
            float coralPatch = texNoise(surfSp * vec2(2.4, 1.6) - refl.xz * 2.1 + vec2(-6.1, 3.3));
            vec3 deepTrough = vec3(0.004, 0.024, 0.044);
            vec3 tealShadow = vec3(0.008, 0.062, 0.094);
            vec3 warmBronze = vec3(0.095, 0.052, 0.024);
            vec3 copperCoral = vec3(0.165, 0.074, 0.032);
            vec3 tirCol = mix(deepTrough, tealShadow, smoothstep(0.18, 0.52, waveH));
            tirCol = mix(tirCol, warmBronze, smoothstep(0.34, 0.72, reefPattern) * (0.45 + 0.55 * smoothstep(0.25, 0.75, waves.x)));
            tirCol = mix(tirCol, copperCoral, smoothstep(0.48, 0.82, coralPatch) * smoothstep(0.35, 0.80, waveH) * 0.85);

            float tiltUp = dot(-wN, normalize(vec3(0.10, 1.0, -0.32)));
            float skyBreak = smoothstep(0.64, 0.94, tiltUp + h * 0.65);
            vec3 skyCol = mix(vec3(0.018, 0.145, 0.225), vec3(0.14, 0.34, 0.42), smoothstep(0.68, 0.95, skyBreak));
            vec3 surfCol = mix(tirCol, skyCol, skyBreak * 0.72);
            if (fine > 0.0) {
                float spec = pow(max(0.0, dot(refl, normalize(vec3(0.08, -0.52, 0.84)))), 28.0);
                float brightSpark = pow(max(0.0, dot(-wN, normalize(vec3(-0.14, 0.95, -0.26)))), 36.0);
                surfCol += vec3(0.14, 0.22, 0.24) * spec * 0.78 * fine;
                surfCol += vec3(0.42, 0.54, 0.58) * brightSpark * smoothstep(0.02, 0.16, h) * 0.85 * fine;
            }
            c = mix(c, surfCol, surfContrast);
        }
        vec2 dv = (vUV - vec2(0.5, 0.48)) * vec2(1.02, 1.06);
        float reefVig = clamp(1.0 - dot(dv, dv) * 0.48, 0.52, 1.0);
        outColor = vec4(c * reefVig, 1.0);
        return;
    }
    outColor = vec4(0.002, 0.012, 0.024, 1.0);
}
)GLSL";

inline constexpr const char *kWorldVert = R"GLSL(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPosition;
layout(location = 1) in vec2 aTexcoord;
layout(location = 2) in vec4 aColor;
uniform vec4 uScreen;
uniform vec4 uCamera;
uniform float uLayer;
out vec2 vUV;
out vec4 vTint;
out vec3 vPlume;
void main() {
    vec2 screenUV = aPosition / uScreen.xy;
    gl_Position = vec4(screenUV.x * 2.0 - 1.0, 1.0 - screenUV.y * 2.0, 0.0, 1.0);
    vUV = aTexcoord;
    vTint = aColor;
    vPlume = vec3(uCamera.xy + (screenUV - 0.5) * uCamera.zw, uLayer);
}
)GLSL";

// Specialized, low-register mediump fragment shader for Mangrove Roots (Biome 7).
inline constexpr const char *kWorldMangroveFrag = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 vUV;
in vec4 vTint;
in highp vec3 vPlume;
out vec4 outColor;

uniform highp vec4 uScreen;
uniform vec4 uSettings;
uniform vec4 uBiome;
uniform highp vec2 uInvScene;
uniform sampler2D uBackground;
uniform sampler2D uNoiseField;

float nTex(highp vec2 q) {
    return texture(uNoiseField, q * (1.0 / 16.0)).r;
}
float canopyLight(highp vec2 world) {
    vec2 q = world / vec2(max(1.0, uSettings.w), 1125.0);
    highp float t = uScreen.z;
    float sun = uBiome.z + 0.09 + 0.009 * sin(0.61 * t);
    float path = q.x - sun + 0.28 * q.y;
    float angle = path / (0.39 + q.y);
    float n = 0.55 + 0.45 * sin(angle * 22.0 + 0.25 * sin(0.86 * t) + t * 0.22);
    return (n * n) * exp(-angle * angle * 14.0) * (0.75 + 0.25 * cos(t * 0.0295));
}

void main() {
    // Snook flank.
    if (vTint.a >= 0.0 && vUV.x > 1.5 && vUV.x < 2.5 && vUV.y > 46.0 && vUV.y < 50.0) {
        float s = (vUV.x - 1.6) * (239.0 / 0.8);
        float y = (vUV.y - 48.0) * 40.0;
        float back = y + 1.5 + 2.2 * sin(s * 0.014);
        float flank = smoothstep(53.0, 71.0, s);
        float stripe = 1.0 - smoothstep(0.6, 1.8, abs(back));
        float mottling = nTex(vec2(0.061 * s, 0.13 * y));
        float shade = nTex(vPlume.xy * 0.022 + vec2(0.19, -0.12) * uScreen.z);
        vec3 skin = vTint.rgb * (0.58 + 0.65 * mottling) * (0.45 + 1.08 * shade);
        skin *= 1.0 - 0.86 * flank * stripe;
        skin += vTint.rgb * vec3(0.87, 0.95, 0.72) * flank * exp(-1.2 * abs(back + 2.2));
        float breath = sin(uScreen.z * 5.4);
        float gill = s - 60.0 - breath + (y + 1.0) * (y + 1.0) * 0.036 + 0.18 * y;
        float cheek = smoothstep(25.0, 40.0, s) * (1.0 - smoothstep(15.0, 23.0, abs(y - 2.0)));
        skin *= 1.0 - cheek * 0.72 * exp(-abs(gill) * 0.5);
        float jaw = y - (1.5 + 0.009 * s * s + 0.32 * breath);
        float mouth = 1.0 - smoothstep(29.0, 36.0, s);
        skin *= 1.0 - 0.90 * mouth * exp(-abs(jaw) * 1.18);
        if (vPlume.z > 1.15) {
            float d = clamp(vPlume.z - 1.20, 0.0, 1.0);
            float vis = d < 0.3 ? (0.03 + 0.69 * d) : clamp(0.32 + (d - 0.34) * 3.6, 0.0, 1.0);
            if (vis < 0.999) {
                vec3 water = texture(uBackground, gl_FragCoord.xy * uInvScene).rgb;
                skin = mix(water, skin, vec3(vis * 0.95, vis, vis * vis));
            }
        }
        outColor = vec4(skin, vTint.a);
        return;
    }

    // Prop roots & mangrove leaves (texture-backed bark/moss for 4x lower FD506 ALU).
    if (vTint.a >= 0.0 && vUV.x > 1.5 && vUV.x < 2.5) {
        float u = (vUV.x - 2.0) * 2.5;
        if (vUV.y > 55.0) {
            float bark = nTex(vec2(u * 22.0, vUV.y * 0.073));
            float moss = nTex(vPlume.xy * 0.035);
            float side = smoothstep(0.40, 0.99, abs(u));
            float rim = smoothstep(0.78, 0.99, abs(u) + 0.10 * (bark - 0.5));
            float sun = 0.28 + 1.60 * canopyLight(vPlume.xy);
            vec3 wood = vTint.rgb * mix(vec3(1.0), vec3(0.62, 1.33, 0.72), smoothstep(0.62, 0.90, moss));
            wood *= (0.34 + 0.58 * bark + side * 0.55 + rim * 1.65) * (0.38 + 0.68 * sun * sun);
            wood += vTint.rgb * smoothstep(0.62, 0.90, sun) * (0.6 + 5.5 * rim) * bark;
            if (vPlume.z > 0.005 && vPlume.z < 1.15) {
                float d = clamp(vPlume.z - 0.01, 0.0, 1.0);
                float vis = d < 0.3 ? (0.03 + 0.69 * d) : clamp(0.32 + (d - 0.34) * 3.6, 0.0, 1.0);
                if (vis < 0.999) {
                    vec3 water = texture(uBackground, gl_FragCoord.xy * uInvScene).rgb;
                    wood = mix(water, wood, vis);
                }
            }
            outColor = vec4(wood, vTint.a);
            return;
        }
        if (vUV.y < -1.5) {
            float t = -vUV.y - 2.0;
            float spots = nTex(vec2(u * 4.0, t * 21.0));
            float rib = 1.0 - smoothstep(0.02, 0.09, abs(u));
            float tone = (0.40 + 0.52 * spots + 0.22 * u + 0.46 * rib) *
                         (mix(0.78, 0.39, smoothstep(660.0, 850.0, vPlume.y)) + 2.4 * canopyLight(vPlume.xy));
            outColor = vec4(vTint.rgb * tone, vTint.a * (1.0 - smoothstep(0.82, 0.93, spots)));
            return;
        }
    }

    if (vTint.a < 0.0) {
        float d = -vTint.a - 1.0;
        float broad = nTex(vUV * 0.018);
        float fine = nTex(vUV * 0.35);
        vec3 stone = vTint.rgb * (0.55 + 0.70 * broad) * (0.65 + 0.55 * fine) * (0.12 + 0.58 * exp(-d * 0.035));
        outColor = vec4(stone, 1.0);
        return;
    }

    vec3 rgb = vTint.rgb;
    float alpha = vTint.a;
    if (vUV.x < 1.5) {
        float r = dot(vUV, vUV);
        if (r > 1.0) discard;
        alpha *= exp(-5.0 * r) * (1.0 - smoothstep(0.6, 1.0, r));
    } else if (vUV.x > 2.5) {
        float halfCore = max(vUV.x - 3.0, 0.0);
        alpha *= 1.0 - smoothstep(max(0.0, halfCore - 0.45), halfCore + 0.85, abs(vUV.y));
    }
    if (vPlume.z > 1.15) {
        float d = clamp(vPlume.z - 1.20, 0.0, 1.0);
        float vis = d < 0.3 ? (0.03 + 0.69 * d) : clamp(0.32 + (d - 0.34) * 3.6, 0.0, 1.0);
        if (vis < 0.999) {
            vec3 water = texture(uBackground, gl_FragCoord.xy * uInvScene).rgb;
            rgb = mix(water, rgb, vec3(vis * 0.95, vis, vis * vis));
        }
    }
    outColor = vec4(rgb, alpha);
}
)GLSL";

// Specialized, low-register mediump fragment shader for Kelp Forest (Biome 5).
inline constexpr const char *kWorldKelpFrag = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 vUV;
in vec4 vTint;
in highp vec3 vPlume;
out vec4 outColor;

uniform highp vec4 uScreen;
uniform vec4 uSettings;
uniform highp vec2 uInvScene;
uniform sampler2D uBackground;
uniform sampler2D uNoiseField;

float nTex(highp vec2 q) {
    return texture(uNoiseField, q * (1.0 / 16.0)).r;
}

void main() {
    // Passing turtle.
    if (vTint.a >= 0.0 && vUV.x > 1.5 && vUV.x < 2.5 && vUV.y > 256.0) {
        vec2 q = vPlume.xy / vec2(max(1.0, uSettings.w), 1125.0);
        vec4 bg = texture(uBackground, gl_FragCoord.xy * uInvScene);
        float sun = bg.a;
        float depth = 0.5 + (vUV.y - 1024.0) / 1100.0;
        vec3 transmission = exp(-vec3(4.2, 2.7, 3.5) * max(0.0, 0.55 - depth));
        float haze = mix(0.58, 0.19, smoothstep(0.15, 0.38, depth));
        vec3 light = vec3(0.56, 0.42, 0.22) * (1.5 - q.y) + vec3(2.7, 2.3, 1.2) * sun / (1.0 + 3.0 * sun);
        outColor = vec4(mix(haze * bg.rgb, vTint.rgb * light, transmission), 1.0);
        return;
    }

    // Mossy kelp bed substrate (texture-backed, zero 3x3 Voronoi loop!).
    if (vTint.a < 0.0) {
        bool distant = vTint.a <= -600.0;
        float d = -vTint.a - (distant ? 600.0 : 1.0);
        float broad = nTex(vUV * 0.020);
        float fine = nTex(vUV * 0.26);
        float exposure = exp(-d * 0.026);
        vec3 rock = vTint.rgb * (0.48 + 0.72 * broad) * (0.62 + 0.58 * fine) * (0.14 + 0.58 * exposure);
        float moss = nTex(vUV * 0.038) + 0.35 * fine;
        rock += mix(vec3(0.003, 0.011, 0.012), vec3(0.045, 0.041, 0.009), smoothstep(0.53, 0.96, moss)) *
                exp(-0.029 * d);
        if (distant)
            rock = mix(rock, vec3(0.0008, 0.015, 0.018), 0.72);
        outColor = vec4(rock, 1.0);
        return;
    }

    // Kelp leaf blades (no discard so Adreno early-Z/tile-skip stays active).
    if (vUV.x > 1.5 && vUV.x < 2.5 && vUV.y < 1.5) {
        float u = (vUV.x - 1.6) * 1.25, v = vUV.y;
        float fold = sin(31.0 * u + v * 2.2 + uScreen.z * 0.75);
        float edge = 0.88 + 0.075 * fold;
        float alpha = 1.0 - smoothstep(edge - 0.12, edge + 0.05, abs(v));
        float midrib = 1.0 - smoothstep(0.01, 0.11, abs(v));
        float rim = smoothstep(0.64, 0.94, abs(v));
        vec3 leaf = vTint.rgb * (0.84 + 0.29 * fold + 0.18 * v + 0.29 * midrib);
        leaf += vTint.rgb * vec3(1.2, 1.05, 0.61) * rim * 0.68;
        outColor = vec4(leaf, vTint.a * alpha);
        return;
    }

    float alpha = vTint.a;
    if (vUV.x < 1.5) {
        float r = dot(vUV, vUV);
        if (r > 1.0) discard;
        alpha *= exp(-5.0 * r) * (1.0 - smoothstep(0.6, 1.0, r));
    } else if (vUV.x > 2.5) {
        float halfCore = max(vUV.x - 3.0, 0.0);
        alpha *= 1.0 - smoothstep(max(0.0, halfCore - 0.45), halfCore + 0.85, abs(vUV.y));
    }
    outColor = vec4(vTint.rgb, alpha);
}
)GLSL";

// Specialized, low-register mediump fragment shader for Sunlit Reef (Biome 4).
inline constexpr const char *kWorldReefFrag = R"GLSL(#version 300 es
precision mediump float;
in highp vec2 vUV;
in vec4 vTint;
in highp vec3 vPlume;
out vec4 outColor;

uniform highp vec4 uScreen;
uniform sampler2D uNoiseField;
uniform sampler2D uCausticTex;
uniform sampler2D uRockGeo;
uniform sampler2D uRockNorm;
uniform sampler2D uRockMat;
uniform sampler2D uRockBg;

float reefCaustics(highp vec2 xz, highp float t) {
    float c1 = texture(uCausticTex, xz * 0.0042 + vec2(t * 0.032, -t * 0.022)).r;
    float c2 = texture(uCausticTex, xz * 0.0056 + vec2(-t * 0.026, t * 0.029)).r;
    return clamp((c1 + c2) * 0.65, 0.0, 1.0);
}
vec4 shadeReefFromGBuffer(highp vec2 world, bool bgPass) {
    ivec2 px = ivec2(gl_FragCoord.xy);
    highp float time = uScreen.z;
    if (bgPass) {
        vec4 bg = texelFetch(uRockBg, px, 0);
        if (bg.a <= 0.001) return vec4(0.0);
        float cm = max(0.0, (bg.a - 0.01) / 0.99);
        float caust = reefCaustics(vec2(world.x, 220.0 + world.y * 0.22), time);
        return vec4(bg.rgb + vec3(0.20, 0.34, 0.28) * caust * cm * 0.35, 1.0);
    }
    vec4 geo = texelFetch(uRockGeo, px, 0);
    if (geo.a < 0.5) return vec4(0.0);
    float ao = texelFetch(uRockNorm, px, 0).a;
    vec4 mat = texelFetch(uRockMat, px, 0);
    vec3 hitPos = geo.rgb;
    vec3 col = mat.rgb;
    float caust = reefCaustics(hitPos.xz + vec2(hitPos.y * 0.18, 0.0), time);
    col += vec3(0.18, 0.28, 0.20) * caust * mat.a * 0.54;
    col = mix(vec3(0.003, 0.011, 0.022), col, 0.26 + 0.74 * ao);
    col *= mix(vec3(0.88, 0.92, 0.95), vec3(0.24, 0.30, 0.36), smoothstep(810.0, 1125.0, world.y));
    float path = smoothstep(12.0, 215.0, hitPos.z);
    col *= exp(-vec3(1.05, 0.38, 0.21) * path);
    col = mix(col, vec3(0.004, 0.078, 0.172), 0.68 * path);
    return vec4(col, 1.0);
}

void main() {
    vec3 rgb = vTint.rgb;
    float alpha = vTint.a;

    if (alpha < 0.0) {
        float code = -alpha;
        if (code < 535.0) {
            if (code > 529.0) {
                vec4 rock = shadeReefFromGBuffer(vPlume.xy, false);
                if (rock.a == 0.0) discard;
                float ridges = texture(uNoiseField, vPlume.xy * vec2(0.0054, 0.0075)).r;
                float lip = vUV.y + 0.40 - 0.43 * vUV.x * vUV.x + (ridges - 0.5) * 0.95;
                float radius = length(vUV);
                float cover = smoothstep(-0.06, 0.08, lip) * (1.0 - smoothstep(0.53, 0.99, radius));
                float crust = 1.0 - smoothstep(0.04, 0.44, abs(lip - 0.08));
                vec3 foot = rock.rgb * (0.46 + 0.54 * smoothstep(0.06, 0.83, radius));
                foot += crust * (rgb * 0.15 + vec3(0.022, 0.020, 0.013)) * (0.3 + 1.8 * ridges);
                outColor = vec4(foot, cover);
                return;
            }
            vec4 rf = shadeReefFromGBuffer(vUV, code < 522.5);
            if (rf.a < 0.004) discard;
            outColor = rf;
            return;
        }
        // Coral branches (single caustic + pore lookup for Adreno 506 throughput).
        alpha = clamp(-540.0 - alpha, 0.0, 1.0);
        float light = texture(uCausticTex, vPlume.xy * 0.0046 + vec2(uScreen.z * 0.030, -uScreen.z * 0.022)).r;
        float pores = texture(uNoiseField, vPlume.xy * 0.026).r;
        rgb *= 0.58 + 0.52 * pores + 0.58 * light;
        if (vUV.x > 3.0) {
            float radius = vUV.x - 3.0;
            float side = clamp(vUV.y / max(radius, 0.5), -1.0, 1.0);
            float diffuse = sqrt(max(0.0, 1.0 - side * side));
            rgb *= mix(1.0, 0.35 + 0.72 * diffuse, smoothstep(0.45, 1.45, radius));
        }
    }

    if (vUV.x < 1.5) {
        float r = dot(vUV, vUV);
        if (r > 1.0) discard;
        alpha *= exp(-5.0 * r) * (1.0 - smoothstep(0.6, 1.0, r));
    } else if (vUV.x > 2.5) {
        float halfCore = max(vUV.x - 3.0, 0.0);
        alpha *= 1.0 - smoothstep(max(0.0, halfCore - 0.45), halfCore + 0.85, abs(vUV.y));
    }
    outColor = vec4(rgb, alpha);
}
)GLSL";

inline constexpr const char *kReefBakeFrag = R"GLSL(#version 300 es
precision highp float;
precision highp int;
in vec2 vUV;
layout(location = 0) out vec4 outRockGeo;
layout(location = 1) out vec4 outRockNorm;
layout(location = 2) out vec4 outRockMat;
layout(location = 3) out vec4 outRockBg;

uniform vec4 uCamera;   // cx, cy, viewW, viewH
uniform vec4 uDims;     // sceneW, sceneH, worldW, quality
uniform vec4 uBiome;    // 4, seed, 0, 0

const mat2 rotOct = mat2(0.80, 0.60, -0.60, 0.80);

float hash2(vec2 q) {
    q = fract(q * vec2(0.1031, 0.11369));
    q += dot(q, q.yx + 19.19);
    return fract(q.x * q.y);
}
float vnoise2(vec2 q) {
    vec2 i = floor(q), f = fract(q);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1.0, 0.0)), u.x),
               mix(hash2(i + vec2(0.0, 1.0)), hash2(i + vec2(1.0, 1.0)), u.x), u.y);
}
float hash3(vec3 q) {
    q = fract(q * vec3(0.1031, 0.1030, 0.0973));
    q += dot(q, q.yxz + 33.33);
    return fract((q.x + q.y) * q.z);
}
float noise3(vec3 x) {
    vec3 i = floor(x), f = fract(x);
    vec3 u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0);
    return mix(
        mix(mix(hash3(i + vec3(0.0, 0.0, 0.0)), hash3(i + vec3(1.0, 0.0, 0.0)), u.x),
            mix(hash3(i + vec3(0.0, 1.0, 0.0)), hash3(i + vec3(1.0, 1.0, 0.0)), u.x), u.y),
        mix(mix(hash3(i + vec3(0.0, 0.0, 1.0)), hash3(i + vec3(1.0, 0.0, 1.0)), u.x),
            mix(hash3(i + vec3(0.0, 1.0, 1.0)), hash3(i + vec3(1.0, 1.0, 1.0)), u.x), u.y),
        u.z);
}
float fbm2(vec2 q) {
    float v = 0.64 * vnoise2(q);
    q = rotOct * q * 2.03 + vec2(17.1, 9.3);
    return v + 0.36 * vnoise2(q);
}
float fbm3(vec2 q) {
    float v = 0.0, a = 0.56;
    for (int i = 0; i < 3; ++i) {
        v += a * vnoise2(q);
        q = rotOct * q * 2.03 + vec2(17.1, 9.3);
        a *= 0.48;
    }
    return v;
}
float ridged2(vec2 q) {
    float n0 = 1.0 - abs(vnoise2(q) * 2.0 - 1.0);
    vec2 q1 = rotOct * q * 2.12 + vec2(13.7, -7.3);
    float n1 = 1.0 - abs(vnoise2(q1) * 2.0 - 1.0);
    return n0 * n0 * 0.65 + n1 * n1 * 0.35;
}
float smaxG(float a, float b, float k) {
    float h = clamp(0.5 - 0.5 * (b - a) / k, 0.0, 1.0);
    return mix(b, a, h) + k * h * (1.0 - h);
}
float reefFloorY(float x, float W) {
    float u = clamp(x / max(1.0, W), 0.0, 1.0);
    float flankRise = 84.0 * pow(abs(u * 2.0 - 1.0), 2.2);
    float mounds = 32.0 * sin(u * 11.4 + 0.6) + 20.0 * cos(u * 21.3 - 0.9) + 11.0 * sin(u * 37.5 + 1.4);
    return clamp(945.0 - flankRise - mounds, 750.0, 1035.0);
}
vec3 reefCells3(vec3 q) {
    vec3 i = floor(q), f = fract(q);
    float d1 = 8.0, d2 = 8.0;
    vec3 bestC = i;
    for (int z = -1; z <= 1; ++z)
        for (int y = -1; y <= 1; ++y)
            for (int x = -1; x <= 1; ++x) {
                vec3 o = vec3(float(x), float(y), float(z));
                vec3 c = i + o;
                vec3 jitter = vec3(hash3(c), hash3(c + vec3(17.0, 31.0, 53.0)), hash3(c + vec3(41.0, 11.0, 79.0)));
                vec3 p = o + 0.16 + 0.68 * jitter - f;
                float d = dot(p, p);
                if (d < d1) { d2 = d1; d1 = d; bestC = c; }
                else if (d < d2) { d2 = d; }
            }
    return vec3(sqrt(d1), sqrt(d2), hash3(bestC + vec3(91.0, 23.0, 67.0)));
}
float sdReefFgMacro(vec3 q, float W, float seed) {
    float rf = reefFloorY(q.x, W);
    float slopeY = rf - q.z * 0.52 + 1.25 * smaxG(-q.z - 8.0, 0.0, 32.0);
    vec3 sp = q + vec3(seed * 3.7, 0.0, seed * 2.3);
    float bommie = fbm2(sp.xz * 0.0105) * 44.0 + ridged2(sp.xz * 0.018) * 18.0;
    return smaxG(slopeY - q.y + bommie - 28.0, q.z - 190.0, 28.0) * 0.66;
}
float sdReefFg(vec3 q, float W, float seed) {
    float d = sdReefFgMacro(q, W, seed);
    if (d > 38.0) return d - 24.0;
    vec3 sp = q + vec3(seed * 3.7, 0.0, seed * 2.3);
    sp.y = mix(sp.y, 825.0, 0.68 + 0.32 * smoothstep(76.0, 140.0, q.z)) - min(q.z, 0.0);
    float w = (noise3(sp * 0.008) - 0.5) * 32.0;
    vec3 qp = sp + vec3(w, -w * 0.35, w * 0.6);
    vec3 macroCells = reefCells3(qp * vec3(0.0075, 0.0095, 0.0075));
    float bommie = (1.0 - smoothstep(0.12, 0.85, macroCells.x)) * 26.0;
    float lobe = 0.0;
    if (d < 16.0) {
        vec3 lobeCells = reefCells3(qp * vec3(0.0185, 0.022, 0.0185));
        lobe = (1.0 - smoothstep(0.16, 0.76, lobeCells.x)) * 11.0 * smoothstep(0.04, 0.22, lobeCells.y - lobeCells.x);
    }
    return d - (bommie + lobe - 16.0);
}
float sdReefBg(vec3 q, float W, float seed) {
    float u = clamp(q.x / max(1.0, W), 0.0, 1.0);
    float zDepth = max(0.0, q.z - 140.0);
    float horizonY = max(905.0 - zDepth * 0.58 - 26.0 * pow(abs(u * 2.0 - 1.0), 1.8), 650.0);
    vec3 sp = q + vec3(seed * 5.1, 0.0, seed * 4.3);
    float ridges = fbm2(sp.xz * 0.0088) * 52.0 + ridged2(sp.xz * 0.020) * 22.0;
    float d = (horizonY - q.y - (ridges - 34.0)) * 0.74;
    return max(d, max(135.0 - q.z, q.z - 540.0));
}
float coralMicroAxis(vec2 u, bool isY, float colonyId) {
    if (colonyId < 0.34) {
        if (isY) {
            vec2 wY = vec2(fbm2(u * 0.034), fbm2(u * 0.034 + vec2(7.3, -4.1))) * 16.0;
            return 0.5 + 0.5 * sin((u.x + wY.x) * 0.26 + sin((u.y + wY.y) * 0.22) * 1.7);
        }
        return 0.5 + 0.5 * sin(u.y * 0.22 + fbm2(u * 0.036) * 5.2);
    } else if (colonyId < 0.70) {
        return ridged2(u * (isY ? 0.065 : 0.058)) * 0.64 + fbm3(u * 0.041) * 0.36;
    } else {
        return fbm3(u * 0.034) * 0.72 - smoothstep(0.62, 0.88, ridged2(u * 0.046)) * 0.28;
    }
}
vec3 reefNormal(vec3 q, float W, float seed, bool bgPass, float colonyId, out float relief) {
    const vec2 e = vec2(2.0, -2.0);
    if (bgPass) {
        vec3 nBase = normalize(
            e.xyy * sdReefBg(q + e.xyy, W, seed) +
            e.yyx * sdReefBg(q + e.yyx, W, seed) +
            e.yxy * sdReefBg(q + e.yxy, W, seed) +
            e.xxx * sdReefBg(q + e.xxx, W, seed));
        relief = fbm2(q.xz * 0.028);
        return nBase;
    }
    vec3 nBase = normalize(
        e.xyy * sdReefFg(q + e.xyy, W, seed) +
        e.yyx * sdReefFg(q + e.yyx, W, seed) +
        e.yxy * sdReefFg(q + e.yxy, W, seed) +
        e.xxx * sdReefFg(q + e.xxx, W, seed));
    const float fe = 1.8;
    vec3 sp = q + vec3(seed * 3.7, seed * 1.9, seed * 2.3);
    vec3 n2 = nBase * nBase;
    vec3 tw = n2 * n2;
    tw /= (tw.x + tw.y + tw.z + 1e-4);
    float hX0 = tw.x > 1e-4 ? coralMicroAxis(sp.zy, false, colonyId) : 0.0;
    float hY0 = tw.y > 1e-4 ? coralMicroAxis(sp.xz, true, colonyId) : 0.0;
    float hZ0 = tw.z > 1e-4 ? coralMicroAxis(sp.xy, false, colonyId) : 0.0;
    float h0 = hX0 * tw.x + hY0 * tw.y + hZ0 * tw.z;
    relief = h0;
    float hx = hX0 * tw.x +
               (tw.y > 1e-4 ? coralMicroAxis(sp.xz + vec2(fe, 0.0), true, colonyId) * tw.y : 0.0) +
               (tw.z > 1e-4 ? coralMicroAxis(sp.xy + vec2(fe, 0.0), false, colonyId) * tw.z : 0.0);
    float hy = (tw.x > 1e-4 ? coralMicroAxis(sp.zy + vec2(0.0, fe), false, colonyId) * tw.x : 0.0) +
               hY0 * tw.y +
               (tw.z > 1e-4 ? coralMicroAxis(sp.xy + vec2(0.0, fe), false, colonyId) * tw.z : 0.0);
    float hz = (tw.x > 1e-4 ? coralMicroAxis(sp.zy + vec2(fe, 0.0), false, colonyId) * tw.x : 0.0) +
               (tw.y > 1e-4 ? coralMicroAxis(sp.xz + vec2(0.0, fe), true, colonyId) * tw.y : 0.0) +
               hZ0 * tw.z;
    vec3 grad = vec3(hx - h0, hy - h0, hz - h0) / fe;
    grad -= nBase * dot(grad, nBase);
    return normalize(nBase - grad * 2.8);
}
float reefVolAO(vec3 pos, vec3 n, float W, float seed) {
    vec3 upRef = abs(n.y) < 0.9 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
    vec3 t1 = normalize(cross(upRef, n));
    vec3 dirs[3];
    dirs[0] = n;
    dirs[1] = normalize(n * 0.72 + t1 * 0.69);
    dirs[2] = normalize(n * 0.72 - t1 * 0.69);
    float radii[3] = float[3](10.0, 26.0, 54.0);
    float occ = 0.0, wSum = 0.0;
    for (int dI = 0; dI < 3; ++dI) {
        float wDir = dI == 0 ? 1.2 : 0.85;
        for (int rI = 0; rI < 3; ++rI) {
            float dist = radii[rI];
            float d = sdReefFgMacro(pos + dirs[dI] * dist, W, seed);
            float w = wDir * (rI == 0 ? 1.0 : (rI == 1 ? 0.60 : 0.32));
            occ += clamp((dist - d) / dist, 0.0, 1.0) * w;
            wSum += w;
        }
    }
    return clamp(1.0 - (occ / max(wSum, 1e-4)) * 1.38, 0.04, 1.0);
}
vec3 reefColonyAlbedo(float id, float relief, float upFace, float varN) {
    vec3 col;
    if (id < 0.24) col = mix(vec3(0.135, 0.072, 0.024), vec3(0.215, 0.122, 0.042), varN);
    else if (id < 0.44) col = mix(vec3(0.155, 0.032, 0.058), vec3(0.245, 0.062, 0.092), varN);
    else if (id < 0.64) col = mix(vec3(0.175, 0.068, 0.026), vec3(0.245, 0.102, 0.040), varN);
    else if (id < 0.80) col = mix(vec3(0.085, 0.064, 0.036), vec3(0.145, 0.112, 0.054), varN);
    else if (id < 0.91) col = mix(vec3(0.105, 0.042, 0.085), vec3(0.165, 0.068, 0.118), varN);
    else col = vec3(0.135, 0.130, 0.118);
    col *= (0.52 + 0.78 * relief);
    col = mix(col, col * vec3(1.28, 1.18, 1.04) + vec3(0.018, 0.014, 0.008), upFace * smoothstep(0.52, 0.94, relief) * 0.45);
    return col;
}
bool traceReef(vec2 world, bool bgPass) {
    float W = max(1.0, uDims.z);
    float seed = uBiome.y;
    if (world.y < 595.0) return false;
    vec3 camPos = vec3(W * 0.50, 500.0, -1580.0);
    vec3 rd = normalize(vec3(world.x - camPos.x, world.y - camPos.y, 1580.0));
    float zStart = bgPass ? 132.0 : -max(12.0, (world.y - 650.0) * 0.54);
    float zEnd = bgPass ? 545.0 : 218.0;
    float tStart = (zStart - camPos.z) / rd.z;
    float tEnd = (zEnd - camPos.z) / rd.z;
    float t = tStart, lastT = t, lastD = 0.0;
    bool hit = false;
    int maxSteps = bgPass ? 18 : 22;
    float stepMul = bgPass ? 0.92 : 0.84;
    float hitEps = bgPass ? 2.2 : 1.35;
    for (int i = 0; i < maxSteps; ++i) {
        vec3 pos = camPos + rd * t;
        float d = bgPass ? sdReefBg(pos, W, seed) : sdReefFg(pos, W, seed);
        if (d < hitEps) {
            if (!bgPass && i > 0 && d < 0.0)
                t = mix(lastT, t, lastD / (lastD - d));
            hit = true;
            break;
        }
        lastT = t;
        lastD = d;
        float advance = !bgPass && pos.z < 0.0 ? min(d * 0.52, -pos.z + 4.0) : d * stepMul;
        t += max(advance, 2.0);
        if (t > tEnd) break;
    }
    if (!hit) return false;
    vec3 hitPos = camPos + rd * t;
    vec3 sp = hitPos + vec3(seed * 3.7, 0.0, seed * 2.3);
    float warp = (noise3(sp * 0.008) - 0.5) * 32.0;
    vec3 qp = sp + vec3(warp, -warp * 0.35, warp * 0.6);
    vec3 macroCells = reefCells3(qp * vec3(0.0065, 0.0085, 0.0065));
    vec3 lobeCells = reefCells3(qp * vec3(0.0185, 0.022, 0.0185));
    float colId = macroCells.z;
    float macroCleft = smoothstep(0.03, 0.20, macroCells.y - macroCells.x);
    float lobeCleft = smoothstep(0.02, 0.16, lobeCells.y - lobeCells.x);
    float varN = fbm2(qp.xz * 0.018);
    float relief = 0.5;
    vec3 n = reefNormal(hitPos, W, seed, bgPass, colId, relief);
    vec3 sunDir = normalize(vec3(0.18, -0.94, -0.26));
    float ndl = max(dot(n, sunDir), 0.0);
    float upFace = smoothstep(-0.12, 0.80, -n.y);
    float ao = bgPass ? clamp(0.32 + 0.68 * upFace, 0.18, 1.0) : reefVolAO(hitPos, n, W, seed);
    ao *= (0.62 + 0.38 * macroCleft) * (0.76 + 0.24 * lobeCleft);
    vec3 albedo = reefColonyAlbedo(colId, relief, upFace, varN);
    albedo = mix(vec3(0.096, 0.079, 0.062) * (0.55 + 0.7 * varN), albedo, macroCleft);
    if (bgPass)
        albedo = mix(albedo * vec3(0.45, 0.82, 0.96), vec3(0.014, 0.062, 0.094), 0.55);
    vec3 col = albedo * (vec3(0.024, 0.115, 0.185) * (0.20 + 0.80 * ao) +
                         vec3(0.92, 0.84, 0.68) * pow(ndl, 1.15) * (0.18 + 0.82 * ao) * 1.05);
    vec3 Hsun = normalize(sunDir - rd);
    float spec = pow(max(dot(n, Hsun), 0.0), 26.0) * ao * upFace;
    col += vec3(0.12, 0.18, 0.16) * spec * (bgPass ? 0.16 : 0.34);
    float caustMask = upFace * (0.24 + 0.76 * ao) * (1.0 - smoothstep(55.0, 200.0, hitPos.z));
    if (bgPass) {
        float distN = clamp((hitPos.z - 135.0) / 320.0, 0.0, 1.0);
        vec3 reefFog = mix(vec3(0.004, 0.078, 0.172), vec3(0.005, 0.092, 0.198), distN);
        float fogAmt = clamp(0.34 + distN * 0.62, 0.34, 0.95);
        col = mix(col, reefFog, fogAmt);
        float bgCaust = upFace * (1.0 - fogAmt) * 0.75;
        outRockBg = vec4(col, 0.01 + clamp(bgCaust, 0.0, 1.0) * 0.99);
    } else {
        vec2 stone = qp.xy + qp.z * vec2(0.43, -0.68);
        float grain = ridged2(stone * 0.125);
        float crust = smoothstep(0.48, 0.76, 0.55 * vnoise2(stone * 0.058) + 0.45 * grain);
        col = col * (0.80 + 0.60 * grain) + albedo * (0.035 + 0.10 * ao);
        col += mix(vec3(0.028, 0.012, 0.012), vec3(0.082, 0.085, 0.054), upFace) * crust * (0.42 + 0.58 * ao);
        outRockGeo = vec4(hitPos, 1.0);
        outRockNorm = vec4(n, ao);
        outRockMat = vec4(col, clamp(caustMask, 0.0, 1.0));
    }
    return true;
}

void main() {
    outRockGeo = vec4(0.0);
    outRockNorm = vec4(0.0);
    outRockMat = vec4(0.0);
    outRockBg = vec4(0.0);
    vec2 world = uCamera.xy + (vUV - 0.5) * uCamera.zw;
    if (!traceReef(world, false))
        traceReef(world, true);
}
)GLSL";

inline constexpr const char *kShoalVert = R"GLSL(#version 300 es
precision highp float;
precision highp int;
layout(location = 0) in vec4 aPosSizeModel;
layout(location = 1) in vec4 aPose;
layout(location = 2) in vec4 aTint;
uniform vec4 uCamera;
out vec3 vSkin;
out vec3 vNormal;
flat out vec4 vPigment;
flat out int vReef;

const vec3 stations[9] = vec3[](
    vec3(-0.363, 0.011, 0.008), vec3(-0.29, 0.022, 0.014), vec3(-0.18, 0.048, 0.026),
    vec3(-0.03, 0.073, 0.041), vec3(0.13, 0.082, 0.046), vec3(0.254, 0.068, 0.041),
    vec3(0.344, 0.046, 0.031), vec3(0.40, 0.022, 0.016), vec3(0.432, 0.0, 0.0));
const vec2 fins[12] = vec2[](
    vec2(-0.331, 0.006), vec2(-0.562, 0.109), vec2(-0.441, 0.0),
    vec2(-0.331, -0.006), vec2(-0.562, -0.109), vec2(-0.441, 0.0),
    vec2(0.071, -0.065), vec2(-0.052, -0.132), vec2(-0.07, -0.057),
    vec2(-0.125, 0.043), vec2(-0.23, 0.073), vec2(-0.244, 0.025));

void swimmingFish(float beat, float amplitude, out vec3 xyz, out vec3 n, out vec3 skin) {
    int i = gl_VertexID;
    if (i >= 72) {
        xyz = vec3(fins[i - 72], 0.0);
        skin = vec3(xyz.xy, 2.0);
        n = vec3(0.0, 0.0, 1.0);
    } else {
        int k = i / 8;
        vec3 station = stations[k];
        float angle = float(i % 8) * 0.785398163;
        vec2 ramp = vec2(cos(angle), sin(angle));
        xyz = vec3(station.x, station.yz * ramp);
        skin = vec3(xyz.xy, ramp.x);
        vec3 slope = stations[min(k + 1, 8)] - stations[max(k - 1, 0)];
        n = vec3(-slope.y / slope.x, ramp.x, 1.65 * ramp.y);
    }
    float flex = max(0.29 - xyz.x, 0.0);
    float phase = beat + 6.0 * xyz.x;
    xyz.z += amplitude * flex * flex * sin(phase);
    n.x -= n.z * amplitude * flex * (6.0 * flex * cos(phase) - 2.0 * sin(phase));
}

void main() {
    vReef = int(aPosSizeModel.w == 1.0);
    float yaw = aPose.x, pitch = aPose.y, drive = aPose.z, beat = aPose.w;
    vec3 xyz, n;
    swimmingFish(beat, (0.032 + 0.12 * drive) * (vReef == 1 ? 1.4 : 1.0), xyz, n, vSkin);
    vec3 shape = vReef == 1 ? vec3(1.0, 1.65, 1.6) : vec3(1.0);
    xyz *= shape;
    vSkin.y *= shape.y;
    n /= shape;
    vec3 forward = vec3(cos(pitch) * cos(yaw), sin(pitch) * cos(yaw), sin(yaw));
    vec3 down = vec3(-sin(pitch), cos(pitch), 0.0);
    vec3 flank = cross(forward, down);
    float bank = 0.32 * sin(yaw) + (0.085 + 0.13 * drive) * sin(beat);
    mat3 frame = mat3(forward, down * cos(bank) + flank * sin(bank), flank * cos(bank) - down * sin(bank));
    vNormal = frame * n;
    vPigment = aTint;
    vec2 world = aPosSizeModel.xy + (frame * xyz).xy * aPosSizeModel.z;
    vec2 ndc = 2.0 * (world - uCamera.xy) / uCamera.zw;
    gl_Position = vec4(ndc.x, -ndc.y, 0.0, 1.0);
}
)GLSL";

inline constexpr const char *kShoalFrag = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
in vec3 vSkin;
in vec3 vNormal;
flat in vec4 vPigment;
flat in int vReef;
out vec4 outColor;
void main() {
    vec3 tint = vPigment.rgb;
    float light = max(max(tint.r, tint.g), tint.b);
    if (vSkin.z > 1.5) {
        outColor = vec4(tint * (vReef == 1 ? 0.63 : 0.35), vPigment.a * 0.84);
        return;
    }
    vec3 n = normalize(vNormal);
    vec3 sun = normalize(vec3(-0.24, -1.0, 0.17));
    float diffuse = max(0.0, dot(n, sun));
    float r = max(0.0, dot(n, normalize(sun + vec3(0.0, 0.0, 1.0))));
    float r4 = r * r; r4 *= r4;
    float glint = r4 * r4 * r4 + 0.25 * r4;
    float y = vSkin.z;
    vec3 c;
    if (vReef == 1) {
        c = tint * (0.85 - 0.36 * abs(y)) * (0.94 + 0.51 * diffuse);
        c += light * (vec3(0.55, 0.25, 0.13) * smoothstep(0.1, 0.92, y) + 0.16 * glint);
    } else {
        vec3 back = light * vec3(0.002, 0.048, 0.095);
        float stripe = 1.0 - smoothstep(0.025, 0.17, abs(y + 0.16));
        c = mix(back, tint * vec3(0.42, 0.70, 0.86), smoothstep(-0.75, -0.05, y));
        c += light * stripe * vec3(0.27, 0.39, 0.43);
        c *= 0.64 + diffuse;
        c += light * vec3(1.65, 2.3, 2.6) * glint;
    }
    float d = length(vSkin.xy - vec2(0.332, -0.012));
    c *= 1.0 - 0.95 * (1.0 - smoothstep(0.011, 0.022, d));
    outColor = vec4(c, vPigment.a);
}
)GLSL";

inline constexpr const char *kCompositeFrag = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
in vec2 vUV;
out vec4 outColor;

uniform highp vec4 uScreen;   // w, h, time, fade
uniform highp vec4 uCamera;   // cx, cy, viewW, viewH
uniform vec4 uSettings;       // waterR, waterG, waterB, worldW
uniform vec4 uBiome;          // biomeId, p0, p1, wakeStrength
uniform sampler2D uScene;

void main() {
    int biomeId = int(uBiome.x + 0.5);
    vec2 suv = vec2(vUV.x, 1.0 - vUV.y);
    vec3 c = texture(uScene, suv).rgb;
    if (biomeId == 9) {
        vec2 q = vUV - 0.5;
        c *= mix(vec3(1.0), uSettings.xyz, 0.53) * (1.07 - 0.71 * dot(q, q));
    } else if (biomeId == 7) {
        float low = smoothstep(0.32, 0.72, vUV.y);
        float floorShade = smoothstep(0.67, 1.0, vUV.y);
        c = mix(c, vec3(0.052, 0.029, 0.008) * (1.0 - 0.94 * floorShade), low * 0.37);
        c *= 1.0 - 0.38 * floorShade;
    }
    c *= clamp(uScreen.w, 0.0, 1.0);
    c = (c * 1.45) / (1.0 + c * 1.15);
    c = mix(sqrt(max(c, vec3(0.0))), max(c, vec3(0.0)), 0.08);
    outColor = vec4(c, 1.0);
}
)GLSL";

inline constexpr const char *kOverlayVert = R"GLSL(#version 300 es
precision mediump float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 aColor;
uniform vec2 uScreen;
out vec4 vColor;
void main() {
    vec2 uv = aPos / uScreen;
    gl_Position = vec4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    vColor = aColor;
}
)GLSL";

inline constexpr const char *kOverlayFrag = R"GLSL(#version 300 es
precision mediump float;
in vec4 vColor;
out vec4 outColor;
void main() {
    outColor = vColor;
}
)GLSL";

// =========================================================================
// Open Voyage (Biome 9) — Adreno 506 / GLES 3.0 optimized 3D shaders
// =========================================================================

inline constexpr const char *kVoyageVertHeader = R"GLSL(#version 300 es
precision highp float;
precision highp int;
layout(std140) uniform VoyageFrame {
    mat4 viewProj;
    mat4 invViewProj;
    mat4 model;
    mat4 joints[12];
    vec4 eye;    // xyz in local metres, w simulation time
    vec4 origin; // wrapped XZ, exposure, fishScale
    vec4 reef;   // top-down relief centre XZ, reciprocal width, reserved
} frame;
const float kPeriod = 4096.0;
const float kBaseCell = 64.0;
uint latticeHash(int x, int z, uint octave) {
    uint h = uint(x) * 0x8da6b343u ^ uint(z) * 0xd8163841u ^ (octave + 1u) * 0xcb1ab31fu;
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}
float latticeValue(int x, int z, uint octave, int period) {
    x = x >= period ? x - period : x;
    z = z >= period ? z - period : z;
    return float(latticeHash(x, z, octave) & 0xffffffu) / float(0xffffff) * 2.0 - 1.0;
}
float valueNoise(vec2 p, float cell, uint octave) {
    int period = int(kPeriod / cell);
    vec2 g = p / cell, f = floor(g);
    ivec2 i = ivec2(f);
    vec2 u = g - f;
    u = u * u * u * (u * (u * 6.0 - 15.0) + 10.0);
    float a = latticeValue(i.x, i.y, octave, period), b = latticeValue(i.x + 1, i.y, octave, period);
    float c = latticeValue(i.x, i.y + 1, octave, period), d = latticeValue(i.x + 1, i.y + 1, octave, period);
    return mix(mix(a, b, u.x), mix(c, d, u.x), u.y);
}
vec2 seabed(vec2 local, vec2 origin) {
    vec2 w = mod(local + origin, kPeriod);
    float h = 0.0, amp = 1.0, cell = kBaseCell, total = 0.0;
    for (int o = 0; o < 5; ++o) {
        h += amp * valueNoise(w, cell, uint(o));
        total += amp;
        amp *= 0.5;
        cell *= 0.5;
    }
    h /= total;
    float ridge = 1.0 - abs(valueNoise(w, 32.0, 7u));
    float reef = clamp((ridge - 0.55) * 3.0, 0.0, 1.0) * clamp(h * 1.5 + 0.6, 0.0, 1.0);
    return vec2(-1.5 + 2.5 * h + 3.0 * reef * reef, reef);
}
const vec3 vSigmaT = vec3(0.178, 0.095, 0.080);
const vec3 vInscatter = vec3(0.001, 0.114, 0.38);
const vec3 vSunDir = vec3(0.35225, 0.90320, 0.24386);
const vec3 vSunColor = vec3(4.72, 3.34, 2.91);
vec3 vSunAt(float y) {
    return vSunColor * exp(-vSigmaT * (max(12.0 - y, 0.0) / 0.90320));
}
void vComputeFog(vec3 worldPos, out vec3 fogT, out vec3 fogAdd) {
    vec3 d = worldPos - frame.eye.xyz;
    float dist = length(d);
    vec3 v = d / max(dist, 1e-4);
    float depth = max(0.0, 12.0 - frame.eye.y);
    vec3 c = vInscatter * mix(0.25, 1.0, smoothstep(-0.92, 0.16, v.y));
    c += vec3(0.004, 0.082, 0.106) * smoothstep(0.05, 0.84, v.y);
    float sun = max(0.0, dot(v, vSunDir));
    float s2 = sun * sun;
    float s4 = s2 * s2;
    c += vec3(0.045, 0.205, 0.22) * (s4 * s2 * sun);
    c *= exp(-0.045 * depth);
    if (v.y >= -0.25) {
        vec3 openW = vec3(0.0001, 0.072, 0.236) * mix(0.48, 1.0, smoothstep(0.0, 0.43, v.y));
        c = mix(c, openW, smoothstep(-0.25, 0.15, v.y)) + vec3(0.075, 0.078, 0.18) * (s4 * s4 * s4 * sun);
    }
    fogT = exp(-vSigmaT * dist) * (1.0 - smoothstep(10.0, 16.5, dist));
    fogAdd = c * (1.0 - fogT);
}
)GLSL";

// Mediump fragment header for Open Voyage (2x ALU throughput on Adreno 506 + texture-backed caustics).
inline constexpr const char *kVoyageFragHeader = R"GLSL(#version 300 es
precision mediump float;
precision highp int;
layout(std140) uniform VoyageFrame {
    highp mat4 viewProj;
    highp mat4 invViewProj;
    highp mat4 model;
    highp mat4 joints[12];
    highp vec4 eye;
    highp vec4 origin;
    highp vec4 reef;
} frame;
uniform sampler2D uCausticTex;
const float fogEnd = 16.5;

struct Water {
    vec3 sigmaT;
    vec3 inscatter;
    vec3 sunDir;
    vec3 sunColor;
    float surfaceY;
    highp float time;
    highp vec2 origin;
};
Water defaultWater(highp float time, highp vec2 origin) {
    Water w;
    w.sigmaT = vec3(0.178, 0.095, 0.080);
    w.inscatter = vec3(0.001, 0.114, 0.38);
    w.sunDir = normalize(vec3(0.39, 1.0, 0.27));
    w.sunColor = vec3(4.72, 3.34, 2.91);
    w.surfaceY = 12.0;
    w.time = time;
    w.origin = origin;
    return w;
}
vec3 sunAt(Water w, float y) {
    float path = max(w.surfaceY - y, 0.0) / max(w.sunDir.y, 0.2);
    return w.sunColor * exp(-w.sigmaT * path);
}
// 2-tap hardware-filtered tileable caustics (replaces 60-cycle ALU loop).
float caustics(Water w, highp vec3 worldPos) {
    highp vec2 p = worldPos.xz + w.origin + w.sunDir.xz / w.sunDir.y * (w.surfaceY - worldPos.y);
    float c1 = texture(uCausticTex, p * 0.22 + vec2(w.time * 0.052, -w.time * 0.036)).r;
    float c2 = texture(uCausticTex, p * 0.31 + vec2(-w.time * 0.044, w.time * 0.048)).r;
    float fade = exp(-0.083 * max(w.surfaceY - worldPos.y, 0.0));
    return (1.15 * (c1 + c2) - 0.28) * fade;
}
vec3 waterColumn(Water w, vec3 v, float depth) {
    vec3 c = w.inscatter * mix(0.25, 1.0, smoothstep(-0.92, 0.16, v.y));
    c += vec3(0.004, 0.082, 0.106) * smoothstep(0.05, 0.84, v.y);
    float sun = max(0.0, dot(v, w.sunDir));
    float s2 = sun * sun;
    float s4 = s2 * s2;
    c += vec3(0.045, 0.205, 0.22) * (s4 * s2 * sun);
    c *= exp(-0.045 * depth);
    if (v.y < -0.25) return c;
    vec3 openWater = vec3(0.0001, 0.072, 0.236) * mix(0.48, 1.0, smoothstep(0.0, 0.43, v.y));
    return mix(c, openWater, smoothstep(-0.25, 0.15, v.y)) + vec3(0.075, 0.078, 0.18) * (s4 * s4 * s4 * sun);
}
vec3 underwaterFog(Water w, vec3 surface, highp vec3 eye, highp vec3 worldPos) {
    vec3 d = vec3(worldPos - eye);
    float dist = length(d);
    vec3 T = exp(-w.sigmaT * dist) * (1.0 - smoothstep(10.0, fogEnd, dist));
    return surface * T + waterColumn(w, d / max(dist, 1e-4), max(0.0, w.surfaceY - eye.y)) * (1.0 - T);
}
vec3 ambientAt(Water w, vec3 n, float y) {
    vec3 sky = w.inscatter * 0.51 + 0.12 * sunAt(w, y);
    vec3 ground = vec3(0.30, 0.34, 0.30) * 0.25 * sunAt(w, y);
    return mix(ground, sky, 0.5 + 0.5 * n.y);
}
)GLSL";

inline constexpr const char *kVoyageBackdropVertBody = R"GLSL(
out vec3 vRay;
void main() {
    vec2 corner = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2)) * 2.0 - 1.0;
    gl_Position = vec4(corner, 0.9999, 1.0);
    vec4 world = frame.invViewProj * vec4(corner, 0.90, 1.0);
    vRay = world.xyz / world.w - frame.eye.xyz;
}
)GLSL";

inline constexpr const char *kVoyageBackdropFragBody = R"GLSL(
uniform sampler2D uWaves;
in highp vec3 vRay;
out vec4 outColor;

vec4 waveBand(highp vec2 p, vec2 k, highp float travel) {
    mat2 basis = mat2(k.x, -k.y, k.y, k.x);
    highp vec2 uv = (basis * p - vec2(travel * length(k), 0.0)) / 256.0;
    vec4 wave = (texture(uWaves, uv) * 255.0 - 128.0) * (3.5 / 127.0);
    wave.xy = wave.xy * basis / length(k);
    return wave;
}
vec3 surfaceLight(Water w, vec3 v, float depth) {
    vec3 water = waterColumn(w, v, depth);
    if (v.y < 0.12) return water;
    float elevation = max(0.14, v.y);
    highp vec2 slope = v.xz / elevation;
    highp vec2 p = frame.eye.xz + slope * depth;
    highp float t = w.time;
    float sun = max(0.0, dot(v, w.sunDir));
    // 2 wave bands (plain mipmapped texture lookup instead of 8x textureGrad).
    vec4 swell = waveBand(p, vec2(4.0, 2.0), 0.58 * t);
    p += slope * (0.044 * swell.z) + swell.xy * 0.045;
    vec4 chop = waveBand(p, vec2(-18.0, 24.0), 0.25 * t);
    vec2 g = 0.075 * swell.xy + 0.085 * chop.xy;

    vec3 n = normalize(vec3(-g.x, 1.0, -g.y));
    float mu = dot(n, v) - 0.055 * (1.0 - pow(sun, 6.0));
    float sky = smoothstep(0.632, 0.682, mu);
    float skyCos = sqrt(max(0.0, 1.0 - 1.777 * (1.0 - mu * mu)));
    float alignment = max(0.0, dot(normalize(v + vec3(g.x, 0.0, g.y) * 0.52), w.sunDir));
    float highlight = pow(alignment, 16.0);
    vec3 skyColor = vec3(0.74, 1.0, 1.54) + vec3(1.8, 2.15, 2.35) * highlight;
    float crest = 0.45 * swell.w + 0.55 * chop.w;
    float transmission = exp(-0.15 * max(depth / elevation - 9.0, 0.0));
    vec3 light = (0.72 + 0.30 * skyCos + 0.22 * crest) * skyColor * sky;
    light += vec3(0.50, 0.78, 1.15) * exp(-abs(mu - 0.672) * 63.0) * (0.72 + 0.36 * crest);
    water += vec3(0.14, 0.21, 0.32) * (0.44 + 0.16 * crest) * pow(sun, 8.0) * smoothstep(0.25, 0.83, v.y);
    return water + light * transmission * smoothstep(0.30, 0.55, v.y);
}
void main() {
    vec3 v = normalize(vec3(vRay));
    Water w = defaultWater(frame.eye.w, frame.origin.xy);
    float depth = max(0.01, w.surfaceY - frame.eye.y);
    outColor = vec4(surfaceLight(w, v, depth) * frame.origin.z, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageCreatureVertBody = R"GLSL(
layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec4 inTangent;
layout(location = 3) in vec2 inUV;
layout(location = 4) in uvec4 inJoints;
layout(location = 5) in vec4 inWeights;
out vec3 worldPos;
out vec3 worldNormal;
out vec4 worldTangent;
out vec2 uv;
out vec4 rest;
out vec3 vFogT;
out vec3 vFogAdd;
out vec3 vSunCol;
void main() {
    // frame.joints[j] is pre-multiplied with frame.model on CPU (saves 10,550 mat4*mat4 on GPU!).
    mat4 m = frame.joints[inJoints.x] * inWeights.x + frame.joints[inJoints.y] * inWeights.y +
             frame.joints[inJoints.z] * inWeights.z + frame.joints[inJoints.w] * inWeights.w;
    vec4 p = m * vec4(inPosition, 1.0);
    mat3 r = mat3(m);
    worldPos = p.xyz;
    worldNormal = normalize(r * inNormal);
    worldTangent = vec4(normalize(r * inTangent.xyz), inTangent.w);
    uv = inUV;
    rest = vec4(inPosition, dot(inWeights, vec4(equal(inJoints, uvec4(1u)))));
    vComputeFog(p.xyz, vFogT, vFogAdd);
    vSunCol = vSunAt(p.xyz.y);
    gl_Position = frame.viewProj * p;
}
)GLSL";

inline constexpr const char *kVoyageCreatureFragBody = R"GLSL(
uniform sampler2D uBaseColorMap;
uniform sampler2D uMaterialMap;
in highp vec3 worldPos;
in vec3 worldNormal;
in vec4 worldTangent;
in vec2 uv;
in vec4 rest;
in vec3 vFogT;
in vec3 vFogAdd;
in vec3 vSunCol;
out vec4 outColor;

const float PI = 3.14159265;
float ggx(float nh, float a) {
    float a2 = a * a, d = nh * nh * (a2 - 1.0) + 1.0;
    return a2 / (PI * d * d);
}
void main() {
    Water w = defaultWater(frame.eye.w, frame.origin.xy);
    float shell = smoothstep(0.18, 0.9, rest.w);
    float back = shell * smoothstep(-0.066, -0.003, rest.y);
    vec3 albedo = texture(uBaseColorMap, uv).rgb;
    float bright = max(albedo.r, max(albedo.g, albedo.b));
    albedo *= vec3(1.88, 1.31, 1.05) / (1.0 + bright * mix(0.63, 1.27, back));

    vec4 material = texture(uMaterialMap, uv);
    float rough = clamp(material.b + mix(0.19, 0.08, shell), 0.32, 0.9);
    float metal = material.a;

    vec3 n = normalize(worldNormal);
    vec3 t = normalize(worldTangent.xyz - n * dot(n, worldTangent.xyz));
    vec3 b = cross(n, t) * sign(worldTangent.w);
    vec2 xy = (material.xy * 2.0 - 1.0) * mix(2.8, 3.4, back);
    n = normalize(n - (t * xy.x + b * xy.y));
    if (!gl_FrontFacing) n = -n;

    vec3 v = normalize(vec3(frame.eye.xyz - worldPos));
    vec3 l = w.sunDir;
    vec3 h = normalize(v + l);
    float nl = max(dot(n, l), 0.0), nv = clamp(dot(n, v), 1e-3, 1.0), nh = max(dot(n, h), 0.0);
    float a = rough * rough;
    float spec = ggx(nh, a) * 0.22;
    // Gentle single-tap dappled caustics on the turtle shell (dialed back for natural look & lower GPU cost).
    highp vec2 cp = worldPos.xz + w.origin + vec2(0.39, 0.27) * (12.0 - worldPos.y);
    float c1 = texture(uCausticTex, cp * 0.22 + vec2(w.time * 0.052, -w.time * 0.036)).r;
    float cFade = exp(-0.083 * max(12.0 - worldPos.y, 0.0));
    float turtleCaust = max(0.0, c1 - 0.22) * 0.48 * cFade;
    vec3 sun = vSunCol * (1.0 + turtleCaust);
    float wrap = mix(0.26, 0.035, shell);
    float nlWrap = clamp((dot(n, l) + wrap) / (1.0 + wrap), 0.0, 1.0);
    vec3 lit = (albedo * (1.0 - metal) * nlWrap + vec3(spec * nl * 0.5)) * sun;
    vec3 skyAmb = w.inscatter * 0.51 + 0.12 * vSunCol;
    vec3 gndAmb = vec3(0.075, 0.085, 0.075) * vSunCol;
    lit += albedo * (1.0 - metal) * mix(gndAmb, skyAmb, 0.5 + 0.5 * n.y);
    float rim = (1.0 - nv);
    rim = rim * rim * rim * rim;
    lit += rim * w.inscatter * 0.21;
    outColor = vec4((lit * vFogT + vFogAdd) * frame.origin.z, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageSeabedVertBody = R"GLSL(
uniform sampler2D uReliefMap;
out vec3 pos;
out vec3 surface;
out vec3 vFogT;
out vec3 vFogAdd;
out vec3 vSunCol;
out vec3 vAmbCol;
out float vCaustFade;

float obstruction(vec2 uv, vec2 delta) {
    return smoothstep(0.005, 0.135, textureLod(uReliefMap, uv + delta * frame.reef.z, 0.0).g);
}
void main() {
    // Four 24 m patches on a 75 cm lattice (32x32 cells/patch).
    const int N = 32;
    const int V = N + 1;
    vec2 quadrant = vec2(float(gl_InstanceID % 2), float(gl_InstanceID / 2)) - 1.0;
    vec2 cell = vec2(float(gl_VertexID % V), float(gl_VertexID / V)) + float(N) * quadrant;
    vec2 xz = (round(frame.eye.xz / 0.75) + cell) * 0.75;
    vec2 bed = seabed(xz, frame.origin.xy);
    vec2 delta = xz - frame.eye.xz;
    float silt = 0.0;
    if (dot(delta, delta) < 64.0) {
        vec2 uv = 0.5 + (xz - frame.reef.xy) * frame.reef.z;
        vec2 current = vec2(0.18, 0.06);
        float drift = obstruction(uv, -current);
        float scour = obstruction(uv, current * 0.68);
        silt = clamp(0.85 * drift - 0.85 * scour, -1.0, 1.0) * (1.0 - smoothstep(6.0, 8.0, length(delta)));
    }
    pos = vec3(xz.x, bed.x + 0.041 * silt, xz.y);
    surface = vec3(bed.y, -1.0, silt);
    vComputeFog(pos, vFogT, vFogAdd);
    vec3 sCol = vSunAt(pos.y);
    vSunCol = sCol * 0.90320;
    vAmbCol = vInscatter * 0.51 + 0.12 * sCol;
    vCaustFade = exp(-0.083 * max(12.0 - pos.y, 0.0));
    gl_Position = frame.viewProj * vec4(pos, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageCoralVertBody = R"GLSL(
layout(location = 0) in vec4 aRock;
layout(location = 1) in vec2 aSeed;
uniform float uOverhead;
out vec3 pos;
out vec3 surface;
out vec3 vFogT;
out vec3 vFogAdd;
out vec3 vSunCol;
out vec3 vAmbCol;
out float vCaustFade;

void main() {
    int row = gl_VertexID / 32;
    float layer = float(row / 17), t = float(row % 17) / 16.0;
    float a = layer * 2.39996 + 6.283185 * aSeed.y;
    float angle = float(gl_VertexID % 32) * 0.19634954;
    vec2 dir = vec2(cos(angle), sin(angle));
    vec2 axis = vec2(cos(a), sin(a));
    mat2 rotate = mat2(axis, vec2(-axis.y, axis.x));
    float h = sin(1.5707963 * t), radius = t == 1.0 ? 0.0 : cos(1.5707963 * t);
    float bud = fract(aSeed.x * 39.1 + layer * 0.618);
    float kind = fract(aSeed.y * 31.0);
    float hue = fract(aSeed.x * 7.0);
    float type = 0.0;
    vec2 aspect = vec2(1.0, 0.57 + 0.42 * bud);
    vec2 offset = vec2(0.0);
    float height = (0.38 + 0.28 * fract(kind * 3.7)) * h;
    float phase = aSeed.x * 6.283185;
    float lobes = 0.115 * sin(3.0 * angle + phase) + 0.063 * cos(5.0 * angle + a + 2.0 * h);
    radius *= 1.0 + lobes * (layer == 0.0 ? 1.0 : 0.52);
    if (layer > 0.0) {
        float spread = 0.46 + 0.61 * fract(bud * 7.1);
        offset.x = spread * (0.93 + 0.07 * h);
        aspect = vec2(1.0, 0.73 + 0.27 * fract(3.17 * bud));
        radius *= 0.24 + 0.25 * bud;
        height = (0.16 + 0.36 * bud) * h;
        if (kind < 0.32 && layer > 1.0) {
            radius *= 0.52 + 0.24 * h;
            height = (0.17 + 0.48 * bud) * h;
            type = 1.0;
        } else if (kind < 0.66 && layer > 1.0) {
            radius *= 0.62 + 1.04 * t;
            height = (0.24 + 0.33 * bud) * (0.59 * h + 0.38 * sin(3.141593 * t));
            type = 2.0;
        }
        hue = fract(hue + 0.19 * bud);
    }
    if (type == 0.0) radius *= 1.23 - 0.51 * h;
    vec2 local = offset + dir * radius * aspect;
    vec2 xz = aRock.xz + aRock.w * (rotate * local);
    // Use precomputed outcrop bed height (avoids ~200k per-vertex 5-octave seabed noise calls/frame).
    float ground = aRock.y;
    float edge = smoothstep(0.0, 0.24, t);
    float burial = (0.076 + aRock.w * 0.13) * (1.0 - edge);
    float y = ground + aRock.w * height - burial;
    pos = vec3(xz.x, y, xz.y);
    vec2 side = rotate * (dir / aspect) * (1.0 - t);
    vec3 nrm = normalize(vec3(side.x, t * (type == 1.0 ? 0.54 : 1.36), side.y));
    surface = vec3(pos.y - ground, hue, type);
    vComputeFog(pos, vFogT, vFogAdd);
    vec3 sCol = vSunAt(pos.y);
    vSunCol = sCol * max(dot(nrm, vSunDir), 0.12);
    vec3 skyAmb = vInscatter * 0.51 + 0.12 * sCol;
    vec3 gndAmb = vec3(0.075, 0.085, 0.075) * sCol;
    vAmbCol = mix(gndAmb, skyAmb, 0.5 + 0.5 * nrm.y);
    vCaustFade = exp(-0.083 * max(12.0 - pos.y, 0.0));
    if (uOverhead > 0.5)
        gl_Position = vec4((pos.xz - frame.reef.xy) * frame.reef.z * 2.0, -pos.y * 0.14, 1.0);
    else
        gl_Position = frame.viewProj * vec4(pos, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageReliefFrag = R"GLSL(#version 300 es
precision mediump float;
in highp vec3 pos;
in vec3 surface;
out vec4 outRelief;
void main() {
    outRelief = vec4(pos.y, max(surface.x, 0.0), 0.0, 1.0);
}
)GLSL";

// Ultra-lean vertex-lit seabed & coral fragment shader (zero exp/pow/dFdx/waterColumn per pixel!).
inline constexpr const char *kVoyageSeabedFragBody = R"GLSL(
uniform sampler2D uReliefMap;
uniform sampler2D uNoiseField;
in highp vec3 pos;
in vec3 surface;
in vec3 vFogT;
in vec3 vFogAdd;
in vec3 vSunCol;
in vec3 vAmbCol;
in float vCaustFade;
out vec4 outColor;

void main() {
    if (vFogT.b < 0.02) {
        outColor = vec4(vFogAdd * frame.origin.z, 1.0);
        return;
    }
    highp vec2 p = pos.xz + frame.origin.xy;
    float mottle = texture(uNoiseField, p * 0.12).r * 2.0 - 1.0;
    bool outcrop = surface.y >= 0.0;
    float ao = 1.0;
    vec3 base;
    if (outcrop) {
        vec3 rock = mix(vec3(0.056, 0.066, 0.046), vec3(0.23, 0.21, 0.145), clamp(0.54 + 0.42 * mottle, 0.0, 1.0));
        float rise = max(0.0, surface.x);
        float growth = smoothstep(0.02, 0.28, rise + 0.08 * mottle);
        vec3 crust = mix(vec3(0.215, 0.108, 0.071), vec3(0.113, 0.16, 0.086), surface.y);
        base = mix(rock, crust, 0.61 * growth);
        if (surface.z > 0.5) {
            vec3 tips = surface.z > 1.5 ? vec3(0.34, 0.145, 0.085) : vec3(0.24, 0.29, 0.195);
            base = mix(base, tips, growth * 0.72);
        }
        ao = mix(0.55, 1.0, smoothstep(0.0, 0.107, rise));
    } else {
        float reef = smoothstep(0.08, 0.56, surface.x + 0.42 * mottle);
        float ripple = sin(22.0 * p.x + 2.6 * mottle);
        vec3 sand = vec3(0.38, 0.45, 0.35) * (0.90 + 0.08 * ripple + 0.14 * mottle);
        vec3 rock = mix(vec3(0.056, 0.066, 0.046), vec3(0.23, 0.21, 0.145), clamp(0.54 + 0.42 * mottle, 0.0, 1.0));
        base = mix(sand, rock, reef) * (1.0 + 0.28 * min(0.0, surface.z));
        // Single-tap nearby contact AO around coral outcrops.
        vec2 rel = pos.xz - frame.eye.xz;
        if (dot(rel, rel) < 36.0) {
            vec2 ruv = 0.5 + (pos.xz - frame.reef.xy) * frame.reef.z;
            vec4 rs = textureLod(uReliefMap, ruv, 0.0);
            float rise = rs.r / max(0.001, rs.a) - pos.y;
            float occ = rs.a * smoothstep(0.0, 0.026, rs.g) * smoothstep(0.015, 0.16, rise);
            ao = 1.0 - 0.52 * occ;
        }
    }

    // Single-tap scrolling sunlight caustics.
    highp vec2 cp = p + vec2(0.39, 0.27) * (12.0 - pos.y);
    float c1 = texture(uCausticTex, cp * 0.24 + vec2(frame.eye.w * 0.052, -frame.eye.w * 0.036)).r;
    float caust = max(0.0, 1.85 * c1 - 0.25) * vCaustFade;

    // Fast radial turtle shadow on the seabed.
    vec3 delta = vec3(pos - frame.model[3].xyz);
    vec2 sp = delta.xz - vec2(0.39, 0.27) * delta.y;
    float shadow = (1.0 - smoothstep(0.18, 0.62, length(sp))) * step(delta.y, 0.0) * clamp(1.0 + 0.18 * delta.y, 0.0, 1.0);

    vec3 lit = base * (vAmbCol * ao + vSunCol * (1.0 + caust) * ao * (1.0 - 0.80 * shadow));
    outColor = vec4((lit * vFogT + vFogAdd) * frame.origin.z, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageFishVertBody = R"GLSL(
out vec3 pos;
out vec3 tint;
out vec3 skin;

const vec3 stations[9] = vec3[](
    vec3(-0.363, 0.011, 0.008), vec3(-0.29, 0.022, 0.014), vec3(-0.18, 0.048, 0.026),
    vec3(-0.03, 0.073, 0.041), vec3(0.13, 0.082, 0.046), vec3(0.254, 0.068, 0.041),
    vec3(0.344, 0.046, 0.031), vec3(0.40, 0.022, 0.016), vec3(0.432, 0.0, 0.0));
const vec2 fins[12] = vec2[](
    vec2(-0.331, 0.006), vec2(-0.562, 0.109), vec2(-0.441, 0.0),
    vec2(-0.331, -0.006), vec2(-0.562, -0.109), vec2(-0.441, 0.0),
    vec2(0.071, -0.065), vec2(-0.052, -0.132), vec2(-0.07, -0.057),
    vec2(-0.125, 0.043), vec2(-0.23, 0.073), vec2(-0.244, 0.025));

void main() {
    int i = gl_InstanceID, group = i / 8;
    vec2 tile = floor(frame.eye.xz / 8.0) + vec2(float(group % 2), float(group / 2)) - step(vec2(0.5), 1.0 - fract(frame.eye.xz / 8.0));
    vec2 centre = tile * 8.0 + 4.0;
    vec3 r = vec3(float(latticeHash(i % 8, 0, 1u)), float(latticeHash(i % 8, 1, 1u)), float(latticeHash(i % 8, 2, 1u))) / 4294967296.0;
    ivec2 key = ivec2(mod(centre + frame.origin.xy, kPeriod));
    float a = frame.eye.w * 0.28 + float(latticeHash(key.x, key.y, 21u) & 1023u) * 0.00614 + r.y * 0.33;
    float size = (0.075 + 0.09 * r.x) * frame.origin.w * (1.0 - smoothstep(5.0, 8.0, distance(centre, frame.eye.xz)));
    vec2 f = vec2(cos(a), sin(a)), side = vec2(-f.y, f.x);
    vec2 p = centre - side * (2.3 + r.x) + (r.xz - 0.5) * 2.0;
    float y = seabed(p, frame.origin.xy).x + 0.9 + r.y * 0.76 + 0.15 * sin(a * 4.0);
    int j = gl_VertexID;
    vec3 v;
    if (j >= 72) {
        v = vec3(fins[j - 72], 0.0);
        skin = vec3(v.xy, 2.0);
    } else {
        vec3 station = stations[j / 8];
        float theta = float(j % 8) * 0.785398163;
        v = vec3(station.x, station.yz * vec2(cos(theta), sin(theta)));
        skin = vec3(v.xy, cos(theta));
    }
    float flex = max(0.29 - v.x, 0.0);
    v.z += 0.15 * flex * flex * sin(18.0 * frame.eye.w + 32.0 * r.z + v.x * 6.0);
    size *= smoothstep(0.65, 1.8, distance(frame.eye.xyz, vec3(p.x, y, p.y)));
    pos = vec3(p.x, y, p.y) + size * (vec3(f.x, 0.0, f.y) * v.x + vec3(side.x, 0.0, side.y) * v.z * 1.6 - vec3(0.0, v.y * 1.65, 0.0));
    tint = mix(vec3(1.1, 0.022, 0.03), vec3(1.45, 0.24, 0.025), r.z);
    gl_Position = frame.viewProj * vec4(pos, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageFishFragBody = R"GLSL(
in highp vec3 pos;
in vec3 tint;
in vec3 skin;
out vec4 outColor;
void main() {
    Water w = defaultWater(frame.eye.w, frame.origin.xy);
    vec3 base = tint * (0.85 - 0.36 * abs(skin.z));
    base += vec3(0.55, 0.25, 0.13) * smoothstep(0.1, 0.92, skin.z);
    base *= 0.05 + 0.95 * smoothstep(0.012, 0.023, length(skin.xy - vec2(0.33, -0.01)));
    outColor = vec4(underwaterFog(w, base * (0.36 + 0.64 * sunAt(w, pos.y)), frame.eye.xyz, pos) * frame.origin.z, 1.0);
}
)GLSL";

inline constexpr const char *kVoyageSnowVertBody = R"GLSL(
out vec2 uv;
out float opacity;
void main() {
    const vec2 corners[6] = vec2[](vec2(-1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, -1.0),
                                   vec2(1.0, -1.0), vec2(-1.0, 1.0), vec2(1.0, 1.0));
    uv = corners[gl_VertexID];
    int i = gl_InstanceID;
    vec3 a = vec3(float(latticeHash(i, 1, 0u)), float(latticeHash(i, 2, 0u)), float(latticeHash(i, 3, 0u))) / 4294967296.0;
    vec3 p = 16.0 * a + vec3(0.12 * sin(a.z * 32.0 + frame.eye.w * 0.56), -0.023 * frame.eye.w, 0.042 * frame.eye.w);
    p.xz -= frame.origin.xy;
    vec3 delta = mod(p - frame.eye.xyz + 8.0, 16.0) - 8.0;
    float d = length(delta);
    opacity = (0.05 + 0.43 * a.y * a.y) * smoothstep(0.12, 0.72, d) * (1.0 - smoothstep(3.0, 7.9, d));
    gl_Position = frame.viewProj * vec4(frame.eye.xyz + delta, 1.0);
    gl_Position.xy += uv * (0.002 + 0.007 * a.x * a.x + 0.001 * d);
}
)GLSL";

inline constexpr const char *kVoyageSnowFrag = R"GLSL(#version 300 es
precision mediump float;
in vec2 uv;
in float opacity;
out vec4 outColor;
void main() {
    outColor = vec4(0.46, 0.81, 0.94, opacity * exp(-4.0 * dot(uv, uv)));
}
)GLSL";

} // namespace aquarium::shaders
