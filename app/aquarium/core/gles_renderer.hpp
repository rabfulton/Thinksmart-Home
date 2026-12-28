#pragma once
#include "aquarium_engine.hpp"
#include "overlay_ui.hpp"
#include <GLES3/gl3.h>
#include <array>
#include <memory>
#include <string>
#include <vector>

namespace aquarium {

// Self-contained OpenGL ES 3.0 renderer for the 4 ThinkSmart Aquarium tanks
// (Mangrove Roots, Kelp Forest, Sunlit Reef, Open Voyage).
// Has zero SDL2 or Qt dependencies — operates purely on the active GLES 3.0
// context and draws into targetFbo (default 0).
struct RenderProfile {
    double bgMs = 0.0;
    double copyStaticMs = 0.0;
    double dynMidMs = 0.0;
    double dynFgMs = 0.0;
    double compMs = 0.0;
    // Open Voyage sub-passes:
    double vReliefMs = 0.0;
    double vTurtleMs = 0.0;
    double vCoralMs = 0.0;
    double vBedMs = 0.0;
    double vFishMs = 0.0;
    double vBackMs = 0.0;
    double vSnowMs = 0.0;
};

class GlesRenderer {
  public:
    GlesRenderer();
    ~GlesRenderer();
    GlesRenderer(const GlesRenderer &) = delete;
    GlesRenderer &operator=(const GlesRenderer &) = delete;

    bool init(int viewportWidth, int viewportHeight, std::string *errorOut = nullptr);
    void shutdown();
    bool ready() const { return initialized_; }

    void resize(int viewportWidth, int viewportHeight);
    void render(const FrameData &frame, const std::vector<OverlayVertex> &overlay, float fishScale = 1.24f,
                GLuint targetFbo = 0, RenderProfile *profile = nullptr);

    bool voyageMeshLoaded() const;
    std::string glInfo() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    bool initialized_ = false;
};

} // namespace aquarium
