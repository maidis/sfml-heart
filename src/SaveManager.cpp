#include "SaveManager.hpp"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>

const std::array<AchievementInfo, static_cast<std::size_t>(AchievementId::Count)>& allAchievements() {
    static const std::array<AchievementInfo, static_cast<std::size_t>(AchievementId::Count)> kList = {{
        {AchievementId::FirstLove, "ACH_FIRST_LOVE",
         "İlk Kıvılcım", "First Spark",
         "İlk kalp çiftini aşık et", "Match your first pair of hearts"},
        {AchievementId::FeverIgnited, "ACH_FEVER",
         "Aşk Ateşi", "Love Fever",
         "Aşk Ateşi (2x Skor) modunu tetikle", "Trigger Love Fever (2x Score)"},
        {AchievementId::IceBreaker, "ACH_ICE_BREAKER",
         "Buz Kırıcı", "Ice Breaker",
         "Donmuş bir kalbin buzunu parçala", "Shatter a frozen heart's ice shell"},
        {AchievementId::PortalSniper, "ACH_PORTAL_SNIPER",
         "Boyut Nişancısı", "Portal Sniper",
         "Portaldan geçen bir kalple eşleşme yap", "Score a match with a portal-warped heart"},
        {AchievementId::CurseSavior, "ACH_CURSE_SAVIOR",
         "Lanet Kurtarıcı", "Curse Savior",
         "Lanetli saatli bir kalbi patlamadan kurtar", "Save a cursed heart before detonation"},
        {AchievementId::ComboMaster, "ACH_COMBO_6",
         "Kombo Ustası", "Combo Master",
         "Tek seride x6 komboya ulaş", "Reach a x6 combo streak"},
        {AchievementId::MiniBossSlayer, "ACH_MINIBOSS",
         "Gölge Avcısı", "Shadow Hunter",
         "Bir Ara Boss'u (Vex veya Nyx) alt et", "Defeat a Mini-Boss (Vex or Nyx)"},
        {AchievementId::PerfectChapter, "ACH_PERFECT",
         "Kusursuz Aşk", "Flawless Matchmaker",
         "Yanlış çarpışma olmadan bir bölümü bitir", "Clear a chapter with zero wrong collisions"},
        {AchievementId::StarCollector, "ACH_STARS_15",
         "Yıldız Toplayıcı", "Star Collector",
         "Kampanyada toplam 15 yıldıza ulaş", "Earn 15 total stars in the campaign"},
        {AchievementId::MalakorVanquished, "ACH_MALAKOR",
         "Aşkın Zaferi", "Triumph of Love",
         "Finalde Lord Malakor'u yen", "Defeat Lord Malakor in Chapter 8"},
        {AchievementId::HeartThief, "ACH_HEART_THIEF",
         "Kalp Hırsızı", "Heart Thief",
         "Düelloda rakibin elinden kalp çal", "Steal a held heart from your rival in Duel"},
        {AchievementId::DuelChampion, "ACH_DUEL_WIN",
         "Düello Şampiyonu", "Duel Champion",
         "Bir Aşk Düellosu maçı kazan", "Win a Cupid Duel match"}
    }};
    return kList;
}

std::string SaveManager::saveFilePath() {
    namespace fs = std::filesystem;
    fs::path dir;
#if defined(_WIN32)
    const char* appdata = std::getenv("APPDATA");
    dir = appdata ? (fs::path(appdata) / "CupidsArrow") : fs::current_path();
#elif defined(__APPLE__)
    const char* home = std::getenv("HOME");
    dir = home ? (fs::path(home) / "Library" / "Application Support" / "CupidsArrow") : fs::current_path();
#else
    const char* home = std::getenv("HOME");
    dir = home ? (fs::path(home) / ".local" / "share" / "CupidsArrow") : fs::current_path();
#endif
    std::error_code ec;
    fs::create_directories(dir, ec);
    return (dir / "save.cfg").string();
}

bool SaveManager::load(SaveData& out) {
    std::ifstream in(saveFilePath());
    if (!in.is_open()) return false;

    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos) continue;
        std::string key = line.substr(0, pos);
        std::string val = line.substr(pos + 1);
        try {
            int iv = std::stoi(val);
            if (key == "highScore") out.highScore = std::max(0, iv);
            else if (key == "endlessBest") out.endlessBestLevel = std::max(0, iv);
            else if (key == "lang") out.settings.language = (iv == 1 ? Language::English : Language::Turkish);
            else if (key == "musicVol") out.settings.musicVolume = std::clamp(iv, 0, 100);
            else if (key == "sfxVol") out.settings.sfxVolume = std::clamp(iv, 0, 100);
            else if (key == "fullscreen") out.settings.fullscreen = (iv != 0);
            else if (key == "vsync") out.settings.vsync = (iv != 0);
            else if (key == "shake") out.settings.screenShake = (iv != 0);
            else if (key == "bloom") out.settings.bloomShader = (iv != 0);
            else if (key == "cbSymbols") out.settings.colorblindSymbols = (iv != 0);
            else if (key == "skin") out.settings.selectedSkin = std::clamp(iv, 0, 3);
            else if (key == "duelBot") out.settings.duelVsBot = (iv != 0);
            else if (key.rfind("star_", 0) == 0) {
                int idx = std::stoi(key.substr(5));
                if (idx >= 0 && idx < 8) out.chapterStars[idx] = std::clamp(iv, 0, 3);
            } else if (key.rfind("ach_", 0) == 0) {
                int idx = std::stoi(key.substr(4));
                if (idx >= 0 && idx < static_cast<int>(AchievementId::Count)) {
                    out.achievements[idx] = (iv != 0);
                }
            }
        } catch (...) {
        }
    }
    if (!out.isSkinUnlocked(out.settings.selectedSkin)) {
        out.settings.selectedSkin = 0;
    }
    return true;
}

bool SaveManager::save(const SaveData& data) {
    std::ofstream out(saveFilePath(), std::ios::trunc);
    if (!out.is_open()) return false;

    out << "highScore=" << data.highScore << "\n";
    out << "endlessBest=" << data.endlessBestLevel << "\n";
    out << "lang=" << (data.settings.language == Language::English ? 1 : 0) << "\n";
    out << "musicVol=" << data.settings.musicVolume << "\n";
    out << "sfxVol=" << data.settings.sfxVolume << "\n";
    out << "fullscreen=" << (data.settings.fullscreen ? 1 : 0) << "\n";
    out << "vsync=" << (data.settings.vsync ? 1 : 0) << "\n";
    out << "shake=" << (data.settings.screenShake ? 1 : 0) << "\n";
    out << "bloom=" << (data.settings.bloomShader ? 1 : 0) << "\n";
    out << "cbSymbols=" << (data.settings.colorblindSymbols ? 1 : 0) << "\n";
    out << "skin=" << data.settings.selectedSkin << "\n";
    out << "duelBot=" << (data.settings.duelVsBot ? 1 : 0) << "\n";

    for (int i = 0; i < 8; ++i) {
        out << "star_" << i << "=" << data.chapterStars[i] << "\n";
    }
    for (int i = 0; i < static_cast<int>(AchievementId::Count); ++i) {
        out << "ach_" << i << "=" << (data.achievements[i] ? 1 : 0) << "\n";
    }
    return true;
}
