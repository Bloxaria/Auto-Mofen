#include <Geode/Geode.hpp>
#include <Geode/modify/PauseLayer.hpp>

using namespace geode::prelude;

namespace {
    int getDifficultyFrame(GJGameLevel* level) {
        if (!level) {
            return 0;
        }

        if (level->m_autoLevel) {
            return 1; // Auto
        }

        if (level->m_demon.value() != 0) {
            switch (level->m_demonDifficulty) {
                case 3: return 7;  // Easy Demon
                case 4: return 8;  // Medium Demon
                case 5: return 10; // Insane Demon
                case 6: return 11; // Extreme Demon
                default: return 9; // Hard Demon
            }
        }

        switch (static_cast<int>(level->m_difficulty)) {
            case 1: return 2; // Easy
            case 2: return 3; // Normal
            case 3: return 4; // Hard
            case 4: return 5; // Harder
            case 5: return 6; // Insane
            default: return 0; // Unrated
        }
    }

    GJFeatureState getFeatureState(GJGameLevel* level) {
        if (!level) {
            return GJFeatureState::None;
        }

        switch (level->m_isEpic) {
            case 1: return GJFeatureState::Epic;
            case 2: return GJFeatureState::Legendary;
            case 3: return GJFeatureState::Mythic;
            default:
                return level->m_featured > 0
                    ? GJFeatureState::Featured
                    : GJFeatureState::None;
        }
    }
}

class $modify(PauseDifficultyDisplay, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto levelLayer = PlayLayer::get();
        auto level = levelLayer ? levelLayer->m_level : nullptr;
        if (!level || !m_mainLayer) {
            return;
        }

        // Évite d'ajouter le panneau plus d'une fois.
        if (m_mainLayer->getChildByID("pause-level-difficulty"_spr)) {
            return;
        }

        auto panel = CCNode::create();
        panel->setID("pause-level-difficulty"_spr);

        // Position en bas à gauche du menu de pause.
        auto layerSize = m_mainLayer->getContentSize();
        panel->setPosition({42.f, layerSize.height * 0.52f});
        m_mainLayer->addChild(panel, 999);

        auto title = CCLabelBMFont::create("Difficulty", "goldFont.fnt");
        title->setScale(0.38f);
        title->setPosition({0.f, 48.f});
        panel->addChild(title);

        auto face = GJDifficultySprite::create(
            getDifficultyFrame(level),
            GJDifficultyName::Short
        );

        if (face) {
            face->updateFeatureState(getFeatureState(level));
            face->setScale(0.48f);
            face->setPosition({0.f, 12.f});
            panel->addChild(face);
        }

        // Les niveaux RobTop principaux ont des IDs de 1 à 22.
        // On affiche les étoiles seulement pour les niveaux personnalisés.
        int levelID = level->m_levelID.value();
        if (levelID > 22) {
            auto star = CCSprite::createWithSpriteFrameName("star_small01_001.png");
            auto starsLabel = CCLabelBMFont::create(
                fmt::format("{}", level->m_stars.value()).c_str(),
                "goldFont.fnt"
            );

            if (star && starsLabel) {
                star->setScale(0.55f);
                star->setPosition({-8.f, -20.f});
                panel->addChild(star);

                starsLabel->setScale(0.42f);
                starsLabel->setAnchorPoint({0.f, 0.5f});
                starsLabel->setPosition({2.f, -20.f});
                panel->addChild(starsLabel);
            }
        }
    }
};
