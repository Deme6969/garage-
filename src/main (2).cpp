#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJGarageLayer.hpp>
#include <Geode/modify/CCMouseDispatcher.hpp>

using namespace geode::prelude;

// ---------------------------------------------------------------- settings
// Scroll direction for zooming. If scrolling up zooms OUT for you, flip this.
static constexpr bool SCROLL_UP_ZOOMS_IN = true;
static constexpr float ZOOM_STEP = 1.15f;  // zoom change per scroll notch
static constexpr float ZOOM_MAX = 10.f;    // maximum zoom

// ------------------------------------------------------------------- state
static bool s_iconsDirty = false;      // icons changed, re-apply them in the level
static bool s_fromPause = false;       // garage was opened from the pause menu
static bool s_pendingRepause = false;  // we just came back, pause the level again
static bool s_repaused = false;        // we paused the level ourselves, undo on resume
static bool s_keepColors = false;      // garage was used, keep re-applying colors after resets
static int s_reapplyFrames = 0;        // re-apply colors for a few frames after a reset

static float s_zoom = 1.f;
static bool s_zoomActive = false;
static CCPoint s_origPos = {0.f, 0.f};
static PlayLayer* s_zoomLayer = nullptr;

// Hitbox drawing node (when it is not inside the object layer it must be zoomed too)
static CCNode* s_debugNode = nullptr;
static CCPoint s_debugOrigPos = {0.f, 0.f};
static float s_debugOrigScale = 1.f;

static bool isInside(CCNode* node, CCNode* ancestor) {
    for (auto p = node; p; p = p->getParent()) {
        if (p == ancestor) return true;
    }
    return false;
}

// ------------------------------------------------------------------- icons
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

// Icon (and type) of the mode the player is in right now
static void setButtonIcon(SimplePlayer* icon, PlayerObject* p) {
    auto gm = GameManager::get();
    int id = gm->getPlayerFrame();
    IconType type = IconType::Cube;

    if (p) {
        if (p->m_isShip) {
            if (p->m_isPlatformer) { id = gm->getPlayerJetpack(); type = IconType::Jetpack; }
            else { id = gm->getPlayerShip(); type = IconType::Ship; }
        } else if (p->m_isBird) { id = gm->getPlayerBird(); type = IconType::Ufo; }
        else if (p->m_isBall) { id = gm->getPlayerBall(); type = IconType::Ball; }
        else if (p->m_isDart) { id = gm->getPlayerDart(); type = IconType::Wave; }
        else if (p->m_isRobot) { id = gm->getPlayerRobot(); type = IconType::Robot; }
        else if (p->m_isSpider) { id = gm->getPlayerSpider(); type = IconType::Spider; }
        else if (p->m_isSwing) { id = gm->getPlayerSwing(); type = IconType::Swing; }
    }

    icon->updatePlayerFrame(id, type);
    icon->setColor(gm->colorForIdx(gm->getPlayerColor()));
    icon->setSecondColor(gm->colorForIdx(gm->getPlayerColor2()));
}

// -------------------------------------------------------------------- zoom
static void resetZoom(PlayLayer* pl, PauseLayer* pause) {
    if (s_zoomActive && pl && pl == s_zoomLayer && pl->m_objectLayer) {
        pl->m_objectLayer->setScale(1.f);
        pl->m_objectLayer->setPosition(s_origPos);
        if (s_debugNode && pl->m_debugDrawNode == s_debugNode) {
            s_debugNode->setScale(s_debugOrigScale);
            s_debugNode->setPosition(s_debugOrigPos);
        }
    }
    if (pause) pause->setVisible(true);
    s_zoomActive = false;
    s_zoom = 1.f;
    s_zoomLayer = nullptr;
    s_debugNode = nullptr;
}

// Returns true if the scroll was used for zooming.
static bool handleZoomScroll(float y) {
    auto pl = PlayLayer::get();
    if (!pl || !pl->m_objectLayer) return false;

    auto scene = CCDirector::get()->getRunningScene();
    if (!scene) return false;
    auto pause = scene->getChildByType<PauseLayer>(0);
    if (!pause) return false;

    // A different level than the one we zoomed before: forget the old state.
    if (s_zoomActive && s_zoomLayer != pl) {
        s_zoomActive = false;
        s_zoom = 1.f;
        s_zoomLayer = nullptr;
        s_debugNode = nullptr;
    }

    bool zoomIn = SCROLL_UP_ZOOMS_IN ? (y < 0.f) : (y > 0.f);
    if (y == 0.f) return false;

    // Can't zoom out past the default view.
    if (!zoomIn && s_zoom <= 1.f) return false;

    auto layer = pl->m_objectLayer;
    auto parent = layer->getParent();
    if (!parent) return false;

    if (!s_zoomActive) {
        s_zoomActive = true;
        s_zoomLayer = pl;
        s_origPos = layer->getPosition();
        s_zoom = 1.f;

        s_debugNode = nullptr;
        auto dbg = pl->m_debugDrawNode;
        if (dbg && !isInside(dbg, layer)) {
            s_debugNode = dbg;
            s_debugOrigPos = dbg->getPosition();
            s_debugOrigScale = dbg->getScale();
        }
    }

    float newZoom = zoomIn ? s_zoom * ZOOM_STEP : s_zoom / ZOOM_STEP;
    if (newZoom > ZOOM_MAX) newZoom = ZOOM_MAX;

    if (newZoom <= 1.001f) {
        // Back at the default view: restore everything and show the menu again.
        resetZoom(pl, pause);
        return true;
    }

    // Zoom towards the mouse cursor.
    CCPoint cursor = parent->convertToNodeSpace(getMousePos());
    CCPoint pos = layer->getPosition();
    float ratio = newZoom / s_zoom;
    CCPoint newPos = ccp(
        cursor.x - (cursor.x - pos.x) * ratio,
        cursor.y - (cursor.y - pos.y) * ratio
    );

    layer->setScale(newZoom);
    layer->setPosition(newPos);

    if (s_debugNode && s_debugNode->getParent()) {
        CCPoint dc = s_debugNode->getParent()->convertToNodeSpace(getMousePos());
        CCPoint dp = s_debugNode->getPosition();
        s_debugNode->setScale(s_debugOrigScale * newZoom);
        s_debugNode->setPosition(ccp(
            dc.x - (dc.x - dp.x) * ratio,
            dc.y - (dc.y - dp.y) * ratio
        ));
    }

    s_zoom = newZoom;

    // Hide the pause menu while zoomed.
    pause->setVisible(false);
    return true;
}

class $modify(ZoomMouseDispatcher, CCMouseDispatcher) {
    bool dispatchScrollMSG(float y, float x) {
        if (handleZoomScroll(y)) return true;
        return CCMouseDispatcher::dispatchScrollMSG(y, x);
    }
};

// ------------------------------------------------------------ pause + garage
class $modify(GaragePauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::get()->getWinSize();
        auto gm = GameManager::get();

        // Small button showing the icon you are using right now
        auto icon = SimplePlayer::create(gm->getPlayerFrame());
        icon->setID("garage-icon"_spr);
        auto pl = PlayLayer::get();
        setButtonIcon(icon, pl ? pl->m_player1 : nullptr);
        icon->setScale(0.9f);

        auto btn = CCMenuItemSpriteExtra::create(
            icon, this, menu_selector(GaragePauseLayer::onGarage)
        );

        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        // Higher touch priority than the pause layer, otherwise it swallows the clicks
        menu->setTouchPriority(-600);
        btn->setPosition({winSize.width - 85.f, winSize.height - 36.f});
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

            // Update the garage button icon in the pause menu
            if (auto scene = CCDirector::get()->getRunningScene()) {
                if (auto pause = scene->getChildByType<PauseLayer>(0)) {
                    if (auto node = pause->getChildByIDRecursive("garage-icon"_spr)) {
                        if (auto icon = typeinfo_cast<SimplePlayer*>(node)) {
                            setButtonIcon(icon, m_player1);
                        }
                    }
                }
            }
        }
        PlayLayer::postUpdate(dt);

        if (s_reapplyFrames > 0) {
            s_reapplyFrames--;
            applyColors(m_player1, false);
            applyColors(m_player2, true);
        }
    }

    void resume() {
        resetZoom(this, nullptr);
        PlayLayer::resume();
        if (s_repaused) {
            s_repaused = false;
            this->resumeSchedulerAndActions();
        }
        refreshLevelIcons(this);
    }

    void resetLevel() {
        resetZoom(this, nullptr);
        PlayLayer::resetLevel();
        if (s_repaused) {
            s_repaused = false;
            this->resumeSchedulerAndActions();
        }
        refreshLevelIcons(this);
        reapplyColorsAfterReset(this);
    }
};
