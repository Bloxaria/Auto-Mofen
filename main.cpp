#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/BasedButtonSprite.hpp>

#include <algorithm>
#include <cmath>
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
        if (raw.empty()) return false;
        try {
            size_t endIdx = 0;
            float val = std::stof(raw, &endIdx);
            if (endIdx != raw.size() || !std::isfinite(val)) return false;
            out = std::clamp(val, 0.f, 100.f);
            return true;
        } catch (...) {
            return false;
        }
    }

    bool readShowPercentage() {
        auto gm = GameManager::sharedState();
        return gm ? gm->getGameVariable("0040") : true;
    }

    void writeShowPercentage(bool value) {
        auto gm = GameManager::sharedState();
        if (!gm) return;
        gm->setGameVariable("0040", value);

        if (auto play = PlayLayer::get()) {
            if (auto pctNode = play->getChildByIDRecursive("percentage-label")) {
                pctNode->setVisible(value);
            }
        }
    }

    bool readSmoothFix() {
        auto gm = GameManager::sharedState();
        return gm ? gm->getGameVariable("0023") : false;
    }

    void writeSmoothFix(bool value) {
        auto gm = GameManager::sharedState();
        if (!gm) return;
        gm->setGameVariable("0023", value);
    }

    void saveBaseOnce() {
        if (s_base.captured) return;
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

        bool targetPct = s_base.captured
            ? s_base.showPercentage
            : mod->getSavedValue<bool>("saved_base_show_pct", true);

        bool targetSmooth = s_base.captured
            ? s_base.smoothFix
            : mod->getSavedValue<bool>("saved_base_smooth_fix", false);

        if (hasSaved || s_base.captured) {
            writeShowPercentage(targetPct);
            writeSmoothFix(targetSmooth);
        }

        for (auto& r : s_rules) {
            r.triggered = false;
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

            if (m_ruleIndex >= s_rules.size()) return true;
            auto& rule = s_rules[m_ruleIndex];

            auto header1 = CCLabelBMFont::create("Show % (Actif / Valeur)", "bigFont.fnt");
            header1->setPosition({cx - 50.f, size.height - 62.f});
            header1->setScale(0.36f);
            m_mainLayer->addChild(header1);

            auto header2 = CCLabelBMFont::create("Smooth Fix (Actif / Valeur)", "bigFont.fnt");
            header2->setPosition({cx - 50.f, size.height - 102.f});
            header2->setScale(0.36f);
            m_mainLayer->addChild(header2);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            m_mainLayer->addChild(menu);

            auto makeCheck = [](bool initial) {
                auto spr = CCSprite::createWithSpriteFrameName(
                    initial ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                );
                return spr;
            };

            // Toggle 1A : activer le changement de Show % au pourcentage
            auto enPctSpr = makeCheck(rule.applyShowPercentage);
            auto enPctBtn = CCMenuItemExt::createSpriteExtra(enPctSpr, [this, enPctBtnPtr = static_cast<CCMenuItemSpriteExtra*>(nullptr)](auto) mutable {
                if (m_ruleIndex >= s_rules.size()) return;
                auto& r = s_rules[m_ruleIndex];
                r.applyShowPercentage = !r.applyShowPercentage;
            });
            enPctBtn->setPosition({cx + 72.f, size.height - 62.f});
            enPctBtn->setCallback([this, enPctBtn](CCObject*) {
                if (m_ruleIndex >= s_rules.size()) return;
                auto& r = s_rules[m_ruleIndex];
                r.applyShowPercentage = !r.applyShowPercentage;
                enPctBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    r.applyShowPercentage ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                enPctBtn->updateSprite();
            });
            menu->addChild(enPctBtn);

            // Toggle 1B : valeur cible de Show % (ON/OFF)
            auto valPctSpr = makeCheck(rule.targetShowPercentage);
            auto valPctBtn = CCMenuItemExt::createSpriteExtra(valPctSpr, [](auto) {});
            valPctBtn->setPosition({cx + 112.f, size.height - 62.f});
            valPctBtn->setCallback([this, valPctBtn](CCObject*) {
                if (m_ruleIndex >= s_rules.size()) return;
                auto& r = s_rules[m_ruleIndex];
                r.targetShowPercentage = !r.targetShowPercentage;
                valPctBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    r.targetShowPercentage ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                valPctBtn->updateSprite();
            });
            menu->addChild(valPctBtn);

            // Toggle 2A : activer le changement de Smooth Fix au pourcentage
            auto enSmSpr = makeCheck(rule.applySmoothFix);
            auto enSmBtn = CCMenuItemExt::createSpriteExtra(enSmSpr, [](auto) {});
            enSmBtn->setPosition({cx + 72.f, size.height - 102.f});
            enSmBtn->setCallback([this, enSmBtn](CCObject*) {
                if (m_ruleIndex >= s_rules.size()) return;
                auto& r = s_rules[m_ruleIndex];
                r.applySmoothFix = !r.applySmoothFix;
                enSmBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    r.applySmoothFix ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                enSmBtn->updateSprite();
            });
            menu->addChild(enSmBtn);

            // Toggle 2B : valeur cible de Smooth Fix (ON/OFF)
            auto valSmSpr = makeCheck(rule.targetSmoothFix);
            auto valSmBtn = CCMenuItemExt::createSpriteExtra(valSmSpr, [](auto) {});
            valSmBtn->setPosition({cx + 112.f, size.height - 102.f});
            valSmBtn->setCallback([this, valSmBtn](CCObject*) {
                if (m_ruleIndex >= s_rules.size()) return;
                auto& r = s_rules[m_ruleIndex];
                r.targetSmoothFix = !r.targetSmoothFix;
                valSmBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    r.targetSmoothFix ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                valSmBtn->updateSprite();
            });
            menu->addChild(valSmBtn);

            return true;
        }

    public:
        static RuleParamsPopup* create(size_t index) {
            auto ret = new RuleParamsPopup();
            ret->m_ruleIndex = index;
            if (ret && ret->initAnchored(310.f, 185.f)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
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

            auto plusSpr = ButtonSprite::create("+", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            auto plusBtn = CCMenuItemExt::createSpriteExtra(plusSpr, [this](CCObject*) {
                if (s_rules.size() >= 6) return;
                ActionRule r;
                r.percent = 50.f;
                r.applyShowPercentage = false;
                r.targetShowPercentage = readShowPercentage();
                r.applySmoothFix = false;
                r.targetSmoothFix = readSmoothFix();
                r.triggered = false;
                s_rules.push_back(r);
                this->refreshRows();
            });
            plusBtn->setPosition({size.width - 30.f, size.height - 30.f});
            topMenu->addChild(plusBtn);

            m_rowsNode = CCNode::create();
            m_rowsNode->setPosition({0.f, 0.f});
            m_mainLayer->addChild(m_rowsNode);

            refreshRows();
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

                auto pctLbl = CCLabelBMFont::create(
                    fmt::format("{:.0f}%", s_rules[i].percent).c_str(),
                    "bigFont.fnt"
                );
                pctLbl->setPosition({45.f, y});
                pctLbl->setScale(0.45f);
                m_rowsNode->addChild(pctLbl);

                auto input = TextInput::create(56.f, "%", "bigFont.fnt");
                input->setFilter("0123456789.");
                input->setMaxCharCount(5);
                input->setString(fmt::format("{:.0f}", s_rules[i].percent));
                input->setPosition({102.f, y});
                input->setCallback([i](std::string const& text) {
                    float parsed = 0.f;
                    if (i < s_rules.size() && parsePercentValue(text, parsed)) {
                        s_rules[i].percent = parsed;
                        s_rules[i].triggered = false;
                    }
                });
                m_rowsNode->addChild(input);

                auto paramSpr = ButtonSprite::create("Param", "goldFont.fnt", "GJ_button_04.png", 0.5f);
                auto paramBtn = CCMenuItemExt::createSpriteExtra(paramSpr, [i](CCObject*) {
                    if (i < s_rules.size()) {
                        if (auto popup = RuleParamsPopup::create(i)) {
                            popup->show();
                        }
                    }
                });
                paramBtn->setPosition({176.f, y});
                rowMenu->addChild(paramBtn);

                auto delSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.5f);
                auto delBtn = CCMenuItemExt::createSpriteExtra(delSpr, [this, i](CCObject*) {
                    if (i >= s_rules.size()) return;
                    geode::createQuickPopup(
                        "Confirmation",
                        "Supprimer cette ligne ?",
                        "Non",
                        "Oui",
                        [this, i](auto, bool confirmed) {
                            if (confirmed && i < s_rules.size()) {
                                s_rules.erase(s_rules.begin() + static_cast<ptrdiff_t>(i));
                                this->refreshRows();
                            }
                        }
                    );
                });
                delBtn->setPosition({238.f, y});
                rowMenu->addChild(delBtn);
            }
        }

    public:
        static ActionsMainPopup* create() {
            auto ret = new ActionsMainPopup();
            if (ret && ret->initAnchored(285.f, 270.f)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };
}

class $modify(ModPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto spr = ButtonSprite::create("Actions %", "goldFont.fnt", "GJ_button_01.png", 0.65f);
        auto btn = CCMenuItemExt::createSpriteExtra(spr, [](CCObject*) {
            if (auto popup = ActionsMainPopup::create()) {
                popup->show();
            }
        });

        auto menu = CCMenu::create();
        menu->setID("auto-param-change-menu"_spr);
        menu->setPosition({winSize.width * 0.5f, winSize.height - 32.f});
        menu->addChild(btn);
        this->addChild(menu, 999);
    }

    void onQuit(CCObject* sender) {
        restoreBaseNow();
        PauseLayer::onQuit(sender);
    }
};

class $modify(ModPlayHook, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        saveBaseOnce();
        restoreBaseNow();
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        restoreBaseNow();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!m_player1) return;
        float pct = this->getCurrentPercent();

        for (auto& rule : s_rules) {
            if (!rule.triggered && pct >= rule.percent) {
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
