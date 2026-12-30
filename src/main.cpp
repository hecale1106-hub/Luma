#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>
#include <type_traits>
#include <utility>
#include <vector>

#include "BufferPopup.hpp"
#include "State.hpp"

using namespace geode::prelude;

// $modify silently skips mismatched signatures, so fail the build instead.
static_assert(std::is_same_v<decltype(&GJBaseGameLayer::handleButton), void (GJBaseGameLayer::*)(bool, int, bool)>);
static_assert(std::is_same_v<decltype(&PlayerObject::update), void (PlayerObject::*)(float)>);
static_assert(std::is_same_v<decltype(&PlayerObject::ringJump), void (PlayerObject::*)(RingObject*, bool)>);
static_assert(std::is_same_v<decltype(&PlayLayer::destroyPlayer), void (PlayLayer::*)(PlayerObject*, GameObject*)>);
static_assert(std::is_same_v<decltype(&PlayLayer::levelComplete), void (PlayLayer::*)()>);
static_assert(std::is_same_v<decltype(&PlayLayer::resetLevel), void (PlayLayer::*)()>);

// ---------- game state helpers ----------

static int modeOf(PlayerObject* p) {
    if (p->m_isShip) return tb::Ship;
    if (p->m_isBall) return tb::Ball;
    if (p->m_isBird) return tb::Ufo;
    if (p->m_isDart) return tb::Wave;
    if (p->m_isRobot) return tb::Robot;
    if (p->m_isSpider) return tb::Spider;
    if (p->m_isSwing) return tb::Swing;
    return tb::Cube;
}

static tb::Snapshot snapshot(PlayerObject* p) {
    tb::Snapshot s;
    if (!p) return s;
    s.mode = modeOf(p);
    s.onGround = p->m_isOnGround;
    s.touchingOrb = p->m_touchingRings && p->m_touchingRings->count() > 0;
    return s;
}

static double ticksNow(GJBaseGameLayer* layer) {
    return layer->m_gameState.m_levelTime * tb::TICKS_PER_SECOND;
}

static int playerIndex(GJBaseGameLayer* layer, PlayerObject* p) {
    if (!layer) return -1;
    if (p == layer->m_player1) return 0;
    if (p == layer->m_player2) return 1;
    return -1;
}

// ---------- on-screen indicator (always visible while the buffer is on) ----------

class Hud : public CCNode {
    CCDrawNode* m_draw = nullptr;
    CCLabelBMFont* m_text = nullptr;
    std::vector<std::pair<PlayerObject*, float>> m_rings;
    float m_flash = 0.f;
    int m_shown = -1;

    bool init() override {
        if (!CCNode::init()) return false;
        m_draw = tb::drawNode();
        this->addChild(m_draw);
        m_text = CCLabelBMFont::create("", "bigFont.fnt");
        m_text->setScale(0.28f);
        m_text->setPosition({ CCDirector::get()->getWinSize().width / 2.f + 5.f, 9.f });
        this->addChild(m_text, 1);
        this->schedule(schedule_selector(Hud::frame));
        this->frame(0.f);
        return true;
    }

    void frame(float dt) {
        this->setVisible(tb::enabled());
        if (!tb::enabled()) return;
        int count = tb::core().attemptRescued;
        if (count != m_shown) {
            m_shown = count;
            m_text->setString(fmt::format("BUFFER +{}", count).c_str());
        }
        auto accent = tb::accent();
        float width = m_text->getContentSize().width * m_text->getScale() + 24.f;
        float x = CCDirector::get()->getWinSize().width / 2.f - width / 2.f;
        m_flash = (std::max)(0.f, m_flash - dt);
        m_draw->clear();
        tb::roundedRect(m_draw, x, 2.f, width, 14.f, 6.f, { 0.04f, 0.05f, 0.09f, 0.6f }, 0.6f, tb::color4(accent, 0.8f));
        m_draw->drawDot({ x + 8.f, 9.f }, m_flash > 0.f ? 4.f : 2.5f, tb::color4(accent));

        for (size_t i = 0; i < m_rings.size();) {
            auto& [player, age] = m_rings[i];
            age += dt;
            if (age > 0.25f || !player->getParent()) {
                m_rings.erase(m_rings.begin() + i);
                continue;
            }
            auto center = this->convertToNodeSpace(player->getParent()->convertToWorldSpace(player->getPosition()));
            float r = 10.f + age * 90.f;
            CCPoint circle[24];
            for (int k = 0; k < 24; ++k) {
                float a = k * 6.2831853f / 24.f;
                circle[k] = CCPoint{ center.x + std::cos(a) * r, center.y + std::sin(a) * r };
            }
            m_draw->drawPolygon(circle, 24, { 0.f, 0.f, 0.f, 0.f }, 1.2f, tb::color4(accent, 1.f - age * 4.f));
            ++i;
        }
    }

public:
    static Hud* create() {
        auto ret = new Hud();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }

    void saved(PlayerObject* player) {
        m_flash = 0.25f;
        if (Mod::get()->getSettingValue<bool>("effects")) m_rings.push_back({ player, 0.f });
    }
};

static Hud* findHud(CCNode* layer) {
    return static_cast<Hud*>(layer->getChildByID("hud"_spr));
}

static void clickUsed(PlayLayer* layer, PlayerObject* player, int index, int mode) {
    if (tb::core().used(index, ticksNow(layer), mode)) {
        if (auto hud = findHud(layer)) hud->saved(player);
    }
}

// ---------- hooks ----------

class $modify(TBGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        auto layer = PlayLayer::get();
        // Only the jump button, only during real gameplay.
        if (tb::g_passthrough || button != 1 || !layer || static_cast<GJBaseGameLayer*>(layer) != this) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        auto& core = tb::core();
        int ch = isPlayer1 ? 0 : 1;
        tb::Snapshot players[2] = { snapshot(m_player1), snapshot(m_player2) };

        if (down) {
            if (core.flush(ch)) tb::sendRelease(this, ch); // a new click ends the held one
            if (tb::enabled()) {
                bool dual = m_gameState.m_isDualMode;
                bool twoPlayer = m_levelSettings && m_levelSettings->m_twoPlayerMode;
                int targets = (twoPlayer && dual) ? (isPlayer1 ? 1 : 2) : (dual ? 3 : 1);
                core.press(ch, ticksNow(this), targets, players);
            }
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
        } else if (!tb::enabled() || core.release(ch, ticksNow(this), players)) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }
    }
};

class $modify(TBPlayer, PlayerObject) {
    void update(float dt) {
        auto layer = PlayLayer::get();
        int index = playerIndex(layer, this);
        if (index < 0) {
            PlayerObject::update(dt);
            return;
        }
        auto& core = tb::core();
        if (index == 0) { // once per tick, before anyone moves
            tb::Snapshot players[2] = { snapshot(layer->m_player1), snapshot(layer->m_player2) };
            for (int ch = 0; ch < 2; ++ch) {
                if (core.tick(ch, ticksNow(layer), players)) tb::sendRelease(layer, ch);
            }
        }
        if (!tb::enabled()) {
            PlayerObject::update(dt);
            return;
        }
        tb::g_tainted = true;
        core.observe(index, ticksNow(layer), snapshot(this));

        int mode = modeOf(this);
        bool wasOnGround = m_isOnGround;
        bool wasFlipped = m_isUpsideDown;
        PlayerObject::update(dt);
        // Ground jump, ball flip or spider teleport.
        if (tb::usesGround(mode) && ((wasOnGround && !m_isOnGround) || wasFlipped != m_isUpsideDown)) {
            clickUsed(layer, this, index, mode);
        }
    }

    void ringJump(RingObject* ring, bool skipCheck) {
        double velocity = m_yVelocity;
        bool flipped = m_isUpsideDown;
        bool dashing = m_isDashing;
        PlayerObject::ringJump(ring, skipCheck);
        // Only count it if the orb really did something.
        if (velocity == m_yVelocity && flipped == m_isUpsideDown && dashing == m_isDashing) return;
        auto layer = PlayLayer::get();
        int index = playerIndex(layer, this);
        if (index >= 0 && tb::enabled()) clickUsed(layer, this, index, modeOf(this));
    }
};

class $modify(TBPlayLayer, PlayLayer) {
    void setupHasCompleted() {
        PlayLayer::setupHasCompleted();
        tb::core().newAttempt();
        if (findHud(this)) return;
        auto hud = Hud::create();
        hud->setID("hud"_spr);
        this->addChild(hud, 1001);
    }

    void resetLevel() {
        tb::releaseHeld(this);
        {
            tb::Passthrough pass;
            PlayLayer::resetLevel();
        }
        tb::core().newAttempt();
        tb::save();
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        // Do not force test mode: let Geometry Dash save its normal practice
        // records and progress while the player uses this training buffer.
        PlayLayer::destroyPlayer(player, object);
        tb::save();
    }

    void levelComplete() {
        tb::releaseHeld(this);
        tb::Passthrough pass;
        PlayLayer::levelComplete();
        tb::save();
    }

    void onQuit() {
        tb::save();
        PlayLayer::onQuit();
    }
};

class $modify(TBPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto sprite = ButtonSprite::create("Buffer");
        sprite->setScale(0.55f);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(TBPauseLayer::onBuffer));
        auto menu = CCMenu::create();
        menu->setPosition({ 0.f, 0.f });
        item->setPosition({ 36.f, CCDirector::get()->getWinSize().height - 52.f });
        menu->addChild(item);
        menu->setID("buffer-menu"_spr);
        this->addChild(menu, 10);
    }

    void onBuffer(CCObject*) {
        if (auto popup = BufferPopup::create()) popup->show();
    }
};
