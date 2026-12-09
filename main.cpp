#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <cmath>
#include <initializer_list>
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

    float defaultNativeX(CCSize const& winSize) {
        return winSize.width - 36.f;
    }

    float defaultNativeY(CCSize const& winSize) {
        return winSize.height * 0.56f;
    }

    bool readBoolSettingSafe(char const* key, bool fallback) {
        auto mod = Mod::get();
        if (!mod->hasSetting(key)) {
            return fallback;
        }
        return mod->getSettingValue<bool>(key);
    }

    void writeBoolSettingSafe(char const* key, bool value) {
        auto mod = Mod::get();
        if (mod->hasSetting(key)) {
            mod->setSettingValue(key, value);
        }
    }

    PlacementConfig getPlacement() {
        auto mod = Mod::get();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        PlacementConfig cfg;
        cfg.initialized = mod->getSavedValue<bool>("pos_initialized", false);
        cfg.x = mod->getSavedValue<float>("pos_x", defaultNativeX(winSize));
        cfg.y = mod->getSavedValue<float>("pos_y", defaultNativeY(winSize));
        cfg.showStarsOrMoons = readBoolSettingSafe("afficher-etoiles-lunes", true);
        cfg.showModeType = readBoolSettingSafe("afficher-mode-type", true);

        if (!cfg.initialized) {
            cfg.x = defaultNativeX(winSize);
            cfg.y = defaultNativeY(winSize);
        }
        return cfg;
    }

    void savePlacement(PlacementConfig const& cfg) {
        auto mod = Mod::get();
        mod->setSavedValue("pos_initialized", true);
        mod->setSavedValue("pos_x", cfg.x);
        mod->setSavedValue("pos_y", cfg.y);
        writeBoolSettingSafe("afficher-etoiles-lunes", cfg.showStarsOrMoons);
        writeBoolSettingSafe("afficher-mode-type", cfg.showModeType);
    }

    CCSprite* firstFrame(std::initializer_list<char const*> frames) {
        for (char const* name : frames) {
            if (!name) continue;
            if (auto spr = CCSprite::createWithSpriteFrameName(name)) {
                return spr;
            }
        }
        return nullptr;
    }

    std::string getDifficultyLabel(GJGameLevel* level) {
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

    CCNode* buildCompactInfoBlock(GJGameLevel* level, PlacementConfig const& cfg) {
        auto root = CCNode::create();
        root->setID("compact-level-info"_spr);
        root->setAnchorPoint({0.5f, 0.5f});
        root->setPosition({cfg.x, cfg.y});

        float yCursor = 0.f;

        auto iconHolder = CCNode::create();
        iconHolder->setPosition({0.f, yCursor});

        if (auto flame = createFlameEffectSprite(level)) {
            flame->setScale(0.76f);
            iconHolder->addChild(flame, -1);
        }
        if (auto face = createDifficultySprite(level)) {
            face->setScale(0.70f);
            iconHolder->addChild(face, 1);
        }
        root->addChild(iconHolder);

        yCursor -= 22.f;

        std::string diffSub = getDifficultyLabel(level);
        if (!diffSub.empty()) {
            auto diffLbl = CCLabelBMFont::create(diffSub.c_str(), "bigFont.fnt");
            diffLbl->setAlignment(kCCTextAlignmentCenter);
            diffLbl->setScale(0.27f);
            diffLbl->setPosition({0.f, yCursor});
            root->addChild(diffLbl);
            yCursor -= (diffSub.find('\n') != std::string::npos) ? 18.f : 11.f;
        }

        bool isPlatformer = level && level->isPlatformer();
        int count = level ? std::max(0, static_cast<int>(level->m_stars)) : 0;

        if (cfg.showStarsOrMoons && count > 0) {
            auto row = CCNode::create();
            row->setPosition({0.f, yCursor});

            auto numLbl = CCLabelBMFont::create(fmt::format("{}", count).c_str(), "bigFont.fnt");
            numLbl->setAnchorPoint({1.f, 0.5f});
            numLbl->setScale(0.30f);
            numLbl->setPosition({-2.f, 0.f});
            row->addChild(numLbl);

            if (auto rewSpr = createRewardSprite(isPlatformer)) {
                rewSpr->setAnchorPoint({0.f, 0.5f});
                rewSpr->setScale(0.44f);
                rewSpr->setPosition({2.f, 0.f});
                row->addChild(rewSpr);
            }

            root->addChild(row);
            yCursor -= 12.f;
        }

        if (cfg.showModeType) {
            auto modeLbl = CCLabelBMFont::create(
                isPlatformer ? "PLAT." : "CLASSIC",
                "bigFont.fnt"
            );
            modeLbl->setScale(0.28f);
            modeLbl->setPosition({0.f, yCursor});
            root->addChild(modeLbl);
        }

        return root;
    }

    void refreshPauseWidget(PauseLayer* pause, GJGameLevel* level, PlacementConfig const& cfg) {
        if (!pause) return;
        if (auto old = pause->getChildByID("compact-level-info"_spr)) {
            old->removeFromParent();
        }
        pause->addChild(buildCompactInfoBlock(level, cfg), 30);
    }

    void dismissActiveGeodePopups() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;
        auto children = scene->getChildren();
        if (!children) return;

        for (unsigned int i = 0; i < children->count(); ++i) {
            auto node = static_cast<CCNode*>(children->objectAtIndex(i));
            if (!node || dynamic_cast<PauseLayer*>(node)) continue;
            if (dynamic_cast<FLAlertLayer*>(node)) {
                node->setVisible(false);
            }
        }
    }

    class PlacementEditorOverlay : public CCLayer {
    protected:
        PlacementConfig m_draftCfg;
        GJGameLevel* m_level = nullptr;
        CCNode* m_previewNode = nullptr;
        CCScale9Sprite* m_dragBox = nullptr;
        bool m_dragging = false;
        CCPoint m_dragOffset = ccp(0.f, 0.f);

        CCPoint getBoxCenter() const {
            return ccp(m_draftCfg.x, m_draftCfg.y - 14.f);
        }

        void syncVisualPositions() {
            if (m_previewNode) {
                m_previewNode->setPosition({m_draftCfg.x, m_draftCfg.y});
            }
            if (m_dragBox) {
                m_dragBox->setPosition(getBoxCenter());
            }
        }

        void rebuildPreview() {
            if (m_previewNode) {
                m_previewNode->removeFromParent();
                m_previewNode = nullptr;
            }
            m_previewNode = buildCompactInfoBlock(m_level, m_draftCfg);
            this->addChild(m_previewNode, 6);
            syncVisualPositions();
        }

        bool init(GJGameLevel* level) {
            if (!CCLayer::init()) return false;
            m_level = level;
            m_draftCfg = getPlacement();

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            // Case déplaçable autour des infos du niveau (avec PauseLayer et les autres mods visibles en dessous)
            m_dragBox = CCScale9Sprite::create("GJ_square07.png");
            m_dragBox->setContentSize({74.f, 88.f});
            m_dragBox->setAnchorPoint({0.5f, 0.5f});
            m_dragBox->setOpacity(175);
            this->addChild(m_dragBox, 5);

            rebuildPreview();

            // Barre du haut avec les 3 boutons : OK | Bleu Recommencer (position native) | Croix X
            auto topBar = CCMenu::create();
            topBar->setPosition({0.f, 0.f});
            this->addChild(topBar, 25);

            float topY = winSize.height - 30.f;
            float centerX = winSize.width * 0.5f;

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.62f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                savePlacement(m_draftCfg);
                refreshPauseWidget(getActivePauseLayer(), m_level, m_draftCfg);
                this->removeFromParent();
            });
            okBtn->setPosition({centerX - 78.f, topY});
            topBar->addChild(okBtn);

            auto resetSpr = firstFrame({"GJ_updateBtn_001.png"});
            if (!resetSpr) {
                resetSpr = ButtonSprite::create("Reset", "goldFont.fnt", "GJ_button_01.png", 0.55f);
            }
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                m_draftCfg.x = defaultNativeX(ws);
                m_draftCfg.y = defaultNativeY(ws);
                this->syncVisualPositions();
            });
            resetBtn->setPosition({centerX, topY});
            topBar->addChild(resetBtn);

            auto cancelSpr = firstFrame({"GJ_closeBtn_001.png"});
            if (!cancelSpr) {
                cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.58f);
            }
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                this->removeFromParent();
            });
            cancelBtn->setPosition({centerX + 78.f, topY});
            topBar->addChild(cancelBtn);

            return true;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent*) override {
            if (!m_dragBox) return false;
            CCPoint local = this->convertToNodeSpace(touch->getLocation());
            CCRect rect = m_dragBox->boundingBox();
            if (rect.containsPoint(local)) {
                m_dragging = true;
                CCPoint boxCenter = getBoxCenter();
                m_dragOffset = ccp(boxCenter.x - local.x, boxCenter.y - local.y);
                return true;
            }
            return false;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent*) override {
            if (!m_dragging) return;
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint local = this->convertToNodeSpace(touch->getLocation());

            float newBoxX = std::clamp(local.x + m_dragOffset.x, 42.f, winSize.width - 42.f);
            float newBoxY = std::clamp(local.y + m_dragOffset.y, 48.f, winSize.height - 66.f);

            m_draftCfg.x = newBoxX;
            m_draftCfg.y = newBoxY + 14.f;
            syncVisualPositions();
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

        dismissActiveGeodePopups();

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

        refreshPauseWidget(this, level, cfg);
    }
};

$execute {
    listenForSettingChanges<bool>("deplacement-configurer", [](bool enabled) {
        if (enabled) {
            writeBoolSettingSafe("deplacement-configurer", false);
            openPlacementEditor();
        }
    });

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [](bool) {
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(getActivePauseLayer(), level, getPlacement());
    });

    listenForSettingChanges<bool>("afficher-mode-type", [](bool) {
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(getActivePauseLayer(), level, getPlacement());
    });
}
