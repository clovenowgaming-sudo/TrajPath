#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PlayerObject.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// Kenapa trajectory versi "klasik" (eclipse, XDBot, uvBot...) lag di hp low-end:
// lihat komentar lama di bawah -- intinya: throttle + simulasi lebih pendek +
// gak gambar overlay hitbox per step.
//
// PENTING -- FIX CRASH SAAT PAUSE:
//   Ghost PlayerObject & CCDrawNode dulu dibuat SEKALI terus nempel terus
//   selama level (disimpan di m_fields milik GJBaseGameLayer). Ternyata itu
//   bikin crash pas tombol pause dipencet (PlayLayer::pauseGame crash di
//   kode game sendiri, konsisten di alamat yang sama, bahkan setelah semua
//   mod lain yang dicurigai di-disable) -- paling masuk akal: pauseGame
//   nge-iterate/nyentuh children m_objectLayer dan ghost player "asing" yang
//   nempel permanen di situ bikin dia nyasar.
//   Fix: ghost & node sekarang disimpan sebagai STATIC (bukan per-instance
//   m_fields) supaya bisa dibersihin dari hook PlayLayer::pauseGame (lihat
//   Macro.cpp) SEBELUM pauseGame asli jalan. Abis itu dibikin ulang lagi
//   secara lazy pas trajectory jalan lagi.
// ---------------------------------------------------------------------------

namespace tp::trajectory {
    bool simulating = false;
    bool simulationEnded = false;

    bool lastHoldSurvives = true;
    bool lastReleaseSurvives = true;

    static PlayerObject* s_ghosts[2] = { nullptr, nullptr };
    static CCDrawNode* s_node = nullptr;

    // Dipanggil dari hook PlayLayer::pauseGame (Macro.cpp) SEBELUM pauseGame
    // asli dipanggil, biar ghost gak lagi jadi child yang nyangkut pas game
    // ngelakuin apapun itu yang bikin crash saat pause.
    void cleanup() {
        if (s_ghosts[0]) { s_ghosts[0]->removeFromParent(); s_ghosts[0] = nullptr; }
        if (s_ghosts[1]) { s_ghosts[1]->removeFromParent(); s_ghosts[1] = nullptr; }
        if (s_node) { s_node->removeFromParent(); s_node = nullptr; }
    }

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

        // Cuma jalan di gameplay beneran (PlayLayer), JANGAN di Level Editor.
        if (!PlayLayer::get()) return;

        static int resyncCounter = 0;
        if (++resyncCounter >= 30) {
            resyncCounter = 0;
            tp::settings().reload();
        }

        auto& s = tp::settings();
        if (!s.trajectoryEnabled) {
            if (tp::trajectory::s_node) tp::trajectory::s_node->setVisible(false);
            return;
        }

        if (!tp::trajectory::s_ghosts[0] || !tp::trajectory::s_ghosts[1] || !tp::trajectory::s_node) {
            tp::trajectory::s_ghosts[0] = PlayerObject::create(1, 1, this, this, true);
            tp::trajectory::s_ghosts[1] = PlayerObject::create(1, 1, this, this, true);
            tp::trajectory::s_node = CCDrawNode::create();

            tp::trajectory::s_ghosts[0]->setVisible(false);
            tp::trajectory::s_ghosts[1]->setVisible(false);
            tp::trajectory::s_node->setVisible(true);

            ccBlendFunc blend;
            blend.src = GL_SRC_ALPHA;
            blend.dst = GL_ONE_MINUS_SRC_ALPHA;
            tp::trajectory::s_node->setBlendFunc(blend);

            this->m_objectLayer->addChild(tp::trajectory::s_ghosts[0]);
            this->m_objectLayer->addChild(tp::trajectory::s_ghosts[1]);
            this->addChild(tp::trajectory::s_node, 1000);
        }

        tp::trajectory::s_node->setVisible(true);

        m_fields->frameCounter++;
        if (m_fields->frameCounter < s.trajectoryInterval) return;
        m_fields->frameCounter = 0;

        tp::trajectory::s_node->clear();

#define TP_COPY_PLAYER(a, b) do { \
            (a)->copyAttributes((b)); \
            (a)->setRotation((b)->getRotation()); \
            (a)->m_yVelocity = (b)->m_yVelocity; \
            (a)->m_isOnGround = (b)->m_isOnGround; \
        } while (0)

        if (this->m_player1) {
            TP_COPY_PLAYER(tp::trajectory::s_ghosts[0], this->m_player1);
            TP_COPY_PLAYER(tp::trajectory::s_ghosts[1], this->m_player1);
            tp::trajectory::run(this, tp::trajectory::s_ghosts, tp::trajectory::s_node);
        }

        if (this->m_player2 && this->m_gameState.m_isDualMode) {
            TP_COPY_PLAYER(tp::trajectory::s_ghosts[0], this->m_player2);
            TP_COPY_PLAYER(tp::trajectory::s_ghosts[1], this->m_player2);
            tp::trajectory::run(this, tp::trajectory::s_ghosts, tp::trajectory::s_node);
        }
#undef TP_COPY_PLAYER
    }
};

// NOTE: hook PlayLayer::destroyPlayer DAN PlayLayer::pauseGame ada di
// Macro.cpp -- biar semua perubahan state seputar play/pause/mati kekumpul
// di satu tempat, gak kecer-cer di banyak file.
