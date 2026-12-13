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
        p->updatePlayerSpiderFrame(g
