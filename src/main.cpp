#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>

using namespace geode::prelude;

// Set when the garage was opened from the pause menu, so the level
// re-applies the player's icons/colors the next time it resumes or restarts.
static bool s_iconsDirty = false;
// True while the garage was opened from the pause menu.
static bool s_fromPause = false;

static void applyIcons(PlayerObject* p, bool secondPlayer) {
    if (!p) return;
    auto gm = GameManager::get();

    p->updatePlayerFrame(gm->getPlayerFrame());
    p->updatePlayerShipFrame(gm->getPlayerShip());
    p->updatePlayerRollFrame(gm->getPlayerBall());
    p->updatePlayerBirdFrame(gm->getPlayerBird());
    p->updatePlayerDartFrame(gm->getPlayerDart());
    p->updatePlayerRobotFrame(gm->getPlayerRobot());
    p->updatePlayerSpiderFrame(gm->getPlayerSpider());
    p->updatePlayerSwingFrame(gm->getPlayerSwing());
    p->updatePlayerJetpackFrame(gm->getPlayerJetpack());

    auto c1 = gm->colorForIdx(gm->getPlayerColor());
    auto c2 = gm->colorForIdx(gm->getPlayerColor2());
    p->setColor(secondPlayer ? c2 : c1);
    p->setSecondColor(secondPlayer ? c1 : c2);

    p->m_hasGlow = gm->getPlayerGlow();
    p->updatePlayerGlow();
}

static void refreshLevelIcons(PlayLayer* pl) {
    if (!s_iconsDirty || !pl) return;
    s_iconsDirty = false;
    applyIcons(pl->m_player1, false);
    applyIcons(pl->m_player2, true);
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
        auto scene = CCScene::create();
        scene->addChild(GJGarageLayer::node());
        CCDirector::get()->pushScene(CCTransitionFade::create(0.5f, scene));
    }
};

// When the garage was opened from the pause menu, Back returns to it
class $modify(GarageBackLayer, GJGarageLayer) {
    void onBack(CCObject* sender) {
        if (s_fromPause) {
            s_fromPause = false;
            CCDirector::get()->popSceneWithTransition(0.5f, PopTransition::kPopTransitionFade);
            return;
        }
        GJGarageLayer::onBack(sender);
    }
};

class $modify(GarageIconsPlayLayer, PlayLayer) {
    void resume() {
        PlayLayer::resume();
        refreshLevelIcons(this);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        refreshLevelIcons(this);
    }
};
