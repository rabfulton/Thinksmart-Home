#pragma once
#include "sim/audio.hpp"
#include "sim/palette.hpp"
#include "sim/scene.hpp"
#include "sim/simulation.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

namespace aquarium {

enum class TankId : int {
    Mangrove = 0,
    Kelp = 1,
    Reef = 2,
    Voyage = 3,
    Count = 4
};

struct TankInfo {
    TankId id;
    int biomeIndex;
    int defaultPalette;
    std::string_view key;
    std::string_view label;
    std::string_view shortLabel;
};

inline constexpr std::array<TankInfo, size_t(TankId::Count)> kTanks{{
    {TankId::Mangrove, 7, 5, "mangrove", "Mangrove Roots", "MANGROVE"},
    {TankId::Kelp, 5, 5, "kelp", "Kelp Forest", "KELP"},
    {TankId::Reef, 4, 2, "reef", "Sunlit Reef", "REEF"},
    {TankId::Voyage, 9, 3, "voyage", "Open Voyage", "VOYAGE"},
}};

inline const TankInfo &tankInfo(TankId id) {
    int idx = std::clamp(int(id), 0, int(TankId::Count) - 1);
    return kTanks[size_t(idx)];
}

TankId parseTankKey(std::string_view key, TankId fallback = TankId::Mangrove);
TankId nextTank(TankId id);

struct Config {
    TankId tank = TankId::Mangrove;
    bool autoCycle = false;
    int cycleSeconds = 180; // 3 minutes between auto-cycle transitions
    tank::SoundTheme soundTheme = tank::SoundTheme::Synthesizer;
    bool muted = false;
    float volume = 0.75f;
    float renderScale = 0.60f; // Internal HDR scale (0.50..1.00)
    float fishScale = 1.24f;   // Legibility boost for 8" display
    int targetFps = 30;
};

Config loadConfig(const std::filesystem::path &path);
bool saveConfig(const std::filesystem::path &path, const Config &cfg);
std::filesystem::path defaultConfigPath();

struct FrameData {
    int biome{};
    int palette{};
    float time{};
    float fade{1.f}; // 0 = black (during tank switch), 1 = fully visible
    float renderScale{0.60f};
    bool geometryChanged{true};
    uint64_t staticBakeRev{0};
    tank::Camera camera;
    std::array<float, 3> polynyaX{.21f, .53f, .81f};
    float massifSeed{42.f};
    const tank::Mesh *world{};        // Primary dynamic mesh (foreground layer when baked)
    const tank::Mesh *worldMid{};     // Dynamic midground mesh (between staticBg and staticFg)
    const tank::Mesh *staticBgWorld{};
    const tank::Mesh *staticFgWorld{};
    const tank::voyage::Journey *journey{};
};

// Framework-agnostic aquarium engine (no SDL or Qt dependencies).
// Drives simulation, scene building, auto-cycle transitions, config persistence,
// and soundscape state updates.
class AquariumEngine {
  public:
    explicit AquariumEngine(uint32_t seed = 42);

    void applyConfig(const Config &cfg, bool immediate = true);
    const Config &config() const { return cfg_; }
    void setConfigPath(std::filesystem::path path) { configPath_ = std::move(path); }
    void persistConfig();

    void selectTank(TankId id, bool manual = true);
    void setAutoCycle(bool enabled);
    void toggleAutoCycle() { setAutoCycle(!cfg_.autoCycle); }
    void setSoundTheme(tank::SoundTheme theme);
    void cycleSoundTheme();
    void setMuted(bool muted);
    void toggleMuted() { setMuted(!cfg_.muted); }
    void setVolume(float vol);
    void adjustVolume(float delta) { setVolume(cfg_.volume + delta); }

    void setViewport(int width, int height);
    void update(float dt);
    FrameData buildFrame();

    // Synchronize a SoundscapeEngine instance with the current tank & sound settings.
    void syncAudio(tank::SoundscapeEngine &audio);
    uint64_t audioRevision() const { return audioRev_; }

    TankId activeTank() const { return activeTank_; }
    TankId displayedTank() const { return pendingSwitch_ ? targetTank_ : activeTank_; }
    float cycleRemainingSeconds() const;
    const tank::Simulation &simulation() const { return sim_; }

  private:
    void activateTank(TankId id);
    void boostCreatureLegibility();
    void bumpAudio();

    Config cfg_;
    std::filesystem::path configPath_;
    tank::Simulation sim_;
    tank::Scene sceneMid_{tank::Scene::Output::Contiguous};
    tank::Scene sceneFg_{tank::Scene::Output::Contiguous};
    tank::Scene staticBgScene_{tank::Scene::Output::Contiguous};
    tank::Scene staticFgScene_{tank::Scene::Output::Contiguous};
    tank::Camera camera_;
    TankId activeTank_ = TankId::Mangrove;
    TankId targetTank_ = TankId::Mangrove;
    bool pendingSwitch_ = false;
    float fade_ = 1.f;
    float cycleTimer_ = 0.f;
    float accum_ = 0.f;
    float audioPushAccum_ = 0.f;
    bool geometryDirty_ = true;
    bool staticLayersDirty_ = true;
    uint64_t staticBakeRev_ = 0;
    int viewW_ = 1280;
    int viewH_ = 800;
    uint32_t baseSeed_ = 42;
    uint64_t audioRev_ = 1;
    uint64_t lastSyncedAudioRev_ = 0;
};

} // namespace aquarium
