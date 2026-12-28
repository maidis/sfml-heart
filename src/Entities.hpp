#pragma once

#include <SFML/Graphics.hpp>
#include <array>
#include <cmath>
#include <deque>
#include <string>
#include <vector>

enum class GameState {
    Title,
    StoryIntro,
    Playing,
    UpgradePick,
    LevelClear,
    GameOver,
    Victory,
    Paused,
    Settings,
    Achievements,
    DuelPlaying,
    DuelResult
};

enum class UpgradeId : int {
    SwiftArrow = 0,   // +30% arrow & reel speed
    MagneticTether,   // +35% hook hitbox + slight soulmate homing on launch
    LoveNova,         // Matches emit stun/ice-shatter shockwave
    FlashWings,       // -35% dash cooldown & +15% move speed
    RicochetMaster,   // 2x bounce bonus & +30% Boss Love Beam damage
    FeverHeart,       // Fever activates at x3 Combo & lasts +3s
    ChronoCrystal,    // +10s level time & +1.5s extra per match
    AngelShield,      // +1 Max HP & full heal
    Count
};

struct RunUpgrades {
    int swiftArrow = 0;
    int magneticTether = 0;
    int loveNova = 0;
    int flashWings = 0;
    int ricochetMaster = 0;
    int feverHeart = 0;
    int chronoCrystal = 0;
};

enum class PowerUpKind {
    SpeedBoost,
    Magnet,
    RivalShock,
    InstantFever
};

struct PowerUp {
    sf::Vector2f pos{0.0f, 0.0f};
    PowerUpKind kind = PowerUpKind::SpeedBoost;
    float radius = 19.0f;
    float age = 0.0f;
    float lifetime = 12.0f;
    bool alive = true;
};

struct AchievementToast {
    std::string title;
    std::string subtitle;
    float age = 0.0f;
    float lifetime = 3.8f;
};

enum class HeartState {
    Floating,
    Pulled,
    Held,
    Launched
};

enum class ArrowState {
    Idle,
    Extending,
    RetractingEmpty,
    ReelingHeart
};

enum class SpeakerKind {
    Narrator,
    Cupid,
    Malakor,
    Minion
};

struct StoryLine {
    SpeakerKind speaker = SpeakerKind::Narrator;
    std::string speakerName;
    std::string text;
};

struct Heart {
    int id = 0;
    int colorIndex = 0;
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float radius = 28.0f;
    float baseSpeed = 85.0f;
    float pulsePhase = 0.0f;
    float rotation = 0.0f;
    float scalePop = 1.0f;
    float launchTimer = 0.0f;
    int wallBounces = 0;
    float portalCooldown = 0.0f;

    // Special heart modifiers for rich chapter variety!
    bool shy = false;         // gently flees Cupid
    bool frozen = false;      // encased in crystal ice: 1st hit shatters ice!
    bool cursed = false;      // ticking dark curse: match before timer hits 0!
    float curseTimer = 0.0f;
    float curseMaxTime = 14.0f;
    bool wildcard = false;    // rare golden rainbow heart: matches ANY color!

    bool alive = true;
    int lastOwner = 0; // 0 = Cupid 1 (P1), 1 = Cupid 2 (P2)
    bool portalWarped = false;
    HeartState state = HeartState::Floating;
    std::deque<sf::Vector2f> trail;
};

struct DashGhost {
    sf::Vector2f pos{0.0f, 0.0f};
    float aimAngle = 0.0f;
    int playerIndex = 0;
    float age = 0.0f;
    float lifetime = 0.28f;
};

struct Cupid {
    int playerIndex = 0; // 0 = P1, 1 = P2
    int skinIndex = 0;   // 0=Gold, 1=SilverCyan, 2=SolarFlame, 3=ShadowViolet
    sf::Vector2f pos{640.0f, 400.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float radius = 22.0f;
    float aimAngle = 0.0f;
    float wingPhase = 0.0f;
    float recoil = 0.0f;
    int heldHeartId = -1;
    int lockTargetHeartId = -1;
    bool charging = false;
    float chargeTime = 0.0f;
    float stunTimer = 0.0f;
    float speedBoostTimer = 0.0f;
    float magnetBoostTimer = 0.0f;

    // Angel Dash (Space / Shift)
    float dashTimer = 0.0f;
    float dashCooldown = 0.0f;
    sf::Vector2f dashDir{1.0f, 0.0f};
    static constexpr float kDashDuration = 0.16f;
    static constexpr float kDashCooldown = 0.90f;

    int hp = 4;
    int maxHp = 4;
    float invulnTimer = 0.0f;
    float hurtFlash = 0.0f;
    static constexpr float kMaxCharge = 0.50f;
};

struct DuelPlayerStats {
    int score = 0;
    int combo = 0;
    int maxCombo = 0;
    float comboTimer = 0.0f;
    float feverTimer = 0.0f;
    int matches = 0;
    int steals = 0;
    int bonks = 0;
};

struct Arrow {
    ArrowState state = ArrowState::Idle;
    sf::Vector2f tip{0.0f, 0.0f};
    sf::Vector2f dir{1.0f, 0.0f};
    float speed = 1440.0f;
    float maxRange = 680.0f;
    float distanceTraveled = 0.0f;
    int hookedHeartId = -1;
    float ropeWavePhase = 0.0f;
};

struct CloudBumper {
    sf::Vector2f pos{0.0f, 0.0f};
    float radius = 44.0f;
    float hitFlash = 0.0f;
    float bobPhase = 0.0f;
};

struct StaticObstacle {
    sf::FloatRect rect;
    float hitFlash = 0.0f;
    bool cursedStyle = false;
};

struct MovingObstacle {
    sf::Vector2f startCenter{0.0f, 0.0f};
    sf::Vector2f endCenter{0.0f, 0.0f};
    sf::Vector2f size{120.0f, 26.0f};
    sf::Vector2f currentCenter{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float speed = 1.2f;
    float phase = 0.0f;
    float hitFlash = 0.0f;

    sf::FloatRect rect() const {
        return sf::FloatRect(
            {currentCenter.x - size.x * 0.5f, currentCenter.y - size.y * 0.5f},
            size
        );
    }
};

// Swirling Wind / Gravity Vortex that bends heart & projectile flight paths!
struct Vortex {
    sf::Vector2f pos{0.0f, 0.0f};
    float radius = 120.0f;
    float swirlStrength = 420.0f; // positive = CCW, negative = CW
    float pullStrength = 110.0f;
    float phase = 0.0f;
};

// Linked Arcane Portal Pair: launched hearts & arrows warp from A <-> B!
struct PortalPair {
    sf::Vector2f posA{0.0f, 0.0f};
    sf::Vector2f posB{0.0f, 0.0f};
    float radius = 30.0f;
    sf::Color colorA{72, 232, 255};
    sf::Color colorB{255, 185, 65};
    float flashA = 0.0f;
    float flashB = 0.0f;
    float phase = 0.0f;
};

// Rhythmic Shadow Laser Barrier between two emitters (telegraphed ON/OFF)
struct LaserGate {
    sf::Vector2f start{0.0f, 0.0f};
    sf::Vector2f end{0.0f, 0.0f};
    float period = 4.6f;       // full cycle duration
    float activeDuration = 1.8f;
    float warningDuration = 0.85f;
    float phaseOffset = 0.0f;

    // 0 = off, 1 = telegraph warning, 2 = active lethal beam
    int stateAt(float time) const {
        float t = std::fmod(time + phaseOffset, period);
        if (t < 0.0f) t += period;
        float offTime = period - activeDuration - warningDuration;
        if (t < offTime) return 0;
        if (t < offTime + warningDuration) return 1;
        return 2;
    }
};

enum class MinionKind {
    Blocker,    // Intercepts arrows/shots; fires short shadow spark if camped
    Disruptor,  // Splits matching hearts apart with shockwave bursts
    Chaser,     // Telegraphed red dash lunge toward Cupid!
    Sniper      // Keeps distance, aims glowing laser sight, fires fast dark arrow!
};

struct Minion {
    int id = 0;
    MinionKind kind = MinionKind::Blocker;
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float radius = 21.0f;
    float moveSpeed = 135.0f;
    float animPhase = 0.0f;
    float stunTimer = 0.0f;
    float actionCooldown = 0.0f;
    float telegraphTimer = 0.0f;  // > 0 while charging dash (Chaser) or aiming laser (Sniper)
    sf::Vector2f aimDir{1.0f, 0.0f};
    float hitFlash = 0.0f;
    bool alive = true;
};

struct DarkOrb {
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float radius = 11.0f;
    float age = 0.0f;
    float lifetime = 5.5f;
    bool fastArrow = false; // Sniper dark arrow style
    bool alive = true;
};

struct LoveBeam {
    sf::Vector2f start{0.0f, 0.0f};
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Color color{255, 110, 175};
    int damage = 100;
    float progress = 0.0f;
    bool alive = true;
};

enum class BossKind {
    Malakor = 0,     // Final Boss (Ch 8, 900 HP)
    CommanderVex,    // Ch 4 Mini-Boss (360 HP, Sniper Commander)
    ArchmageNyx      // Ch 6 Mini-Boss (460 HP, Portal Archmage)
};

struct Boss {
    bool active = false;
    BossKind kind = BossKind::Malakor;
    std::string displayName;
    sf::Vector2f pos{640.0f, 220.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    float radius = 50.0f;
    int hp = 900;
    int maxHp = 900;
    int phase = 1;
    float movePhase = 0.0f;
    float orbCooldown = 2.0f;
    float ringCooldown = 6.5f;
    float pulseCooldown = 5.0f;
    float curseCooldown = 8.5f;
    float hitFlash = 0.0f;
    float stunTimer = 0.0f;
    float tauntTimer = 0.0f;
    std::string tauntText;
    bool summonedPhase2 = false;
    bool summonedPhase3 = false;
};

enum class ParticleKind {
    Spark,
    MiniHeart,
    BrokenPiece,
    DarkSmoke,
    IceShard,
    RingSpark
};

struct Particle {
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, 0.0f};
    sf::Color color{255, 255, 255};
    float size = 6.0f;
    float age = 0.0f;
    float lifetime = 0.8f;
    float rotation = 0.0f;
    float angularVel = 0.0f;
    ParticleKind kind = ParticleKind::Spark;
};

struct Shockwave {
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Color color{255, 200, 220};
    float radius = 10.0f;
    float maxRadius = 120.0f;
    float age = 0.0f;
    float lifetime = 0.45f;
};

struct FloatingText {
    sf::Vector2f pos{0.0f, 0.0f};
    sf::Vector2f vel{0.0f, -55.0f};
    std::string text;
    sf::Color color{255, 235, 160};
    unsigned int fontSize = 24;
    float age = 0.0f;
    float lifetime = 1.1f;
};

struct BgStar {
    sf::Vector2f pos{0.0f, 0.0f};
    float radius = 1.5f;
    float twinklePhase = 0.0f;
    float twinkleSpeed = 1.5f;
    float driftSpeed = 6.0f;
    float swayPhase = 0.0f;
};

struct LevelConfig {
    int levelNumber = 1;
    std::string chapterLabel;
    std::string title;
    std::string subtitle;
    std::string mechanicHint;
    std::vector<StoryLine> introStory;

    float timeLimit = 60.0f; // Countdown timer (adds bonus seconds per match!)
    int colorCount = 2;
    int totalPairs = 3;
    float minSpeed = 60.0f;
    float maxSpeed = 95.0f;
    float minRadius = 25.0f;
    float maxRadius = 32.0f;

    float shyRatio = 0.0f;
    int frozenHeartCount = 0;
    int cursedPairCount = 0;
    bool spawnWildcard = false;

    int bumperCount = 0;
    int blockerCount = 0;
    int disruptorCount = 0;
    int chaserCount = 0;
    int sniperCount = 0;
    bool isBossLevel = false;
    BossKind bossKind = BossKind::Malakor;
};
