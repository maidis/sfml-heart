#pragma once

#include <SFML/Audio.hpp>
#include <memory>
#include <vector>

class SoundManager {
public:
    SoundManager();

    void init();
    void setMuted(bool muted) { m_muted = muted; }
    bool isMuted() const { return m_muted; }
    void toggleMute() { m_muted = !m_muted; }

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
    void playLevelClear();
    void playVictory();
    void playGameOver();

    void update();

private:
    void playBuffer(const sf::SoundBuffer& buffer, float volume = 60.0f, float pitch = 1.0f);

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
    sf::SoundBuffer m_levelClear;
    sf::SoundBuffer m_victory;
    sf::SoundBuffer m_gameOver;

    std::vector<std::unique_ptr<sf::Sound>> m_activeSounds;
    bool m_initialized = false;
    bool m_muted = false;
};
