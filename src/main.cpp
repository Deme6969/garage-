#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>

using namespace geode::prelude;

static bool s_iconsDirty = false;      // icons changed, re-apply them in the level
static bool s_fromPause = false;       // garage was opened from the pause menu
static bool s_pendingRepause = false;  // we just came back, pause the level again
static bool s_repaused = false;        // we paused the level ourselves, undo on resume
static bool s_keepColors = false;      // garage was used, keep re-applying colors after resets
static int s_reapplyFrames = 0;        // re-apply colors for a few frames after a reset

static void applyColors(PlayerObject* p, bool secondPlayer) {
    if (!p) return;
    auto gm = GameManager::get();

    auto c1 = gm->colorForIdx(gm->getPlayerColor());
    auto c2 = gm->colorForIdx(gm->getPlayerColor2());
    p->setColor(secondPlayer ? c2 : c1);
    p->setSecondColor(secondPlayer ? c1 : c2);

    p->m_hasGlow = gm->getPlayerGlow();
    p->updatePlayerGlow();
}

static void applyIcons(PlayerObject* p, bool secondPlayer) {
    if (!p) return;
    auto gm = GameManager::get();

    // Only touch the icon of the mode the player is in right now.
    if (p->m_isShip) {
        p->updatePlayerFrame(gm->getPlayerFrame());
        if (p->m_isPlatformer) p->updatePlayerJetpackFrame(gm->getPlayerJetpack());
        else p->updatePlayerShipFrame(gm->getPlayerShip());
    } else if (p->m_isBird) {
        p->updatePlayerFrame(gm->getPlayerFrame());
        p->updatePlayerBirdFrame(gm->getPlayerBird());
    } else if (p->m_isBall) {
        p->updatePlayerRollFrame(gm->getPlayerBall());
    } else if (p->m_isDart) {
        p->updatePlayerDartFrame(gm->getPlayerDart());
    } else if (p->m_isRobot) {
        p->updatePlayerRobotFrame(gm->getPlayerRobot());
    } else if (p->m_isSpider) {
        p->updatePlayerSpiderFrame(gm->getPlayerSpider());
    } else if (p->m_isSwing) {
        p->updatePlayerSwingFrame(gm->getPlayerSwing());
    } else {
        p->updatePlayerFrame(gm->getPlayerFrame());
    }

    applyColors(p, secondPlayer);
}

static void refreshLevelIcons(PlayLayer* pl) {
    if (!s_iconsDirty || !pl) return;
    s_iconsDirty = false;
    applyIcons(pl->m_player1, false);
    applyIcons(pl->m_player2, true);
}

static void reapplyColorsAfterReset(PlayLayer* pl) {
    if (!s_keepColors || !pl) return;
    applyColors(pl->m_player1, false);
    applyColors(pl->m_player2, true);
    s_reapplyFrames = 3;
}

class $modify(GaragePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();

        auto spr = ButtonSprite::create("Garage", "goldFont.fnt", "GJ_button_01.png", 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(GaragePauseLayer::onGarage)
        );

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        btn->setPosition({winSize.width - 50.f, winSize.height - 30.f});
        menu->addChild(btn);
        this->addChild(menu, 100);
    }

    void onGarage(CCObject*) {
        s_iconsDirty = true;
        s_fromPause = true;
        s_keepColors = true;
        auto scene = CCScene::create();
        scene->addChild(GJGarageLayer::node());
        CCDirector::get()->pushScene(CCTransitionFade::create(0.5f, scene));
    }
};

// Back button in the garage returns to the paused level
class $modify(GarageBackLayer, GJGarageLayer) {
    void onBack(CCObject* sender) {
        if (s_fromPause) {
            s_fromPause = false;
            s_pendingRepause = true;
            CCDirector::get()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade);
            return;
        }
        GJGarageLayer::onBack(sender);
    }
};

class $modify(GarageIconsPlayLayer, PlayLayer) {
    void postUpdate(float dt) {
        if (s_pendingRepause) {
            s_pendingRepause = false;
            s_repaused = true;
            this->pauseSchedulerAndActions();   // keep the level paused
            refreshLevelIcons(this);            // show the new icons right away
        }
        PlayLayer::postUpdate(dt);

        if (s_reapplyFrames > 0) {
            s_reapplyFrames--;
            applyColors(m_player1, false);
            applyColors(m_player2, true);
        }
    }

    void resume() {
        PlayLayer::resume();
        if (s_repaused) {
            s_repaused = false;
            this->resumeSchedulerAndActions();
        }
        refreshLevelIcons(this);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (s_repaused) {
            s_repaused = false;
            this->resumeSchedulerAndActions();
        }
        refreshLevelIcons(this);
        reapplyColorsAfterReset(this);
    }
};
