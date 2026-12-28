#pragma once

#include "Entities.hpp"
#include "Renderer.hpp"
#include "SaveManager.hpp"
#include "SoundManager.hpp"
#include "SteamBridge.hpp"

#include <SFML/Graphics.hpp>
#include <array>
#include <random>
#include <string>
#include <vector>

class Game {
public:
    Game();
    ~Game();
    int run();

private:
    void createWindow();
    void applyWindowView();
    void handleEvents();
    void pollGamepads(float dt);
    void update(float dt);
    void render();

    void initBackgroundStars();
    void setupTitleDemo();
    void startNewGame();
    void startDuel(int arenaIndex);
    void setupDuelArenaGeometry(int arenaIndex);
    void loadLevel(int levelNumber, bool showStory = true);
    LevelConfig buildLevelConfig(int levelNumber) const;
    void setupLevelArenaGeometry(int levelNumber);
    void spawnHeartPairs(int pairCount, int colorCount, bool shuffleColors,
                         int frozenCount = 0, int cursedPairs = 0, bool addWildcardPair = false);
    void spawnMinion(MinionKind kind, sf::Vector2f pos);
    void spawnDuelPowerUp();

    void rollUpgradeChoices();
    void applyUpgrade(UpgradeId id);
    void unlockAchievement(AchievementId id);
    void adjustSetting(int row, int delta);
    void updateMusicSelection();

    void triggerDashFor(Cupid& cupid, bool isPlayer2, bool fever);
    void updateCupid(float dt);
    void updateCupidEntity(Cupid& cupid, bool isPlayer2, bool fever, float dt);
    void updateDuelBot(float dt);
    void updateObstacles(float dt);
    void updateArrow(float dt);
    void updateArrowEntity(Cupid& cupid, Arrow& arrow, Cupid* rival, Arrow* rivalArrow, bool fever, float dt);
    void updateHearts(float dt);
    void updateMinions(float dt);
    void updateBoss(float dt);
    void updateProjectilesAndBeams(float dt);
    void updatePowerUps(float dt);
    void resolveHeartCollisions();
    void updateDuel(float dt);
    void updateEffects(float dt);

    bool resolveCircleRect(sf::Vector2f& pos, sf::Vector2f& vel, float radius,
                           const sf::FloatRect& rect, float restitution, bool reflectVel);
    bool pointHitsAnyObstacle(sf::Vector2f pt, float pad = 0.0f);
    bool segmentCircleHit(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, float r) const;

    void fireArrowFor(Cupid& cupid, Arrow& arrow, bool fever);
    void launchHeldHeartFor(Cupid& cupid, bool fever);
    void releaseHeldHeartFor(Cupid& cupid);
    void shatterHeartIce(Heart& h);
    void damageCupid(int amount, sf::Vector2f knockDir, const std::string& reason);
    void stunMinion(Minion& m, float duration, sf::Vector2f knockDir);
    void triggerLoveMatch(Heart& a, Heart& b, bool isChain);
    void triggerWrongCollision(Heart& a, Heart& b);

    void spawnLoveBurst(sf::Vector2f pos, sf::Color mainColor, sf::Color glowColor, int combo);
    void spawnBrokenBurst(sf::Vector2f pos, sf::Color c1, sf::Color c2);
    void spawnIceBurst(sf::Vector2f pos);
    void spawnDarkBurst(sf::Vector2f pos, sf::Color col, int count = 14);
    void spawnFloatingText(sf::Vector2f pos, const std::string& text, sf::Color color, unsigned int fontSize = 24);
    void addScreenShake(float intensity);

    Heart* findHeartById(int id);
    const Heart* findHeartById(int id) const;
    int countAliveHearts() const;
    sf::Vector2f heldHeartPositionFor(const Cupid& cupid) const;
    sf::Vector2f findSafeSpawnPos(float radius, float minCupidDist);

    float randFloat(float lo, float hi);
    int randInt(int lo, int hi);

    static constexpr unsigned int kWindowWidth = 1280;
    static constexpr unsigned int kWindowHeight = 820;
    static constexpr float kFixedDt = 1.0f / 60.0f;
    static constexpr float kComboMaxTime = 5.8f;
    static constexpr float kFeverDuration = 8.5f;

    sf::RenderWindow m_window;
    sf::FloatRect m_arenaBounds;
    SoundManager m_sound;
    Renderer m_renderer;
    SteamBridge m_steam;
    SaveData m_save;

    std::mt19937 m_rng;
    GameState m_state = GameState::Title;
    GameState m_returnState = GameState::Title;

    Cupid m_cupid;
    Arrow m_arrow;
    Cupid m_cupid2;
    Arrow m_arrow2;
    bool m_duelMode = false;
    int m_duelArenaIndex = 0;
    float m_duelTimeRemaining = 90.0f;
    float m_powerUpSpawnTimer = 9.0f;
    bool m_duelOvertime = false;
    int m_duelWinner = 0;
    std::array<DuelPlayerStats, 2> m_duelStats{};
    GameState m_pausedReturnState = GameState::Playing;

    // Bot AI timers
    float m_botDecisionTimer = 0.0f;
    float m_botChargeTarget = 0.25f;

    // Gamepad edge-trigger state (2 controllers)
    struct PadPrev {
        bool fire = false;
        bool dash = false;
        bool release = false;
        bool pause = false;
    };
    std::array<PadPrev, 2> m_padPrev{};
    std::array<sf::Vector2f, 2> m_padMove{};

    std::vector<Heart> m_hearts;
    std::vector<CloudBumper> m_bumpers;
    std::vector<StaticObstacle> m_staticObstacles;
    std::vector<MovingObstacle> m_movingObstacles;
    std::vector<Vortex> m_vortices;
    std::vector<PortalPair> m_portals;
    std::vector<LaserGate> m_lasers;
    std::vector<Minion> m_minions;
    std::vector<DarkOrb> m_darkOrbs;
    std::vector<LoveBeam> m_loveBeams;
    std::vector<PowerUp> m_powerUps;
    std::vector<DashGhost> m_dashGhosts;
    Boss m_boss;

    std::vector<Particle> m_particles;
    std::vector<Shockwave> m_shockwaves;
    std::vector<FloatingText> m_floatingTexts;
    std::vector<AchievementToast> m_toasts;
    std::vector<BgStar> m_stars;

    LevelConfig m_currentLevel;
    RunUpgrades m_upgrades;
    std::array<UpgradeId, 3> m_upgradeChoices{UpgradeId::SwiftArrow, UpgradeId::FlashWings, UpgradeId::LoveNova};
    int m_settingsSelectedRow = 0;
    std::size_t m_storyLineIndex = 0;
    int m_nextHeartId = 1;
    int m_nextMinionId = 1;

    int m_score = 0;
    int m_combo = 0;
    int m_maxCombo = 0;
    int m_levelMaxCombo = 0;
    float m_comboTimer = 0.0f;
    float m_feverTimer = 0.0f;
    float m_levelTimeRemaining = 60.0f;
    int m_levelMatches = 0;
    int m_levelWrongHits = 0;
    int m_lastLevelStars = 3;
    std::string m_gameOverReason;
    bool m_bossShieldHintShown = false;

    float m_elapsedTime = 0.0f;
    float m_stateTimer = 0.0f;
    float m_hitstopTimer = 0.0f;
    float m_lightningFlash = 0.0f;
    float m_shakeIntensity = 0.0f;
    sf::Vector2f m_shakeOffset{0.0f, 0.0f};
    sf::Vector2f m_mousePos{640.0f, 410.0f};
};
