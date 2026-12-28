#pragma once
#include "aquarium_engine.hpp"
#include <string>
#include <vector>

namespace aquarium {

struct OverlayVertex {
    float x, y;
    float r, g, b, a;
};

struct OverlayResult {
    bool handled = false;
    bool quitRequested = false;
};

// Simple touch-triggered translucent menu rendered with GLES 3.0 quads.
// Tap anywhere when hidden to open; auto-hides after inactivity.
class OverlayUi {
  public:
    bool visible() const { return alpha_ > 0.005f; }
    bool open() const { return open_; }
    void show();
    void hide();
    void toggle();

    void update(float dt);
    OverlayResult handleTap(float x, float y, int width, int height, AquariumEngine &engine);
    void buildMesh(int width, int height, const AquariumEngine &engine, std::vector<OverlayVertex> &out) const;

  private:
    enum class Action {
        TankMangrove,
        TankKelp,
        TankReef,
        TankVoyage,
        AutoCycle,
        SoundTheme,
        Mute,
        VolDown,
        VolUp,
        Quit,
    };
    struct Button {
        float x, y, w, h;
        Action action;
        std::string label;
        bool active = false;
        bool danger = false;
    };
    struct Layout {
        float panelX, panelY, panelW, panelH;
        std::vector<Button> buttons;
    };

    Layout layoutFor(int width, int height, const AquariumEngine &engine) const;

    bool open_ = false;
    float alpha_ = 0.f;
    float idleTimer_ = 0.f;
    static constexpr float kAutoHideSeconds = 6.5f;
};

} // namespace aquarium
