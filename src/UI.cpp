#include <Geode/Geode.hpp>
#include <Geode/ui/TextInput.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

// NOTE: ini sengaja TIDAK pakai geode::Popup<...> -- di snapshot Geode 6.1.0
// yang dipakai CI kamu, template itu gagal resolve sama sekali ("unknown
// template name 'Popup'"), kemungkinan karena rework internal popup system
// (lihat changelog "Use Geode's nodes in geode::Popup"). Daripada nebak-nebak
// API popup yang lagi berubah, panel ini dibikin sebagai CCLayerColor polos
// yang ditaruh langsung di scene -- jauh lebih stabil lintas versi Geode.

namespace tp::macro {
    // Declared in Macro.cpp
    void startRecording();
    void startPlaying();
    void stop();
    bool saveToFile(std::string const& name);
    bool loadFromFile(std::string const& name);
    std::vector<std::string> listMacros();
    extern tp::MacroState state;
}

class TrajPathPanel : public CCLayerColor {
protected:
    enum class Tab { Trajectory, Pathfinder, Macro };
    Tab m_tab = Tab::Trajectory;

    CCNode* m_body = nullptr;
    CCNode* m_content = nullptr;
    CCLabelBMFont* m_status = nullptr;
    TextInput* m_nameInput = nullptr;

    static constexpr float kWidth = 320.f;
    static constexpr float kHeight = 260.f;

    bool init() {
        if (!CCLayerColor::initWithColor({ 0, 0, 0, 180 })) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        this->setContentSize(winSize);
        this->setTouchEnabled(true);
        this->setZOrder(1000);

        auto body = CCLayerColor::create({ 20, 20, 28, 235 }, kWidth, kHeight);
        body->setPosition({
            (winSize.width - kWidth) / 2.f,
            (winSize.height - kHeight) / 2.f
        });
        this->addChild(body);
        m_body = body;

        auto title = CCLabelBMFont::create("TrajPath", "bigFont.fnt");
        title->setScale(0.6f);
        title->setPosition({ kWidth / 2, kHeight - 20 });
        m_body->addChild(title);

        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.7f);
        auto closeMenu = CCMenu::create();
        auto closeBtn = CCMenuItemSpriteExtra::create(closeSpr, this, menu_selector(TrajPathPanel::onClosePressed));
        closeBtn->setPosition({ 14, kHeight - 16 });
        closeMenu->addChild(closeBtn);
        closeMenu->setPosition({ 0, 0 });
        m_body->addChild(closeMenu);

        auto tabMenu = CCMenu::create();
        tabMenu->setPosition({ kWidth / 2, kHeight - 48 });
        tabMenu->setLayout(RowLayout::create()->setGap(8.f));

        auto makeTabBtn = [&](char const* text, Tab tab) {
            auto label = CCLabelBMFont::create(text, "bigFont.fnt");
            label->setScale(0.4f);
            auto btn = CCMenuItemSpriteExtra::create(label, this, menu_selector(TrajPathPanel::onTab));
            btn->setTag(static_cast<int>(tab));
            tabMenu->addChild(btn);
        };
        makeTabBtn("Trajectory", Tab::Trajectory);
        makeTabBtn("Pathfinder", Tab::Pathfinder);
        makeTabBtn("Macro", Tab::Macro);

        tabMenu->updateLayout();
        m_body->addChild(tabMenu);

        rebuildContent();
        return true;
    }

    void onClosePressed(CCObject*) {
        this->closeAndDestroy();
    }

    void onTab(CCObject* sender) {
        m_tab = static_cast<Tab>(sender->getTag());
        rebuildContent();
    }

    void rebuildContent() {
        if (m_content) {
            m_content->removeFromParent();
            m_content = nullptr;
        }

        switch (m_tab) {
            case Tab::Trajectory: m_content = buildTrajectoryTab(); break;
            case Tab::Pathfinder: m_content = buildPathfinderTab(); break;
            case Tab::Macro:      m_content = buildMacroTab(); break;
        }

        m_body->addChild(m_content);
    }

    CCMenuItemToggler* makeToggle(CCMenu* menu, CCPoint pos, bool initial, SEL_MenuHandler sel) {
        auto off = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto on = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        auto toggler = CCMenuItemToggler::create(off, on, this, sel);
        toggler->toggle(initial);
        toggler->setPosition(pos);
        menu->addChild(toggler);
        return toggler;
    }

    CCNode* buildTrajectoryTab() {
        auto layer = CCNode::create();
        auto menu = CCMenu::create();
        menu->setPosition({ 0, 0 });

        float cx = kWidth / 2;
        float top = kHeight - 90;

        auto label1 = CCLabelBMFont::create("Trajectory ON/OFF", "chatFont.fnt");
        label1->setPosition({ cx - 70, top });
        label1->setScale(0.6f);
        label1->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label1);
        makeToggle(menu, { cx + 90, top }, tp::settings().trajectoryEnabled, menu_selector(TrajPathPanel::onToggleTrajectory));

        auto label2 = CCLabelBMFont::create("Performance Mode (HP kentang)", "chatFont.fnt");
        label2->setPosition({ cx - 70, top - 30 });
        label2->setScale(0.5f);
        label2->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label2);
        makeToggle(menu, { cx + 90, top - 30 }, tp::settings().performanceMode, menu_selector(TrajPathPanel::onTogglePerf));

        auto info = CCLabelBMFont::create(
            "Hijau = jalur TAHAN jump, dot hijau di ujung = AMAN\nMerah = jalur LEPAS jump, dot merah = BAHAYA/mati\nAtur panjang & interval di Mod Settings.",
            "chatFont.fnt"
        );
        info->setScale(0.38f);
        info->setPosition({ cx, top - 80 });
        info->setAlignment(kCCTextAlignmentCenter);
        layer->addChild(info);

        layer->addChild(menu);
        return layer;
    }

    void onToggleTrajectory(CCObject*) {
        bool v = !Mod::get()->getSettingValue<bool>("trajectory-enabled");
        Mod::get()->setSettingValue("trajectory-enabled", v);
        tp::settings().reload();
    }

    void onTogglePerf(CCObject*) {
        bool v = !Mod::get()->getSettingValue<bool>("trajectory-performance-mode");
        Mod::get()->setSettingValue("trajectory-performance-mode", v);
        tp::settings().reload();
    }

    CCNode* buildPathfinderTab() {
        auto layer = CCNode::create();
        auto menu = CCMenu::create();

        float cx = kWidth / 2;
        float top = kHeight - 90;

        auto label1 = CCLabelBMFont::create("Pathfinder (Auto Assist)", "chatFont.fnt");
        label1->setPosition({ cx - 70, top });
        label1->setScale(0.5f);
        label1->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label1);
        makeToggle(menu, { cx + 90, top }, tp::settings().pathfinderEnabled, menu_selector(TrajPathPanel::onTogglePathfinder));

        auto warn = CCLabelBMFont::create(
            "Eksperimental: simulasi lookahead pendek,\nbukan solver penuh. Bagus buat timing\nlonggar, belum tentu tembus level susah.",
            "chatFont.fnt"
        );
        warn->setScale(0.38f);
        warn->setPosition({ cx, top - 55 });
        warn->setAlignment(kCCTextAlignmentCenter);
        layer->addChild(warn);

        layer->addChild(menu);
        return layer;
    }

    void onTogglePathfinder(CCObject*) {
        bool v = !Mod::get()->getSettingValue<bool>("pathfinder-enabled");
        Mod::get()->setSettingValue("pathfinder-enabled", v);
        tp::settings().reload();
    }

    CCNode* buildMacroTab() {
        auto layer = CCNode::create();
        auto menu = CCMenu::create();

        float cx = kWidth / 2;
        float top = kHeight - 85;

        m_status = CCLabelBMFont::create(statusText().c_str(), "chatFont.fnt");
        m_status->setScale(0.45f);
        m_status->setPosition({ cx, top });
        layer->addChild(m_status);

        auto recordLabel = ButtonSprite::create("Record");
        recordLabel->setScale(0.65f);
        auto recordBtn = CCMenuItemSpriteExtra::create(recordLabel, this, menu_selector(TrajPathPanel::onRecord));
        recordBtn->setPosition({ cx - 85, top - 35 });
        menu->addChild(recordBtn);

        auto playLabel = ButtonSprite::create("Play");
        playLabel->setScale(0.65f);
        auto playBtn = CCMenuItemSpriteExtra::create(playLabel, this, menu_selector(TrajPathPanel::onPlay));
        playBtn->setPosition({ cx - 25, top - 35 });
        menu->addChild(playBtn);

        auto stopLabel = ButtonSprite::create("Stop", "goldFont.fnt", "GJ_button_06.png");
        stopLabel->setScale(0.65f);
        auto stopBtn = CCMenuItemSpriteExtra::create(stopLabel, this, menu_selector(TrajPathPanel::onStop));
        stopBtn->setPosition({ cx + 35, top - 35 });
        menu->addChild(stopBtn);

        m_nameInput = TextInput::create(140.f, "nama macro");
        m_nameInput->setPosition({ cx, top - 70 });
        layer->addChild(m_nameInput);

        auto saveLabel = ButtonSprite::create("Save");
        saveLabel->setScale(0.55f);
        auto saveBtn = CCMenuItemSpriteExtra::create(saveLabel, this, menu_selector(TrajPathPanel::onSave));
        saveBtn->setPosition({ cx - 45, top - 100 });
        menu->addChild(saveBtn);

        auto loadLabel = ButtonSprite::create("Load");
        loadLabel->setScale(0.55f);
        auto loadBtn = CCMenuItemSpriteExtra::create(loadLabel, this, menu_selector(TrajPathPanel::onLoad));
        loadBtn->setPosition({ cx + 45, top - 100 });
        menu->addChild(loadBtn);

        layer->addChild(menu);
        return layer;
    }

    std::string statusText() {
        switch (tp::macro::state) {
            case tp::MacroState::Recording: return "Status: REKAM...";
            case tp::MacroState::Playing: return "Status: MAIN...";
            default: return "Status: diam";
        }
    }

    void refreshStatus() {
        if (m_status) m_status->setString(statusText().c_str());
    }

    void onRecord(CCObject*) { tp::macro::startRecording(); refreshStatus(); }
    void onPlay(CCObject*) { tp::macro::startPlaying(); refreshStatus(); }
    void onStop(CCObject*) { tp::macro::stop(); refreshStatus(); }

    void onSave(CCObject*) {
        auto name = m_nameInput ? m_nameInput->getString() : "";
        if (name.empty()) name = "macro";
        bool ok = tp::macro::saveToFile(name);
        Notification::create(
            ok ? "Macro disimpan" : "Gagal simpan macro",
            ok ? NotificationIcon::Success : NotificationIcon::Error
        )->show();
    }

    void onLoad(CCObject*) {
        auto name = m_nameInput ? m_nameInput->getString() : "";
        if (name.empty()) name = "macro";
        bool ok = tp::macro::loadFromFile(name);
        Notification::create(
            ok ? "Macro dimuat" : "Gagal muat macro (cek nama)",
            ok ? NotificationIcon::Success : NotificationIcon::Error
        )->show();
    }

public:
    void closeAndDestroy();

    static TrajPathPanel* create() {
        auto ret = new TrajPathPanel();
        if (ret->init()) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

namespace tp {
    static TrajPathPanel* s_panel = nullptr;

    bool isPanelOpen() {
        return s_panel != nullptr;
    }

    void togglePanel() {
        if (s_panel) {
            s_panel->closeAndDestroy();
            return;
        }
        s_panel = TrajPathPanel::create();
        if (s_panel) {
            auto scene = CCDirector::sharedDirector()->getRunningScene();
            if (scene) scene->addChild(s_panel, 1000);
        }
    }

    static void clearPanelPointer() {
        s_panel = nullptr;
    }
}

void TrajPathPanel::closeAndDestroy() {
    this->removeFromParent();
    tp::clearPanelPointer();
}
