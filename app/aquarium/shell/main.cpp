#include "../core/aquarium_engine.hpp"
#include "../core/gles_renderer.hpp"
#include "../core/overlay_ui.hpp"
#include "audio_out.hpp"
#include <SDL.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace {

std::atomic<bool> gQuitSignal{false};

void handleSignal(int) {
    gQuitSignal.store(true, std::memory_order_relaxed);
}

struct CliOptions {
    bool windowed = false;
    bool noAudio = false;
    bool hasTank = false;
    aquarium::TankId tank = aquarium::TankId::Mangrove;
    bool hasSwitchTo = false;
    aquarium::TankId switchTo = aquarium::TankId::Reef;
    bool hasAutoCycle = false;
    bool autoCycle = false;
    bool hasSoundTheme = false;
    tank::SoundTheme soundTheme = tank::SoundTheme::Synthesizer;
    bool hasScale = false;
    float scale = 0.72f;
    bool hasFps = false;
    int fps = 30;
    bool hasFishScale = false;
    float fishScale = 1.24f;
    int width = 1280;
    int height = 800;
    int benchmarkFrames = 0;
    bool profilePasses = false;
    std::string screenshotPath;
    std::string configPath;
};

void printHelp() {
    std::cout << "ThinkSmart Aquarium (GLES 3.0)\n"
              << "Usage: thinksmart-aquarium [options]\n"
              << "  --tank mangrove|kelp|reef|voyage   Starting tank\n"
              << "  --auto-cycle / --no-auto-cycle     Enable or disable auto-cycling\n"
              << "  --sound-theme synthesizer|acoustic|sakura\n"
              << "  --scale 0.5..1.0                   Internal render scale (default 0.72)\n"
              << "  --fish-scale 0.9..1.6              Fish legibility scale (default 1.24)\n"
              << "  --fps 15..60                       Target frame rate (default 30)\n"
              << "  --size WxH                         Window size when windowed (default 1280x800)\n"
              << "  --windowed                         Launch in a window instead of fullscreen\n"
              << "  --no-audio                         Disable soundscape output\n"
              << "  --config PATH                      Override config file path\n"
              << "  --benchmark N                      Render N frames, print timings, exit\n"
              << "  --screenshot PATH.ppm              Save a rendered PPM frame and exit\n";
}

bool writePpm(const std::string &path, int w, int h) {
    std::vector<uint8_t> rgba(size_t(w) * size_t(h) * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;
    out << "P6\n" << w << ' ' << h << "\n255\n";
    // OpenGL glReadPixels origin is bottom-left; flip rows for top-down PPM.
    for (int y = h - 1; y >= 0; --y) {
        const uint8_t *row = rgba.data() + size_t(y) * size_t(w) * 4;
        for (int x = 0; x < w; ++x)
            out.write(reinterpret_cast<const char *>(row + size_t(x) * 4), 3);
    }
    return bool(out);
}

} // namespace

int main(int argc, char **argv) {
    CliOptions opt;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        auto nextVal = [&](const char *flag) -> std::string_view {
            if (i + 1 >= argc) {
                std::cerr << "Missing value for " << flag << '\n';
                std::exit(2);
            }
            return argv[++i];
        };
        if (arg == "--help" || arg == "-h") {
            printHelp();
            return 0;
        } else if (arg == "--windowed") {
            opt.windowed = true;
        } else if (arg == "--no-audio") {
            opt.noAudio = true;
        } else if (arg == "--auto-cycle") {
            opt.hasAutoCycle = true;
            opt.autoCycle = true;
        } else if (arg == "--no-auto-cycle") {
            opt.hasAutoCycle = true;
            opt.autoCycle = false;
        } else if (arg == "--tank") {
            opt.hasTank = true;
            opt.tank = aquarium::parseTankKey(nextVal("--tank"));
        } else if (arg == "--switch-to") {
            opt.hasSwitchTo = true;
            opt.switchTo = aquarium::parseTankKey(nextVal("--switch-to"));
        } else if (arg == "--sound-theme") {
            auto v = nextVal("--sound-theme");
            if (auto parsed = tank::parseSoundTheme(v)) {
                opt.hasSoundTheme = true;
                opt.soundTheme = *parsed;
            }
        } else if (arg == "--scale") {
            opt.hasScale = true;
            opt.scale = std::clamp(std::stof(std::string(nextVal("--scale"))), 0.5f, 1.f);
        } else if (arg == "--fish-scale") {
            opt.hasFishScale = true;
            opt.fishScale = std::clamp(std::stof(std::string(nextVal("--fish-scale"))), 0.9f, 1.6f);
        } else if (arg == "--fps") {
            opt.hasFps = true;
            opt.fps = std::clamp(std::stoi(std::string(nextVal("--fps"))), 15, 60);
        } else if (arg == "--size") {
            std::string s(nextVal("--size"));
            auto xPos = s.find('x');
            if (xPos != std::string::npos) {
                opt.width = std::clamp(std::stoi(s.substr(0, xPos)), 320, 3840);
                opt.height = std::clamp(std::stoi(s.substr(xPos + 1)), 200, 2160);
            }
        } else if (arg == "--config") {
            opt.configPath = std::string(nextVal("--config"));
        } else if (arg == "--benchmark") {
            opt.benchmarkFrames = std::max(1, std::stoi(std::string(nextVal("--benchmark"))));
        } else if (arg == "--profile-passes") {
            opt.profilePasses = true;
        } else if (arg == "--screenshot") {
            opt.screenshotPath = std::string(nextVal("--screenshot"));
        } else {
            std::cerr << "Unknown option: " << arg << '\n';
            return 2;
        }
    }

    std::signal(SIGTERM, handleSignal);
    std::signal(SIGINT, handleSignal);

    const auto cfgPath = opt.configPath.empty() ? aquarium::defaultConfigPath() : std::filesystem::path(opt.configPath);
    aquarium::Config cfg = aquarium::loadConfig(cfgPath);
    if (opt.hasTank) cfg.tank = opt.tank;
    if (opt.hasAutoCycle) cfg.autoCycle = opt.autoCycle;
    if (opt.hasSoundTheme) cfg.soundTheme = opt.soundTheme;
    if (opt.hasScale) cfg.renderScale = opt.scale;
    if (opt.hasFps) cfg.targetFps = opt.fps;
    if (opt.hasFishScale) cfg.fishScale = opt.fishScale;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << '\n';
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);

    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI;
    if (!opt.windowed && opt.benchmarkFrames == 0 && opt.screenshotPath.empty())
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

    SDL_Window *window = SDL_CreateWindow("ThinkSmart Aquarium", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                          opt.width, opt.height, flags);
    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << '\n';
        SDL_Quit();
        return 1;
    }

    SDL_GLContext glCtx = SDL_GL_CreateContext(window);
    if (!glCtx) {
        std::cerr << "SDL_GL_CreateContext (GLES 3.0) failed: " << SDL_GetError() << '\n';
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    SDL_GL_SetSwapInterval(opt.benchmarkFrames > 0 ? 0 : 1);
    SDL_ShowCursor(SDL_DISABLE);
    SDL_DisableScreenSaver();

    int drawW = opt.width, drawH = opt.height;
    SDL_GL_GetDrawableSize(window, &drawW, &drawH);
    int winW = drawW, winH = drawH;
    SDL_GetWindowSize(window, &winW, &winH);

    aquarium::GlesRenderer renderer;
    std::string glErr;
    if (!renderer.init(drawW, drawH, &glErr)) {
        std::cerr << "GlesRenderer init failed: " << glErr << '\n';
        SDL_GL_DeleteContext(glCtx);
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }

    aquarium::AquariumEngine engine(42u);
    engine.setConfigPath(cfgPath);
    engine.setViewport(drawW, drawH);
    engine.applyConfig(cfg, true);

    aquarium::OverlayUi overlay;
    std::vector<aquarium::OverlayVertex> overlayVerts;

    aquarium::MonoAudioOutput audio;
    if (!opt.noAudio && opt.benchmarkFrames == 0 && opt.screenshotPath.empty()) {
        std::string audioErr;
        if (!audio.start(42u, engine, &audioErr))
            std::cerr << "Audio unavailable (continuing muted): " << audioErr << '\n';
    }

    using Clock = std::chrono::steady_clock;
    auto prevTime = Clock::now();
    std::vector<double> frameMs;
    double sumSimMs = 0.0, sumBuildMs = 0.0, sumGpuMs = 0.0, sumSwapMs = 0.0;
    aquarium::RenderProfile rProf;
    size_t lastDynVerts = 0, lastStaticVerts = 0;
    if (opt.benchmarkFrames > 0)
        frameMs.reserve(size_t(opt.benchmarkFrames));

    bool running = true;
    int renderedFrames = 0;

    while (running && !gQuitSignal.load(std::memory_order_relaxed)) {
        const auto frameStart = Clock::now();
        float dt = std::chrono::duration<float>(frameStart - prevTime).count();
        prevTime = frameStart;
        if (opt.benchmarkFrames > 0 || !opt.screenshotPath.empty())
            dt = 1.f / float(std::max(15, engine.config().targetFps));

        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) {
                running = false;
            } else if (ev.type == SDL_WINDOWEVENT &&
                       (ev.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        ev.window.event == SDL_WINDOWEVENT_RESIZED)) {
                SDL_GL_GetDrawableSize(window, &drawW, &drawH);
                SDL_GetWindowSize(window, &winW, &winH);
                renderer.resize(drawW, drawH);
                engine.setViewport(drawW, drawH);
            } else if (ev.type == SDL_FINGERDOWN) {
                float tx = ev.tfinger.x * float(drawW);
                float ty = ev.tfinger.y * float(drawH);
                auto res = overlay.handleTap(tx, ty, drawW, drawH, engine);
                if (res.quitRequested)
                    running = false;
            } else if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT &&
                       ev.button.which != SDL_TOUCH_MOUSEID) {
                float sx = winW > 0 ? float(drawW) / float(winW) : 1.f;
                float sy = winH > 0 ? float(drawH) / float(winH) : 1.f;
                auto res = overlay.handleTap(float(ev.button.x) * sx, float(ev.button.y) * sy, drawW, drawH, engine);
                if (res.quitRequested)
                    running = false;
            } else if (ev.type == SDL_KEYDOWN) {
                switch (ev.key.keysym.sym) {
                case SDLK_ESCAPE:
                case SDLK_q: running = false; break;
                case SDLK_SPACE: overlay.toggle(); break;
                case SDLK_1: engine.selectTank(aquarium::TankId::Mangrove, true); break;
                case SDLK_2: engine.selectTank(aquarium::TankId::Kelp, true); break;
                case SDLK_3: engine.selectTank(aquarium::TankId::Reef, true); break;
                case SDLK_4: engine.selectTank(aquarium::TankId::Voyage, true); break;
                case SDLK_a: engine.toggleAutoCycle(); break;
                case SDLK_s: engine.cycleSoundTheme(); break;
                case SDLK_m: engine.toggleMuted(); break;
                case SDLK_EQUALS:
                case SDLK_PLUS: engine.adjustVolume(+0.10f); break;
                case SDLK_MINUS: engine.adjustVolume(-0.10f); break;
                default: break;
                }
            }
        }

        const auto tSim0 = Clock::now();
        engine.update(dt);
        overlay.update(dt);
        if (audio.active())
            audio.sync(engine);
        const auto tBuild0 = Clock::now();

        auto frame = engine.buildFrame();
        overlay.buildMesh(drawW, drawH, engine, overlayVerts);
        const auto tGpu0 = Clock::now();
        renderer.render(frame, overlayVerts, engine.config().fishScale, 0,
                        (opt.profilePasses && opt.benchmarkFrames > 0 && renderedFrames >= 1) ? &rProf : nullptr);
        if (opt.benchmarkFrames > 0)
            glFinish();
        const int shotFrame = opt.hasSwitchTo ? 56 : 8;
        if (!opt.screenshotPath.empty() && renderedFrames + 1 >= shotFrame) {
            glFinish();
            if (!writePpm(opt.screenshotPath, drawW, drawH)) {
                std::cerr << "Failed to write screenshot: " << opt.screenshotPath << '\n';
            } else {
                std::cout << "Saved screenshot: " << opt.screenshotPath << " (" << drawW << 'x' << drawH << ")\n";
            }
            running = false;
        }
        const auto tSwap0 = Clock::now();
        SDL_GL_SwapWindow(window);
        const auto tSwap1 = Clock::now();

        if (opt.hasSwitchTo && renderedFrames == 4)
            engine.selectTank(opt.switchTo, false);

        if (opt.benchmarkFrames > 0 && renderedFrames >= 1) {
            sumSimMs += std::chrono::duration<double, std::milli>(tBuild0 - tSim0).count();
            sumBuildMs += std::chrono::duration<double, std::milli>(tGpu0 - tBuild0).count();
            sumGpuMs += std::chrono::duration<double, std::milli>(tSwap0 - tGpu0).count();
            sumSwapMs += std::chrono::duration<double, std::milli>(tSwap1 - tSwap0).count();
            lastDynVerts = (frame.world ? frame.world->dynamicCount() : 0) +
                           (frame.worldMid ? frame.worldMid->dynamicCount() : 0);
            lastStaticVerts = (frame.staticBgWorld ? frame.staticBgWorld->dynamicCount() : 0) +
                              (frame.staticFgWorld ? frame.staticFgWorld->dynamicCount() : 0);
        }

        ++renderedFrames;
        if (!running)
            break;

        const auto frameEnd = Clock::now();
        double elapsedMs = std::chrono::duration<double, std::milli>(frameEnd - frameStart).count();
        if (opt.benchmarkFrames > 0) {
            frameMs.push_back(elapsedMs);
            if (renderedFrames >= opt.benchmarkFrames)
                break;
        } else {
            double targetMs = 1000.0 / double(std::clamp(engine.config().targetFps, 15, 60));
            double remainMs = targetMs - elapsedMs;
            if (remainMs > 1.5)
                std::this_thread::sleep_for(std::chrono::microseconds(int64_t((remainMs - 0.5) * 1000.0)));
        }
    }

    if (opt.benchmarkFrames > 0 && !frameMs.empty()) {
        // Drop frame 0 (one-time shader/bake warmup) from steady-state stats if we have >= 5 frames.
        size_t startIdx = frameMs.size() >= 5 ? 1 : 0;
        std::vector<double> steady(frameMs.begin() + ptrdiff_t(startIdx), frameMs.end());
        std::sort(steady.begin(), steady.end());
        double sum = 0.0;
        for (double ms : steady)
            sum += ms;
        double avg = sum / double(steady.size());
        double p95 = steady[size_t(std::min(steady.size() - 1, (steady.size() * 95) / 100))];
        double nSteady = double(std::max<size_t>(1, renderedFrames - 1));
        std::cout << "GL: " << renderer.glInfo() << '\n'
                  << "Tank: " << aquarium::tankInfo(engine.activeTank()).label
                  << " | Size: " << drawW << 'x' << drawH << " (scale " << engine.config().renderScale << ")"
                  << " | First: " << frameMs.front() << " ms"
                  << " | Avg: " << avg << " ms (" << (avg > 0.0 ? 1000.0 / avg : 0.0) << " fps)"
                  << " | P95: " << p95 << " ms\n"
                  << "  Breakdown: sim=" << (sumSimMs / nSteady) << "ms build=" << (sumBuildMs / nSteady)
                  << "ms gpu=" << (sumGpuMs / nSteady) << "ms swap=" << (sumSwapMs / nSteady)
                  << "ms | verts dyn=" << lastDynVerts << " static=" << lastStaticVerts << '\n';
        if (opt.profilePasses) {
            if (engine.activeTank() == aquarium::TankId::Voyage) {
                std::cout << "  GPU passes: relief=" << (rProf.vReliefMs / nSteady)
                          << "ms turtle=" << (rProf.vTurtleMs / nSteady) << "ms coral=" << (rProf.vCoralMs / nSteady)
                          << "ms bed=" << (rProf.vBedMs / nSteady) << "ms fish=" << (rProf.vFishMs / nSteady)
                          << "ms back=" << (rProf.vBackMs / nSteady) << "ms snow=" << (rProf.vSnowMs / nSteady)
                          << "ms comp=" << (rProf.compMs / nSteady) << "ms\n";
            } else {
                std::cout << "  GPU passes: bg=" << (rProf.bgMs / nSteady)
                          << "ms copy+static=" << (rProf.copyStaticMs / nSteady)
                          << "ms mid=" << (rProf.dynMidMs / nSteady) << "ms fg=" << (rProf.dynFgMs / nSteady)
                          << "ms comp=" << (rProf.compMs / nSteady) << "ms\n";
            }
        }
    }

    if (opt.benchmarkFrames == 0 && opt.screenshotPath.empty())
        engine.persistConfig();
    audio.stop();
    renderer.shutdown();
    SDL_GL_DeleteContext(glCtx);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
