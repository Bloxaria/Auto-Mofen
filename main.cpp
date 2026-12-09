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

    float defaultRightX(CCSize const& winSize) {
        return winSize.width - 36.f;
    }

    float defaultRightY(CCSize const& winSize) {
        return winSize.height * 0.56f;
    }

    PlacementConfig getPlacement() {
        auto mod = Mod::get();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        PlacementConfig cfg;
        cfg.initialized = mod->getSavedValue<bool>("pos_initialized", false);
        cfg.x = mod->getSavedValue<float>("pos_x", defaultRightX(winSize));
        cfg.y = mod->getSavedValue<float>("pos_y", defaultRightY(winSize));
        cfg.showStarsOrMoons = mod->getSettingValue<bool>("afficher-etoiles-lunes");
        cfg.showModeType = mod->getSettingValue<bool>("afficher-mode-type");

        if (!cfg.initialized) {
            cfg.x = defaultRightX(winSize);
            cfg.y = defaultRightY(winSize);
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

    CCSprite* firstFrame(std::initializer_list<const char*> frames) {
        for (const char* name : frames) {
            if (!name) continue;
            if (auto spr = CCSprite::createWithSpriteFrameName(name)) {
                return spr;
            }
        }
        return nullptr;
    }

    std::string getDifficultySubtext(GJGameLevel* level) {
        if (!level) return "";
        if (level->m_demon > 0) {
            switch (level->m_demonDifficulty) {
                case 1: return "EASY\nDEMON";
                case 2: return "MEDIUM\nDEMON";
                case 3: return "HARD\nDEMON";
                case 4: return "INSANE\nDEMON";
                case 5: return "EXTREME\nDEMON";
                default: return "DEMON";
            }
        }
        switch (level->m_difficulty) {
            case GJDifficulty::Easy: return "EASY";
            case GJDifficulty::Normal: return "NORMAL";
            case GJDifficulty::Hard: return "HARD";
            case GJDifficulty::Harder: return "HARDER";
            case GJDifficulty::Insane: return "INSANE";
            default: return "";
        }
    }

    CCSprite* createDifficultySprite(GJGameLevel* level) {
        if (!level) {
            return firstFrame({"diffIcon_00_btn_001.png"});
        }
        if (level->m_demon > 0) {
            switch (level->m_demonDifficulty) {
                case 1: return firstFrame({"diffIcon_demon_easy_btn_001.png", "diffIcon_demon_btn_001.png"});
                case 2: return firstFrame({"diffIcon_demon_medium_btn_001.png", "diffIcon_demon_btn_001.png"});
                case 3: return firstFrame({"diffIcon_demon_hard_btn_001.png", "diffIcon_demon_btn_001.png"});
                case 4: return firstFrame({"diffIcon_demon_insane_btn_001.png", "diffIcon_demon_btn_001.png"});
                case 5: return firstFrame({"diffIcon_demon_extreme_btn_001.png", "diffIcon_demon_btn_001.png"});
                default: return firstFrame({"diffIcon_demon_btn_001.png"});
            }
        }

        int idx = 0;
        switch (level->m_difficulty) {
            case GJDifficulty::Easy: idx = 1; break;
            case GJDifficulty::Normal: idx = 2; break;
            case GJDifficulty::Hard: idx = 3; break;
            case GJDifficulty::Harder: idx = 4; break;
            case GJDifficulty::Insane: idx = 5; break;
            default: idx = 0; break;
        }
        std::string f1 = fmt::format("diffIcon_{:02d}_btn_001.png", idx);
        if (auto s = CCSprite::createWithSpriteFrameName(f1.c_str())) return s;
        return firstFrame({"diffIcon_00_btn_001.png"});
    }

    CCSprite* createFlameEffectSprite(GJGameLevel* level) {
        if (!level) return nullptr;
        int f = level->m_featured;
        if (f >= 3) {
            return firstFrame({"mythicEffect_01.png", "legendaryEffect_01.png", "epicEffect_01.png", "GJ_epicIcon_001.png"});
        }
        if (f == 2) {
            return firstFrame({"legendaryEffect_01.png", "epicEffect_01.png", "GJ_epicIcon_001.png"});
        }
        if (f == 1 || level->m_isEpic) {
            return firstFrame({"epicEffect_01.png", "GJ_epicIcon_001.png"});
        }
        return nullptr;
    }

    CCSprite* createRewardSprite(bool isPlatformer) {
        if (isPlatformer) {
            return firstFrame({"GJ_moonsIcon_001.png", "moon_small01_001.png"});
        }
        return firstFrame({"GJ_starsIcon_001.png", "star_small01_001.png"});
    }

    // Bloc compact façon image 1 (sans grands espaces)
    CCNode* buildCompactInfoBlock(GJGameLevel* level, PlacementConfig const& cfg) {
        auto root = CCNode::create();
        root->setID("compact-level-info"_spr);
        root->setAnchorPoint({0.5f, 0.5f});
        root->setPosition({cfg.x, cfg.y});

        float yCursor = 0.f;

        // 1. Icône de difficulté + flamme autour
        auto iconHolder = CCNode::create();
        iconHolder->setPosition({0.f, yCursor});

        if (auto flame = createFlameEffectSprite(level)) {
            flame->setScale(0.78f);
            iconHolder->addChild(flame, -1);
        }
        if (auto face = createDifficultySprite(level)) {
            face->setScale(0.72f);
            iconHolder->addChild(face, 1);
        }
        root->addChild(iconHolder);

        yCursor -= 24.f;

        // 2. Nom difficulté compact (ex. HARD DEMON)
        std::string diffSub = getDifficultySubtext(level);
        if (!diffSub.empty()) {
            auto diffLbl = CCLabelBMFont::create(diffSub.c_str(), "bigFont.fnt");
            diffLbl->setAlignment(kCCTextAlignmentCenter);
            diffLbl->setScale(0.28f);
            diffLbl->setPosition({0.f, yCursor});
            root->addChild(diffLbl);
            yCursor -= (diffSub.find('\n') != std::string::npos) ? 20.f : 12.f;
        }

        // 3. Chiffre + icône lune ou étoile (si niveau avec étoiles/lunes)
        bool isPlatformer = level && level->isPlatformer();
        int count = level ? std::max(0, static_cast<int>(level->m_stars)) : 0;

        if (cfg.showStarsOrMoons && count > 0) {
            auto row = CCNode::create();
            row->setPosition({0.f, yCursor});

            auto numLbl = CCLabelBMFont::create(fmt::format("{}", count).c_str(), "bigFont.fnt");
            numLbl->setAnchorPoint({1.f, 0.5f});
            numLbl->setScale(0.32f);
            numLbl->setPosition({-2.f, 0.f});
            row->addChild(numLbl);

            if (auto rewSpr = createRewardSprite(isPlatformer)) {
                rewSpr->setAnchorPoint({0.f, 0.5f});
                rewSpr->setScale(0.46f);
                rewSpr->setPosition({2.f, 0.f});
                row->addChild(rewSpr);
            }

            root->addChild(row);
            yCursor -= 14.f;
        }

        // 4. PLAT. ou CLASSIC en dessous, sans espace inutile
        if (cfg.showModeType) {
            auto modeLbl = CCLabelBMFont::create(
                isPlatformer ? "PLAT." : "CLASSIC",
                "bigFont.fnt"
            );
            modeLbl->setScale(0.30f);
            modeLbl->setPosition({0.f, yCursor});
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
        CCMenuItemSpriteExtra* m_starsChk = nullptr;
        CCMenuItemSpriteExtra* m_modeChk = nullptr;

        void refreshPreview() {
            if (m_previewNode) {
                m_previewNode->removeFromParent();
                m_previewNode = nullptr;
            }
            m_previewNode = buildCompactInfoBlock(m_level, m_draftCfg);
            this->addChild(m_previewNode, 5);

            if (m_dragBox) {
                m_dragBox->setPosition({m_draftCfg.x, m_draftCfg.y - 16.f});
            }
        }

        void updateChecks() {
            if (m_starsChk) {
                m_starsChk->setNormalImage(CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showStarsOrMoons ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                m_starsChk->updateSprite();
            }
            if (m_modeChk) {
                m_modeChk->setNormalImage(CCSprite::createWithSpriteFrameName(
                    m_draftCfg.showModeType ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"
                ));
                m_modeChk->updateSprite();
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
            m_dragBox->setContentSize({74.f, 92.f});
            m_dragBox->setOpacity(170);
            this->addChild(m_dragBox, 4);

            refreshPreview();

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            this->addChild(menu, 20);

            // Bouton reset position native en haut à gauche
            auto resetSpr = firstFrame({"GJ_updateBtn_001.png"});
            if (!resetSpr) resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_06.png", 0.55f);
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                m_draftCfg.x = defaultRightX(ws);
                m_draftCfg.y = defaultRightY(ws);
                m_draftCfg.showStarsOrMoons = true;
                m_draftCfg.showModeType = true;
                this->updateChecks();
                this->refreshPreview();
            });
            resetBtn->setPosition({34.f, winSize.height - 34.f});
            menu->addChild(resetBtn);

            // Bouton OK
            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.65f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                savePlacement(m_draftCfg);
                if (auto pause = getActivePauseLayer()) {
                    if (auto old = pause->getChildByID("compact-level-info"_spr)) {
                        old->removeFromParent();
                    }
                    pause->addChild(buildCompactInfoBlock(m_level, m_draftCfg), 30);
                }
                this->removeFromParent();
            });
            okBtn->setPosition({winSize.width * 0.5f - 45.f, 32.f});
            menu->addChild(okBtn);

            // Bouton Croix
            auto cancelSpr = firstFrame({"GJ_closeBtn_001.png"});
            if (!cancelSpr) cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.6f);
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                this->removeFromParent();
            });
            cancelBtn->setPosition({winSize.width * 0.5f + 45.f, 32.f});
            menu->addChild(cancelBtn);

            // Case 1 : Afficher les etoiles/lunes du niveau
            auto l1 = CCLabelBMFont::create("Afficher les etoiles/lunes du niveau", "bigFont.fnt");
            l1->setAnchorPoint({0.f, 0.5f});
            l1->setScale(0.30f);
            l1->setPosition({54.f, 68.f});
            this->addChild(l1, 20);

            m_starsChk = CCMenuItemExt::createSpriteExtra(
                firstFrame({m_draftCfg.showStarsOrMoons ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"}),
                [this](CCObject*) {
                    m_draftCfg.showStarsOrMoons = !m_draftCfg.showStarsOrMoons;
                    this->updateChecks();
                    this->refreshPreview();
                }
            );
            m_starsChk->setPosition({34.f, 68.f});
            menu->addChild(m_starsChk);

            // Case 2 : Afficher si c'est un plateformer ou classic
            auto l2 = CCLabelBMFont::create("Afficher si c'est un plateformer ou classic", "bigFont.fnt");
            l2->setAnchorPoint({0.f, 0.5f});
            l2->setScale(0.30f);
            l2->setPosition({54.f, 44.f});
            this->addChild(l2, 20);

            m_modeChk = CCMenuItemExt::createSpriteExtra(
                firstFrame({m_draftCfg.showModeType ? "GJ_checkOn_001.png" : "GJ_checkOff_001.png"}),
                [this](CCObject*) {
                    m_draftCfg.showModeType = !m_draftCfg.showModeType;
                    this->updateChecks();
                    this->refreshPreview();
                }
            );
            m_modeChk->setPosition({34.f, 44.f});
            menu->addChild(m_modeChk);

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

            m_draftCfg.x = std::clamp(local.x + m_dragOffset.x, 45.f, winSize.width - 24.f);
            m_draftCfg.y = std::clamp(local.y + m_dragOffset.y, 90.f, winSize.height - 30.f);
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

    void openPlacementEditor() {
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

class $modify(CompactPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        auto cfg = getPlacement();

        if (auto old = this->getChildByID("compact-level-info"_spr)) {
            old->removeFromParent();
        }

        this->addChild(buildCompactInfoBlock(level, cfg), 30);
    }
};

$execute {
    listenForSettingChanges<bool>("deplacement-configurer", [](bool enabled) {
        if (enabled) {
            Mod::get()->setSettingValue("deplacement-configurer", false);
            openPlacementEditor();
        }
    });

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [](bool) {
        if (auto pause = getActivePauseLayer()) {
            if (auto old = pause->getChildByID("compact-level-info"_spr)) {
                old->removeFromParent();
            }
            auto playLayer = PlayLayer::get();
            GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
            pause->addChild(buildCompactInfoBlock(level, getPlacement()), 30);
        }
    });

    listenForSettingChanges<bool>("afficher-mode-type", [](bool) {
        if (auto pause = getActivePauseLayer()) {
            if (auto old = pause->getChildByID("compact-level-info"_spr)) {
                old->removeFromParent();
            }
            auto playLayer = PlayLayer::get();
            GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
            pause->addChild(buildCompactInfoBlock(level, getPlacement()), 30);
        }
    });
}
