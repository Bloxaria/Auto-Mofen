#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    struct BaseSettings {
        bool captured = false;
        bool showPercentage = true;
        bool smoothFix = false;
    };

    struct ActionRule {
        float percent = 50.f;
        bool applyShowPercentage = false;
        bool targetShowPercentage = true;
        bool applySmoothFix = false;
        bool targetSmoothFix = false;
        bool triggered = false;
    };

    BaseSettings s_base;
    std::vector<ActionRule> s_rules;

    bool parsePercentValue(std::string const& raw, float& out) {
        if (raw.empty()) {
            return false;
        }

        try {
            size_t endIdx = 0;
            float value = std::stof(raw, &endIdx);

            if (endIdx != raw.size() || !std::isfinite(value)) {
                return false;
            }

            out = std::clamp(value, 0.f, 100.f);
            return true;
        }
        catch (...) {
            return false;
        }
    }

    bool readShowPercentage() {
        auto gm = GameManager::sharedState();
        return gm ? gm->getGameVariable("0040") : true;
    }

    void writeShowPercentage(bool value) {
        auto gm = GameManager::sharedState();
        if (!gm) {
            return;
        }

        gm->setGameVariable("0040", value);

        if (auto play = PlayLayer::get()) {
            if (auto percentageLabel =
                    play->getChildByIDRecursive("percentage-label")) {
                percentageLabel->setVisible(value);
            }
        }
    }

    bool readSmoothFix() {
        auto gm = GameManager::sharedState();
        return gm ? gm->getGameVariable("0023") : false;
    }

    void writeSmoothFix(bool value) {
        auto gm = GameManager::sharedState();
        if (!gm) {
            return;
        }

        gm->setGameVariable("0023", value);
    }

    void saveBaseOnce() {
        if (s_base.captured) {
            return;
        }

        s_base.showPercentage = readShowPercentage();
        s_base.smoothFix = readSmoothFix();
        s_base.captured = true;

        auto mod = Mod::get();
        mod->setSavedValue("saved_base_active", true);
        mod->setSavedValue("saved_base_show_pct", s_base.showPercentage);
        mod->setSavedValue("saved_base_smooth_fix", s_base.smoothFix);
    }

    void restoreBaseNow() {
        auto mod = Mod::get();
        bool hasSaved = mod->getSavedValue<bool>("saved_base_active", false);

        bool targetPercent = s_base.captured
            ? s_base.showPercentage
            : mod->getSavedValue<bool>("saved_base_show_pct", true);

        bool targetSmooth = s_base.captured
            ? s_base.smoothFix
            : mod->getSavedValue<bool>("saved_base_smooth_fix", false);

        if (hasSaved || s_base.captured) {
            writeShowPercentage(targetPercent);
            writeSmoothFix(targetSmooth);
        }

        for (auto& rule : s_rules) {
            rule.triggered = false;
        }
    }

    void executeRuleAtPercent(ActionRule& rule) {
        if (rule.applyShowPercentage) {
            writeShowPercentage(rule.targetShowPercentage);
        }

        if (rule.applySmoothFix) {
            writeSmoothFix(rule.targetSmoothFix);
        }
    }

    class RuleParamsPopup : public geode::Popup {
    protected:
        size_t m_ruleIndex = 0;

        bool setup() override {
            this->setTitle("Parametres au %");

            auto size = m_mainLayer->getContentSize();
            float cx = size.width / 2.f;

            if (m_ruleIndex >= s_rules.size()) {
                return true;
            }

            auto& rule = s_rules[m_ruleIndex];

            auto header1 = CCLabelBMFont::create(
                "Show % (Actif / Valeur)",
                "bigFont.fnt"
            );
            header1->setPosition({cx - 50.f, size.height - 62.f});
            header1->setScale(0.36f);
            m_mainLayer->addChild(header1);

            auto header2 = CCLabelBMFont::create(
                "Smooth Fix (Actif / Valeur)",
                "bigFont.fnt"
            );
            header2->setPosition({cx - 50.f, size.height - 102.f});
            header2->setScale(0.36f);
            m_mainLayer->addChild(header2);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(menu);

            auto makeCheck = [](bool initial) {
                return CCSprite::createWithSpriteFrameName(
                    initial
                        ? "GJ_checkOn_001.png"
                        : "GJ_checkOff_001.png"
                );
            };

            // Activer le changement de Show %
            auto enablePercentButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheck(rule.applyShowPercentage),
                    [this](CCObject*) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& currentRule = s_rules[m_ruleIndex];
                        currentRule.applyShowPercentage =
                            !currentRule.applyShowPercentage;

                        // Le bouton est accessible via son parent ou via
                        // createSpriteExtra uniquement dans ce lambda.
                        // On se contente ici de mettre à jour la classe de
                        // règle ; le bouton sera recréé au prochain affichage.
                    }
                );

            enablePercentButton->setPosition(
                {cx + 72.f, size.height - 62.f}
            );
            menu->addChild(enablePercentButton);

            // Valeur cible de Show %
            auto targetPercentButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheck(rule.targetShowPercentage),
                    [this, targetPercentButton = nullptr]
                    (CCObject*) mutable {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& currentRule = s_rules[m_ruleIndex];
                        currentRule.targetShowPercentage =
                            !currentRule.targetShowPercentage;

                        // Impossible de référencer directement
                        // targetPercentButton ici avec les anciennes
                        // signatures. Ce bouton peut être détruit puis
                        // recréé après fermeture de la popup.
                    }
                );

            targetPercentButton->setPosition(
                {cx + 112.f, size.height - 62.f}
            );
            menu->addChild(targetPercentButton);

            // Activer le changement de Smooth Fix
            auto enableSmoothButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheck(rule.applySmoothFix),
                    [this](CCObject*) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& currentRule = s_rules[m_ruleIndex];
                        currentRule.applySmoothFix =
                            !currentRule.applySmoothFix;
                    }
                );

            enableSmoothButton->setPosition(
                {cx + 72.f, size.height - 102.f}
            );
            menu->addChild(enableSmoothButton);

            // Valeur cible de Smooth Fix
            auto targetSmoothButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheck(rule.targetSmoothFix),
                    [this](CCObject*) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& currentRule = s_rules[m_ruleIndex];
                        currentRule.targetSmoothFix =
                            !currentRule.targetSmoothFix;
                    }
                );

            targetSmoothButton->setPosition(
                {cx + 112.f, size.height - 102.f}
            );
            menu->addChild(targetSmoothButton);

            // Mise à jour graphique des quatre boutons
            enablePercentButton->setCallback(
                [this, enablePercentButton](CCObject*) {
                    if (m_ruleIndex >= s_rules.size()) {
                        return;
                    }

                    auto& currentRule = s_rules[m_ruleIndex];
                    currentRule.applyShowPercentage =
                        !currentRule.applyShowPercentage;

                    enablePercentButton->setNormalImage(
                        CCSprite::createWithSpriteFrameName(
                            currentRule.applyShowPercentage
                                ? "GJ_checkOn_001.png"
                                : "GJ_checkOff_001.png"
                        )
                    );
                    enablePercentButton->updateSprite();
                }
            );

            targetPercentButton->setCallback(
                [this, targetPercentButton](CCObject*) {
                    if (m_ruleIndex >= s_rules.size()) {
                        return;
                    }

                    auto& currentRule = s_rules[m_ruleIndex];
                    currentRule.targetShowPercentage =
                        !currentRule.targetShowPercentage;

                    targetPercentButton->setNormalImage(
                        CCSprite::createWithSpriteFrameName(
                            currentRule.targetShowPercentage
                                ? "GJ_checkOn_001.png"
                                : "GJ_checkOff_001.png"
                        )
                    );
                    targetPercentButton->updateSprite();
                }
            );

            enableSmoothButton->setCallback(
                [this, enableSmoothButton](CCObject*) {
                    if (m_ruleIndex >= s_rules.size()) {
                        return;
                    }

                    auto& currentRule = s_rules[m_ruleIndex];
                    currentRule.applySmoothFix =
                        !currentRule.applySmoothFix;

                    enableSmoothButton->setNormalImage(
                        CCSprite::createWithSpriteFrameName(
                            currentRule.applySmoothFix
                                ? "GJ_checkOn_001.png"
                                : "GJ_checkOff_001.png"
                        )
                    );
                    enableSmoothButton->updateSprite();
                }
            );

            targetSmoothButton->setCallback(
                [this, targetSmoothButton](CCObject*) {
                    if (m_ruleIndex >= s_rules.size()) {
                        return;
                    }

                    auto& currentRule = s_rules[m_ruleIndex];
                    currentRule.targetSmoothFix =
                        !currentRule.targetSmoothFix;

                    targetSmoothButton->setNormalImage(
                        CCSprite::createWithSpriteFrameName(
                            currentRule.targetSmoothFix
                                ? "GJ_checkOn_001.png"
                                : "GJ_checkOff_001.png"
                        )
                    );
                    targetSmoothButton->updateSprite();
                }
            );

            return true;
        }

    public:
        static RuleParamsPopup* create(size_t index) {
            auto popup = new RuleParamsPopup();
            popup->m_ruleIndex = index;

            if (popup && popup->initAnchored(310.f, 185.f)) {
                popup->autorelease();
                return popup;
            }

            CC_SAFE_DELETE(popup);
            return nullptr;
        }
    };

    class ActionsMainPopup : public geode::Popup {
    protected:
        CCNode* m_rowsNode = nullptr;

        bool setup() override {
            this->setTitle("Actions %");

            auto size = m_mainLayer->getContentSize();

            auto topMenu = CCMenu::create();
            topMenu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(topMenu);

            auto plusSprite = ButtonSprite::create(
                "+",
                "goldFont.fnt",
                "GJ_button_01.png",
                0.65f
            );

            auto plusButton =
                CCMenuItemExt::createSpriteExtra(
                    plusSprite,
                    [this](CCObject*) {
                        if (s_rules.size() >= 6) {
                            return;
                        }

                        ActionRule rule;
                        rule.percent = 50.f;
                        rule.applyShowPercentage = false;
                        rule.targetShowPercentage = readShowPercentage();
                        rule.applySmoothFix = false;
                        rule.targetSmoothFix = readSmoothFix();
                        rule.triggered = false;

                        s_rules.push_back(rule);
                        this->refreshRows();
                    }
                );

            plusButton->setPosition(
                {size.width - 30.f, size.height - 30.f}
            );
            topMenu->addChild(plusButton);

            m_rowsNode = CCNode::create();
            m_rowsNode->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_rowsNode);

            this->refreshRows();
            return true;
        }

        void refreshRows() {
            m_rowsNode->removeAllChildren();

            auto size = m_mainLayer->getContentSize();

            auto rowMenu = CCMenu::create();
            rowMenu->setPosition({0.f, 0.f});
            m_rowsNode->addChild(rowMenu);

            float topY = size.height - 68.f;
            float stepY = 34.f;

            for (size_t i = 0; i < s_rules.size(); ++i) {
                float y = topY - static_cast<float>(i) * stepY;

                auto percentLabel = CCLabelBMFont::create(
                    fmt::format("{:.0f}%", s_rules[i].percent).c_str(),
                    "bigFont.fnt"
                );
                percentLabel->setPosition({45.f, y});
                percentLabel->setScale(0.45f);
                m_rowsNode->addChild(percentLabel);

                auto input = TextInput::create(
                    56.f,
                    "%",
                    "bigFont.fnt"
                );
                input->setFilter("0123456789.");
                input->setMaxCharCount(5);
                input->setString(
                    fmt::format("{:.0f}", s_rules[i].percent)
                );
                input->setPosition({102.f, y});
                input->setCallback([i](std::string const& text) {
                    if (i >= s_rules.size()) {
                        return;
                    }

                    float parsed = 0.f;
                    if (parsePercentValue(text, parsed)) {
                        s_rules[i].percent = parsed;
                        s_rules[i].triggered = false;
                    }
                });
                m_rowsNode->addChild(input);

                auto parametersSprite = ButtonSprite::create(
                    "Param",
                    "goldFont.fnt",
                    "GJ_button_04.png",
                    0.5f
                );

                auto parametersButton =
                    CCMenuItemExt::createSpriteExtra(
                        parametersSprite,
                        [i](CCObject*) {
                            if (i >= s_rules.size()) {
                                return;
                            }

                            if (auto popup = RuleParamsPopup::create(i)) {
                                popup->show();
                            }
                        }
                    );

                parametersButton->setPosition({176.f, y});
                rowMenu->addChild(parametersButton);

                auto deleteSprite = ButtonSprite::create(
                    "X",
                    "goldFont.fnt",
                    "GJ_button_06.png",
                    0.5f
                );

                auto deleteButton =
                    CCMenuItemExt::createSpriteExtra(
                        deleteSprite,
                        [this, i](CCObject*) {
                            if (i >= s_rules.size()) {
                                return;
                            }

                            geode::createQuickPopup(
                                "Confirmation",
                                "Supprimer cette ligne ?",
                                "Non",
                                "Oui",
                                [this, i](auto, bool confirmed) {
                                    if (!confirmed ||
                                        i >= s_rules.size()) {
                                        return;
                                    }

                                    s_rules.erase(
                                        s_rules.begin()
                                        + static_cast<ptrdiff_t>(i)
                                    );

                                    this->refreshRows();
                                }
                            );
                        }
                    );

                deleteButton->setPosition({238.f, y});
                rowMenu->addChild(deleteButton);
            }
        }

    public:
        static ActionsMainPopup* create() {
            auto popup = new ActionsMainPopup();

            if (popup && popup->initAnchored(285.f, 270.f)) {
                popup->autorelease();
                return popup;
            }

            CC_SAFE_DELETE(popup);
            return nullptr;
        }
    };
}

class $modify(ModPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize =
            CCDirector::sharedDirector()->getWinSize();

        auto sprite = ButtonSprite::create(
            "Actions %",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.65f
        );

        auto button =
            CCMenuItemExt::createSpriteExtra(
                sprite,
                [](CCObject*) {
                    if (auto popup = ActionsMainPopup::create()) {
                        popup->show();
                    }
                }
            );

        auto menu = CCMenu::create();
        menu->setID("auto-param-change-menu"_spr);
        menu->setPosition(
            {winSize.width * 0.5f, winSize.height - 32.f}
        );
        menu->addChild(button);

        this->addChild(menu, 999);
    }

    void onQuit(CCObject* sender) {
        restoreBaseNow();
        PauseLayer::onQuit(sender);
    }
};

class $modify(ModPlayHook, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        saveBaseOnce();
        restoreBaseNow();
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        restoreBaseNow();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_player1) {
            return;
        }

        float percent = this->getCurrentPercent();

        for (auto& rule : s_rules) {
            if (!rule.triggered && percent >= rule.percent) {
                rule.triggered = true;
                executeRuleAtPercent(rule);
            }
        }
    }

    void destroyPlayer(PlayerObject* player, GameObject* reason) {
        PlayLayer::destroyPlayer(player, reason);
        restoreBaseNow();
    }

    void levelComplete() {
        restoreBaseNow();
        PlayLayer::levelComplete();
    }
};
