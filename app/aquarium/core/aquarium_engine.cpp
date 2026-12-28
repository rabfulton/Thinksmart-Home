#include "aquarium_engine.hpp"
#include "sim/paths.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>

namespace aquarium {

TankId parseTankKey(std::string_view key, TankId fallback) {
    for (const auto &t : kTanks)
        if (key == t.key || key == t.label)
            return t.id;
    if (key == "mangrove_roots")
        return TankId::Mangrove;
    if (key == "kelp_forest")
        return TankId::Kelp;
    if (key == "sunlit_reef")
        return TankId::Reef;
    if (key == "open_voyage")
        return TankId::Voyage;
    return fallback;
}

TankId nextTank(TankId id) {
    return TankId((int(id) + 1) % int(TankId::Count));
}

std::filesystem::path defaultConfigPath() {
    return tank::configDirectory() / "aquarium.conf";
}

Config loadConfig(const std::filesystem::path &path) {
    Config cfg;
    std::ifstream in(path);
    if (!in)
        return cfg;
    std::string line;
    while (std::getline(in, line)) {
        auto hashPos = line.find('#');
        if (hashPos != std::string::npos)
            line.erase(hashPos);
        auto eq = line.find('=');
        if (eq == std::string::npos)
            continue;
        auto trim = [](std::string s) {
            size_t a = 0, b = s.size();
            while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r'))
                ++a;
            while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r'))
                --b;
            return s.substr(a, b - a);
        };
        std::string key = trim(line.substr(0, eq));
        std::string val = trim(line.substr(eq + 1));
        if (key == "tank") {
            cfg.tank = parseTankKey(val, cfg.tank);
        } else if (key == "auto_cycle") {
            cfg.autoCycle = (val == "1" || val == "true");
        } else if (key == "cycle_seconds") {
            try {
                cfg.cycleSeconds = std::clamp(std::stoi(val), 30, 3600);
            } catch (...) {
            }
        } else if (key == "sound_theme") {
            if (auto parsed = tank::parseSoundTheme(val))
                cfg.soundTheme = *parsed;
        } else if (key == "muted") {
            cfg.muted = (val == "1" || val == "true");
        } else if (key == "volume") {
            try {
                cfg.volume = std::clamp(std::stof(val), 0.f, 1.f);
            } catch (...) {
            }
        } else if (key == "render_scale") {
            try {
                cfg.renderScale = std::clamp(std::stof(val), 0.5f, 1.f);
            } catch (...) {
            }
        } else if (key == "fish_scale") {
            try {
                cfg.fishScale = std::clamp(std::stof(val), 0.9f, 1.6f);
            } catch (...) {
            }
        } else if (key == "target_fps") {
            try {
                cfg.targetFps = std::clamp(std::stoi(val), 15, 60);
            } catch (...) {
            }
        }
    }
    return cfg;
}

bool saveConfig(const std::filesystem::path &path, const Config &cfg) {
    if (path.empty())
        return false;
    std::error_code ec;
    if (path.has_parent_path())
        std::filesystem::create_directories(path.parent_path(), ec);
    auto tmp = path;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::trunc);
        if (!out)
            return false;
        out << "# ThinkSmart Aquarium settings\n";
        out << "tank = " << tankInfo(cfg.tank).key << '\n';
        out << "auto_cycle = " << (cfg.autoCycle ? 1 : 0) << '\n';
        out << "cycle_seconds = " << std::clamp(cfg.cycleSeconds, 30, 3600) << '\n';
        out << "sound_theme = " << tank::soundThemes[size_t(cfg.soundTheme)].key << '\n';
        out << "muted = " << (cfg.muted ? 1 : 0) << '\n';
        out << "volume = " << std::clamp(cfg.volume, 0.f, 1.f) << '\n';
        out << "render_scale = " << std::clamp(cfg.renderScale, 0.5f, 1.f) << '\n';
        out << "fish_scale = " << std::clamp(cfg.fishScale, 0.9f, 1.6f) << '\n';
        out << "target_fps = " << std::clamp(cfg.targetFps, 15, 60) << '\n';
        out.flush();
        if (!out)
            return false;
    }
    std::filesystem::rename(tmp, path, ec);
    if (ec) {
        std::filesystem::remove(tmp, ec);
        return false;
    }
    return true;
}

AquariumEngine::AquariumEngine(uint32_t seed) : sim_(seed), baseSeed_(seed) {
    setViewport(1280, 800);
    activateTank(cfg_.tank);
}

void AquariumEngine::applyConfig(const Config &cfg, bool immediate) {
    cfg_ = cfg;
    cfg_.cycleSeconds = std::clamp(cfg_.cycleSeconds, 30, 3600);
    cfg_.volume = std::clamp(cfg_.volume, 0.f, 1.f);
    cfg_.renderScale = std::clamp(cfg_.renderScale, 0.5f, 1.f);
    cfg_.fishScale = std::clamp(cfg_.fishScale, 0.9f, 1.6f);
    cfg_.targetFps = std::clamp(cfg_.targetFps, 15, 60);
    if (immediate) {
        pendingSwitch_ = false;
        fade_ = 1.f;
        cycleTimer_ = 0.f;
        activateTank(cfg_.tank);
    } else if (cfg_.tank != activeTank_) {
        selectTank(cfg_.tank, false);
    }
    bumpAudio();
}

void AquariumEngine::persistConfig() {
    if (!configPath_.empty())
        saveConfig(configPath_, cfg_);
}

void AquariumEngine::setViewport(int width, int height) {
    viewW_ = std::max(1, width);
    viewH_ = std::max(1, height);
    camera_.width = viewW_;
    camera_.height = viewH_;
    float aspect = float(viewW_) / float(viewH_);
    float targetW = std::clamp(tank::worldH * aspect, 1440.f, 2400.f);
    sim_.resizeHabitat(targetW);
    camera_.extent = {sim_.width, tank::worldH};
    camera_.centre = camera_.extent * 0.5f;
    camera_.zoom = 1.f;
    camera_.clampToHabitat();
    geometryDirty_ = true;
    staticLayersDirty_ = true;
}

void AquariumEngine::boostCreatureLegibility() {
    if (tank::isDirected3dBiome(sim_.biome))
        return;
    const float boost = std::clamp(cfg_.fishScale, 0.9f, 1.6f);
    if (std::abs(boost - 1.f) < 0.01f)
        return;
    for (const auto &g : sim_.groups) {
        // Large showcase reef fish are already prominent on the 8" screen; leave them at natural size.
        if (g.species == tank::Species::Angelfish || g.species == tank::Species::Lyretail)
            continue;
        const auto &spec = tank::speciesSpec(g.species);
        float scaled = std::clamp(g.sizeGuide * boost, spec.minSize, spec.maxSize);
        sim_.updateGroupSize(g.id, scaled);
    }
}

void AquariumEngine::activateTank(TankId id) {
    activeTank_ = id;
    targetTank_ = id;
    cfg_.tank = id;
    const auto &info = tankInfo(id);
    sim_.behaviorSeed = baseSeed_ ^ uint32_t(info.biomeIndex * 2654435761u);
    sim_.setBiome(info.biomeIndex);
    if (!tank::isDirected3dBiome(info.biomeIndex)) {
        sim_.loadGroups(tank::Simulation::defaultBiomeGroups(info.biomeIndex));
        sim_.foodMotes.clear(); // Unused without feeding/nutrient view
        if (sim_.marineSnow.size() > 160)
            sim_.marineSnow.resize(160);
    }
    setViewport(viewW_, viewH_);
    boostCreatureLegibility();
    // Warm up a few steps so schools and roots start in natural mid-motion.
    for (int i = 0; i < 6; ++i)
        sim_.step(1.f / 30.f);
    accum_ = 0.f;
    geometryDirty_ = true;
    staticLayersDirty_ = true;
    bumpAudio();
}

void AquariumEngine::selectTank(TankId id, bool manual) {
    if (manual) {
        cfg_.tank = id;
        cycleTimer_ = 0.f;
    }
    if (id == activeTank_ && !pendingSwitch_) {
        if (manual)
            persistConfig();
        return;
    }
    targetTank_ = id;
    pendingSwitch_ = true;
    if (manual)
        persistConfig();
}

void AquariumEngine::setAutoCycle(bool enabled) {
    if (cfg_.autoCycle == enabled)
        return;
    cfg_.autoCycle = enabled;
    cycleTimer_ = 0.f;
    persistConfig();
}

void AquariumEngine::setSoundTheme(tank::SoundTheme theme) {
    if (cfg_.soundTheme == theme)
        return;
    cfg_.soundTheme = theme;
    bumpAudio();
    persistConfig();
}

void AquariumEngine::cycleSoundTheme() {
    int next = (int(cfg_.soundTheme) + 1) % int(tank::soundThemes.size());
    setSoundTheme(tank::SoundTheme(next));
}

void AquariumEngine::setMuted(bool muted) {
    if (cfg_.muted == muted)
        return;
    cfg_.muted = muted;
    bumpAudio();
    persistConfig();
}

void AquariumEngine::setVolume(float vol) {
    float clamped = std::clamp(std::round(vol * 20.f) / 20.f, 0.f, 1.f);
    if (std::abs(clamped - cfg_.volume) < 0.001f)
        return;
    cfg_.volume = clamped;
    if (clamped > 0.f && cfg_.muted)
        cfg_.muted = false;
    bumpAudio();
    persistConfig();
}

float AquariumEngine::cycleRemainingSeconds() const {
    if (!cfg_.autoCycle)
        return 0.f;
    return std::max(0.f, float(cfg_.cycleSeconds) - cycleTimer_);
}

void AquariumEngine::bumpAudio() {
    ++audioRev_;
}

void AquariumEngine::update(float dt) {
    dt = std::clamp(dt, 0.f, 0.1f);

    if (cfg_.autoCycle && !pendingSwitch_) {
        cycleTimer_ += dt;
        if (cycleTimer_ >= float(cfg_.cycleSeconds)) {
            cycleTimer_ = 0.f;
            selectTank(nextTank(activeTank_), false);
            cfg_.tank = targetTank_;
            persistConfig();
        }
    }

    // Smooth ~0.55s dip to dark water when switching tanks.
    constexpr float fadeSpeed = 1.85f;
    if (pendingSwitch_) {
        fade_ = std::max(0.f, fade_ - dt * fadeSpeed);
        if (fade_ <= 0.001f) {
            pendingSwitch_ = false;
            activateTank(targetTank_);
        }
    } else if (fade_ < 1.f) {
        fade_ = std::min(1.f, fade_ + dt * fadeSpeed);
    }

    // Fixed 30 Hz simulation step across all tanks with smooth sub-tick interpolation.
    constexpr float stepDt = 1.f / 30.f;
    accum_ = std::min(accum_ + dt, stepDt * 2.f);
    while (accum_ >= stepDt) {
        sim_.step(stepDt);
        accum_ -= stepDt;
    }
    geometryDirty_ = true;

    audioPushAccum_ += dt;
}

FrameData AquariumEngine::buildFrame() {
    const auto &info = tankInfo(activeTank_);
    FrameData frame;
    frame.biome = info.biomeIndex;
    frame.palette = info.defaultPalette;
    frame.time = sim_.time;
    frame.fade = fade_;
    frame.renderScale = cfg_.renderScale;
    frame.camera = camera_;
    frame.polynyaX = sim_.polynyaX;
    frame.massifSeed = float(sim_.seed % 1000u) + 0.5f;
    frame.geometryChanged = geometryDirty_;

    if (tank::isDirected3dBiome(info.biomeIndex)) {
        frame.journey = &sim_.journey;
        frame.world = nullptr;
        frame.worldMid = nullptr;
    } else {
        if (staticLayersDirty_) {
            staticBgScene_.build(sim_, camera_, 0, false, -1, info.defaultPalette, 1.f,
                                 tank::Scene::LayerPass::StaticBg);
            staticFgScene_.build(sim_, camera_, 0, false, -1, info.defaultPalette, 1.f,
                                 tank::Scene::LayerPass::StaticFg);
            staticLayersDirty_ = false;
            ++staticBakeRev_;
        }
        float fraction = std::clamp(accum_ / (1.f / 30.f), 0.f, 1.f);
        sceneMid_.build(sim_, camera_, 0, false, -1, info.defaultPalette, fraction,
                        tank::Scene::LayerPass::DynamicMid);
        sceneFg_.build(sim_, camera_, 0, false, -1, info.defaultPalette, fraction,
                       tank::Scene::LayerPass::DynamicFg);
        frame.staticBakeRev = staticBakeRev_;
        frame.staticBgWorld = &staticBgScene_.mesh;
        frame.staticFgWorld = &staticFgScene_.mesh;
        frame.worldMid = &sceneMid_.mesh;
        frame.world = &sceneFg_.mesh;
        frame.journey = nullptr;
    }
    geometryDirty_ = false;
    return frame;
}

void AquariumEngine::syncAudio(tank::SoundscapeEngine &audio) {
    const auto &info = tankInfo(activeTank_);
    if (lastSyncedAudioRev_ != audioRev_) {
        lastSyncedAudioRev_ = audioRev_;
        audio.setMix(cfg_.soundTheme, tank::defaultSoundMask(info.biomeIndex, cfg_.soundTheme));
        audio.setEnvironment(sim_.currentStrength, 1.f, info.biomeIndex, sim_.stats.schoolRush);
        audio.setEnabled(!cfg_.muted);
        audio.setVolume(cfg_.volume);
        audio.setPaused(false);
    }
    if (audioPushAccum_ >= 0.1f) {
        audioPushAccum_ = 0.f;
        audio.setEnvironment(sim_.currentStrength, 1.f, info.biomeIndex, sim_.stats.schoolRush);
    }
}

} // namespace aquarium
