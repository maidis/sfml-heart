#pragma once

#include <SFML/Audio.hpp>
#include <memory>
#include <vector>

enum class MusicTrack {
    None,
    Menu,
    Gameplay,
    Boss,
    Duel
};

class SoundManager {
public:
    SoundManager();

    void init();
    void setMuted(bool muted);
    bool isMuted() const { return m_muted; }
    void toggleMute() { setMuted(!m_muted); }

    void setMusicVolume(int percent); // 0..100
    void setSfxVolume(int percent);   // 0..100
    int musicVolume() const { return m_musicVolume; }
    int sfxVolume() const { return m_sfxVolume; }

    void setMusicTrack(MusicTrack track, bool feverBoost = false);

    void playBowShoot();
    void playArrowLatch();
    void playHeartCaught();
    void playHeartLaunch(float chargeRatio);
    void playLoveMatch(int combo, bool fever);
    void playWrongBounce();
    void playWallBounce();
    void playMinionStun();
    void playCupidHurt();
    void playDarkCast();
    void playBossHit();
    void playIceShatter();
    void playDash();
    void playPortalWarp();
    void playFeverStart();
    void playSniperAim();
    void playCurseExplode();
    void playAchievement();
    void playUpgradePick();
    void playPowerUp();
    void playLevelClear();
    void playVictory();
    void playGameOver();

    void update();

private:
    void playBuffer(const sf::SoundBuffer& buffer, float baseVolume = 60.0f, float pitch = 1.0f);
    void applyMusicSettings();

    sf::SoundBuffer m_bowShoot;
    sf::SoundBuffer m_arrowLatch;
    sf::SoundBuffer m_heartCaught;
    sf::SoundBuffer m_heartLaunch;
    sf::SoundBuffer m_loveMatch;
    sf::SoundBuffer m_wrongBounce;
    sf::SoundBuffer m_wallBounce;
    sf::SoundBuffer m_minionStun;
    sf::SoundBuffer m_cupidHurt;
    sf::SoundBuffer m_darkCast;
    sf::SoundBuffer m_bossHit;
    sf::SoundBuffer m_iceShatter;
    sf::SoundBuffer m_dash;
    sf::SoundBuffer m_portalWarp;
    sf::SoundBuffer m_feverStart;
    sf::SoundBuffer m_sniperAim;
    sf::SoundBuffer m_curseExplode;
    sf::SoundBuffer m_achievement;
    sf::SoundBuffer m_upgradePick;
    sf::SoundBuffer m_powerUp;
    sf::SoundBuffer m_levelClear;
    sf::SoundBuffer m_victory;
    sf::SoundBuffer m_gameOver;

    // 4 Procedural Looping Music Tracks
    sf::SoundBuffer m_musicMenuBuf;
    sf::SoundBuffer m_musicGameplayBuf;
    sf::SoundBuffer m_musicBossBuf;
    sf::SoundBuffer m_musicDuelBuf;
    std::unique_ptr<sf::Sound> m_musicPlayer;
    MusicTrack m_currentTrack = MusicTrack::None;
    bool m_feverPitch = false;

    std::vector<std::unique_ptr<sf::Sound>> m_activeSounds;
    bool m_initialized = false;
    bool m_muted = false;
    int m_musicVolume = 55;
    int m_sfxVolume = 75;
};
