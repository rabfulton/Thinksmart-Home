#include "gles_renderer.hpp"
#include "gles_shaders.hpp"
#include "sim/voyage_mesh.hpp"
#include "sim/voyage_reef.hpp"
#include "sim/voyage_surface.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <iostream>

namespace aquarium {
namespace {

GLuint compileShader(GLenum type, const std::string &src, std::string *errOut) {
    GLuint s = glCreateShader(type);
    const char *ptr = src.c_str();
    glShaderSource(s, 1, &ptr, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(std::max(len, 1)), '\0');
        glGetShaderInfoLog(s, len, nullptr, log.data());
        if (errOut)
            *errOut = "Shader compile failed: " + log;
        glDeleteShader(s);
        return 0;
    }
    return s;
}

GLuint linkProgram(const std::string &vertSrc, const std::string &fragSrc, std::string *errOut) {
    GLuint vs = compileShader(GL_VERTEX_SHADER, vertSrc, errOut);
    if (!vs)
        return 0;
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragSrc, errOut);
    if (!fs) {
        glDeleteShader(vs);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0;
        glGetProgramiv(prog, GL_INFO_LOG_LENGTH, &len);
        std::string log(size_t(std::max(len, 1)), '\0');
        glGetProgramInfoLog(prog, len, nullptr, log.data());
        if (errOut)
            *errOut = "Program link failed: " + log;
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

// Compute inverse of a 4x4 column-major matrix (for voyage_backdrop ray reconstruction).
tank::voyage::M4 invertM4(const tank::voyage::M4 &mat) {
    const float *m = mat.m.data();
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] +
             m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] -
             m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] +
             m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] -
              m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] -
             m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] +
             m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] -
             m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] +
              m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] +
             m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] -
             m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] +
              m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] -
              m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] -
             m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] +
             m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] -
              m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] +
              m[8] * m[1] * m[6] - m[8] * m[2] * m[5];

    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    tank::voyage::M4 out;
    if (std::abs(det) < 1e-12f)
        return out;
    float invDet = 1.f / det;
    for (int i = 0; i < 16; ++i)
        out.m[size_t(i)] = inv[i] * invDet;
    return out;
}

// Tileable 256x256 noise texture:
//   R = smooth value noise (matches Digital Fish Tank's smokeNoise texture)
//   G = periodic 16-cell Perlin gradient noise value in [0, 1]
//   B, A = analytic Perlin d/dx, d/dy scaled from [-1.25, 1.25] into [0, 1]
// Packing Perlin value+gradient into the same texture replaces 56 sin/cos calls per pixel in reefWavesD.
std::vector<uint8_t> buildNoiseTexture(int size) {
    auto h2 = [](int x, int y, int period) {
        x = ((x % period) + period) % period;
        y = ((y % period) + period) % period;
        uint32_t h = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u + 1442695041u;
        h = (h ^ (h >> 13)) * 1274126177u;
        return float((h ^ (h >> 16)) & 0xffffffu) / float(0xffffff);
    };
    auto vnoise = [&](float u, float v, int period) {
        float x = u * float(period), y = v * float(period);
        int ix = int(std::floor(x)), iy = int(std::floor(y));
        float fx = x - float(ix), fy = y - float(iy);
        fx = fx * fx * (3.f - 2.f * fx);
        fy = fy * fy * (3.f - 2.f * fy);
        float a = h2(ix, iy, period), b = h2(ix + 1, iy, period);
        float c = h2(ix, iy + 1, period), d = h2(ix + 1, iy + 1, period);
        return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
    };
    constexpr int kPerlinPeriod = 16;
    auto grad2 = [&](int x, int y, float &gx, float &gy) {
        float ang = h2(x, y, kPerlinPeriod) * 6.28318530718f;
        gx = std::cos(ang);
        gy = std::sin(ang);
    };
    std::vector<uint8_t> out(size_t(size) * size * 4);
    for (int y = 0; y < size; ++y) {
        float v = (float(y) + 0.5f) / float(size);
        float py = v * float(kPerlinPeriod);
        int iy = int(std::floor(py));
        float fy = py - float(iy);
        float uy = fy * fy * fy * (fy * (fy * 6.f - 15.f) + 10.f);
        float duy = 30.f * fy * fy * (fy * (fy - 2.f) + 1.f);
        for (int x = 0; x < size; ++x) {
            float u = (float(x) + 0.5f) / float(size);
            float n = 0.65f * vnoise(u, v, 16) + 0.35f * vnoise(u, v, 32);

            float px = u * float(kPerlinPeriod);
            int ix = int(std::floor(px));
            float fx = px - float(ix);
            float ux = fx * fx * fx * (fx * (fx * 6.f - 15.f) + 10.f);
            float dux = 30.f * fx * fx * (fx * (fx - 2.f) + 1.f);

            float gax, gay, gbx, gby, gcx, gcy, gdx, gdy;
            grad2(ix, iy, gax, gay);
            grad2(ix + 1, iy, gbx, gby);
            grad2(ix, iy + 1, gcx, gcy);
            grad2(ix + 1, iy + 1, gdx, gdy);
            float a = gax * fx + gay * fy;
            float b = gbx * (fx - 1.f) + gby * fy;
            float c = gcx * fx + gcy * (fy - 1.f);
            float d = gdx * (fx - 1.f) + gdy * (fy - 1.f);
            float k0 = a, k1 = b - a, k2 = c - a, k3 = a - b - c + d;
            float pval = 0.5f + 0.5f * (k0 + k1 * ux + k2 * uy + k3 * ux * uy);
            float pdx = 0.5f * (gax + (gbx - gax) * ux + (gcx - gax) * uy + (gax - gbx - gcx + gdx) * ux * uy +
                                dux * (k1 + k3 * uy));
            float pdy = 0.5f * (gay + (gby - gay) * ux + (gcy - gay) * uy + (gay - gby - gcy + gdy) * ux * uy +
                                duy * (k2 + k3 * ux));

            size_t idx = (size_t(y) * size + size_t(x)) * 4;
            out[idx + 0] = uint8_t(std::clamp(std::lround(n * 255.f), 0l, 255l));
            out[idx + 1] = uint8_t(std::clamp(std::lround(pval * 255.f), 0l, 255l));
            out[idx + 2] = uint8_t(std::clamp(std::lround((pdx / 1.25f * 0.5f + 0.5f) * 255.f), 0l, 255l));
            out[idx + 3] = uint8_t(std::clamp(std::lround((pdy / 1.25f * 0.5f + 0.5f) * 255.f), 0l, 255l));
        }
    }
    return out;
}

void setSampler(GLuint prog, const char *name, GLint unit) {
    GLint loc = glGetUniformLocation(prog, name);
    if (loc >= 0)
        glUniform1i(loc, unit);
}

struct VoyageUbo {
    tank::voyage::M4 viewProj;
    tank::voyage::M4 invViewProj;
    tank::voyage::M4 model;
    std::array<tank::voyage::M4, tank::voyage::TurtleJointCount> joints;
    std::array<float, 4> eye;
    std::array<float, 4> origin;
    std::array<float, 4> reef;
};
static_assert(sizeof(VoyageUbo) == 64 * 15 + 16 * 3);

} // namespace

struct GlesRenderer::Impl {
    int viewW = 1280, viewH = 800;
    int sceneW = 0, sceneH = 0;
    int bgW = 0, bgH = 0;
    float currentScale = 0.72f;
    bool useFloatTargets = true;
    std::vector<tank::Vertex> dynScratch;

    // Shared programs (specialized per-biome world shaders minimize Adreno 506 register pressure).
    GLuint progZero = 0, progBg = 0, progCopy = 0, progStaticLayer = 0, progWorldMangrove = 0, progWorldKelp = 0, progWorldReef = 0;
    GLuint progReefBake = 0, progShoal = 0, progComposite = 0, progOverlay = 0;
    GLuint emptyVao = 0;
    GLuint noiseTex = 0, causticTex = 0;

    // Cached uniform locations (zero glGetUniformLocation per frame).
    struct WorldUniforms {
        GLint screen = -1, cam = -1, set = -1, bio = -1, invScene = -1, layer = -1;
    };
    WorldUniforms uWorldMangrove, uWorldKelp, uWorldReef;
    GLint uBgScreen = -1, uBgCam = -1, uBgSet = -1, uBgBio = -1;
    GLint uCopyScreen = -1, uCopyBio = -1;
    GLint uStaticScreen = -1, uStaticBio = -1;
    GLint uShoalCam = -1;
    GLint uReefBakeCam = -1, uReefBakeDims = -1, uReefBakeBio = -1;
    GLint uCompScreen = -1, uCompCam = -1, uCompSet = -1, uCompBio = -1;
    GLint uOverlayScreen = -1;

    // HDR scene + background textures + dedicated FBOs for baked static layers (no FBO attachment mutation!)
    GLuint bgFbo = 0, bgTex = 0;
    GLuint sceneFbo = 0, sceneTex = 0, sceneDepthRbo = 0;
    GLuint staticBgFbo = 0, staticFgFbo = 0, staticBgTex = 0, staticFgTex = 0;
    uint64_t bakedRev = 0;
    bool hasStaticBg = false, hasStaticFg = false;
    uint64_t bgFrameCounter = 0;
    int lastBgBiome = -1;

    // Sunlit Reef one-shot MRT bake buffers
    GLuint reefBakeFbo = 0;
    GLuint rockGeoTex = 0, rockNormTex = 0, rockMatTex = 0, rockBgTex = 0;
    struct ReefCacheKey {
        int w{}, h{};
        float cx{}, cy{}, vw{}, vh{}, seed{};
        bool valid = false;
    } reefCache;

    // Ring-buffered dynamic VBOs prevent mid-frame Freedreno overwrite stalls between worldMid & worldFg.
    static constexpr size_t kVboRing = 4;
    GLuint worldVao = 0, worldStaticVbo = 0;
    std::array<GLuint, kVboRing> worldDynVbo{};
    std::array<size_t, kVboRing> worldDynCap{};
    size_t worldStaticCap = 0;
    size_t dynRingSlot = 0;
    std::weak_ptr<const std::vector<tank::Vertex>> uploadedStatic;

    // Ring-buffered instanced shoal buffers (shared fish index buffer with Open Voyage)
    GLuint shoalVao = 0, schoolIbo = 0;
    std::array<GLuint, kVboRing> shoalInstVbo{};
    std::array<size_t, kVboRing> shoalInstCap{};
    size_t shoalRingSlot = 0;
    GLsizei schoolIndexCount = 0;

    // Touch overlay buffers
    GLuint overlayVao = 0, overlayVbo = 0;
    size_t overlayCap = 0;

    // Open Voyage 3D resources (lazily initialized when first entering Open Voyage)
    struct VoyageGl {
        bool attempted = false;
        bool ready = false;
        bool turtleLoaded = false;
        GLuint progBackdrop = 0, progCreature = 0, progSeabed = 0, progCoral = 0, progRelief = 0, progFish = 0,
               progSnow = 0;
        GLint uCoralOverhead = -1, uReliefOverhead = -1;
        GLuint ubo = 0;
        GLuint turtleVao = 0, turtleVbo = 0, turtleIbo = 0;
        GLsizei turtleIndexCount = 0;
        GLuint albedoTex = 0, materialTex = 0, surfaceTex = 0;
        GLuint gridVao = 0, gridIbo = 0;
        GLsizei bedIndexCount = 0, rockIndexCount = 0;
        GLuint coralVao = 0, coralInstVbo = 0;
        GLuint fishVao = 0;
        GLuint reliefFbo = 0, reliefTex = 0, reliefDepthRbo = 0;
        static constexpr int kReliefPixels = 256; // Compact relief map for Adreno 506
        static constexpr int kBedCells = 32;      // 4 x 32x32 (2.25x fewer tris than 48x48)
        tank::voyage::Reef reef;
        std::vector<tank::voyage::Outcrop> rockScratch;
        std::array<tank::V3, tank::voyage::TurtleJointCount> pivots{};
        std::array<tank::V3, 2> tipRest{}, lastTip{};
        float lastTipTime = -1.f, wakeStrength = 0.f;
        std::array<float, 5> wake{-1.f, -1.f, -1.f, -1.f, 0.f};
    } sea;

    GLuint createTex2D(int w, int h, GLenum internalFmt, GLenum fmt, GLenum type, GLenum filter, GLenum wrap) {
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GLint(internalFmt), w, h, 0, fmt, type, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GLint(filter));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GLint(filter));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GLint(wrap));
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GLint(wrap));
        return tex;
    }

    void unbindTextureUnits() {
        for (int u = 0; u <= 6; ++u) {
            glActiveTexture(GLenum(GL_TEXTURE0 + u));
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        glActiveTexture(GL_TEXTURE0);
    }

    void destroySceneTargets() {
        GLuint fbos[] = {bgFbo, sceneFbo, reefBakeFbo, staticBgFbo, staticFgFbo};
        glDeleteFramebuffers(5, fbos);
        bgFbo = sceneFbo = reefBakeFbo = staticBgFbo = staticFgFbo = 0;
        GLuint texs[] = {bgTex, sceneTex, rockGeoTex, rockNormTex, rockMatTex, rockBgTex, staticBgTex, staticFgTex};
        glDeleteTextures(8, texs);
        bgTex = sceneTex = rockGeoTex = rockNormTex = rockMatTex = rockBgTex = staticBgTex = staticFgTex = 0;
        if (sceneDepthRbo) {
            glDeleteRenderbuffers(1, &sceneDepthRbo);
            sceneDepthRbo = 0;
        }
        reefCache.valid = false;
        bakedRev = 0;
        hasStaticBg = hasStaticFg = false;
        lastBgBiome = -1;
    }

    bool createSceneTargets(int w, int h) {
        destroySceneTargets();
        sceneW = w;
        sceneH = h;
        bgW = std::max(160, w / 2);
        bgH = std::max(100, h / 2);

        auto tryFormat = [&](GLenum sceneInternal, GLenum sceneFmt, GLenum sceneType,
                             GLenum hdrInternal, GLenum hdrType) -> bool {
            // Half-resolution background buffer cuts background fragment work 4x.
            bgTex = createTex2D(bgW, bgH, hdrInternal, GL_RGBA, hdrType, GL_LINEAR, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &bgFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, bgFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bgTex, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                destroySceneTargets();
                return false;
            }
            sceneTex = createTex2D(w, h, sceneInternal, sceneFmt, sceneType, GL_LINEAR, GL_CLAMP_TO_EDGE);
            glGenRenderbuffers(1, &sceneDepthRbo);
            glBindRenderbuffer(GL_RENDERBUFFER, sceneDepthRbo);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, w, h);
            glGenFramebuffers(1, &sceneFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sceneTex, 0);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepthRbo);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                destroySceneTargets();
                return false;
            }
            // Sunlit Reef 4-attachment MRT bake FBO.
            rockGeoTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_NEAREST, GL_CLAMP_TO_EDGE);
            rockNormTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_NEAREST, GL_CLAMP_TO_EDGE);
            rockMatTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_NEAREST, GL_CLAMP_TO_EDGE);
            rockBgTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_NEAREST, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &reefBakeFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, reefBakeFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, rockGeoTex, 0);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, rockNormTex, 0);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, rockMatTex, 0);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT3, GL_TEXTURE_2D, rockBgTex, 0);
            GLenum bufs[4] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3};
            glDrawBuffers(4, bufs);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                destroySceneTargets();
                return false;
            }
            // Dedicated FBOs for cached static background/foreground layers (zero FBO attachment mutation).
            staticBgTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_LINEAR, GL_CLAMP_TO_EDGE);
            staticFgTex = createTex2D(w, h, hdrInternal, GL_RGBA, hdrType, GL_LINEAR, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &staticBgFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, staticBgFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, staticBgTex, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                destroySceneTargets();
                return false;
            }
            glGenFramebuffers(1, &staticFgFbo);
            glBindFramebuffer(GL_FRAMEBUFFER, staticFgFbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, staticFgTex, 0);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                destroySceneTargets();
                return false;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            return true;
        };

        // Prefer 32-bit packed HDR (GL_R11F_G11F_B10F) for sceneTex: half the GMEM/bandwidth of RGBA16F.
        if (tryFormat(GL_R11F_G11F_B10F, GL_RGB, GL_UNSIGNED_INT_10F_11F_11F_REV, GL_RGBA16F, GL_HALF_FLOAT)) {
            useFloatTargets = true;
            return true;
        }
        if (tryFormat(GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_RGBA16F, GL_HALF_FLOAT)) {
            useFloatTargets = true;
            return true;
        }
        useFloatTargets = false;
        return tryFormat(GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_RGBA8, GL_UNSIGNED_BYTE);
    }

    void initSchoolIndices() {
        std::vector<uint16_t> indices;
        for (uint16_t i = 72; i < 84; i += 3) {
            indices.insert(indices.end(), {i, uint16_t(i + 1), uint16_t(i + 2), i, uint16_t(i + 2), uint16_t(i + 1)});
        }
        for (uint16_t i = 0; i < 64; ++i) {
            uint16_t j = (i % 8 == 7) ? uint16_t(i - 7) : uint16_t(i + 1);
            indices.insert(indices.end(), {i, j, uint16_t(i + 8)});
            if (i < 56)
                indices.insert(indices.end(), {uint16_t(i + 8), j, uint16_t(j + 8)});
        }
        schoolIndexCount = GLsizei(indices.size());
        glGenBuffers(1, &schoolIbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, schoolIbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(indices.size() * sizeof(uint16_t)), indices.data(),
                     GL_STATIC_DRAW);
    }

    bool initCore(int w, int h, std::string *errOut) {
        viewW = std::max(1, w);
        viewH = std::max(1, h);

        progZero = linkProgram(shaders::kFullscreenVert, shaders::kZeroFrag, errOut);
        if (!progZero) return false;
        progBg = linkProgram(shaders::kFullscreenVert, shaders::kBackgroundFrag, errOut);
        if (!progBg) return false;
        progCopy = linkProgram(shaders::kFullscreenVert, shaders::kCopyFrag, errOut);
        if (!progCopy) return false;
        progStaticLayer = linkProgram(shaders::kFullscreenVert, shaders::kStaticLayerFrag, errOut);
        if (!progStaticLayer) return false;
        progWorldMangrove = linkProgram(shaders::kWorldVert, shaders::kWorldMangroveFrag, errOut);
        if (!progWorldMangrove) return false;
        progWorldKelp = linkProgram(shaders::kWorldVert, shaders::kWorldKelpFrag, errOut);
        if (!progWorldKelp) return false;
        progWorldReef = linkProgram(shaders::kWorldVert, shaders::kWorldReefFrag, errOut);
        if (!progWorldReef) return false;
        progReefBake = linkProgram(shaders::kFullscreenVert, shaders::kReefBakeFrag, errOut);
        if (!progReefBake) return false;
        progShoal = linkProgram(shaders::kShoalVert, shaders::kShoalFrag, errOut);
        if (!progShoal) return false;
        progComposite = linkProgram(shaders::kFullscreenVert, shaders::kCompositeFrag, errOut);
        if (!progComposite) return false;
        progOverlay = linkProgram(shaders::kOverlayVert, shaders::kOverlayFrag, errOut);
        if (!progOverlay) return false;

        glUseProgram(progBg);
        setSampler(progBg, "uNoiseField", 1);
        setSampler(progBg, "uRockGeo", 2);
        setSampler(progBg, "uRockBg", 5);

        glUseProgram(progCopy);
        setSampler(progCopy, "uSrc", 0);
        setSampler(progCopy, "uLayer", 2);
        setSampler(progCopy, "uCausticTex", 6);

        glUseProgram(progStaticLayer);
        setSampler(progStaticLayer, "uLayer", 0);
        setSampler(progStaticLayer, "uCausticTex", 6);

        glUseProgram(progWorldMangrove);
        setSampler(progWorldMangrove, "uBackground", 0);
        setSampler(progWorldMangrove, "uNoiseField", 1);

        glUseProgram(progWorldKelp);
        setSampler(progWorldKelp, "uBackground", 0);
        setSampler(progWorldKelp, "uNoiseField", 1);

        glUseProgram(progWorldReef);
        setSampler(progWorldReef, "uNoiseField", 1);
        setSampler(progWorldReef, "uRockGeo", 2);
        setSampler(progWorldReef, "uRockNorm", 3);
        setSampler(progWorldReef, "uRockMat", 4);
        setSampler(progWorldReef, "uRockBg", 5);
        setSampler(progWorldReef, "uCausticTex", 6);

        glUseProgram(progComposite);
        setSampler(progComposite, "uScene", 0);
        glUseProgram(0);

        auto queryWorldUniforms = [](GLuint p) {
            return WorldUniforms{
                glGetUniformLocation(p, "uScreen"), glGetUniformLocation(p, "uCamera"),
                glGetUniformLocation(p, "uSettings"), glGetUniformLocation(p, "uBiome"),
                glGetUniformLocation(p, "uInvScene"), glGetUniformLocation(p, "uLayer"),
            };
        };
        uWorldMangrove = queryWorldUniforms(progWorldMangrove);
        uWorldKelp = queryWorldUniforms(progWorldKelp);
        uWorldReef = queryWorldUniforms(progWorldReef);
        uBgScreen = glGetUniformLocation(progBg, "uScreen");
        uBgCam = glGetUniformLocation(progBg, "uCamera");
        uBgSet = glGetUniformLocation(progBg, "uSettings");
        uBgBio = glGetUniformLocation(progBg, "uBiome");
        uCopyScreen = glGetUniformLocation(progCopy, "uScreen");
        uCopyBio = glGetUniformLocation(progCopy, "uBiome");
        uStaticScreen = glGetUniformLocation(progStaticLayer, "uScreen");
        uStaticBio = glGetUniformLocation(progStaticLayer, "uBiome");
        uShoalCam = glGetUniformLocation(progShoal, "uCamera");
        uReefBakeCam = glGetUniformLocation(progReefBake, "uCamera");
        uReefBakeDims = glGetUniformLocation(progReefBake, "uDims");
        uReefBakeBio = glGetUniformLocation(progReefBake, "uBiome");
        uCompScreen = glGetUniformLocation(progComposite, "uScreen");
        uCompCam = glGetUniformLocation(progComposite, "uCamera");
        uCompSet = glGetUniformLocation(progComposite, "uSettings");
        uCompBio = glGetUniformLocation(progComposite, "uBiome");
        uOverlayScreen = glGetUniformLocation(progOverlay, "uScreen");

        glGenVertexArrays(1, &emptyVao);

        auto noise = buildNoiseTexture(256);
        glGenTextures(1, &noiseTex);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 256, 256, 0, GL_RGBA, GL_UNSIGNED_BYTE, noise.data());
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

        // Prebaked 256x256 tileable Voronoi-edge caustic texture (replaces 60-cycle shader loops).
        {
            constexpr int N = 256, cells = 8;
            std::array<std::array<float, 2>, cells * cells> pts{};
            for (int cy = 0; cy < cells; ++cy)
                for (int cx = 0; cx < cells; ++cx) {
                    uint32_t h1 = uint32_t(cx) * 374761393u + uint32_t(cy) * 668265263u + 13u;
                    h1 = (h1 ^ (h1 >> 13)) * 1274126177u;
                    uint32_t h2 = h1 * 1664525u + 1013904223u;
                    pts[size_t(cy * cells + cx)] = {0.15f + 0.70f * float(h1 & 0xffffu) / 65535.f,
                                                    0.15f + 0.70f * float(h2 & 0xffffu) / 65535.f};
                }
            std::vector<uint8_t> caust(size_t(N) * N);
            for (int y = 0; y < N; ++y) {
                float fy = (float(y) + 0.5f) / float(N) * float(cells);
                int iy = int(std::floor(fy));
                for (int x = 0; x < N; ++x) {
                    float fx = (float(x) + 0.5f) / float(N) * float(cells);
                    int ix = int(std::floor(fx));
                    float d1 = 9.f, d2 = 9.f;
                    for (int dy = -1; dy <= 1; ++dy)
                        for (int dx = -1; dx <= 1; ++dx) {
                            int gx = (ix + dx + cells) % cells;
                            int gy = (iy + dy + cells) % cells;
                            const auto &pt = pts[size_t(gy * cells + gx)];
                            float rx = float(ix + dx) + pt[0] - fx;
                            float ry = float(iy + dy) + pt[1] - fy;
                            float d = std::sqrt(rx * rx + ry * ry);
                            if (d < d1) { d2 = d1; d1 = d; }
                            else if (d < d2) { d2 = d; }
                        }
                    float edge = std::exp(-7.5f * (d2 - d1));
                    caust[size_t(y * N + x)] = uint8_t(std::clamp(std::lround(edge * 255.f), 0l, 255l));
                }
            }
            glGenTextures(1, &causticTex);
            glBindTexture(GL_TEXTURE_2D, causticTex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, N, N, 0, GL_RED, GL_UNSIGNED_BYTE, caust.data());
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
        }

        glGenVertexArrays(1, &worldVao);
        glGenBuffers(GLsizei(kVboRing), worldDynVbo.data());
        glGenBuffers(1, &worldStaticVbo);

        initSchoolIndices();
        glGenVertexArrays(1, &shoalVao);
        glGenBuffers(GLsizei(kVboRing), shoalInstVbo.data());
        glBindVertexArray(shoalVao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, schoolIbo);
        glBindBuffer(GL_ARRAY_BUFFER, shoalInstVbo[0]);
        for (GLuint loc = 0; loc < 3; ++loc) {
            glEnableVertexAttribArray(loc);
            glVertexAttribDivisor(loc, 1);
        }
        glBindVertexArray(0);

        glGenVertexArrays(1, &overlayVao);
        glGenBuffers(1, &overlayVbo);
        glBindVertexArray(overlayVao);
        glBindBuffer(GL_ARRAY_BUFFER, overlayVbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(OverlayVertex), reinterpret_cast<void *>(8));
        glBindVertexArray(0);

        int sw = std::max(320, int(std::lround(viewW * currentScale)));
        int sh = std::max(180, int(std::lround(viewH * currentScale)));
        if (!createSceneTargets(sw, sh)) {
            if (errOut)
                *errOut = "Failed to create GLES scene framebuffers";
            return false;
        }
        return true;
    }

    void bindWorldVbo(GLuint vbo) {
        glBindVertexArray(worldVao);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(tank::Vertex), reinterpret_cast<void *>(0));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(tank::Vertex), reinterpret_cast<void *>(8));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(tank::Vertex), reinterpret_cast<void *>(16));
    }

    void uploadWorldBuffers(const tank::Mesh &mesh, bool geomChanged, GLuint &outDynVbo, GLuint &outShoalVbo) {
        size_t dynCount = mesh.dynamicCount();
        outDynVbo = worldDynVbo[dynRingSlot];
        if (geomChanged && dynCount > 0) {
            dynRingSlot = (dynRingSlot + 1) % kVboRing;
            outDynVbo = worldDynVbo[dynRingSlot];
            const tank::Vertex *srcPtr = nullptr;
            if (!mesh.streamedVertices) {
                srcPtr = mesh.vertices.data();
            } else {
                dynScratch.resize(dynCount);
                mesh.copyDynamicVertices(dynScratch.data());
                srcPtr = dynScratch.data();
            }
            glBindBuffer(GL_ARRAY_BUFFER, outDynVbo);
            if (dynCount > worldDynCap[dynRingSlot])
                worldDynCap[dynRingSlot] = std::max(dynCount, worldDynCap[dynRingSlot] * 2);
            // Orphan previous storage to avoid Freedreno CPU/GPU sync stalls.
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(worldDynCap[dynRingSlot] * sizeof(tank::Vertex)), nullptr,
                         GL_STREAM_DRAW);
            glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(dynCount * sizeof(tank::Vertex)), srcPtr);
        }
        if (mesh.staticVertices && !mesh.staticVertices->empty()) {
            auto prev = uploadedStatic.lock();
            if (prev.get() != mesh.staticVertices.get()) {
                uploadedStatic = mesh.staticVertices;
                size_t cnt = mesh.staticVertices->size();
                glBindBuffer(GL_ARRAY_BUFFER, worldStaticVbo);
                if (cnt > worldStaticCap) {
                    worldStaticCap = cnt;
                    glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(cnt * sizeof(tank::Vertex)), mesh.staticVertices->data(),
                                 GL_STATIC_DRAW);
                } else {
                    glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(cnt * sizeof(tank::Vertex)),
                                    mesh.staticVertices->data());
                }
            }
        }
        outShoalVbo = shoalInstVbo[shoalRingSlot];
        if (geomChanged && !mesh.shoal.empty()) {
            shoalRingSlot = (shoalRingSlot + 1) % kVboRing;
            outShoalVbo = shoalInstVbo[shoalRingSlot];
            size_t cnt = mesh.shoal.size();
            glBindBuffer(GL_ARRAY_BUFFER, outShoalVbo);
            if (cnt > shoalInstCap[shoalRingSlot])
                shoalInstCap[shoalRingSlot] = std::max(cnt, shoalInstCap[shoalRingSlot] * 2);
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(shoalInstCap[shoalRingSlot] * sizeof(tank::ShoalInstance)),
                         nullptr, GL_STREAM_DRAW);
            glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(cnt * sizeof(tank::ShoalInstance)), mesh.shoal.data());
        }
    }

    void bakeSunlitReef(const FrameData &frame, const float camU[4]) {
        if (frame.biome != 4)
            return;
        if (reefCache.valid && reefCache.w == sceneW && reefCache.h == sceneH &&
            std::abs(reefCache.cx - camU[0]) < 0.01f && std::abs(reefCache.cy - camU[1]) < 0.01f &&
            std::abs(reefCache.vw - camU[2]) < 0.01f && std::abs(reefCache.vh - camU[3]) < 0.01f &&
            std::abs(reefCache.seed - frame.massifSeed) < 0.01f)
            return;

        unbindTextureUnits();
        glBindFramebuffer(GL_FRAMEBUFFER, reefBakeFbo);
        glViewport(0, 0, sceneW, sceneH);
        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glClearColor(0.f, 0.f, 0.f, 0.f);
        glClear(GL_COLOR_BUFFER_BIT);
        glUseProgram(progReefBake);
        glUniform4fv(uReefBakeCam, 1, camU);
        float dims[4] = {float(sceneW), float(sceneH), frame.camera.extent.x, 0.f};
        glUniform4fv(uReefBakeDims, 1, dims);
        float bio[4] = {4.f, frame.massifSeed, 0.f, 0.f};
        glUniform4fv(uReefBakeBio, 1, bio);
        glBindVertexArray(emptyVao);
        // Scissor into 8 horizontal strips and finish each strip so no single submission
        // ever comes close to the Linux msm/Adreno GPU hangcheck watchdog (~2 s).
        glEnable(GL_SCISSOR_TEST);
        constexpr int kStrips = 8;
        for (int s = 0; s < kStrips; ++s) {
            int y0 = (sceneH * s) / kStrips;
            int y1 = (sceneH * (s + 1)) / kStrips;
            glScissor(0, y0, sceneW, std::max(1, y1 - y0));
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glFinish();
        }
        glDisable(GL_SCISSOR_TEST);
        glBindVertexArray(0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        reefCache = {sceneW, sceneH, camU[0], camU[1], camU[2], camU[3], frame.massifSeed, true};
    }

    bool initVoyage() {
        if (sea.attempted)
            return sea.ready;
        sea.attempted = true;

        std::string err;
        auto makeVoyageProg = [&](const char *vBody, const char *fBody, bool fHasCommon) -> GLuint {
            std::string vs = std::string(shaders::kVoyageVertHeader) + vBody;
            std::string fs = fHasCommon ? (std::string(shaders::kVoyageFragHeader) + fBody) : std::string(fBody);
            GLuint p = linkProgram(vs, fs, &err);
            if (!p)
                std::cerr << "Aquarium Voyage shader error: " << err << '\n';
            return p;
        };

        sea.progBackdrop = makeVoyageProg(shaders::kVoyageBackdropVertBody, shaders::kVoyageBackdropFragBody, true);
        sea.progCreature = makeVoyageProg(shaders::kVoyageCreatureVertBody, shaders::kVoyageCreatureFragBody, true);
        sea.progSeabed = makeVoyageProg(shaders::kVoyageSeabedVertBody, shaders::kVoyageSeabedFragBody, true);
        sea.progCoral = makeVoyageProg(shaders::kVoyageCoralVertBody, shaders::kVoyageSeabedFragBody, true);
        sea.progRelief = makeVoyageProg(shaders::kVoyageCoralVertBody, shaders::kVoyageReliefFrag, false);
        sea.progFish = makeVoyageProg(shaders::kVoyageFishVertBody, shaders::kVoyageFishFragBody, true);
        sea.progSnow = makeVoyageProg(shaders::kVoyageSnowVertBody, shaders::kVoyageSnowFrag, false);
        if (!sea.progBackdrop || !sea.progCreature || !sea.progSeabed || !sea.progCoral || !sea.progRelief ||
            !sea.progFish || !sea.progSnow)
            return false;

        for (GLuint p : {sea.progBackdrop, sea.progCreature, sea.progSeabed, sea.progCoral, sea.progRelief,
                         sea.progFish, sea.progSnow}) {
            GLuint idx = glGetUniformBlockIndex(p, "VoyageFrame");
            if (idx != GL_INVALID_INDEX)
                glUniformBlockBinding(p, idx, 0);
        }
        glUseProgram(sea.progBackdrop);
        setSampler(sea.progBackdrop, "uWaves", 4);
        glUseProgram(sea.progCreature);
        setSampler(sea.progCreature, "uBaseColorMap", 1);
        setSampler(sea.progCreature, "uMaterialMap", 2);
        setSampler(sea.progCreature, "uCausticTex", 6);
        glUseProgram(sea.progSeabed);
        setSampler(sea.progSeabed, "uReliefMap", 3);
        setSampler(sea.progSeabed, "uNoiseField", 5);
        setSampler(sea.progSeabed, "uCausticTex", 6);
        glUseProgram(sea.progCoral);
        setSampler(sea.progCoral, "uReliefMap", 3);
        setSampler(sea.progCoral, "uNoiseField", 5);
        setSampler(sea.progCoral, "uCausticTex", 6);
        sea.uCoralOverhead = glGetUniformLocation(sea.progCoral, "uOverhead");
        sea.uReliefOverhead = glGetUniformLocation(sea.progRelief, "uOverhead");
        glUseProgram(0);

        glGenBuffers(1, &sea.ubo);
        glBindBuffer(GL_UNIFORM_BUFFER, sea.ubo);
        glBufferData(GL_UNIFORM_BUFFER, sizeof(VoyageUbo), nullptr, GL_DYNAMIC_DRAW);

        // Upload procedural wind-wave surface map (with mip chain).
        auto surface = tank::voyage::surfaceMap();
        glGenTextures(1, &sea.surfaceTex);
        glBindTexture(GL_TEXTURE_2D, sea.surfaceTex);
        size_t offset = 0;
        int level = 0;
        for (uint32_t d = tank::voyage::surfaceSize; d; d /= 2, ++level) {
            glTexImage2D(GL_TEXTURE_2D, level, GL_RGBA8, GLsizei(d), GLsizei(d), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                         surface.data() + offset);
            offset += size_t(d) * d * 4;
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

        // Load hero turtle mesh (gracefully optional if asset is not installed yet).
        tank::voyage::TurtleMesh mesh(tank::voyage::TurtleMesh::OptionalTag{});
        if (mesh.loaded) {
            sea.turtleLoaded = true;
            sea.pivots = mesh.pivots;
            for (const auto &vtx : mesh.vertices) {
                auto joint = vtx.joints[0];
                if (joint == tank::voyage::TTipL || joint == tank::voyage::TTipR) {
                    auto &tip = sea.tipRest[joint == tank::voyage::TTipR];
                    if (std::abs(vtx.position.z) > std::abs(tip.z))
                        tip = vtx.position;
                }
            }
            sea.turtleIndexCount = GLsizei(mesh.indices.size());
            glGenVertexArrays(1, &sea.turtleVao);
            glGenBuffers(1, &sea.turtleVbo);
            glGenBuffers(1, &sea.turtleIbo);
            glBindVertexArray(sea.turtleVao);
            glBindBuffer(GL_ARRAY_BUFFER, sea.turtleVbo);
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(mesh.vertices.size() * sizeof(tank::voyage::SkinVertex)),
                         mesh.vertices.data(), GL_STATIC_DRAW);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sea.turtleIbo);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(mesh.indices.size() * sizeof(uint32_t)),
                         mesh.indices.data(), GL_STATIC_DRAW);
            glEnableVertexAttribArray(0);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(0));
            glEnableVertexAttribArray(1);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(12));
            glEnableVertexAttribArray(2);
            glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(24));
            glEnableVertexAttribArray(3);
            glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(40));
            glEnableVertexAttribArray(4);
            glVertexAttribIPointer(4, 4, GL_UNSIGNED_BYTE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(48));
            glEnableVertexAttribArray(5);
            glVertexAttribPointer(5, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(tank::voyage::SkinVertex), reinterpret_cast<void *>(52));
            glBindVertexArray(0);

            size_t mapOff = 0;
            auto uploadMipChain = [&](GLuint &tex, GLenum internalFmt, uint32_t dim) {
                glGenTextures(1, &tex);
                glBindTexture(GL_TEXTURE_2D, tex);
                int lv = 0;
                for (uint32_t d = dim; d; d /= 2, ++lv) {
                    glTexImage2D(GL_TEXTURE_2D, lv, GLint(internalFmt), GLsizei(d), GLsizei(d), 0, GL_RGBA,
                                 GL_UNSIGNED_BYTE, mesh.maps.data() + mapOff);
                    mapOff += size_t(d) * d * 4;
                }
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            };
            uploadMipChain(sea.albedoTex, GL_SRGB8_ALPHA8, mesh.size);
            uploadMipChain(sea.materialTex, GL_RGBA8, mesh.size / 2);
        }

        // Build reduced seabed patch + quality-0 coral outcrop index buffer.
        std::vector<uint16_t> grid;
        constexpr int N = VoyageGl::kBedCells;
        constexpr int V = N + 1;
        for (int z = 0; z < N; ++z)
            for (int x = 0; x < N; ++x) {
                int i = z * V + x;
                for (int corner : {0, V, 1, 1, V, V + 1})
                    grid.push_back(uint16_t(i + corner));
            }
        sea.bedIndexCount = GLsizei(grid.size());
        auto appendFan = [&](int layer, int step) {
            for (int ring = 0; ring < 16; ring += step)
                for (int sector = 0; sector < 32; sector += step) {
                    int row = (layer * 17 + ring) * 32;
                    int i = row + sector, j = row + (sector + step) % 32, next = step * 32;
                    for (int corner : {i, i + next, j})
                        grid.push_back(uint16_t(corner));
                    if (ring + step < 16)
                        for (int corner : {j, i + next, j + next})
                            grid.push_back(uint16_t(corner));
                }
        };
        // Compact coral outcrop (main dome + 2 lobes) for Adreno 506 vertex throughput.
        appendFan(0, 2);
        for (int i = 0; i < 2; ++i)
            appendFan(1 + i, 2);
        sea.rockIndexCount = GLsizei(grid.size()) - sea.bedIndexCount;

        glGenBuffers(1, &sea.gridIbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sea.gridIbo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, GLsizeiptr(grid.size() * sizeof(uint16_t)), grid.data(), GL_STATIC_DRAW);

        glGenVertexArrays(1, &sea.gridVao);
        glBindVertexArray(sea.gridVao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sea.gridIbo);
        glBindVertexArray(0);

        glGenVertexArrays(1, &sea.coralVao);
        glGenBuffers(1, &sea.coralInstVbo);
        glBindVertexArray(sea.coralVao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sea.gridIbo);
        glBindBuffer(GL_ARRAY_BUFFER, sea.coralInstVbo);
        glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(tank::voyage::Reef::capacity * sizeof(tank::voyage::Outcrop)),
                     nullptr, GL_STREAM_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::Outcrop), reinterpret_cast<void *>(0));
        glVertexAttribDivisor(0, 1);
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(tank::voyage::Outcrop), reinterpret_cast<void *>(16));
        glVertexAttribDivisor(1, 1);
        glBindVertexArray(0);

        glGenVertexArrays(1, &sea.fishVao);
        glBindVertexArray(sea.fishVao);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, schoolIbo);
        glBindVertexArray(0);

        // 512x512 top-down reef relief map.
        GLenum rFmt = useFloatTargets ? GL_RGBA16F : GL_RGBA8;
        GLenum rType = useFloatTargets ? GL_HALF_FLOAT : GL_UNSIGNED_BYTE;
        sea.reliefTex = createTex2D(VoyageGl::kReliefPixels, VoyageGl::kReliefPixels, rFmt, GL_RGBA, rType,
                                    GL_LINEAR, GL_CLAMP_TO_EDGE);
        glGenRenderbuffers(1, &sea.reliefDepthRbo);
        glBindRenderbuffer(GL_RENDERBUFFER, sea.reliefDepthRbo);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, VoyageGl::kReliefPixels, VoyageGl::kReliefPixels);
        glGenFramebuffers(1, &sea.reliefFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, sea.reliefFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sea.reliefTex, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sea.reliefDepthRbo);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);

        sea.rockScratch.resize(tank::voyage::Reef::capacity);
        sea.ready = true;
        return true;
    }

    void drawVoyage(const tank::voyage::Journey &journey, float fishScale, RenderProfile *prof) {
        if (!initVoyage())
            return;
        using Clock = std::chrono::steady_clock;
        auto mark = [&]() {
            if (prof)
                glFinish();
            return Clock::now();
        };
        auto msBetween = [](Clock::time_point a, Clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };

        const auto &s = journey.swimmer;
        const auto &view = journey.camera;
        auto projection = view.proj;
        if (sceneW >= sceneH)
            projection.at(0, 0) *= float(sceneH) / float(sceneW);
        else
            projection.at(1, 1) *= float(sceneW) / float(sceneH);

        // Convert Vulkan clip space (Y down, Z in [0,1]) to OpenGL ES (Y up, Z in [-1,1]).
        tank::voyage::M4 vkToGl;
        vkToGl.at(1, 1) = -1.f;
        vkToGl.at(2, 2) = 2.f;
        vkToGl.at(2, 3) = -1.f;
        auto glProj = vkToGl * projection;
        auto glViewProj = glProj * view.view;
        auto vkViewProj = projection * view.view;

        bool bake = sea.reef.update(view.eye, int(s.originX()), int(s.originZ()), 0);

        VoyageUbo ubo{};
        ubo.viewProj = glViewProj;
        ubo.invViewProj = invertM4(glViewProj);
        ubo.model = tank::voyage::M4::trs(s.position, s.orientation(), 1.f);
        auto rawJoints = tank::voyage::turtlePose(s, journey.rig, sea.pivots);
        // Pre-multiply model * joint on CPU so GPU skips 10,550 mat4*mat4 multiplies!
        for (size_t j = 0; j < ubo.joints.size(); ++j)
            ubo.joints[j] = ubo.model * rawJoints[j];
        ubo.eye = {view.eye.x, view.eye.y, view.eye.z, s.time};
        ubo.origin = {s.originX(), s.originZ(), 1.f, std::clamp(fishScale, 1.f, 1.5f)};
        ubo.reef = {float(sea.reef.x), float(sea.reef.z), 1.f / float(sea.reef.mapWidth), 0.f};

        glBindBuffer(GL_UNIFORM_BUFFER, sea.ubo);
        glBufferSubData(GL_UNIFORM_BUFFER, 0, sizeof(VoyageUbo), &ubo);
        glBindBufferBase(GL_UNIFORM_BUFFER, 0, sea.ubo);

        // Track flipper tips in screen UV (0..1, top-down) for subtle composite wake.
        if (sea.turtleLoaded) {
            std::array<tank::V3, 2> tip{rawJoints[tank::voyage::TTipL].point(sea.tipRest[0]),
                                        rawJoints[tank::voyage::TTipR].point(sea.tipRest[1])};
            float dt = s.time - sea.lastTipTime;
            if (dt > 1e-4f && dt < 0.25f && sea.lastTipTime >= 0.f) {
                float rel = 0.f;
                for (int i = 0; i < 2; ++i)
                    rel = std::max(rel, tank::length(tip[size_t(i)] - sea.lastTip[size_t(i)]) / dt);
                sea.wakeStrength += (tank::clamp(rel / 1.6f) - sea.wakeStrength) * (1.f - std::exp(-9.f * dt));
            } else if (dt >= 0.25f || dt < -1e-4f) {
                sea.wakeStrength = 0.f;
            }
            sea.lastTip = tip;
            sea.lastTipTime = s.time;
            auto vp = vkViewProj * ubo.model;
            for (int i = 0; i < 2; ++i) {
                auto ndc = vp.point(tip[size_t(i)]);
                bool ahead = ndc.z > 0.f && ndc.z < 1.f;
                sea.wake[size_t(i * 2)] = ahead ? ndc.x * 0.5f + 0.5f : -1.f;
                sea.wake[size_t(i * 2 + 1)] = ahead ? ndc.y * 0.5f + 0.5f : -1.f;
            }
            sea.wake[4] = sea.wakeStrength;
        }

        auto t0 = mark();
        if (bake) {
            uint32_t count = 0;
            for (const auto &r : sea.reef.rocks) {
                if (std::abs(r.x - float(sea.reef.x)) < float(sea.reef.mapWidth) * 0.5f + 2.f &&
                    std::abs(r.z - float(sea.reef.z)) < float(sea.reef.mapWidth) * 0.5f + 2.f)
                    sea.rockScratch[count++] = r;
            }
            glBindFramebuffer(GL_FRAMEBUFFER, sea.reliefFbo);
            glViewport(0, 0, VoyageGl::kReliefPixels, VoyageGl::kReliefPixels);
            glDisable(GL_BLEND);
            glEnable(GL_DEPTH_TEST);
            glDepthMask(GL_TRUE);
            glDepthFunc(GL_LESS);
            glClearColor(0.f, 0.f, 0.f, 0.f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            if (count > 0) {
                glBindBuffer(GL_ARRAY_BUFFER, sea.coralInstVbo);
                glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(count * sizeof(tank::voyage::Outcrop)),
                                sea.rockScratch.data());
                glUseProgram(sea.progRelief);
                glUniform1f(sea.uReliefOverhead, 1.f);
                glBindVertexArray(sea.coralVao);
                glDrawElementsInstanced(GL_TRIANGLES, sea.rockIndexCount, GL_UNSIGNED_SHORT,
                                        reinterpret_cast<void *>(size_t(sea.bedIndexCount) * sizeof(uint16_t)),
                                        GLsizei(count));
            }
            GLenum rDepth = GL_DEPTH_ATTACHMENT;
            glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &rDepth);
        }
        auto t1 = mark();
        if (prof) prof->vReliefMs += msBetween(t0, t1);

        glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
        glViewport(0, 0, sceneW, sceneH);
        glDisable(GL_CULL_FACE);
        glDisable(GL_BLEND);
        glEnable(GL_DEPTH_TEST);
        glDepthMask(GL_TRUE);
        glDepthFunc(GL_LESS);
        glClearColor(0.f, 0.f, 0.f, 1.f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // 1. Hero turtle (skinned PBR) — drawn FIRST to populate Early-Z
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, causticTex);
        if (sea.turtleLoaded) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, sea.albedoTex);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, sea.materialTex);
            glUseProgram(sea.progCreature);
            glBindVertexArray(sea.turtleVao);
            glDrawElements(GL_TRIANGLES, sea.turtleIndexCount, GL_UNSIGNED_INT, nullptr);
        }
        auto t2 = mark();
        if (prof) prof->vTurtleMs += msBetween(t1, t2);

        // 2. Visible coral outcrops (frustum-culled using Vulkan VP planes)
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, sea.reliefTex);
        uint32_t visCount = sea.reef.visible(sea.rockScratch.data(), vkViewProj);
        if (visCount > 0) {
            glBindBuffer(GL_ARRAY_BUFFER, sea.coralInstVbo);
            glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(visCount * sizeof(tank::voyage::Outcrop)),
                            sea.rockScratch.data());
            glUseProgram(sea.progCoral);
            glUniform1f(sea.uCoralOverhead, 0.f);
            glBindVertexArray(sea.coralVao);
            glDrawElementsInstanced(GL_TRIANGLES, sea.rockIndexCount, GL_UNSIGNED_SHORT,
                                    reinterpret_cast<void *>(size_t(sea.bedIndexCount) * sizeof(uint16_t)),
                                    GLsizei(visCount));
        }
        auto t3 = mark();
        if (prof) prof->vCoralMs += msBetween(t2, t3);

        // 3. Seabed patches (4 x 32x32)
        glUseProgram(sea.progSeabed);
        glBindVertexArray(sea.gridVao);
        glDrawElementsInstanced(GL_TRIANGLES, sea.bedIndexCount, GL_UNSIGNED_SHORT, nullptr, 4);
        auto t4 = mark();
        if (prof) prof->vBedMs += msBetween(t3, t4);

        // 4. Reef fish schools (32 instances)
        glUseProgram(sea.progFish);
        glBindVertexArray(sea.fishVao);
        glDrawElementsInstanced(GL_TRIANGLES, schoolIndexCount, GL_UNSIGNED_SHORT, nullptr, 32);
        auto t5 = mark();
        if (prof) prof->vFishMs += msBetween(t4, t5);

        // 5. Backdrop drawn LAST at z=0.9999 with GL_LEQUAL so Early-Z skips ~75% of pixels!
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D, sea.surfaceTex);
        glUseProgram(sea.progBackdrop);
        glBindVertexArray(emptyVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        auto t6 = mark();
        if (prof) prof->vBackMs += msBetween(t5, t6);

        // 6. Marine snow (256 particles, depth-tested alpha blended)
        glDepthFunc(GL_LESS);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(sea.progSnow);
        glBindVertexArray(emptyVao);
        glDrawArraysInstanced(GL_TRIANGLES, 0, 6, 256);
        glDepthMask(GL_TRUE);
        glDisable(GL_DEPTH_TEST);
        glBindVertexArray(0);
        GLenum sDepth = GL_DEPTH_ATTACHMENT;
        glInvalidateFramebuffer(GL_FRAMEBUFFER, 1, &sDepth);
        auto t7 = mark();
        if (prof) prof->vSnowMs += msBetween(t6, t7);
    }

    void drawWorldMesh(const tank::Mesh &mesh, int biome, const float screenU[4], const float camU[4],
                       const float settingsU[4], const float biomeU[4], bool premultAlphaBake) {
        if (mesh.vertexCount() == 0 && mesh.shoal.empty())
            return;
        GLuint curDynVbo = 0, curShoalVbo = 0;
        uploadWorldBuffers(mesh, true, curDynVbo, curShoalVbo);
        glEnable(GL_BLEND);
        if (premultAlphaBake)
            glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, bgTex);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, noiseTex);
        if (premultAlphaBake && biome == 4) {
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, rockGeoTex);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, rockNormTex);
            glActiveTexture(GL_TEXTURE4);
            glBindTexture(GL_TEXTURE_2D, rockMatTex);
            glActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_2D, rockBgTex);
        }
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, causticTex);

        GLuint activeWorldProg = biome == 7 ? progWorldMangrove
                               : biome == 5 ? progWorldKelp
                                            : progWorldReef;
        const WorldUniforms &wu = biome == 7 ? uWorldMangrove
                                : biome == 5 ? uWorldKelp
                                             : uWorldReef;

        bool worldBound = false;
        GLuint boundVbo = 0;
        mesh.forEachDraw([&](tank::Mesh::Draw d) {
            if (d.school) {
                if (mesh.shoal.empty() || d.count == 0)
                    return;
                glUseProgram(progShoal);
                glUniform4fv(uShoalCam, 1, camU);
                glBindVertexArray(shoalVao);
                glBindBuffer(GL_ARRAY_BUFFER, curShoalVbo);
                size_t base = size_t(d.first) * sizeof(tank::ShoalInstance);
                glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, sizeof(tank::ShoalInstance),
                                      reinterpret_cast<void *>(base + 0));
                glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(tank::ShoalInstance),
                                      reinterpret_cast<void *>(base + 16));
                glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(tank::ShoalInstance),
                                      reinterpret_cast<void *>(base + 32));
                glDrawElementsInstanced(GL_TRIANGLES, schoolIndexCount, GL_UNSIGNED_SHORT, nullptr, GLsizei(d.count));
                worldBound = false;
                boundVbo = 0;
                return;
            }
            if (d.count == 0)
                return;
            if (!worldBound) {
                glUseProgram(activeWorldProg);
                if (wu.screen >= 0) glUniform4fv(wu.screen, 1, screenU);
                if (wu.cam >= 0) glUniform4fv(wu.cam, 1, camU);
                if (wu.set >= 0) glUniform4fv(wu.set, 1, settingsU);
                if (wu.bio >= 0) glUniform4fv(wu.bio, 1, biomeU);
                if (wu.invScene >= 0) glUniform2f(wu.invScene, 1.f / float(sceneW), 1.f / float(sceneH));
                worldBound = true;
            }
            GLuint srcVbo = d.cached ? worldStaticVbo : curDynVbo;
            if (srcVbo != boundVbo) {
                bindWorldVbo(srcVbo);
                boundVbo = srcVbo;
            }
            glUniform1f(wu.layer, float(d.layerPercent) * 0.01f);
            glDrawArrays(GL_TRIANGLES, GLint(d.first), GLsizei(d.count));
        });
        glBindVertexArray(0);
    }

    void drawStaticLayerQuad(GLuint tex, float layerRole, const float screenU[4], const float biomeU[4]) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, tex);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, causticTex);
        glUseProgram(progStaticLayer);
        float layerScreen[4] = {screenU[0], screenU[1], screenU[2], layerRole};
        glUniform4fv(uStaticScreen, 1, layerScreen);
        glUniform4fv(uStaticBio, 1, biomeU);
        glBindVertexArray(emptyVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindVertexArray(0);
    }

    void drawFrame(const FrameData &frame, const std::vector<OverlayVertex> &overlay, float fishScale, GLuint targetFbo,
                   RenderProfile *prof) {
        using Clock = std::chrono::steady_clock;
        auto mark = [&]() {
            if (prof)
                glFinish();
            return Clock::now();
        };
        auto msBetween = [](Clock::time_point a, Clock::time_point b) {
            return std::chrono::duration<double, std::milli>(b - a).count();
        };
        float desiredScale = std::clamp(frame.renderScale, 0.5f, 1.f);
        int desiredW = std::clamp(int(std::lround(viewW * desiredScale)), std::min(320, viewW), viewW);
        int desiredH = std::clamp(int(std::lround(viewH * desiredScale)), std::min(180, viewH), viewH);
        if (desiredW != sceneW || desiredH != sceneH) {
            currentScale = desiredScale;
            createSceneTargets(desiredW, desiredH);
        }

        const auto &water = tank::paletteAt(frame.palette).water;
        float screenU[4] = {float(viewW), float(viewH), frame.time, frame.fade};
        float camU[4] = {frame.camera.centre.x, frame.camera.centre.y, float(viewW) / frame.camera.scale(),
                         float(viewH) / frame.camera.scale()};
        float settingsU[4] = {water.r, water.g, water.b, frame.camera.extent.x};
        float biomeU[4] = {float(frame.biome),
                           frame.biome == 4 ? frame.massifSeed : frame.polynyaX[0],
                           frame.biome == 4 ? 0.f : frame.polynyaX[1],
                           frame.biome == 4 ? 0.f : frame.polynyaX[2]};

        glDisable(GL_CULL_FACE);
        glDisable(GL_SCISSOR_TEST);

        if (frame.biome == tank::openVoyage && frame.journey) {
            drawVoyage(*frame.journey, fishScale, prof);
        } else {
            const bool hasBakedInput = frame.staticBakeRev != 0 && (frame.staticBgWorld || frame.staticFgWorld);
            const bool needStaticBake = hasBakedInput && (bakedRev != frame.staticBakeRev);
            if (frame.biome == 4 && (!hasBakedInput || needStaticBake)) {
                bakeSunlitReef(frame, camU);
                biomeU[3] = reefCache.valid ? 1.f : 0.f;
            }

            // Pass 1: Background water into half-res bgFbo at 15 Hz (every 2nd frame)
            auto tp0 = mark();
            const bool updateBg = needStaticBake || lastBgBiome != frame.biome || (bgFrameCounter % 2 == 0);
            ++bgFrameCounter;
            if (updateBg) {
                lastBgBiome = frame.biome;
                glBindFramebuffer(GL_FRAMEBUFFER, bgFbo);
                glViewport(0, 0, bgW, bgH);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_BLEND);
                glActiveTexture(GL_TEXTURE1);
                glBindTexture(GL_TEXTURE_2D, noiseTex);
                glActiveTexture(GL_TEXTURE2);
                glBindTexture(GL_TEXTURE_2D, rockGeoTex);
                glActiveTexture(GL_TEXTURE5);
                glBindTexture(GL_TEXTURE_2D, rockBgTex);
                glUseProgram(progBg);
                glUniform4fv(uBgScreen, 1, screenU);
                glUniform4fv(uBgCam, 1, camU);
                glUniform4fv(uBgSet, 1, settingsU);
                glUniform4fv(uBgBio, 1, biomeU);
                glBindVertexArray(emptyVao);
                glDrawArrays(GL_TRIANGLES, 0, 3);
                glBindVertexArray(0);
            }
            auto tp1 = mark();
            if (prof) prof->bgMs += msBetween(tp0, tp1);

            // One-shot bake of static background & foreground layers into dedicated FBOs.
            if (needStaticBake) {
                bakedRev = frame.staticBakeRev;
                hasStaticBg = frame.staticBgWorld && frame.staticBgWorld->vertexCount() > 0;
                hasStaticFg = frame.staticFgWorld && frame.staticFgWorld->vertexCount() > 0;
                unbindTextureUnits();
                glViewport(0, 0, sceneW, sceneH);
                glDisable(GL_DEPTH_TEST);
                glDisable(GL_BLEND);
                glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

                auto clearStaticTarget = [&](GLuint fbo) {
                    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                    glDisable(GL_BLEND);
                    glClearColor(0.f, 0.f, 0.f, 0.f);
                    glClear(GL_COLOR_BUFFER_BIT);
                    // Explicit opaque zero pass defeats Freedreno fast-clear elision before discard shaders.
                    glUseProgram(progZero);
                    glBindVertexArray(emptyVao);
                    glDrawArrays(GL_TRIANGLES, 0, 3);
                    glBindVertexArray(0);
                };

                clearStaticTarget(staticBgFbo);
                if (hasStaticBg)
                    drawWorldMesh(*frame.staticBgWorld, frame.biome, screenU, camU, settingsU, biomeU, true);

                unbindTextureUnits();
                clearStaticTarget(staticFgFbo);
                if (hasStaticFg)
                    drawWorldMesh(*frame.staticFgWorld, frame.biome, screenU, camU, settingsU, biomeU, true);
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
            }

            // Pass 2: Fused bgTex + staticBgTex into sceneFbo (1 pass instead of 2!), then dynamic & staticFg
            glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo);
            glViewport(0, 0, sceneW, sceneH);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_BLEND);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, bgTex);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, staticBgTex);
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, causticTex);
            glUseProgram(progCopy);
            float copyScreen[4] = {screenU[0], screenU[1], screenU[2], (hasBakedInput && hasStaticBg) ? 1.f : 0.f};
            glUniform4fv(uCopyScreen, 1, copyScreen);
            glUniform4fv(uCopyBio, 1, biomeU);
            glBindVertexArray(emptyVao);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);

            if (hasBakedInput) {
                auto tp2 = mark();
                if (prof) prof->copyStaticMs += msBetween(tp1, tp2);
                if (frame.worldMid)
                    drawWorldMesh(*frame.worldMid, frame.biome, screenU, camU, settingsU, biomeU, false);
                auto tp3 = mark();
                if (prof) prof->dynMidMs += msBetween(tp2, tp3);
                if (hasStaticFg)
                    drawStaticLayerQuad(staticFgTex, 1.f, screenU, biomeU);
                auto tp4 = mark();
                if (prof) prof->copyStaticMs += msBetween(tp3, tp4);
                if (frame.world)
                    drawWorldMesh(*frame.world, frame.biome, screenU, camU, settingsU, biomeU, false);
                auto tp5 = mark();
                if (prof) prof->dynFgMs += msBetween(tp4, tp5);
            } else if (frame.world) {
                drawWorldMesh(*frame.world, frame.biome, screenU, camU, settingsU, biomeU, false);
            }
        }

        // Pass 3: Composite (tone map + gamma + silt/reef light + fade, NO bloom!) into targetFbo
        auto tc0 = mark();
        glBindFramebuffer(GL_FRAMEBUFFER, targetFbo);
        glViewport(0, 0, viewW, viewH);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, sceneTex);
        glUseProgram(progComposite);
        float compCam[4] = {camU[0], camU[1], camU[2], camU[3]};
        float compBio[4] = {biomeU[0], biomeU[1], biomeU[2], 0.f};
        if (frame.biome == tank::openVoyage) {
            compCam[0] = sea.wake[0];
            compCam[1] = sea.wake[1];
            compCam[2] = sea.wake[2];
            compCam[3] = sea.wake[3];
            compBio[3] = sea.wake[4];
        }
        glUniform4fv(uCompScreen, 1, screenU);
        glUniform4fv(uCompCam, 1, compCam);
        glUniform4fv(uCompSet, 1, settingsU);
        glUniform4fv(uCompBio, 1, compBio);
        glBindVertexArray(emptyVao);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        auto tc1 = mark();
        if (prof) prof->compMs += msBetween(tc0, tc1);

        // Pass 4: Simple touch overlay menu (when visible)
        if (!overlay.empty()) {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progOverlay);
            glUniform2f(uOverlayScreen, float(viewW), float(viewH));
            glBindVertexArray(overlayVao);
            glBindBuffer(GL_ARRAY_BUFFER, overlayVbo);
            if (overlay.size() > overlayCap) {
                overlayCap = std::max(overlay.size(), overlayCap * 2);
                glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(overlayCap * sizeof(OverlayVertex)), nullptr, GL_STREAM_DRAW);
            }
            glBufferSubData(GL_ARRAY_BUFFER, 0, GLsizeiptr(overlay.size() * sizeof(OverlayVertex)), overlay.data());
            glDrawArrays(GL_TRIANGLES, 0, GLsizei(overlay.size()));
            glBindVertexArray(0);
            glDisable(GL_BLEND);
        }
        glUseProgram(0);
    }

    void destroyAll() {
        destroySceneTargets();
        for (GLuint p : {progZero, progBg, progCopy, progStaticLayer, progWorldMangrove, progWorldKelp, progWorldReef,
                         progReefBake, progShoal, progComposite, progOverlay, sea.progBackdrop, sea.progCreature,
                         sea.progSeabed, sea.progCoral, sea.progRelief, sea.progFish, sea.progSnow}) {
            if (p)
                glDeleteProgram(p);
        }
        progZero = progBg = progCopy = progStaticLayer = progWorldMangrove = progWorldKelp = progWorldReef =
            progReefBake = progShoal = progComposite = progOverlay = 0;
        sea.progBackdrop = sea.progCreature = sea.progSeabed = sea.progCoral = sea.progRelief = sea.progFish =
            sea.progSnow = 0;

        GLuint vaos[] = {emptyVao, worldVao, shoalVao, overlayVao, sea.turtleVao, sea.gridVao, sea.coralVao,
                         sea.fishVao};
        glDeleteVertexArrays(8, vaos);
        emptyVao = worldVao = shoalVao = overlayVao = sea.turtleVao = sea.gridVao = sea.coralVao = sea.fishVao = 0;

        glDeleteBuffers(GLsizei(kVboRing), worldDynVbo.data());
        glDeleteBuffers(GLsizei(kVboRing), shoalInstVbo.data());
        worldDynVbo.fill(0);
        worldDynCap.fill(0);
        shoalInstVbo.fill(0);
        shoalInstCap.fill(0);

        GLuint vbos[] = {worldStaticVbo, schoolIbo, overlayVbo, sea.ubo, sea.turtleVbo, sea.turtleIbo, sea.gridIbo,
                         sea.coralInstVbo};
        glDeleteBuffers(8, vbos);
        worldStaticVbo = schoolIbo = overlayVbo = sea.ubo = sea.turtleVbo = sea.turtleIbo = sea.gridIbo =
            sea.coralInstVbo = 0;

        GLuint texs[] = {noiseTex, causticTex, sea.albedoTex, sea.materialTex, sea.surfaceTex, sea.reliefTex};
        glDeleteTextures(6, texs);
        noiseTex = causticTex = sea.albedoTex = sea.materialTex = sea.surfaceTex = sea.reliefTex = 0;

        if (sea.reliefFbo) {
            glDeleteFramebuffers(1, &sea.reliefFbo);
            sea.reliefFbo = 0;
        }
        if (sea.reliefDepthRbo) {
            glDeleteRenderbuffers(1, &sea.reliefDepthRbo);
            sea.reliefDepthRbo = 0;
        }
        sea.attempted = sea.ready = sea.turtleLoaded = false;
    }
};

GlesRenderer::GlesRenderer() : impl_(std::make_unique<Impl>()) {}
GlesRenderer::~GlesRenderer() { shutdown(); }

bool GlesRenderer::init(int viewportWidth, int viewportHeight, std::string *errorOut) {
    shutdown();
    if (!impl_->initCore(viewportWidth, viewportHeight, errorOut)) {
        impl_->destroyAll();
        return false;
    }
    initialized_ = true;
    return true;
}

void GlesRenderer::shutdown() {
    if (initialized_ && impl_)
        impl_->destroyAll();
    initialized_ = false;
}

void GlesRenderer::resize(int viewportWidth, int viewportHeight) {
    if (!impl_)
        return;
    impl_->viewW = std::max(1, viewportWidth);
    impl_->viewH = std::max(1, viewportHeight);
}

void GlesRenderer::render(const FrameData &frame, const std::vector<OverlayVertex> &overlay, float fishScale,
                          GLuint targetFbo, RenderProfile *profile) {
    if (!initialized_ || !impl_)
        return;
    impl_->drawFrame(frame, overlay, fishScale, targetFbo, profile);
}

bool GlesRenderer::voyageMeshLoaded() const {
    return impl_ && impl_->sea.turtleLoaded;
}

std::string GlesRenderer::glInfo() const {
    const char *vendor = reinterpret_cast<const char *>(glGetString(GL_VENDOR));
    const char *renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
    const char *version = reinterpret_cast<const char *>(glGetString(GL_VERSION));
    std::string out;
    if (vendor) out += vendor;
    if (renderer) { if (!out.empty()) out += " / "; out += renderer; }
    if (version) { if (!out.empty()) out += " ("; out += version; out += ")"; }
    return out;
}

} // namespace aquarium
