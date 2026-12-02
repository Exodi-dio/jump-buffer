#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include <chrono>
#include <cstdio>

using namespace geode::prelude;

namespace {

using Clock = std::chrono::steady_clock;

Clock::time_point g_lastCashout;
bool g_haveCashout = false;

bool recentlyCashedOut() {
    if (!g_haveCashout) {
        return false;
    }
    return std::chrono::duration<double, std::milli>(Clock::now() - g_lastCashout).count() < 400.0;
}

void noteCashout() {
    g_lastCashout = Clock::now();
    g_haveCashout = true;
}

} // namespace

/**
 * Extends GD's own jump buffer.
 *
 * The decompiled PlayerObject::updateJump jumps on the ground when
 * `m_isOnGround && m_jumpBuffered`, and triggers orbs when
 * `m_stateRingJump && m_jumpBuffered`. So we only ever re-arm m_jumpBuffered at the
 * moment one of those conditions can actually cash out. We never leave it set while
 * airborne in a flight mode, where it would mean "button held" and add thrust.
 */
class $modify(ZLPlayerObject, PlayerObject) {
    struct Fields {
        bool pending = false;
        bool clearNext = false;
        double elapsedMs = 0.0;
    };

    bool pushButton(PlayerButton button) {
        const bool result = PlayerObject::pushButton(button);

        if (button == PlayerButton::Jump && Mod::get()->getSettingValue<bool>("enabled")) {
            // If the press does something right now (on the ground or already on an
            // orb), GD consumes it itself; buffering it would cause a second jump.
            const bool usedImmediately = this->m_isOnGround || this->m_stateRingJump;
            m_fields->pending = !usedImmediately;
            m_fields->elapsedMs = 0.0;
        }

        return result;
    }

    void updateJump(float dt) {
        if (Mod::get()->getSettingValue<bool>("enabled")) {
            tickBuffer(dt);
        } else {
            m_fields->pending = false;
        }

        PlayerObject::updateJump(dt);
    }

    void playerDestroyed(bool noEffects) {
        m_fields->pending = false;
        m_fields->clearNext = false;
        PlayerObject::playerDestroyed(noEffects);
    }

    void tickBuffer(float dt) {
        // Undo our one-frame buffer re-arm so a released tap cannot become a held
        // button (which in flight modes would mean continuous thrust).
        if (m_fields->clearNext) {
            if (!this->buttonDown(PlayerButton::Jump)) {
                this->m_jumpBuffered = false;
            }
            m_fields->clearNext = false;
        }

        if (!m_fields->pending) {
            return;
        }

        if (this->m_isDead) {
            m_fields->pending = false;
            return;
        }

        m_fields->elapsedMs += static_cast<double>(dt) * 1000.0;

        const int windowMs = Mod::get()->getSettingValue<int>("buffer-ms");
        if (windowMs <= 0 || m_fields->elapsedMs > static_cast<double>(windowMs)) {
            m_fields->pending = false;
            return;
        }

        const bool orbReady = Mod::get()->getSettingValue<bool>("buffer-orbs")
            && this->m_stateRingJump;
        const bool groundReady = !this->isFlying() && this->m_isOnGround;

        if (groundReady || orbReady) {
            this->m_jumpBuffered = true;
            m_fields->clearNext = true;
            m_fields->pending = false;
            noteCashout();
            geode::log::debug("buffer cashed out after {:.1f} ms (orb={})",
                m_fields->elapsedMs, orbReady);
        }
    }
};

class $modify(ZLPlayLayer, PlayLayer) {
    struct Fields {
        cocos2d::CCLabelBMFont* hud = nullptr;
    };

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto* mod = Mod::get();
        const bool wantHud = mod->getSettingValue<bool>("enabled")
            && mod->getSettingValue<bool>("show-hud");

        if (!wantHud) {
            removeHud();
            return;
        }

        if (!m_fields->hud) {
            m_fields->hud = cocos2d::CCLabelBMFont::create(" ", "bigFont.fnt");
            if (m_fields->hud) {
                m_fields->hud->setAnchorPoint({0.f, 0.f});
                m_fields->hud->setScale(0.3f);
                m_fields->hud->setOpacity(180);
                m_fields->hud->setPosition({8.f, 8.f});
                m_fields->hud->setID("jump-buffer-hud"_spr);
                this->addChild(m_fields->hud, 999);
            }
        }

        if (!m_fields->hud) {
            return;
        }

        char buffer[96];
        const int windowMs = mod->getSettingValue<int>("buffer-ms");
        if (recentlyCashedOut()) {
            std::snprintf(buffer, sizeof(buffer), "BUFFER %d ms  USED", windowMs);
        } else {
            std::snprintf(buffer, sizeof(buffer), "BUFFER %d ms", windowMs);
        }
        m_fields->hud->setString(buffer);
    }

    void onExit() {
        removeHud();
        PlayLayer::onExit();
    }

    void removeHud() {
        if (m_fields->hud) {
            m_fields->hud->removeFromParentAndCleanup(true);
            m_fields->hud = nullptr;
        }
    }
};

$on_mod(Loaded) {
    geode::log::info("Jump Buffer v0.1.0 loaded");
}
