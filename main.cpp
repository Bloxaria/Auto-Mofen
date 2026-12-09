#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

#include <algorithm>
#include <string>

using namespace geode::prelude;

namespace {
    std::string getDifficultyLabel(GJGameLevel* level) {
        if (!level) return "N/A";
        if (level->m_demon > 0) {
            switch (level->m_demonDifficulty) {
                case 1: return "EASY DEMON";
                case 2: return "MEDIUM DEMON";
                case 3: return "HARD DEMON";
                case 4: return "INSANE DEMON";
                case 5: return "EXTREME DEMON";
                default: return "DEMON";
            }
        }
        switch (level->m_difficulty) {
            case GJDifficulty::Easy: return "EASY";
            case GJDifficulty::Normal: return "NORMAL";
            case GJDifficulty::Hard: return "HARD";
            case GJDifficulty::Harder: return "HARDER";
            case GJDifficulty::Insane: return "INSANE";
            default: return "NA";
        }
    }

    std::string getLevelTypeLabel(GJGameLevel* level) {
        if (!level) return "NORMAL";
        if (level->isPlatformer()) return "PLATFORMER";
        if (level->m_demon > 0) return "DEMON";
        return "NORMAL";
    }

    int getStarsCount(GJGameLevel* level) {
        if (!level) return 0;
        return std::max(0, static_cast<int>(level->m_stars));
    }
}

class $modify(RightSymPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto playLayer = PlayLayer::get();
        GJGameLevel* level = playLayer ? playLayer->m_level : nullptr;

        std::string diffText = getDifficultyLabel(level);
        std::string typeText = getLevelTypeLabel(level);
        int stars = getStarsCount(level);

        // Conteneur ancré à droite dans PauseLayer en gardant la même hauteur Y
        // que le bloc DIFFICULTY / DEMON / ★ sur la gauche.
        float sameY = winSize.height * 0.46f;
        float rightEdgeMargin = 22.f;

        auto panel = CCNode::create();
        panel->setID("difficulty-stars-right-panel"_spr);
        panel->setAnchorPoint({1.f, 0.5f});
        panel->setPosition({winSize.width - rightEdgeMargin, sameY});

        auto diffTitle = CCLabelBMFont::create("DIFFICULTY", "goldFont.fnt");
        diffTitle->setAnchorPoint({1.f, 0.5f});
        diffTitle->setScale(0.38f);
        diffTitle->setPosition({0.f, 24.f});
        panel->addChild(diffTitle);

        auto diffVal = CCLabelBMFont::create(diffText.c_str(), "bigFont.fnt");
        diffVal->setAnchorPoint({1.f, 0.5f});
        diffVal->setScale(0.42f);
        diffVal->setPosition({0.f, 5.f});
        panel->addChild(diffVal);

        auto typeVal = CCLabelBMFont::create(typeText.c_str(), "bigFont.fnt");
        typeVal->setAnchorPoint({1.f, 0.5f});
        typeVal->setScale(0.34f);
        typeVal->setPosition({0.f, -13.f});
        panel->addChild(typeVal);

        std::string starsStr = fmt::format("* {}", stars);
        auto starsLbl = CCLabelBMFont::create(starsStr.c_str(), "bigFont.fnt");
        starsLbl->setAnchorPoint({1.f, 0.5f});
        starsLbl->setScale(0.4f);
        starsLbl->setPosition({0.f, -31.f});
        panel->addChild(starsLbl);

        // Sécurité pour rester strictement dans les limites horizontales de PauseLayer
        float maxAllowedX = winSize.width - 12.f;
        if (panel->getPositionX() > maxAllowedX) {
            panel->setPositionX(maxAllowedX);
        }

        this->addChild(panel, 25);
    }
};
