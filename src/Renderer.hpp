#pragma once

#include "Entities.hpp"
#include "MathUtils.hpp"
#include "SaveManager.hpp"

#include <SFML/Graphics.hpp>
#include <array>
#include <string>
#include <vector>

struct RenderScene {
    GameState state = GameState::Title;
    sf::FloatRect arenaBounds;
    float elapsedTime = 0.0f;
    float stateTimer = 0.0f;
    sf::Vector2f shakeOffset{0.0f, 0.0f};
    sf::Vector2f mousePos{0.0f, 0.0f};

    const SaveData* save = nullptr;
    const Cupid* cupid = nullptr;
    const Arrow* arrow = nullptr;
    const Cupid* cupid2 = nullptr;
    const Arrow* arrow2 = nullptr;
    bool duelMode = false;
    int duelArenaIndex = 0;
    float duelTimeRemaining = 90.0f;
    bool duelOvertime = false;
    int duelWinner = 0;
    const std::array<DuelPlayerStats, 2>* duelStats = nullptr;
    const std::vector<Heart>* hearts = nullptr;
    const std::vector<CloudBumper>* bumpers = nullptr;
    const std::vector<StaticObstacle>* staticObstacles = nullptr;
    const std::vector<MovingObstacle>* movingObstacles = nullptr;
    const std::vector<Vortex>* vortices = nullptr;
    const std::vector<PortalPair>* portals = nullptr;
    const std::vector<LaserGate>* lasers = nullptr;
    const std::vector<Minion>* minions = nullptr;
    const std::vector<DarkOrb>* darkOrbs = nullptr;
    const std::vector<LoveBeam>* loveBeams = nullptr;
    const std::vector<PowerUp>* powerUps = nullptr;
    const std::vector<DashGhost>* dashGhosts = nullptr;
    const Boss* boss = nullptr;
    const std::vector<Particle>* particles = nullptr;
    const std::vector<Shockwave>* shockwaves = nullptr;
    const std::vector<FloatingText>* floatingTexts = nullptr;
    const std::vector<AchievementToast>* toasts = nullptr;
    const std::vector<BgStar>* stars = nullptr;
    const LevelConfig* currentLevel = nullptr;
    const std::array<UpgradeId, 3>* upgradeChoices = nullptr;
    int settingsSelectedRow = 0;
    std::size_t storyLineIndex = 0;

    int score = 0;
    int highScore = 0;
    int combo = 0;
    int maxCombo = 0;
    float comboTimerRatio = 0.0f;
    float feverRatio = 0.0f;
    float timeRemaining = 60.0f;
    int levelMatches = 0;
    int levelWrongHits = 0;
    int remainingPairs = 0;
    int lastLevelStars = 3;
    const std::array<int, 8>* chapterStars = nullptr;
    std::string gameOverReason;
    float lightningFlash = 0.0f;
    bool muted = false;
};

class Renderer {
public:
    Renderer();
    bool loadFont();
    void initPostProcess(unsigned int width, unsigned int height);

    void draw(sf::RenderWindow& window, const RenderScene& scene);

private:
    void drawWorld(sf::RenderTarget& target, sf::Vector2u logicalSize,
                   const RenderScene& scene, const math::RealmTheme& theme);
    void buildGlowTexture();
    void drawBloom(sf::RenderTarget& target, sf::Vector2f pos, float radius, sf::Color color);
    void drawStar(sf::RenderTarget& target, sf::Vector2f center, float outerR, float innerR,
                  sf::Color fill, sf::Color outline = sf::Color::Transparent);
    void drawHeartSymbol(sf::RenderTarget& target, int colorIndex, sf::Vector2f pos, float size);

    void drawBackground(sf::RenderTarget& target, sf::Vector2u winSize,
                        const RenderScene& scene, const math::RealmTheme& theme);
    void drawArenaFrame(sf::RenderTarget& target, const sf::FloatRect& arena, float time,
                        const math::RealmTheme& theme, float feverRatio);
    void drawVortices(sf::RenderTarget& target, const std::vector<Vortex>& vortices, float time);
    void drawPortals(sf::RenderTarget& target, const std::vector<PortalPair>& portals, float time);
    void drawPowerUps(sf::RenderTarget& target, const std::vector<PowerUp>& powerUps, float time);
    void drawStaticObstacles(sf::RenderTarget& target, const std::vector<StaticObstacle>& obstacles,
                             const math::RealmTheme& theme);
    void drawMovingObstacles(sf::RenderTarget& target, const std::vector<MovingObstacle>& obstacles, float time);
    void drawLasers(sf::RenderTarget& target, const std::vector<LaserGate>& lasers, float time);
    void drawBumpers(sf::RenderTarget& target, const std::vector<CloudBumper>& bumpers, float time);
    void drawHeart(sf::RenderTarget& target, const Heart& heart, bool isSoulmateHighlight,
                   bool showSymbol, float time);
    void drawMinions(sf::RenderTarget& target, const std::vector<Minion>& minions, float time);
    void drawBoss(sf::RenderTarget& target, const Boss& boss, float time);
    void drawProjectilesAndBeams(sf::RenderTarget& target, const RenderScene& scene);
    void drawAimPreviewFor(sf::RenderTarget& target, const Cupid& cupid, const Arrow& arrow,
                           const RenderScene& scene);
    void drawArrowAndTether(sf::RenderTarget& target, const Cupid& cupid, const Arrow& arrow, float time);
    void drawDashGhosts(sf::RenderTarget& target, const std::vector<DashGhost>& ghosts, bool fever1, bool fever2);
    void drawCupid(sf::RenderTarget& target, const Cupid& cupid, float time, bool fever);
    void drawParticles(sf::RenderTarget& target, const std::vector<Particle>& particles);
    void drawShockwaves(sf::RenderTarget& target, const std::vector<Shockwave>& shockwaves);
    void drawFloatingTexts(sf::RenderTarget& target, const std::vector<FloatingText>& texts);

    void drawHud(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawDuelHud(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawBossHpBar(sf::RenderTarget& target, sf::Vector2u winSize, const Boss& boss);
    void drawTitleOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawStoryIntroOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawUpgradePickOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawSettingsOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawAchievementsOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawAchievementToasts(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawLevelClearOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawGameOverOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawDuelResultOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawVictoryOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawPauseOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene);
    void drawCrosshair(sf::RenderTarget& target, const RenderScene& scene);

    void drawSpeakerPortrait(sf::RenderTarget& target, SpeakerKind speaker, sf::Vector2f center, float time);

    void drawParametricHeart(sf::RenderTarget& target,
                             sf::Vector2f pos,
                             float radius,
                             float rotationDeg,
                             sf::Color fill,
                             sf::Color outline = sf::Color::Transparent,
                             float outlineThickness = 0.0f);

    void drawCenteredText(sf::RenderTarget& target,
                          const std::string& utf8Str,
                          unsigned int size,
                          sf::Vector2f center,
                          sf::Color color,
                          bool bold = false,
                          sf::Color shadow = sf::Color(10, 4, 18, 170));

    void drawWrappedText(sf::RenderTarget& target,
                         const std::string& utf8Str,
                         unsigned int size,
                         sf::Vector2f topLeft,
                         float maxWidth,
                         sf::Color color,
                         float lineSpacing = 1.32f);

    sf::Font m_font;
    bool m_fontLoaded = false;
    sf::Texture m_glowTexture;
    bool m_glowLoaded = false;
    sf::RenderTexture m_worldTex;
    sf::Shader m_postShader;
    bool m_postReady = false;

    std::vector<sf::Vector2f> m_unitHeartPoints;
    sf::ConvexShape m_heartShape;
    sf::ConvexShape m_miniHeartShape;
};
