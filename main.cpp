#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using namespace geode::prelude;

namespace {
    struct PlacementConfig {
        float x = 0.f;
        float y = 0.f;
        bool initialized = false;
        bool showStarsOrMoons = true;
        bool showModeType = true;
    };

    CCNode* findPauseLayerRecursive(CCNode* node) {
        if (!node) return nullptr;
        if (dynamic_cast<PauseLayer*>(node)) return node;
        auto children = node->getChildren();
        if (!children) return nullptr;
        for (unsigned int i = 0; i < children->count(); ++i) {
            if (auto child = static_cast<CCNode*>(children->objectAtIndex(i))) {
                if (auto found = findPauseLayerRecursive(child)) {
                    return found;
                }
            }
        }
        return nullptr;
    }

    PauseLayer* getActivePauseLayer() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return nullptr;
        return dynamic_cast<PauseLayer*>(findPauseLayerRecursive(scene));
    }

    PlacementConfig getPlacement() {
        auto mod = Mod::get();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        PlacementConfig cfg;
        cfg.initialized = mod->getSavedValue<bool>("pos_initialized", false);
        cfg.x = mod->getSavedValue<float>("pos_x", winSize.width - 22.f);
        cfg.y = mod->getSavedValue<float>("pos_y", winSize.height * 0.46f);
        cfg.showStarsOrMoons = mod->getSettingValue<bool>("afficher-etoiles-lunes");
        cfg.showModeType = mod->getSettingValue<bool>("afficher-mode-type");

        if (!cfg.initialized) {
            cfg.x = winSize.width - 22.f;
            cfg.y = winSize.height * 0.46f;
        }
        return cfg;
    }

    void savePlacement(PlacementConfig const& cfg) {
        auto mod = Mod::get();
        mod->setSavedValue("pos_initialized", true);
        mod->setSavedValue("pos_x", cfg.x);
        mod->setSavedValue("pos_y", cfg.y);
        mod->setSettingValue("afficher-etoiles-lunes", cfg.showStarsOrMoons);
        mod->setSettingValue("afficher-mode-type", cfg.showModeType);
    }

    CCSprite* firstValidSpriteFrame(std::initializer_list<const char*> frames) {
        for (const char* name : frames) {
            if (!name) continue;
            if (auto spr = CCSprite::createWithSpriteFrameName(name)) {
                return spr;
            }
        }
        return nullptr;
    }

    CCSprite* createDifficultyImage(GJGameLevel* level) {
        if (!level) {
            return firstValidSpriteFrame({
                "diffIcon_00_btn_001.png",
                "difficulty_00_btn_001.png"
            });
        }

        if (level->m_demon > 0) {
            switch (level->m_demonDifficulty) {
                case 1:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_easy_btn_001.png",
                        "diffIcon_demon_btn_001.png"
                    });
                case 2:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_medium_btn_001.png",
                        "diffIcon_demon_btn_001.png"
                    });
                case 3:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_hard_btn_001.png",
                        "diffIcon_demon_btn_001.png"
                    });
                case 4:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_insane_btn_001.png",
                        "diffIcon_demon_btn_001.png"
                    });
                case 5:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_extreme_btn_001.png",
                        "diffIcon_demon_btn_001.png"
                    });
                default:
                    return firstValidSpriteFrame({
                        "diffIcon_demon_btn_001.png"
                    });
            }
        }

        int diffIdx = 0;
        switch (level->m_difficulty) {
            case GJDifficulty::Easy: diffIdx = 1; break;
            case GJDifficulty::Normal: diffIdx = 2; break;
            case GJDifficulty::Hard: diffIdx = 3; break;
            case GJDifficulty::Harder: diffIdx = 4; break;
            case GJDifficulty::Insane: diffIdx = 5; break;
            default: diffIdx = 0; break;
        }

        std::string f1 = fmt::format("diffIcon_{:02d}_btn_001.png", diffIdx);
        std::string f2 = fmt::format("difficulty_{:02d}_btn_001.png", diffIdx);
        if (auto spr = CCSprite::createWithSpriteFrameName(f1.c_str())) return spr;
        if (auto spr = CCSprite::createWithSpriteFrameName(f2.c_str())) return spr;
        return firstValidSpriteFrame({"diffIcon_00_btn_001.png"});
    }

    CCSprite* createRarityFlameSprite(GJGameLevel* level) {
        if (!level) return nullptr;

        // Mythic / Legendary / Epic / Featured selon les propriétés du niveau
        int featured = level->m_featured;
        if (featured >= 3) {
            return firstValidSpriteFrame({
                "mythicEffect_01.png",
                "legendaryEffect_01.png",
                "epicEffect_01.png",
                "GJ_epicIcon_001.png"
            });
        }
        if (featured == 2) {
            return firstValidSpriteFrame({
                "legendaryEffect_01.png",
                "epicEffect_01.png",
                "GJ_epicIcon_001.png"
            });
        }
        if (featured == 1 || level->m_isEpic) {
            return firstValidSpriteFrame({
                "epicEffect_01.png",
                "GJ_epicIcon_001.png"
            });
        }
        return nullptr;
    }

    CCSprite* createStarOrMoonIcon(bool isPlatformer) {
        if (isPlatformer) {
            return firstValidSpriteFrame({
                "GJ_moonsIcon_001.png",
                "moon_small01_001.png",
                "GJ_moon_001.png"
            });
        }
        return firstValidSpriteFrame({
            "GJ_starsIcon_001.png",
            "star_small01_001.png",
            "GJ_stars_001.png"
        });
    }

    CCNode* buildLevelInfoWidget(GJGameLevel* level, PlacementConfig const& cfg) {
        auto root = CCNode::create();
        root->setID("level-info-widget"_spr);
        root->setAnchorPoint({1.f, 0.5f});
        root->setPosition({cfg.x, cfg.y});

        // 1. Image de difficulté + flammes / effet de rareté autour si présent
        auto diffGroup = CCNode::create();
        diffGroup->setPosition({-28.f, 24.f});

        if (auto flameSpr = createRarityFlameSprite(level)) {
            flameSpr->setScale(0.9f);
            diffGroup->addChild(flameSpr, -1);
        }

        if (auto faceSpr = createDifficultyImage(level)) {
            faceSpr->setScale(0.8f);
            diffGroup->addChild(faceSpr, 1);
        }

        root->addChild(diffGroup);

        float curY = -12.f;
        bool isPlatformer = level && level->isPlatformer();

        // 2. Chiffre + vraie image d'étoile ou de lune (sans '*')
        int count = level ? std::max(0, static_cast<int>(level->m_stars)) : 0;
        if (cfg.showStarsOrMoons && count > 0) {
            auto row = CCNode::create();
            row->setPosition({0.f, curY});

            auto numLbl = CCLabelBMFont::create(
                fmt::format("{}", count).c_str(),
                "bigFont.fnt"
            );
            numLbl->setAnchorPoint({1.f, 0.5f});
            numLbl->setScale(0.38f);
            numLbl->setPosition({-22.f, 0.f});
            row->addChild(numLbl);

            if (auto iconSpr = createStarOrMoonIcon(isPlatformer)) {
                iconSpr->setAnchorPoint({0.5f, 0.5f});
                iconSpr->setScale(0.55f);
                iconSpr->setPosition({-9.f, 0.f});
                row->addChild(iconSpr);
            }

            root->addChild(row);
            curY -= 16.f;
        }

        // 3. CLASSIC ou PLATFORMER en dessous
        if (cfg.showModeType) {
            auto modeLbl = CCLabelBMFont::create(
                isPlatformer ? "PLATFORMER" : "CLASSIC",
                "bigFont.fnt"
            );
            modeLbl->setAnchorPoint({1.f, 0.5f});
            modeLbl->setScale(0.34f);
            modeLbl->setPosition({-8.f, curY});
            root->addChild(modeLbl);
        }

        return root;
    }

    class PlacementEditorOverlay : public CCLayer {
    protected:
        PlacementConfig m_draftCfg;
        GJGameLevel* m_level = nullptr;
        CCNode* m_previewNode = nullptr;
        CCScale9Sprite* m_dragBox = nullptr;
        bool m_dragging = false;
        CCPoint m_dragOffset = ccp(0.f, 0.f);
        CCMenuItemSpriteExtra* m_starsChkBtn = nullptr;
        CCMenuItemSpriteExtra* m_modeChkBtn = nullptr;

        void refreshPreview() {
            if (m_previewNode) {
                m_previewNode->removeFromParent();
                m_previewNode = nullptr;
            }
            m_previewNode = buildLevelInfoWidget(m_level, m_draftCfg);
            this->addChild(m_previewNode, 5);

            if (m_dragBox) {
                m_dragBox->setAnchorPoint({1.f, 0.5f});
                m_dragBox->setPosition({m_draftCfg.x + 6.f, m_draftCfg.y + 6.f});
            }
        }

        void updateCheckVisuals() {
            if (m_starsChkBtn) {
                m_starsChkBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showStarsOrMoons ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                m_starsChkBtn->updateSprite();
            }
            if (m_modeChkBtn) {
                m_modeChkBtn->setNormalImage(CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showModeType ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                m_modeChkBtn->updateSprite();
            }
        }

        bool init(GJGameLevel* level) {
            if (!CCLayer::init()) return false;
            m_level = level;
            m_draftCfg = getPlacement();

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            m_dragBox = CCScale9Sprite::create("GJ_square07.png");
            m_dragBox->setContentSize({108.f, 88.f});
            m_dragBox->setOpacity(175);
            this->addChild(m_dragBox, 4);

            auto dragHint = CCLabelBMFont::create("GLISSER", "bigFont.fnt");
            dragHint->setScale(0.28f);
            dragHint->setPosition({54.f, 78.f});
            dragHint->setOpacity(210);
            m_dragBox->addChild(dragHint);

            refreshPreview();

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            this->addChild(menu, 20);

            auto resetSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
            if (!resetSpr) {
                resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.55f);
            }
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                m_draftCfg.x = ws.width - 22.f;
                m_draftCfg.y = ws.height * 0.46f;
                m_draftCfg.showStarsOrMoons = true;
                m_draftCfg.showModeType = true;
                this->updateCheckVisuals();
                this->refreshPreview();
            });
            resetBtn->setPosition({34.f, winSize.height - 34.f});
            menu->addChild(resetBtn);

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                savePlacement(m_draftCfg);
                if (auto pause = getActivePauseLayer()) {
                    if (auto old = pause->getChildByID("level-info-widget"_spr)) {
                        old->removeFromParent();
                    }
                    pause->addChild(buildLevelInfoWidget(m_level, m_draftCfg), 25);
                }
                this->removeFromParent();
            });
            okBtn->setPosition({winSize.width * 0.5f - 45.f, 34.f});
            menu->addChild(okBtn);

            auto cancelSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
            if (!cancelSpr) {
                cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.6f);
            }
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                this->removeFromParent();
            });
            cancelBtn->setPosition({winSize.width * 0.5f + 45.f, 34.f});
            menu->addChild(cancelBtn);

            auto starsLbl = CCLabelBMFont::create("Afficher les etoiles/lunes du niveau", "bigFont.fnt");
            starsLbl->setAnchorPoint({0.f, 0.5f});
            starsLbl->setScale(0.32f);
            starsLbl->setPosition({55.f, 68.f});
            this->addChild(starsLbl, 20);

            m_starsChkBtn = CCMenuItemExt::createSpriteExtra(
                CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showStarsOrMoons ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ),
                [this](CCObject*) {
                    m_draftCfg.showStarsOrMoons = !m_draftCfg.showStarsOrMoons;
                    this->updateCheckVisuals();
                    this->refreshPreview();
                }
            );
            m_starsChkBtn->setPosition({34.f, 68.f});
            menu->addChild(m_starsChkBtn);

            auto modeLbl = CCLabelBMFont::create("Afficher si c'est un plateformer ou classic", "bigFont.fnt");
            modeLbl->setAnchorPoint({0.f, 0.5f});
            modeLbl->setScale(0.32f);
            modeLbl->setPosition({55.f, 44.f});
            this->addChild(modeLbl, 20);

            m_modeChkBtn = CCMenuItemExt::createSpriteExtra(
                CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showModeType ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ),
                [this](CCObject*) {
                    m_draftCfg.showModeType = !m_draftCfg.showModeType;
                    this->updateCheckVisuals();
                    this->refreshPreview();
                }
            );
            m_modeChkBtn->setPosition({34.f, 44.f});
            menu->addChild(m_modeChkBtn);

            return true;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!m_dragBox) return false;
            CCPoint local = this->convertToNodeSpace(touch->getLocation());
            if (m_dragBox->boundingBox().containsPoint(local)) {
                m_dragging = true;
                m_dragOffset = ccp(m_draftCfg.x - local.x, m_draftCfg.y - local.y);
                return true;
            }
            return false;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            if (!m_dragging) return;
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint local = this->convertToNodeSpace(touch->getLocation());

            m_draftCfg.x = std::clamp(local.x + m_dragOffset.x, 120.f, winSize.width - 8.f);
            m_draftCfg.y = std::clamp(local.y + m_dragOffset.y, 85.f, winSize.height - 20.f);
            refreshPreview();
        }

        void ccTouchEnded(CCTouch*, CCEvent*) override {
            m_dragging = false;
        }

        void ccTouchCancelled(CCTouch*, CCEvent*) override {
            m_dragging = false;
        }

    public:
        static PlacementEditorOverlay* create(GJGameLevel* level) {
            auto ret = new PlacementEditorOverlay();
            if (ret && ret->init(level)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    void openPlacementEditorIfPossible() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;

        if (scene->getChildByID("placement-editor-overlay"_spr)) return;

        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;

        if (auto overlay = PlacementEditorOverlay::create(level)) {
            overlay->setID("placement-editor-overlay"_spr);
            scene->addChild(overlay, 9999);
        }
    }
}

class $modify(CustomPauseInfoLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        auto cfg = getPlacement();

        if (auto existing = this->getChildByID("level-info-widget"_spr)) {
            existing->removeFromParent();
        }

        this->addChild(buildLevelInfoWidget(level, cfg), 25);
    }
};

$execute {
    listenForSettingChanges<bool>("deplacement-configurer", [](bool enabled) {
        if (enabled) {
            Mod::get()->setSettingValue("deplacement-configurer", false);
            openPlacementEditorIfPossible();
        }
    });

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [](bool) {
        if (auto pause = getActivePauseLayer()) {
            if (auto old = pause->getChildByID("level-info-widget"_spr)) {
                old->removeFromParent();
            }
            auto playLayer = PlayLayer::get();
            GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
            pause->addChild(buildLevelInfoWidget(level, getPlacement()), 25);
        }
    });

    listenForSettingChanges<bool>("afficher-mode-type", [](bool) {
        if (auto pause = getActivePauseLayer()) {
            if (auto old = pause->getChildByID("level-info-widget"_spr)) {
                old->removeFromParent();
            }
            auto playLayer = PlayLayer::get();
            GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
            pause->addChild(buildLevelInfoWidget(level, getPlacement()), 25);
        }
    });
}
