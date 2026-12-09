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
    struct SavedBaseSettings {
        bool valid = false;
        bool showPercentage = true;
        bool smoothFix = false;
    };

    struct PercentAction {
        float percent = 50.f;
        // Ce que la ligne va appliquer UNIQUEMENT quand le pourcentage est atteint :
        bool setShowPercentage = false;
        bool targetShowPercentage = true;

        bool setSmoothFix = false;
        bool targetSmoothFix = false;

        bool fired = false;
    };

    SavedBaseSettings s_baseSettings;
    std::vector<PercentAction> s_actions;

    bool parsePercent(std::string const& text, float& out) {
        if (text.empty()) return false;
        try {
            size_t pos = 0;
            float val = std::stof(text, &pos);
            if (pos != text.size() || !std::isfinite(val)) return false;
            out = std::clamp(val, 0.f, 100.f);
            return true;
        } catch (...) {
            return false;
        }
    }

    bool getShowPercentageSetting() {
        auto gm = GameManager::sharedState();
        if (!gm) return true;
        return gm->getGameVariable("0040");
    }

    void setShowPercentageSetting(bool enabled) {
        auto gm = GameManager::sharedState();
        if (!gm) return;
        gm->setGameVariable("0040", enabled);
        if (auto playLayer = PlayLayer::get()) {
            if (auto pctLabel = playLayer->getChildByIDRecursive("percentage-label")) {
                pctLabel->setVisible(enabled);
            }
        }
    }

    bool getSmoothFixSetting() {
        auto gm = GameManager::sharedState();
        if (!gm) return false;
        return gm->getGameVariable("0023");
    }

    void setSmoothFixSetting(bool enabled) {
        auto gm = GameManager::sharedState();
        if (!gm) return;
        gm->setGameVariable("0023", enabled);
    }

    void captureBaseSettingsOnce() {
        if (s_baseSettings.valid) return;
        s_baseSettings.showPercentage = getShowPercentageSetting();
        s_baseSettings.smoothFix = getSmoothFixSetting();
        s_baseSettings.valid = true;

        auto mod = Mod::get();
        mod->setSavedValue("base_show_percentage", s_baseSettings.showPercentage);
        mod->setSavedValue("base_smooth_fix", s_baseSettings.smoothFix);
        mod->setSavedValue("has_saved_base", true);
    }

    void restoreBaseSettings() {
        auto mod = Mod::get();
        bool hasSaved = mod->getSavedValue<bool>("has_saved_base", false);

        bool targetPct = s_baseSettings.valid
            ? s_baseSettings.showPercentage
            : mod->getSavedValue<bool>("base_show_percentage", true);

        bool targetSmooth = s_baseSettings.valid
            ? s_baseSettings.smoothFix
            : mod->getSavedValue<bool>("base_smooth_fix", false);

        if (hasSaved || s_baseSettings.valid) {
            setShowPercentageSetting(targetPct);
            setSmoothFixSetting(targetSmooth);
        }

        for (auto& act : s_actions) {
            act.fired = false;
        }
    }

    // Appelée UNIQUEMENT quand currentPct >= act.percent
    void applyActionAtPercent(PercentAction& act) {
        if (act.setShowPercentage) {
            setShowPercentageSetting(act.targetShowPercentage);
        }
        if (act.setSmoothFix) {
            setSmoothFixSetting(act.targetSmoothFix);
        }
    }

    class LineSettingsPopup : public geode::Popup {
    protected:
        size_t m_index = 0;
        CCMenuItemToggler* m_enablePctToggle = nullptr;
        CCMenuItemToggler* m_pctValToggle = nullptr;
        CCMenuItemToggler* m_enableSmoothToggle = nullptr;
        CCMenuItemToggler* m_smoothValToggle = nullptr;

        bool setup() override {
            this->setTitle("Parametres GD au %");
            auto center = m_mainLayer->getContentSize() / 2.f;

            bool enPct = (m_index < s_actions.size()) ? s_actions[m_index].setShowPercentage : false;
            bool valPct = (m_index < s_actions.size()) ? s_actions[m_index].targetShowPercentage : true;
            bool enSmooth = (m_index < s_actions.size()) ? s_actions[m_index].setSmoothFix : false;
            bool valSmooth = (m_index < s_actions.size()) ? s_actions[m_index].targetSmoothFix : false;

            // Ligne 1 : Show Percentage (activer le reglage / valeur cible)
            auto lbl1 = CCLabelBMFont::create("Show % (Actif / Etat)", "bigFont.fnt");
            lbl1->setPosition({center.x - 55.f, center.y + 25.f});
            lbl1->setScale(0.36f);
            m_mainLayer->addChild(lbl1);

            // Ligne 2 : Smooth Fix (activer le reglage / valeur cible)
            auto lbl2 = CCLabelBMFont::create("Smooth Fix (Actif / Etat)", "bigFont.fnt");
            lbl2->setPosition({center.x - 55.f, center.y - 15.f});
            lbl2->setScale(0.36f);
            m_mainLayer->addChild(lbl2);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(menu);

            m_enablePctToggle = CCMenuItemToggler::create(
                CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"),
                CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png"),
                this,
                menu_selector(LineSettingsPopup::onToggleEnablePct)
            );
            m_enablePctToggle->setPosition({center.x + 65.f, center.y + 25.f});
            m_enablePctToggle->toggle(enPct);
            menu->addChild(m_enablePctToggle);

            m_pctValToggle = CCMenuItemToggler::create(
                CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"),
                CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png"),
                this,
                menu_selector(LineSettingsPopup::onTogglePctVal)
            );
            m_pctValToggle->setPosition({center.x + 105.f, center.y + 25.f});
            m_pctValToggle->toggle(valPct);
            menu->addChild(m_pctValToggle);

            m_enableSmoothToggle = CCMenuItemToggler::create(
                CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"),
                CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png"),
                this,
                menu_selector(LineSettingsPopup::onToggleEnableSmooth)
            );
            m_enableSmoothToggle->setPosition({center.x + 65.f, center.y - 15.f});
            m_enableSmoothToggle->toggle(enSmooth);
            menu->addChild(m_enableSmoothToggle);

            m_smoothValToggle = CCMenuItemToggler::create(
                CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"),
                CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png"),
                this,
                menu_selector(LineSettingsPopup::onToggleSmoothVal)
            );
            m_smoothValToggle->setPosition({center.x + 105.f, center.y - 15.f});
            m_smoothValToggle->toggle(valSmooth);
            menu->addChild(m_smoothValToggle);

            return true;
        }

        // Ne modifie PAS le jeu tout de suite : enregistre juste le choix pour le % cible
        void onToggleEnablePct(CCObject*) {
            if (m_index < s_actions.size() && m_enablePctToggle) {
                s_actions[m_index].setShowPercentage = !m_enablePctToggle->isToggled();
            }
        }

        void onTogglePctVal(CCObject*) {
            if (m_index < s_actions.size() && m_pctValToggle) {
                s_actions[m_index].targetShowPercentage = !m_pctValToggle->isToggled();
            }
        }

        void onToggleEnableSmooth(CCObject*) {
            if (m_index < s_actions.size() && m_enableSmoothToggle) {
                s_actions[m_index].setSmoothFix = !m_enableSmoothToggle->isToggled();
            }
        }

        void onToggleSmoothVal(CCObject*) {
            if (m_index < s_actions.size() && m_smoothValToggle) {
                s_actions[m_index].targetSmoothFix = !m_smoothValToggle->isToggled();
            }
        }

    public:
        static LineSettingsPopup* create(size_t index) {
            auto ret = new LineSettingsPopup();
            ret->m_index = index;
            if (ret && ret->initAnchored(305.f, 180.f)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    class ActionsMenuPopup : public geode::Popup {
    protected:
        CCNode* m_listContainer = nullptr;
        size_t m_pendingDeleteIndex = 0;

        bool setup() override {
            this->setTitle("Menu d'actions %");
            auto size = m_mainLayer->getContentSize();

            auto topMenu = CCMenu::create();
            topMenu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(topMenu);

            auto plusSprite = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            auto plusBtn = CCMenuItemSpriteExtra::create(
                plusSprite, this, menu_selector(ActionsMenuPopup::onAddLine)
            );
            plusBtn->setPosition({size.width - 32.f, size.height - 32.f});
            topMenu->addChild(plusBtn);

            m_listContainer = CCNode::create();
            m_listContainer->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_listContainer);

            rebuildLines();
            return true;
        }

        void rebuildLines() {
            m_listContainer->removeAllChildren();
            auto size = m_mainLayer->getContentSize();

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            m_listContainer->addChild(menu);

            float startY = size.height - 68.f;
            float rowStep = 34.f;

            for (size_t i = 0; i < s_actions.size(); ++i) {
                float y = startY - static_cast<float>(i) * rowStep;

                auto pctLabel = CCLabelBMFont::create(
                    fmt::format("{:.0f}%", s_actions[i].percent).c_str(),
                    "bigFont.fnt"
                );
                pctLabel->setPosition({48.f, y});
                pctLabel->setScale(0.45f);
                m_listContainer->addChild(pctLabel);

                auto input = TextInput::create(58.f, "%", "bigFont.fnt");
                input->setFilter("0123456789.");
                input->setMaxCharCount(5);
                input->setString(fmt::format("{:.0f}", s_actions[i].percent));
                input->setPosition({105.f, y});
                input->setTag(static_cast<int>(i));
                input->setCallback([i](std::string const& txt) {
                    float parsed = 0.f;
                    if (i < s_actions.size() && parsePercent(txt, parsed)) {
                        s_actions[i].percent = parsed;
                        s_actions[i].fired = false;
                    }
                });
                m_listContainer->addChild(input);

                auto paramSprite = ButtonSprite::create("Param", "goldFont.fnt", "GJ_button_04.png", 0.5f);
                auto paramBtn = CCMenuItemSpriteExtra::create(
                    paramSprite, this, menu_selector(ActionsMenuPopup::onOpenLineSettings)
                );
                paramBtn->setTag(static_cast<int>(i));
                paramBtn->setPosition({178.f, y});
                menu->addChild(paramBtn);

                auto delSprite = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.5f);
                auto delBtn = CCMenuItemSpriteExtra::create(
                    delSprite, this, menu_selector(ActionsMenuPopup::onAskDeleteLine)
                );
                delBtn->setTag(static_cast<int>(i));
                delBtn->setPosition({238.f, y});
                menu->addChild(delBtn);
            }
        }

        void onAddLine(CCObject*) {
            if (s_actions.size() >= 6) return;
            PercentAction act;
            act.percent = 50.f;
            act.setShowPercentage = false;
            act.targetShowPercentage = getShowPercentageSetting();
            act.setSmoothFix = false;
            act.targetSmoothFix = getSmoothFixSetting();
            act.fired = false;
            s_actions.push_back(act);
            rebuildLines();
        }

        void onOpenLineSettings(CCObject* sender) {
            if (!sender) return;
            size_t idx = static_cast<size_t>(sender->getTag());
            if (idx >= s_actions.size()) return;
            if (auto popup = LineSettingsPopup::create(idx)) {
                popup->show();
            }
        }

        void onAskDeleteLine(CCObject* sender) {
            if (!sender) return;
            m_pendingDeleteIndex = static_cast<size_t>(sender->getTag());
            if (m_pendingDeleteIndex >= s_actions.size()) return;

            geode::createQuickPopup(
                "Confirmation",
                "Voulez-vous vraiment supprimer cette ligne ?",
                "Non",
                "Oui",
                [this](auto, bool btn2) {
                    if (btn2 && m_pendingDeleteIndex < s_actions.size()) {
                        s_actions.erase(s_actions.begin() + static_cast<ptrdiff_t>(m_pendingDeleteIndex));
                        this->rebuildLines();
                    }
                }
            );
        }

    public:
        static ActionsMenuPopup* create() {
            auto ret = new ActionsMenuPopup();
            if (ret && ret->initAnchored(280.f, 265.f)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };
}

class $modify(CustomPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto sprite = ButtonSprite::create("Actions %", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        auto btn = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(CustomPauseLayer::onOpenActions)
        );

        auto menu = CCMenu::create();
        menu->setPosition({winSize.width - 80.f, winSize.height - 35.f});
        menu->addChild(btn);
        this->addChild(menu, 100);
    }

    void onOpenActions(CCObject*) {
        if (auto popup = ActionsMenuPopup::create()) {
            popup->show();
        }
    }

    void onQuit(CCObject* sender) {
        restoreBaseSettings();
        PauseLayer::onQuit(sender);
    }
};

class $modify(CustomPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        captureBaseSettingsOnce();
        restoreBaseSettings();
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        restoreBaseSettings();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_player1) return;
        float currentPct = this->getCurrentPercent();

        for (auto& act : s_actions) {
            if (!act.fired && currentPct >= act.percent) {
                act.fired = true;
                applyActionAtPercent(act);
            }
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* reason) {
        PlayLayer::destroyPlayer(player, reason);
        restoreBaseSettings();
    }

    void levelComplete() {
        restoreBaseSettings();
        PlayLayer::levelComplete();
    }
};
