#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/ui/GeodeUI.hpp>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
    struct PlacementConfig {
        float x = 0.f;
        float y = 0.f;
        bool initialized = false;
        bool showStarsOrMoons = true;
        bool showModeType = true;
    };

    struct PendingPlacementState {
        bool hasPending = false;
        float x = 0.f;
        float y = 0.f;
    };

    PendingPlacementState g_pendingState;

    class NextFrameRunner : public CCObject {
    protected:
        std::function<void()> m_callback;

    public:
        static void run(std::function<void()> cb) {
            if (!cb) return;
            auto runner = new NextFrameRunner();
            runner->m_callback = std::move(cb);
            runner->autorelease();
            CCDirector::sharedDirector()->getScheduler()->scheduleSelector(
                schedule_selector(NextFrameRunner::tick),
                runner,
                0.f,
                0,
                0.f,
                false
            );
        }

        void tick(float) {
            CCDirector::sharedDirector()->getScheduler()->unscheduleSelector(
                schedule_selector(NextFrameRunner::tick),
                this
            );
            if (m_callback) {
                auto fn = std::move(m_callback);
                m_callback = nullptr;
                fn();
            }
        }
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

    PlacementConfig getSavedOrPendingPlacement() {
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

        if (g_pendingState.hasPending) {
            cfg.x = g_pendingState.x;
            cfg.y = g_pendingState.y;
        }
        return cfg;
    }

    void commitPendingPlacementToDisk() {
        if (!g_pendingState.hasPending) return;
        auto mod = Mod::get();
        mod->setSavedValue("pos_initialized", true);
        mod->setSavedValue("pos_x", g_pendingState.x);
        mod->setSavedValue("pos_y", g_pendingState.y);
        g_pendingState.hasPending = false;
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
        if (!level) return "EASY";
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
            return firstFrame({"diffIcon_01_btn_001.png", "diffIcon_00_btn_001.png"});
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

        bool isPlatformer = level ? level->isPlatformer() : false;
        int count = level ? std::max(0, static_cast<int>(level->m_stars)) : 1;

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

    void removeSettingsPopups() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;
        auto children = scene->getChildren();
        if (!children) return;

        std::vector<CCNode*> toRemove;
        for (unsigned int i = 0; i < children->count(); ++i) {
            auto node = static_cast<CCNode*>(children->objectAtIndex(i));
            if (!node) continue;
            if (dynamic_cast<PauseLayer*>(node)) continue;
            if (dynamic_cast<PlayLayer*>(node)) continue;
            if (node->getID() == "placement-editor-overlay"_spr) continue;
            if (dynamic_cast<FLAlertLayer*>(node) || node->getZOrder() >= 20) {
                toRemove.push_back(node);
            }
        }
        for (auto* node : toRemove) {
            node->removeFromParent();
        }
    }

    class PlacementEditorOverlay : public CCLayer {
    protected:
        PlacementConfig m_draftCfg;
        GJGameLevel* m_level = nullptr;
        PauseLayer* m_existingPause = nullptr;
        PauseLayer* m_previewPause = nullptr;
        CCNode* m_previewWidget = nullptr;
        CCScale9Sprite* m_dragBox = nullptr;
        CCMenu* m_topBar = nullptr;
        bool m_dragging = false;
        CCPoint m_dragOffset = ccp(0.f, 0.f);
        std::function<void()> m_onSettingsDirty;

        static constexpr float kTopHeaderHeight = 52.f;

        float getPauseScale() const {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            return (winSize.height - kTopHeaderHeight) / winSize.height;
        }

        CCPoint getBoxCenter() const {
            return ccp(m_draftCfg.x, m_draftCfg.y - 14.f);
        }

        void syncVisualPositions() {
            if (m_previewWidget) {
                m_previewWidget->setPosition({m_draftCfg.x, m_draftCfg.y});
            }
            if (m_dragBox) {
                m_dragBox->setPosition(getBoxCenter());
            }
        }

        void restorePauseLayerTransform() {
            if (m_existingPause) {
                m_existingPause->setScale(1.f);
                m_existingPause->setPosition({0.f, 0.f});
                if (auto old = m_existingPause->getChildByID("compact-level-info"_spr)) {
                    old->setVisible(true);
                }
            }
            if (m_previewPause) {
                m_previewPause->removeFromParent();
                m_previewPause = nullptr;
            }
        }

        void closeEditorAndReturnToSettings(bool applyDraft) {
            if (applyDraft) {
                g_pendingState.hasPending = true;
                g_pendingState.x = m_draftCfg.x;
                g_pendingState.y = m_draftCfg.y;
            }

            restorePauseLayerTransform();
            if (applyDraft) {
                refreshPauseWidget(getActivePauseLayer(), m_level, m_draftCfg);
                if (m_onSettingsDirty) {
                    m_onSettingsDirty();
                }
            }

            this->removeFromParent();
            NextFrameRunner::run([]() {
                openSettingsPopup(Mod::get());
            });
        }

        void registerWithTouchDispatcher() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(
                this,
                INT_MIN + 1,
                true
            );
        }

        void onExit() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
            CCLayer::onExit();
        }

        bool init(GJGameLevel* level, std::function<void()> onSettingsDirty) {
            if (!CCLayer::init()) return false;
            m_level = level;
            m_onSettingsDirty = std::move(onSettingsDirty);
            m_draftCfg = getSavedOrPendingPlacement();

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            // Ecran noir opaque a la place du niveau/fond derriere le menu pause
            auto blackBg = CCLayerColor::create({0, 0, 0, 255}, winSize.width, winSize.height);
            this->addChild(blackBg, 0);

            float scale = getPauseScale();
            float scaledW = winSize.width * scale;
            float offsetX = (winSize.width - scaledW) * 0.5f;

            // Menu pause (avec les ajouts des autres mods) en masquant l'affichage fixe du mod
            m_existingPause = getActivePauseLayer();
            if (m_existingPause) {
                if (auto old = m_existingPause->getChildByID("compact-level-info"_spr)) {
                    old->setVisible(false);
                }
                m_existingPause->setAnchorPoint({0.f, 0.f});
                m_existingPause->setScale(scale);
                m_existingPause->setPosition({offsetX, 0.f});
            } else {
                m_previewPause = PauseLayer::create(false);
                if (m_previewPause) {
                    if (auto old = m_previewPause->getChildByID("compact-level-info"_spr)) {
                        old->removeFromParent();
                    }
                    m_previewPause->setTouchEnabled(false);
                    m_previewPause->setAnchorPoint({0.f, 0.f});
                    m_previewPause->setScale(scale);
                    m_previewPause->setPosition({offsetX, 0.f});
                    this->addChild(m_previewPause, 2);
                }
            }

            // Case deplacable + apercu
            auto stageNode = CCNode::create();
            stageNode->setAnchorPoint({0.f, 0.f});
            stageNode->setScale(scale);
            stageNode->setPosition({offsetX, 0.f});
            this->addChild(stageNode, 10);

            m_dragBox = CCScale9Sprite::create("GJ_square07.png");
            m_dragBox->setContentSize({76.f, 90.f});
            m_dragBox->setAnchorPoint({0.5f, 0.5f});
            m_dragBox->setOpacity(195);
            stageNode->addChild(m_dragBox, 5);

            m_previewWidget = buildCompactInfoBlock(m_level, m_draftCfg);
            stageNode->addChild(m_previewWidget, 6);
            syncVisualPositions();

            // 3 boutons en haut : OK | Bleu Recommencer (position native) | Croix X
            m_topBar = CCMenu::create();
            m_topBar->setPosition({0.f, 0.f});
            m_topBar->setTouchPriority(INT_MIN);
            this->addChild(m_topBar, 30);

            float topY = winSize.height - (kTopHeaderHeight * 0.5f);
            float centerX = winSize.width * 0.5f;

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.62f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                closeEditorAndReturnToSettings(true);
            });
            okBtn->setPosition({centerX - 78.f, topY});
            m_topBar->addChild(okBtn);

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
            m_topBar->addChild(resetBtn);

            auto cancelSpr = firstFrame({"GJ_closeBtn_001.png"});
            if (!cancelSpr) {
                cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.58f);
            }
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                closeEditorAndReturnToSettings(false);
            });
            cancelBtn->setPosition({centerX + 78.f, topY});
            m_topBar->addChild(cancelBtn);

            return true;
        }

        CCPoint screenToStage(CCPoint const& screenPos) const {
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            float scale = getPauseScale();
            float offsetX = (winSize.width - winSize.width * scale) * 0.5f;
            return ccp((screenPos.x - offsetX) / scale, screenPos.y / scale);
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            if (m_topBar && m_topBar->ccTouchBegan(touch, event)) {
                return true;
            }
            if (!m_dragBox) return true;
            CCPoint localStage = screenToStage(touch->getLocation());
            CCRect rect = m_dragBox->boundingBox();
            if (rect.containsPoint(localStage)) {
                m_dragging = true;
                CCPoint boxCenter = getBoxCenter();
                m_dragOffset = ccp(boxCenter.x - localStage.x, boxCenter.y - localStage.y);
            }
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            if (m_topBar) {
                m_topBar->ccTouchMoved(touch, event);
            }
            if (!m_dragging) return;
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint localStage = screenToStage(touch->getLocation());

            float newBoxX = std::clamp(localStage.x + m_dragOffset.x, 42.f, winSize.width - 42.f);
            float newBoxY = std::clamp(localStage.y + m_dragOffset.y, 44.f, winSize.height - 44.f);

            m_draftCfg.x = newBoxX;
            m_draftCfg.y = newBoxY + 14.f;
            syncVisualPositions();
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            if (m_topBar) {
                m_topBar->ccTouchEnded(touch, event);
            }
            m_dragging = false;
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            if (m_topBar) {
                m_topBar->ccTouchCancelled(touch, event);
            }
            m_dragging = false;
        }

    public:
        static PlacementEditorOverlay* create(GJGameLevel* level, std::function<void()> onSettingsDirty) {
            auto ret = new PlacementEditorOverlay();
            if (ret && ret->init(level, std::move(onSettingsDirty))) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    void launchPlacementEditor(std::function<void()> onSettingsDirty) {
        removeSettingsPopups();

        NextFrameRunner::run([onSettingsDirty = std::move(onSettingsDirty)]() mutable {
            removeSettingsPopups();

            auto scene = CCDirector::sharedDirector()->getRunningScene();
            if (!scene) return;
            if (scene->getChildByID("placement-editor-overlay"_spr)) return;

            auto playLayer = PlayLayer::get();
            GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;

            if (auto overlay = PlacementEditorOverlay::create(level, std::move(onSettingsDirty))) {
                overlay->setID("placement-editor-overlay"_spr);
                scene->addChild(overlay, 999999);
            }
        });
    }

    class ConfigurerButtonSettingV3 : public SettingV3 {
    public:
        static Result<std::shared_ptr<SettingV3>> parse(
            std::string const& key,
            std::string const& modID,
            matjson::Value const& json
        ) {
            auto res = std::make_shared<ConfigurerButtonSettingV3>();
            auto root = checkJson(json, "ConfigurerButtonSettingV3");
            res->init(key, modID, root);
            res->parseNameAndDescription(root);
            root.checkUnknownKeys();
            return root.ok(std::static_pointer_cast<SettingV3>(res));
        }

        bool load(matjson::Value const&) override {
            return true;
        }

        bool save(matjson::Value&) const override {
            commitPendingPlacementToDisk();
            return true;
        }

        bool isDefaultValue() const override {
            return !g_pendingState.hasPending;
        }

        void reset() override {
            g_pendingState.hasPending = false;
        }

        SettingNodeV3* createNode(float width) override;
    };

    class ConfigurerButtonSettingNodeV3 : public SettingNodeV3 {
    protected:
        CCMenuItemSpriteExtra* m_configBtn = nullptr;

        bool init(std::shared_ptr<ConfigurerButtonSettingV3> setting, float width) {
            if (!SettingNodeV3::init(setting, width)) return false;

            auto btnSpr = ButtonSprite::create("Configurer", "goldFont.fnt", "GJ_button_01.png", 0.58f);
            m_configBtn = CCMenuItemExt::createSpriteExtra(btnSpr, [this](CCObject*) {
                launchPlacementEditor([this]() {
                    this->markChanged(nullptr);
                });
            });

            auto menu = this->getButtonMenu();
            menu->addChild(m_configBtn);
            menu->setContentSize({btnSpr->getScaledContentSize().width + 8.f, 32.f});
            m_configBtn->setPosition(menu->getContentSize() / 2.f);
            menu->updateLayout();

            this->updateState(nullptr);
            return true;
        }

        void updateState(CCNode* invoker) override {
            SettingNodeV3::updateState(invoker);
        }

        void onCommit() override {
            commitPendingPlacementToDisk();
            this->updateState(nullptr);
        }

        void onResetToDefault() override {
            g_pendingState.hasPending = false;
            this->updateState(nullptr);
        }

    public:
        bool hasUncommittedChanges() const override {
            return g_pendingState.hasPending;
        }

        bool hasNonDefaultValue() const override {
            return g_pendingState.hasPending;
        }

        static ConfigurerButtonSettingNodeV3* create(
            std::shared_ptr<ConfigurerButtonSettingV3> setting,
            float width
        ) {
            auto ret = new ConfigurerButtonSettingNodeV3();
            if (ret && ret->init(setting, width)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    SettingNodeV3* ConfigurerButtonSettingV3::createNode(float width) {
        return ConfigurerButtonSettingNodeV3::create(
            std::static_pointer_cast<ConfigurerButtonSettingV3>(shared_from_this()),
            width
        );
    }
}

class $modify(CompactPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(this, level, getSavedOrPendingPlacement());
    }
};

$on_mod(Loaded) {
    (void)Mod::get()->registerCustomSettingType(
        "configurer-btn",
        &ConfigurerButtonSettingV3::parse
    );
}

$execute {
    listenForSettingChanges<bool>("afficher-etoiles-lunes", [](bool) {
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(getActivePauseLayer(), level, getSavedOrPendingPlacement());
    });

    listenForSettingChanges<bool>("afficher-mode-type", [](bool) {
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;
        refreshPauseWidget(getActivePauseLayer(), level, getSavedOrPendingPlacement());
    });
}
