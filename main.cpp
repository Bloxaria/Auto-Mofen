#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #include <fcntl.h>
    #include <sys/select.h>
#endif

#include <string>
#include <thread>
#include <atomic>
#include <cmath>
#include <cstring>

using namespace geode::prelude;

// ============================================================================
// État global d'Auto Mofen
// ============================================================================
namespace AutoMofenState {
    inline bool enabled = false;
    inline double targetPercent = 50.0;
    inline std::string targetPercentText = "50";
    inline std::string pcIpAddress = "192.168.1.100";
    inline int pcPort = 27845;
    inline bool triggeredThisAttempt = false;
    inline std::atomic<bool> isSendingSignal{false};
}

// ============================================================================
// Envoi du signal Auto Deafen vers le PC via socket TCP
// ============================================================================
static void sendAutoDeafenSignalToPC(double reachedPercent) {
    if (AutoMofenState::isSendingSignal.exchange(true)) {
        return;
    }

    std::string ip = AutoMofenState::pcIpAddress;
    int port = AutoMofenState::pcPort;

    std::thread([ip, port, reachedPercent]() {
#ifdef _WIN32
        WSADATA wsaData;
        if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
            AutoMofenState::isSendingSignal.store(false);
            return;
        }
#endif

        int sock = static_cast<int>(socket(AF_INET, SOCK_STREAM, 0));
        if (sock >= 0) {
            sockaddr_in serverAddr{};
            serverAddr.sin_family = AF_INET;
            serverAddr.sin_port = htons(static_cast<uint16_t>(port));

            if (inet_pton(AF_INET, ip.c_str(), &serverAddr.sin_addr) > 0) {
#ifdef _WIN32
                u_long mode = 1;
                ioctlsocket(sock, FIONBIO, &mode);
#else
                int flags = fcntl(sock, F_GETFL, 0);
                fcntl(sock, F_SETFL, flags | O_NONBLOCK);
#endif

                connect(sock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr));

                fd_set writeSet;
                FD_ZERO(&writeSet);
                FD_SET(sock, &writeSet);

                timeval timeout{};
                timeout.tv_sec = 2;
                timeout.tv_usec = 0;

                if (select(sock + 1, nullptr, &writeSet, nullptr, &timeout) > 0) {
                    int soError = 0;
                    socklen_t len = sizeof(soError);
                    getsockopt(sock, SOL_SOCKET, SO_ERROR, reinterpret_cast<char*>(&soError), &len);

                    if (soError == 0) {
#ifdef _WIN32
                        u_long blockingMode = 0;
                        ioctlsocket(sock, FIONBIO, &blockingMode);
#else
                        int curFlags = fcntl(sock, F_GETFL, 0);
                        fcntl(sock, F_SETFL, curFlags & ~O_NONBLOCK);
#endif
                        std::string payload = "AUTO_DEAFEN_TRIGGER:" + std::to_string(reachedPercent) + "\n";
                        send(sock, payload.c_str(), static_cast<int>(payload.size()), 0);
                    }
                }
            }

#ifdef _WIN32
            closesocket(sock);
            WSACleanup();
#else
            close(sock);
#endif
        } else {
#ifdef _WIN32
            WSACleanup();
#endif
        }

        AutoMofenState::isSendingSignal.store(false);
    }).detach();
}

// ============================================================================
// Popup personnalisé FLAlertLayer : "Auto Mofen" (fond rouge)
// ============================================================================
class AutoMofenPopup : public FLAlertLayer {
protected:
    TextInput* m_percentInput = nullptr;
    CCMenuItemToggler* m_toggleSwitch = nullptr;
    CCLabelBMFont* m_stateLabel = nullptr;

    bool init() {
        if (!FLAlertLayer::init(180)) {
            return false;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        const float popupWidth = 340.0f;
        const float popupHeight = 230.0f;
        const CCPoint center = winSize / 2.0f;

        // Fond principal rouge (CCScale9Sprite)
        auto redBackground = CCScale9Sprite::create("GJ_square05.png");
        redBackground->setContentSize({popupWidth, popupHeight});
        redBackground->setPosition(center);
        redBackground->setColor({185, 22, 22});
        m_mainLayer->addChild(redBackground);

        // Bordure rouge foncé supplémentaire pour un rendu net
        auto innerPanel = CCScale9Sprite::create("square02b_001.png");
        innerPanel->setContentSize({popupWidth - 26.0f, popupHeight - 66.0f});
        innerPanel->setPosition({center.x, center.y - 6.0f});
        innerPanel->setColor({110, 10, 10});
        innerPanel->setOpacity(170);
        m_mainLayer->addChild(innerPanel);

        // Titre "Auto Mofen"
        auto titleLabel = CCLabelBMFont::create("Auto Mofen", "goldFont.fnt");
        titleLabel->setScale(0.85f);
        titleLabel->setPosition({center.x, center.y + popupHeight / 2.0f - 22.0f});
        m_mainLayer->addChild(titleLabel);

        // Menu interactif interne
        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition({0.0f, 0.0f});
        m_mainLayer->addChild(m_buttonMenu);

        // Bouton fermer (croix rouge en haut à gauche)
        auto closeSpr = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSpr->setScale(0.8f);
        auto closeBtn = CCMenuItemSpriteExtra::create(
            closeSpr,
            this,
            menu_selector(AutoMofenPopup::onClosePopup)
        );
        closeBtn->setPosition({
            center.x - popupWidth / 2.0f + 8.0f,
            center.y + popupHeight / 2.0f - 8.0f
        });
        m_buttonMenu->addChild(closeBtn);

        // Ligne 1 : Label + Champ numérique (valeur par défaut "50", décimales supportées)
        auto percentPrompt = CCLabelBMFont::create("Deafen at (%):", "bigFont.fnt");
        percentPrompt->setScale(0.45f);
        percentPrompt->setAnchorPoint({0.0f, 0.5f});
        percentPrompt->setPosition({center.x - 135.0f, center.y + 42.0f});
        m_mainLayer->addChild(percentPrompt);

        m_percentInput = TextInput::create(115.0f, "50", "bigFont.fnt");
        m_percentInput->setCommonFilter(CommonFilter::Float);
        m_percentInput->setMaxCharCount(10);
        m_percentInput->setString(AutoMofenState::targetPercentText);
        m_percentInput->setPosition({center.x + 72.0f, center.y + 42.0f});
        m_percentInput->setCallback([this](std::string const& text) {
            AutoMofenState::targetPercentText = text.empty() ? "50" : text;
            try {
                double parsed = std::stod(AutoMofenState::targetPercentText);
                if (parsed < 0.0) parsed = 0.0;
                if (parsed > 100.0) parsed = 100.0;
                AutoMofenState::targetPercent = parsed;
            } catch (...) {
                AutoMofenState::targetPercent = 50.0;
            }
        });
        m_mainLayer->addChild(m_percentInput);

        // Ligne 2 : Case à cocher (toggle) + indicateur "(off)" / "(on)"
        auto toggleLabel = CCLabelBMFont::create("Auto Deafen:", "bigFont.fnt");
        toggleLabel->setScale(0.45f);
        toggleLabel->setAnchorPoint({0.0f, 0.5f});
        toggleLabel->setPosition({center.x - 135.0f, center.y - 4.0f});
        m_mainLayer->addChild(toggleLabel);

        auto offSprite = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto onSprite = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        offSprite->setScale(0.8f);
        onSprite->setScale(0.8f);

        m_toggleSwitch = CCMenuItemToggler::create(
            offSprite,
            onSprite,
            this,
            menu_selector(AutoMofenPopup::onToggleState)
        );
        m_toggleSwitch->toggle(AutoMofenState::enabled);
        m_toggleSwitch->setPosition({center.x + 38.0f, center.y - 4.0f});
        m_buttonMenu->addChild(m_toggleSwitch);

        m_stateLabel = CCLabelBMFont::create(
            AutoMofenState::enabled ? "(on)" : "(off)",
            "bigFont.fnt"
        );
        m_stateLabel->setScale(0.45f);
        m_stateLabel->setColor(
            AutoMofenState::enabled ? ccColor3B{120, 255, 120} : ccColor3B{255, 190, 190}
        );
        m_stateLabel->setAnchorPoint({0.0f, 0.5f});
        m_stateLabel->setPosition({center.x + 62.0f, center.y - 4.0f});
        m_mainLayer->addChild(m_stateLabel);

        // Ligne 3 : Message obligatoire de connexion PC
        auto pcWarningLabel = CCLabelBMFont::create(
            "Your mobile phone needs to be connected to a PC.",
            "chatFont.fnt"
        );
        pcWarningLabel->setScale(0.62f);
        pcWarningLabel->setColor({255, 235, 150});
        pcWarningLabel->setPosition({center.x, center.y - 48.0f});
        m_mainLayer->addChild(pcWarningLabel);

        // Bouton OK en bas pour sauvegarder et fermer
        auto okSpr = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_06.png", 0.8f);
        auto okBtn = CCMenuItemSpriteExtra::create(
            okSpr,
            this,
            menu_selector(AutoMofenPopup::onClosePopup)
        );
        okBtn->setPosition({center.x, center.y - popupHeight / 2.0f + 22.0f});
        m_buttonMenu->addChild(okBtn);

        this->setKeypadEnabled(true);
        this->setTouchEnabled(true);

        return true;
    }

    void onToggleState(CCObject* sender) {
        AutoMofenState::enabled = !AutoMofenState::enabled;
        if (m_stateLabel) {
            m_stateLabel->setString(AutoMofenState::enabled ? "(on)" : "(off)");
            m_stateLabel->setColor(
                AutoMofenState::enabled ? ccColor3B{120, 255, 120} : ccColor3B{255, 190, 190}
            );
        }
    }

    void onClosePopup(CCObject* sender) {
        this->keyBackClicked();
    }

    void keyBackClicked() override {
        FLAlertLayer::keyBackClicked();
    }

public:
    static AutoMofenPopup* create() {
        auto ret = new AutoMofenPopup();
        if (ret && ret->init()) {
            ret->autorelease();
            return ret;
        }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }
};

// ============================================================================
// Bouton dans le menu Pause pour ouvrir Auto Mofen
// ============================================================================
class $modify(AutoMofenPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

        auto winSize = CCDirector::sharedDirector()->getWinSize();

        auto btnSprite = ButtonSprite::create("Auto Mofen", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        auto openBtn = CCMenuItemSpriteExtra::create(
            btnSprite,
            this,
            menu_selector(AutoMofenPauseLayer::onOpenAutoMofen)
        );

        auto menu = CCMenu::create();
        menu->setPosition({winSize.width - 75.0f, 32.0f});
        menu->addChild(openBtn);
        this->addChild(menu, 10);
    }

    void onOpenAutoMofen(CCObject* sender) {
        if (auto popup = AutoMofenPopup::create()) {
            popup->show();
        }
    }
};

// ============================================================================
// Hook PlayLayer : détection précise du pourcentage décimal (ex: 9.193)
// ============================================================================
class $modify(AutoMofenPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        AutoMofenState::triggeredThisAttempt = false;
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        AutoMofenState::triggeredThisAttempt = false;
        PlayLayer::resetLevel();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);

        if (!AutoMofenState::enabled || AutoMofenState::triggeredThisAttempt) {
            return;
        }

        if (!m_player1 || m_levelLength <= 0.0f) {
            return;
        }

        // Calcul haute précision du pourcentage (supporte 3+ décimales comme 9.193)
        double currentX = static_cast<double>(m_player1->getPositionX());
        double totalLen = static_cast<double>(m_levelLength);
        double exactPercent = (currentX / totalLen) * 100.0;

        if (exactPercent < 0.0) exactPercent = 0.0;
        if (exactPercent > 100.0) exactPercent = 100.0;

        if (exactPercent >= AutoMofenState::targetPercent) {
            AutoMofenState::triggeredThisAttempt = true;
            sendAutoDeafenSignalToPC(exactPercent);
        }
    }
};