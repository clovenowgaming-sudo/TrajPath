#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// NOTE: Mod::getSettingV3() tidak ada di snapshot Geode 6.1.0 ini, jadi
// nggak ada listener real-time buat perubahan setting. Nggak masalah --
// Trajectory.cpp sudah punya "safety-net resync" yang baca ulang
// tp::settings().reload() tiap ~0.5 detik (30 frame) selama di dalam level,
// jadi perubahan di Mod Settings / panel tetap kepakai, cuma delay dikit.
$on_mod(Loaded) {
    tp::settings().reload();
}
