#pragma once

#include "Localization.hpp"

#include <array>
#include <string>
#include <vector>

enum class AchievementId : int {
    FirstLove = 0,
    FeverIgnited,
    IceBreaker,
    PortalSniper,
    CurseSavior,
    ComboMaster,
    MiniBossSlayer,
    PerfectChapter,
    StarCollector,
    MalakorVanquished,
    HeartThief,
    DuelChampion,
    Count
};

struct AchievementInfo {
    AchievementId id;
    const char* apiKey;
    const char* titleTr;
    const char* titleEn;
    const char* descTr;
    const char* descEn;
};

const std::array<AchievementInfo, static_cast<std::size_t>(AchievementId::Count)>& allAchievements();

struct GameSettings {
    Language language = Language::Turkish;
    int musicVolume = 55;     // 0..100
    int sfxVolume = 75;       // 0..100
    bool fullscreen = false;
    bool vsync = true;
    bool screenShake = true;
    bool bloomShader = true;
    bool colorblindSymbols = true;
    int selectedSkin = 0;     // 0..3
    bool duelVsBot = false;
};

struct SaveData {
    int highScore = 0;
    int endlessBestLevel = 0;
    std::array<int, 8> chapterStars{};
    std::array<bool, static_cast<std::size_t>(AchievementId::Count)> achievements{};
    GameSettings settings;

    int totalStars() const {
        int s = 0;
        for (int v : chapterStars) s += v;
        return s;
    }

    bool isSkinUnlocked(int skinIdx) const {
        static constexpr int kStarReq[4] = {0, 6, 12, 18};
        if (skinIdx < 0 || skinIdx >= 4) return false;
        return totalStars() >= kStarReq[skinIdx];
    }

    static int skinStarRequirement(int skinIdx) {
        static constexpr int kStarReq[4] = {0, 6, 12, 18};
        return (skinIdx >= 0 && skinIdx < 4) ? kStarReq[skinIdx] : 0;
    }
};

class SaveManager {
public:
    static std::string saveFilePath();
    static bool load(SaveData& out);
    static bool save(const SaveData& data);
};
