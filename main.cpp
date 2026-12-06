#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/PauseLayer.hpp>
#include <Geode/ui/TextInput.hpp>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "ws2_32.lib")
    using SocketHandle = SOCKET;
    static constexpr SocketHandle INVALID_SOCKET_HANDLE = INVALID_SOCKET;
#else
    #include <arpa/inet.h>
    #include <sys/socket.h>
    #include <sys/time.h>
    #include <unistd.h>
    using SocketHandle = int;
    static constexpr SocketHandle INVALID_SOCKET_HANDLE = -1;
#endif

#include <algorithm>
#include <cmath>
#include <string>
#include <thread>

using namespace geode::prelude;

namespace AutoMofenState {
    inline bool enabled = false;
    inline double targetPercent = 50.0;
    inline std::string targetPercentText = "50";
    inline bool triggeredThisAttempt = false;
}

namespace {
    constexpr char const* BRIDGE_HOST = "127.0.0.1";
    constexpr unsigned short BRIDGE_PORT = 27845;

    void closeSocket(SocketHandle sock) {
#ifdef _WIN32
        closesocket(sock);
#else
        close(sock);
#endif
    }

    bool withBridge(std::string const& command, std::string* response = nullptr) {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
#endif

        auto sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock == INVALID_SOCKET_HANDLE) {
#ifdef _WIN32
            WSACleanup();
#endif
            return false;
        }

#ifdef _WIN32
        DWORD timeoutMs = 800;
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char const*>(&timeoutMs), sizeof(timeoutMs));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<char const*>(&timeoutMs), sizeof(timeoutMs));
#else
        timeval timeout{0, 800000};
        setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
        setsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &timeout, sizeof(timeout));
#endif

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_port = htons(BRIDGE_PORT);
        bool ok = inet_pton(AF_INET, BRIDGE_HOST, &address.sin_addr) == 1 &&
            connect(sock, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0;

        if (ok) {
            auto payload = command + "\n";
#ifdef _WIN32
            ok = send(sock, payload.c_str(), static_cast<int>(payload.size()), 0) == static_cast<int>(payload.size());
#else
            ok = send(sock, payload.c_str(), payload.size(), 0) == static_cast<ssize_t>(payload.size());
#endif
            if (ok && response) {
                char buffer[64]{};
#ifdef _WIN32
                int count = recv(sock, buffer, sizeof(buffer) - 1, 0);
#else
                auto count = recv(sock, buffer, sizeof(buffer) - 1, 0);
#endif
                ok = count > 0;
                if (ok) *response = std::string(buffer, static_cast<size_t>(count));
            }
        }

        closeSocket(sock);
#ifdef _WIN32
        WSACleanup();
#endif
        return ok;
    }

    bool bridgeAvailable() {
        std::string response;
        return withBridge("PING", &response) && response.find("READY") != std::string::npos;
    }

    void sendBridgeCommand(char const* command) {
        std::string ownedCommand(command);
        std::thread([ownedCommand = std::move(ownedCommand)] {
            withBridge(ownedCommand);
        }).detach();
    }

    bool parsePercent(std::string text, double& value) {
        if (text.empty()) return false;
        std::replace(text.begin(), text.end(), ',', '.');
        try {
            size_t length = 0;
            value = std::stod(text, &length);
            return length == text.size() && std::isfinite(value);
        } catch (...) {
            return false;
        }
    }

    void showSetupInstructions() {
        constexpr char const* adbCommand = "adb reverse tcp:27845 tcp:27845";
        auto popup = FLAlertLayer::create(
            "Auto Mofen — configuration requise",
            "Le compagnon PC n'est pas joignable. Suis ces étapes :\n\n"
            "1. Installe Python 3 et Android Platform Tools (ADB) sur le PC.\n"
            "2. Dans Discord PC, configure un raccourci global Toggle Deafen : Ctrl gauche + Maj + D.\n"
            "3. Sur la tablette, active Options développeur puis Débogage USB, branche-la au PC et accepte l'autorisation.\n"
            "4. Sur le PC, dans le dossier du mod, lance :\n"
            "python -m pip install pynput\n"
            "python companion/discord_deafen_bridge.py\n"
            "5. Dans un terminal PC, lance la commande ADB à copier ci-dessous.\n"
            "6. Garde Discord et le compagnon ouverts, puis rouvre ce menu.\n\n"
            "Le mod peut vérifier le compagnon, mais ne peut pas vérifier le raccourci Discord. Teste-le avant de jouer.",
            "Copier commande ADB",
            "Fermer",
            [adbCommand](FLAlertLayer*, bool closePressed) {
                if (!closePressed) {
                    clipboard::write(adbCommand);
                    Notification::create("Commande ADB copiée", NotificationIcon::Info)->show();
                }
            }
        );
        if (popup) popup->show();
    }
}

class AutoMofenPopup : public FLAlertLayer {
protected:
    TextInput* m_percentInput = nullptr;
    CCMenuItemToggler* m_toggleSwitch = nullptr;
    CCLabelBMFont* m_stateLabel = nullptr;

    bool init() {
        if (!FLAlertLayer::init(180)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        constexpr float popupWidth = 340.0f;
        constexpr float popupHeight = 230.0f;
        auto center = winSize / 2.0f;

        auto background = CCScale9Sprite::create("GJ_square05.png");
        background->setContentSize({popupWidth, popupHeight});
        background->setPosition(center);
        background->setColor({185, 22, 22});
        m_mainLayer->addChild(background);

        auto panel = CCScale9Sprite::create("square02b_001.png");
        panel->setContentSize({popupWidth - 26.0f, popupHeight - 66.0f});
        panel->setPosition({center.x, center.y - 6.0f});
        panel->setColor({110, 10, 10});
        panel->setOpacity(170);
        m_mainLayer->addChild(panel);

        auto title = CCLabelBMFont::create("Auto Mofen", "goldFont.fnt");
        title->setScale(0.85f);
        title->setPosition({center.x, center.y + popupHeight / 2.0f - 22.0f});
        m_mainLayer->addChild(title);

        m_buttonMenu = CCMenu::create();
        m_buttonMenu->setPosition({0.0f, 0.0f});
        m_mainLayer->addChild(m_buttonMenu);

        auto closeSprite = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        closeSprite->setScale(0.8f);
        auto closeButton = CCMenuItemSpriteExtra::create(
            closeSprite, this, menu_selector(AutoMofenPopup::onClosePopup)
        );
        closeButton->setPosition({center.x - popupWidth / 2.0f + 8.0f, center.y + popupHeight / 2.0f - 8.0f});
        m_buttonMenu->addChild(closeButton);

        auto percentPrompt = CCLabelBMFont::create("Deafen at (%):", "bigFont.fnt");
        percentPrompt->setScale(0.45f);
        percentPrompt->setAnchorPoint({0.0f, 0.5f});
        percentPrompt->setPosition({center.x - 135.0f, center.y + 42.0f});
        m_mainLayer->addChild(percentPrompt);

        m_percentInput = TextInput::create(115.0f, "50", "bigFont.fnt");
        m_percentInput->setFilter("0123456789,");
        m_percentInput->setNumericMode(true);
        m_percentInput->setMaxCharCount(10);
        m_percentInput->setString(AutoMofenState::targetPercentText);
        m_percentInput->setPosition({center.x + 72.0f, center.y + 42.0f});
        m_percentInput->setCallback([](std::string const& text) {
            AutoMofenState::targetPercentText = text;
            double parsed = 50.0;
            if (parsePercent(text, parsed)) {
                AutoMofenState::targetPercent = std::clamp(parsed, 0.0, 100.0);
            }
        });
        m_mainLayer->addChild(m_percentInput);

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
            offSprite, onSprite, this, menu_selector(AutoMofenPopup::onToggleState)
        );
        m_toggleSwitch->toggle(AutoMofenState::enabled);
        m_toggleSwitch->setPosition({center.x + 38.0f, center.y - 4.0f});
        m_buttonMenu->addChild(m_toggleSwitch);

        bool connected = bridgeAvailable();
        m_stateLabel = CCLabelBMFont::create(
            connected ? "PC bridge: READY" : "PC bridge: MISSING", "bigFont.fnt"
        );
        m_stateLabel->setScale(0.36f);
        m_stateLabel->setColor(connected ? ccColor3B{120, 255, 120} : ccColor3B{255, 190, 190});
        m_stateLabel->setPosition({center.x + 91.0f, center.y - 4.0f});
        m_mainLayer->addChild(m_stateLabel);

        auto setupSprite = ButtonSprite::create("Setup / Copy ADB", "goldFont.fnt", "GJ_button_06.png", 0.55f);
        auto setupButton = CCMenuItemSpriteExtra::create(
            setupSprite, this, menu_selector(AutoMofenPopup::onSetup)
        );
        setupButton->setPosition({center.x, center.y - 48.0f});
        m_buttonMenu->addChild(setupButton);

        auto okSprite = ButtonSprite::create("OK", "goldFont.fnt", "GJ_button_06.png", 0.8f);
        auto okButton = CCMenuItemSpriteExtra::create(
            okSprite, this, menu_selector(AutoMofenPopup::onClosePopup)
        );
        okButton->setPosition({center.x, center.y - popupHeight / 2.0f + 22.0f});
        m_buttonMenu->addChild(okButton);

        this->setKeypadEnabled(true);
        this->setTouchEnabled(true);
        return true;
    }

    void onToggleState(CCObject*) {
        bool requested = !AutoMofenState::enabled;
        if (requested && !bridgeAvailable()) {
            AutoMofenState::enabled = false;
            if (m_toggleSwitch) m_toggleSwitch->toggle(false);
            showSetupInstructions();
            return;
        }

        AutoMofenState::enabled = requested;
        AutoMofenState::triggeredThisAttempt = false;
        if (!requested) sendBridgeCommand("DEAFEN_OFF");
    }

    void onSetup(CCObject*) {
        showSetupInstructions();
    }

    void onClosePopup(CCObject*) {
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

class $modify(AutoMofenPauseLayer, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();
        auto size = CCDirector::sharedDirector()->getWinSize();
        auto sprite = ButtonSprite::create("Auto Mofen", "goldFont.fnt", "GJ_button_06.png", 0.65f);
        auto button = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(AutoMofenPauseLayer::onOpenAutoMofen)
        );
        auto menu = CCMenu::create();
        menu->setPosition({size.width - 75.0f, 32.0f});
        menu->addChild(button);
        this->addChild(menu, 10);
    }

    void onOpenAutoMofen(CCObject*) {
        auto popup = AutoMofenPopup::create();
        if (popup) {
            popup->show();
            if (!bridgeAvailable()) showSetupInstructions();
        }
    }
};

class $modify(AutoMofenPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        AutoMofenState::triggeredThisAttempt = false;
        return PlayLayer::init(level, useReplay, dontCreateObjects);
    }

    void resetLevel() {
        sendBridgeCommand("DEAFEN_OFF");
        AutoMofenState::triggeredThisAttempt = false;
        PlayLayer::resetLevel();
    }

    void destroyPlayer(PlayerObject* player, GameObject* cause) {
        PlayLayer::destroyPlayer(player, cause);
        if (player == m_player1) sendBridgeCommand("DEAFEN_OFF");
    }

    void levelComplete() {
        sendBridgeCommand("DEAFEN_OFF");
        PlayLayer::levelComplete();
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!AutoMofenState::enabled || AutoMofenState::triggeredThisAttempt) return;
        if (!m_player1 || m_levelLength <= 0.0f) return;

        double currentX = static_cast<double>(m_player1->getPositionX());
        double length = static_cast<double>(m_levelLength);
        double percent = std::clamp(currentX / length * 100.0, 0.0, 100.0);
        if (percent >= AutoMofenState::targetPercent) {
            AutoMofenState::triggeredThisAttempt = true;
            sendBridgeCommand("DEAFEN_ON");
        }
    }
};
