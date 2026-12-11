#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Kenapa trajectory versi "klasik" (eclipse, XDBot, uvBot...) lag di hp low-end:
//   - Simulasi sampai ~100 step fisika PER ghost, PER frame nyata, buat KEDUA
//     ghost (tahan jump & lepas jump) -> sampai 200 collision check tiap 1
//     frame render.
//   - Dihitung ulang tiap frame walau posisi pemain belum berubah banyak.
//   - 1 drawSegment() per step simulasi.
//
// Apa yang beda di versi ini biar tetap 60fps di hp low-end:
//   1. Throttling: cuma dihitung ulang tiap `trajectoryInterval` frame nyata
//      (default 3, dipaksa >=4 di Performance Mode).
//   2. Panjang simulasi default 40 step (dipaksa maks 25 di Performance
//      Mode), bukan 100.
//   3. Nggak gambar overlay hitbox/oriented-box per step, cuma garis jalur +
//      1 titik di ujung.
//   4. Ghost dibuat sekali, dipakai ulang terus (nggak dialokasi ulang).
//
// PREDIKSI "JUMP POSSIBLE / BAHAYA":
//   Tiap ghost dicek apakah SELAMAT sampai akhir window simulasi, atau mati
//   duluan (kena spike/hazard). Ditandai lewat titik di ujung garis:
//     - hijau = selamat sepanjang window simulasi
//     - merah = diprediksi mati sebelum window itu selesai
//   (Sengaja TANPA label teks di layar -- cukup warna dot aja.)
// ---------------------------------------------------------------------------

namespace tp::trajectory {
    bool simulating = false;
    bool simulationEnded = false;

    bool lastHoldSurvives = true;
    bool lastReleaseSurvives = true;

    // Returns true kalau ghost selamat sepanjang window simulasi.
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

        // Titik di ujung jalur: hijau = aman sejauh ini, merah = diprediksi
        // mati di cabang ini dalam window simulasi.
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

        static int resyncCounter = 0;
        if (++resyncCounter >= 30) {
            resyncCounter = 0;
            tp::settings().reload();
        }

        auto& s = tp::settings();
        if (!s.trajectoryEnabled) {
            if (m_fields->node) m_fields->node->setVisible(false);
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
            this->addChild(m_fields->node, 1000);
        }

        m_fields->node->setVisible(true);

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
    }
};

// NOTE: hook PlayLayer::destroyPlayer ada di Macro.cpp -- dia perlu lihat
// tiap kematian asli (buat fix bug death-not-recorded), jadi sekalian handle
// short-circuit kematian ghost palsu pas simulasi trajectory/pathfinder lewat
// tp::trajectory::simulating / tp::trajectory::simulationEnded.
