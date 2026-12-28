#include "Game.hpp"
#include "Localization.hpp"
#include "MathUtils.hpp"

#include <algorithm>
#include <cmath>

namespace {

constexpr int kCampaignLevels = 8;
constexpr int kSettingsRowCount = 10;

float wrapAngleDiff(float target, float current) {
    float diff = std::fmod(target - current + math::PI, math::TWO_PI);
    if (diff < 0.0f) diff += math::TWO_PI;
    return diff - math::PI;
}

} // namespace

Game::Game()
    : m_rng(std::random_device{}()) {
    m_steam.init();
    SaveManager::load(m_save);

    createWindow();

    m_arenaBounds = sf::FloatRect(
        {34.0f, 88.0f},
        {static_cast<float>(kWindowWidth) - 68.0f, static_cast<float>(kWindowHeight) - 118.0f}
    );

    m_sound.init();
    m_sound.setMusicVolume(m_save.settings.musicVolume);
    m_sound.setSfxVolume(m_save.settings.sfxVolume);
    m_renderer.loadFont();
    m_renderer.initPostProcess(kWindowWidth, kWindowHeight);
    initBackgroundStars();
    setupTitleDemo();
}

Game::~Game() {
    SaveManager::save(m_save);
    m_steam.shutdown();
}

void Game::createWindow() {
    sf::ContextSettings settings;
    settings.antiAliasingLevel = 8;

    sf::VideoMode mode = m_save.settings.fullscreen
        ? sf::VideoMode::getDesktopMode()
        : sf::VideoMode({kWindowWidth, kWindowHeight});
    sf::State winState = m_save.settings.fullscreen ? sf::State::Fullscreen : sf::State::Windowed;

    m_window.create(
        mode,
        math::utf8("Cupid's Arrow: Shadow of Broken Hearts"),
        sf::Style::Default,
        winState,
        settings
    );
    m_window.setVerticalSyncEnabled(m_save.settings.vsync);
    applyWindowView();
}

void Game::applyWindowView() {
    auto sz = m_window.getSize();
    float windowRatio = static_cast<float>(sz.x) / std::max(1.0f, static_cast<float>(sz.y));
    float viewRatio = static_cast<float>(kWindowWidth) / static_cast<float>(kWindowHeight);
    sf::View view(sf::FloatRect({0.0f, 0.0f},
                                {static_cast<float>(kWindowWidth), static_cast<float>(kWindowHeight)}));
    float sizeX = 1.0f, sizeY = 1.0f, posX = 0.0f, posY = 0.0f;
    if (windowRatio > viewRatio) { sizeX = viewRatio / windowRatio; posX = (1.0f - sizeX) * 0.5f; }
    else                         { sizeY = windowRatio / viewRatio; posY = (1.0f - sizeY) * 0.5f; }
    view.setViewport(sf::FloatRect({posX, posY}, {sizeX, sizeY}));
    m_window.setView(view);
}

int Game::run() {
    sf::Clock clock;
    float accumulator = 0.0f;

    while (m_window.isOpen()) {
        float frameTime = clock.restart().asSeconds();
        frameTime = std::min(frameTime, 0.08f);
        accumulator += frameTime;

        m_steam.runCallbacks();
        handleEvents();

        int steps = 0;
        while (accumulator >= kFixedDt && steps < 6) {
            pollGamepads(kFixedDt);
            update(kFixedDt);
            accumulator -= kFixedDt;
            ++steps;
        }

        render();
    }

    return 0;
}

void Game::initBackgroundStars() {
    m_stars.clear();
    m_stars.reserve(115);
    for (int i = 0; i < 115; ++i) {
        BgStar star;
        star.pos = {randFloat(0.0f, static_cast<float>(kWindowWidth)),
                    randFloat(0.0f, static_cast<float>(kWindowHeight))};
        star.radius = randFloat(0.9f, 2.8f);
        star.twinklePhase = randFloat(0.0f, math::TWO_PI);
        star.twinkleSpeed = randFloat(1.2f, 3.6f);
        star.driftSpeed = randFloat(6.0f, 22.0f);
        star.swayPhase = randFloat(0.0f, math::TWO_PI);
        m_stars.push_back(star);
    }
}

void Game::updateMusicSelection() {
    if (m_state == GameState::Title || m_state == GameState::StoryIntro ||
        m_state == GameState::Settings || m_state == GameState::Achievements ||
        m_state == GameState::UpgradePick || m_state == GameState::LevelClear ||
        m_state == GameState::Victory) {
        m_sound.setMusicTrack(MusicTrack::Menu, false);
    } else if (m_state == GameState::DuelPlaying || m_state == GameState::DuelResult) {
        bool duelFever = (m_duelStats[0].feverTimer > 0.0f || m_duelStats[1].feverTimer > 0.0f);
        m_sound.setMusicTrack(MusicTrack::Duel, duelFever);
    } else if (m_state == GameState::Playing) {
        if (m_boss.active) m_sound.setMusicTrack(MusicTrack::Boss, m_feverTimer > 0.0f);
        else               m_sound.setMusicTrack(MusicTrack::Gameplay, m_feverTimer > 0.0f);
    }
}

void Game::setupTitleDemo() {
    m_state = GameState::Title;
    m_duelMode = false;
    m_stateTimer = 0.0f;
    m_hearts.clear();
    m_bumpers.clear();
    m_staticObstacles.clear();
    m_movingObstacles.clear();
    m_vortices.clear();
    m_portals.clear();
    m_lasers.clear();
    m_minions.clear();
    m_darkOrbs.clear();
    m_loveBeams.clear();
    m_powerUps.clear();
    m_dashGhosts.clear();
    m_boss = Boss{};
    m_particles.clear();
    m_shockwaves.clear();
    m_floatingTexts.clear();
    m_feverTimer = 0.0f;
    m_combo = 0;
    m_comboTimer = 0.0f;

    m_cupid = Cupid{};
    m_cupid.playerIndex = 0;
    m_cupid.skinIndex = m_save.settings.selectedSkin;
    m_cupid.pos = {kWindowWidth * 0.17f, kWindowHeight * 0.54f};
    m_arrow = Arrow{};

    m_cupid2 = Cupid{};
    m_cupid2.playerIndex = 1;
    m_cupid2.skinIndex = 1;
    m_cupid2.pos = {kWindowWidth * 0.83f, kWindowHeight * 0.54f};
    m_cupid2.aimAngle = math::PI;
    m_arrow2 = Arrow{};

    for (int i = 0; i < 18; ++i) {
        Heart h;
        h.id = m_nextHeartId++;
        h.colorIndex = i % static_cast<int>(math::heartPalette().size());
        h.radius = randFloat(22.0f, 36.0f);
        h.pos = {
            randFloat(m_arenaBounds.position.x + 50.0f, m_arenaBounds.position.x + m_arenaBounds.size.x - 50.0f),
            randFloat(m_arenaBounds.position.y + 50.0f, m_arenaBounds.position.y + m_arenaBounds.size.y - 50.0f)
        };
        h.baseSpeed = randFloat(40.0f, 78.0f);
        h.vel = math::fromAngle(randFloat(0.0f, math::TWO_PI)) * h.baseSpeed;
        h.pulsePhase = randFloat(0.0f, math::TWO_PI);
        h.wildcard = (i == 0);
        m_hearts.push_back(h);
    }
    updateMusicSelection();
}

void Game::startNewGame() {
    m_duelMode = false;
    m_score = 0;
    m_combo = 0;
    m_maxCombo = 0;
    m_comboTimer = 0.0f;
    m_feverTimer = 0.0f;
    m_upgrades = RunUpgrades{};
    m_cupid.maxHp = 4;
    loadLevel(1, true);
}

void Game::startDuel(int arenaIndex) {
    m_duelMode = true;
    m_duelArenaIndex = ((arenaIndex % 3) + 3) % 3;
    m_duelTimeRemaining = 90.0f;
    m_powerUpSpawnTimer = 8.0f;
    m_duelOvertime = false;
    m_duelWinner = 0;
    m_duelStats = {};
    m_state = GameState::DuelPlaying;
    m_stateTimer = 0.0f;
    m_hitstopTimer = 0.0f;

    m_hearts.clear();
    m_minions.clear();
    m_darkOrbs.clear();
    m_loveBeams.clear();
    m_powerUps.clear();
    m_dashGhosts.clear();
    m_particles.clear();
    m_shockwaves.clear();
    m_floatingTexts.clear();
    m_boss = Boss{};

    m_currentLevel = LevelConfig{};
    m_currentLevel.levelNumber = (m_duelArenaIndex == 0) ? 2 : (m_duelArenaIndex == 1 ? 6 : 7);
    m_currentLevel.minSpeed = 88.0f;
    m_currentLevel.maxSpeed = 142.0f;
    m_currentLevel.minRadius = 22.0f;
    m_currentLevel.maxRadius = 29.0f;
    m_currentLevel.colorCount = 4;

    const float cy = m_arenaBounds.position.y + m_arenaBounds.size.y * 0.5f;
    m_cupid = Cupid{};
    m_cupid.playerIndex = 0;
    m_cupid.skinIndex = m_save.settings.selectedSkin;
    m_cupid.pos = {m_arenaBounds.position.x + 150.0f, cy};
    m_cupid.aimAngle = 0.0f;
    m_arrow = Arrow{};

    m_cupid2 = Cupid{};
    m_cupid2.playerIndex = 1;
    m_cupid2.skinIndex = (m_save.settings.selectedSkin == 1) ? 2 : 1;
    m_cupid2.pos = {m_arenaBounds.position.x + m_arenaBounds.size.x - 150.0f, cy};
    m_cupid2.aimAngle = math::PI;
    m_arrow2 = Arrow{};

    setupDuelArenaGeometry(m_duelArenaIndex);
    updateObstacles(0.0f);
    spawnHeartPairs(6, 4, true, 2, 0, true);

    Language lg = m_save.settings.language;
    const char* arenaTr[3] = {"ARENA 1: ALTIN AŞK TAPINAĞI", "ARENA 2: PORTAL & GİRDAP", "ARENA 3: FIRTINA & LAZER"};
    const char* arenaEn[3] = {"ARENA 1: GOLDEN TEMPLE", "ARENA 2: PORTALS & VORTEX", "ARENA 3: STORM & LASERS"};
    spawnFloatingText({kWindowWidth * 0.5f, cy - 85.0f},
                      loc(lg, "AŞK DÜELLOSU BAŞLADI!", "CUPID DUEL START!"), sf::Color(255, 228, 120), 34);
    spawnFloatingText({kWindowWidth * 0.5f, cy - 45.0f},
                      loc(lg, arenaTr[m_duelArenaIndex], arenaEn[m_duelArenaIndex]), sf::Color(175, 240, 255), 20);
    m_sound.playFeverStart();
    updateMusicSelection();
}

void Game::setupDuelArenaGeometry(int arenaIndex) {
    m_staticObstacles.clear();
    m_movingObstacles.clear();
    m_bumpers.clear();
    m_vortices.clear();
    m_portals.clear();
    m_lasers.clear();

    const sf::Vector2f c{
        m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f,
        m_arenaBounds.position.y + m_arenaBounds.size.y * 0.5f
    };

    if (arenaIndex == 0) {
        m_staticObstacles.push_back({sf::FloatRect({c.x - 260.0f, c.y - 165.0f}, {44.0f, 115.0f}), 0.0f, false});
        m_staticObstacles.push_back({sf::FloatRect({c.x + 216.0f, c.y - 165.0f}, {44.0f, 115.0f}), 0.0f, false});
        m_staticObstacles.push_back({sf::FloatRect({c.x - 260.0f, c.y + 50.0f}, {44.0f, 115.0f}), 0.0f, false});
        m_staticObstacles.push_back({sf::FloatRect({c.x + 216.0f, c.y + 50.0f}, {44.0f, 115.0f}), 0.0f, false});
        m_bumpers.push_back({{c.x, c.y - 190.0f}, 38.0f, 0.0f, 0.0f});
        m_bumpers.push_back({{c.x, c.y + 190.0f}, 38.0f, 0.0f, math::PI});
        m_movingObstacles.push_back({{c.x, c.y - 110.0f}, {c.x, c.y + 110.0f}, {26.0f, 110.0f}, {c.x, c.y}, {0.0f, 0.0f}, 1.55f, 0.0f, 0.0f});
    } else if (arenaIndex == 1) {
        m_vortices.push_back({{c.x, c.y}, 135.0f, 430.0f, 95.0f, 0.0f});
        m_portals.push_back({{c.x - 355.0f, c.y - 190.0f}, {c.x + 355.0f, c.y + 190.0f}, 31.0f, sf::Color(62, 232, 255), sf::Color(255, 192, 62), 0.0f, 0.0f, 0.0f});
        m_portals.push_back({{c.x - 355.0f, c.y + 190.0f}, {c.x + 355.0f, c.y - 190.0f}, 31.0f, sf::Color(225, 110, 255), sf::Color(86, 250, 165), 0.0f, 0.0f, math::PI});
        m_staticObstacles.push_back({sf::FloatRect({c.x - 75.0f, c.y - 245.0f}, {150.0f, 28.0f}), 0.0f, true});
        m_staticObstacles.push_back({sf::FloatRect({c.x - 75.0f, c.y + 217.0f}, {150.0f, 28.0f}), 0.0f, true});
    } else {
        m_staticObstacles.push_back({sf::FloatRect({c.x - 245.0f, c.y - 155.0f}, {48.0f, 48.0f}), 0.0f, true});
        m_staticObstacles.push_back({sf::FloatRect({c.x + 197.0f, c.y - 155.0f}, {48.0f, 48.0f}), 0.0f, true});
        m_staticObstacles.push_back({sf::FloatRect({c.x - 245.0f, c.y + 107.0f}, {48.0f, 48.0f}), 0.0f, true});
        m_staticObstacles.push_back({sf::FloatRect({c.x + 197.0f, c.y + 107.0f}, {48.0f, 48.0f}), 0.0f, true});
        m_lasers.push_back({{c.x - 197.0f, c.y - 131.0f}, {c.x + 197.0f, c.y - 131.0f}, 4.8f, 1.6f, 0.9f, 0.0f});
        m_lasers.push_back({{c.x - 197.0f, c.y + 131.0f}, {c.x + 197.0f, c.y + 131.0f}, 4.8f, 1.6f, 0.9f, 2.4f});
        m_movingObstacles.push_back({{c.x - 140.0f, c.y}, {c.x + 140.0f, c.y}, {115.0f, 24.0f}, {c.x, c.y}, {0.0f, 0.0f}, 1.7f, 0.0f, 0.0f});
    }
}

void Game::unlockAchievement(AchievementId id) {
    std::size_t idx = static_cast<std::size_t>(id);
    if (idx >= m_save.achievements.size() || m_save.achievements[idx]) return;

    m_save.achievements[idx] = true;
    const auto& info = allAchievements()[idx];
    m_steam.unlockAchievement(info.apiKey);
    SaveManager::save(m_save);
    m_sound.playAchievement();

    Language lg = m_save.settings.language;
    m_toasts.push_back({
        loc(lg, "BAŞARIM AÇILDI!", "ACHIEVEMENT UNLOCKED!"),
        loc(lg, info.titleTr, info.titleEn),
        0.0f, 4.0f
    });
}

void Game::rollUpgradeChoices() {
    std::vector<UpgradeId> pool;
    for (int i = 0; i < static_cast<int>(UpgradeId::Count); ++i) {
        pool.push_back(static_cast<UpgradeId>(i));
    }
    std::shuffle(pool.begin(), pool.end(), m_rng);
    for (int k = 0; k < 3; ++k) m_upgradeChoices[k] = pool[k];
}

void Game::applyUpgrade(UpgradeId id) {
    switch (id) {
        case UpgradeId::SwiftArrow:     m_upgrades.swiftArrow++; break;
        case UpgradeId::MagneticTether: m_upgrades.magneticTether++; break;
        case UpgradeId::LoveNova:       m_upgrades.loveNova++; break;
        case UpgradeId::FlashWings:     m_upgrades.flashWings++; break;
        case UpgradeId::RicochetMaster: m_upgrades.ricochetMaster++; break;
        case UpgradeId::FeverHeart:     m_upgrades.feverHeart++; break;
        case UpgradeId::ChronoCrystal:  m_upgrades.chronoCrystal++; break;
        case UpgradeId::AngelShield:
            m_cupid.maxHp = std::min(7, m_cupid.maxHp + 1);
            m_cupid.hp = m_cupid.maxHp;
            break;
        default: break;
    }
    m_sound.playUpgradePick();
    loadLevel(m_currentLevel.levelNumber + 1, true);
}

void Game::adjustSetting(int row, int delta) {
    auto& s = m_save.settings;
    bool changed = false;
    switch (row) {
        case 0: // Language
            s.language = (s.language == Language::Turkish) ? Language::English : Language::Turkish;
            changed = true;
            break;
        case 1: // Music Volume
            s.musicVolume = std::clamp(s.musicVolume + delta * 10, 0, 100);
            m_sound.setMusicVolume(s.musicVolume);
            changed = true;
            break;
        case 2: // SFX Volume
            s.sfxVolume = std::clamp(s.sfxVolume + delta * 10, 0, 100);
            m_sound.setSfxVolume(s.sfxVolume);
            changed = true;
            break;
        case 3: // Fullscreen
            s.fullscreen = !s.fullscreen;
            createWindow();
            changed = true;
            break;
        case 4: // Bloom Shader
            s.bloomShader = !s.bloomShader;
            changed = true;
            break;
        case 5: // Screen Shake
            s.screenShake = !s.screenShake;
            changed = true;
            break;
        case 6: // Colorblind Symbols
            s.colorblindSymbols = !s.colorblindSymbols;
            changed = true;
            break;
        case 7: { // Cupid Skin
            int next = (s.selectedSkin + (delta >= 0 ? 1 : 3)) % 4;
            for (int tries = 0; tries < 4; ++tries) {
                if (m_save.isSkinUnlocked(next)) { s.selectedSkin = next; break; }
                next = (next + (delta >= 0 ? 1 : 3)) % 4;
            }
            m_cupid.skinIndex = s.selectedSkin;
            changed = true;
            break;
        }
        case 8: // Duel vs AI Bot
            s.duelVsBot = !s.duelVsBot;
            changed = true;
            break;
        case 9: // Back
            m_state = m_returnState;
            break;
        default: break;
    }
    if (changed) {
        m_sound.playHeartCaught();
        SaveManager::save(m_save);
    }
}

LevelConfig Game::buildLevelConfig(int levelNumber) const {
    const Language lg = m_save.settings.language;
    LevelConfig cfg;
    cfg.levelNumber = levelNumber;
    cfg.chapterLabel = loc(lg, "BÖLÜM ", "CHAPTER ") + std::to_string(levelNumber);

    switch (levelNumber) {
        case 1:
            cfg.title = loc(lg, "Uyanış Bahçesi", "Garden of Awakening");
            cfg.subtitle = loc(lg, "Hızlı kombo yap — AŞK ATEŞİ (2x Skor) açılır!",
                                   "Chain fast combos to ignite LOVE FEVER (2x Score)!");
            cfg.mechanicHint = loc(lg, "YENİ: [SPACE/SHIFT] Melek Atılması (Dash)! Hızlı komboyla AŞK ATEŞİ'ni yak!",
                                       "TIP: Press [SPACE/SHIFT] to Angel Dash! Chain matches to trigger LOVE FEVER!");
            cfg.introStory = {
                {SpeakerKind::Narrator, loc(lg, "ANLATICI", "NARRATOR"),
                 loc(lg, "Ayrılık Lordu Malakor, Ebedi Aşk Kristali'ni parçalayıp kalpleri sekiz büyülü diyara savurdu!",
                         "Lord Malakor the Heartbreaker shattered the Eternal Love Crystal across eight realms!")},
                {SpeakerKind::Malakor, "LORD MALAKOR",
                 loc(lg, "Zaman aleyhine işliyor Cupid! Süre dolmadan kalpleri kavuşturamazsan karanlık hepsini yutacak!",
                         "Time is against you, Cupid! Fail before the clock runs out and darkness claims them all!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Hızım ve atılma kanatlarımla bütün kalpleri kurtarıp Aşk Ateşi'ni yakacağım!",
                         "With my bow and Angel Dash, I will reunite every heart and ignite Love Fever!")}
            };
            cfg.timeLimit = 44.0f; cfg.colorCount = 3; cfg.totalPairs = 4;
            cfg.minSpeed = 62.0f; cfg.maxSpeed = 95.0f; cfg.minRadius = 26.0f; cfg.maxRadius = 32.0f;
            break;

        case 2:
            cfg.title = loc(lg, "Buzul Tapınak Sütunları", "Frozen Temple Pillars");
            cfg.subtitle = loc(lg, "Donmuş kalplerin buzunu önce okla veya çarparak kır!",
                                   "Shatter frozen hearts with your arrow first, then reel them in!");
            cfg.mechanicHint = loc(lg, "YENİ: BUZUL KALPLER! İlk ok darbesi buzu parçalar; sütunlardan sektir!",
                                       "NEW: FROZEN HEARTS! First arrow shatters the ice; bank off pillars for bonus!");
            cfg.introStory = {
                {SpeakerKind::Malakor, "LORD MALAKOR",
                 loc(lg, "Altın Tapınak'taki kalpleri soğuk büyüyle dondurdum! Sütunların ardında buz tutsunlar!",
                         "I froze the hearts of the Golden Temple! Let them stay trapped behind ancient pillars!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Önce okla buz kabuğunu kıracağım, sonra sütunlardan sektirip ruh eşlerine kavuşturacağım!",
                         "One arrow shatters the ice — then I'll ricochet them straight into their soulmates!")}
            };
            cfg.timeLimit = 52.0f; cfg.colorCount = 3; cfg.totalPairs = 5;
            cfg.minSpeed = 76.0f; cfg.maxSpeed = 115.0f; cfg.minRadius = 24.0f; cfg.maxRadius = 30.0f;
            cfg.frozenHeartCount = 4;
            break;

        case 3:
            cfg.title = loc(lg, "Girdap ve Kayan Kapılar", "Vortex & Sliding Gates");
            cfg.subtitle = loc(lg, "Çekim girdapları atışları büker, kapılar sürekli kayar!",
                                   "Wind vortices curve your shots while shadow gates slide!");
            cfg.mechanicHint = loc(lg, "YENİ: RÜZGAR GİRDABI! Girdabın içinden geçen kalpler ve oklar kavis çizer!",
                                       "NEW: WIND VORTEX! Hearts and arrows curve dynamically through swirling winds!");
            cfg.introStory = {
                {SpeakerKind::Narrator, loc(lg, "ANLATICI", "NARRATOR"),
                 loc(lg, "Zümrüt Gökyüzü Köprüsü'nde dev rüzgâr girdapları ve kayan kapılar yolu kesiyor.",
                         "Across the Emerald Skybridge, swirling wind vortices and sliding gates guard the pass.")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Girdabın dönüşünü avantajıma kullanıp kapıların etrafından falsolu atışlar yapacağım!",
                         "I'll bend my shots around the gates using the vortex swirl!")}
            };
            cfg.timeLimit = 56.0f; cfg.colorCount = 4; cfg.totalPairs = 6;
            cfg.minSpeed = 84.0f; cfg.maxSpeed = 128.0f; cfg.minRadius = 23.0f; cfg.maxRadius = 29.0f;
            cfg.frozenHeartCount = 2;
            break;

        case 4:
            cfg.title = loc(lg, "ARA BOSS: Gölge Komutanı Vex", "MINI-BOSS: Commander Vex");
            cfg.subtitle = loc(lg, "Kalpleri aşık et ve Aşk Işınıyla Komutan Vex'i alt et!",
                                   "Match hearts to fire Love Beams at Sniper Commander Vex!");
            cfg.mechanicHint = loc(lg, "ARA BOSS (360 HP): Lazer nişanlı okçudan sütunlarla siper al veya Dash yap!",
                                       "MINI-BOSS (360 HP): Dodge Vex's sniper volleys with cover & Dash, match hearts to strike!");
            cfg.introStory = {
                {SpeakerKind::Minion, loc(lg, "KOMUTAN VEX", "COMMANDER VEX"),
                 loc(lg, "Dur bakalım Cupid! Malakor'un en keskin okçusu benim. Bu ormandan sağ çıkamayacaksın!",
                         "Halt, Cupid! I am Commander Vex, sharpest archer of the Shadow Legion!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Sütunları siper alıp kalpleri eşleştireceğim — Aşk Işını kalkanını parçalayacak Vex!",
                         "I'll take cover behind the pillars and shatter your armor with pure Love Beams!")}
            };
            cfg.timeLimit = 72.0f; cfg.colorCount = 3; cfg.totalPairs = 4;
            cfg.minSpeed = 88.0f; cfg.maxSpeed = 132.0f; cfg.minRadius = 23.0f; cfg.maxRadius = 29.0f;
            cfg.blockerCount = 1;
            cfg.isBossLevel = true;
            cfg.bossKind = BossKind::CommanderVex;
            break;

        case 5:
            cfg.title = loc(lg, "Lanetli Fırtına Bulutları", "Cursed Storm Clouds");
            cfg.subtitle = loc(lg, "Saatli lanetli kalpleri patlamadan kurtar (+250 Bonus)!",
                                   "Save ticking cursed hearts before detonation (+250 Bonus)!");
            cfg.mechanicHint = loc(lg, "YENİ: LANETLİ SAATLİ KALPLER! Geri sayım 0 olmadan eşleştir, yoksa -5 sn çalar!",
                                       "NEW: CURSED HEARTS! Match them before the countdown hits 0 or lose 5 seconds!");
            cfg.introStory = {
                {SpeakerKind::Narrator, loc(lg, "ANLATICI", "NARRATOR"),
                 loc(lg, "Şimşekli fırtına bulutlarında Malakor bazı kalplere geri sayan ayrılık laneti yerleştirdi!",
                         "In the thunderclouds, Malakor placed ticking separation curses on helpless hearts!")},
                {SpeakerKind::Minion, loc(lg, "AYRILIK CİNİ", "DISRUPTOR IMP"),
                 loc(lg, "Kihihi! Ben kalpleri iterken bakalım o lanetli kalpleri patlamadan kurtarabilecek misin?",
                         "Hehehe! Try saving those cursed hearts while I scatter them apart!")}
            };
            cfg.timeLimit = 62.0f; cfg.colorCount = 4; cfg.totalPairs = 7;
            cfg.minSpeed = 96.0f; cfg.maxSpeed = 144.0f; cfg.minRadius = 22.0f; cfg.maxRadius = 28.0f;
            cfg.shyRatio = 0.35f; cfg.cursedPairCount = 2; cfg.bumperCount = 2;
            cfg.disruptorCount = 2; cfg.sniperCount = 1;
            break;

        case 6:
            cfg.title = loc(lg, "ARA BOSS: Portal Büyücüsü Nyx", "MINI-BOSS: Archmage Nyx");
            cfg.subtitle = loc(lg, "Portallardan atış yap ve ışınlanan Büyücü Nyx'i yen!",
                                   "Use teleport portals and blast Archmage Nyx with Love Beams!");
            cfg.mechanicHint = loc(lg, "YENİ: IŞINLANMA PORTALLARI + ARA BOSS (460 HP)! Portala attığın kalp hızlanarak çıkar!",
                                       "NEW: TELEPORT PORTALS + MINI-BOSS (460 HP)! Warp hearts across the arena!");
            cfg.introStory = {
                {SpeakerKind::Malakor, loc(lg, "BÜYÜCÜ NYX", "ARCHMAGE NYX"),
                 loc(lg, "Volkanik Boyut Kalesi'ne hoş geldin Cupid! Portallarım seni sonsuz bir labirente hapsedecek!",
                         "Welcome to the Obsidian Portal Citadel! My rifts will twist every shot you take!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Portallarını sana karşı kullanacağım Nyx! Altın Joker kalpler de yanımda!",
                         "I'll use your own portals for trick shots, Nyx!")}
            };
            cfg.timeLimit = 80.0f; cfg.colorCount = 4; cfg.totalPairs = 4;
            cfg.minSpeed = 98.0f; cfg.maxSpeed = 148.0f; cfg.minRadius = 22.0f; cfg.maxRadius = 28.0f;
            cfg.frozenHeartCount = 2; cfg.spawnWildcard = true;
            cfg.isBossLevel = true;
            cfg.bossKind = BossKind::ArchmageNyx;
            break;

        case 7:
            cfg.title = loc(lg, "Kızıl Tutulma Avlusu", "Blood-Moon Eclipse Courtyard");
            cfg.subtitle = loc(lg, "Nabızlı karanlık lazerler ve hücum eden Muhafızlar!",
                                   "Pulsing shadow lasers and charging Crimson Guards!");
            cfg.mechanicHint = loc(lg, "YENİ: KARANLIK LAZERLER! Lazer yanmadan önce uyarır; Dash ile içinden geç!",
                                       "NEW: SHADOW LASERS! Watch the warning line and Angel Dash straight through!");
            cfg.introStory = {
                {SpeakerKind::Malakor, "LORD MALAKOR",
                 loc(lg, "İki komutanımı da yendin demek! Karanlık lazerlerimi açın, elit Muhafızlarım hücum etsin!",
                         "You defeated both my lieutenants?! Activate the Eclipse Lasers — Guards, charge!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Lazer ritmini ezberle, hücumlardan Dash ile sıyrıl — taht odasına bir adım kaldı!",
                         "Time the lasers, Dash past the guards — Malakor's throne is right ahead!")}
            };
            cfg.timeLimit = 72.0f; cfg.colorCount = 5; cfg.totalPairs = 8;
            cfg.minSpeed = 112.0f; cfg.maxSpeed = 166.0f; cfg.minRadius = 21.0f; cfg.maxRadius = 27.0f;
            cfg.shyRatio = 0.35f; cfg.cursedPairCount = 1; cfg.frozenHeartCount = 2; cfg.spawnWildcard = true;
            cfg.chaserCount = 2; cfg.sniperCount = 1;
            break;

        case 8:
            cfg.title = loc(lg, "FİNAL: Lord Malakor'un Tahtı", "FINALE: Throne of Lord Malakor");
            cfg.subtitle = loc(lg, "3 Fazlı Baş Kötü! Kalpleri aşık et ve Aşk Işınıyla Malakor'u parçala!",
                                   "3-Phase Final Boss! Match hearts to unleash Love Beams on Malakor!");
            cfg.mechanicHint = loc(lg, "SON SAVAŞ (900 HP): Portalları ve siperleri kullan! Eşleşen her çift Malakor'u vurur!",
                                       "FINAL BOSS (900 HP): Use portals & cover! Every matched pair blasts Malakor!");
            cfg.introStory = {
                {SpeakerKind::Malakor, "LORD MALAKOR",
                 loc(lg, "Sonunda tahtıma ulaştın Cupid! Karanlık küreler, lanetli kalpler ve muhafızlarımla seni ezeceğim!",
                         "At last you stand before my throne, Cupid! My shadow magic will shatter your wings!")},
                {SpeakerKind::Cupid, "CUPID",
                 loc(lg, "Tüm diyarların kalpleri arkamda! Aşk Ateşi ve saf Aşk Işınıyla karanlığını dağıtacağım!",
                         "Every realm stands with me! Love Fever and pure Love Beams will melt your frozen heart!")},
                {SpeakerKind::Malakor, "LORD MALAKOR",
                 loc(lg, "Öyleyse son dans başlasın! GÖSTER BAKALIM AŞKIN GÜCÜNÜ!",
                         "Then let the final duel begin! SHOW ME THE POWER OF LOVE!")}
            };
            cfg.timeLimit = 110.0f; cfg.colorCount = 4; cfg.totalPairs = 4;
            cfg.minSpeed = 98.0f; cfg.maxSpeed = 148.0f; cfg.minRadius = 22.0f; cfg.maxRadius = 29.0f;
            cfg.shyRatio = 0.25f; cfg.spawnWildcard = true;
            cfg.isBossLevel = true;
            cfg.bossKind = BossKind::Malakor;
            break;

        default: {
            int extra = levelNumber - kCampaignLevels;
            cfg.chapterLabel = loc(lg, "SONSUZ BÖLÜM #", "ENDLESS WAVE #") + std::to_string(extra);
            cfg.title = loc(lg, "Kaotik Gökler #", "Chaotic Skies #") + std::to_string(extra);
            cfg.subtitle = loc(lg, "Tüm mekanikler devrede — yüksek skor ve yükseltme kartları!",
                                   "All hazards active — chase high scores with Roguelite upgrades!");
            cfg.timeLimit = std::max(54.0f, 70.0f - extra * 2.0f);
            cfg.colorCount = std::min(7, 5 + (extra >= 2 ? 1 : 0) + (extra >= 4 ? 1 : 0));
            cfg.totalPairs = std::min(11, 8 + extra);
            cfg.minSpeed = std::min(165.0f, 114.0f + extra * 7.0f);
            cfg.maxSpeed = std::min(230.0f, 170.0f + extra * 9.0f);
            cfg.minRadius = 20.0f; cfg.maxRadius = 27.0f;
            cfg.shyRatio = 0.40f; cfg.frozenHeartCount = 2 + (extra % 3);
            cfg.cursedPairCount = 1 + (extra >= 2 ? 1 : 0); cfg.spawnWildcard = true;
            cfg.blockerCount = 1; cfg.disruptorCount = 1;
            cfg.chaserCount = 1 + (extra >= 3 ? 1 : 0); cfg.sniperCount = 1 + (extra >= 2 ? 1 : 0);
            break;
        }
    }
    return cfg;
}

void Game::setupLevelArenaGeometry(int levelNumber) {
    m_staticObstacles.clear();
    m_movingObstacles.clear();
    m_bumpers.clear();
    m_vortices.clear();
    m_portals.clear();
    m_lasers.clear();

    const sf::Vector2f c{
        m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f,
        m_arenaBounds.position.y + m_arenaBounds.size.y * 0.5f
    };
    const bool cursed = (levelNumber >= 6);

    switch (levelNumber) {
        case 1: break;
        case 2:
            m_staticObstacles.push_back({sf::FloatRect({c.x - 285.0f, c.y - 135.0f}, {44.0f, 270.0f}), 0.0f, false});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 241.0f, c.y - 135.0f}, {44.0f, 270.0f}), 0.0f, false});
            m_staticObstacles.push_back({sf::FloatRect({c.x - 80.0f, c.y - 235.0f}, {160.0f, 34.0f}), 0.0f, false});
            m_staticObstacles.push_back({sf::FloatRect({c.x - 80.0f, c.y + 201.0f}, {160.0f, 34.0f}), 0.0f, false});
            break;
        case 3:
            m_vortices.push_back({{c.x - 190.0f, c.y}, 135.0f, 440.0f, 115.0f, 0.0f});
            m_vortices.push_back({{c.x + 190.0f, c.y}, 135.0f, -440.0f, 115.0f, math::PI});
            m_movingObstacles.push_back({{c.x, c.y - 210.0f}, {c.x, c.y + 210.0f}, {32.0f, 140.0f}, {c.x, c.y}, {0.0f, 0.0f}, 1.55f, 0.0f, 0.0f});
            m_movingObstacles.push_back({{c.x - 360.0f, c.y - 175.0f}, {c.x - 360.0f, c.y + 175.0f}, {28.0f, 120.0f}, {c.x - 360.0f, c.y}, {0.0f, 0.0f}, 1.4f, math::PI * 0.5f, 0.0f});
            m_movingObstacles.push_back({{c.x + 360.0f, c.y - 175.0f}, {c.x + 360.0f, c.y + 175.0f}, {28.0f, 120.0f}, {c.x + 360.0f, c.y}, {0.0f, 0.0f}, 1.4f, math::PI * 1.5f, 0.0f});
            break;
        case 4:
            // Commander Vex Mini-Boss cover pillars
            m_staticObstacles.push_back({sf::FloatRect({c.x - 310.0f, c.y + 40.0f}, {115.0f, 32.0f}), 0.0f, false});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 195.0f, c.y + 40.0f}, {115.0f, 32.0f}), 0.0f, false});
            m_movingObstacles.push_back({{c.x - 190.0f, c.y + 185.0f}, {c.x + 190.0f, c.y + 185.0f}, {135.0f, 24.0f}, {c.x, c.y + 185.0f}, {0.0f, 0.0f}, 1.4f, 0.0f, 0.0f});
            break;
        case 5:
            m_bumpers.push_back({{c.x - 285.0f, c.y - 80.0f}, 42.0f, 0.0f, 0.0f});
            m_bumpers.push_back({{c.x + 285.0f, c.y + 80.0f}, 42.0f, 0.0f, math::PI});
            m_vortices.push_back({{c.x, c.y}, 130.0f, 380.0f, 95.0f, 0.0f});
            m_staticObstacles.push_back({sf::FloatRect({c.x - 90.0f, c.y - 240.0f}, {180.0f, 30.0f}), 0.0f, false});
            m_staticObstacles.push_back({sf::FloatRect({c.x - 90.0f, c.y + 210.0f}, {180.0f, 30.0f}), 0.0f, false});
            break;
        case 6:
            // Archmage Nyx Portal Citadel
            m_staticObstacles.push_back({sf::FloatRect({c.x - 22.0f, c.y + 45.0f}, {44.0f, 155.0f}), 0.0f, cursed});
            m_portals.push_back({{c.x - 385.0f, c.y - 165.0f}, {c.x + 385.0f, c.y + 175.0f}, 32.0f, sf::Color(62, 232, 255), sf::Color(255, 192, 62), 0.0f, 0.0f, 0.0f});
            m_portals.push_back({{c.x - 385.0f, c.y + 175.0f}, {c.x + 385.0f, c.y - 165.0f}, 32.0f, sf::Color(225, 110, 255), sf::Color(86, 250, 165), 0.0f, 0.0f, math::PI});
            m_movingObstacles.push_back({{c.x - 210.0f, c.y + 25.0f}, {c.x - 210.0f, c.y + 175.0f}, {26.0f, 100.0f}, {c.x - 210.0f, c.y + 100.0f}, {0.0f, 0.0f}, 1.55f, 0.0f, 0.0f});
            m_movingObstacles.push_back({{c.x + 210.0f, c.y + 25.0f}, {c.x + 210.0f, c.y + 175.0f}, {26.0f, 100.0f}, {c.x + 210.0f, c.y + 100.0f}, {0.0f, 0.0f}, 1.55f, math::PI, 0.0f});
            break;
        case 7:
            m_staticObstacles.push_back({sf::FloatRect({c.x - 260.0f, c.y - 165.0f}, {52.0f, 52.0f}), 0.0f, cursed});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 208.0f, c.y - 165.0f}, {52.0f, 52.0f}), 0.0f, cursed});
            m_staticObstacles.push_back({sf::FloatRect({c.x - 260.0f, c.y + 113.0f}, {52.0f, 52.0f}), 0.0f, cursed});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 208.0f, c.y + 113.0f}, {52.0f, 52.0f}), 0.0f, cursed});
            m_lasers.push_back({{c.x - 208.0f, c.y - 139.0f}, {c.x + 208.0f, c.y - 139.0f}, 4.8f, 1.7f, 0.9f, 0.0f});
            m_lasers.push_back({{c.x - 208.0f, c.y + 139.0f}, {c.x + 208.0f, c.y + 139.0f}, 4.8f, 1.7f, 0.9f, 2.4f});
            m_movingObstacles.push_back({{c.x - 415.0f, c.y - 160.0f}, {c.x - 415.0f, c.y + 160.0f}, {26.0f, 130.0f}, {c.x - 415.0f, c.y}, {0.0f, 0.0f}, 1.85f, 0.0f, 0.0f});
            m_movingObstacles.push_back({{c.x + 415.0f, c.y - 160.0f}, {c.x + 415.0f, c.y + 160.0f}, {26.0f, 130.0f}, {c.x + 415.0f, c.y}, {0.0f, 0.0f}, 1.85f, math::PI, 0.0f});
            break;
        case 8:
            m_staticObstacles.push_back({sf::FloatRect({c.x - 325.0f, c.y + 72.0f}, {116.0f, 30.0f}), 0.0f, true});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 209.0f, c.y + 72.0f}, {116.0f, 30.0f}), 0.0f, true});
            m_movingObstacles.push_back({{c.x - 195.0f, c.y + 20.0f}, {c.x + 195.0f, c.y + 20.0f}, {145.0f, 24.0f}, {c.x, c.y + 20.0f}, {0.0f, 0.0f}, 1.55f, 0.0f, 0.0f});
            m_portals.push_back({{c.x - 470.0f, c.y + 175.0f}, {c.x + 470.0f, c.y - 60.0f}, 30.0f, sf::Color(62, 232, 255), sf::Color(255, 192, 62), 0.0f, 0.0f, 0.0f});
            break;
        default:
            m_staticObstacles.push_back({sf::FloatRect({c.x - 285.0f, c.y - 140.0f}, {48.0f, 48.0f}), 0.0f, true});
            m_staticObstacles.push_back({sf::FloatRect({c.x + 237.0f, c.y - 140.0f}, {48.0f, 48.0f}), 0.0f, true});
            m_lasers.push_back({{c.x - 237.0f, c.y - 116.0f}, {c.x + 237.0f, c.y - 116.0f}, 4.4f, 1.6f, 0.85f, 0.0f});
            m_vortices.push_back({{c.x, c.y + 85.0f}, 125.0f, 420.0f, 100.0f, 0.0f});
            m_portals.push_back({{c.x - 445.0f, c.y + 175.0f}, {c.x + 445.0f, c.y - 175.0f}, 30.0f, sf::Color(62, 232, 255), sf::Color(255, 192, 62), 0.0f, 0.0f, 0.0f});
            m_movingObstacles.push_back({{c.x - 190.0f, c.y + 210.0f}, {c.x + 190.0f, c.y + 210.0f}, {150.0f, 26.0f}, {c.x, c.y + 210.0f}, {0.0f, 0.0f}, 1.75f, 0.0f, 0.0f});
            break;
    }
}

void Game::loadLevel(int levelNumber, bool showStory) {
    m_duelMode = false;
    m_currentLevel = buildLevelConfig(levelNumber);
    m_storyLineIndex = 0;
    m_stateTimer = 0.0f;
    m_levelMatches = 0;
    m_levelWrongHits = 0;
    m_levelMaxCombo = 0;
    m_combo = 0;
    m_comboTimer = 0.0f;
    m_feverTimer = 0.0f;
    m_levelTimeRemaining = m_currentLevel.timeLimit + static_cast<float>(m_upgrades.chronoCrystal) * 10.0f;
    m_hitstopTimer = 0.0f;
    m_bossShieldHintShown = false;
    m_gameOverReason.clear();

    m_hearts.clear();
    m_minions.clear();
    m_darkOrbs.clear();
    m_loveBeams.clear();
    m_powerUps.clear();
    m_dashGhosts.clear();
    m_particles.clear();
    m_shockwaves.clear();
    m_floatingTexts.clear();

    int prevMaxHp = std::max(4, m_cupid.maxHp);
    m_cupid = Cupid{};
    m_cupid.playerIndex = 0;
    m_cupid.skinIndex = m_save.settings.selectedSkin;
    m_cupid.maxHp = prevMaxHp;
    m_cupid.hp = prevMaxHp;
    m_cupid.pos = {
        m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f,
        m_currentLevel.isBossLevel
            ? (m_arenaBounds.position.y + m_arenaBounds.size.y * 0.82f)
            : (m_arenaBounds.position.y + m_arenaBounds.size.y * 0.5f)
    };
    m_arrow = Arrow{};

    setupLevelArenaGeometry(levelNumber);
    updateObstacles(0.0f);

    // Setup Mini-Boss or Final Boss!
    Language lg = m_save.settings.language;
    m_boss = Boss{};
    if (m_currentLevel.isBossLevel) {
        m_boss.active = true;
        m_boss.kind = m_currentLevel.bossKind;
        m_boss.pos = {m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f, m_arenaBounds.position.y + 170.0f};
        m_boss.phase = 1;
        if (m_boss.kind == BossKind::CommanderVex) {
            m_boss.displayName = loc(lg, "KOMUTAN VEX — GÖLGE OKÇUSU", "COMMANDER VEX — SHADOW ARCHER");
            m_boss.hp = 360; m_boss.maxHp = 360; m_boss.radius = 40.0f;
            m_boss.orbCooldown = 1.6f; m_boss.pulseCooldown = 6.5f;
            m_boss.tauntText = loc(lg, "Hedef kilitlendi Cupid!", "Target locked, Cupid!");
            m_boss.tauntTimer = 3.0f;
        } else if (m_boss.kind == BossKind::ArchmageNyx) {
            m_boss.displayName = loc(lg, "BÜYÜCÜ NYX — PORTAL LORDU", "ARCHMAGE NYX — PORTAL MAGE");
            m_boss.hp = 460; m_boss.maxHp = 460; m_boss.radius = 42.0f;
            m_boss.orbCooldown = 1.9f; m_boss.pulseCooldown = 5.5f; m_boss.curseCooldown = 7.5f;
            m_boss.tauntText = loc(lg, "Boyutlar bana itaat eder!", "Dimensions obey my will!");
            m_boss.tauntTimer = 3.0f;
        } else {
            m_boss.displayName = loc(lg, "LORD MALAKOR — AYRILIK LORDU", "LORD MALAKOR — THE HEARTBREAKER");
            m_boss.hp = 900; m_boss.maxHp = 900; m_boss.radius = 50.0f;
            m_boss.orbCooldown = 1.9f; m_boss.ringCooldown = 6.5f; m_boss.pulseCooldown = 5.2f; m_boss.curseCooldown = 8.0f;
            m_boss.tauntText = loc(lg, "Zaman daralıyor Cupid!", "Time is running out, Cupid!");
            m_boss.tauntTimer = 3.4f;
        }
    }

    spawnHeartPairs(m_currentLevel.totalPairs, m_currentLevel.colorCount, levelNumber > 1,
                    m_currentLevel.frozenHeartCount, m_currentLevel.cursedPairCount,
                    m_currentLevel.spawnWildcard);

    for (int i = 0; i < m_currentLevel.blockerCount; ++i)   spawnMinion(MinionKind::Blocker, findSafeSpawnPos(24.0f, 185.0f));
    for (int i = 0; i < m_currentLevel.disruptorCount; ++i) spawnMinion(MinionKind::Disruptor, findSafeSpawnPos(24.0f, 200.0f));
    for (int i = 0; i < m_currentLevel.chaserCount; ++i)    spawnMinion(MinionKind::Chaser, findSafeSpawnPos(24.0f, 260.0f));
    for (int i = 0; i < m_currentLevel.sniperCount; ++i)    spawnMinion(MinionKind::Sniper, findSafeSpawnPos(24.0f, 250.0f));

    if (showStory && !m_currentLevel.introStory.empty()) {
        m_state = GameState::StoryIntro;
    } else {
        m_state = GameState::Playing;
        spawnFloatingText({m_cupid.pos.x, m_cupid.pos.y - 72.0f},
                          m_currentLevel.chapterLabel + ": " + m_currentLevel.title,
                          sf::Color(255, 225, 145), 26);
    }
    updateMusicSelection();
}

void Game::spawnHeartPairs(int pairCount, int colorCount, bool shuffleColors,
                           int frozenCount, int cursedPairs, bool addWildcardPair) {
    const int paletteSize = static_cast<int>(math::heartPalette().size());
    const int clampedColors = std::min(colorCount, paletteSize);

    std::vector<int> colorOrder(paletteSize);
    for (int i = 0; i < paletteSize; ++i) colorOrder[i] = i;
    if (shuffleColors) std::shuffle(colorOrder.begin(), colorOrder.end(), m_rng);

    int frozenLeft = frozenCount;
    int cursedPairsLeft = cursedPairs;

    for (int p = 0; p < pairCount; ++p) {
        bool isWildcardPair = (addWildcardPair && p == pairCount - 1);
        bool isCursedPair = (!isWildcardPair && cursedPairsLeft > 0);
        if (isCursedPair) cursedPairsLeft--;

        int colorIdx = colorOrder[p % clampedColors];
        float pairRadius = randFloat(m_currentLevel.minRadius, m_currentLevel.maxRadius);

        for (int copy = 0; copy < 2; ++copy) {
            Heart h;
            h.id = m_nextHeartId++;
            h.colorIndex = colorIdx;
            h.radius = math::clamp(pairRadius + randFloat(-2.0f, 2.0f),
                                   m_currentLevel.minRadius, m_currentLevel.maxRadius);
            float sizeNorm = (h.radius - m_currentLevel.minRadius) /
                             std::max(1.0f, m_currentLevel.maxRadius - m_currentLevel.minRadius);
            h.baseSpeed = math::lerp(m_currentLevel.maxSpeed, m_currentLevel.minSpeed, sizeNorm);
            h.pulsePhase = randFloat(0.0f, math::TWO_PI);
            h.shy = (!isWildcardPair && randFloat(0.0f, 1.0f) < m_currentLevel.shyRatio);
            h.wildcard = isWildcardPair;

            if (isCursedPair) { h.cursed = true; h.curseMaxTime = 14.5f; h.curseTimer = h.curseMaxTime; }
            else if (!isWildcardPair && frozenLeft > 0) { h.frozen = true; frozenLeft--; }

            h.pos = findSafeSpawnPos(h.radius, 105.0f);
            h.vel = math::fromAngle(randFloat(0.0f, math::TWO_PI)) * h.baseSpeed;
            h.scalePop = 0.25f;
            m_hearts.push_back(std::move(h));
        }
    }
}

void Game::spawnMinion(MinionKind kind, sf::Vector2f pos) {
    Minion m;
    m.id = m_nextMinionId++;
    m.kind = kind;
    m.pos = pos;
    m.animPhase = randFloat(0.0f, math::TWO_PI);

    if (kind == MinionKind::Blocker)       { m.radius = 22.0f; m.moveSpeed = 148.0f + m_currentLevel.levelNumber * 7.0f; m.actionCooldown = 2.8f; }
    else if (kind == MinionKind::Disruptor){ m.radius = 20.0f; m.moveSpeed = 165.0f + m_currentLevel.levelNumber * 7.0f; m.actionCooldown = randFloat(1.4f, 2.5f); }
    else if (kind == MinionKind::Chaser)   { m.radius = 23.0f; m.moveSpeed = 150.0f + m_currentLevel.levelNumber * 8.0f; m.actionCooldown = 1.6f; }
    else                                   { m.radius = 21.0f; m.moveSpeed = 128.0f + m_currentLevel.levelNumber * 6.0f; m.actionCooldown = randFloat(1.8f, 3.0f); }
    m_minions.push_back(m);
}

void Game::spawnDuelPowerUp() {
    if (m_powerUps.size() >= 2) return;
    PowerUp pu;
    pu.pos = findSafeSpawnPos(24.0f, 110.0f);
    pu.kind = static_cast<PowerUpKind>(randInt(0, 3));
    m_powerUps.push_back(pu);
}

sf::Vector2f Game::findSafeSpawnPos(float radius, float minCupidDist) {
    sf::Vector2f fallback{
        m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f,
        m_arenaBounds.position.y + m_arenaBounds.size.y * 0.5f
    };

    for (int attempt = 0; attempt < 110; ++attempt) {
        float pad = radius + 26.0f;
        sf::Vector2f cand{
            randFloat(m_arenaBounds.position.x + pad, m_arenaBounds.position.x + m_arenaBounds.size.x - pad),
            randFloat(m_arenaBounds.position.y + pad, m_arenaBounds.position.y + m_arenaBounds.size.y - pad)
        };

        if (math::distance(cand, m_cupid.pos) < radius + m_cupid.radius + minCupidDist) continue;
        if (m_duelMode && math::distance(cand, m_cupid2.pos) < radius + m_cupid2.radius + minCupidDist) continue;
        if (m_boss.active && math::distance(cand, m_boss.pos) < radius + m_boss.radius + 75.0f) continue;

        bool blocked = false;
        for (const auto& b : m_bumpers) if (math::distance(cand, b.pos) < radius + b.radius + 22.0f) { blocked = true; break; }
        if (blocked) continue;
        for (const auto& pr : m_portals)
            if (math::distance(cand, pr.posA) < radius + pr.radius + 24.0f || math::distance(cand, pr.posB) < radius + pr.radius + 24.0f) { blocked = true; break; }
        if (blocked) continue;
        for (const auto& obs : m_staticObstacles) {
            sf::FloatRect exp({obs.rect.position.x - radius - 14.0f, obs.rect.position.y - radius - 14.0f},
                              {obs.rect.size.x + (radius + 14.0f) * 2.0f, obs.rect.size.y + (radius + 14.0f) * 2.0f});
            if (exp.contains(cand)) { blocked = true; break; }
        }
        if (blocked) continue;
        for (const auto& mov : m_movingObstacles) {
            sf::FloatRect r = mov.rect();
            sf::FloatRect exp({r.position.x - radius - 14.0f, r.position.y - radius - 14.0f},
                              {r.size.x + (radius + 14.0f) * 2.0f, r.size.y + (radius + 14.0f) * 2.0f});
            if (exp.contains(cand)) { blocked = true; break; }
        }
        if (blocked) continue;
        for (const auto& h : m_hearts) if (h.alive && math::distance(cand, h.pos) < radius + h.radius + 18.0f) { blocked = true; break; }
        if (blocked) continue;
        for (const auto& min : m_minions) if (min.alive && math::distance(cand, min.pos) < radius + min.radius + 24.0f) { blocked = true; break; }
        if (blocked) continue;

        return cand;
    }
    return fallback;
}

void Game::pollGamepads(float /*dt*/) {
    m_padMove.fill({0.0f, 0.0f});
    sf::Joystick::update();

    for (unsigned int j = 0; j < 2; ++j) {
        if (!sf::Joystick::isConnected(j)) continue;
        float lx = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::X) / 100.0f;
        float ly = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::Y) / 100.0f;
        if (std::hypot(lx, ly) > 0.22f) m_padMove[j] = {lx, ly};

        float rx = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::U) / 100.0f;
        float ry = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::V) / 100.0f;
        if (std::hypot(rx, ry) < 0.25f) {
            rx = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::Z) / 100.0f;
            ry = sf::Joystick::getAxisPosition(j, sf::Joystick::Axis::R) / 100.0f;
        }

        bool fireNow    = sf::Joystick::isButtonPressed(j, 0) || sf::Joystick::isButtonPressed(j, 5); // A / RB
        bool releaseNow = sf::Joystick::isButtonPressed(j, 1); // B
        bool dashNow    = sf::Joystick::isButtonPressed(j, 2) || sf::Joystick::isButtonPressed(j, 4); // X / LB
        bool pauseNow   = sf::Joystick::isButtonPressed(j, 7); // Start

        auto& prev = m_padPrev[j];
        bool fireEdge = fireNow && !prev.fire;
        bool fireRel  = !fireNow && prev.fire;
        bool dashEdge = dashNow && !prev.dash;
        bool relEdge  = releaseNow && !prev.release;
        bool pauseEdge = pauseNow && !prev.pause;

        // Route controller 0 -> P1 (or P2 in Duel if only 1 pad connected and user wants)
        Cupid& targetCupid = (j == 1 && m_duelMode) ? m_cupid2 : m_cupid;
        Arrow& targetArrow = (j == 1 && m_duelMode) ? m_arrow2 : m_arrow;
        bool isP2 = (j == 1 && m_duelMode);
        bool fever = m_duelMode ? (m_duelStats[isP2 ? 1 : 0].feverTimer > 0.0f) : (m_feverTimer > 0.0f);

        if (std::hypot(rx, ry) > 0.28f && (m_state == GameState::Playing || m_state == GameState::DuelPlaying)) {
            targetCupid.aimAngle = std::atan2(ry, rx);
        }

        if (m_state == GameState::Playing || m_state == GameState::DuelPlaying) {
            if (fireEdge && targetCupid.stunTimer <= 0.0f) {
                if (targetCupid.heldHeartId != -1) { targetCupid.charging = true; targetCupid.chargeTime = 0.0f; }
                else if (targetArrow.state == ArrowState::Idle) fireArrowFor(targetCupid, targetArrow, fever);
            }
            if (fireRel && targetCupid.heldHeartId != -1 && targetCupid.charging) {
                launchHeldHeartFor(targetCupid, fever);
            }
            if (dashEdge) triggerDashFor(targetCupid, isP2, fever);
            if (relEdge && targetCupid.heldHeartId != -1) releaseHeldHeartFor(targetCupid);
            if (pauseEdge) { m_pausedReturnState = m_state; m_state = GameState::Paused; }
        } else if (m_state == GameState::Title && fireEdge) {
            startNewGame();
        } else if (m_state == GameState::Paused && (pauseEdge || fireEdge)) {
            m_state = m_pausedReturnState;
        }

        prev = {fireNow, dashNow, releaseNow, pauseNow};
    }
}

void Game::triggerDashFor(Cupid& cupid, bool isPlayer2, bool fever) {
    if (cupid.dashCooldown > 0.0f || cupid.dashTimer > 0.0f || cupid.stunTimer > 0.0f) return;

    sf::Vector2f moveDir{0.0f, 0.0f};
    if (!isPlayer2) {
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)))    moveDir.y -= 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)))  moveDir.y += 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)))  moveDir.x -= 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))) moveDir.x += 1.0f;
        moveDir += m_padMove[0];
    } else {
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))    moveDir.y -= 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))  moveDir.y += 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  moveDir.x -= 1.0f;
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) moveDir.x += 1.0f;
        moveDir += m_padMove[1];
    }

    cupid.dashDir = (math::lengthSq(moveDir) > 0.01f) ? math::normalize(moveDir) : math::fromAngle(cupid.aimAngle);
    cupid.dashTimer = Cupid::kDashDuration;
    float cdScale = (!m_duelMode) ? std::pow(0.72f, static_cast<float>(m_upgrades.flashWings)) : 1.0f;
    cupid.dashCooldown = Cupid::kDashCooldown * cdScale * (fever ? 0.72f : 1.0f);
    m_sound.playDash();

    sf::Color dustCol = isPlayer2 ? sf::Color(115, 240, 255)
                                  : (fever ? sf::Color(255, 224, 110) : sf::Color(255, 210, 245));
    for (int i = 0; i < 8; ++i) {
        Particle p;
        p.pos = cupid.pos;
        p.vel = -cupid.dashDir * randFloat(70.0f, 200.0f) + sf::Vector2f{randFloat(-60.0f, 60.0f), randFloat(-60.0f, 60.0f)};
        p.color = dustCol;
        p.size = randFloat(3.0f, 5.5f);
        p.lifetime = 0.34f;
        m_particles.push_back(p);
    }
}

void Game::handleEvents() {
    auto advanceStory = [this]() {
        if (m_storyLineIndex + 1 < m_currentLevel.introStory.size()) {
            m_storyLineIndex++;
            m_sound.playHeartCaught();
        } else {
            m_state = GameState::Playing;
            m_stateTimer = 0.0f;
            spawnFloatingText({m_cupid.pos.x, m_cupid.pos.y - 72.0f},
                              m_currentLevel.chapterLabel + ": " + m_currentLevel.title,
                              sf::Color(255, 225, 145), 26);
            updateMusicSelection();
        }
    };

    while (const auto event = m_window.pollEvent()) {
        if (event->is<sf::Event::Closed>()) { m_window.close(); return; }
        if (event->is<sf::Event::Resized>()) { applyWindowView(); }
        if (const auto* moved = event->getIf<sf::Event::MouseMoved>()) {
            m_mousePos = m_window.mapPixelToCoords(moved->position);
        }

        if (const auto* key = event->getIf<sf::Event::KeyPressed>()) {
            if (key->code == sf::Keyboard::Key::M) m_sound.toggleMute();

            if (m_state == GameState::Title) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) startNewGame();
                else if (key->code == sf::Keyboard::Key::V || key->code == sf::Keyboard::Key::Tab) startDuel(m_duelArenaIndex);
                else if (key->code == sf::Keyboard::Key::O) { m_returnState = GameState::Title; m_state = GameState::Settings; }
                else if (key->code == sf::Keyboard::Key::T) { m_returnState = GameState::Title; m_state = GameState::Achievements; }
                else if (key->code == sf::Keyboard::Key::B) { m_save.settings.duelVsBot = !m_save.settings.duelVsBot; SaveManager::save(m_save); m_sound.playHeartCaught(); }
                else if (key->code == sf::Keyboard::Key::Escape) m_window.close();
                else if (key->code >= sf::Keyboard::Key::Num1 && key->code <= sf::Keyboard::Key::Num8) {
                    int lvl = static_cast<int>(key->code) - static_cast<int>(sf::Keyboard::Key::Num1) + 1;
                    m_score = 0; m_combo = 0; m_maxCombo = 0; m_upgrades = RunUpgrades{}; m_cupid.maxHp = 4;
                    loadLevel(lvl, true);
                }
            } else if (m_state == GameState::Settings) {
                if (key->code == sf::Keyboard::Key::Escape) m_state = m_returnState;
                else if (key->code == sf::Keyboard::Key::Up || key->code == sf::Keyboard::Key::W)
                    m_settingsSelectedRow = (m_settingsSelectedRow + kSettingsRowCount - 1) % kSettingsRowCount;
                else if (key->code == sf::Keyboard::Key::Down || key->code == sf::Keyboard::Key::S)
                    m_settingsSelectedRow = (m_settingsSelectedRow + 1) % kSettingsRowCount;
                else if (key->code == sf::Keyboard::Key::Left || key->code == sf::Keyboard::Key::A)
                    adjustSetting(m_settingsSelectedRow, -1);
                else if (key->code == sf::Keyboard::Key::Right || key->code == sf::Keyboard::Key::D ||
                         key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space)
                    adjustSetting(m_settingsSelectedRow, +1);
            } else if (m_state == GameState::Achievements) {
                if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::Enter ||
                    key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::T) {
                    m_state = m_returnState;
                }
            } else if (m_state == GameState::UpgradePick) {
                if (key->code == sf::Keyboard::Key::Num1) applyUpgrade(m_upgradeChoices[0]);
                else if (key->code == sf::Keyboard::Key::Num2) applyUpgrade(m_upgradeChoices[1]);
                else if (key->code == sf::Keyboard::Key::Num3) applyUpgrade(m_upgradeChoices[2]);
            } else if (m_state == GameState::StoryIntro) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) advanceStory();
                else if (key->code == sf::Keyboard::Key::Escape) { m_state = GameState::Playing; m_stateTimer = 0.0f; updateMusicSelection(); }
            } else if (m_state == GameState::Playing) {
                if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::P) {
                    m_cupid.charging = false; m_cupid.chargeTime = 0.0f;
                    m_pausedReturnState = GameState::Playing; m_state = GameState::Paused;
                } else if (key->code == sf::Keyboard::Key::R) { loadLevel(m_currentLevel.levelNumber, false); }
                else if (key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::LShift ||
                         key->code == sf::Keyboard::Key::RShift) { triggerDashFor(m_cupid, false, m_feverTimer > 0.0f); }
                else if (key->code == sf::Keyboard::Key::E) { if (m_cupid.heldHeartId != -1) releaseHeldHeartFor(m_cupid); }
            } else if (m_state == GameState::DuelPlaying) {
                if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::P) {
                    m_cupid.charging = false; m_cupid2.charging = false;
                    m_pausedReturnState = GameState::DuelPlaying; m_state = GameState::Paused;
                } else if (key->code == sf::Keyboard::Key::R) { startDuel(m_duelArenaIndex); }
                else if (key->code == sf::Keyboard::Key::Tab) { startDuel((m_duelArenaIndex + 1) % 3); }
                else if (key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::LShift) {
                    triggerDashFor(m_cupid, false, m_duelStats[0].feverTimer > 0.0f);
                } else if (key->code == sf::Keyboard::Key::E) {
                    if (m_cupid.heldHeartId != -1) releaseHeldHeartFor(m_cupid);
                } else if (!m_save.settings.duelVsBot) {
                    if ((key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::L) && m_cupid2.stunTimer <= 0.0f) {
                        if (m_cupid2.heldHeartId != -1) { if (!m_cupid2.charging) { m_cupid2.charging = true; m_cupid2.chargeTime = 0.0f; } }
                        else if (m_arrow2.state == ArrowState::Idle) fireArrowFor(m_cupid2, m_arrow2, m_duelStats[1].feverTimer > 0.0f);
                    } else if (key->code == sf::Keyboard::Key::RShift || key->code == sf::Keyboard::Key::K) {
                        triggerDashFor(m_cupid2, true, m_duelStats[1].feverTimer > 0.0f);
                    } else if (key->code == sf::Keyboard::Key::Backspace || key->code == sf::Keyboard::Key::J) {
                        if (m_cupid2.heldHeartId != -1) releaseHeldHeartFor(m_cupid2);
                        else if (m_arrow2.state == ArrowState::Extending) m_arrow2.state = ArrowState::RetractingEmpty;
                    }
                }
            } else if (m_state == GameState::DuelResult && m_stateTimer > 0.45f) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::R)
                    startDuel(m_duelArenaIndex);
                else if (key->code == sf::Keyboard::Key::Tab) startDuel((m_duelArenaIndex + 1) % 3);
                else if (key->code == sf::Keyboard::Key::B) { m_save.settings.duelVsBot = !m_save.settings.duelVsBot; SaveManager::save(m_save); startDuel(m_duelArenaIndex); }
                else if (key->code == sf::Keyboard::Key::Escape) setupTitleDemo();
            } else if (m_state == GameState::Paused) {
                if (key->code == sf::Keyboard::Key::Escape || key->code == sf::Keyboard::Key::P) m_state = m_pausedReturnState;
                else if (key->code == sf::Keyboard::Key::O) { m_returnState = GameState::Paused; m_state = GameState::Settings; }
                else if (key->code == sf::Keyboard::Key::R) { if (m_duelMode) startDuel(m_duelArenaIndex); else loadLevel(m_currentLevel.levelNumber, false); }
                else if (key->code == sf::Keyboard::Key::Q) setupTitleDemo();
            } else if (m_state == GameState::LevelClear && m_stateTimer > 0.35f) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) {
                    rollUpgradeChoices();
                    m_state = GameState::UpgradePick;
                    m_stateTimer = 0.0f;
                } else if (key->code == sf::Keyboard::Key::R) loadLevel(m_currentLevel.levelNumber, false);
            } else if (m_state == GameState::GameOver && m_stateTimer > 0.35f) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space || key->code == sf::Keyboard::Key::R)
                    loadLevel(m_currentLevel.levelNumber, false);
                else if (key->code == sf::Keyboard::Key::Escape) setupTitleDemo();
            } else if (m_state == GameState::Victory && m_stateTimer > 0.5f) {
                if (key->code == sf::Keyboard::Key::Enter || key->code == sf::Keyboard::Key::Space) {
                    rollUpgradeChoices();
                    m_state = GameState::UpgradePick;
                    m_stateTimer = 0.0f;
                } else if (key->code == sf::Keyboard::Key::R) startNewGame();
                else if (key->code == sf::Keyboard::Key::Escape) setupTitleDemo();
            }
        }

        if (const auto* keyRel = event->getIf<sf::Event::KeyReleased>()) {
            if (m_state == GameState::DuelPlaying && !m_save.settings.duelVsBot &&
                (keyRel->code == sf::Keyboard::Key::Enter || keyRel->code == sf::Keyboard::Key::L)) {
                if (m_cupid2.heldHeartId != -1 && m_cupid2.charging)
                    launchHeldHeartFor(m_cupid2, m_duelStats[1].feverTimer > 0.0f);
            }
        }

        if (const auto* mb = event->getIf<sf::Event::MouseButtonPressed>()) {
            m_mousePos = m_window.mapPixelToCoords(mb->position);
            const float w = static_cast<float>(kWindowWidth);
            const float h = static_cast<float>(kWindowHeight);

            if (m_state == GameState::Title && mb->button == sf::Mouse::Button::Left) {
                const float cardTop = h * 0.5f - 285.0f;
                sf::FloatRect btn2P({w * 0.5f + 16.0f, cardTop + 444.0f}, {330.0f, 54.0f});
                sf::FloatRect btnSet({w * 0.5f - 346.0f, cardTop + 508.0f}, {220.0f, 38.0f});
                sf::FloatRect btnAch({w * 0.5f - 110.0f, cardTop + 508.0f}, {220.0f, 38.0f});
                sf::FloatRect btnBot({w * 0.5f + 126.0f, cardTop + 508.0f}, {220.0f, 38.0f});
                if (btn2P.contains(m_mousePos))      startDuel(m_duelArenaIndex);
                else if (btnSet.contains(m_mousePos)){ m_returnState = GameState::Title; m_state = GameState::Settings; }
                else if (btnAch.contains(m_mousePos)){ m_returnState = GameState::Title; m_state = GameState::Achievements; }
                else if (btnBot.contains(m_mousePos)){ m_save.settings.duelVsBot = !m_save.settings.duelVsBot; SaveManager::save(m_save); m_sound.playHeartCaught(); }
                else                                 startNewGame();
            } else if (m_state == GameState::Settings && mb->button == sf::Mouse::Button::Left) {
                const float startY = h * 0.5f - 205.0f;
                for (int r = 0; r < kSettingsRowCount; ++r) {
                    sf::FloatRect rowRect({w * 0.5f - 310.0f, startY + r * 43.0f}, {620.0f, 38.0f});
                    if (rowRect.contains(m_mousePos)) {
                        m_settingsSelectedRow = r;
                        int delta = (m_mousePos.x < w * 0.5f + 120.0f && (r == 1 || r == 2)) ? -1 : +1;
                        adjustSetting(r, delta);
                        break;
                    }
                }
            } else if (m_state == GameState::Achievements && mb->button == sf::Mouse::Button::Left) {
                m_state = m_returnState;
            } else if (m_state == GameState::UpgradePick && mb->button == sf::Mouse::Button::Left) {
                for (int k = 0; k < 3; ++k) {
                    float cx = w * 0.5f + (k - 1) * 280.0f;
                    sf::FloatRect cardRect({cx - 122.0f, h * 0.5f - 140.0f}, {244.0f, 290.0f});
                    if (cardRect.contains(m_mousePos)) { applyUpgrade(m_upgradeChoices[k]); break; }
                }
            } else if (m_state == GameState::StoryIntro && mb->button == sf::Mouse::Button::Left) {
                advanceStory();
            } else if (m_state == GameState::LevelClear && mb->button == sf::Mouse::Button::Left && m_stateTimer > 0.35f) {
                rollUpgradeChoices();
                m_state = GameState::UpgradePick;
                m_stateTimer = 0.0f;
            } else if (m_state == GameState::GameOver && mb->button == sf::Mouse::Button::Left && m_stateTimer > 0.35f) {
                loadLevel(m_currentLevel.levelNumber, false);
            } else if (m_state == GameState::DuelResult && mb->button == sf::Mouse::Button::Left && m_stateTimer > 0.45f) {
                startDuel(m_duelArenaIndex);
            } else if (m_state == GameState::Victory && mb->button == sf::Mouse::Button::Left && m_stateTimer > 0.5f) {
                rollUpgradeChoices();
                m_state = GameState::UpgradePick;
                m_stateTimer = 0.0f;
            } else if (m_state == GameState::Paused && mb->button == sf::Mouse::Button::Left) {
                m_state = m_pausedReturnState;
            } else if ((m_state == GameState::Playing || m_state == GameState::DuelPlaying) && m_cupid.stunTimer <= 0.0f) {
                bool fever1 = m_duelMode ? (m_duelStats[0].feverTimer > 0.0f) : (m_feverTimer > 0.0f);
                if (mb->button == sf::Mouse::Button::Left) {
                    if (m_cupid.heldHeartId != -1) { m_cupid.charging = true; m_cupid.chargeTime = 0.0f; }
                    else if (m_arrow.state == ArrowState::Idle) fireArrowFor(m_cupid, m_arrow, fever1);
                } else if (mb->button == sf::Mouse::Button::Right) {
                    if (m_cupid.heldHeartId != -1) releaseHeldHeartFor(m_cupid);
                    else if (m_arrow.state == ArrowState::Extending) m_arrow.state = ArrowState::RetractingEmpty;
                }
            }
        }

        if (const auto* mb = event->getIf<sf::Event::MouseButtonReleased>()) {
            m_mousePos = m_window.mapPixelToCoords(mb->position);
            if ((m_state == GameState::Playing || m_state == GameState::DuelPlaying) && mb->button == sf::Mouse::Button::Left) {
                if (m_cupid.heldHeartId != -1 && m_cupid.charging) {
                    bool fever1 = m_duelMode ? (m_duelStats[0].feverTimer > 0.0f) : (m_feverTimer > 0.0f);
                    launchHeldHeartFor(m_cupid, fever1);
                }
            }
        }
    }
}

void Game::update(float dt) {
    m_elapsedTime += dt;
    m_stateTimer += dt;
    m_sound.update();

    // Update achievement toast notifications in every state
    for (auto& t : m_toasts) t.age += dt;
    m_toasts.erase(std::remove_if(m_toasts.begin(), m_toasts.end(),
                                  [](const AchievementToast& t) { return t.age >= t.lifetime; }),
                   m_toasts.end());

    const auto theme = math::realmThemeForLevel(m_state == GameState::Title ? 1 : m_currentLevel.levelNumber);
    for (auto& star : m_stars) {
        star.twinklePhase += star.twinkleSpeed * dt;
        star.swayPhase += dt * 1.4f;
        if (theme.volcanicEmbers) {
            star.pos.y -= star.driftSpeed * 1.5f * dt;
            star.pos.x += std::sin(star.swayPhase) * 14.0f * dt;
            if (star.pos.y < -6.0f) { star.pos.y = static_cast<float>(kWindowHeight) + 6.0f; star.pos.x = randFloat(0.0f, static_cast<float>(kWindowWidth)); }
        } else {
            star.pos.y += star.driftSpeed * dt;
            star.pos.x += std::sin(star.swayPhase) * 10.0f * dt;
            if (star.pos.y > static_cast<float>(kWindowHeight) + 6.0f) { star.pos.y = -6.0f; star.pos.x = randFloat(0.0f, static_cast<float>(kWindowWidth)); }
        }
    }

    m_lightningFlash = std::max(0.0f, m_lightningFlash - dt * 3.8f);
    if (theme.stormyLightning && (m_state == GameState::Playing || m_state == GameState::DuelPlaying) &&
        randFloat(0.0f, 1.0f) < dt * 0.14f) {
        m_lightningFlash = randFloat(0.35f, 0.70f);
    }

    if (m_save.settings.screenShake && m_shakeIntensity > 0.1f) {
        m_shakeOffset = {randFloat(-m_shakeIntensity, m_shakeIntensity), randFloat(-m_shakeIntensity, m_shakeIntensity)};
        m_shakeIntensity *= std::pow(0.001f, dt);
    } else {
        m_shakeIntensity = 0.0f;
        m_shakeOffset = {0.0f, 0.0f};
    }

    if (m_state == GameState::Paused || m_state == GameState::Settings ||
        m_state == GameState::Achievements || m_state == GameState::UpgradePick) {
        return;
    }

    if (m_state == GameState::Title) {
        m_cupid.wingPhase += dt * 7.0f;
        m_cupid2.wingPhase += dt * 7.5f;
        m_cupid.aimAngle = math::angleOf(m_mousePos - m_cupid.pos);
        m_cupid2.aimAngle = math::angleOf(m_cupid.pos - m_cupid2.pos);
        updateHearts(dt);
        resolveHeartCollisions();
        updateEffects(dt);
        return;
    }

    if (m_state == GameState::StoryIntro) {
        m_cupid.wingPhase += dt * 6.0f;
        for (auto& h : m_hearts) h.pulsePhase += dt * 3.2f;
        for (auto& m : m_minions) m.animPhase += dt * 4.5f;
        for (auto& v : m_vortices) v.phase += dt * 2.5f;
        for (auto& p : m_portals) p.phase += dt * 2.5f;
        if (m_boss.active) m_boss.movePhase += dt * 1.0f;
        return;
    }

    if (m_state == GameState::Victory || m_state == GameState::DuelResult) {
        m_cupid.wingPhase += dt * 9.0f;
        m_cupid2.wingPhase += dt * 9.0f;
        updateEffects(dt);
        if (randFloat(0.0f, 1.0f) < dt * 2.8f) {
            const auto& pal = math::heartPalette()[randInt(0, 6)];
            spawnLoveBurst({randFloat(140.0f, kWindowWidth - 140.0f), randFloat(120.0f, kWindowHeight - 160.0f)},
                           pal.fill, pal.glow, 3);
        }
        return;
    }

    if (m_state == GameState::LevelClear || m_state == GameState::GameOver) {
        m_cupid.wingPhase += dt * 6.0f;
        updateEffects(dt);
        return;
    }

    if (m_hitstopTimer > 0.0f) {
        m_hitstopTimer = std::max(0.0f, m_hitstopTimer - dt);
        updateEffects(dt * 0.4f);
        return;
    }

    if (m_state == GameState::DuelPlaying) {
        updateDuel(dt);
        updateMusicSelection();
        return;
    }

    // 1P Campaign simulation
    if (m_combo > 0) {
        m_comboTimer -= dt;
        if (m_comboTimer <= 0.0f) { m_combo = 0; m_comboTimer = 0.0f; }
    }
    if (m_feverTimer > 0.0f) m_feverTimer = std::max(0.0f, m_feverTimer - dt);
    updateMusicSelection();

    m_levelTimeRemaining = std::max(0.0f, m_levelTimeRemaining - dt);
    if (m_levelTimeRemaining <= 0.0f) {
        m_gameOverReason = loc(m_save.settings.language,
                               "SÜRE DOLDU! Malakor'un laneti bu diyarı yuttu!",
                               "TIME'S UP! Malakor's shadow claimed this realm!");
        m_state = GameState::GameOver;
        m_stateTimer = 0.0f;
        m_cupid.charging = false;
        m_sound.playGameOver();
        return;
    }

    updateObstacles(dt);
    updateCupid(dt);
    updateArrow(dt);
    updateHearts(dt);
    updateMinions(dt);
    updateBoss(dt);
    updateProjectilesAndBeams(dt);
    resolveHeartCollisions();
    updateEffects(dt);

    if (m_cupid.hp <= 0) {
        m_gameOverReason = loc(m_save.settings.language,
                               "KALBİN KIRILDI! Karanlık güçler seni durdurdu...",
                               "HEARTBROKEN! The shadow forces overwhelmed you...");
        m_state = GameState::GameOver;
        m_stateTimer = 0.0f;
        m_cupid.charging = false;
        m_sound.playGameOver();
        return;
    }

    // Boss defeated or Chapter cleared
    if (m_boss.active) {
        if (m_boss.hp <= 0) {
            BossKind defeatedKind = m_boss.kind;
            m_boss.active = false;
            m_darkOrbs.clear();
            m_minions.clear();
            m_hearts.clear();
            m_score += (defeatedKind == BossKind::Malakor ? 2500 : 1000) + static_cast<int>(m_levelTimeRemaining * 18.0f);
            m_save.highScore = std::max(m_save.highScore, m_score);
            m_cupid.heldHeartId = -1;
            m_cupid.charging = false;
            m_arrow.state = ArrowState::Idle;
            m_stateTimer = 0.0f;

            int stars = (m_cupid.hp >= m_cupid.maxHp - 1 && m_levelTimeRemaining >= 15.0f) ? 3 : 2;
            m_lastLevelStars = stars;
            if (m_currentLevel.levelNumber >= 1 && m_currentLevel.levelNumber <= 8) {
                m_save.chapterStars[m_currentLevel.levelNumber - 1] =
                    std::max(m_save.chapterStars[m_currentLevel.levelNumber - 1], stars);
            }
            if (m_save.totalStars() >= 15) unlockAchievement(AchievementId::StarCollector);
            if (m_levelWrongHits == 0) unlockAchievement(AchievementId::PerfectChapter);

            if (defeatedKind == BossKind::Malakor) {
                unlockAchievement(AchievementId::MalakorVanquished);
                m_steam.submitLeaderboardScore("CampaignHighScore", m_score);
                m_state = GameState::Victory;
                m_sound.playVictory();
                addScreenShake(13.0f);
            } else {
                unlockAchievement(AchievementId::MiniBossSlayer);
                m_state = GameState::LevelClear;
                m_sound.playLevelClear();
                addScreenShake(10.0f);
            }
            SaveManager::save(m_save);
            for (int i = 0; i < 6; ++i) {
                const auto& entry = math::heartPalette()[i % 7];
                spawnLoveBurst(m_boss.pos + sf::Vector2f{randFloat(-120.0f, 120.0f), randFloat(-80.0f, 80.0f)},
                               entry.fill, entry.glow, 4);
            }
            updateMusicSelection();
        } else if (countAliveHearts() <= 2 && m_cupid.heldHeartId == -1) {
            int cursed = (m_boss.phase >= 2) ? 1 : 0;
            int frozen = (m_boss.phase >= 3 || m_boss.kind == BossKind::ArchmageNyx) ? 2 : 0;
            spawnHeartPairs(3, m_currentLevel.colorCount, true, frozen, cursed, m_boss.phase >= 2);
            spawnFloatingText({m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f,
                               m_arenaBounds.position.y + m_arenaBounds.size.y - 46.0f},
                              loc(m_save.settings.language, "YENİ KALPLER BELİRDİ!", "FRESH HEARTS SPAWNED!"),
                              sf::Color(255, 224, 145), 22);
        }
    } else if (countAliveHearts() == 0) {
        int timeBonus = static_cast<int>(m_levelTimeRemaining * 15.0f);
        int levelBonus = 250 * m_currentLevel.levelNumber;
        int perfectBonus = (m_levelWrongHits == 0) ? 300 : 0;
        m_score += levelBonus + timeBonus + perfectBonus;
        m_save.highScore = std::max(m_save.highScore, m_score);
        if (m_currentLevel.levelNumber > kCampaignLevels) {
            m_save.endlessBestLevel = std::max(m_save.endlessBestLevel, m_currentLevel.levelNumber - kCampaignLevels);
        }

        int stars = 1;
        if (m_levelTimeRemaining >= 10.0f || m_cupid.hp >= m_cupid.maxHp - 1) stars = 2;
        if (m_levelTimeRemaining >= 16.0f && m_cupid.hp >= m_cupid.maxHp - 1 && m_levelMaxCombo >= 3) stars = 3;
        m_lastLevelStars = stars;
        if (m_currentLevel.levelNumber >= 1 && m_currentLevel.levelNumber <= 8) {
            m_save.chapterStars[m_currentLevel.levelNumber - 1] =
                std::max(m_save.chapterStars[m_currentLevel.levelNumber - 1], stars);
        }

        if (m_levelWrongHits == 0) unlockAchievement(AchievementId::PerfectChapter);
        if (m_save.totalStars() >= 15) unlockAchievement(AchievementId::StarCollector);
        SaveManager::save(m_save);

        m_cupid.heldHeartId = -1;
        m_cupid.charging = false;
        m_arrow.state = ArrowState::Idle;
        m_state = GameState::LevelClear;
        m_stateTimer = 0.0f;
        m_sound.playLevelClear();
        updateMusicSelection();
    }
}

void Game::updateDuelBot(float dt) {
    if (m_cupid2.stunTimer > 0.0f) return;

    m_botDecisionTimer -= dt;
    sf::Vector2f desiredMove{0.0f, 0.0f};
    const Heart* held = findHeartById(m_cupid2.heldHeartId);

    // 1. Dodge active laser gates!
    for (const auto& l : m_lasers) {
        if (l.stateAt(m_elapsedTime) >= 1 && segmentCircleHit(l.start, l.end, m_cupid2.pos, 46.0f)) {
            triggerDashFor(m_cupid2, true, m_duelStats[1].feverTimer > 0.0f);
        }
    }

    // 2. Chase nearby power-up if available
    if (!m_powerUps.empty() && !held) {
        desiredMove = math::normalize(m_powerUps[0].pos - m_cupid2.pos);
    } else if (held) {
        // Find matching soulmate heart!
        const Heart* target = nullptr;
        float bestD = 1e9f;
        for (const auto& h : m_hearts) {
            if (!h.alive || h.id == held->id || h.state == HeartState::Held || h.frozen) continue;
            if (!held->wildcard && !h.wildcard && h.colorIndex != held->colorIndex) continue;
            float d = math::distance(m_cupid2.pos, h.pos);
            if (d < bestD) { bestD = d; target = &h; }
        }
        if (target) {
            float targetAng = math::angleOf(target->pos - m_cupid2.pos);
            m_cupid2.aimAngle += wrapAngleDiff(targetAng, m_cupid2.aimAngle) * math::clamp(dt * 12.0f, 0.0f, 1.0f);
            m_cupid2.lockTargetHeartId = target->id;
            if (bestD > 310.0f) desiredMove = math::normalize(target->pos - m_cupid2.pos);
            else if (bestD < 130.0f) desiredMove = -math::normalize(target->pos - m_cupid2.pos);

            if (!m_cupid2.charging && std::abs(wrapAngleDiff(targetAng, m_cupid2.aimAngle)) < 0.16f) {
                m_cupid2.charging = true;
                m_cupid2.chargeTime = 0.0f;
                m_botChargeTarget = randFloat(0.14f, 0.34f);
            } else if (m_cupid2.charging && m_cupid2.chargeTime >= m_botChargeTarget) {
                launchHeldHeartFor(m_cupid2, m_duelStats[1].feverTimer > 0.0f);
            }
        }
    } else {
        // Look for a grab-able heart (or steal P1's held heart if close!)
        const Heart* target = nullptr;
        float bestD = 1e9f;
        for (const auto& h : m_hearts) {
            if (!h.alive || h.state == HeartState::Pulled) continue;
            if (h.state == HeartState::Held && h.id != m_cupid.heldHeartId) continue;
            float d = math::distance(m_cupid2.pos, h.pos) + (h.frozen ? 110.0f : 0.0f);
            if (d < bestD) { bestD = d; target = &h; }
        }
        if (target) {
            float targetAng = math::angleOf(target->pos - m_cupid2.pos);
            m_cupid2.aimAngle += wrapAngleDiff(targetAng, m_cupid2.aimAngle) * math::clamp(dt * 11.0f, 0.0f, 1.0f);
            m_cupid2.lockTargetHeartId = target->id;
            if (bestD > 260.0f) desiredMove = math::normalize(target->pos - m_cupid2.pos);

            if (m_arrow2.state == ArrowState::Idle && m_botDecisionTimer <= 0.0f &&
                bestD < 520.0f && std::abs(wrapAngleDiff(targetAng, m_cupid2.aimAngle)) < 0.18f) {
                fireArrowFor(m_cupid2, m_arrow2, m_duelStats[1].feverTimer > 0.0f);
                m_botDecisionTimer = randFloat(0.45f, 0.85f);
            }
        }
    }

    if (math::lengthSq(desiredMove) > 0.01f && m_cupid2.dashTimer <= 0.0f) {
        m_cupid2.vel = math::lerp(m_cupid2.vel, desiredMove * 335.0f, math::clamp(dt * 6.0f, 0.0f, 1.0f));
    }
}

void Game::updatePowerUps(float dt) {
    m_powerUpSpawnTimer -= dt;
    if (m_powerUpSpawnTimer <= 0.0f) {
        m_powerUpSpawnTimer = randFloat(11.0f, 15.0f);
        spawnDuelPowerUp();
    }

    Language lg = m_save.settings.language;
    Cupid* players[2] = {&m_cupid, &m_cupid2};

    for (auto& pu : m_powerUps) {
        if (!pu.alive) continue;
        pu.age += dt;
        if (pu.age >= pu.lifetime) { pu.alive = false; continue; }

        for (int p = 0; p < 2; ++p) {
            if (math::distance(players[p]->pos, pu.pos) < players[p]->radius + pu.radius + 6.0f) {
                pu.alive = false;
                m_sound.playPowerUp();
                spawnLoveBurst(pu.pos, sf::Color(255, 224, 105), sf::Color(125, 245, 255), 2);
                if (pu.kind == PowerUpKind::SpeedBoost) {
                    players[p]->speedBoostTimer = 6.5f;
                    spawnFloatingText(pu.pos, loc(lg, "HIZ İKSİRİ!", "SPEED BOOST!"), sf::Color(115, 250, 215), 22);
                } else if (pu.kind == PowerUpKind::Magnet) {
                    players[p]->magnetBoostTimer = 6.5f;
                    spawnFloatingText(pu.pos, loc(lg, "MIKNATIS OKU!", "MAGNET ARROW!"), sf::Color(200, 155, 255), 22);
                } else if (pu.kind == PowerUpKind::RivalShock) {
                    Cupid* rival = players[1 - p];
                    rival->stunTimer = 1.6f;
                    if (rival->heldHeartId != -1) releaseHeldHeartFor(*rival);
                    m_duelStats[1 - p].combo = 0;
                    addScreenShake(6.5f);
                    spawnFloatingText(rival->pos + sf::Vector2f{0.0f, -26.0f},
                                      loc(lg, "AŞK ŞOKU!", "RIVAL SHOCKED!"), sf::Color(255, 115, 165), 23);
                } else {
                    m_duelStats[p].feverTimer = 6.5f;
                    m_sound.playFeverStart();
                    spawnFloatingText(pu.pos, loc(lg, "ANINDA AŞK ATEŞİ 2x!", "INSTANT FEVER 2x!"), sf::Color(255, 224, 95), 23);
                }
                break;
            }
        }
    }
    m_powerUps.erase(std::remove_if(m_powerUps.begin(), m_powerUps.end(), [](const PowerUp& p) { return !p.alive; }),
                     m_powerUps.end());
}

void Game::updateDuel(float dt) {
    for (int p = 0; p < 2; ++p) {
        if (m_duelStats[p].combo > 0) {
            m_duelStats[p].comboTimer -= dt;
            if (m_duelStats[p].comboTimer <= 0.0f) { m_duelStats[p].combo = 0; m_duelStats[p].comboTimer = 0.0f; }
        }
        if (m_duelStats[p].feverTimer > 0.0f) m_duelStats[p].feverTimer = std::max(0.0f, m_duelStats[p].feverTimer - dt);
    }

    if (!m_duelOvertime) {
        m_duelTimeRemaining = std::max(0.0f, m_duelTimeRemaining - dt);
        if (m_duelTimeRemaining <= 0.0f) {
            if (m_duelStats[0].score != m_duelStats[1].score) {
                m_duelWinner = (m_duelStats[0].score > m_duelStats[1].score) ? 0 : 1;
                if (m_duelWinner == 0 || !m_save.settings.duelVsBot) unlockAchievement(AchievementId::DuelChampion);
                m_state = GameState::DuelResult;
                m_stateTimer = 0.0f;
                m_sound.playVictory();
                addScreenShake(10.0f);
                return;
            } else {
                m_duelOvertime = true;
                m_sound.playFeverStart();
                spawnFloatingText({kWindowWidth * 0.5f, kWindowHeight * 0.42f},
                                  loc(m_save.settings.language,
                                      "BERABERLİK! ALTIN KALP UZATMASI — İLK EŞLEŞEN KAZANIR!",
                                      "TIE GAME! SUDDEN DEATH — NEXT MATCH WINS!"),
                                  sf::Color(255, 224, 95), 24);
            }
        }
    }

    for (auto& g : m_dashGhosts) g.age += dt;
    m_dashGhosts.erase(std::remove_if(m_dashGhosts.begin(), m_dashGhosts.end(),
                                      [](const DashGhost& g) { return g.age >= g.lifetime; }),
                       m_dashGhosts.end());

    updateObstacles(dt);
    updateCupidEntity(m_cupid, false, m_duelStats[0].feverTimer > 0.0f, dt);
    if (m_save.settings.duelVsBot) updateDuelBot(dt);
    updateCupidEntity(m_cupid2, true, m_duelStats[1].feverTimer > 0.0f, dt);

    sf::Vector2f cupDiff = m_cupid2.pos - m_cupid.pos;
    float cupDist = math::length(cupDiff);
    float cupMin = m_cupid.radius + m_cupid2.radius + 2.0f;
    if (cupDist < cupMin && cupDist > 0.01f) {
        sf::Vector2f n = cupDiff / cupDist;
        m_cupid.pos -= n * (cupMin - cupDist) * 0.5f;
        m_cupid2.pos += n * (cupMin - cupDist) * 0.5f;
    }

    updateArrowEntity(m_cupid, m_arrow, &m_cupid2, &m_arrow2, m_duelStats[0].feverTimer > 0.0f, dt);
    updateArrowEntity(m_cupid2, m_arrow2, &m_cupid, &m_arrow, m_duelStats[1].feverTimer > 0.0f, dt);
    updateHearts(dt);
    updatePowerUps(dt);
    resolveHeartCollisions();

    for (auto& h : m_hearts) {
        if (!h.alive || h.state != HeartState::Launched) continue;
        Cupid& rival = (h.lastOwner == 0) ? m_cupid2 : m_cupid;
        int attacker = h.lastOwner;
        if (rival.dashTimer > 0.0f || rival.stunTimer > 0.0f) continue;
        sf::Vector2f diff = rival.pos - h.pos;
        float d = math::length(diff);
        if (d < rival.radius + h.radius) {
            sf::Vector2f n = (d > 0.001f) ? (diff / d) : sf::Vector2f{1.0f, 0.0f};
            rival.stunTimer = 1.15f;
            rival.vel = n * 350.0f;
            rival.charging = false;
            if (rival.heldHeartId != -1) releaseHeldHeartFor(rival);
            m_duelStats[rival.playerIndex].combo = 0;
            m_duelStats[rival.playerIndex].comboTimer = 0.0f;

            m_duelStats[attacker].score += 50;
            m_duelStats[attacker].bonks++;
            h.vel = -n * math::length(h.vel) * 0.8f;
            h.pos = rival.pos - n * (rival.radius + h.radius + 2.0f);

            m_sound.playMinionStun();
            addScreenShake(5.5f);
            spawnBrokenBurst(rival.pos, sf::Color(255, 224, 105),
                             attacker == 0 ? sf::Color(255, 110, 170) : sf::Color(80, 230, 255));
            spawnFloatingText(rival.pos + sf::Vector2f{0.0f, -28.0f},
                              loc(m_save.settings.language, "SERSEMLEDİ! +50", "BONKED! +50"),
                              attacker == 0 ? sf::Color(255, 215, 130) : sf::Color(120, 245, 255), 21);
        }
    }

    if (countAliveHearts() <= 6) {
        spawnHeartPairs(3, 4, true, randInt(0, 2) == 0 ? 2 : 0, randInt(0, 3) == 0 ? 1 : 0, randInt(0, 2) == 0);
    }

    updateEffects(dt);
}

bool Game::resolveCircleRect(sf::Vector2f& pos, sf::Vector2f& vel, float radius,
                             const sf::FloatRect& rect, float restitution, bool reflectVel) {
    float closestX = math::clamp(pos.x, rect.position.x, rect.position.x + rect.size.x);
    float closestY = math::clamp(pos.y, rect.position.y, rect.position.y + rect.size.y);
    sf::Vector2f diff = pos - sf::Vector2f{closestX, closestY};
    float distSq = math::lengthSq(diff);
    if (distSq >= radius * radius) return false;

    sf::Vector2f normal{0.0f, -1.0f};
    float penetration = 0.0f;
    if (distSq > 1e-5f) {
        float dist = std::sqrt(distSq);
        normal = diff / dist;
        penetration = radius - dist;
    } else {
        float lp = pos.x - rect.position.x;
        float rp = (rect.position.x + rect.size.x) - pos.x;
        float tp = pos.y - rect.position.y;
        float bp = (rect.position.y + rect.size.y) - pos.y;
        float mn = std::min({lp, rp, tp, bp});
        if (mn == lp)      { normal = {-1.0f, 0.0f}; penetration = lp + radius; }
        else if (mn == rp) { normal = {1.0f, 0.0f};  penetration = rp + radius; }
        else if (mn == tp) { normal = {0.0f, -1.0f}; penetration = tp + radius; }
        else               { normal = {0.0f, 1.0f};  penetration = bp + radius; }
    }

    pos += normal * (penetration + 0.5f);
    if (reflectVel) {
        float vn = math::dot(vel, normal);
        if (vn < 0.0f) vel -= (1.0f + restitution) * vn * normal;
    }
    return true;
}

bool Game::pointHitsAnyObstacle(sf::Vector2f pt, float pad) {
    for (auto& obs : m_staticObstacles) {
        sf::FloatRect r({obs.rect.position.x - pad, obs.rect.position.y - pad},
                        {obs.rect.size.x + pad * 2.0f, obs.rect.size.y + pad * 2.0f});
        if (r.contains(pt)) { obs.hitFlash = 1.0f; return true; }
    }
    for (auto& mov : m_movingObstacles) {
        sf::FloatRect base = mov.rect();
        sf::FloatRect r({base.position.x - pad, base.position.y - pad},
                        {base.size.x + pad * 2.0f, base.size.y + pad * 2.0f});
        if (r.contains(pt)) { mov.hitFlash = 1.0f; return true; }
    }
    return false;
}

bool Game::segmentCircleHit(sf::Vector2f a, sf::Vector2f b, sf::Vector2f c, float r) const {
    sf::Vector2f ab = b - a;
    float lenSq = math::lengthSq(ab);
    if (lenSq < 1e-5f) return math::distance(a, c) <= r;
    float t = math::clamp(math::dot(c - a, ab) / lenSq, 0.0f, 1.0f);
    return math::distance(a + ab * t, c) <= r;
}

void Game::updateObstacles(float dt) {
    for (auto& obs : m_staticObstacles) obs.hitFlash = std::max(0.0f, obs.hitFlash - dt * 4.0f);
    for (auto& mov : m_movingObstacles) {
        mov.hitFlash = std::max(0.0f, mov.hitFlash - dt * 4.0f);
        float speedMult = (m_boss.active && m_boss.phase >= 2) ? (1.0f + 0.30f * (m_boss.phase - 1)) : 1.0f;
        sf::Vector2f prev = mov.currentCenter;
        mov.phase += mov.speed * speedMult * dt;
        mov.currentCenter = math::lerp(mov.startCenter, mov.endCenter, 0.5f + 0.5f * std::sin(mov.phase));
        if (dt > 1e-5f) mov.vel = (mov.currentCenter - prev) / dt;
    }
    for (auto& b : m_bumpers)  { b.bobPhase += dt * 2.2f; b.hitFlash = std::max(0.0f, b.hitFlash - dt * 3.5f); }
    for (auto& v : m_vortices) { v.phase += dt * (v.swirlStrength >= 0.0f ? 3.2f : -3.2f); }
    for (auto& p : m_portals)  { p.phase += dt * 3.5f; p.flashA = std::max(0.0f, p.flashA - dt * 3.5f); p.flashB = std::max(0.0f, p.flashB - dt * 3.5f); }
}

void Game::updateCupid(float dt) {
    for (auto& g : m_dashGhosts) g.age += dt;
    m_dashGhosts.erase(std::remove_if(m_dashGhosts.begin(), m_dashGhosts.end(),
                                      [](const DashGhost& g) { return g.age >= g.lifetime; }),
                       m_dashGhosts.end());
    updateCupidEntity(m_cupid, false, m_feverTimer > 0.0f, dt);
}

void Game::updateCupidEntity(Cupid& cupid, bool isPlayer2, bool fever, float dt) {
    cupid.invulnTimer = std::max(0.0f, cupid.invulnTimer - dt);
    cupid.hurtFlash = std::max(0.0f, cupid.hurtFlash - dt * 3.5f);
    cupid.dashCooldown = std::max(0.0f, cupid.dashCooldown - dt);
    cupid.stunTimer = std::max(0.0f, cupid.stunTimer - dt);
    cupid.speedBoostTimer = std::max(0.0f, cupid.speedBoostTimer - dt);
    cupid.magnetBoostTimer = std::max(0.0f, cupid.magnetBoostTimer - dt);
    if (!isPlayer2 || !m_save.settings.duelVsBot) cupid.lockTargetHeartId = -1;

    const bool botControlled = (isPlayer2 && m_duelMode && m_save.settings.duelVsBot);

    sf::Vector2f moveDir{0.0f, 0.0f};
    if (cupid.stunTimer <= 0.0f && !botControlled) {
        if (!isPlayer2) {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up)))    moveDir.y -= 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down)))  moveDir.y += 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left)))  moveDir.x -= 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) || (!m_duelMode && sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))) moveDir.x += 1.0f;
            moveDir += m_padMove[0];
        } else {
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up))    moveDir.y -= 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Down))  moveDir.y += 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))  moveDir.x -= 1.0f;
            if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right)) moveDir.x += 1.0f;
            moveDir += m_padMove[1];
        }
    }

    if (cupid.dashTimer > 0.0f) {
        cupid.dashTimer = std::max(0.0f, cupid.dashTimer - dt);
        cupid.vel = cupid.dashDir * (fever ? 1020.0f : 900.0f);
        m_dashGhosts.push_back({cupid.pos, cupid.aimAngle, cupid.playerIndex, 0.0f, 0.28f});
    } else if (cupid.stunTimer > 0.0f) {
        cupid.vel *= std::exp(-6.5f * dt);
    } else if (!botControlled) {
        float upgradeMult = (!m_duelMode) ? (1.0f + 0.14f * static_cast<float>(m_upgrades.flashWings)) : 1.0f;
        float boostMult = (cupid.speedBoostTimer > 0.0f) ? 1.32f : 1.0f;
        const float maxSpeed = (fever ? 475.0f : 395.0f) * upgradeMult * boostMult;
        constexpr float kAccel = 2900.0f;
        constexpr float kFriction = 11.0f;

        if (math::lengthSq(moveDir) > 0.01f) {
            if (math::lengthSq(moveDir) > 1.0f) moveDir = math::normalize(moveDir);
            cupid.vel += moveDir * kAccel * dt;
            float speed = math::length(cupid.vel);
            if (speed > maxSpeed) cupid.vel = (cupid.vel / speed) * maxSpeed;
        } else {
            cupid.vel *= std::exp(-kFriction * dt);
            if (math::lengthSq(cupid.vel) < 4.0f) cupid.vel = {0.0f, 0.0f};
        }
    }

    cupid.pos += cupid.vel * dt;

    for (const auto& obs : m_staticObstacles) resolveCircleRect(cupid.pos, cupid.vel, cupid.radius, obs.rect, 0.0f, false);
    for (const auto& mov : m_movingObstacles) {
        if (resolveCircleRect(cupid.pos, cupid.vel, cupid.radius, mov.rect(), 0.0f, false)) cupid.pos += mov.vel * dt * 0.45f;
    }
    for (const auto& b : m_bumpers) {
        sf::Vector2f diff = cupid.pos - b.pos;
        float dist = math::length(diff);
        if (dist < cupid.radius + b.radius && dist > 0.001f) cupid.pos = b.pos + (diff / dist) * (cupid.radius + b.radius);
    }

    if (cupid.dashTimer <= 0.0f) {
        for (const auto& laser : m_lasers) {
            if (laser.stateAt(m_elapsedTime) == 2 &&
                segmentCircleHit(laser.start, laser.end, cupid.pos, cupid.radius + 4.0f)) {
                sf::Vector2f dir = math::normalize(laser.end - laser.start);
                sf::Vector2f perp{-dir.y, dir.x};
                if (math::dot(cupid.pos - laser.start, perp) < 0.0f) perp = -perp;
                if (m_duelMode) {
                    if (cupid.stunTimer <= 0.0f) {
                        cupid.stunTimer = 0.9f; cupid.vel = perp * 340.0f;
                        if (cupid.heldHeartId != -1) releaseHeldHeartFor(cupid);
                        m_duelStats[cupid.playerIndex].combo = 0; m_duelStats[cupid.playerIndex].comboTimer = 0.0f;
                        m_sound.playCupidHurt();
                        spawnFloatingText(cupid.pos + sf::Vector2f{0.0f, -24.0f},
                                          loc(m_save.settings.language, "LAZER ÇARPTI!", "LASER HIT!"),
                                          sf::Color(255, 115, 155), 19);
                    }
                } else {
                    damageCupid(1, perp, loc(m_save.settings.language, "KARANLIK LAZER! -1 CAN", "SHADOW LASER! -1 HP"));
                }
            }
        }
    }

    const float pad = cupid.radius + 8.0f;
    cupid.pos.x = math::clamp(cupid.pos.x, m_arenaBounds.position.x + pad, m_arenaBounds.position.x + m_arenaBounds.size.x - pad);
    cupid.pos.y = math::clamp(cupid.pos.y, m_arenaBounds.position.y + pad, m_arenaBounds.position.y + m_arenaBounds.size.y - pad);

    if (!isPlayer2) {
        sf::Vector2f toMouse = m_mousePos - cupid.pos;
        if (math::lengthSq(toMouse) > 4.0f && !sf::Joystick::isConnected(0)) cupid.aimAngle = math::angleOf(toMouse);
        else if (math::lengthSq(toMouse) > 4.0f) cupid.aimAngle = math::angleOf(toMouse);
    } else if (!botControlled && cupid.stunTimer <= 0.0f) {
        bool moving = (math::lengthSq(moveDir) > 0.01f);
        float baseAngle = moving ? math::angleOf(moveDir) : cupid.aimAngle;

        const Heart* held = findHeartById(cupid.heldHeartId);
        const Heart* bestHeart = nullptr;
        float bestScore = 1e9f;
        const float maxCone = held ? 1.05f : 0.95f;

        for (const auto& h : m_hearts) {
            if (!h.alive || h.state == HeartState::Held || h.state == HeartState::Pulled) continue;
            if (held) {
                if (h.frozen) continue;
                if (!held->wildcard && !h.wildcard && h.colorIndex != held->colorIndex) continue;
            }
            sf::Vector2f toH = h.pos - cupid.pos;
            float dist = math::length(toH);
            if (dist < 10.0f || dist > 680.0f) continue;
            float angDiff = std::abs(wrapAngleDiff(math::angleOf(toH), baseAngle));
            if (moving && angDiff > maxCone) continue;
            float score = dist + angDiff * 240.0f + (h.frozen ? 90.0f : 0.0f);
            if (score < bestScore) { bestScore = score; bestHeart = &h; }
        }

        float desiredAngle = baseAngle;
        if (bestHeart) { desiredAngle = math::angleOf(bestHeart->pos - cupid.pos); cupid.lockTargetHeartId = bestHeart->id; }
        cupid.aimAngle += wrapAngleDiff(desiredAngle, cupid.aimAngle) * math::clamp(dt * 15.0f, 0.0f, 1.0f);
    }

    float speedRatio = math::clamp(math::length(cupid.vel) / 420.0f, 0.0f, 1.0f);
    cupid.wingPhase += dt * (8.0f + speedRatio * 9.0f + (fever ? 4.0f : 0.0f));
    cupid.recoil = std::max(0.0f, cupid.recoil - dt * 5.5f);

    if (cupid.heldHeartId != -1 && cupid.charging) {
        cupid.chargeTime = std::min(Cupid::kMaxCharge, cupid.chargeTime + dt);
    }
}

void Game::shatterHeartIce(Heart& h) {
    if (!h.frozen) return;
    h.frozen = false;
    h.scalePop = 1.32f;
    if (!m_duelMode) m_score += 40;
    unlockAchievement(AchievementId::IceBreaker);
    m_sound.playIceShatter();
    addScreenShake(4.2f);
    spawnIceBurst(h.pos);
    spawnFloatingText(h.pos + sf::Vector2f{0.0f, -18.0f},
                      loc(m_save.settings.language, "BUZ KIRILDI!", "ICE SHATTERED!"),
                      sf::Color(165, 245, 255), 19);
}

void Game::damageCupid(int amount, sf::Vector2f knockDir, const std::string& reason) {
    if (m_cupid.invulnTimer > 0.0f || m_cupid.dashTimer > 0.0f || m_state != GameState::Playing) return;

    m_cupid.hp = std::max(0, m_cupid.hp - amount);
    m_cupid.invulnTimer = 1.35f;
    m_cupid.hurtFlash = 1.0f;
    m_cupid.vel = math::normalize(knockDir) * 340.0f;
    m_combo = 0; m_comboTimer = 0.0f;
    if (m_cupid.heldHeartId != -1) releaseHeldHeartFor(m_cupid);

    m_sound.playCupidHurt();
    addScreenShake(8.5f);
    spawnBrokenBurst(m_cupid.pos, sf::Color(255, 80, 120), sf::Color(180, 70, 220));
    spawnFloatingText(m_cupid.pos + sf::Vector2f{0.0f, -26.0f}, reason, sf::Color(255, 105, 130), 22);
}

void Game::stunMinion(Minion& m, float duration, sf::Vector2f knockDir) {
    m.stunTimer = std::max(m.stunTimer, duration);
    m.telegraphTimer = 0.0f;
    m.hitFlash = 1.0f;
    m.vel = math::normalize(knockDir) * 260.0f;
    m_sound.playMinionStun();
    addScreenShake(3.5f);
    spawnDarkBurst(m.pos, sf::Color(255, 224, 110), 10);
    spawnFloatingText(m.pos + sf::Vector2f{0.0f, -20.0f},
                      loc(m_save.settings.language, "SERSEMLEDİ!", "STUNNED!"), sf::Color(255, 232, 125), 18);
}

void Game::fireArrowFor(Cupid& cupid, Arrow& arrow, bool fever) {
    arrow.state = ArrowState::Extending;
    arrow.dir = math::fromAngle(cupid.aimAngle);
    arrow.tip = cupid.pos + arrow.dir * (cupid.radius + 14.0f);
    arrow.distanceTraveled = 0.0f;
    arrow.hookedHeartId = -1;
    arrow.ropeWavePhase = 0.0f;
    cupid.recoil = 1.0f;
    m_sound.playBowShoot();

    sf::Color sparkCol = (cupid.playerIndex == 1) ? sf::Color(115, 240, 255)
                                                  : (fever ? sf::Color(255, 195, 120) : sf::Color(255, 228, 130));
    for (int i = 0; i < 6; ++i) {
        Particle p;
        p.pos = arrow.tip;
        p.vel = math::fromAngle(cupid.aimAngle + randFloat(-0.45f, 0.45f)) * randFloat(70.0f, 190.0f);
        p.color = sparkCol; p.size = randFloat(2.5f, 4.5f); p.lifetime = randFloat(0.2f, 0.38f);
        m_particles.push_back(p);
    }
}

void Game::updateArrow(float dt) {
    updateArrowEntity(m_cupid, m_arrow, nullptr, nullptr, m_feverTimer > 0.0f, dt);
}

void Game::updateArrowEntity(Cupid& cupid, Arrow& arrow, Cupid* rival, Arrow* rivalArrow, bool fever, float dt) {
    arrow.ropeWavePhase += dt * 24.0f;
    if (arrow.state == ArrowState::Idle) return;

    float swiftMult = (!m_duelMode) ? (1.0f + 0.28f * static_cast<float>(m_upgrades.swiftArrow)) : 1.0f;
    float boostMult = (cupid.speedBoostTimer > 0.0f) ? 1.25f : 1.0f;
    const float arrowSpd = arrow.speed * (fever ? 1.22f : 1.0f) * swiftMult * boostMult;
    const float hookPad = 10.0f
        + ((!m_duelMode) ? static_cast<float>(m_upgrades.magneticTether) * 9.0f : 0.0f)
        + ((cupid.magnetBoostTimer > 0.0f) ? 18.0f : 0.0f);

    if (arrow.state == ArrowState::Extending) {
        constexpr int kSubsteps = 5;
        float subDt = dt / static_cast<float>(kSubsteps);
        float stepDist = arrowSpd * subDt;

        for (int step = 0; step < kSubsteps; ++step) {
            for (const auto& v : m_vortices) {
                sf::Vector2f rel = arrow.tip - v.pos;
                float d = math::length(rel);
                if (d < v.radius && d > 8.0f) {
                    sf::Vector2f tang{-rel.y / d, rel.x / d};
                    arrow.dir = math::normalize(arrow.dir + tang * (v.swirlStrength >= 0.0f ? 2.1f : -2.1f) * subDt);
                }
            }

            arrow.tip += arrow.dir * stepDist;
            arrow.distanceTraveled += stepDist;

            if (rival) {
                Heart* rivalHeld = findHeartById(rival->heldHeartId);
                bool hitRivalHeld = (rivalHeld && rivalHeld->alive &&
                                     math::distance(arrow.tip, rivalHeld->pos) <= rivalHeld->radius + hookPad);
                bool hitRivalBody = (rival->dashTimer <= 0.0f &&
                                     math::distance(arrow.tip, rival->pos) <= rival->radius + 8.0f);

                if ((hitRivalHeld || hitRivalBody) && rivalHeld && rivalHeld->alive) {
                    rival->heldHeartId = -1; rival->charging = false; rival->chargeTime = 0.0f;
                    rival->vel += arrow.dir * 180.0f;
                    arrow.state = ArrowState::ReelingHeart;
                    arrow.hookedHeartId = rivalHeld->id;
                    rivalHeld->state = HeartState::Pulled;
                    rivalHeld->lastOwner = cupid.playerIndex;
                    rivalHeld->scalePop = 1.32f;

                    m_duelStats[cupid.playerIndex].score += 75;
                    m_duelStats[cupid.playerIndex].steals++;
                    unlockAchievement(AchievementId::HeartThief);
                    m_sound.playArrowLatch();
                    addScreenShake(4.8f);
                    spawnFloatingText(rivalHeld->pos + sf::Vector2f{0.0f, -24.0f},
                                      loc(m_save.settings.language, "KALP ÇALINDI! +75", "HEART STOLEN! +75"),
                                      cupid.playerIndex == 0 ? sf::Color(255, 224, 115) : sf::Color(115, 245, 255), 22);
                    return;
                } else if (hitRivalBody) {
                    rival->vel += arrow.dir * 240.0f;
                    rival->stunTimer = std::max(rival->stunTimer, 0.45f);
                    if (rivalArrow && rivalArrow->state == ArrowState::ReelingHeart) {
                        if (Heart* rHook = findHeartById(rivalArrow->hookedHeartId)) { rHook->state = HeartState::Floating; rHook->vel = arrow.dir * 180.0f; }
                        rivalArrow->state = ArrowState::RetractingEmpty; rivalArrow->hookedHeartId = -1;
                    }
                    m_sound.playMinionStun();
                    arrow.state = ArrowState::RetractingEmpty;
                    return;
                }
            }

            Heart* hitHeart = nullptr;
            float bestDist = 1e9f;
            for (auto& h : m_hearts) {
                if (!h.alive || h.state == HeartState::Held || h.state == HeartState::Pulled) continue;
                float d = math::distance(arrow.tip, h.pos);
                if (d <= h.radius + hookPad && d < bestDist) { bestDist = d; hitHeart = &h; }
            }

            if (hitHeart) {
                if (hitHeart->frozen) {
                    shatterHeartIce(*hitHeart);
                    if (m_duelMode) m_duelStats[cupid.playerIndex].score += 40;
                    arrow.state = ArrowState::RetractingEmpty;
                    return;
                }
                arrow.state = ArrowState::ReelingHeart;
                arrow.hookedHeartId = hitHeart->id;
                hitHeart->state = HeartState::Pulled;
                hitHeart->lastOwner = cupid.playerIndex;
                hitHeart->launchTimer = 0.0f; hitHeart->wallBounces = 0; hitHeart->portalWarped = false;
                hitHeart->scalePop = 1.28f;
                m_hitstopTimer = 0.022f; addScreenShake(2.8f); m_sound.playArrowLatch();

                const auto& pal = math::heartPalette()[hitHeart->colorIndex];
                for (int i = 0; i < 10; ++i) {
                    Particle p{arrow.tip, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(70.0f, 220.0f),
                               (i % 2 == 0) ? sf::Color(255, 225, 120) : pal.glow, randFloat(3.0f, 5.5f), 0.0f, randFloat(0.25f, 0.45f)};
                    m_particles.push_back(p);
                }
                return;
            }

            for (auto& min : m_minions) {
                if (!min.alive) continue;
                if (math::distance(arrow.tip, min.pos) <= min.radius + 8.0f) {
                    stunMinion(min, 1.55f, arrow.dir);
                    arrow.state = ArrowState::RetractingEmpty;
                    return;
                }
            }

            if (m_boss.active && math::distance(arrow.tip, m_boss.pos) <= m_boss.radius + 6.0f) {
                m_boss.hitFlash = 0.7f; m_sound.playWallBounce();
                spawnDarkBurst(arrow.tip, sf::Color(200, 120, 255), 8);
                if (!m_bossShieldHintShown) {
                    m_bossShieldHintShown = true;
                    spawnFloatingText(m_boss.pos + sf::Vector2f{0.0f, -58.0f},
                                      loc(m_save.settings.language, "KALPLERİ EŞLEŞTİRİP AŞK IŞINIYLA VUR!", "MATCH HEARTS TO FIRE LOVE BEAMS!"),
                                      sf::Color(255, 224, 120), 19);
                }
                arrow.state = ArrowState::RetractingEmpty;
                return;
            }

            for (const auto& laser : m_lasers) {
                if (laser.stateAt(m_elapsedTime) == 2 && segmentCircleHit(laser.start, laser.end, arrow.tip, 7.0f)) {
                    m_sound.playWallBounce(); spawnDarkBurst(arrow.tip, sf::Color(255, 85, 165), 8);
                    arrow.state = ArrowState::RetractingEmpty;
                    return;
                }
            }

            bool blocked = pointHitsAnyObstacle(arrow.tip, 4.0f);
            if (!blocked) {
                for (auto& b : m_bumpers)
                    if (math::distance(arrow.tip, b.pos) <= b.radius + 4.0f) { b.hitFlash = 1.0f; blocked = true; break; }
            }
            if (blocked || !m_arenaBounds.contains(arrow.tip) || arrow.distanceTraveled >= arrow.maxRange) {
                if (blocked) { m_sound.playWallBounce(); spawnDarkBurst(arrow.tip, sf::Color(255, 220, 150), 6); }
                arrow.state = ArrowState::RetractingEmpty;
                return;
            }
        }
    } else if (arrow.state == ArrowState::RetractingEmpty) {
        sf::Vector2f toCupid = cupid.pos - arrow.tip;
        float dist = math::length(toCupid);
        float retractStep = 2050.0f * swiftMult * dt;
        if (dist <= retractStep + cupid.radius) arrow.state = ArrowState::Idle;
        else arrow.tip += (toCupid / dist) * retractStep;
    } else if (arrow.state == ArrowState::ReelingHeart) {
        Heart* hooked = findHeartById(arrow.hookedHeartId);
        if (!hooked || !hooked->alive) { arrow.state = ArrowState::Idle; arrow.hookedHeartId = -1; return; }

        sf::Vector2f targetPos = heldHeartPositionFor(cupid);
        sf::Vector2f toTarget = targetPos - hooked->pos;
        float dist = math::length(toTarget);
        float reelStep = (fever ? 1320.0f : 1160.0f) * swiftMult * dt;

        if (dist <= reelStep + 14.0f) {
            hooked->pos = targetPos; hooked->vel = {0.0f, 0.0f};
            hooked->state = HeartState::Held; hooked->lastOwner = cupid.playerIndex;
            hooked->scalePop = 1.24f; hooked->trail.clear();
            cupid.heldHeartId = hooked->id;
            arrow.state = ArrowState::Idle; arrow.hookedHeartId = -1;
            m_sound.playHeartCaught();
        } else {
            sf::Vector2f stepDir = toTarget / dist;
            hooked->pos += stepDir * reelStep; hooked->vel = stepDir * 1160.0f; arrow.tip = hooked->pos;
            if (randFloat(0.0f, 1.0f) < 0.55f) {
                m_particles.push_back({hooked->pos + sf::Vector2f{randFloat(-8.0f, 8.0f), randFloat(-8.0f, 8.0f)},
                                       -stepDir * randFloat(30.0f, 90.0f),
                                       (cupid.playerIndex == 1) ? sf::Color(115, 240, 255) : sf::Color(255, 224, 130),
                                       randFloat(2.5f, 4.5f), 0.0f, randFloat(0.22f, 0.4f)});
            }
        }
    }
}

void Game::launchHeldHeartFor(Cupid& cupid, bool fever) {
    Heart* held = findHeartById(cupid.heldHeartId);
    cupid.heldHeartId = -1;
    float chargeRatio = math::clamp(cupid.chargeTime / Cupid::kMaxCharge, 0.0f, 1.0f);
    cupid.charging = false; cupid.chargeTime = 0.0f;
    if (!held || !held->alive) return;

    sf::Vector2f dir = math::fromAngle(cupid.aimAngle);
    float launchSpeed = math::lerp(800.0f, 1300.0f, chargeRatio) * (fever ? 1.12f : 1.0f);

    held->pos = heldHeartPositionFor(cupid);
    held->vel = dir * launchSpeed;
    held->state = HeartState::Launched;
    held->lastOwner = cupid.playerIndex;
    held->launchTimer = math::lerp(1.95f, 2.75f, chargeRatio);
    held->wallBounces = 0; held->portalWarped = false;
    held->scalePop = 1.25f + chargeRatio * 0.15f;
    held->trail.clear();

    cupid.recoil = 0.9f + chargeRatio * 0.4f;
    cupid.vel -= dir * (65.0f + chargeRatio * 75.0f);
    addScreenShake(2.5f + chargeRatio * 3.0f);
    m_sound.playHeartLaunch(chargeRatio);

    const auto& pal = math::heartPalette()[held->colorIndex];
    for (int i = 0; i < 10; ++i) {
        m_particles.push_back({held->pos,
                               math::fromAngle(cupid.aimAngle + math::PI + randFloat(-0.6f, 0.6f)) * randFloat(60.0f, 200.0f),
                               held->wildcard ? sf::Color(255, 230, 120) : (i % 2 == 0 ? pal.glow : sf::Color(255, 232, 160)),
                               randFloat(3.0f, 5.5f), 0.0f, randFloat(0.25f, 0.5f)});
    }
}

void Game::releaseHeldHeartFor(Cupid& cupid) {
    Heart* held = findHeartById(cupid.heldHeartId);
    cupid.heldHeartId = -1; cupid.charging = false; cupid.chargeTime = 0.0f;
    if (!held || !held->alive) return;
    held->vel = math::fromAngle(cupid.aimAngle) * held->baseSpeed;
    held->state = HeartState::Floating; held->launchTimer = 0.0f; held->wallBounces = 0;
    m_sound.playHeartCaught();
}

void Game::updateHearts(float dt) {
    bool anyFever = m_duelMode
        ? (m_duelStats[0].feverTimer > 0.0f || m_duelStats[1].feverTimer > 0.0f)
        : (m_feverTimer > 0.0f);

    for (auto& h : m_hearts) {
        if (!h.alive) continue;

        h.portalCooldown = std::max(0.0f, h.portalCooldown - dt);
        h.pulsePhase += dt * (h.state == HeartState::Held ? 8.0f : (anyFever ? 5.5f : 3.8f));
        h.scalePop = math::lerp(h.scalePop, 1.0f, math::clamp(dt * 10.0f, 0.0f, 1.0f));

        if (h.cursed && (m_state == GameState::Playing || m_state == GameState::DuelPlaying)) {
            h.curseTimer -= dt;
            if (h.curseTimer <= 0.0f) {
                h.curseTimer = h.curseMaxTime;
                if (!m_duelMode) { m_levelTimeRemaining = std::max(1.0f, m_levelTimeRemaining - 5.0f); m_combo = 0; m_comboTimer = 0.0f; }
                m_sound.playCurseExplode(); addScreenShake(9.0f);
                m_shockwaves.push_back({h.pos, sf::Color(210, 45, 255), 14.0f, 195.0f, 0.0f, 0.5f});
                spawnDarkBurst(h.pos, sf::Color(215, 55, 255), 22);
                spawnFloatingText(h.pos + sf::Vector2f{0.0f, -20.0f},
                                  m_duelMode ? loc(m_save.settings.language, "LANET PATLADI!", "CURSE BLAST!")
                                             : loc(m_save.settings.language, "LANET PATLADI! -5 SN!", "CURSE BLAST! -5s!"),
                                  sf::Color(255, 95, 165), 22);
                for (auto& other : m_hearts) {
                    if (!other.alive || other.id == h.id || other.state == HeartState::Held) continue;
                    sf::Vector2f away = other.pos - h.pos;
                    float d = math::length(away);
                    if (d < 220.0f && d > 1.0f) other.vel += (away / d) * 280.0f;
                }
            }
        }

        if (h.state == HeartState::Held) {
            const Cupid& holder = (m_duelMode && m_cupid2.heldHeartId == h.id) ? m_cupid2 : m_cupid;
            h.pos = math::lerp(h.pos, heldHeartPositionFor(holder), math::clamp(dt * 24.0f, 0.0f, 1.0f));
            h.rotation = math::lerp(h.rotation, 0.0f, math::clamp(dt * 12.0f, 0.0f, 1.0f));
            continue;
        }
        if (h.state == HeartState::Pulled) { h.rotation = std::sin(m_elapsedTime * 22.0f) * 14.0f; continue; }

        for (const auto& v : m_vortices) {
            sf::Vector2f rel = h.pos - v.pos;
            float d = math::length(rel);
            if (d < v.radius && d > 10.0f) {
                float factor = 1.0f - (d / v.radius);
                sf::Vector2f radial = rel / d;
                sf::Vector2f tangent{-radial.y, radial.x};
                h.vel += (tangent * v.swirlStrength - radial * v.pullStrength) * factor * dt;
            }
        }

        if (h.state == HeartState::Launched) {
            h.launchTimer -= dt;
            h.vel *= std::pow(0.56f, dt);

            // Magnetic Tether upgrade: gentle soulmate homing pull while launched!
            if (!m_duelMode && m_upgrades.magneticTether > 0) {
                float homingStrength = 520.0f * static_cast<float>(m_upgrades.magneticTether);
                for (const auto& other : m_hearts) {
                    if (!other.alive || other.id == h.id || other.frozen || other.state == HeartState::Held) continue;
                    if (!h.wildcard && !other.wildcard && h.colorIndex != other.colorIndex) continue;
                    sf::Vector2f toM = other.pos - h.pos;
                    float d = math::length(toM);
                    if (d < 220.0f && d > 8.0f) {
                        h.vel += (toM / d) * homingStrength * (1.0f - d / 220.0f) * dt;
                        break;
                    }
                }
            }

            h.trail.push_front(h.pos);
            if (h.trail.size() > 16) h.trail.pop_back();

            if (randFloat(0.0f, 1.0f) < 0.50f) {
                const auto& pal = math::heartPalette()[h.colorIndex];
                m_particles.push_back({h.pos + sf::Vector2f{randFloat(-8.0f, 8.0f), randFloat(-8.0f, 8.0f)},
                                       -math::normalize(h.vel) * randFloat(20.0f, 80.0f),
                                       h.wildcard ? sf::Color(255, 232, 120) : pal.glow,
                                       randFloat(2.5f, 4.8f), 0.0f, randFloat(0.18f, 0.36f)});
            }

            if (h.launchTimer <= 0.0f || math::length(h.vel) < 160.0f) {
                h.state = HeartState::Floating; h.launchTimer = 0.0f; h.wallBounces = 0; h.portalWarped = false;
            }
        } else {
            if (h.launchTimer > 0.0f) h.launchTimer = std::max(0.0f, h.launchTimer - dt);
            if (!h.trail.empty()) h.trail.pop_back();

            if (h.shy && m_state == GameState::Playing) {
                sf::Vector2f fromCupid = h.pos - m_cupid.pos;
                float dist = math::length(fromCupid);
                if (dist < 210.0f && dist > 1.0f) h.vel += (fromCupid / dist) * ((1.0f - dist / 210.0f) * 360.0f) * dt;
            }

            float speed = math::length(h.vel);
            if (speed < 1.0f) h.vel = math::fromAngle(randFloat(0.0f, math::TWO_PI)) * h.baseSpeed;
            else              h.vel = (h.vel / speed) * math::lerp(speed, h.baseSpeed, math::clamp(dt * 1.9f, 0.0f, 1.0f));
        }

        h.pos += h.vel * dt;
        h.rotation = math::lerp(h.rotation, math::clamp(h.vel.x * 0.035f, -18.0f, 18.0f), math::clamp(dt * 6.0f, 0.0f, 1.0f));

        if (h.portalCooldown <= 0.0f) {
            for (auto& pr : m_portals) {
                bool hitA = math::distance(h.pos, pr.posA) < pr.radius + h.radius * 0.45f;
                bool hitB = math::distance(h.pos, pr.posB) < pr.radius + h.radius * 0.45f;
                if (hitA || hitB) {
                    sf::Vector2f dest = hitA ? pr.posB : pr.posA;
                    sf::Vector2f vDir = math::normalize(h.vel);
                    h.pos = dest + vDir * (pr.radius + h.radius * 0.5f);
                    h.portalCooldown = 0.65f; h.trail.clear();
                    pr.flashA = 1.0f; pr.flashB = 1.0f;
                    if (h.state == HeartState::Launched) {
                        h.vel *= 1.18f; h.wallBounces += 2; h.portalWarped = true;
                        h.launchTimer = std::max(h.launchTimer, 1.6f);
                        m_sound.playPortalWarp();
                        m_shockwaves.push_back({dest, hitA ? pr.colorB : pr.colorA, 12.0f, 90.0f, 0.0f, 0.35f});
                        spawnFloatingText(dest + sf::Vector2f{0.0f, -22.0f},
                                          loc(m_save.settings.language, "PORTAL ATIŞI!", "PORTAL SHOT!"),
                                          sf::Color(145, 245, 255), 18);
                    } else {
                        m_sound.playPortalWarp();
                    }
                    break;
                }
            }
        }

        const float left = m_arenaBounds.position.x + h.radius;
        const float right = m_arenaBounds.position.x + m_arenaBounds.size.x - h.radius;
        const float top = m_arenaBounds.position.y + h.radius;
        const float bottom = m_arenaBounds.position.y + m_arenaBounds.size.y - h.radius;

        bool bounced = false;
        if (h.pos.x < left)        { h.pos.x = left;   h.vel.x = std::abs(h.vel.x);  bounced = true; }
        else if (h.pos.x > right)  { h.pos.x = right;  h.vel.x = -std::abs(h.vel.x); bounced = true; }
        if (h.pos.y < top)         { h.pos.y = top;    h.vel.y = std::abs(h.vel.y);  bounced = true; }
        else if (h.pos.y > bottom) { h.pos.y = bottom; h.vel.y = -std::abs(h.vel.y); bounced = true; }

        if (bounced && h.state == HeartState::Launched) { h.wallBounces++; h.vel *= 0.93f; h.scalePop = 1.15f; m_sound.playWallBounce(); }

        for (auto& obs : m_staticObstacles) {
            if (resolveCircleRect(h.pos, h.vel, h.radius, obs.rect, 0.94f, true) && h.state == HeartState::Launched) {
                h.wallBounces++; h.scalePop = 1.15f; obs.hitFlash = 1.0f; m_sound.playWallBounce();
            }
        }
        for (auto& mov : m_movingObstacles) {
            if (resolveCircleRect(h.pos, h.vel, h.radius, mov.rect(), 0.96f, true)) {
                h.vel += mov.vel * 0.25f;
                if (h.state == HeartState::Launched) { h.wallBounces++; h.scalePop = 1.15f; mov.hitFlash = 1.0f; m_sound.playWallBounce(); }
            }
        }
        for (auto& b : m_bumpers) {
            sf::Vector2f diff = h.pos - b.pos;
            float dist = math::length(diff);
            if (dist < h.radius + b.radius && dist > 0.001f) {
                sf::Vector2f n = diff / dist;
                h.pos = b.pos + n * (h.radius + b.radius + 0.5f);
                float vn = math::dot(h.vel, n);
                if (vn < 0.0f) {
                    h.vel -= 2.0f * vn * n;
                    if (h.state == HeartState::Launched) { h.wallBounces++; h.vel *= 1.05f; b.hitFlash = 1.0f; m_sound.playWallBounce(); }
                }
            }
        }
    }
}

void Game::updateMinions(float dt) {
    for (auto& m : m_minions) {
        if (!m.alive) continue;

        m.animPhase += dt * 7.0f;
        m.hitFlash = std::max(0.0f, m.hitFlash - dt * 3.5f);
        m.actionCooldown = std::max(0.0f, m.actionCooldown - dt);

        if (m.stunTimer > 0.0f) {
            m.stunTimer = std::max(0.0f, m.stunTimer - dt);
            m.telegraphTimer = 0.0f;
            m.vel *= std::exp(-5.5f * dt);
        } else if (m.kind == MinionKind::Sniper) {
            sf::Vector2f toCupid = m_cupid.pos - m.pos;
            float dist = math::length(toCupid);
            if (m.telegraphTimer > 0.0f) {
                m.telegraphTimer -= dt;
                if (m.telegraphTimer > 0.25f && dist > 1.0f) m.aimDir = toCupid / dist;
                m.vel *= std::exp(-8.0f * dt);
                if (m.telegraphTimer <= 0.0f) {
                    m_darkOrbs.push_back({m.pos + m.aimDir * (m.radius + 8.0f), m.aimDir * 520.0f, 9.0f, 0.0f, 5.5f, true, true});
                    m_sound.playDarkCast();
                    m.actionCooldown = randFloat(2.8f, 3.8f);
                }
            } else {
                sf::Vector2f desired{0.0f, 0.0f};
                if (dist > 1.0f) {
                    sf::Vector2f dir = toCupid / dist;
                    sf::Vector2f strafe{-dir.y, dir.x};
                    if (dist < 220.0f)      desired = -dir * m.moveSpeed;
                    else if (dist > 390.0f) desired = dir * m.moveSpeed;
                    else                    desired = strafe * (m.moveSpeed * 0.75f);
                }
                m.vel = math::lerp(m.vel, desired, math::clamp(dt * 4.0f, 0.0f, 1.0f));
                if (m.actionCooldown <= 0.0f && dist < 560.0f) {
                    m.telegraphTimer = 0.85f;
                    m.aimDir = (dist > 1.0f) ? (toCupid / dist) : sf::Vector2f{1.0f, 0.0f};
                    m_sound.playSniperAim();
                }
            }
        } else if (m.kind == MinionKind::Chaser) {
            sf::Vector2f toCupid = m_cupid.pos - m.pos;
            float dist = math::length(toCupid);
            if (m.telegraphTimer > 0.0f) {
                m.telegraphTimer -= dt;
                if (m.telegraphTimer > 0.18f && dist > 1.0f) m.aimDir = toCupid / dist;
                m.vel *= std::exp(-9.0f * dt);
                if (m.telegraphTimer <= 0.0f) { m.vel = m.aimDir * 560.0f; m.actionCooldown = 2.4f; m_sound.playDarkCast(); }
            } else {
                float speedFactor = (m_cupid.heldHeartId != -1) ? 1.32f : 0.96f;
                if (dist > 10.0f) m.vel = math::lerp(m.vel, (toCupid / dist) * (m.moveSpeed * speedFactor), math::clamp(dt * 3.8f, 0.0f, 1.0f));
                if (m.actionCooldown <= 0.0f && dist < 270.0f && dist > 75.0f) { m.telegraphTimer = 0.50f; m.aimDir = toCupid / dist; }
            }
        } else {
            sf::Vector2f target = m_cupid.pos;
            float speedFactor = 1.0f;
            if (m.kind == MinionKind::Blocker) {
                const Heart* held = findHeartById(m_cupid.heldHeartId);
                const Heart* guardTarget = nullptr;
                float bestD = 1e9f;
                for (const auto& h : m_hearts) {
                    if (!h.alive || h.state == HeartState::Held) continue;
                    if (held && !held->wildcard && !h.wildcard && h.colorIndex != held->colorIndex) continue;
                    float d = math::distance(m_cupid.pos, h.pos);
                    if (d < bestD) { bestD = d; guardTarget = &h; }
                }
                target = guardTarget ? math::lerp(m_cupid.pos, guardTarget->pos, 0.44f)
                                     : (m_cupid.pos + math::fromAngle(m_cupid.aimAngle) * 165.0f);
                speedFactor = held ? 1.30f : 0.95f;
                float dCupid = math::distance(m.pos, m_cupid.pos);
                if (m.actionCooldown <= 0.0f && dCupid < 280.0f && dCupid > 40.0f) {
                    m.actionCooldown = 3.5f;
                    m_darkOrbs.push_back({m.pos, math::normalize(m_cupid.pos - m.pos) * 260.0f, 9.0f, 0.0f, 1.8f, false, true});
                    m_sound.playDarkCast();
                }
            } else {
                float bestPairDist = 1e9f;
                sf::Vector2f midPoint = m.pos;
                bool foundPair = false;
                for (std::size_t i = 0; i < m_hearts.size(); ++i) {
                    if (!m_hearts[i].alive || m_hearts[i].state == HeartState::Held) continue;
                    for (std::size_t j = i + 1; j < m_hearts.size(); ++j) {
                        if (!m_hearts[j].alive || m_hearts[j].state == HeartState::Held) continue;
                        if (m_hearts[i].colorIndex != m_hearts[j].colorIndex) continue;
                        float d = math::distance(m_hearts[i].pos, m_hearts[j].pos);
                        if (d < bestPairDist) { bestPairDist = d; midPoint = (m_hearts[i].pos + m_hearts[j].pos) * 0.5f; foundPair = true; }
                    }
                }
                if (foundPair) {
                    target = midPoint;
                    if (math::distance(m.pos, midPoint) < 120.0f && m.actionCooldown <= 0.0f) {
                        m.actionCooldown = 2.6f;
                        m_shockwaves.push_back({m.pos, sf::Color(175, 110, 255), 12.0f, 138.0f, 0.0f, 0.36f});
                        m_sound.playDarkCast();
                        for (auto& h : m_hearts) {
                            if (!h.alive || h.state != HeartState::Floating) continue;
                            sf::Vector2f away = h.pos - m.pos;
                            float d = math::length(away);
                            if (d < 160.0f && d > 1.0f) h.vel += (away / d) * 255.0f;
                        }
                    }
                }
            }
            sf::Vector2f toTarget = target - m.pos;
            float dist = math::length(toTarget);
            if (dist > 8.0f) m.vel = math::lerp(m.vel, (toTarget / dist) * (m.moveSpeed * speedFactor), math::clamp(dt * 4.5f, 0.0f, 1.0f));
            else             m.vel *= std::exp(-5.0f * dt);
        }

        for (const auto& other : m_minions) {
            if (!other.alive || other.id == m.id) continue;
            sf::Vector2f away = m.pos - other.pos;
            float d = math::length(away);
            if (d < m.radius + other.radius + 14.0f && d > 0.1f) m.vel += (away / d) * 165.0f * dt;
        }

        m.pos += m.vel * dt;
        for (const auto& obs : m_staticObstacles) resolveCircleRect(m.pos, m.vel, m.radius, obs.rect, 0.5f, true);
        for (const auto& mov : m_movingObstacles) resolveCircleRect(m.pos, m.vel, m.radius, mov.rect(), 0.5f, true);
        for (const auto& b : m_bumpers) {
            sf::Vector2f diff = m.pos - b.pos; float d = math::length(diff);
            if (d < m.radius + b.radius && d > 0.01f) m.pos = b.pos + (diff / d) * (m.radius + b.radius);
        }

        const float pad = m.radius + 8.0f;
        m.pos.x = math::clamp(m.pos.x, m_arenaBounds.position.x + pad, m_arenaBounds.position.x + m_arenaBounds.size.x - pad);
        m.pos.y = math::clamp(m.pos.y, m_arenaBounds.position.y + pad, m_arenaBounds.position.y + m_arenaBounds.size.y - pad);

        for (auto& h : m_hearts) {
            if (!h.alive || h.state == HeartState::Held || h.state == HeartState::Pulled) continue;
            sf::Vector2f diff = h.pos - m.pos;
            float d = math::length(diff);
            if (d < h.radius + m.radius) {
                sf::Vector2f n = (d > 0.001f) ? (diff / d) : sf::Vector2f{1.0f, 0.0f};
                h.pos = m.pos + n * (h.radius + m.radius + 1.0f);
                if (h.state == HeartState::Launched) {
                    float vn = math::dot(h.vel, n);
                    if (vn < 0.0f) h.vel -= 1.85f * vn * n;
                    h.wallBounces++;
                    stunMinion(m, 2.8f, -n);
                } else { h.vel += n * 85.0f; }
            }
        }

        if (m.stunTimer <= 0.0f) {
            sf::Vector2f diff = m_cupid.pos - m.pos;
            float d = math::length(diff);
            if (d < m_cupid.radius + m.radius) {
                sf::Vector2f n = (d > 0.001f) ? (diff / d) : sf::Vector2f{1.0f, 0.0f};
                if (m.kind == MinionKind::Chaser) {
                    m.vel = -n * 240.0f;
                    damageCupid(1, n, loc(m_save.settings.language, "MUHAFIZ DARBESİ! -1 CAN", "GUARD HIT! -1 HP"));
                } else {
                    m_cupid.pos = m.pos + n * (m_cupid.radius + m.radius + 1.0f);
                    m_cupid.vel += n * 130.0f;
                }
            }
        }
    }
}

void Game::updateBoss(float dt) {
    if (!m_boss.active) return;

    m_boss.hitFlash = std::max(0.0f, m_boss.hitFlash - dt * 3.0f);
    m_boss.stunTimer = std::max(0.0f, m_boss.stunTimer - dt);
    m_boss.tauntTimer = std::max(0.0f, m_boss.tauntTimer - dt);

    Language lg = m_save.settings.language;
    float hpRatio = static_cast<float>(m_boss.hp) / static_cast<float>(m_boss.maxHp);
    if (hpRatio <= 0.65f && m_boss.phase < 2) {
        m_boss.phase = 2;
        m_boss.tauntText = loc(lg, "Şimdi işler ciddileşiyor!", "Now things get serious!");
        m_boss.tauntTimer = 3.2f;
        addScreenShake(8.0f); m_sound.playDarkCast();
        if (!m_boss.summonedPhase2) {
            m_boss.summonedPhase2 = true;
            if (m_boss.kind == BossKind::CommanderVex) {
                spawnMinion(MinionKind::Sniper, m_boss.pos + sf::Vector2f{-150.0f, 70.0f});
            } else if (m_boss.kind == BossKind::ArchmageNyx) {
                spawnMinion(MinionKind::Disruptor, m_boss.pos + sf::Vector2f{140.0f, 70.0f});
            } else {
                spawnMinion(MinionKind::Sniper, m_boss.pos + sf::Vector2f{-160.0f, 75.0f});
                spawnMinion(MinionKind::Blocker, m_boss.pos + sf::Vector2f{160.0f, 75.0f});
            }
        }
    }
    if (hpRatio <= 0.30f && m_boss.phase < 3 && m_boss.kind == BossKind::Malakor) {
        m_boss.phase = 3;
        m_boss.tauntText = loc(lg, "OLAMAZ! Bu Aşk Ateşi beni yakıyor!", "NO! Your Love Fever burns my shield!");
        m_boss.tauntTimer = 3.8f;
        addScreenShake(10.5f); m_sound.playDarkCast();
        if (!m_boss.summonedPhase3) {
            m_boss.summonedPhase3 = true;
            spawnMinion(MinionKind::Chaser, m_boss.pos + sf::Vector2f{0.0f, 95.0f});
        }
    }

    float speedScale = (m_boss.phase == 1) ? 0.95f : (m_boss.phase == 2 ? 1.28f : 1.62f);
    if (m_boss.stunTimer <= 0.0f) m_boss.movePhase += dt * speedScale;

    float centerX = m_arenaBounds.position.x + m_arenaBounds.size.x * 0.5f;
    float baseY = m_arenaBounds.position.y + 170.0f;
    m_boss.pos = math::lerp(m_boss.pos, {centerX + std::sin(m_boss.movePhase) * 365.0f,
                                         baseY + std::sin(m_boss.movePhase * 2.0f) * 38.0f},
                            math::clamp(dt * 3.8f, 0.0f, 1.0f));

    // Boss Orb / Sniper Arrow Volley
    m_boss.orbCooldown -= dt;
    if (m_boss.orbCooldown <= 0.0f) {
        bool sniperStyle = (m_boss.kind == BossKind::CommanderVex);
        m_boss.orbCooldown = sniperStyle ? (m_boss.phase >= 2 ? 1.45f : 1.85f)
                                         : (m_boss.phase == 1 ? 2.15f : (m_boss.phase == 2 ? 2.0f : 1.75f));
        float baseAngle = math::angleOf(m_cupid.pos - m_boss.pos);
        int orbCount = sniperStyle ? (m_boss.phase >= 2 ? 3 : 2)
                                   : (m_boss.phase == 1 ? 2 : (m_boss.phase == 2 ? 3 : 5));
        float spread = sniperStyle ? 0.18f : 0.21f;
        float orbSpeed = sniperStyle ? 460.0f : (m_boss.phase == 1 ? 310.0f : (m_boss.phase == 2 ? 345.0f : 380.0f));

        for (int i = 0; i < orbCount; ++i) {
            float off = (static_cast<float>(i) - static_cast<float>(orbCount - 1) * 0.5f) * spread;
            m_darkOrbs.push_back({m_boss.pos + math::fromAngle(baseAngle + off) * (m_boss.radius + 8.0f),
                                  math::fromAngle(baseAngle + off) * orbSpeed,
                                  sniperStyle ? 9.0f : 11.0f, 0.0f, 5.5f, sniperStyle, true});
        }
        m_sound.playDarkCast();
        spawnDarkBurst(m_boss.pos, sf::Color(180, 60, 235), 8);
    }

    if (m_boss.phase >= 2 && m_boss.kind != BossKind::CommanderVex) {
        m_boss.ringCooldown -= dt;
        if (m_boss.ringCooldown <= 0.0f) {
            m_boss.ringCooldown = (m_boss.phase == 3) ? 5.2f : 7.0f;
            int count = (m_boss.phase == 3) ? 12 : 8;
            for (int i = 0; i < count; ++i) {
                float a = m_elapsedTime + math::TWO_PI * static_cast<float>(i) / static_cast<float>(count);
                m_darkOrbs.push_back({m_boss.pos + math::fromAngle(a) * (m_boss.radius + 8.0f),
                                      math::fromAngle(a) * 265.0f, 10.0f, 0.0f, 5.5f, false, true});
            }
            m_sound.playDarkCast();
            m_shockwaves.push_back({m_boss.pos, sf::Color(255, 70, 165), m_boss.radius, 180.0f, 0.0f, 0.4f});
        }
    }

    m_boss.pulseCooldown -= dt;
    if (m_boss.pulseCooldown <= 0.0f) {
        m_boss.pulseCooldown = (m_boss.phase == 3) ? 4.8f : 6.2f;
        m_shockwaves.push_back({m_boss.pos, sf::Color(190, 60, 255), m_boss.radius, 300.0f, 0.0f, 0.55f});
        m_sound.playDarkCast();
        for (auto& h : m_hearts) {
            if (!h.alive || h.state != HeartState::Floating) continue;
            sf::Vector2f away = h.pos - m_boss.pos;
            float d = math::length(away);
            if (d < 330.0f && d > 1.0f) h.vel += (away / d) * 240.0f;
        }
    }

    if (m_boss.kind != BossKind::CommanderVex) {
        m_boss.curseCooldown -= dt;
        if (m_boss.curseCooldown <= 0.0f) {
            m_boss.curseCooldown = (m_boss.phase == 3) ? 7.5f : 10.0f;
            for (auto& h : m_hearts) {
                if (h.alive && h.state == HeartState::Floating && !h.cursed && !h.wildcard) {
                    h.cursed = true; h.curseMaxTime = 13.5f; h.curseTimer = h.curseMaxTime;
                    spawnDarkBurst(h.pos, sf::Color(205, 55, 255), 12);
                    spawnFloatingText(h.pos + sf::Vector2f{0.0f, -20.0f},
                                      loc(lg, "KALP LANETLENDİ!", "HEART CURSED!"), sf::Color(235, 115, 255), 18);
                    break;
                }
            }
        }
    }

    sf::Vector2f toCupid = m_cupid.pos - m_boss.pos;
    if (math::length(toCupid) < m_cupid.radius + m_boss.radius)
        damageCupid(1, toCupid, loc(lg, "KARANLIK DARBE! -1 CAN", "DARK IMPACT! -1 HP"));

    for (auto& h : m_hearts) {
        if (!h.alive || h.state == HeartState::Held || h.state == HeartState::Pulled) continue;
        sf::Vector2f diff = h.pos - m_boss.pos;
        float d = math::length(diff);
        if (d < h.radius + m_boss.radius) {
            sf::Vector2f n = (d > 0.001f) ? (diff / d) : sf::Vector2f{0.0f, 1.0f};
            h.pos = m_boss.pos + n * (h.radius + m_boss.radius + 1.0f);
            float vn = math::dot(h.vel, n);
            if (vn < 0.0f) h.vel -= 1.9f * vn * n;
            if (h.state == HeartState::Launched) {
                h.wallBounces++; m_boss.hitFlash = 0.8f; m_boss.stunTimer = 0.3f;
                m_boss.hp = std::max(1, m_boss.hp - 18);
                m_sound.playWallBounce();
                spawnDarkBurst(h.pos, sf::Color(220, 120, 255), 8);
            }
        }
    }
}

void Game::updateProjectilesAndBeams(float dt) {
    Language lg = m_save.settings.language;
    for (auto& orb : m_darkOrbs) {
        if (!orb.alive) continue;
        orb.age += dt;
        orb.pos += orb.vel * dt;
        if (orb.age >= orb.lifetime || !m_arenaBounds.contains(orb.pos)) { orb.alive = false; continue; }
        if (pointHitsAnyObstacle(orb.pos, orb.radius * 0.6f)) { orb.alive = false; spawnDarkBurst(orb.pos, sf::Color(185, 85, 255), 7); continue; }
        if (math::distance(orb.pos, m_cupid.pos) < orb.radius + m_cupid.radius - 3.0f) {
            orb.alive = false;
            damageCupid(1, orb.vel, orb.fastArrow ? loc(lg, "GÖLGE OKU! -1 CAN", "SHADOW ARROW! -1 HP")
                                                  : loc(lg, "KARANLIK KÜRE! -1 CAN", "DARK ORB! -1 HP"));
        }
    }
    m_darkOrbs.erase(std::remove_if(m_darkOrbs.begin(), m_darkOrbs.end(), [](const DarkOrb& o) { return !o.alive; }), m_darkOrbs.end());

    for (auto& beam : m_loveBeams) {
        if (!beam.alive) continue;
        beam.progress += dt * 2.5f;
        float t = math::clamp(beam.progress, 0.0f, 1.0f);
        beam.pos = math::lerp(beam.start, m_boss.pos, t * t * (3.0f - 2.0f * t));
        if (randFloat(0.0f, 1.0f) < 0.78f) {
            m_particles.push_back({beam.pos + sf::Vector2f{randFloat(-6.0f, 6.0f), randFloat(-6.0f, 6.0f)},
                                   {randFloat(-40.0f, 40.0f), randFloat(-40.0f, 40.0f)}, beam.color,
                                   randFloat(4.0f, 7.5f), 0.0f, 0.35f, 0.0f, 0.0f, ParticleKind::MiniHeart});
        }
        if (beam.progress >= 1.0f) {
            beam.alive = false;
            if (m_boss.active) {
                m_boss.hp = std::max(0, m_boss.hp - beam.damage);
                m_boss.hitFlash = 1.0f; m_boss.stunTimer = 0.45f;
                m_sound.playBossHit(); addScreenShake(8.5f);
                spawnLoveBurst(m_boss.pos, beam.color, sf::Color(255, 232, 165), 3);
                spawnFloatingText(m_boss.pos + sf::Vector2f{0.0f, -52.0f},
                                  loc(lg, "AŞK IŞINI! -", "LOVE BEAM! -") + std::to_string(beam.damage) + " HP",
                                  sf::Color(255, 224, 130), 25);
            }
        }
    }
    m_loveBeams.erase(std::remove_if(m_loveBeams.begin(), m_loveBeams.end(), [](const LoveBeam& b) { return !b.alive; }), m_loveBeams.end());
}

void Game::resolveHeartCollisions() {
    const bool activePlay = (m_state == GameState::Playing || m_state == GameState::DuelPlaying);
    const std::size_t n = m_hearts.size();

    for (std::size_t i = 0; i < n; ++i) {
        Heart& a = m_hearts[i];
        if (!a.alive || a.state == HeartState::Held || a.state == HeartState::Pulled) continue;

        for (std::size_t j = i + 1; j < n; ++j) {
            Heart& b = m_hearts[j];
            if (!b.alive || b.state == HeartState::Held || b.state == HeartState::Pulled) continue;

            sf::Vector2f diff = b.pos - a.pos;
            float dist = math::length(diff);
            float minDist = a.radius + b.radius;

            if (dist < minDist) {
                const bool aLaunched = (a.state == HeartState::Launched);
                const bool bLaunched = (b.state == HeartState::Launched);
                const bool aEnergetic = aLaunched || a.launchTimer > 0.0f;
                const bool bEnergetic = bLaunched || b.launchTimer > 0.0f;

                if (activePlay && (aLaunched || bLaunched) && (a.frozen || b.frozen)) {
                    if (a.frozen) shatterHeartIce(a);
                    if (b.frozen) shatterHeartIce(b);
                }

                bool colorMatches = (a.colorIndex == b.colorIndex) || a.wildcard || b.wildcard;
                if (activePlay && colorMatches && !a.frozen && !b.frozen && (aEnergetic || bEnergetic)) {
                    triggerLoveMatch(a, b, (!aLaunched && !bLaunched));
                    break;
                }

                sf::Vector2f normal = (dist > 0.001f) ? (diff / dist) : sf::Vector2f{1.0f, 0.0f};
                float overlap = minDist - dist;
                float invMassA = 1.0f / (a.radius * a.radius);
                float invMassB = 1.0f / (b.radius * b.radius);

                a.pos -= normal * (overlap * (invMassA / (invMassA + invMassB)) + 0.5f);
                b.pos += normal * (overlap * (invMassB / (invMassA + invMassB)) + 0.5f);

                sf::Vector2f relVel = b.vel - a.vel;
                float velAlongNormal = math::dot(relVel, normal);
                if (velAlongNormal < 0.0f) {
                    float restitution = (aLaunched || bLaunched) ? 0.94f : 0.85f;
                    float impulse = -(1.0f + restitution) * velAlongNormal / (invMassA + invMassB);
                    a.vel -= normal * impulse * invMassA;
                    b.vel += normal * impulse * invMassB;
                }

                if (activePlay && !colorMatches && (aLaunched || bLaunched)) {
                    triggerWrongCollision(a, b);
                }
            }
        }
    }

    m_hearts.erase(std::remove_if(m_hearts.begin(), m_hearts.end(), [](const Heart& h) { return !h.alive; }), m_hearts.end());
}

void Game::triggerLoveMatch(Heart& a, Heart& b, bool isChain) {
    Language lg = m_save.settings.language;

    if (a.wildcard != b.wildcard) {
        int matchedColor = a.wildcard ? b.colorIndex : a.colorIndex;
        for (auto& other : m_hearts) {
            if (other.alive && other.id != a.id && other.id != b.id && !other.wildcard && other.colorIndex == matchedColor) {
                other.wildcard = true;
                spawnFloatingText(other.pos + sf::Vector2f{0.0f, -18.0f},
                                  loc(lg, "ALTIN JOKER!", "GOLDEN WILDCARD!"), sf::Color(255, 232, 115), 18);
                break;
            }
        }
    }

    bool savedCursed = a.cursed || b.cursed;
    bool portalMatch = a.portalWarped || b.portalWarped;
    int scorer = (a.state == HeartState::Launched || a.launchTimer > b.launchTimer) ? a.lastOwner : b.lastOwner;
    a.alive = false;
    b.alive = false;

    unlockAchievement(AchievementId::FirstLove);
    if (savedCursed) unlockAchievement(AchievementId::CurseSavior);
    if (portalMatch) unlockAchievement(AchievementId::PortalSniper);

    int bounces = std::max(a.wallBounces, b.wallBounces);
    sf::Vector2f mid = (a.pos + b.pos) * 0.5f;
    const auto& pal = math::heartPalette()[a.wildcard ? b.colorIndex : a.colorIndex];
    sf::Color fxMain = (a.wildcard && b.wildcard) ? sf::Color(255, 215, 70) : pal.fill;
    sf::Color fxGlow = (a.wildcard && b.wildcard) ? sf::Color(255, 240, 155) : pal.glow;

    if (m_duelMode) {
        auto& st = m_duelStats[scorer];
        st.combo++; st.comboTimer = kComboMaxTime;
        st.maxCombo = std::max(st.maxCombo, st.combo);
        st.matches++;
        if (st.combo >= 6) unlockAchievement(AchievementId::ComboMaster);

        bool justFever = false;
        if (st.combo >= 4 && st.feverTimer <= 0.0f) {
            st.feverTimer = kFeverDuration; justFever = true;
            unlockAchievement(AchievementId::FeverIgnited);
            m_sound.playFeverStart();
            spawnFloatingText(mid + sf::Vector2f{0.0f, -40.0f},
                              (scorer == 0 ? loc(lg, "P1 AŞK ATEŞİ 2x!", "P1 LOVE FEVER 2x!")
                                           : loc(lg, "P2 AŞK ATEŞİ 2x!", "P2 LOVE FEVER 2x!")),
                              scorer == 0 ? sf::Color(255, 224, 95) : sf::Color(115, 245, 255), 26);
        } else if (st.feverTimer > 0.0f) { st.feverTimer = std::min(kFeverDuration, st.feverTimer + 2.0f); }

        int feverMult = (st.feverTimer > 0.0f) ? 2 : 1;
        int totalPts = (100 * st.combo + (bounces > 0 ? 60 * bounces : 0) + (isChain ? 150 : 0) + (savedCursed ? 250 : 0)) * feverMult;
        st.score += totalPts;

        spawnLoveBurst(mid, fxMain, fxGlow, st.combo + (st.feverTimer > 0.0f ? 2 : 0));
        if (!justFever) m_sound.playLoveMatch(st.combo, st.feverTimer > 0.0f);
        m_hitstopTimer = 0.036f; addScreenShake(5.0f + std::min(st.combo, 5) * 0.8f);
        spawnFloatingText(mid + sf::Vector2f{0.0f, -12.0f}, (scorer == 0 ? "P1 +" : "P2 +") + std::to_string(totalPts),
                          scorer == 0 ? sf::Color(255, 224, 130) : sf::Color(125, 245, 255), 25);

        if (m_duelOvertime) {
            m_duelWinner = scorer;
            if (m_duelWinner == 0 || !m_save.settings.duelVsBot) unlockAchievement(AchievementId::DuelChampion);
            m_state = GameState::DuelResult;
            m_stateTimer = 0.0f;
            m_sound.playVictory();
        }
        return;
    }

    // 1P Campaign
    m_combo++;
    m_comboTimer = kComboMaxTime;
    m_maxCombo = std::max(m_maxCombo, m_combo);
    m_levelMaxCombo = std::max(m_levelMaxCombo, m_combo);
    m_levelMatches++;
    if (m_combo >= 6) unlockAchievement(AchievementId::ComboMaster);

    // Love Nova Roguelite Upgrade: shatters nearby frozen hearts & stuns nearby minions!
    if (m_upgrades.loveNova > 0) {
        float novaR = 200.0f + 50.0f * static_cast<float>(m_upgrades.loveNova - 1);
        m_shockwaves.push_back({mid, sf::Color(255, 224, 110), 16.0f, novaR, 0.0f, 0.45f});
        for (auto& h : m_hearts) {
            if (h.alive && h.frozen && math::distance(h.pos, mid) < novaR) shatterHeartIce(h);
        }
        for (auto& m : m_minions) {
            if (m.alive && math::distance(m.pos, mid) < novaR) stunMinion(m, 2.2f, m.pos - mid);
        }
    }

    int feverThreshold = (m_upgrades.feverHeart > 0) ? 3 : 4;
    float maxFeverDur = kFeverDuration + static_cast<float>(m_upgrades.feverHeart) * 3.0f;

    bool justActivatedFever = false;
    if (m_combo >= feverThreshold && m_feverTimer <= 0.0f) {
        m_feverTimer = maxFeverDur;
        justActivatedFever = true;
        unlockAchievement(AchievementId::FeverIgnited);
        m_sound.playFeverStart();
        addScreenShake(8.0f);
        spawnFloatingText({kWindowWidth * 0.5f, m_arenaBounds.position.y + 85.0f},
                          loc(lg, "AŞK ATEŞİ AKTİF!  2x SKOR & HIZ!", "LOVE FEVER ACTIVE!  2x SCORE & SPEED!"),
                          sf::Color(255, 224, 95), 32);
    } else if (m_feverTimer > 0.0f) {
        m_feverTimer = std::min(maxFeverDur, m_feverTimer + 2.2f);
    }

    float timeAdd = (m_feverTimer > 0.0f ? 3.5f : 2.5f) + static_cast<float>(m_upgrades.chronoCrystal) * 1.5f;
    if (savedCursed) timeAdd += 2.0f;
    m_levelTimeRemaining = std::min(m_currentLevel.timeLimit + 25.0f, m_levelTimeRemaining + timeAdd);

    if (m_combo % 5 == 0 && m_cupid.hp < m_cupid.maxHp) {
        m_cupid.hp++;
        spawnFloatingText(m_cupid.pos + sf::Vector2f{0.0f, -38.0f},
                          loc(lg, "AŞK ŞİFASI! +1 CAN", "LOVE HEAL! +1 HP"), sf::Color(115, 255, 185), 21);
    }

    int feverMult = (m_feverTimer > 0.0f) ? 2 : 1;
    int bankMult = (m_upgrades.ricochetMaster > 0) ? (1 + m_upgrades.ricochetMaster) : 1;
    int bankBonus = bounces > 0 ? 60 * bounces * bankMult : 0;
    int totalPts = (100 * m_combo + bankBonus + (isChain ? 150 : 0) + (savedCursed ? 250 : 0)) * feverMult;
    m_score += totalPts;
    m_save.highScore = std::max(m_save.highScore, m_score);

    spawnLoveBurst(mid, fxMain, fxGlow, m_combo + (m_feverTimer > 0.0f ? 2 : 0));
    if (!justActivatedFever) m_sound.playLoveMatch(m_combo, m_feverTimer > 0.0f);
    m_hitstopTimer = 0.042f; addScreenShake(5.5f + std::min(m_combo, 6) * 0.85f);

    if (m_boss.active) {
        int baseDmg = 105 + std::min(m_combo - 1, 5) * 18 + (bounces > 0 ? 35 : 0);
        int beamDmg = baseDmg * (10 + m_upgrades.ricochetMaster * 3) / 10 * (m_feverTimer > 0.0f ? 13 : 10) / 10;
        m_loveBeams.push_back({mid, mid, fxMain, beamDmg, 0.0f, true});
    }

    std::string label;
    if (savedCursed)       label = loc(lg, "LANET KURTARILDI! +", "CURSE SAVED! +") + std::to_string(totalPts);
    else if (isChain)      label = loc(lg, "ZİNCİR AŞK! +", "CHAIN LOVE! +") + std::to_string(totalPts);
    else if (m_combo >= 4) label = loc(lg, "ATEŞLİ AŞK x", "FEVER LOVE x") + std::to_string(m_combo) + "! +" + std::to_string(totalPts);
    else if (m_combo >= 2) label = loc(lg, "AŞK x", "LOVE x") + std::to_string(m_combo) + "! +" + std::to_string(totalPts);
    else                   label = loc(lg, "AŞIK OLDULAR! +", "MATCH! +") + std::to_string(totalPts);

    spawnFloatingText(mid + sf::Vector2f{0.0f, -14.0f}, label, pal.highlight, m_combo >= 3 ? 27 : 23);
    if (bounces > 0) {
        spawnFloatingText(mid + sf::Vector2f{0.0f, 18.0f},
                          loc(lg, "SEKTİRME BONUSU! +", "BANK SHOT! +") + std::to_string(bankBonus * feverMult),
                          sf::Color(255, 224, 115), 18);
    }
}

void Game::triggerWrongCollision(Heart& a, Heart& b) {
    Language lg = m_save.settings.language;
    int owner = (a.state == HeartState::Launched) ? a.lastOwner : b.lastOwner;
    m_levelWrongHits++;

    if (a.state == HeartState::Launched && math::length(b.vel) > 250.0f)      b.launchTimer = 0.65f;
    else if (b.state == HeartState::Launched && math::length(a.vel) > 250.0f) a.launchTimer = 0.65f;
    if (a.state == HeartState::Launched) { a.state = HeartState::Floating; a.launchTimer = 0.35f; a.scalePop = 0.82f; }
    if (b.state == HeartState::Launched) { b.state = HeartState::Floating; b.launchTimer = 0.35f; b.scalePop = 0.82f; }

    sf::Vector2f mid = (a.pos + b.pos) * 0.5f;
    spawnBrokenBurst(mid, math::heartPalette()[a.colorIndex].fill, math::heartPalette()[b.colorIndex].fill);
    m_sound.playWrongBounce();
    addScreenShake(4.8f);

    if (m_duelMode) {
        if (m_duelStats[owner].combo > 0) {
            m_duelStats[owner].combo = 0; m_duelStats[owner].comboTimer = 0.0f;
            spawnFloatingText(mid + sf::Vector2f{0.0f, -14.0f},
                              (owner == 0 ? loc(lg, "P1 KOMBO BOZULDU!", "P1 COMBO LOST!")
                                          : loc(lg, "P2 KOMBO BOZULDU!", "P2 COMBO LOST!")),
                              sf::Color(255, 130, 145), 20);
        }
    } else {
        if (m_combo > 0) {
            m_combo = 0; m_comboTimer = 0.0f;
            spawnFloatingText(mid + sf::Vector2f{0.0f, -14.0f},
                              loc(lg, "KOMBO SIFIRLANDI!", "COMBO LOST!"), sf::Color(255, 130, 145), 22);
        } else {
            spawnFloatingText(mid + sf::Vector2f{0.0f, -14.0f},
                              loc(lg, "FARKLI RENK!", "WRONG COLOR!"), sf::Color(235, 175, 195), 19);
        }
    }
}

void Game::spawnLoveBurst(sf::Vector2f pos, sf::Color mainColor, sf::Color glowColor, int combo) {
    m_shockwaves.push_back({pos, glowColor, 14.0f, 125.0f + std::min(combo, 6) * 20.0f, 0.0f, 0.45f});
    m_shockwaves.push_back({pos, sf::Color(255, 232, 165), 8.0f, 82.0f + std::min(combo, 6) * 14.0f, 0.0f, 0.32f});
    int miniCount = 12 + std::min(combo * 2, 12);
    for (int i = 0; i < miniCount; ++i) {
        m_particles.push_back({pos, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(75.0f, 280.0f) + sf::Vector2f{0.0f, -40.0f},
                               (i % 3 == 0) ? sf::Color(255, 225, 145) : (i % 2 == 0 ? mainColor : glowColor),
                               randFloat(6.0f, 12.5f), 0.0f, randFloat(0.55f, 1.05f), randFloat(-25.0f, 25.0f),
                               randFloat(-95.0f, 95.0f), ParticleKind::MiniHeart});
    }
    for (int i = 0; i < 20; ++i) {
        m_particles.push_back({pos, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(130.0f, 360.0f),
                               (i % 2 == 0) ? sf::Color(255, 244, 185) : glowColor, randFloat(2.5f, 5.5f), 0.0f, randFloat(0.32f, 0.70f)});
    }
}

void Game::spawnBrokenBurst(sf::Vector2f pos, sf::Color c1, sf::Color c2) {
    m_shockwaves.push_back({pos, sf::Color(255, 150, 165), 10.0f, 70.0f, 0.0f, 0.28f});
    for (int i = 0; i < 14; ++i) {
        m_particles.push_back({pos, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(90.0f, 240.0f),
                               (i % 2 == 0) ? c1 : c2, randFloat(4.5f, 8.0f), 0.0f, randFloat(0.32f, 0.6f),
                               randFloat(0.0f, 360.0f), randFloat(-280.0f, 280.0f), ParticleKind::BrokenPiece});
    }
}

void Game::spawnIceBurst(sf::Vector2f pos) {
    m_shockwaves.push_back({pos, sf::Color(150, 245, 255), 12.0f, 88.0f, 0.0f, 0.34f});
    for (int i = 0; i < 16; ++i) {
        m_particles.push_back({pos, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(100.0f, 290.0f),
                               (i % 2 == 0) ? sf::Color(190, 250, 255) : sf::Color(105, 215, 255),
                               randFloat(5.0f, 9.5f), 0.0f, randFloat(0.35f, 0.72f),
                               randFloat(0.0f, 360.0f), randFloat(-320.0f, 320.0f), ParticleKind::IceShard});
    }
}

void Game::spawnDarkBurst(sf::Vector2f pos, sf::Color col, int count) {
    for (int i = 0; i < count; ++i) {
        m_particles.push_back({pos, math::fromAngle(randFloat(0.0f, math::TWO_PI)) * randFloat(65.0f, 225.0f),
                               col, randFloat(3.5f, 6.8f), 0.0f, randFloat(0.25f, 0.55f), 0.0f, 0.0f, ParticleKind::DarkSmoke});
    }
}

void Game::spawnFloatingText(sf::Vector2f pos, const std::string& text, sf::Color color, unsigned int fontSize) {
    m_floatingTexts.push_back({pos, {0.0f, -54.0f}, text, color, fontSize, 0.0f, 1.25f});
}

void Game::updateEffects(float dt) {
    for (auto& p : m_particles) {
        p.age += dt; p.pos += p.vel * dt;
        if (p.kind == ParticleKind::MiniHeart) { p.vel *= std::pow(0.18f, dt); p.vel.y -= 38.0f * dt; }
        else if (p.kind == ParticleKind::BrokenPiece || p.kind == ParticleKind::IceShard) { p.vel *= std::pow(0.24f, dt); p.vel.y += 240.0f * dt; }
        else { p.vel *= std::pow(0.14f, dt); }
        p.rotation += p.angularVel * dt;
    }
    m_particles.erase(std::remove_if(m_particles.begin(), m_particles.end(), [](const Particle& p) { return p.age >= p.lifetime; }), m_particles.end());

    for (auto& sw : m_shockwaves) {
        sw.age += dt;
        float t = math::clamp(sw.age / sw.lifetime, 0.0f, 1.0f);
        sw.radius = math::lerp(12.0f, sw.maxRadius, 1.0f - (1.0f - t) * (1.0f - t));
    }
    m_shockwaves.erase(std::remove_if(m_shockwaves.begin(), m_shockwaves.end(), [](const Shockwave& sw) { return sw.age >= sw.lifetime; }), m_shockwaves.end());

    for (auto& ft : m_floatingTexts) { ft.age += dt; ft.pos += ft.vel * dt; ft.vel *= std::pow(0.28f, dt); }
    m_floatingTexts.erase(std::remove_if(m_floatingTexts.begin(), m_floatingTexts.end(), [](const FloatingText& ft) { return ft.age >= ft.lifetime; }), m_floatingTexts.end());
}

void Game::addScreenShake(float intensity) {
    if (!m_save.settings.screenShake) return;
    m_shakeIntensity = std::min(15.0f, std::max(m_shakeIntensity, intensity));
}

Heart* Game::findHeartById(int id) {
    if (id < 0) return nullptr;
    for (auto& h : m_hearts) if (h.id == id) return &h;
    return nullptr;
}

const Heart* Game::findHeartById(int id) const {
    if (id < 0) return nullptr;
    for (const auto& h : m_hearts) if (h.id == id) return &h;
    return nullptr;
}

int Game::countAliveHearts() const {
    int count = 0;
    for (const auto& h : m_hearts) if (h.alive) ++count;
    return count;
}

sf::Vector2f Game::heldHeartPositionFor(const Cupid& cupid) const {
    const Heart* held = findHeartById(cupid.heldHeartId);
    float r = held ? held->radius : 26.0f;
    float chargePull = cupid.charging ? (cupid.chargeTime / Cupid::kMaxCharge) * 10.0f : 0.0f;
    return cupid.pos + math::fromAngle(cupid.aimAngle) * (cupid.radius + r + 10.0f - chargePull);
}

float Game::randFloat(float lo, float hi) { std::uniform_real_distribution<float> dist(lo, hi); return dist(m_rng); }
int Game::randInt(int lo, int hi) { std::uniform_int_distribution<int> dist(lo, hi); return dist(m_rng); }

void Game::render() {
    RenderScene scene;
    scene.state = m_state;
    scene.arenaBounds = m_arenaBounds;
    scene.elapsedTime = m_elapsedTime;
    scene.stateTimer = m_stateTimer;
    scene.shakeOffset = m_shakeOffset;
    scene.mousePos = m_mousePos;
    scene.save = &m_save;
    scene.cupid = &m_cupid;
    scene.arrow = &m_arrow;
    scene.cupid2 = (m_duelMode || m_state == GameState::Title) ? &m_cupid2 : nullptr;
    scene.arrow2 = m_duelMode ? &m_arrow2 : nullptr;
    scene.duelMode = m_duelMode;
    scene.duelArenaIndex = m_duelArenaIndex;
    scene.duelTimeRemaining = m_duelTimeRemaining;
    scene.duelOvertime = m_duelOvertime;
    scene.duelWinner = m_duelWinner;
    scene.duelStats = &m_duelStats;
    scene.hearts = &m_hearts;
    scene.bumpers = &m_bumpers;
    scene.staticObstacles = &m_staticObstacles;
    scene.movingObstacles = &m_movingObstacles;
    scene.vortices = &m_vortices;
    scene.portals = &m_portals;
    scene.lasers = &m_lasers;
    scene.minions = &m_minions;
    scene.darkOrbs = &m_darkOrbs;
    scene.loveBeams = &m_loveBeams;
    scene.powerUps = &m_powerUps;
    scene.dashGhosts = &m_dashGhosts;
    scene.boss = &m_boss;
    scene.particles = &m_particles;
    scene.shockwaves = &m_shockwaves;
    scene.floatingTexts = &m_floatingTexts;
    scene.toasts = &m_toasts;
    scene.stars = &m_stars;
    scene.currentLevel = &m_currentLevel;
    scene.upgradeChoices = &m_upgradeChoices;
    scene.settingsSelectedRow = m_settingsSelectedRow;
    scene.storyLineIndex = m_storyLineIndex;
    scene.score = m_score;
    scene.highScore = m_save.highScore;
    scene.combo = m_combo;
    scene.maxCombo = m_maxCombo;
    scene.comboTimerRatio = (m_combo > 0) ? math::clamp(m_comboTimer / kComboMaxTime, 0.0f, 1.0f) : 0.0f;
    float maxF = kFeverDuration + static_cast<float>(m_upgrades.feverHeart) * 3.0f;
    scene.feverRatio = m_duelMode
        ? math::clamp(std::max(m_duelStats[0].feverTimer, m_duelStats[1].feverTimer) / kFeverDuration, 0.0f, 1.0f)
        : math::clamp(m_feverTimer / maxF, 0.0f, 1.0f);
    scene.timeRemaining = m_levelTimeRemaining;
    scene.levelMatches = m_levelMatches;
    scene.levelWrongHits = m_levelWrongHits;
    scene.remainingPairs = countAliveHearts() / 2;
    scene.lastLevelStars = m_lastLevelStars;
    scene.chapterStars = &m_save.chapterStars;
    scene.gameOverReason = m_gameOverReason;
    scene.lightningFlash = m_lightningFlash;
    scene.muted = m_sound.isMuted();

    m_renderer.draw(m_window, scene);
}
