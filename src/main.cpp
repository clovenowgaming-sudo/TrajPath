#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

$on_mod(Loaded) {
    tp::settings().reload();

    for (auto key : {
        "trajectory-enabled", "trajectory-performance-mode",
        "trajectory-length", "trajectory-update-interval",
        "pathfinder-enabled", "pathfinder-lookahead"
    }) {
        geode::Mod::get()->getSettingV3(key)->addValueChangedCallback(
            [](geode::SettingV3*) { tp::settings().reload(); }
        );
    }
}
