#pragma once

#include <string>

// Ready-to-link Steamworks SDK integration layer.
// Compile with -DENABLE_STEAMWORKS=ON and link steam_api64 once you have a Steam AppID.
class SteamBridge {
public:
    bool init() {
#ifdef ENABLE_STEAMWORKS
        // m_active = SteamAPI_Init();
        m_active = false;
#else
        m_active = false;
#endif
        return m_active;
    }

    void shutdown() {
#ifdef ENABLE_STEAMWORKS
        // if (m_active) SteamAPI_Shutdown();
#endif
        m_active = false;
    }

    void runCallbacks() {
#ifdef ENABLE_STEAMWORKS
        // if (m_active) SteamAPI_RunCallbacks();
#endif
    }

    void unlockAchievement(const std::string& apiId) {
        (void)apiId;
#ifdef ENABLE_STEAMWORKS
        // if (m_active && SteamUserStats()) {
        //     SteamUserStats()->SetAchievement(apiId.c_str());
        //     SteamUserStats()->StoreStats();
        // }
#endif
    }

    void submitLeaderboardScore(const std::string& boardName, int score) {
        (void)boardName;
        (void)score;
    }

    bool isActive() const { return m_active; }

private:
    bool m_active = false;
};
