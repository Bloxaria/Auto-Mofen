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
            size_t end = 0;
            float value = std::stof(raw, &end);

            if (end != raw.size() || !std::isfinite(value)) {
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
        auto gameManager = GameManager::sharedState();
        return gameManager
            ? gameManager->getGameVariable("0040")
            : true;
    }

    void writeShowPercentage(bool value) {
        auto gameManager = GameManager::sharedState();
        if (!gameManager) {
            return;
        }

        gameManager->setGameVariable("0040", value);

        if (auto playLayer = PlayLayer::get()) {
            if (auto label =
                    playLayer->getChildByIDRecursive("percentage-label")) {
                label->setVisible(value);
            }
        }
    }

    bool readSmoothFix() {
        auto gameManager = GameManager::sharedState();
        return gameManager
            ? gameManager->getGameVariable("0023")
            : false;
    }

    void writeSmoothFix(bool value) {
        auto gameManager = GameManager::sharedState();
        if (gameManager) {
            gameManager->setGameVariable("0023", value);
        }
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
        bool hasSaved =
            mod->getSavedValue<bool>("saved_base_active", false);

        bool targetPercentage = s_base.captured
            ? s_base.showPercentage
            : mod->getSavedValue<bool>("saved_base_show_pct", true);

        bool targetSmooth = s_base.captured
            ? s_base.smoothFix
            : mod->getSavedValue<bool>("saved_base_smooth_fix", false);

        if (hasSaved || s_base.captured) {
            writeShowPercentage(targetPercentage);
            writeSmoothFix(targetSmooth);
        }

        for (auto& rule : s_rules) {
            rule.triggered = false;
        }
    }

    void executeRule(ActionRule& rule) {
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
            float centerX = size.width / 2.f;

            if (m_ruleIndex >= s_rules.size()) {
                return true;
            }

            auto& rule = s_rules[m_ruleIndex];

            auto percentageHeader = CCLabelBMFont::create(
                "Show % (Actif / Valeur)",
                "bigFont.fnt"
            );
            percentageHeader->setPosition({
                centerX - 50.f,
                size.height - 62.f
            });
            percentageHeader->setScale(0.36f);
            m_mainLayer->addChild(percentageHeader);

            auto smoothHeader = CCLabelBMFont::create(
                "Smooth Fix (Actif / Valeur)",
                "bigFont.fnt"
            );
            smoothHeader->setPosition({
                centerX - 50.f,
                size.height - 102.f
            });
            smoothHeader->setScale(0.36f);
            m_mainLayer->addChild(smoothHeader);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(menu);

            auto makeCheckSprite = [](bool checked) {
                return CCSprite::createWithSpriteFrameName(
                    checked
                        ? "GJ_checkOn_001.png"
                        : "GJ_checkOff_001.png"
                );
            };

            auto enablePercentageButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheckSprite(rule.applyShowPercentage),
                    [this](CCObject* sender) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& current = s_rules[m_ruleIndex];
                        current.applyShowPercentage =
                            !current.applyShowPercentage;

                        auto button =
                            static_cast<CCMenuItemSpriteExtra*>(sender);

                        button->setNormalImage(
                            CCSprite::createWithSpriteFrameName(
                                current.applyShowPercentage
                                    ? "GJ_checkOn_001.png"
                                    : "GJ_checkOff_001.png"
                            )
                        );
                        button->updateSprite();
                    }
                );

            enablePercentageButton->setPosition({
                centerX + 72.f,
                size.height - 62.f
            });
            menu->addChild(enablePercentageButton);

            auto targetPercentageButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheckSprite(rule.targetShowPercentage),
                    [this](CCObject* sender) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& current = s_rules[m_ruleIndex];
                        current.targetShowPercentage =
                            !current.targetShowPercentage;

                        auto button =
                            static_cast<CCMenuItemSpriteExtra*>(sender);

                        button->setNormalImage(
                            CCSprite::createWithSpriteFrameName(
                                current.targetShowPercentage
                                    ? "GJ_checkOn_001.png"
                                    : "GJ_checkOff_001.png"
                            )
                        );
                        button->updateSprite();
                    }
                );

            targetPercentageButton->setPosition({
                centerX + 112.f,
                size.height - 62.f
            });
            menu->addChild(targetPercentageButton);

            auto enableSmoothButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheckSprite(rule.applySmoothFix),
                    [this](CCObject* sender) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& current = s_rules[m_ruleIndex];
                        current.applySmoothFix =
                            !current.applySmoothFix;

                        auto button =
                            static_cast<CCMenuItemSpriteExtra*>(sender);

                        button->setNormalImage(
                            CCSprite::createWithSpriteFrameName(
                                current.applySmoothFix
                                    ? "GJ_checkOn_001.png"
                                    : "GJ_checkOff_001.png"
                            )
                        );
                        button->updateSprite();
                    }
                );

            enableSmoothButton->setPosition({
                centerX + 72.f,
                size.height - 102.f
            });
            menu->addChild(enableSmoothButton);

            auto targetSmoothButton =
                CCMenuItemExt::createSpriteExtra(
                    makeCheckSprite(rule.targetSmoothFix),
                    [this](CCObject* sender) {
                        if (m_ruleIndex >= s_rules.size()) {
                            return;
                        }

                        auto& current = s_rules[m_ruleIndex];
                        current.targetSmoothFix =
                            !current.targetSmoothFix;

                        auto button =
                            static_cast<CCMenuItemSpriteExtra*>(sender);

                        button->setNormalImage(
                            CCSprite::createWithSpriteFrameName(
                                current.targetSmoothFix
                                    ? "GJ_checkOn_001.png"
                                    : "GJ_checkOff_001.png"
                            )
                        );
                        button->updateSprite();
                    }
                );

            targetSmoothButton->setPosition({
                centerX + 112.f,
                size.height - 102.f
            });
            menu->addChild(targetSmoothButton);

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

            plusButton->setPosition({
                size.width - 30.f,
                size.height - 30.f
            });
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

                            if (auto popup =
                                    RuleParamsPopup::create(i)) {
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

        auto existingMenu =
            this->getChildByID("auto-param-change-menu"_spr);

        if (existingMenu) {
            return;
        }

        auto sprite = ButtonSprite::create(
            "Actions %",
            "goldFont.fnt",
            "GJ_button_01.png",
            0.65f
        );

        auto button = CCMenuItemExt::createSpriteExtra(
            sprite,
            [](CCObject*) {
                if (auto popup = ActionsMainPopup::create()) {
                    popup->show();
                }
            }
        );

        auto menu = CCMenu::create();
        menu->setID("auto-param-change-menu"_spr);
        menu->setPosition({0.f, 0.f});
        menu->addChild(button);

        auto pauseSize = this->getContentSize();

        button->setPosition({
            pauseSize.width * 0.80f,
            pauseSize.height * 0.88f
        });

        this->addChild(menu, 9999);
    }

    void onQuit(CCObject* sender) {
        restoreBaseNow();
        PauseLayer::onQuit(sender);
    }
};

class $modify(ModPlayHook, PlayLayer) {
    bool init(
        GJGameLevel* level,
        bool useReplay,
        bool dontCreateObjects
    ) {
        if (!PlayLayer::init(
                level,
                useReplay,
                dontCreateObjects
            )) {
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
            if (!rule.triggered &&
                percent >= rule.percent) {
                rule.triggered = true;
                executeRule(rule);
            }
        }
    }

    void destroyPlayer(
        PlayerObject* player,
        GameObject* reason
    ) {
        PlayLayer::destroyPlayer(player, reason);
        restoreBaseNow();
    }

    void levelComplete() {
        restoreBaseNow();
        PlayLayer::levelComplete();
    }
};
