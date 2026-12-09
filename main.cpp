#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <climits>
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
        bool editMode = false;
    };

    float defaultNativeX(CCSize const& winSize) {
        return winSize.width - 36.f;
    }

    float defaultNativeY(CCSize const& winSize) {
        return winSize.height * 0.56f;
    }

    bool readBoolSettingSafe(char const* key, bool fallback) {
        auto mod = Mod::get();
        if (!mod->hasSetting(key)) return fallback;
        return mod->getSettingValue<bool>(key);
    }

    PlacementConfig getPlacementConfig() {
        auto mod = Mod::get();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        PlacementConfig cfg;
        cfg.initialized = mod->getSavedValue<bool>("pos_initialized", false);
        cfg.x = mod->getSavedValue<float>("pos_x", defaultNativeX(winSize));
        cfg.y = mod->getSavedValue<float>("pos_y", defaultNativeY(winSize));
        cfg.showStarsOrMoons = readBoolSettingSafe("afficher-etoiles-lunes", true);
        cfg.showModeType = readBoolSettingSafe("afficher-mode-type", true);
        cfg.editMode = readBoolSettingSafe("mode-deplacement", false);

        if (!cfg.initialized) {
            cfg.x = defaultNativeX(winSize);
            cfg.y = defaultNativeY(winSize);
        }

        return cfg;
    }

    void saveConfirmedPosition(float x, float y) {
        auto mod = Mod::get();
        mod->setSavedValue("pos_initialized", true);
        mod->setSavedValue("pos_x", x);
        mod->setSavedValue("pos_y", y);
    }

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

    CCSprite* createVerifiedSpriteFrame(char const* name) {
        if (!name || !*name) return nullptr;
        auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        if (!cache || !cache->spriteFrameByName(name)) {
            return nullptr;
        }
        auto spr = CCSprite::createWithSpriteFrameName(name);
        if (!spr) return nullptr;
        auto sz = spr->getContentSize();
        if (sz.width <= 1.f || sz.height <= 1.f) {
            return nullptr;
        }
        return spr;
    }

    CCSprite* firstFrame(std::initializer_list<char const*> frames) {
        for (char const* name : frames) {
            if (auto spr = createVerifiedSpriteFrame(name)) {
                return spr;
            }
        }
        return nullptr;
    }

    std::string getDifficultyLabel(GJGameLevel* level) {
        if (!level) return "DEMON";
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

    CCNode* createDifficultyVisual(GJGameLevel* level) {
        if (!level || level->m_demon > 0) {
            int demonDiff = level ? level->m_demonDifficulty : 3;
            switch (demonDiff) {
                case 1:
                    if (auto s = firstFrame({
                        "diffIcon_demon_easy_btn_001.png",
                        "demon_easy_001.png",
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
                case 2:
                    if (auto s = firstFrame({
                        "diffIcon_demon_medium_btn_001.png",
                        "demon_medium_001.png",
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
                case 3:
                    if (auto s = firstFrame({
                        "diffIcon_demon_hard_btn_001.png",
                        "demon_hard_001.png",
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
                case 4:
                    if (auto s = firstFrame({
                        "diffIcon_demon_insane_btn_001.png",
                        "demon_insane_001.png",
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
                case 5:
                    if (auto s = firstFrame({
                        "diffIcon_demon_extreme_btn_001.png",
                        "demon_extreme_001.png",
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
                default:
                    if (auto s = firstFrame({
                        "diffIcon_demon_btn_001.png",
                        "diffIcon_demon_hard_btn_001.png",
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
            }
            return CCNode::create();
        }

        int idx = 0;
        if (level) {
            switch (level->m_difficulty) {
                case GJDifficulty::Easy: idx = 1; break;
                case GJDifficulty::Normal: idx = 2; break;
                case GJDifficulty::Hard: idx = 3; break;
                case GJDifficulty::Harder: idx = 4; break;
                case GJDifficulty::Insane: idx = 5; break;
                default: idx = 0; break;
            }
        }

        std::string f1 = fmt::format("diffIcon_{:02d}_btn_001.png", idx);
        if (auto s = createVerifiedSpriteFrame(f1.c_str())) {
            s->setScale(0.70f);
            return s;
        }
        if (auto fallback = firstFrame({"diffIcon_00_btn_001.png"})) {
            fallback->setScale(0.70f);
            return fallback;
        }
        return CCNode::create();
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
        if (auto face = createDifficultyVisual(level)) {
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

        bool isPlatformer = level ? level->isPlatformer() : true;
        int count = level ? std::max(0, static_cast<int>(level->m_stars)) : 10;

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

    class DraggablePauseWidgetController : public CCLayer {
    protected:
        GJGameLevel* m_level = nullptr;
        PlacementConfig m_cfg;
        float m_confirmedX = 0.f;
        float m_confirmedY = 0.f;
        float m_currentX = 0.f;
        float m_currentY = 0.f;

        CCNode* m_widgetNode = nullptr;
        CCScale9Sprite* m_greyBorder = nullptr;
        CCMenu* m_actionMenu = nullptr;

        bool m_dragging = false;
        CCPoint m_dragOffset = ccp(0.f, 0.f);

        static constexpr float kBoxWidth = 68.f;
        static constexpr float kBoxHeight = 76.f;
        static constexpr float kBoxOffsetY = -12.f;

        CCPoint getBoxCenter() const {
            return ccp(m_currentX, m_currentY + kBoxOffsetY);
        }

        void rebuildContent() {
            this->removeAllChildren();
            m_widgetNode = nullptr;
            m_greyBorder = nullptr;
            m_actionMenu = nullptr;

            PlacementConfig drawCfg = m_cfg;
            drawCfg.x = m_currentX;
            drawCfg.y = m_currentY;

            m_widgetNode = buildCompactInfoBlock(m_level, drawCfg);
            this->addChild(m_widgetNode, 2);

            if (!m_cfg.editMode) {
                return;
            }

            m_greyBorder = CCScale9Sprite::create("GJ_square07.png");
            m_greyBorder->setContentSize({kBoxWidth, kBoxHeight});
            m_greyBorder->setAnchorPoint({0.5f, 0.5f});
            m_greyBorder->setColor({155, 155, 155});
            m_greyBorder->setOpacity(220);
            m_greyBorder->setPosition(getBoxCenter());
            this->addChild(m_greyBorder, 1);

            m_actionMenu = CCMenu::create();
            m_actionMenu->setPosition({0.f, 0.f});
            m_actionMenu->setTouchPriority(INT_MIN);
            this->addChild(m_actionMenu, 10);

            CCPoint boxCenter = getBoxCenter();
            float buttonsY = boxCenter.y + (kBoxHeight * 0.5f) + 16.f;

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.42f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                m_confirmedX = m_currentX;
                m_confirmedY = m_currentY;
                saveConfirmedPosition(m_confirmedX, m_confirmedY);
                this->syncPositionsOnly();
            });

            auto resetSpr = firstFrame({"GJ_updateBtn_001.png"});
            if (resetSpr) {
                resetSpr->setScale(0.62f);
            } else {
                resetSpr = ButtonSprite::create("R", "goldFont.fnt", "GJ_button_01.png", 0.42f);
            }
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                m_currentX = defaultNativeX(ws);
                m_currentY = defaultNativeY(ws);
                this->syncPositionsOnly();
            });

            auto cancelSpr = firstFrame({"GJ_closeBtn_001.png"});
            if (cancelSpr) {
                cancelSpr->setScale(0.62f);
            } else {
                cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.42f);
            }
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                m_currentX = m_confirmedX;
                m_currentY = m_confirmedY;
                this->syncPositionsOnly();
            });

            okBtn->setPosition({boxCenter.x - 34.f, buttonsY});
            resetBtn->setPosition({boxCenter.x, buttonsY});
            cancelBtn->setPosition({boxCenter.x + 34.f, buttonsY});

            m_actionMenu->addChild(okBtn);
            m_actionMenu->addChild(resetBtn);
            m_actionMenu->addChild(cancelBtn);
        }

        void syncPositionsOnly() {
            if (m_widgetNode) {
                m_widgetNode->setPosition({m_currentX, m_currentY});
            }
            if (!m_cfg.editMode) return;

            CCPoint boxCenter = getBoxCenter();
            if (m_greyBorder) {
                m_greyBorder->setPosition(boxCenter);
            }
            if (m_actionMenu) {
                float buttonsY = boxCenter.y + (kBoxHeight * 0.5f) + 16.f;
                auto children = m_actionMenu->getChildren();
                if (children && children->count() >= 3) {
                    if (auto b0 = static_cast<CCNode*>(children->objectAtIndex(0))) {
                        b0->setPosition({boxCenter.x - 34.f, buttonsY});
                    }
                    if (auto b1 = static_cast<CCNode*>(children->objectAtIndex(1))) {
                        b1->setPosition({boxCenter.x, buttonsY});
                    }
                    if (auto b2 = static_cast<CCNode*>(children->objectAtIndex(2))) {
                        b2->setPosition({boxCenter.x + 34.f, buttonsY});
                    }
                }
            }
        }

        void registerWithTouchDispatcher() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(
                this,
                INT_MIN + 1,
                false
            );
        }

        void onExit() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
            CCLayer::onExit();
        }

        bool init(GJGameLevel* level, PlacementConfig const& cfg) {
            if (!CCLayer::init()) return false;
            m_level = level;
            m_cfg = cfg;
            m_confirmedX = cfg.x;
            m_confirmedY = cfg.y;
            m_currentX = cfg.x;
            m_currentY = cfg.y;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            rebuildContent();
            return true;
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            if (!m_cfg.editMode) return false;

            if (m_actionMenu && m_actionMenu->ccTouchBegan(touch, event)) {
                return true;
            }

            if (!m_greyBorder) return false;
            CCPoint localPos = this->convertToNodeSpace(touch->getLocation());
            CCRect rect = m_greyBorder->boundingBox();
            if (rect.containsPoint(localPos)) {
                m_dragging = true;
                CCPoint boxCenter = getBoxCenter();
                m_dragOffset = ccp(boxCenter.x - localPos.x, boxCenter.y - localPos.y);
                return true;
            }
            return false;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            if (!m_cfg.editMode) return;
            if (m_actionMenu) {
                m_actionMenu->ccTouchMoved(touch, event);
            }
            if (!m_dragging) return;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint localPos = this->convertToNodeSpace(touch->getLocation());

            float newBoxX = std::clamp(localPos.x + m_dragOffset.x, 38.f, winSize.width - 38.f);
            float newBoxY = std::clamp(localPos.y + m_dragOffset.y, 40.f, winSize.height - 62.f);

            m_currentX = newBoxX;
            m_currentY = newBoxY - kBoxOffsetY;
            syncPositionsOnly();
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            if (m_actionMenu) {
                m_actionMenu->ccTouchEnded(touch, event);
            }
            m_dragging = false;
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            if (m_actionMenu) {
                m_actionMenu->ccTouchCancelled(touch, event);
            }
            m_dragging = false;
        }

    public:
        static DraggablePauseWidgetController* create(GJGameLevel* level, PlacementConfig const& cfg) {
            auto ret = new DraggablePauseWidgetController();
            if (ret && ret->init(level, cfg)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }

        void applyConfig(GJGameLevel* level, PlacementConfig const& cfg) {
            m_level = level;
            m_cfg = cfg;
            m_confirmedX = cfg.x;
            m_confirmedY = cfg.y;
            m_currentX = cfg.x;
            m_currentY = cfg.y;
            m_dragging = false;
            rebuildContent();
        }
    };

    void refreshPauseWidget(PauseLayer* pause, GJGameLevel* level, PlacementConfig const& cfg) {
        if (!pause) return;
        if (auto old = pause->getChildByID("compact-level-info"_spr)) {
            old->removeFromParent();
        }
        if (auto existingCtrl = dynamic_cast<DraggablePauseWidgetController*>(
            pause->getChildByID("draggable-pause-widget-ctrl"_spr)
        )) {
            existingCtrl->applyConfig(level, cfg);
            return;
        }
        if (auto ctrl = DraggablePauseWidgetController::create(level, cfg)) {
            ctrl->setID("draggable-pause-widget-ctrl"_spr);
            pause->addChild(ctrl, 30);
        }
    }
}

class $modify(CompactPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(this, level, getPlacementConfig());
    }
};

$execute {
    auto refreshCurrentPause = []() {
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(getActivePauseLayer(), level, getPlacementConfig());
    };

    listenForSettingChanges<bool>("mode-deplacement", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("afficher-mode-type", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });
}
