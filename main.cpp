#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <algorithm>
#include <cmath>
#include <string>

using namespace geode::prelude;

namespace {
    constexpr const char* SAVED_POS_KEY = "widget-pos";

    CCPoint getDefaultWidgetPos() {
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        return CCPoint{ winSize.width * 0.82f, winSize.height * 0.65f };
    }
}

class $modify(CustomPauseLayer, PauseLayer) {
    struct Fields {
        CCNode* m_container = nullptr;
        CCDrawNode* m_moveBorder = nullptr;
        CCMenu* m_controlsMenu = nullptr;

        CCPoint m_defaultPos = CCPointZero;
        CCPoint m_savedPos = CCPointZero;
        CCPoint m_dragStartPos = CCPointZero;
        CCPoint m_touchStartWorld = CCPointZero;
        bool m_isDragging = false;
    };

    bool init() {
        if (!PauseLayer::init()) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        m_fields->m_defaultPos = getDefaultWidgetPos();
        m_fields->m_savedPos = Mod::get()->getSavedValue<CCPoint>(SAVED_POS_KEY, m_fields->m_defaultPos);

        bool moveEnabled = Mod::get()->getSettingValue<bool>("move-enabled");
        bool showStarsMoons = Mod::get()->getSettingValue<bool>("show-stars-moons");
        bool showPlatOrClassic = Mod::get()->getSettingValue<bool>("show-plat-or-classic");

        // Conteneur principal
        auto container = CCNode::create();
        container->setPosition(m_fields->m_savedPos);
        container->setZOrder(50);
        this->addChild(container);
        m_fields->m_container = container;

        // Recuperation du niveau actuel
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;

        bool isPlatformer = level ? level->isPlatformer() : false;
        int starsOrMoons = level ? level->m_stars.value() : 0;

        // Verification simple d'un rating (adapte selon ta logique de rating si besoin)
        bool hasRating = false;
        if (level) {
            hasRating = (level->m_stars.value() > 0 || level->m_ratingsSum > 0);
        }

        // Contour / aura selon rating (jaune si rated, gris neutre sinon)
        auto auraCircle = CCDrawNode::create();
        ccColor4F auraColor = hasRating
            ? ccc4f(1.0f, 0.85f, 0.1f, 0.45f)
            : ccc4f(0.6f, 0.6f, 0.6f, 0.25f);
        ccColor4F auraBorder = hasRating
            ? ccc4f(1.0f, 0.82f, 0.0f, 0.95f)
            : ccc4f(0.75f, 0.75f, 0.75f, 0.6f);
        auraCircle->drawCircle(CCPointZero, 26.f, auraColor, 2.5f, auraBorder, 32);
        container->addChild(auraCircle, 0);

        // Icone centrale (Demon si demon, sinon icone de difficulte)
        const char* faceSprite = "diffIcon_04_btn_001.png";
        if (level && level->m_demon > 0) {
            switch (level->m_demonDifficulty) {
                case 3: faceSprite = "diffIcon_07_btn_001.png"; break; // Easy Demon
                case 4: faceSprite = "diffIcon_08_btn_001.png"; break; // Medium Demon
                case 5: faceSprite = "diffIcon_09_btn_001.png"; break; // Hard Demon
                case 6: faceSprite = "diffIcon_10_btn_001.png"; break; // Insane Demon
                default: faceSprite = "diffIcon_06_btn_001.png"; break; // Hard Demon par defaut
            }
        } else if (level) {
            int diff = std::clamp(level->m_difficulty, 0, 5);
            const char* diffs[] = {
                "diffIcon_00_btn_001.png",
                "diffIcon_01_btn_001.png",
                "diffIcon_02_btn_001.png",
                "diffIcon_03_btn_001.png",
                "diffIcon_04_btn_001.png",
                "diffIcon_05_btn_001.png"
            };
            faceSprite = diffs[diff];
        }

        if (auto face = CCSprite::createWithSpriteFrameName(faceSprite)) {
            face->setScale(1.15f);
            container->addChild(face, 2);
        }

        float currentY = -36.f;

        // Option 2 : Afficher le nombre d'etoiles / lunes
        if (showStarsMoons) {
            std::string countStr = std::to_string(starsOrMoons);
            auto countLabel = CCLabelBMFont::create(countStr.c_str(), "bigFont.fnt");
            countLabel->setScale(0.55f);
            countLabel->setPosition({ -10.f, currentY });
            container->addChild(countLabel, 3);

            const char* currencySprite = isPlatformer ? "moon_small01_001.png" : "star_small01_001.png";
            if (auto icon = CCSprite::createWithSpriteFrameName(currencySprite)) {
                icon->setScale(1.1f);
                icon->setPosition({ 14.f, currentY });
                container->addChild(icon, 3);
            }
            currentY -= 20.f;
        }

        // Option 3 : Afficher PLAT. ou CLASSIC
        if (showPlatOrClassic) {
            const char* modeText = isPlatformer ? "PLAT." : "CLASSIC";
            auto modeLabel = CCLabelBMFont::create(modeText, "bigFont.fnt");
            modeLabel->setScale(0.55f);
            modeLabel->setPosition({ 0.f, currentY });
            container->addChild(modeLabel, 3);
        }

        // Contour gris visible uniquement quand "Déplacement" est coche
        auto border = CCDrawNode::create();
        float halfW = 46.f;
        float topY = 34.f;
        float botY = currentY - 14.f;
        CCPoint rectVerts[4] = {
            { -halfW, botY },
            {  halfW, botY },
            {  halfW, topY },
            { -halfW, topY }
        };
        border->drawPolygon(
            rectVerts,
            4,
            ccc4f(0.5f, 0.5f, 0.5f, 0.15f),
            1.5f,
            ccc4f(0.75f, 0.75f, 0.75f, 0.95f)
        );
        border->setVisible(moveEnabled);
        container->addChild(border, 10);
        m_fields->m_moveBorder = border;

        // Menu des 3 boutons (OK, Reset bleu, Croix rouge)
        auto menu = CCMenu::create();
        menu->setPosition({ winSize.width * 0.5f, 38.f });
        menu->setZOrder(100);
        menu->setVisible(moveEnabled);
        this->addChild(menu);
        m_fields->m_controlsMenu = menu;

        // 1) Bouton OK (valider la position)
        auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto okBtn = CCMenuItemSpriteExtra::create(
            okSpr,
            this,
            menu_selector(CustomPauseLayer::onConfirmMove)
        );
        okBtn->setPosition({ -70.f, 0.f });
        menu->addChild(okBtn);

        // 2) Bouton bleu (reinitialiser a l'emplacement de base)
        auto resetSpr = CCSprite::createWithSpriteFrameName("GJ_updateBtn_001.png");
        if (!resetSpr) {
            resetSpr = ButtonSprite::create("Reset", "bigFont.fnt", "GJ_button_04.png", 0.7f);
        } else {
            resetSpr->setScale(1.1f);
        }
        auto resetBtn = CCMenuItemSpriteExtra::create(
            resetSpr,
            this,
            menu_selector(CustomPauseLayer::onResetMove)
        );
        resetBtn->setPosition({ 0.f, 0.f });
        menu->addChild(resetBtn);

        // 3) Bouton rouge croix (annuler la modification en cours)
        auto cancelSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        if (!cancelSpr) {
            cancelSpr = ButtonSprite::create("X", "bigFont.fnt", "GJ_button_06.png", 0.7f);
        } else {
            cancelSpr->setScale(0.95f);
        }
        auto cancelBtn = CCMenuItemSpriteExtra::create(
            cancelSpr,
            this,
            menu_selector(CustomPauseLayer::onCancelMove)
        );
        cancelBtn->setPosition({ 70.f, 0.f });
        menu->addChild(cancelBtn);

        this->setTouchEnabled(true);
        return true;
    }

    void onConfirmMove(CCObject*) {
        if (!m_fields->m_container) return;
        m_fields->m_savedPos = m_fields->m_container->getPosition();
        Mod::get()->setSavedValue<CCPoint>(SAVED_POS_KEY, m_fields->m_savedPos);
        Notification::create("Position sauvegardee", NotificationIcon::Success)->show();
    }

    void onResetMove(CCObject*) {
        if (!m_fields->m_container) return;
        m_fields->m_container->setPosition(m_fields->m_defaultPos);
        m_fields->m_savedPos = m_fields->m_defaultPos;
        Mod::get()->setSavedValue<CCPoint>(SAVED_POS_KEY, m_fields->m_defaultPos);
        Notification::create("Position reinitialisee", NotificationIcon::Info)->show();
    }

    void onCancelMove(CCObject*) {
        if (!m_fields->m_container) return;
        m_fields->m_container->setPosition(m_fields->m_savedPos);
        Notification::create("Modification annulee", NotificationIcon::Warning)->show();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        bool moveEnabled = Mod::get()->getSettingValue<bool>("move-enabled");
        if (moveEnabled && m_fields->m_container) {
            CCPoint localPos = m_fields->m_container->convertToNodeSpace(touch->getLocation());
            if (std::abs(localPos.x) <= 50.f && localPos.y >= -65.f && localPos.y <= 40.f) {
                m_fields->m_isDragging = true;
                m_fields->m_touchStartWorld = touch->getLocation();
                m_fields->m_dragStartPos = m_fields->m_container->getPosition();
                return true;
            }
        }
        return PauseLayer::ccTouchBegan(touch, event);
    }

    void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
        if (m_fields->m_isDragging && m_fields->m_container) {
            CCPoint delta = touch->getLocation() - m_fields->m_touchStartWorld;
            CCPoint nextPos = m_fields->m_dragStartPos + delta;

            auto winSize = CCDirector::sharedDirector()->getWinSize();
            nextPos.x = std::clamp(nextPos.x, 45.f, winSize.width - 45.f);
            nextPos.y = std::clamp(nextPos.y, 45.f, winSize.height - 45.f);

            m_fields->m_container->setPosition(nextPos);
            return;
        }
        PauseLayer::ccTouchMoved(touch, event);
    }

    void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
        if (m_fields->m_isDragging) {
            m_fields->m_isDragging = false;
            return;
        }
        PauseLayer::ccTouchEnded(touch, event);
    }

    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {
        m_fields->m_isDragging = false;
        PauseLayer::ccTouchCancelled(touch, event);
    }
};
