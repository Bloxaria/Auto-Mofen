#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <climits>
#include <cmath>
#include <functional>
#include <initializer_list>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr int kModWidgetZOrder = 9999;
    constexpr int kModOverlayZOrder = 10000;
    constexpr int kModPopupZOrder = 10010;

    struct PlacementConfig {
        float x = 0.f;
        float y = 0.f;
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        bool initialized = false;
        bool editModeEnabled = false;
        bool showStarsOrMoons = true;
        bool showModeType = true;
    };

    struct DifficultyChoice {
        CCNode* iconNode = nullptr;
        CCSprite* flameNode = nullptr;
    };

    enum class DragMode {
        None,
        MoveBox,
        HandleTopLeft,
        HandleTop,
        HandleTopRight,
        HandleRight,
        HandleBottomRight,
        HandleBottom,
        HandleBottomLeft,
        HandleLeft
    };

    void refreshPauseWidget(PauseLayer* pause, GJGameLevel* level, PlacementConfig const& cfg);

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

    bool isEditModeSettingEnabled() {
        auto mod = Mod::get();
        if (mod->hasSetting("configurer-position")) {
            return mod->getSettingValue<bool>("configurer-position");
        }
        if (mod->hasSetting("mode-edition")) {
            return mod->getSettingValue<bool>("mode-edition");
        }
        return mod->getSavedValue<bool>("configurer_position_enabled", false);
    }

    PlacementConfig getPlacementConfig() {
        auto mod = Mod::get();
        auto winSize = CCDirector::sharedDirector()->getWinSize();

        PlacementConfig cfg;
        cfg.initialized = mod->getSavedValue<bool>("pos_initialized", false);
        cfg.x = mod->getSavedValue<float>("pos_x", defaultNativeX(winSize));
        cfg.y = mod->getSavedValue<float>("pos_y", defaultNativeY(winSize));

        float legacyScale = mod->getSavedValue<float>("widget_scale", 1.0f);
        cfg.scaleX = std::clamp(mod->getSavedValue<float>("widget_scale_x", legacyScale), 0.35f, 3.0f);
        cfg.scaleY = std::clamp(mod->getSavedValue<float>("widget_scale_y", legacyScale), 0.35f, 3.0f);

        cfg.editModeEnabled = isEditModeSettingEnabled();
        cfg.showStarsOrMoons = readBoolSettingSafe("afficher-etoiles-lunes", true);
        cfg.showModeType = readBoolSettingSafe("afficher-mode-type", true);

        if (!cfg.initialized) {
            cfg.x = defaultNativeX(winSize);
            cfg.y = defaultNativeY(winSize);
        }

        return cfg;
    }

    void saveConfirmedPlacement(float x, float y, float scaleX, float scaleY) {
        auto mod = Mod::get();
        float clampedX = std::clamp(scaleX, 0.35f, 3.0f);
        float clampedY = std::clamp(scaleY, 0.35f, 3.0f);
        mod->setSavedValue("pos_initialized", true);
        mod->setSavedValue("pos_x", x);
        mod->setSavedValue("pos_y", y);
        mod->setSavedValue("widget_scale_x", clampedX);
        mod->setSavedValue("widget_scale_y", clampedY);
        mod->setSavedValue("widget_scale", (clampedX + clampedY) * 0.5f);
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

    // Flamme de rating uniquement s'il y a un rating (Epic / Legendary / Mythic)
    // Plus grande que la difficulte et placee derriere elle
    CCSprite* askFlameIfPresent(GJGameLevel* level) {
        if (!level) return nullptr;

        int epicState = level->m_isEpic;
        if (epicState <= 0) {
            return nullptr;
        }

        CCSprite* flame = nullptr;
        if (epicState >= 3) {
            flame = firstExistingSprite({"GJ_epicCoin3_001.png", "GJ_epicCoin2_001.png", "GJ_epicCoin_001.png"});
        } else if (epicState == 2) {
            flame = firstExistingSprite({"GJ_epicCoin2_001.png", "GJ_epicCoin_001.png"});
        } else {
            flame = firstExistingSprite({"GJ_epicCoin_001.png"});
        }

        if (flame) {
            flame->setScale(0.88f);
        }
        return flame;
    }

    DifficultyChoice evaluateLevelDifficulty(GJGameLevel* level) {
        DifficultyChoice out;
        out.flameNode = askFlameIfPresent(level);

        bool isDemon = false;
        if (level) {
            isDemon = (level->m_demon > 0) || (static_cast<int>(level->m_difficulty) >= 6);
        }

        if (isDemon) {
            int sub = level ? level->m_demonDifficulty : -1;
            if (sub == 3) {
                out.iconNode = firstExistingSprite({"difficulty_07_btn2_001.png", "difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            } else if (sub == 4) {
                out.iconNode = firstExistingSprite({"difficulty_08_btn2_001.png", "difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            } else if (sub == 0) {
                out.iconNode = firstExistingSprite({"difficulty_06_btn2_001.png", "difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            } else if (sub == 5) {
                out.iconNode = firstExistingSprite({"difficulty_09_btn2_001.png", "difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            } else if (sub == 6) {
                out.iconNode = firstExistingSprite({"difficulty_10_btn2_001.png", "difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            } else {
                out.iconNode = firstExistingSprite({"difficulty_06_btn_001.png", "difficulty_00_btn_001.png"});
            }

            if (!out.iconNode) out.iconNode = CCNode::create();
            out.iconNode->setScale(0.62f);
            return out;
        }

        int rawDiff = level ? static_cast<int>(level->m_difficulty) : -1;
        if (rawDiff == -1) {
            // N/A (-1) -> difficulty_00_btn_001.png
            out.iconNode = firstExistingSprite({"difficulty_00_btn_001.png"});
            if (!out.iconNode) out.iconNode = CCNode::create();
            out.iconNode->setScale(0.62f);
            return out;
        }

        // Auto uniquement si explicitement Auto (m_autoLevel), jamais sur N/A (-1)
        bool isAuto = level && level->m_autoLevel;
        if (isAuto) {
            out.iconNode = firstExistingSprite({"difficulty_auto_btn_001.png", "difficulty_00_btn_001.png"});
            if (!out.iconNode) out.iconNode = CCNode::create();
            out.iconNode->setScale(0.62f);
            return out;
        }

        if (rawDiff == 1 || (level && level->m_difficulty == GJDifficulty::Easy)) {
            out.iconNode = firstExistingSprite({"difficulty_01_btn_001.png", "difficulty_00_btn_001.png"});
        } else if (rawDiff == 2 || (level && level->m_difficulty == GJDifficulty::Normal)) {
            out.iconNode = firstExistingSprite({"difficulty_02_btn_001.png", "difficulty_00_btn_001.png"});
        } else if (rawDiff == 3 || (level && level->m_difficulty == GJDifficulty::Hard)) {
            out.iconNode = firstExistingSprite({"difficulty_03_btn_001.png", "difficulty_00_btn_001.png"});
        } else if (rawDiff == 4 || (level && level->m_difficulty == GJDifficulty::Harder)) {
            out.iconNode = firstExistingSprite({"difficulty_04_btn_001.png", "difficulty_00_btn_001.png"});
        } else if (rawDiff == 5 || (level && level->m_difficulty == GJDifficulty::Insane)) {
            out.iconNode = firstExistingSprite({"difficulty_05_btn_001.png", "difficulty_00_btn_001.png"});
        } else {
            // N/A (-1) -> difficulty_00_btn_001.png
            out.iconNode = firstExistingSprite({"difficulty_00_btn_001.png"});
        }

        if (!out.iconNode) out.iconNode = CCNode::create();
        out.iconNode->setScale(0.62f);
        return out;
    }

    CCSprite* createRewardSprite(bool isPlatformer) {
        if (isPlatformer) {
            return firstExistingSprite({"GJ_moonsIcon_001.png", "moon_small01_001.png"});
        }
        return firstExistingSprite({"GJ_starsIcon_001.png", "star_small01_001.png"});
    }

    // Flamme derriere la difficulte (z=0), difficulte devant (z=2), meme X et meme Y ({0.f, 0.f})
    CCNode* buildCompactInfoBlock(GJGameLevel* level, PlacementConfig const& cfg) {
        auto root = CCNode::create();
        root->setID("compact-level-info"_spr);
        root->setAnchorPoint({0.5f, 0.5f});
        root->setPosition({cfg.x, cfg.y});
        root->setScaleX(cfg.scaleX);
        root->setScaleY(cfg.scaleY);

        float yCursor = 0.f;
        DifficultyChoice choice = evaluateLevelDifficulty(level);

        if (choice.flameNode) {
            choice.flameNode->setPosition({0.f, 0.f});
            root->addChild(choice.flameNode, 0);
        }

        if (choice.iconNode) {
            choice.iconNode->setPosition({0.f, 0.f});
            root->addChild(choice.iconNode, 2);
        }

        float diffHeight = 32.f;
        if (choice.iconNode) {
            auto sz = choice.iconNode->getContentSize();
            float scaledH = sz.height * choice.iconNode->getScaleY();
            if (scaledH > 1.f) {
                diffHeight = scaledH;
            }
        }
        float flameExtraBottom = 0.f;
        if (choice.flameNode) {
            auto fSz = choice.flameNode->getContentSize();
            float fH = fSz.height * choice.flameNode->getScaleY();
            if (fH > diffHeight) {
                flameExtraBottom = (fH - diffHeight) * 0.35f;
            }
        }
        yCursor -= (diffHeight * 0.5f) + flameExtraBottom + 8.f;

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

    // Pop-up du bouton R : cases cochees de base ("Reset la position" et "Reset la taille") + <OK> <Annuler>
    class ResetOptionsPopup : public CCLayer {
    protected:
        bool m_resetPos = true;
        bool m_resetSize = true;
        CCMenuItemToggler* m_posToggle = nullptr;
        CCMenuItemToggler* m_sizeToggle = nullptr;
        std::function<void(bool resetPos, bool resetSize)> m_onConfirm;

        bool init(std::function<void(bool, bool)> onConfirm) {
            if (!CCLayer::init()) return false;
            m_onConfirm = std::move(onConfirm);

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            auto panel = CCScale9Sprite::create("GJ_square01.png");
            panel->setContentSize({230.f, 126.f});
            panel->setAnchorPoint({0.5f, 0.5f});
            panel->setPosition({winSize.width * 0.5f, winSize.height * 0.5f});
            this->addChild(panel, 1);

            auto title = CCLabelBMFont::create("RESET", "goldFont.fnt");
            title->setScale(0.45f);
            title->setPosition({winSize.width * 0.5f, winSize.height * 0.5f + 44.f});
            this->addChild(title, 2);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            menu->setTouchPriority(INT_MIN);
            this->addChild(menu, 5);

            m_posToggle = CCMenuItemToggler::createWithStandardSprites(
                this,
                menu_selector(ResetOptionsPopup::onTogglePos),
                0.7f
            );
            m_posToggle->toggle(m_resetPos);
            m_posToggle->setPosition({winSize.width * 0.5f - 78.f, winSize.height * 0.5f + 15.f});
            menu->addChild(m_posToggle);

            auto posLbl = CCLabelBMFont::create("Reset la position", "bigFont.fnt");
            posLbl->setAnchorPoint({0.f, 0.5f});
            posLbl->setScale(0.32f);
            posLbl->setPosition({winSize.width * 0.5f - 58.f, winSize.height * 0.5f + 15.f});
            this->addChild(posLbl, 2);

            m_sizeToggle = CCMenuItemToggler::createWithStandardSprites(
                this,
                menu_selector(ResetOptionsPopup::onToggleSize),
                0.7f
            );
            m_sizeToggle->toggle(m_resetSize);
            m_sizeToggle->setPosition({winSize.width * 0.5f - 78.f, winSize.height * 0.5f - 10.f});
            menu->addChild(m_sizeToggle);

            auto sizeLbl = CCLabelBMFont::create("Reset la taille", "bigFont.fnt");
            sizeLbl->setAnchorPoint({0.f, 0.5f});
            sizeLbl->setScale(0.32f);
            sizeLbl->setPosition({winSize.width * 0.5f - 58.f, winSize.height * 0.5f - 10.f});
            this->addChild(sizeLbl, 2);

            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.40f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                if (m_onConfirm) {
                    m_onConfirm(m_resetPos, m_resetSize);
                }
                this->removeFromParent();
            });
            okBtn->setPosition({winSize.width * 0.5f - 46.f, winSize.height * 0.5f - 40.f});
            menu->addChild(okBtn);

            auto cancelSpr = ButtonSprite::create("Annuler", "goldFont.fnt", "GJ_button_06.png", 0.38f);
            auto cancelBtn = CCMenuItemExt::createSpriteExtra(cancelSpr, [this](CCObject*) {
                this->removeFromParent();
            });
            cancelBtn->setPosition({winSize.width * 0.5f + 46.f, winSize.height * 0.5f - 40.f});
            menu->addChild(cancelBtn);

            return true;
        }

        void onTogglePos(CCObject*) {
            m_resetPos = !m_resetPos;
        }

        void onToggleSize(CCObject*) {
            m_resetSize = !m_resetSize;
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

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        if (menu->ccTouchBegan(touch, event)) return true;
                    }
                }
            }
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchMoved(touch, event);
                    }
                }
            }
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchEnded(touch, event);
                    }
                }
            }
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchCancelled(touch, event);
                    }
                }
            }
        }

    public:
        static ResetOptionsPopup* create(std::function<void(bool, bool)> onConfirm) {
            auto ret = new ResetOptionsPopup();
            if (ret && ret->init(std::move(onConfirm))) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    // Pop-up du bouton X : demande confirmation pour revenir au dernier enregistrement (OK)
    class ConfirmRevertPopup : public CCLayer {
    protected:
        std::function<void()> m_onYes;

        bool init(std::function<void()> onYes) {
            if (!CCLayer::init()) return false;
            m_onYes = std::move(onYes);

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            auto panel = CCScale9Sprite::create("GJ_square01.png");
            panel->setContentSize({260.f, 118.f});
            panel->setAnchorPoint({0.5f, 0.5f});
            panel->setPosition({winSize.width * 0.5f, winSize.height * 0.5f});
            this->addChild(panel, 1);

            auto line1 = CCLabelBMFont::create("Etes vous sur de vouloir reset les modification,", "bigFont.fnt");
            line1->setScale(0.24f);
            line1->setPosition({winSize.width * 0.5f, winSize.height * 0.5f + 32.f});
            this->addChild(line1, 2);

            auto line2 = CCLabelBMFont::create("Cela va remettre la meme taille et la meme position qu'a la configuration actuel", "bigFont.fnt");
            line2->setScale(0.20f);
            line2->setPosition({winSize.width * 0.5f, winSize.height * 0.5f + 10.f});
            this->addChild(line2, 2);

            auto menu = CCMenu::create();
            menu->setPosition({0.f, 0.f});
            menu->setTouchPriority(INT_MIN);
            this->addChild(menu, 5);

            auto yesSpr = ButtonSprite::create("Oui", "goldFont.fnt", "GJ_button_01.png", 0.38f);
            auto yesBtn = CCMenuItemExt::createSpriteExtra(yesSpr, [this](CCObject*) {
                if (m_onYes) {
                    m_onYes();
                }
                this->removeFromParent();
            });
            yesBtn->setPosition({winSize.width * 0.5f - 46.f, winSize.height * 0.5f - 28.f});
            menu->addChild(yesBtn);

            auto noSpr = ButtonSprite::create("Non", "goldFont.fnt", "GJ_button_06.png", 0.38f);
            auto noBtn = CCMenuItemExt::createSpriteExtra(noSpr, [this](CCObject*) {
                this->removeFromParent();
            });
            noBtn->setPosition({winSize.width * 0.5f + 46.f, winSize.height * 0.5f - 28.f});
            menu->addChild(noBtn);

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
            CCLayer::onExit();
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        if (menu->ccTouchBegan(touch, event)) return true;
                    }
                }
            }
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchMoved(touch, event);
                    }
                }
            }
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchEnded(touch, event);
                    }
                }
            }
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            auto children = this->getChildren();
            if (children) {
                for (unsigned int i = 0; i < children->count(); ++i) {
                    if (auto menu = dynamic_cast<CCMenu*>(children->objectAtIndex(i))) {
                        menu->ccTouchCancelled(touch, event);
                    }
                }
            }
        }

    public:
        static ConfirmRevertPopup* create(std::function<void()> onYes) {
            auto ret = new ConfirmRevertPopup();
            if (ret && ret->init(std::move(onYes))) {
                ret->autorelease();
                return ret;
            }
            CC_SAFE_DELETE(ret);
            return nullptr;
        }
    };

    class ConfigurePositionOverlay : public CCLayer {
    protected:
        GJGameLevel* m_level = nullptr;
        PlacementConfig m_cfg;

        float m_savedX = 0.f;
        float m_savedY = 0.f;
        float m_savedScaleX = 1.0f;
        float m_savedScaleY = 1.0f;

        float m_currentX = 0.f;
        float m_currentY = 0.f;
        float m_currentScaleX = 1.0f;
        float m_currentScaleY = 1.0f;

        CCNode* m_previewWidget = nullptr;
        CCScale9Sprite* m_box = nullptr;
        CCLayerColor* m_handles[8] = {nullptr};
        CCMenu* m_menu = nullptr;

        DragMode m_dragMode = DragMode::None;
        CCPoint m_dragOffset = ccp(0.f, 0.f);
        float m_anchorX = 0.f;
        float m_anchorY = 0.f;
        float m_startSpanX = 68.f;
        float m_startSpanY = 86.f;
        float m_startScaleX = 1.0f;
        float m_startScaleY = 1.0f;

        static constexpr float kBaseBoxWidth = 68.f;
        static constexpr float kBaseBoxHeight = 86.f;
        static constexpr float kBaseBoxOffsetY = -14.f;
        static constexpr float kHandleSize = 8.f;

        float currentBoxWidth() const {
            return kBaseBoxWidth * m_currentScaleX;
        }

        float currentBoxHeight() const {
            return kBaseBoxHeight * m_currentScaleY;
        }

        CCPoint getBoxCenter() const {
            return ccp(m_currentX, m_currentY + (kBaseBoxOffsetY * m_currentScaleY));
        }

        void setBoxCenter(float cx, float cy) {
            m_currentX = cx;
            m_currentY = cy - (kBaseBoxOffsetY * m_currentScaleY);
        }

        void getHandlePositions(CCPoint outPts[8]) const {
            CCPoint c = getBoxCenter();
            float hw = currentBoxWidth() * 0.5f;
            float hh = currentBoxHeight() * 0.5f;

            outPts[0] = ccp(c.x - hw, c.y + hh);
            outPts[1] = ccp(c.x,      c.y + hh);
            outPts[2] = ccp(c.x + hw, c.y + hh);
            outPts[3] = ccp(c.x + hw, c.y);
            outPts[4] = ccp(c.x + hw, c.y - hh);
            outPts[5] = ccp(c.x,      c.y - hh);
            outPts[6] = ccp(c.x - hw, c.y - hh);
            outPts[7] = ccp(c.x - hw, c.y);
        }

        DragMode handleIndexToDragMode(int idx) const {
            switch (idx) {
                case 0: return DragMode::HandleTopLeft;
                case 1: return DragMode::HandleTop;
                case 2: return DragMode::HandleTopRight;
                case 3: return DragMode::HandleRight;
                case 4: return DragMode::HandleBottomRight;
                case 5: return DragMode::HandleBottom;
                case 6: return DragMode::HandleBottomLeft;
                case 7: return DragMode::HandleLeft;
                default: return DragMode::None;
            }
        }

        void rebuildPreviewWidget() {
            if (m_previewWidget) {
                m_previewWidget->removeFromParent();
                m_previewWidget = nullptr;
            }
            PlacementConfig drawCfg = m_cfg;
            drawCfg.x = m_currentX;
            drawCfg.y = m_currentY;
            drawCfg.scaleX = m_currentScaleX;
            drawCfg.scaleY = m_currentScaleY;
            m_previewWidget = buildCompactInfoBlock(m_level, drawCfg);
            this->addChild(m_previewWidget, 3);
        }

        void syncPositions() {
            if (m_previewWidget) {
                m_previewWidget->setPosition({m_currentX, m_currentY});
                m_previewWidget->setScaleX(m_currentScaleX);
                m_previewWidget->setScaleY(m_currentScaleY);
            }

            CCPoint boxCenter = getBoxCenter();
            float bw = currentBoxWidth();
            float bh = currentBoxHeight();

            if (m_box) {
                m_box->setContentSize({bw, bh});
                m_box->setPosition(boxCenter);
            }

            CCPoint pts[8];
            getHandlePositions(pts);
            for (int i = 0; i < 8; ++i) {
                if (m_handles[i]) {
                    m_handles[i]->setPosition({
                        pts[i].x - (kHandleSize * 0.5f),
                        pts[i].y - (kHandleSize * 0.5f)
                    });
                }
            }

            if (m_menu) {
                float buttonsY = boxCenter.y + (bh * 0.5f) + 18.f;
                auto children = m_menu->getChildren();
                if (children && children->count() >= 3) {
                    if (auto b0 = static_cast<CCNode*>(children->objectAtIndex(0))) {
                        b0->setPosition({boxCenter.x - 36.f, buttonsY});
                    }
                    if (auto b1 = static_cast<CCNode*>(children->objectAtIndex(1))) {
                        b1->setPosition({boxCenter.x, buttonsY});
                    }
                    if (auto b2 = static_cast<CCNode*>(children->objectAtIndex(2))) {
                        b2->setPosition({boxCenter.x + 36.f, buttonsY});
                    }
                }
            }
        }

        // Bouton R : reinitialise position et/ou taille selon les cases cochees (sans toucher au dernier enregistrement tant que OK n'est pas clique)
        void openResetPopup() {
            if (this->getChildByID("reset-options-popup"_spr)) return;
            auto popup = ResetOptionsPopup::create([this](bool resetPos, bool resetSize) {
                auto ws = CCDirector::sharedDirector()->getWinSize();
                if (resetPos) {
                    m_currentX = defaultNativeX(ws);
                    m_currentY = defaultNativeY(ws);
                }
                if (resetSize) {
                    m_currentScaleX = 1.0f;
                    m_currentScaleY = 1.0f;
                }
                this->syncPositions();
            });
            if (popup) {
                popup->setID("reset-options-popup"_spr);
                this->addChild(popup, kModPopupZOrder);
            }
        }

        // Bouton X : remet la position et la taille au dernier enregistrement (OK) apres confirmation Oui / Non
        void openConfirmRevertPopup() {
            if (this->getChildByID("confirm-revert-popup"_spr)) return;
            auto popup = ConfirmRevertPopup::create([this]() {
                m_currentX = m_savedX;
                m_currentY = m_savedY;
                m_currentScaleX = m_savedScaleX;
                m_currentScaleY = m_savedScaleY;
                this->syncPositions();
            });
            if (popup) {
                popup->setID("confirm-revert-popup"_spr);
                this->addChild(popup, kModPopupZOrder);
            }
        }

        bool init(GJGameLevel* level, PlacementConfig const& cfg) {
            if (!CCLayer::init()) return false;
            m_level = level;
            m_cfg = cfg;

            m_savedX = cfg.x;
            m_savedY = cfg.y;
            m_savedScaleX = cfg.scaleX;
            m_savedScaleY = cfg.scaleY;

            m_currentX = cfg.x;
            m_currentY = cfg.y;
            m_currentScaleX = cfg.scaleX;
            m_currentScaleY = cfg.scaleY;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            this->setContentSize(winSize);
            this->setTouchEnabled(true);
            this->setTouchMode(kCCTouchesOneByOne);

            rebuildPreviewWidget();

            m_box = CCScale9Sprite::create("GJ_square07.png");
            m_box->setContentSize({currentBoxWidth(), currentBoxHeight()});
            m_box->setAnchorPoint({0.5f, 0.5f});
            m_box->setColor({155, 155, 155});
            m_box->setOpacity(160);
            m_box->setPosition(getBoxCenter());
            this->addChild(m_box, 2);

            for (int i = 0; i < 8; ++i) {
                auto h = CCLayerColor::create({255, 255, 255, 255}, kHandleSize, kHandleSize);
                this->addChild(h, 6);
                m_handles[i] = h;
            }

            m_menu = CCMenu::create();
            m_menu->setPosition({0.f, 0.f});
            m_menu->setTouchPriority(INT_MIN + 2);
            this->addChild(m_menu, 10);

            // Bouton OK (gauche) : confirme et sauvegarde la position + taille, puis ferme l'overlay
            auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.34f);
            auto okBtn = CCMenuItemExt::createSpriteExtra(okSpr, [this](CCObject*) {
                saveConfirmedPlacement(m_currentX, m_currentY, m_currentScaleX, m_currentScaleY);
                auto pause = getActivePauseLayer();
                this->removeFromParent();
                if (pause) {
                    PlacementConfig updated = getPlacementConfig();
                    updated.editModeEnabled = false;
                    refreshPauseWidget(pause, m_level, updated);
                }
            });
            m_menu->addChild(okBtn);

            // Bouton R (milieu) : ouvre la fenetre de reset position / taille
            auto resetSpr = ButtonSprite::create("R", "goldFont.fnt", "GJ_button_04.png", 0.34f);
            auto resetBtn = CCMenuItemExt::createSpriteExtra(resetSpr, [this](CCObject*) {
                this->openResetPopup();
            });
            m_menu->addChild(resetBtn);

            // Bouton X (droite) : demande confirmation pour revenir au dernier enregistrement
            auto revertSpr = ButtonSprite::create("X", "goldFont.fnt", "GJ_button_06.png", 0.34f);
            auto revertBtn = CCMenuItemExt::createSpriteExtra(revertSpr, [this](CCObject*) {
                this->openConfirmRevertPopup();
            });
            m_menu->addChild(revertBtn);

            syncPositions();
            return true;
        }

        void registerWithTouchDispatcher() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->addTargetedDelegate(
                this,
                INT_MIN + 3,
                true
            );
        }

        void onExit() override {
            CCDirector::sharedDirector()->getTouchDispatcher()->removeDelegate(this);
            CCLayer::onExit();
        }

        bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
            if (this->getChildByID("reset-options-popup"_spr) || this->getChildByID("confirm-revert-popup"_spr)) {
                return true;
            }

            if (m_menu && m_menu->ccTouchBegan(touch, event)) {
                m_dragMode = DragMode::None;
                return true;
            }

            CCPoint pt = this->convertTouchToNodeSpace(touch);

            CCPoint handlePts[8];
            getHandlePositions(handlePts);
            float hitRadius = 11.f;
            for (int i = 0; i < 8; ++i) {
                if (std::fabs(pt.x - handlePts[i].x) <= hitRadius &&
                    std::fabs(pt.y - handlePts[i].y) <= hitRadius) {
                    m_dragMode = handleIndexToDragMode(i);
                    m_startScaleX = m_currentScaleX;
                    m_startScaleY = m_currentScaleY;

                    CCPoint c = getBoxCenter();
                    float hw = currentBoxWidth() * 0.5f;
                    float hh = currentBoxHeight() * 0.5f;

                    switch (m_dragMode) {
                        case DragMode::HandleTopLeft:
                            m_anchorX = c.x + hw;
                            m_anchorY = c.y - hh;
                            m_startSpanX = std::max(10.f, m_anchorX - pt.x);
                            m_startSpanY = std::max(10.f, pt.y - m_anchorY);
                            break;
                        case DragMode::HandleTop:
                            m_anchorX = c.x;
                            m_anchorY = c.y - hh;
                            m_startSpanX = currentBoxWidth();
                            m_startSpanY = std::max(10.f, pt.y - m_anchorY);
                            break;
                        case DragMode::HandleTopRight:
                            m_anchorX = c.x - hw;
                            m_anchorY = c.y - hh;
                            m_startSpanX = std::max(10.f, pt.x - m_anchorX);
                            m_startSpanY = std::max(10.f, pt.y - m_anchorY);
                            break;
                        case DragMode::HandleRight:
                            m_anchorX = c.x - hw;
                            m_anchorY = c.y;
                            m_startSpanX = std::max(10.f, pt.x - m_anchorX);
                            m_startSpanY = currentBoxHeight();
                            break;
                        case DragMode::HandleBottomRight:
                            m_anchorX = c.x - hw;
                            m_anchorY = c.y + hh;
                            m_startSpanX = std::max(10.f, pt.x - m_anchorX);
                            m_startSpanY = std::max(10.f, m_anchorY - pt.y);
                            break;
                        case DragMode::HandleBottom:
                            m_anchorX = c.x;
                            m_anchorY = c.y + hh;
                            m_startSpanX = currentBoxWidth();
                            m_startSpanY = std::max(10.f, m_anchorY - pt.y);
                            break;
                        case DragMode::HandleBottomLeft:
                            m_anchorX = c.x + hw;
                            m_anchorY = c.y + hh;
                            m_startSpanX = std::max(10.f, m_anchorX - pt.x);
                            m_startSpanY = std::max(10.f, m_anchorY - pt.y);
                            break;
                        case DragMode::HandleLeft:
                            m_anchorX = c.x + hw;
                            m_anchorY = c.y;
                            m_startSpanX = std::max(10.f, m_anchorX - pt.x);
                            m_startSpanY = currentBoxHeight();
                            break;
                        default:
                            break;
                    }
                    return true;
                }
            }

            CCPoint c = getBoxCenter();
            float hw = currentBoxWidth() * 0.5f;
            float hh = currentBoxHeight() * 0.5f;
            if (pt.x >= c.x - hw && pt.x <= c.x + hw &&
                pt.y >= c.y - hh && pt.y <= c.y + hh) {
                m_dragMode = DragMode::MoveBox;
                m_dragOffset = ccp(c.x - pt.x, c.y - pt.y);
                return true;
            }

            m_dragMode = DragMode::None;
            return true;
        }

        void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
            if (this->getChildByID("reset-options-popup"_spr) || this->getChildByID("confirm-revert-popup"_spr)) {
                return;
            }

            if (m_menu) {
                m_menu->ccTouchMoved(touch, event);
            }

            if (m_dragMode == DragMode::None) return;

            CCPoint pt = this->convertTouchToNodeSpace(touch);

            if (m_dragMode == DragMode::MoveBox) {
                setBoxCenter(pt.x + m_dragOffset.x, pt.y + m_dragOffset.y);
                syncPositions();
                return;
            }

            float newW = currentBoxWidth();
            float newH = currentBoxHeight();
            float newCenterX = getBoxCenter().x;
            float newCenterY = getBoxCenter().y;

            switch (m_dragMode) {
                case DragMode::HandleTopLeft: {
                    float spanX = std::max(10.f, m_anchorX - pt.x);
                    float spanY = std::max(10.f, pt.y - m_anchorY);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newH = currentBoxHeight();
                    newCenterX = m_anchorX - (newW * 0.5f);
                    newCenterY = m_anchorY + (newH * 0.5f);
                    break;
                }
                case DragMode::HandleTop: {
                    float spanY = std::max(10.f, pt.y - m_anchorY);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newH = currentBoxHeight();
                    newCenterY = m_anchorY + (newH * 0.5f);
                    break;
                }
                case DragMode::HandleTopRight: {
                    float spanX = std::max(10.f, pt.x - m_anchorX);
                    float spanY = std::max(10.f, pt.y - m_anchorY);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newH = currentBoxHeight();
                    newCenterX = m_anchorX + (newW * 0.5f);
                    newCenterY = m_anchorY + (newH * 0.5f);
                    break;
                }
                case DragMode::HandleRight: {
                    float spanX = std::max(10.f, pt.x - m_anchorX);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newCenterX = m_anchorX + (newW * 0.5f);
                    break;
                }
                case DragMode::HandleBottomRight: {
                    float spanX = std::max(10.f, pt.x - m_anchorX);
                    float spanY = std::max(10.f, m_anchorY - pt.y);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newH = currentBoxHeight();
                    newCenterX = m_anchorX + (newW * 0.5f);
                    newCenterY = m_anchorY - (newH * 0.5f);
                    break;
                }
                case DragMode::HandleBottom: {
                    float spanY = std::max(10.f, m_anchorY - pt.y);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newH = currentBoxHeight();
                    newCenterY = m_anchorY - (newH * 0.5f);
                    break;
                }
                case DragMode::HandleBottomLeft: {
                    float spanX = std::max(10.f, m_anchorX - pt.x);
                    float spanY = std::max(10.f, m_anchorY - pt.y);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    m_currentScaleY = std::clamp(m_startScaleY * (spanY / m_startSpanY), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newH = currentBoxHeight();
                    newCenterX = m_anchorX - (newW * 0.5f);
                    newCenterY = m_anchorY - (newH * 0.5f);
                    break;
                }
                case DragMode::HandleLeft: {
                    float spanX = std::max(10.f, m_anchorX - pt.x);
                    m_currentScaleX = std::clamp(m_startScaleX * (spanX / m_startSpanX), 0.35f, 3.0f);
                    newW = currentBoxWidth();
                    newCenterX = m_anchorX - (newW * 0.5f);
                    break;
                }
                default:
                    break;
            }

            setBoxCenter(newCenterX, newCenterY);
            syncPositions();
        }

        void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
            if (m_menu) {
                m_menu->ccTouchEnded(touch, event);
            }
            m_dragMode = DragMode::None;
        }

        void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
            if (m_menu) {
                m_menu->ccTouchCancelled(touch, event);
            }
            m_dragMode = DragMode::None;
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

    void refreshPauseWidget(PauseLayer* pause, GJGameLevel* level, PlacementConfig const& cfg) {
        if (!pause) return;

        if (auto existingBlock = pause->getChildByID("compact-level-info"_spr)) {
            existingBlock->removeFromParent();
        }
        if (auto existingOverlay = pause->getChildByID("configure-position-overlay"_spr)) {
            existingOverlay->removeFromParent();
        }

        if (cfg.editModeEnabled) {
            auto overlay = ConfigurePositionOverlay::create(level, cfg);
            if (overlay) {
                overlay->setID("configure-position-overlay"_spr);
                pause->addChild(overlay, kModOverlayZOrder);
            }
        } else {
            auto block = buildCompactInfoBlock(level, cfg);
            pause->addChild(block, kModWidgetZOrder);
        }
    }
}

class $modify(CompactPauseHook, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        refreshPauseWidget(this, resolveCurrentLevel(), getPlacementConfig());
    }
};

$execute {
    auto refreshCurrentPause = []() {
        refreshPauseWidget(getActivePauseLayer(), resolveCurrentLevel(), getPlacementConfig());
    };

    listenForSettingChanges<bool>("afficher-etoiles-lunes", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("afficher-mode-type", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("configurer-position", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });

    listenForSettingChanges<bool>("mode-edition", [refreshCurrentPause](bool) {
        refreshCurrentPause();
    });
}
