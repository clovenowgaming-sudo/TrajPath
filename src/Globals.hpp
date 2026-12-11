#pragma once

#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>

// Shared state for the whole mod. Kept tiny on purpose: everything here is
// read extremely often (every physics frame), so we cache setting values
// instead of calling Mod::get()->getSettingValue<T>(...) every frame, which
// is one of the reasons bots like this can get heavy on low-end phones.

namespace tp {

using frame_t = uint64_t;

enum class MacroState {
    None,
    Recording,
    Playing
};

struct Settings {
    bool trajectoryEnabled = false;
    bool performanceMode = true;
    int trajectoryLength = 40;
    int trajectoryInterval = 3;

    bool pathfinderEnabled = false;
    int pathfinderLookahead = 25;

    // Reload cached values from the mod's settings. Call this from
    // Mod::get()->listenForSettingChanges or once on scene load — never
    // every frame.
    void reload() {
        auto mod = geode::Mod::get();
        trajectoryEnabled   = mod->getSettingValue<bool>("trajectory-enabled");
        performanceMode     = mod->getSettingValue<bool>("trajectory-performance-mode");
        trajectoryLength    = mod->getSettingValue<int64_t>("trajectory-length");
        trajectoryInterval  = mod->getSettingValue<int64_t>("trajectory-update-interval");
        pathfinderEnabled   = mod->getSettingValue<bool>("pathfinder-enabled");
        pathfinderLookahead = mod->getSettingValue<int64_t>("pathfinder-lookahead");

        if (performanceMode) {
            // Hard caps for "HP kentang" mode, regardless of what the user
            // set the sliders to — this is what actually keeps it at 60fps
            // on weak devices.
            trajectoryLength   = std::min(trajectoryLength, 25);
            trajectoryInterval = std::max(trajectoryInterval, 4);
        }
    }
};

inline Settings& settings() {
    static Settings s;
    return s;
}

// Toggle used by the pause-menu button to show/hide the TrajPath panel.
void togglePanel();
bool isPanelOpen();

namespace trajectory {
    // true while a ghost (trajectory or pathfinder lookahead) simulation is
    // running this real frame. Used to make the simulated ghost's "death"
    // not trigger a real destroyPlayer / real game-over.
    extern bool simulating;
    // Set to true by the destroyPlayer hook when a simulated ghost would
    // have died, so the simulation loop can stop early instead of running
    // all the way to the step limit for nothing.
    extern bool simulationEnded;

    // Result of the most recent trajectory simulation: whether holding /
    // releasing jump survives the whole lookahead window. Used to drive the
    // "AMAN / BAHAYA" status display.
    extern bool lastHoldSurvives;
    extern bool lastReleaseSurvives;

    // Buang ghost PlayerObject + CCDrawNode dari scene (dipanggil sebelum
    // PlayLayer::pauseGame asli jalan -- lihat Macro.cpp). Lazy-recreated
    // lagi di update() berikutnya.
    void cleanup();
}

namespace pathfinder {
    void cleanup();
}

}
