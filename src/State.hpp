// Shared state: saved data, drawing helper and sending held releases.
#pragma once
#include <Geode/Geode.hpp>
#include <array>
#include <cmath>
#include "BufferCore.hpp"

namespace tb {

inline bool g_passthrough = false; // releases we send ourselves are not buffered

struct Passthrough {
    bool previous = g_passthrough;
    Passthrough() { g_passthrough = true; }
    ~Passthrough() { g_passthrough = previous; }
};

inline Core loadCore() {
    Core c;
    auto mod = geode::Mod::get();
    for (int m = 0; m < ModeCount; ++m) {
        int64_t w = mod->getSavedValue<int64_t>(fmt::format("window-{}", m), int64_t(DEFAULT_WINDOW[m]));
        c.window[m] = static_cast<int>(std::clamp<int64_t>(w, 0, MAX_WINDOW));
        c.histogram[m] = binsFromText(mod->getSavedValue<std::string>(fmt::format("hist-{}", m), std::string()));
    }
    c.rescued = static_cast<int>(mod->getSavedValue<int64_t>("rescued", int64_t(0)));
    c.expired = static_cast<int>(mod->getSavedValue<int64_t>("expired", int64_t(0)));
    return c;
}

inline Core& core() {
    static Core instance = loadCore();
    return instance;
}

inline void save() {
    auto mod = geode::Mod::get();
    auto& c = core();
    for (int m = 0; m < ModeCount; ++m) {
        mod->setSavedValue<int64_t>(fmt::format("window-{}", m), c.window[m]);
        mod->setSavedValue<std::string>(fmt::format("hist-{}", m), binsToText(c.histogram[m]));
    }
    mod->setSavedValue<int64_t>("rescued", c.rescued);
    mod->setSavedValue<int64_t>("expired", c.expired);
}

inline bool& enabledFlag() {
    static bool on = geode::Mod::get()->getSavedValue<bool>("enabled", true);
    return on;
}
inline bool enabled() { return enabledFlag(); }

inline cocos2d::ccColor3B accent() {
    return geode::Mod::get()->getSettingValue<cocos2d::ccColor3B>("accent");
}
inline cocos2d::ccColor4F color4(cocos2d::ccColor3B c, float a = 1.f) {
    return { c.r / 255.f, c.g / 255.f, c.b / 255.f, a };
}

inline void sendRelease(GJBaseGameLayer* layer, int ch) {
    Passthrough pass;
    layer->handleButton(false, 1, ch == 0);
}

inline void releaseHeld(GJBaseGameLayer* layer) {
    for (int ch = 0; ch < 2; ++ch) {
        if (core().flush(ch)) sendRelease(layer, ch);
    }
}

inline void setEnabled(bool on) {
    enabledFlag() = on;
    geode::Mod::get()->setSavedValue<bool>("enabled", on);
    if (!on) {
        if (auto layer = PlayLayer::get()) releaseHeld(layer);
    }
}

inline cocos2d::CCDrawNode* drawNode() {
    auto draw = cocos2d::CCDrawNode::create();
    draw->setBlendFunc({ GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA });
    return draw;
}

inline void roundedRect(cocos2d::CCDrawNode* draw, float x, float y, float w, float h, float r,
                        cocos2d::ccColor4F fill, float border, cocos2d::ccColor4F line) {
    std::array<cocos2d::CCPoint, 24> points;
    float cx[4] = { x + w - r, x + r, x + r, x + w - r };
    float cy[4] = { y + h - r, y + h - r, y + r, y + r };
    for (int c = 0; c < 4; ++c) {
        for (int i = 0; i < 6; ++i) {
            float a = (c * 90.f + i * 18.f) * 3.14159265f / 180.f;
            points[23 - (c * 6 + i)] = cocos2d::CCPoint{ cx[c] + std::cos(a) * r, cy[c] + std::sin(a) * r };
        }
    }
    draw->drawPolygon(points.data(), points.size(), fill, border, line);
}

} // namespace tb
