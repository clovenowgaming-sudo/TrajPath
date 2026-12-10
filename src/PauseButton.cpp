#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

class $modify(TPPauseLayer, PauseLayer) {
    bool init(bool unfocused) {
        if (!PauseLayer::init(unfocused)) return false;

        auto menu = this->getChildByID("pause-menu");
        if (!menu) menu = this->getChildByType<CCMenu>(0);
        if (!menu) return true;

        // "T" sprite — a simple colored circle with a letter, so it doesn't
        // depend on any custom image resource and still toggles ON/OFF
        // visually like the other pause buttons.
        auto circle = CircleButtonSprite::create(
            CCLabelBMFont::create("T", "bigFont.fnt"),
            CircleBaseColor::Green,
            CircleBaseSize::MediumAlt
        );
        circle->setScale(0.8f);

        auto btn = CCMenuItemSpriteExtra::create(
            circle, this, menu_selector(TPPauseLayer::onTrajPathButton)
        );
        btn->setID("trajpath-toggle-button"_spr);

        menu->addChild(btn);
        menu->updateLayout();

        return true;
    }

    void onTrajPathButton(CCObject*) {
        tp::togglePanel();
    }
};
