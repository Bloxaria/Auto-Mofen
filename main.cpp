#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    struct Trigger {
        float percent = 50.f;
        bool hidePercent = true;
        bool fired = false;
    };

    std::vector<Trigger> s_triggers;
    bool s_originalVisibilitySaved = false;
    bool s_originalVisible = true;

    // L'ID peut varier selon le HUD et la version de Geometry Dash.
    CCNode* findPercentageLabel(PlayLayer* layer) {
        if (!layer) return nullptr;
        return layer->getChildByIDRecursive("percentage-label");
    }

    bool parsePercent(std::string const& text, float& result) {
        try {
            size_t parsed = 0;
            float value = std::stof(text, &parsed);
            if (parsed != text.size() || !std::isfinite(value)) return false;
            result = std::clamp(value, 0.f, 100.f);
            return true;
        } catch (...) {
            return false;
        }
    }

    void resetTriggers() {
        for (auto& trigger : s_triggers) {
            trigger.fired = false;
        }
    }

    void restorePercentageBar(PlayLayer* layer) {
        auto label = findPercentageLabel(layer);
        if (label && s_originalVisibilitySaved) {
            label->setVisible(s_originalVisible);
        }
        s_originalVisibilitySaved = false;
    }

    class TriggerPopup : public FLAlertLayer {
    protected:
        TextInput* m_percentInput = nullptr;
        CCMenuItemToggler* m_hideToggle = nullptr;
        CCLabelBMFont* m_status = nullptr;

        bool init() {
            if (!FLAlertLayer::init(220)) return false;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            auto center = winSize / 2.f;

            auto bg = CCScale9Sprite::create("GJ_square05.png");
            bg->setContentSize({300.f, 205.f});
            bg->setPosition(center);
            m_mainLayer->addChild(bg);

            auto title = CCLabelBMFont::create("Action a un pourcentage", "goldFont.fnt");
            title->setPosition({center.x, center.y + 75.f});
            title->setScale(.75f);
            m_mainLayer->addChild(title);

            m_buttonMenu = CCMenu::create();
            m_buttonMenu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_buttonMenu);

            auto prompt = CCLabelBMFont::create("Déclencher à (%):", "bigFont.fnt");
            prompt->setPosition({center.x - 65.f, center.y + 30.f});
            prompt->setScale(.45f);
            m_mainLayer->addChild(prompt);

            m_percentInput = TextInput::create(90.f, "50", "bigFont.fnt");
            m_percentInput->setFilter("0123456789.");
            m_percentInput->setMaxCharCount(6);
            m_percentInput->setString(
                s_triggers.empty() ? "50" : std::to_string(s_triggers.back().percent)
            );
            m_percentInput->setPosition({center.x + 85.f, center.y + 30.f});
            m_mainLayer->addChild(m_percentInput);

            auto actionLabel = CCLabelBMFont::create("Masquer la barre %", "bigFont.fnt");
            actionLabel->setPosition({center.x - 25.f, center.y - 15.f});
            actionLabel->setScale(.45f);
            m_mainLayer->addChild(actionLabel);

            auto offSprite = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
            auto onSprite = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
            m_hideToggle = CCMenuItemToggler::create(
                offSprite, onSprite, this, menu_selector(TriggerPopup::onToggleHide)
            );
            m_hideToggle->setPosition({center.x + 100.f, center.y - 15.f});
            m_buttonMenu->addChild(m_hideToggle);

            bool hide = s_triggers.empty() ? true : s_triggers.back().hidePercent;
            m_hideToggle->toggle(hide);

            auto addSprite = ButtonSprite::create("+ Ajouter", "goldFont.fnt", "GJ_button_06.png", .7f);
            auto addButton = CCMenuItemSpriteExtra::create(
                addSprite, this, menu_selector(TriggerPopup::onAdd)
            );
            addButton->setPosition({center.x - 50.f, center.y - 65.f});
            m_buttonMenu->addChild(addButton);

            auto closeSprite = ButtonSprite::create("Fermer", "goldFont.fnt", "GJ_button_06.png", .7f);
            auto closeButton = CCMenuItemSpriteExtra::create(
                closeSprite, this, menu_selector(TriggerPopup::onClose)
            );
            closeButton->setPosition({center.x + 60.f, center.y - 65.f});
            m_buttonMenu->addChild(closeButton);

            m_status = CCLabelBMFont::create("", "bigFont.fnt");
            m_status->setPosition({center.x, center.y - 42.f});
            m_status->setScale(.35f);
            m_mainLayer->addChild(m_status);

            this->setTouchEnabled(true);
            this->setKeypadEnabled(true);
            return true;
        }

        void onToggleHide(CCObject*) {}

        void onAdd(CCObject*) {
            if (s_triggers.size() >= 4) {
                m_status->setString("Maximum : 4 actions");
                return;
            }

            float percent = 50.f;
            if (!m_percentInput || !parsePercent(m_percentInput->getString(), percent)) {
                m_status->setString("Entre un pourcentage valide (0-100)");
                return;
            }

            Trigger trigger;
            trigger.percent = percent;
            trigger.hidePercent = m_hideToggle && m_hideToggle->isToggled();
            s_triggers.push_back(trigger);

            m_status->setString("Action ajoutee");
            m_percentInput->setString("");
        }

        void onClose(CCObject*) {
            this->keyBackClicked();
        }

        void keyBackClicked() override {
            FLAlertLayer::keyBackClicked();
        }

    public:
        static TriggerPopup* create() {
            auto ret = new TriggerPopup();
            if (ret && ret->init()) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };
}

class $modify(TriggerPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto size = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({size.width - 75.f, 35.f});

        auto sprite = ButtonSprite::create("Actions %", "goldFont.fnt", "GJ_button_06.png", .65f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(TriggerPauseLayer::onOpenTriggerPopup)
        );

        menu->addChild(button);
        this->addChild(menu, 10);
    }

    void onOpenTriggerPopup(CCObject*) {
        auto popup = TriggerPopup::create();
        if (popup) popup->show();
    }

    // Quitter le niveau : restaure l'affichage original.
    void onQuit(CCObject* sender) {
        if (auto layer = PlayLayer::get()) {
            restorePercentageBar(layer);
        }
        PauseLayer::onQuit(sender);
    }
};

class $modify(TriggerPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        resetTriggers();
        s_originalVisibilitySaved = false;
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        auto label = findPercentageLabel(this);
        if (!label || !m_player1 || m_levelLength <= 0.f) return;

        if (!s_originalVisibilitySaved) {
            s_originalVisible = label->isVisible();
            s_originalVisibilitySaved = true;
        }

        float percent = std::clamp(
            m_player1->getPositionX() / m_levelLength * 100.f,
            0.f,
            100.f
        );

        for (auto& trigger : s_triggers) {
            if (!trigger.fired && percent >= trigger.percent) {
                trigger.fired = true;
                label->setVisible(!trigger.hidePercent);
            }
        }
    }

    void levelComplete() {
        restorePercentageBar(this);
        PlayLayer::levelComplete();
    }
};
