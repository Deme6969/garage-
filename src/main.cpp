#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

using namespace geode::prelude;

// Set when the garage was opened from the pause menu, so the level
// re-applies the player's icons/colors the next time it resumes or restarts.
static bool s_iconsDirty = false;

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
    // Player 2 uses the colors swapped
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
        auto gm = GameManager::get();

        // Button shows your current cube
        auto icon = SimplePlayer::create(gm->getPlayerFrame());
        icon->setColor(gm->colorForIdx(gm->getPlayerColor()));
        icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
        icon->setScale(0.8f);

        auto spr = CircleButtonSprite::create(
            icon, CircleBaseColor::Green, CircleBaseSize::Medium
        );

        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(GaragePauseLayer::onGarage)
        );
        btn->setID("garage-button"_spr);

        auto menu = CCMenu::create();
        menu->setID("garage-menu"_spr);
        menu->setPosition({0.f, 0.f});
        // Top right corner. Change these numbers to move the button.
        btn->setPosition({winSize.width - 35.f, winSize.height - 35.f});
        menu->addChild(btn);
        this->addChild(menu, 100);
    }

    void onGarage(CCObject*) {
        s_iconsDirty = true;
        auto scene = CCScene::create();
        scene->addChild(GJGarageLayer::node());
        CCDirector::get()->pushScene(CCTransitionFade::create(0.5f, scene));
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
