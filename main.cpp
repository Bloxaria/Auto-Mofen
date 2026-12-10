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

    struct DifficultyChoice {
        std::string title;
        CCNode* iconNode = nullptr;
        CCSprite* flameNode = nullptr;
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

    // Ne cree un sprite que si la frame existe vraiment et a une taille valide (> 1px)
    CCSprite* safeSprite(char const* frameName) {
        if (!frameName || !*frameName) return nullptr;
        auto cache = CCSpriteFrameCache::sharedSpriteFrameCache();
        if (!cache) return nullptr;
        auto frame = cache->spriteFrameByName(frameName);
        if (!frame) return nullptr;
        auto spr = CCSprite::createWithSpriteFrame(frame);
        if (!spr) return nullptr;
        auto sz = spr->getContentSize();
        if (sz.width <= 1.f || sz.height <= 1.f) return nullptr;
        return spr;
    }

    CCSprite* firstExistingSprite(std::initializer_list<char const*> names) {
        for (char const* n : names) {
            if (auto s = safeSprite(n)) return s;
        }
        return nullptr;
    }

    // Question : le niveau a-t-il une flamme / effet de rate special (ex: mythic / epic / etc.) ?
    CCSprite* askFlameIfPresent(GJGameLevel* level) {
        if (!level) return nullptr;
        // On n'instancie une flamme que si une frame existe dans le cache (jamais de texture manquante)
        if (level->m_isEpic > 0) {
            if (auto s = firstExistingSprite({"epicEffect_01.png", "GJ_epicIcon_001.png"})) {
                s->setScale(0.76f);
                return s;
            }
        }
        return nullptr;
    }

    // Arbre de questions principal :
    // 1. Est-ce que le niveau est un Demon ?
    //    - Oui : a-t-il un sous-demon (1..5) ?
    //        * Oui -> toujours preciser le sous-demon ("EASY DEMON", "MEDIUM DEMON", "HARD DEMON", "INSANE DEMON", "EXTREME DEMON")
    //        * Non -> "DEMON"
    //      Puis verifier s'il a une flamme / rate.
    //    - Non : est-il Auto ?
    //        * Oui -> "AUTO"
    //        * Non -> est-il N/A (0) ?
    //            + Oui -> "N/A" (avec flamme si applicable, sinon icone N/A simple)
    //            + Non -> Easy / Normal / Hard / Harder / Insane
    DifficultyChoice evaluateLevelDifficulty(GJGameLevel* level) {
        DifficultyChoice out;
        out.flameNode = askFlameIfPresent(level);

        bool isDemon = false;
        if (level) {
            isDemon = (level->m_demon > 0) || (static_cast<int>(level->m_difficulty) >= 6);
        }

        if (isDemon) {
            int sub = level ? level->m_demonDifficulty : 0;
            if (sub == 1) {
                out.title = "EASY\nDEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_easy_btn_001.png",
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            } else if (sub == 2) {
                out.title = "MEDIUM\nDEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_medium_btn_001.png",
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            } else if (sub == 3) {
                out.title = "HARD\nDEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_hard_btn_001.png",
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            } else if (sub == 4) {
                out.title = "INSANE\nDEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_insane_btn_001.png",
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            } else if (sub == 5) {
                out.title = "EXTREME\nDEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_extreme_btn_001.png",
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            } else {
                // Pas de sous-demon specifie : Demon tout court
                out.title = "DEMON";
                out.iconNode = firstExistingSprite({
                    "diffIcon_demon_btn_001.png",
                    "diffIcon_06_btn_001.png",
                    "diffIcon_00_btn_001.png"
                });
            }

            if (!out.iconNode) out.iconNode = CCNode::create();
            out.iconNode->setScale(0.70f);
            return out;
        }

        // Pas un Demon : est-ce un niveau Auto ?
        int rawDiff = level ? static_cast<int>(level->m_difficulty) : 0;
        bool isAuto = level && (level->m_autoLevel || rawDiff < 0 || level->m_difficulty == GJDifficulty::Auto);
        if (isAuto) {
            out.title = "AUTO";
            out.iconNode = firstExistingSprite({
                "diffIcon_auto_btn_001.png",
                "diffIcon_00_btn_001.png"
            });
            if (!out.iconNode) out.iconNode = CCNode::create();
            out.iconNode->setScale(0.70f);
            return out;
        }

        // Ni Demon ni Auto : verifier Easy / Normal / Hard / Harder / Insane / N/A
        if (rawDiff == 1 || (level && level->m_difficulty == GJDifficulty::Easy)) {
            out.title = "EASY";
            out.iconNode = firstExistingSprite({"diffIcon_01_btn_001.png", "diffIcon_00_btn_001.png"});
        } else if (rawDiff == 2 || (level && level->m_difficulty == GJDifficulty::Normal)) {
            out.title = "NORMAL";
            out.iconNode = firstExistingSprite({"diffIcon_02_btn_001.png", "diffIcon_00_btn_001.png"});
        } else if (rawDiff == 3 || (level && level->m_difficulty == GJDifficulty::Hard)) {
            out.title = "HARD";
            out.iconNode = firstExistingSprite({"diffIcon_03_btn_001.png", "diffIcon_00_btn_001.png"});
        } else if (rawDiff == 4 || (level && level->m_difficulty == GJDifficulty::Harder)) {
            out.title = "HARDER";
            out.iconNode = firstExistingSprite({"diffIcon_04_btn_001.png", "diffIcon_00_btn_001.png"});
        } else if (rawDiff == 5 || (level && level->m_difficulty == GJDifficulty::Insane)) {
            out.title = "INSANE";
            out.iconNode = firstExistingSprite({"diffIcon_05_btn_001.png", "diffIcon_00_btn_001.png"});
        } else {
            // N/A (avec ou sans flamme selon askFlameIfPresent)
            out.title = "N/A";
            out.iconNode = firstExistingSprite({"diffIcon_00_btn_001.png"});
        }

        if (!out.iconNode) out.iconNode = CCNode::create();
        out.iconNode->setScale(0.70f);
        return out;
    }

    CCSprite* createRewardSprite(bool isPlatformer) {
        if (isPlatformer) {
            return firstExistingSprite({"GJ_moonsIcon_001.png", "moon_small01_001.png"});
        }
        return firstExistingSprite({"GJ_starsIcon_001.png", "star_small01_001.png"});
    }

    CCNode* buildCompactInfoBlock(GJGameLevel* level, PlacementConfig const& cfg) {
        auto root = CCNode::create();
        root->setID("compact-level-info"_spr);
        root->setAnchorPoint({0.5f, 0.5f});
        root->setPosition({cfg.x, cfg.y});

        float yCursor = 0.f;
        DifficultyChoice choice = evaluateLevelDifficulty(level);

        auto iconHolder = CCNode::create();
        iconHolder->setPosition({0.f, yCursor});
        if (choice.flameNode) {
            iconHolder->addChild(choice.flameNode, -1);
        }
        if (choice.iconNode) {
            iconHolder->addChild(choice.iconNode, 1);
        }
        root->addChild(iconHolder);

        yCursor -= 22.f;

        if (!choice.title.empty()) {
            auto diffLbl = CCLabelBMFont::create(choice.title.c_str(), "bigFont.fnt");
            diffLbl->setAlignment(kCCTextAlignmentCenter);
            diffLbl->setScale(0.27f);
            diffLbl->setPosition({0.f, yCursor});
            root->addChild(diffLbl);
            yCursor -= (choice.title.find('\n') != std::string::npos) ? 18.f : 11.f;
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
