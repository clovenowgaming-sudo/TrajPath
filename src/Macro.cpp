#include <Geode/Geode.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>

#include <gdr/gdr.hpp>
#include <gdr/physics_extension.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// ---------------------------------------------------------------------------
// MACRO (record / play) — pakai GDReplayFormat (gdr2) biar portable dan
// kompatibel sama bot lain yang pakai format yang sama.
//
// BUG YANG DIPERBAIKI (ada di uvBot & XDBot, dan bot2 sejenis):
// Bot2 itu merekam INPUT doang dan ngandelin resetLevel() buat "membersihkan"
// input yang nyangkut lewat frame kematian. Masalahnya, momen kematian itu
// sendiri TIDAK PERNAH direkam sebagai event eksplisit — jadi pas direplay,
// device/ frame-rate lain atau physics yang dikit aja beda bisa bikin
// kematian kejadian di frame yang salah (ketuker satu/dua tick), atau malah
// nggak kejadian sama sekali kalau ada sedikit divergensi.
//
// GDReplayFormat sendiri udah punya field khusus buat ini: `deaths`
// (vector<uint64_t>) — daftar frame yang tempat matinya terjadi, terpisah
// dari input. Jadi solusinya:
//   1. Pas REKAM: hook PlayLayer::destroyPlayer, dan kalau itu kematian asli
//      (bukan noclip, bukan simulasi trajectory/pathfinder), langsung push
//      frame sekarang ke `replay.deaths` SEBELUM resetLevel() jalan.
//   2. Pas PLAY: selain muter input seperti biasa, tiap frame kita cek kalau
//      frame sekarang ada di `replay.deaths` -> paksa panggil destroyPlayer
//      di frame itu juga, walaupun physics-nya kebetulan sedikit meleset.
// Hasilnya: momen mati selalu sinkron ke rekaman asli, bukan "nebak" dari
// hasil simulasi ulang.
// ---------------------------------------------------------------------------

namespace tp::macro {
    using Input = PhysicsInput;

    struct Replay : gdr::Replay<Replay, Input> {
        Replay() : gdr::Replay<Replay, Input>("TrajPath", 1) {}
    };

    static Replay replay;
    static size_t nextInputIndex = 0;
    static size_t nextDeathIndex = 0;

    static bool p1Holding = false;
    static bool p2Holding = false;
    static bool permitPress = false;

    tp::MacroState state = tp::MacroState::None;

    // Geode 6.x switched Mod::getSaveDir() (and most path-returning APIs)
    // from std::filesystem::path to asp::fs::Path (see the v5->v6 migration
    // guide). asp::fs::Path has its own safe, non-throwing .string(), so we
    // just bounce through that whenever something (like GDReplayFormat,
    // which is a standalone lib and only knows std::filesystem::path) needs
    // the standard type.
    static asp::fs::Path macroDir() {
        auto dir = Mod::get()->getSaveDir() / "macros";
        (void)file::createDirectoryAll(dir);
        return dir;
    }

    static std::filesystem::path toStdPath(asp::fs::Path const& p) {
        return std::filesystem::path(p.string());
    }

    frame_t currentFrame() {
        auto pl = PlayLayer::get();
        return pl ? static_cast<frame_t>(pl->m_gameState.m_currentProgress) : 0;
    }

    void startRecording() {
        replay = Replay();
        replay.gameVersion = GEODE_COMP_GD_VERSION;
        replay.framerate = 240.0;
        nextInputIndex = 0;
        nextDeathIndex = 0;
        p1Holding = p2Holding = false;
        state = tp::MacroState::Recording;
        Notification::create("TrajPath: mulai rekam", NotificationIcon::Info)->show();
    }

    void startPlaying() {
        replay.sortInputs();
        std::sort(replay.deaths.begin(), replay.deaths.end());
        nextInputIndex = 0;
        nextDeathIndex = 0;
        state = tp::MacroState::Playing;
        Notification::create("TrajPath: play macro", NotificationIcon::Info)->show();
    }

    void stop() {
        state = tp::MacroState::None;
    }

    bool saveToFile(std::string const& name) {
        auto path = toStdPath(macroDir() / (name + ".gdr2"));
        auto res = replay.exportData(path);
        if (res.isErr()) {
            log::warn("TrajPath: gagal nyimpen macro: {}", res.unwrapErr());
            return false;
        }
        return true;
    }

    bool loadFromFile(std::string const& name) {
        auto path = toStdPath(macroDir() / (name + ".gdr2"));
        auto res = Replay::importData(path);
        if (res.isErr()) {
            log::warn("TrajPath: gagal muat macro: {}", res.unwrapErr());
            return false;
        }
        replay = std::move(res).unwrap();
        return true;
    }

    std::vector<std::string> listMacros() {
        // Plain std::filesystem on a string we already own (built from
        // asp::fs::Path::string(), which is always valid UTF-8) — this
        // avoids needing the exact asp::fs::iterDir() entry API, which
        // we can't verify against this exact SDK snapshot.
        std::vector<std::string> names;
        std::filesystem::path dir(macroDir().string());
        std::error_code ec;
        if (!std::filesystem::exists(dir, ec)) return names;
        for (auto& entry : std::filesystem::directory_iterator(dir, ec)) {
            if (entry.path().extension() == ".gdr2") {
                names.push_back(entry.path().stem().string());
            }
        }
        return names;
    }

    // Called from the handleButton hook while recording.
    bool onButton(GJBaseGameLayer* self, bool down, int button, bool isPlayer1) {
        if (state == tp::MacroState::Recording) {
            bool& holding = isPlayer1 ? p1Holding : p2Holding;
            if (down == holding) return true;
            holding = down;

            auto* player = isPlayer1 ? self->m_player1 : self->m_player2;

            Input input(
                currentFrame(),
                static_cast<uint8_t>(button),
                !isPlayer1,
                down,
                player ? player->m_position.x : 0.f,
                player ? player->m_position.y : 0.f,
                player ? player->getRotation() : 0.f,
                0.0,
                player ? player->m_yVelocity : 0.0
            );
            replay.inputs.push_back(input);
            return true;
        }
        if (state == tp::MacroState::Playing) {
            return permitPress;
        }
        return true;
    }

    // Called every real game frame while playing a macro.
    void updatePlayback(GJBaseGameLayer* self) {
        if (state != tp::MacroState::Playing) return;

        frame_t frame = currentFrame();

        while (nextInputIndex < replay.inputs.size() && replay.inputs[nextInputIndex].frame == frame) {
            auto& in = replay.inputs[nextInputIndex];
            permitPress = true;
            self->handleButton(in.down, in.button, !in.player2);
            permitPress = false;
            nextInputIndex++;
        }

        // --- the actual bug fix: force the death at the exact recorded frame ---
        while (nextDeathIndex < replay.deaths.size() && replay.deaths[nextDeathIndex] <= frame) {
            auto pl = PlayLayer::get();
            if (pl && self->m_player1 && !self->m_player1->m_isDead) {
                pl->destroyPlayer(self->m_player1, nullptr);
            }
            nextDeathIndex++;
        }
    }

    // Called from the destroyPlayer hook when a REAL death happens while
    // recording (not a simulated ghost death).
    void onRealDeath() {
        if (state != tp::MacroState::Recording) return;
        replay.deaths.push_back(currentFrame());
    }
}

class $modify(TPMacroGJBGL, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (!PlayLayer::get()) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        if (tp::macro::onButton(this, down, button, isPlayer1)) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
        }
    }

    void update(float dt) {
        GJBaseGameLayer::update(dt);
        if (!PlayLayer::get()) return;
        tp::macro::updatePlayback(this);
    }
};

class $modify(TPMacroPlayLayer, PlayLayer) {
    // FIX CRASH SAAT PENCET PAUSE: ghost PlayerObject dari Trajectory &
    // Pathfinder yang nempel permanen di m_objectLayer kecurigaan kuat jadi
    // pemicu crash di PlayLayer::pauseGame bawaan game (konsisten di alamat
    // yang sama, bahkan setelah mod lain yang dicurigai di-disable semua).
    // Jadi: buang ghost-nya SEBELUM pauseGame asli jalan, biar gak ada objek
    // "asing" yang ketata/ke-iterate pas game masuk mode pause. Nanti
    // dibikin ulang otomatis (lazy) begitu trajectory/pathfinder jalan lagi.
    void pauseGame(bool pause) {
        tp::trajectory::cleanup();
        tp::pathfinder::cleanup();
        PlayLayer::pauseGame(pause);
    }

    void destroyPlayer(PlayerObject* p0, GameObject* p1) {
        // Ghost deaths from Trajectory / Pathfinder simulation never reach
        // the real game — just flag the simulation loop to stop.
        if (tp::trajectory::simulating) {
            tp::trajectory::simulationEnded = true;
            return;
        }

        // Record the real death BEFORE calling the original, since the
        // original can trigger resetLevel() / state changes synchronously.
        tp::macro::onRealDeath();

        PlayLayer::destroyPlayer(p0, p1);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        if (tp::macro::state == tp::MacroState::Playing) {
            tp::macro::nextInputIndex = 0;
            tp::macro::nextDeathIndex = 0;
        }
    }

    void playEndAnimationToPos(cocos2d::CCPoint p0) {
        PlayLayer::playEndAnimationToPos(p0);
        if (tp::macro::state == tp::MacroState::Recording) {
            tp::macro::state = tp::MacroState::None;
            Notification::create("TrajPath: rekam selesai (level clear)", NotificationIcon::Success)->show();
        }
    }
};
