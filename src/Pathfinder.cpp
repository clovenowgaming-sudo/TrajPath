#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// PATHFINDER (Auto Assist) — EKSPERIMENTAL
//
// Ini BUKAN solver level penuh (itu butuh riset jauh lebih berat / dataset
// training). Yang dibikin di sini adalah "one-step lookahead assist" yang
// jujur soal batasannya:
//
//   Setiap frame fisika, bot mensimulasikan dua cabang singkat ke depan
//   (`pathfinder-lookahead` step, reuse engine simulasi yang sama dengan
//   Trajectory supaya ga ada kode fisika ganda):
//     A) terus lanjutin state tombol yang sekarang (hold / release)
//     B) toggle tombolnya sekarang juga
//   Lalu pilih cabang yang TIDAK membuat ghost mati dalam window lookahead
//   itu. Kalau dua-duanya selamat, bot akan diam (ga ganti input) biar ga
//   spam klik. Kalau dua-duanya mati, bot ga melakukan apa-apa (serahkan ke
//   pemain) daripada maksa menebak.
//
// Ini cukup buat obstacle yang timing-nya longgar (ship/wave lurus, jump
// pad/orb sederhana, cube dengan 1 spike), TAPI tidak dijamin bisa nembus
// level sulit / timing presisi — itu di luar lingkup "satu langkah
// lookahead". Anggap ini asisten, bukan auto-complete.
// ---------------------------------------------------------------------------

namespace tp::pathfinder {
    bool enabled = false;

    static PlayerObject* s_scratchGhost = nullptr;

    // Dipanggil dari hook PlayLayer::pauseGame (Macro.cpp), sama alasannya
    // kayak tp::trajectory::cleanup() -- ghost yang nempel permanen di
    // m_objectLayer kecurigaan kuat jadi penyebab crash pas pause dipencet.
    void cleanup() {
        if (s_scratchGhost) { s_scratchGhost->removeFromParent(); s_scratchGhost = nullptr; }
    }

    // Simulate `steps` frames ahead starting from a copy of the real player,
    // holding `holdJump` the whole time. Returns true if the ghost survives.
    static bool survives(GJBaseGameLayer* gjbgl, PlayerObject* ghost, bool holdJump, int steps) {
        tp::trajectory::simulating = true;

        if (holdJump) ghost->pushButton(PlayerButton::Jump);
        else ghost->releaseButton(PlayerButton::Jump);

        bool alive = true;
        float delta = 1.f / 4.f;

        for (int i = 0; i < steps; i++) {
            ghost->m_collisionLogTop->removeAllObjects();
            ghost->m_collisionLogBottom->removeAllObjects();
            ghost->m_collisionLogLeft->removeAllObjects();
            ghost->m_collisionLogRight->removeAllObjects();

            gjbgl->checkCollisions(ghost, delta, false);

            if (tp::trajectory::simulationEnded) {
                tp::trajectory::simulationEnded = false;
                alive = false;
                break;
            }

            ghost->update(delta);
            ghost->updateRotation(delta);
            ghost->updatePlayerScale();
        }

        tp::trajectory::simulating = false;
        return alive;
    }

    // Decide whether we should toggle the jump button right now.
    // `currentlyHeld` = is the real player currently holding jump.
    bool shouldToggle(GJBaseGameLayer* gjbgl, PlayerObject* real, PlayerObject* scratchGhost, bool currentlyHeld) {
        int steps = tp::settings().pathfinderLookahead;

#define TP_COPY(a, b) do { \
            (a)->copyAttributes((b)); \
            (a)->setRotation((b)->getRotation()); \
            (a)->m_yVelocity = (b)->m_yVelocity; \
            (a)->m_isOnGround = (b)->m_isOnGround; \
        } while (0)

        TP_COPY(scratchGhost, real);
        bool keepsSurvives = survives(gjbgl, scratchGhost, currentlyHeld, steps);

        TP_COPY(scratchGhost, real);
        bool toggleSurvives = survives(gjbgl, scratchGhost, !currentlyHeld, steps);
#undef TP_COPY

        if (keepsSurvives) return false;      // staying the course is safe, do nothing
        if (toggleSurvives) return true;       // toggling saves the ghost, do it
        return false;                          // both branches die — don't guess
    }
}

class $modify(TPPathfinderGJBGL, GJBaseGameLayer) {
    void update(float dt) {
        GJBaseGameLayer::update(dt);

        // Sama kayak Trajectory.cpp: jangan jalan di Level Editor, cuma di
        // gameplay beneran.
        if (!PlayLayer::get()) return;

        auto& s = tp::settings();
        if (!s.pathfinderEnabled || !this->m_player1) return;

        if (!tp::pathfinder::s_scratchGhost) {
            tp::pathfinder::s_scratchGhost = PlayerObject::create(1, 1, this, this, true);
            tp::pathfinder::s_scratchGhost->setVisible(false);
            this->m_objectLayer->addChild(tp::pathfinder::s_scratchGhost);
        }

        bool held = this->m_player1->m_holdingButtons[static_cast<int>(PlayerButton::Jump)];
        bool toggle = tp::pathfinder::shouldToggle(this, this->m_player1, tp::pathfinder::s_scratchGhost, held);

        if (toggle) {
            this->handleButton(!held, (int)PlayerButton::Jump, true);
        }
    }
};
