#include "../core/aquarium_engine.hpp"
#include "../core/overlay_ui.hpp"
#include "../core/sim/audio.hpp"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <vector>

namespace {

#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond)) {                                                                             \
            std::cerr << "FAIL (" << __FILE__ << ":" << __LINE__ << "): " #cond << '\n';           \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

int testConfigRoundTrip() {
    auto tmp = std::filesystem::temp_directory_path() / "thinksmart-aquarium-test.conf";
    std::error_code ec;
    std::filesystem::remove(tmp, ec);

    aquarium::Config in;
    in.tank = aquarium::TankId::Reef;
    in.autoCycle = true;
    in.cycleSeconds = 180;
    in.soundTheme = tank::SoundTheme::Sakura;
    in.muted = true;
    in.volume = 0.55f;
    in.renderScale = 0.68f;
    in.fishScale = 1.30f;
    in.targetFps = 30;

    CHECK(aquarium::saveConfig(tmp, in));
    auto out = aquarium::loadConfig(tmp);
    std::filesystem::remove(tmp, ec);

    CHECK(out.tank == in.tank);
    CHECK(out.autoCycle == in.autoCycle);
    CHECK(out.cycleSeconds == in.cycleSeconds);
    CHECK(out.soundTheme == in.soundTheme);
    CHECK(out.muted == in.muted);
    CHECK(std::abs(out.volume - in.volume) < 0.01f);
    CHECK(std::abs(out.renderScale - in.renderScale) < 0.01f);
    CHECK(std::abs(out.fishScale - in.fishScale) < 0.01f);
    CHECK(out.targetFps == in.targetFps);
    return 0;
}

int testAllFourTanksAndAutoCycle() {
    aquarium::AquariumEngine engine(42u);
    engine.setViewport(1280, 800);

    for (const auto &info : aquarium::kTanks) {
        aquarium::Config cfg;
        cfg.tank = info.id;
        cfg.fishScale = 1.25f;
        engine.applyConfig(cfg, true);
        CHECK(engine.activeTank() == info.id);
        engine.update(1.f / 30.f);
        auto frame = engine.buildFrame();
        CHECK(frame.biome == info.biomeIndex);
        if (info.id == aquarium::TankId::Voyage) {
            CHECK(frame.journey != nullptr);
            CHECK(frame.world == nullptr);
        } else {
            CHECK(frame.world != nullptr);
            CHECK(frame.staticBakeRev > 0);
            CHECK(frame.staticBgWorld != nullptr && frame.staticFgWorld != nullptr);
            const size_t totalVerts = frame.world->vertexCount() +
                                      (frame.worldMid ? frame.worldMid->vertexCount() : 0) +
                                      frame.staticBgWorld->vertexCount() + frame.staticFgWorld->vertexCount();
            CHECK(totalVerts > 0 || !frame.world->shoal.empty());
        }
    }

    // Verify auto-cycle transitions from Mangrove -> Kelp cleanly with fade.
    aquarium::Config cyc;
    cyc.tank = aquarium::TankId::Mangrove;
    cyc.autoCycle = true;
    cyc.cycleSeconds = 30;
    engine.applyConfig(cyc, true);
    for (int i = 0; i < 30 * 30 + 60; ++i)
        engine.update(1.f / 30.f);
    CHECK(engine.activeTank() == aquarium::TankId::Kelp);
    return 0;
}

int testOverlayTouchInteraction() {
    aquarium::AquariumEngine engine(42u);
    engine.setViewport(1280, 800);
    aquarium::OverlayUi ui;
    CHECK(!ui.open());

    // First tap opens overlay.
    auto r1 = ui.handleTap(640.f, 400.f, 1280, 800, engine);
    CHECK(r1.handled && !r1.quitRequested && ui.open());
    ui.update(0.5f);
    std::vector<aquarium::OverlayVertex> verts;
    ui.buildMesh(1280, 800, engine, verts);
    CHECK(!verts.empty());

    // Tap outside panel hides overlay.
    auto r2 = ui.handleTap(640.f, 100.f, 1280, 800, engine);
    CHECK(r2.handled && !ui.open());

    // Selecting a biome button switches tank and closes the overlay.
    ui.show();
    auto rTank = ui.handleTap(380.f, 650.f, 1280, 800, engine);
    CHECK(rTank.handled && !rTank.quitRequested && !ui.open());
    CHECK(engine.displayedTank() == aquarium::TankId::Kelp);

    // Reopen and tap Quit (bottom-right button of panel).
    ui.show();
    auto r3 = ui.handleTap(1120.f, 725.f, 1280, 800, engine);
    CHECK(r3.handled && r3.quitRequested);
    return 0;
}

int testSoundscapeThemesAndMonoDownmix() {
    aquarium::AquariumEngine engine(42u);
    tank::SoundscapeEngine audio(48000.f, 42u);
    std::vector<float> buf(512 * 2, 0.f);

    for (auto theme : {tank::SoundTheme::Synthesizer, tank::SoundTheme::Acoustic, tank::SoundTheme::Sakura}) {
        aquarium::Config cfg;
        cfg.tank = aquarium::TankId::Mangrove;
        cfg.soundTheme = theme;
        cfg.muted = false;
        cfg.volume = 0.8f;
        engine.applyConfig(cfg, true);
        engine.syncAudio(audio);

        float peak = 0.f;
        for (int block = 0; block < 40; ++block) {
            audio.render(buf.data(), 512);
            for (size_t i = 0; i < 512; ++i) {
                float mono = 0.5f * (buf[i * 2] + buf[i * 2 + 1]);
                CHECK(std::isfinite(mono));
                peak = std::max(peak, std::abs(mono));
            }
        }
        CHECK(peak > 1e-4f);
    }
    return 0;
}

} // namespace

int main() {
    if (int rc = testConfigRoundTrip()) return rc;
    if (int rc = testAllFourTanksAndAutoCycle()) return rc;
    if (int rc = testOverlayTouchInteraction()) return rc;
    if (int rc = testSoundscapeThemesAndMonoDownmix()) return rc;
    std::cout << "All ThinkSmart Aquarium core tests passed.\n";
    return 0;
}
