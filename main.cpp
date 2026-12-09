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
    };

    enum class ResolvedDifficulty {
        NA = 0,
        Auto = -1,
        Easy = 1,
        Normal = 2,
        Hard = 3,
        Harder = 4,
        Insane = 5,
        Demon = 6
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

    GJGameLevel* resolveCurrentLevel() {
        if (auto playLayer = PlayLayer::get()) {
            if (playLayer->m_level) {
                return playLayer->m_level;
            }
        }
        return nullptr;
    }

    CCSprite* createVerifiedSpriteFrame(char const* name) {
        if (!name || !*name) return nullptr;
        auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        if (!cache) return nullptr;
        auto frame = cache->spriteFrameByName(name);
        if (!frame) return nullptr;
        auto spr = CCSprite::createWithSpriteFrame(frame);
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

    ResolvedDifficulty resolveDifficulty(GJGameLevel* level) {
        if (!level) return ResolvedDifficulty::NA;
        if (level->m_demon > 0) return ResolvedDifficulty::Demon;
        if (level->m_autoLevel) return ResolvedDifficulty::Auto;

        int raw = static_cast<int>(level->m_difficulty);
        if (raw < 0) return ResolvedDifficulty::Auto;
        if (raw >= 6) return ResolvedDifficulty::Demon;

        switch (level->m_difficulty) {
            case GJDifficulty::Easy: return ResolvedDifficulty::Easy;
            case GJDifficulty::Normal: return ResolvedDifficulty::Normal;
            case GJDifficulty::Hard: return ResolvedDifficulty::Hard;
            case GJDifficulty::Harder: return ResolvedDifficulty::Harder;
            case GJDifficulty::Insane: return ResolvedDifficulty::Insane;
            case GJDifficulty::Demon: return ResolvedDifficulty::Demon;
            default: break;
        }

        switch (raw) {
            case 1: return ResolvedDifficulty::Easy;
            case 2: return ResolvedDifficulty::Normal;
            case 3: return ResolvedDifficulty::Hard;
            case 4: return ResolvedDifficulty::Harder;
            case 5: return ResolvedDifficulty::Insane;
            default: return ResolvedDifficulty::NA;
        }
    }

    int resolveDemonDifficulty(GJGameLevel* level) {
        if (!level) return 0;
        int d = level->m_demonDifficulty;
        if (d >= 1 && d <= 5) return d;
        return 0;
    }

    std::string getDifficultyLabel(GJGameLevel* level) {
        ResolvedDifficulty diff = resolveDifficulty(level);
        switch (diff) {
            case ResolvedDifficulty::Demon: {
                switch (resolveDemonDifficulty(level)) {
                    case 1: return "EASY\nDEMON";
                    case 2: return "MEDIUM\nDEMON";
                    case 3: return "HARD\nDEMON";
                    case 4: return "INSANE\nDEMON";
                    case 5: return "EXTREME\nDEMON";
                    default: return "DEMON";
                }
            }
            case ResolvedDifficulty::Auto: return "AUTO";
            case ResolvedDifficulty::Easy: return "EASY";
            case ResolvedDifficulty::Normal: return "NORMAL";
            case ResolvedDifficulty::Hard: return "HARD";
            case ResolvedDifficulty::Harder: return "HARDER";
            case ResolvedDifficulty::Insane: return "INSANE";
            case ResolvedDifficulty::NA:
            default:
                return "N/A";
        }
    }

    CCNode* createDifficultyVisual(GJGameLevel* level) {
        ResolvedDifficulty diff = resolveDifficulty(level);

        if (diff == ResolvedDifficulty::Demon) {
            int demonDiff = resolveDemonDifficulty(level);
            switch (demonDiff) {
                case 1:
                    if (auto s = firstFrame({
                        "diffIcon_demon_easy_btn_001.png",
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
                        "diffIcon_06_btn_001.png",
                        "diffIcon_00_btn_001.png"
                    })) {
                        s->setScale(0.70f);
                        return s;
                    }
                    break;
            }
        }

        if (diff == ResolvedDifficulty::Auto) {
            if (auto s = firstFrame({
                "diffIcon_auto_btn_001.png",
                "diffIcon_00_btn_001.png"
            })) {
                s->setScale(0.70f);
                return s;
            }
        }

        int idx = 0;
        switch (diff) {
            case ResolvedDifficulty::Easy: idx = 1; break;
            case ResolvedDifficulty::Normal: idx = 2; break;
            case ResolvedDifficulty::Hard: idx = 3; break;
            case ResolvedDifficulty::Harder: idx = 4; break;
            case ResolvedDifficulty::Insane: idx = 5; break;
            case ResolvedDifficulty::Demon: idx = 6; break;
            case ResolvedDifficulty::Auto:
            case ResolvedDifficulty::NA:
            default:
                idx = 0;
                break;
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

        bool isPlatformer = level ? level->isPlatformer() : false;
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
        auto block = buildCompactInfoBlock(level, cfg);
        pause->addChild(block, 30);
    }

    class ConfigurePositionOverlay : public CCLayerColor {
    protected:
        GJGameLevel* m_level = nullptr;
        PlacementConfig m_cfg;
        float m_confirmedX = 0.f;
        float m_confirmedY = 0.f;
        float m_currentX = 0.f;
        float m_currentY = 0.f;

        CCNode* m_previewWidget = nullptr;
        CCScale9Sprite* m_box = nullptr;
        CCMenu* m_menu = nullptr;
        bool m_dragging = false;
        CCPoint m_dragOffset = ccp(0.f, 0.f);

        static constexpr float kBoxWidth = 68.f;
        static constexpr float kBoxHeight = 76.f;
        static constexpr float kBoxOffsetY = -12.f;

        CCPoint getBoxCenter() const {
            return ccp(m_currentX, m_currentY + kBoxOffsetY);
        }

        void syncPositions() {
            if (m_previewWidget) {
                m_previewWidget->setPosition({m_currentX, m_currentY});
            }
            CCPoint boxCenter = getBoxCenter();
            if (m_box) {
                m_box->setPosition(boxCenter);
            }
            if (m_menu) {
                float buttonsY = boxCenter.y + (kBoxHeight * 0.5f) + 16.f;
                auto children = m_menu->getChildren();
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

        bool init(GJGameLevel* level, PlacementConfig const& cfg) {
            if (!CCLayerColor::initWithColor({0, 0, 0, 230})) return false;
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

            auto title = CCLabelBMFont::create("CONFIGURATION POSITION", "goldFont.fnt");
            title->setScale(0.45f);
            title->setPosition({winSize.width * 0.5f, winSize.height - 28.f});
            this->addChild(title, 5);

            PlacementConfig drawCfg = m_cfg;
            drawCfg.x = m_currentX;
            drawCfg.y = m_currentY;
            m_previewWidget = buildCompactInfoBlock(m_level, drawCfg);
            this->addChild(m_previewWidget, 3);

            m_box = CCScale9Sprite::create("GJ_square07.png");
            m_box->setContentSize({kBoxWidth, kBoxHeight});
            m_box->setAnchorPoint({0.5f, 0.5f});
            m_box->setColor({155, 155, 155});
            m_box->setOpacity(220);
            m_box->setPosition(getBoxCenter());
            this->addChild(m_box, 2);

            m_menu = CCMenu::create();
            m_menu->setPosition({0.f, 0.f});
            m_menu->setTouchPriority(INT_MIN);
            this->addChild(m_menu, 10);

            CCPoint boxCenter = getBoxCenter();
            float buttonsY = boxCenter.y + (kBoxHeight * 0.5f) + 16.f;

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.42f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                saveConfirmedPosition(m_currentX, m_currentY);
                refreshPauseWidget(getActivePauseLayer(), resolveCurrentLevel(), getPlacementConfig());
                this->removeFromParent();
            });

            auto resetSpr = ButtonSprite::create("R", "goldFont.fnt", "GJ_button_01.png", 0.42f);
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                m_currentX = defaultNativeX(ws);
                m_currentY = defaultNativeY(ws);
                this->syncPositions();
            });

            auto cancelSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.42f);
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                m_currentX = m_confirmedX;
                m_currentY = m_confirmedY;
                this->removeFromParent();
            });

            okBtn->setPosition({boxCenter.x - 34.f, buttonsY});
            resetBtn->setPosition({boxCenter.x, buttonsY});
            cancelBtn->setPosition({boxCenter.x + 34.f, buttonsY});

            m_menu->addChild(okBtn);
            m_menu->addChild(resetBtn);
            m_menu->addChild(cancelBtn);

            return true;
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
            CCLayerColor::onExit();
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            if (m_menu && m_menu->ccTouchBegan(touch, event)) {
                return true;
            }
            if (!m_box) return true;
            CCPoint localPos = this->convertToNodeSpace(touch->getLocation());
            if (m_box->boundingBox().containsPoint(localPos)) {
                m_dragging = true;
                CCPoint boxCenter = getBoxCenter();
                m_dragOffset = ccp(boxCenter.x - localPos.x, boxCenter.y - localPos.y);
            }
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            if (m_menu) {
                m_menu->ccTouchMoved(touch, event);
            }
            if (!m_dragging) return;
            auto winSize = CCDirector::sharedDirector()->getWinSize();
            CCPoint localPos = this->convertToNodeSpace(touch->getLocation());
            float newBoxX = std::clamp(localPos.x + m_dragOffset.x, 38.f, winSize.width - 38.f);
            float newBoxY = std::clamp(localPos.y + m_dragOffset.y, 40.f, winSize.height - 62.f);
            m_currentX = newBoxX;
            m_currentY = newBoxY - kBoxOffsetY;
            syncPositions();
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            if (m_menu) {
                m_menu->ccTouchEnded(touch, event);
            }
            m_dragging = false;
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            if (m_menu) {
                m_menu->ccTouchCancelled(touch, event);
            }
            m_dragging = false;
        }

    public:
        static ConfigurePositionOverlay* create(GJGameLevel* level, PlacementConfig const& cfg) {
            auto ret = new ConfigurePositionOverlay();
            if (ret && ret->init(level, cfg)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    void openConfigurePositionScreen() {
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) return;
        if (scene->getChildByID("configure-position-overlay"_spr)) return;
        auto overlay = ConfigurePositionOverlay::create(resolveCurrentLevel(), getPlacementConfig());
        if (overlay) {
            overlay->setID("configure-position-overlay"_spr);
            scene->addChild(overlay, 9999);
        }
    }

    class ConfigureButtonSettingV3 : public SettingV3 {
    public:
        static Result<std::shared_ptr<SettingV3>> parse(
            std::string const& key,
            std::string const& modID,
            matjson::Value const& json
        ) {
            auto ret = std::make_shared<ConfigureButtonSettingV3>();
            JsonExpectedValue expected(json, key);
            ret->init(key, modID, expected);
            return Ok(std::static_pointer_cast<SettingV3>(ret));
        }

        bool load(matjson::Value const&) override { return true; }
        bool save(matjson::Value&) const override { return true; }
        bool isDefaultValue() const override { return true; }
        void reset() override {}
        SettingNodeV3* createNode(float width) override;
    };

    class ConfigureButtonSettingNodeV3 : public SettingNodeV3 {
    protected:
        ButtonSprite* m_btnSprite = nullptr;
        CCMenuItemSpriteExtra* m_btn = nullptr;

        bool init(std::shared_ptr<ConfigureButtonSettingV3> setting, float width) {
            if (!SettingNodeV3::init(setting, width)) return false;

            m_btnSprite = ButtonSprite::create("Configurer", "goldFont.fnt", "GJ_button_01.png", 0.55f);
            m_btnSprite->setScale(0.68f);

            m_btn = CCMenuItemSpriteExtra::create(
                m_btnSprite,
                this,
                menu_selector(ConfigureButtonSettingNodeV3::onConfigure)
            );

            auto menu = CCMenu::create();
            menu->addChild(m_btn);
            menu->setPosition({width - 55.f, this->getContentHeight() * 0.5f});
            this->addChild(menu);

            return true;
        }

        void onConfigure(CCObject*) {
            openConfigurePositionScreen();
        }

    public:
        static ConfigureButtonSettingNodeV3* create(std::shared_ptr<ConfigureButtonSettingV3> setting, float width) {
            auto ret = new ConfigureButtonSettingNodeV3();
            if (ret && ret->init(setting, width)) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }

        void updateState(CCNode*) override {}
        void onCommit() override {}
        void onResetToDefault() override {}
        bool hasUncommittedChanges() const override { return false; }
        bool hasNonDefaultValue() const override { return false; }
    };

    SettingNodeV3* ConfigureButtonSettingV3::createNode(float width) {
        return ConfigureButtonSettingNodeV3::create(
            std::static_pointer_cast<ConfigureButtonSettingV3>(shared_from_this()),
            width
        );
    }
}

class $modify(CompactPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        refreshPauseWidget(this, resolveCurrentLevel(), getPlacementConfig());
    }
};

$execute {
    (void)Mod::get()->registerCustomSettingType("configure-btn", &ConfigureButtonSettingV3::parse);

    auto refreshCurrentPause = []() {
        refreshPauseWidget(getActivePauseLayer(), resolveCurrentLevel(), getPlacementConfig());
    };

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("afficher-mode-type", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });
}
