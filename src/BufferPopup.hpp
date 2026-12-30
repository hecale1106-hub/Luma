#pragma once
#include <Geode/Geode.hpp>
#include <Geode/ui/GeodeUI.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/utils/general.hpp>
#include <string>
#include <vector>
#include "State.hpp"

using namespace geode::prelude;

class BufferPopup : public geode::Popup {
    static constexpr float W = 420.f, H = 284.f;
    static constexpr char const* MODES[8] = { "Cube", "Ship", "Ball", "UFO", "Wave", "Robot", "Spider", "Swing" };

    std::array<CCNode*, 4> m_pages{};
    std::array<std::vector<CCNode*>, 4> m_items{};
    std::array<CCDrawNode*, 8> m_cards{};
    std::array<CCLabelBMFont*, 8> m_values{}, m_millis{};
    std::array<SimplePlayer*, 8> m_modeIcons{};
    std::array<CCLabelBMFont*, 12> m_lines{};
    CCDrawNode* m_underline = nullptr;
    CCDrawNode* m_chart = nullptr;
    CCMenuItemSpriteExtra* m_onBtn = nullptr;
    CCMenuItemSpriteExtra* m_offBtn = nullptr;
    CCLabelBMFont* m_status = nullptr;
    CCLabelBMFont* m_savedLabel = nullptr;
    CCLabelBMFont* m_lostLabel = nullptr;
    CCLabelBMFont* m_rateLabel = nullptr;
    CCLabelBMFont* m_modeLabel = nullptr;
    CCLabelBMFont* m_fitLabel = nullptr;
    int m_mode = 0;
    int m_tab = 0;

    CCLabelBMFont* text(CCNode* parent, char const* str, char const* font, float scale,
                        float x, float y, float anchorX = 0.5f) {
        auto node = CCLabelBMFont::create(str, font);
        node->setScale(scale);
        node->setAnchorPoint({ anchorX, 0.5f });
        node->setPosition({ x, y });
        parent->addChild(node);
        return node;
    }

    CCMenuItemSpriteExtra* button(int page, char const* caption, char const* texture, float scale,
                                  SEL_MenuHandler handler, int tag, float x, float y) {
        auto sprite = ButtonSprite::create(caption, "bigFont.fnt", texture, 0.8f);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, handler);
        item->setTag(tag);
        m_buttonMenu->addChildAtPosition(item, Anchor::BottomLeft, { x, y });
        if (page >= 0) m_items[page].push_back(item);
        return item;
    }

    static SimplePlayer* makeIcon(int mode) {
        auto type = static_cast<IconType>(mode);
        auto icon = SimplePlayer::create(1);
        icon->updatePlayerFrame(GameManager::get()->activeIconForType(type), type);
        icon->setColors(tb::accent(), ccc3(255, 255, 255));
        return icon;
    }

    void buildTimes() {
        auto page = m_pages[0];
        for (int m = 0; m < 8; ++m) {
            float cx = 60.f + (m % 4) * 100.f;
            float cy = m < 4 ? 164.f : 58.f;
            m_cards[m] = tb::drawNode();
            page->addChild(m_cards[m], -1);
            auto icon = makeIcon(m);
            icon->setScale(0.62f);
            icon->setPosition({ cx, cy + 31.f });
            page->addChild(icon);
            text(page, MODES[m], "bigFont.fnt", 0.35f, cx, cy + 9.f);
            m_values[m] = text(page, "", "bigFont.fnt", 0.55f, cx, cy - 9.f);
            m_millis[m] = text(page, "", "chatFont.fnt", 0.45f, cx, cy - 31.f);
            button(0, "-", "GJ_button_04.png", 0.5f, menu_selector(BufferPopup::onStep), m * 2, cx - 31.f, cy - 31.f);
            button(0, "+", "GJ_button_01.png", 0.5f, menu_selector(BufferPopup::onStep), m * 2 + 1, cx + 31.f, cy - 31.f);
        }
    }

    void buildProfiles() {
        auto page = m_pages[1];
        text(page, "Que tan temprano se acepta un clic", "goldFont.fnt", 0.55f, W / 2, 204.f);
        char const* names[4] = { "Suave", "Normal", "Amplio", "Max" };
        char const* info[4] = { "3t / 13 ms", "6t / 25 ms", "10t / 42 ms", "16t / 67 ms" };
        for (int i = 0; i < 4; ++i) {
            float x = 66.f + i * 96.f;
            button(1, names[i], "GJ_button_01.png", 0.6f, menu_selector(BufferPopup::onPreset), i, x, 176.f);
            text(page, info[i], "chatFont.fnt", 0.5f, x, 156.f);
        }
        button(1, "Cube a los demas", "GJ_button_04.png", 0.6f, menu_selector(BufferPopup::onCopyCube), 0, W / 2, 124.f);
        button(1, "Copiar codigo", "GJ_button_04.png", 0.55f, menu_selector(BufferPopup::onCopyCode), 0, 130.f, 88.f);
        button(1, "Pegar codigo", "GJ_button_04.png", 0.55f, menu_selector(BufferPopup::onPasteCode), 0, 290.f, 88.f);
        button(1, "Restablecer", "GJ_button_04.png", 0.55f, menu_selector(BufferPopup::onDefaults), 0, W / 2, 54.f);
        text(page, "Ship y Wave no cambian con los perfiles", "chatFont.fnt", 0.45f, W / 2, 30.f);
        m_status = text(page, "", "bigFont.fnt", 0.35f, W / 2, 14.f);
    }

    void buildData() {
        auto page = m_pages[2];
        m_savedLabel = text(page, "0", "bigFont.fnt", 0.8f, 80.f, 204.f);
        m_lostLabel = text(page, "0", "bigFont.fnt", 0.8f, 210.f, 204.f);
        m_rateLabel = text(page, "-", "bigFont.fnt", 0.8f, 340.f, 204.f);
        text(page, "clics salvados", "chatFont.fnt", 0.5f, 80.f, 184.f);
        text(page, "sin uso", "chatFont.fnt", 0.5f, 210.f, 184.f);
        text(page, "% salvados", "chatFont.fnt", 0.5f, 340.f, 184.f);
        button(2, "<", "GJ_button_04.png", 0.5f, menu_selector(BufferPopup::onMode), 0, 150.f, 156.f);
        button(2, ">", "GJ_button_04.png", 0.5f, menu_selector(BufferPopup::onMode), 1, 290.f, 156.f);
        for (int m = 0; m < 8; ++m) {
            m_modeIcons[m] = makeIcon(m);
            m_modeIcons[m]->setScale(0.55f);
            m_modeIcons[m]->setPosition({ 190.f, 156.f });
            page->addChild(m_modeIcons[m]);
        }
        m_modeLabel = text(page, "", "bigFont.fnt", 0.4f, 238.f, 156.f);
        button(2, "Ajustar", "GJ_button_01.png", 0.55f, menu_selector(BufferPopup::onTune), 0, 364.f, 156.f);
        button(2, "Borrar", "GJ_button_04.png", 0.55f, menu_selector(BufferPopup::onClear), 0, 56.f, 156.f);
        m_chart = tb::drawNode();
        page->addChild(m_chart);
        text(page, "1", "chatFont.fnt", 0.45f, 36.f, 46.f);
        text(page, "ticks antes", "chatFont.fnt", 0.45f, W / 2, 46.f);
        text(page, "30", "chatFont.fnt", 0.45f, 384.f, 46.f);
        m_fitLabel = text(page, "", "chatFont.fnt", 0.5f, W / 2, 24.f);
    }

    void buildLog() {
        auto page = m_pages[3];
        for (int i = 0; i < 12; ++i) {
            m_lines[i] = text(page, "", "chatFont.fnt", 0.5f, 26.f, 205.f - i * 14.f, 0.f);
        }
        button(3, "Borrar datos", "GJ_button_04.png", 0.5f, menu_selector(BufferPopup::onClear), 0, W / 2, 22.f);
    }

    void refreshCards() {
        auto& core = tb::core();
        for (int m = 0; m < 8; ++m) {
            int w = core.window[m];
            float x = 13.f + (m % 4) * 100.f;
            float y = m < 4 ? 116.f : 10.f;
            m_cards[m]->clear();
            tb::roundedRect(m_cards[m], x, y, 94.f, 100.f, 8.f, { 0.13f, 0.15f, 0.23f, 1.f }, 0.8f,
                w > 0 ? tb::color4(tb::accent()) : ccColor4F{ 0.3f, 0.32f, 0.4f, 1.f });
            m_values[m]->setString(w > 0 ? fmt::format("{}t", w).c_str() : "OFF");
            m_millis[m]->setString(fmt::format("{:.0f} ms", w * 1000.0 / 240.0).c_str());
        }
    }

    void refreshData() {
        auto& core = tb::core();
        int total = core.rescued + core.expired;
        m_savedLabel->setString(std::to_string(core.rescued).c_str());
        m_lostLabel->setString(std::to_string(core.expired).c_str());
        m_rateLabel->setString(total ? fmt::format("{}%", core.rescued * 100 / total).c_str() : "-");
        m_modeLabel->setString(MODES[m_mode]);
        for (int m = 0; m < 8; ++m) m_modeIcons[m]->setVisible(m == m_mode);

        auto const& bins = core.histogram[m_mode];
        int top = 1;
        for (int v : bins) top = (std::max)(top, v);
        m_chart->clear();
        for (int i = 0; i < tb::MAX_WINDOW; ++i) {
            float x = 30.f + i * 12.f;
            float h = bins[i] ? (std::max)(2.f, bins[i] * 72.f / top) : 1.f;
            auto color = i < core.window[m_mode] ? tb::color4(tb::accent()) : ccColor4F{ 0.45f, 0.47f, 0.55f, 1.f };
            CCPoint quad[4] = { { x + 1.f, 58.f }, { x + 1.f, 58.f + h }, { x + 10.f, 58.f + h }, { x + 10.f, 58.f } };
            m_chart->drawPolygon(quad, 4, color, 0.f, color);
        }
        if (core.samples(m_mode) == 0) {
            m_fitLabel->setString("Sin datos: juega con el buffer activado");
        } else {
            m_fitLabel->setString(fmt::format("Tu ventana salva el {}% de {} clics tempranos",
                core.fitPercent(m_mode), core.samples(m_mode)).c_str());
        }
    }

    void refreshLog() {
        auto const& log = tb::core().log;
        for (int i = 0; i < 12; ++i) {
            std::string line = (i == 0 && log.empty()) ? "Todavia no hay clics registrados" : "";
            if (i < static_cast<int>(log.size())) {
                auto const& e = log[i];
                line = e.rescued
                    ? fmt::format("{:.1f}s  {}: clic {} ticks antes, SALVADO", e.time, MODES[e.mode], e.ticks)
                    : fmt::format("{:.1f}s  {}: sin uso tras {} ticks", e.time, MODES[e.mode], e.ticks);
            }
            m_lines[i]->setString(line.c_str());
        }
    }

    void refreshMaster() {
        m_onBtn->setVisible(tb::enabled());
        m_offBtn->setVisible(!tb::enabled());
    }

    void showTab(int tab) {
        m_tab = tab;
        for (int i = 0; i < 4; ++i) {
            m_pages[i]->setVisible(i == tab);
            for (auto item : m_items[i]) item->setVisible(i == tab);
        }
        m_underline->clear();
        tb::roundedRect(m_underline, 36.f + tab * 96.f, 220.f, 60.f, 3.f, 1.f,
            tb::color4(tb::accent()), 0.f, tb::color4(tb::accent()));
        refreshCards();
        refreshData();
        refreshLog();
    }

    void changed() {
        tb::save();
        refreshCards();
        refreshData();
    }

    void onTab(CCObject* sender) { showTab(static_cast<CCNode*>(sender)->getTag()); }

    void onMaster(CCObject*) {
        tb::setEnabled(!tb::enabled());
        refreshMaster();
    }

    void onStep(CCObject* sender) {
        int tag = static_cast<CCNode*>(sender)->getTag();
        int& w = tb::core().window[tag / 2];
        w = std::clamp(w + (tag % 2 ? 1 : -1), 0, tb::MAX_WINDOW);
        changed();
    }

    static bool holdMode(int m) { return m == tb::Ship || m == tb::Wave; }

    void onPreset(CCObject* sender) {
        int const values[4] = { 3, 6, 10, 16 };
        int v = values[static_cast<CCNode*>(sender)->getTag()];
        for (int m = 0; m < 8; ++m) if (!holdMode(m)) tb::core().window[m] = v;
        m_status->setString(fmt::format("Perfil de {} ticks aplicado", v).c_str());
        changed();
    }

    void onCopyCube(CCObject*) {
        auto& window = tb::core().window;
        for (int m = 0; m < 8; ++m) if (!holdMode(m)) window[m] = window[tb::Cube];
        m_status->setString("Valor de Cube copiado");
        changed();
    }

    void onDefaults(CCObject*) {
        tb::core().window = tb::DEFAULT_WINDOW;
        m_status->setString("Valores iniciales");
        changed();
    }

    void onCopyCode(CCObject*) {
        geode::utils::clipboard::write(tb::profileCode(tb::core()));
        m_status->setString("Codigo copiado");
    }

    void onPasteCode(CCObject*) {
        std::string code = geode::utils::clipboard::read();
        bool ok = tb::applyProfileCode(tb::core(), code);
        m_status->setString(ok ? "Codigo aplicado" : "No hay un codigo valido");
        if (ok) changed();
    }

    void onMode(CCObject* sender) {
        m_mode = (m_mode + (static_cast<CCNode*>(sender)->getTag() ? 1 : 7)) % 8;
        refreshData();
    }

    void onTune(CCObject*) {
        int v = tb::core().suggest(m_mode);
        if (!v) {
            m_fitLabel->setString("Faltan datos: minimo 10 clics en este modo");
            return;
        }
        tb::core().window[m_mode] = v;
        changed();
    }

    void onClear(CCObject*) {
        tb::core().clearData();
        changed();
        refreshLog();
    }

    void onSettings(CCObject*) { openSettingsPopup(Mod::get()); }

    bool setup() {
        if (!Popup::init(W, H)) return false;
        m_bgSprite->setVisible(false);
        auto background = tb::drawNode();
        tb::roundedRect(background, 0.f, 0.f, W, H, 12.f, { 0.06f, 0.07f, 0.12f, 0.97f }, 1.f, tb::color4(tb::accent()));
        m_mainLayer->addChild(background, -1);
        this->setTitle("Tick Buffer", "goldFont.fnt", 0.7f, 18.f);

        for (int i = 0; i < 4; ++i) {
            m_pages[i] = CCNode::create();
            m_mainLayer->addChild(m_pages[i]);
        }
        char const* tabs[4] = { "Tiempos", "Perfiles", "Datos", "Registro" };
        for (int i = 0; i < 4; ++i) {
            button(-1, tabs[i], "GJ_button_04.png", 0.55f, menu_selector(BufferPopup::onTab), i, 66.f + i * 96.f, H - 48.f);
        }
        m_underline = tb::drawNode();
        m_mainLayer->addChild(m_underline);
        m_onBtn = button(-1, "ON", "GJ_button_01.png", 0.6f, menu_selector(BufferPopup::onMaster), 0, W - 40.f, H - 19.f);
        m_offBtn = button(-1, "OFF", "GJ_button_04.png", 0.6f, menu_selector(BufferPopup::onMaster), 0, W - 40.f, H - 19.f);

        auto gear = CCSprite::createWithSpriteFrameName("GJ_optionsBtn_001.png");
        gear->setScale(0.5f);
        auto gearButton = CCMenuItemSpriteExtra::create(gear, this, menu_selector(BufferPopup::onSettings));
        m_buttonMenu->addChildAtPosition(gearButton, Anchor::BottomLeft, { W - 4.f, 4.f });

        buildTimes();
        buildProfiles();
        buildData();
        buildLog();
        refreshMaster();
        showTab(0);
        return true;
    }

public:
    static BufferPopup* create() {
        auto ret = new BufferPopup();
        if (ret->setup()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};
