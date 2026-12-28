#include "overlay_ui.hpp"
#include "bitmap_font.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace aquarium {
namespace {

void pushRect(std::vector<OverlayVertex> &out, float x, float y, float w, float h, float r, float g, float b, float a) {
    if (a <= 0.001f || w <= 0.f || h <= 0.f)
        return;
    OverlayVertex v0{x, y, r, g, b, a};
    OverlayVertex v1{x + w, y, r, g, b, a};
    OverlayVertex v2{x, y + h, r, g, b, a};
    OverlayVertex v3{x + w, y + h, r, g, b, a};
    out.insert(out.end(), {v0, v1, v2, v2, v1, v3});
}

void pushBorder(std::vector<OverlayVertex> &out, float x, float y, float w, float h, float t, float r, float g, float b,
                float a) {
    pushRect(out, x, y, w, t, r, g, b, a);
    pushRect(out, x, y + h - t, w, t, r, g, b, a);
    pushRect(out, x, y + t, t, h - 2.f * t, r, g, b, a);
    pushRect(out, x + w - t, y + t, t, h - 2.f * t, r, g, b, a);
}

void pushTextCentered(std::vector<OverlayVertex> &out, std::string_view text, float cx, float cy, float pixel,
                      float r, float g, float b, float a) {
    if (text.empty() || a <= 0.001f)
        return;
    const float charAdvance = 6.f * pixel;
    const float totalW = float(text.size()) * charAdvance - pixel;
    const float totalH = 7.f * pixel;
    float x0 = std::round(cx - totalW * 0.5f);
    float y0 = std::round(cy - totalH * 0.5f);
    for (size_t i = 0; i < text.size(); ++i) {
        auto rows = glyphRows(text[i]);
        float gx = x0 + float(i) * charAdvance;
        for (int row = 0; row < 7; ++row) {
            uint8_t bits = rows[size_t(row)];
            for (int col = 0; col < 5; ++col) {
                if (bits & (1u << (4 - col)))
                    pushRect(out, gx + float(col) * pixel, y0 + float(row) * pixel, pixel, pixel, r, g, b, a);
            }
        }
    }
}

std::string soundThemeLabel(tank::SoundTheme theme) {
    switch (theme) {
    case tank::SoundTheme::Synthesizer: return "SOUND: SYNTH";
    case tank::SoundTheme::Acoustic: return "SOUND: ACOUSTIC";
    case tank::SoundTheme::Sakura: return "SOUND: SAKURA";
    }
    return "SOUND: SYNTH";
}

} // namespace

void OverlayUi::show() {
    open_ = true;
    idleTimer_ = 0.f;
}

void OverlayUi::hide() {
    open_ = false;
    idleTimer_ = 0.f;
}

void OverlayUi::toggle() {
    if (open_)
        hide();
    else
        show();
}

void OverlayUi::update(float dt) {
    dt = std::clamp(dt, 0.f, 0.1f);
    if (open_) {
        idleTimer_ += dt;
        if (idleTimer_ >= kAutoHideSeconds)
            open_ = false;
        alpha_ = std::min(1.f, alpha_ + dt * 5.5f);
    } else {
        alpha_ = std::max(0.f, alpha_ - dt * 4.0f);
    }
}

OverlayUi::Layout OverlayUi::layoutFor(int width, int height, const AquariumEngine &engine) const {
    Layout l{};
    const float fw = float(std::max(width, 320));
    const float fh = float(std::max(height, 200));
    const float margin = std::round(std::clamp(fw * 0.025f, 16.f, 36.f));
    const float gap = 12.f;
    const float btnH = std::round(std::clamp(fh * 0.095f, 56.f, 80.f));
    const float pad = 16.f;

    l.panelW = std::min(fw - margin * 2.f, 1140.f);
    l.panelH = pad * 2.f + btnH * 2.f + gap;
    l.panelX = std::round((fw - l.panelW) * 0.5f);
    l.panelY = std::round(fh - margin - l.panelH);

    const float row1Y = l.panelY + pad;
    const float row2Y = row1Y + btnH + gap;
    const float innerW = l.panelW - pad * 2.f;

    // Row 1: 4 tanks + Auto-Cycle
    const int row1Cols = 5;
    const float w1 = (innerW - gap * float(row1Cols - 1)) / float(row1Cols);
    const TankId shown = engine.displayedTank();
    const auto &cfg = engine.config();

    const std::array<std::pair<Action, TankId>, 4> tankActions{{
        {Action::TankMangrove, TankId::Mangrove},
        {Action::TankKelp, TankId::Kelp},
        {Action::TankReef, TankId::Reef},
        {Action::TankVoyage, TankId::Voyage},
    }};
    for (int i = 0; i < 4; ++i) {
        auto [act, tid] = tankActions[size_t(i)];
        l.buttons.push_back({l.panelX + pad + float(i) * (w1 + gap), row1Y, w1, btnH, act,
                             std::string(tankInfo(tid).shortLabel), shown == tid, false});
    }
    std::string autoLabel = cfg.autoCycle ? "AUTO: ON" : "AUTO: OFF";
    l.buttons.push_back({l.panelX + pad + 4.f * (w1 + gap), row1Y, w1, btnH, Action::AutoCycle, autoLabel,
                         cfg.autoCycle, false});

    // Row 2: Sound theme (wide) | Mute | Vol- | Vol+ | Quit
    const float weights[5] = {1.75f, 1.0f, 0.72f, 0.72f, 1.05f};
    float weightSum = 0.f;
    for (float w : weights)
        weightSum += w;
    const float avail2 = innerW - gap * 4.f;
    float x = l.panelX + pad;

    auto addRow2 = [&](int idx, Action act, std::string label, bool active, bool danger) {
        float bw = avail2 * (weights[idx] / weightSum);
        l.buttons.push_back({x, row2Y, bw, btnH, act, std::move(label), active, danger});
        x += bw + gap;
    };

    char volPct[32];
    std::snprintf(volPct, sizeof(volPct), "MUTE (%d%%)", int(std::round(cfg.volume * 100.f)));
    addRow2(0, Action::SoundTheme, soundThemeLabel(cfg.soundTheme), false, false);
    addRow2(1, Action::Mute, cfg.muted ? "MUTED" : volPct, cfg.muted, false);
    addRow2(2, Action::VolDown, "VOL -", false, false);
    addRow2(3, Action::VolUp, "VOL +", false, false);
    addRow2(4, Action::Quit, "QUIT", false, true);

    return l;
}

OverlayResult OverlayUi::handleTap(float x, float y, int width, int height, AquariumEngine &engine) {
    OverlayResult res;
    if (!open_) {
        show();
        res.handled = true;
        return res;
    }

    Layout l = layoutFor(width, height, engine);
    if (x < l.panelX || x > l.panelX + l.panelW || y < l.panelY || y > l.panelY + l.panelH) {
        hide();
        res.handled = true;
        return res;
    }

    idleTimer_ = 0.f;
    for (const auto &b : l.buttons) {
        if (x >= b.x && x <= b.x + b.w && y >= b.y && y <= b.y + b.h) {
            res.handled = true;
            switch (b.action) {
            case Action::TankMangrove: engine.selectTank(TankId::Mangrove, true); hide(); break;
            case Action::TankKelp: engine.selectTank(TankId::Kelp, true); hide(); break;
            case Action::TankReef: engine.selectTank(TankId::Reef, true); hide(); break;
            case Action::TankVoyage: engine.selectTank(TankId::Voyage, true); hide(); break;
            case Action::AutoCycle: engine.toggleAutoCycle(); break;
            case Action::SoundTheme: engine.cycleSoundTheme(); break;
            case Action::Mute: engine.toggleMuted(); break;
            case Action::VolDown: engine.adjustVolume(-0.10f); break;
            case Action::VolUp: engine.adjustVolume(+0.10f); break;
            case Action::Quit: res.quitRequested = true; break;
            }
            return res;
        }
    }
    res.handled = true;
    return res;
}

void OverlayUi::buildMesh(int width, int height, const AquariumEngine &engine, std::vector<OverlayVertex> &out) const {
    out.clear();
    if (alpha_ <= 0.005f)
        return;

    const float a = alpha_;
    Layout l = layoutFor(width, height, engine);

    // Translucent dark-slate glass panel.
    pushRect(out, l.panelX, l.panelY, l.panelW, l.panelH, 0.03f, 0.07f, 0.10f, 0.80f * a);
    pushBorder(out, l.panelX, l.panelY, l.panelW, l.panelH, 2.f, 0.32f, 0.56f, 0.68f, 0.45f * a);

    const float px = std::clamp(std::floor(float(width) / 480.f), 2.f, 3.f);
    for (const auto &b : l.buttons) {
        if (b.danger) {
            pushRect(out, b.x, b.y, b.w, b.h, 0.36f, 0.11f, 0.12f, 0.90f * a);
            pushBorder(out, b.x, b.y, b.w, b.h, 2.f, 0.82f, 0.35f, 0.35f, 0.80f * a);
        } else if (b.active) {
            pushRect(out, b.x, b.y, b.w, b.h, 0.11f, 0.36f, 0.44f, 0.92f * a);
            pushBorder(out, b.x, b.y, b.w, b.h, 2.f, 0.46f, 0.88f, 0.92f, 0.90f * a);
        } else {
            pushRect(out, b.x, b.y, b.w, b.h, 0.08f, 0.15f, 0.20f, 0.84f * a);
            pushBorder(out, b.x, b.y, b.w, b.h, 1.5f, 0.36f, 0.54f, 0.64f, 0.55f * a);
        }
        float textBright = b.active ? 1.0f : 0.92f;
        pushTextCentered(out, b.label, b.x + b.w * 0.5f, b.y + b.h * 0.5f, px, textBright, textBright,
                         b.active ? 1.0f : 0.95f, 0.96f * a);
    }
}

} // namespace aquarium
