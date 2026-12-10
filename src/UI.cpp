#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/ScrollLayer.hpp>

#include "Globals.hpp"

using namespace geode::prelude;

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

class TrajPathPopup : public geode::Popup<> {
protected:
    enum class Tab { Trajectory, Pathfinder, Macro };
    Tab m_tab = Tab::Trajectory;

    CCNode* m_content = nullptr;
    CCLabelBMFont* m_status = nullptr;
    TextInput* m_nameInput = nullptr;

    bool setup() override {
        this->setTitle("TrajPath");

        auto size = m_mainLayer->getContentSize();

        auto tabMenu = CCMenu::create();
        tabMenu->setPosition({ size.width / 2, size.height - 48 });
        tabMenu->setLayout(RowLayout::create()->setGap(8.f));

        auto makeTabBtn = [&](char const* text, Tab tab) {
            auto label = CCLabelBMFont::create(text, "bigFont.fnt");
            label->setScale(0.45f);
            auto btn = CCMenuItemSpriteExtra::create(label, this, menu_selector(TrajPathPopup::onTab));
            btn->setTag(static_cast<int>(tab));
            tabMenu->addChild(btn);
        };
        makeTabBtn("Trajectory", Tab::Trajectory);
        makeTabBtn("Pathfinder", Tab::Pathfinder);
        makeTabBtn("Macro", Tab::Macro);

        tabMenu->updateLayout();
        m_mainLayer->addChild(tabMenu);

        rebuildContent();
        return true;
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

        m_mainLayer->addChild(m_content);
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

        auto size = m_mainLayer->getContentSize();
        float cx = size.width / 2;
        float top = size.height - 100;

        auto label1 = CCLabelBMFont::create("Trajectory ON/OFF", "chatFont.fnt");
        label1->setPosition({ cx - 70, top });
        label1->setScale(0.6f);
        label1->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label1);
        makeToggle(menu, { cx + 90, top }, tp::settings().trajectoryEnabled, menu_selector(TrajPathPopup::onToggleTrajectory));

        auto label2 = CCLabelBMFont::create("Performance Mode (HP kentang)", "chatFont.fnt");
        label2->setPosition({ cx - 70, top - 30 });
        label2->setScale(0.5f);
        label2->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label2);
        makeToggle(menu, { cx + 90, top - 30 }, tp::settings().performanceMode, menu_selector(TrajPathPopup::onTogglePerf));

        auto info = CCLabelBMFont::create(
            "Hijau = jalur kalau TAHAN jump\nMerah = jalur kalau LEPAS jump\nAtur panjang/interval di Mod Settings.",
            "chatFont.fnt"
        );
        info->setScale(0.42f);
        info->setPosition({ cx, top - 75 });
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

        auto size = m_mainLayer->getContentSize();
        float cx = size.width / 2;
        float top = size.height - 100;

        auto label1 = CCLabelBMFont::create("Pathfinder (Auto Assist)", "chatFont.fnt");
        label1->setPosition({ cx - 70, top });
        label1->setScale(0.55f);
        label1->setAnchorPoint({ 0, 0.5f });
        layer->addChild(label1);
        makeToggle(menu, { cx + 90, top }, tp::settings().pathfinderEnabled, menu_selector(TrajPathPopup::onTogglePathfinder));

        auto warn = CCLabelBMFont::create(
            "Eksperimental: simulasi lookahead pendek,\nbukan solver penuh. Bagus buat timing\nlonggar, belum tentu tembus level susah.",
            "chatFont.fnt"
        );
        warn->setScale(0.42f);
        warn->setPosition({ cx, top - 60 });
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

        auto size = m_mainLayer->getContentSize();
        float cx = size.width / 2;
        float top = size.height - 95;

        m_status = CCLabelBMFont::create(statusText().c_str(), "chatFont.fnt");
        m_status->setScale(0.5f);
        m_status->setPosition({ cx, top });
        layer->addChild(m_status);

        auto recordLabel = ButtonSprite::create("Record");
        recordLabel->setScale(0.7f);
        auto recordBtn = CCMenuItemSpriteExtra::create(recordLabel, this, menu_selector(TrajPathPopup::onRecord));
        recordBtn->setPosition({ cx - 90, top - 35 });
        menu->addChild(recordBtn);

        auto playLabel = ButtonSprite::create("Play");
        playLabel->setScale(0.7f);
        auto playBtn = CCMenuItemSpriteExtra::create(playLabel, this, menu_selector(TrajPathPopup::onPlay));
        playBtn->setPosition({ cx - 30, top - 35 });
        menu->addChild(playBtn);

        auto stopLabel = ButtonSprite::create("Stop", "goldFont.fnt", "GJ_button_06.png");
        stopLabel->setScale(0.7f);
        auto stopBtn = CCMenuItemSpriteExtra::create(stopLabel, this, menu_selector(TrajPathPopup::onStop));
        stopBtn->setPosition({ cx + 30, top - 35 });
        menu->addChild(stopBtn);

        m_nameInput = TextInput::create(140.f, "nama macro");
        m_nameInput->setPosition({ cx, top - 70 });
        layer->addChild(m_nameInput);

        auto saveLabel = ButtonSprite::create("Save");
        saveLabel->setScale(0.6f);
        auto saveBtn = CCMenuItemSpriteExtra::create(saveLabel, this, menu_selector(TrajPathPopup::onSave));
        saveBtn->setPosition({ cx - 50, top - 100 });
        menu->addChild(saveBtn);

        auto loadLabel = ButtonSprite::create("Load");
        loadLabel->setScale(0.6f);
        auto loadBtn = CCMenuItemSpriteExtra::create(loadLabel, this, menu_selector(TrajPathPopup::onLoad));
        loadBtn->setPosition({ cx + 50, top - 100 });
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

    void onRecord(CCObject*) {
        tp::macro::startRecording();
        refreshStatus();
    }

    void onPlay(CCObject*) {
        tp::macro::startPlaying();
        refreshStatus();
    }

    void onStop(CCObject*) {
        tp::macro::stop();
        refreshStatus();
    }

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
    void onClose(CCObject* sender) override;

    static TrajPathPopup* create() {
        auto ret = new TrajPathPopup();
        if (ret->initAnchored(360.f, 280.f)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

namespace tp {
    static TrajPathPopup* s_popup = nullptr;

    bool isPanelOpen() {
        return s_popup != nullptr;
    }

    void togglePanel() {
        if (s_popup) {
            s_popup->removeFromParent();
            s_popup = nullptr;
            return;
        }
        s_popup = TrajPathPopup::create();
        if (s_popup) s_popup->show();
    }

    static void clearPopupPointer() {
        s_popup = nullptr;
    }
}

void TrajPathPopup::onClose(CCObject* sender) {
    geode::Popup<>::onClose(sender);
    tp::clearPopupPointer();
}
