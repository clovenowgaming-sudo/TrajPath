#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Why the "classic" trajectory implementations (eclipse, XDBot, uvBot...) lag
// on weak phones:
//   - They simulate up to ~100 physics steps PER ghost, PER real frame, for
//     BOTH the "jump held" and "jump released" ghost -> up to 200 full
//     collision checks every single real frame.
//   - They recompute this every real frame even if the player hasn't moved
//     enough for the drawing to visibly change.
//   - They issue one drawSegment() draw call per simulated step.
//
// What this version does differently to stay at 60fps on low-end devices:
//   1. Throttling: only recomputed every `trajectoryInterval` real frames
//      (default 3, forced to >=4 in Performance Mode). The old trajectory
//      line just stays on screen in between -- invisible to the eye at
//      60fps, basically free performance.
//   2. Shorter simulation length by default (40 steps, capped at 25 in
//      Performance Mode) instead of 100.
//   3. No oriented-box / hitbox polygon overlay drawn per step (that was
//      2 extra drawPolygon calls per step in the old implementations) --
//      only the path line itself.
//   4. Ghosts are created once and reused (same as before) rather than
//      reallocated.
//
// PREDIKSI "JUMP POSSIBLE / BAHAYA":
//   Tiap ghost dicek apakah dia SELAMAT sampai akhir window simulasi, atau
//   mati duluan (kena spike/hazard) sebelum itu. Hasilnya ditandai dengan:
//     - titik di ujung garis: hijau = selamat, merah = diprediksi mati
//     - label teks di atas layar: "TAHAN: aman/bahaya" & "LEPAS: aman/bahaya"
//   Ini prediksi jangka pendek (sepanjang trajectory-length step), bukan
//   jaminan buat seluruh sisa level.
// ---------------------------------------------------------------------------

namespace tp::trajectory {
    bool simulating = false;
    bool simulationEnded = false;

    bool lastHoldSurvives = true;
    bool lastReleaseSurvives = true;

    // Returns true if the ghost survived the whole simulation window.
    static bool simulateGhost(GJBaseGameLayer* gjbgl, PlayerObject* ghost, CCDrawNode* node, bool holdJump) {
        float delta = 1.f / 4.f;
        int steps = tp::settings().trajectoryLength;

        if (holdJump) ghost->pushButton(PlayerButton::Jump);
        else ghost->releaseButton(PlayerButton::Jump);

        bool survived = true;
        CCPoint lastPos = ghost->getPosition();

        ccColor3B lineColor = holdJump ? ccColor3B{ 0, 255, 140 } : ccColor3B{ 255, 90, 90 };

        for (int i = 0; i < steps; i++) {
            CCPoint previous = ghost->getPosition();

            ghost->m_collisionLogTop->removeAllObjects();
            ghost->m_collisionLogBottom->removeAllObjects();
            ghost->m_collisionLogLeft->removeAllObjects();
            ghost->m_collisionLogRight->removeAllObjects();

            gjbgl->checkCollisions(ghost, delta, false);

            if (simulationEnded) {
                ghost->updatePlayerScale();
                simulationEnded = false;
                survived = false;
                lastPos = ghost->getPosition();
                break;
            }

            ghost->update(delta);
            ghost->updateRotation(delta);
            ghost->updatePlayerScale();

            CCPoint current = ghost->getPosition();
            lastPos = current;

            node->drawSegment(previous, current, 2.4f, ccc4FFromccc3B(lineColor));
        }

        // Dot at the end of the predicted path: green = safe this far,
        // red = this branch is predicted to die within the window.
        node->drawDot(
            lastPos, 4.2f,
            survived ? ccc4FFromccc3B({ 120, 255, 170 }) : ccc4FFromccc3B({ 255, 60, 60 })
        );

        return survived;
    }

    void run(GJBaseGameLayer* gjbgl, PlayerObject* ghosts[2], CCDrawNode* node) {
        simulating = true;
        lastReleaseSurvives = simulateGhost(gjbgl, ghosts[0], node, false); // LEPAS jump
        lastHoldSurvives     = simulateGhost(gjbgl, ghosts[1], node, true);  // TAHAN jump
        simulating = false;
    }
}

class $modify(TPTrajectoryGJBGL, GJBaseGameLayer) {
    struct Fields {
        PlayerObject* ghosts[2] = { nullptr, nullptr };
        CCDrawNode* node = nullptr;
        CCLabelBMFont* statusLabel = nullptr;
        int frameCounter = 0;
    };

    bool canBeActivatedByPlayer(PlayerObject* p0, EffectGameObject* p1) {
        if (tp::trajectory::simulating) return false;
        return GJBaseGameLayer::canBeActivatedByPlayer(p0, p1);
    }

    void playerTouchedRing(PlayerObject* p0, RingObject* p1) {
        if (!tp::trajectory::simulating) GJBaseGameLayer::playerTouchedRing(p0, p1);
    }

    void playerTouchedTrigger(PlayerObject* p0, EffectGameObject* p1) {
        if (!tp::trajectory::simulating) GJBaseGameLayer::playerTouchedTrigger(p0, p1);
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);

        // Safety-net resync: re-read settings every ~0.5s regardless of
        // whether the value-changed callback in main.cpp fired (keeps the
        // mod working even if that Geode API changes between versions).
        static int resyncCounter = 0;
        if (++resyncCounter >= 30) {
            resyncCounter = 0;
            tp::settings().reload();
        }

        auto& s = tp::settings();
        if (!s.trajectoryEnabled) {
            if (m_fields->node) m_fields->node->setVisible(false);
            if (m_fields->statusLabel) m_fields->statusLabel->setVisible(false);
            return;
        }

        if (!m_fields->ghosts[0] || !m_fields->ghosts[1] || !m_fields->node) {
            m_fields->ghosts[0] = PlayerObject::create(1, 1, this, this, true);
            m_fields->ghosts[1] = PlayerObject::create(1, 1, this, this, true);
            m_fields->node = CCDrawNode::create();

            m_fields->ghosts[0]->setVisible(false);
            m_fields->ghosts[1]->setVisible(false);
            m_fields->node->setVisible(true);

            ccBlendFunc blend;
            blend.src = GL_SRC_ALPHA;
            blend.dst = GL_ONE_MINUS_SRC_ALPHA;
            m_fields->node->setBlendFunc(blend);

            this->m_objectLayer->addChild(m_fields->ghosts[0]);
            this->m_objectLayer->addChild(m_fields->ghosts[1]);
            // Drawn directly on the game layer itself (not relying on
            // m_debugDrawNode, which isn't confirmed to exist on this
            // binding snapshot) at a high z-order so it renders on top of
            // gameplay objects.
            this->addChild(m_fields->node, 1000);

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            m_fields->statusLabel = CCLabelBMFont::create("", "chatFont.fnt");
            m_fields->statusLabel->setScale(0.55f);
            m_fields->statusLabel->setAnchorPoint({ 0.5f, 1.f });
            m_fields->statusLabel->setPosition({ winSize.width / 2.f, winSize.height - 8.f });
            m_fields->statusLabel->setZOrder(1001);
            this->addChild(m_fields->statusLabel, 1001);
        }

        m_fields->node->setVisible(true);
        if (m_fields->statusLabel) m_fields->statusLabel->setVisible(true);

        // --- throttle: only resimulate every N real frames ---
        m_fields->frameCounter++;
        if (m_fields->frameCounter < s.trajectoryInterval) return;
        m_fields->frameCounter = 0;

        m_fields->node->clear();

#define TP_COPY_PLAYER(a, b) do { \
            (a)->copyAttributes((b)); \
            (a)->setRotation((b)->getRotation()); \
            (a)->m_yVelocity = (b)->m_yVelocity; \
            (a)->m_isOnGround = (b)->m_isOnGround; \
        } while (0)

        if (this->m_player1) {
            TP_COPY_PLAYER(m_fields->ghosts[0], this->m_player1);
            TP_COPY_PLAYER(m_fields->ghosts[1], this->m_player1);
            tp::trajectory::run(this, m_fields->ghosts, m_fields->node);
        }

        if (this->m_player2 && this->m_gameState.m_isDualMode) {
            TP_COPY_PLAYER(m_fields->ghosts[0], this->m_player2);
            TP_COPY_PLAYER(m_fields->ghosts[1], this->m_player2);
            tp::trajectory::run(this, m_fields->ghosts, m_fields->node);
        }
#undef TP_COPY_PLAYER

        if (m_fields->statusLabel) {
            std::string text = fmt::format(
                "TAHAN: {}   |   LEPAS: {}",
                tp::trajectory::lastHoldSurvives ? "aman" : "BAHAYA",
                tp::trajectory::lastReleaseSurvives ? "aman" : "BAHAYA"
            );
            m_fields->statusLabel->setString(text.c_str());
        }
    }
};

// NOTE: the actual PlayLayer::destroyPlayer hook lives in Macro.cpp -- it
// needs to see every real death anyway (to fix the death-not-recorded bug),
// so it also handles short-circuiting fake ghost deaths during trajectory /
// pathfinder simulation via tp::trajectory::simulating /
// tp::trajectory::simulationEnded. Keeping it in one place avoids two
// separate hooks racing on the same method.
