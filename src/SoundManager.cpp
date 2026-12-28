#include "SoundManager.hpp"
#include "MathUtils.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr unsigned int kSampleRate = 44100;

bool loadMono(sf::SoundBuffer& buf, const std::vector<std::int16_t>& samples) {
    return buf.loadFromSamples(samples.data(), samples.size(), 1, kSampleRate, {sf::SoundChannel::Mono});
}

std::int16_t toSample(float v) {
    return static_cast<std::int16_t>(math::clamp(v, -1.0f, 1.0f) * 30000.0f);
}

std::vector<std::int16_t> makeBowShoot() {
    const std::size_t n = static_cast<std::size_t>(0.18f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 22.0f);
        float freq = 260.0f + 420.0f * std::exp(-t * 28.0f);
        phase += math::TWO_PI * freq / kSampleRate;
        float tone = std::sin(phase) * 0.65f + std::sin(phase * 2.0f) * 0.25f;
        float noise = std::sin(t * 9431.0f + std::sin(t * 3127.0f) * 6.0f) * 0.2f * std::exp(-t * 32.0f);
        s[i] = toSample((tone + noise) * env * 0.7f);
    }
    return s;
}

std::vector<std::int16_t> makeArrowLatch() {
    const std::size_t n = static_cast<std::size_t>(0.20f * kSampleRate);
    std::vector<std::int16_t> s(n);
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 18.0f);
        float v = std::sin(math::TWO_PI * 523.25f * t) * 0.55f
                + std::sin(math::TWO_PI * 783.99f * t) * 0.35f
                + std::sin(math::TWO_PI * 1046.5f * t) * 0.20f;
        s[i] = toSample(v * env * 0.75f);
    }
    return s;
}

std::vector<std::int16_t> makeHeartCaught() {
    const std::size_t n = static_cast<std::size_t>(0.14f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::sin(math::clamp(t / 0.015f, 0.0f, 1.0f) * math::PI * 0.5f) * std::exp(-t * 24.0f);
        phase += math::TWO_PI * (380.0f + 340.0f * (t / 0.14f)) / kSampleRate;
        s[i] = toSample(std::sin(phase) * env * 0.65f);
    }
    return s;
}

std::vector<std::int16_t> makeHeartLaunch() {
    const std::size_t n = static_cast<std::size_t>(0.22f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 14.0f);
        float freq = 220.0f + 620.0f * (1.0f - std::exp(-t * 16.0f));
        phase += math::TWO_PI * freq / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.55f + std::sin(phase * 1.5f) * 0.25f) * env * 0.75f);
    }
    return s;
}

std::vector<std::int16_t> makeLoveMatch() {
    const std::size_t n = static_cast<std::size_t>(0.55f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[4] = {523.25f, 659.25f, 783.99f, 1046.50f};
    const float offsets[4] = {0.0f, 0.045f, 0.09f, 0.14f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
            if (t >= offsets[k]) {
                float lt = t - offsets[k];
                float env = std::min(1.0f, lt / 0.008f) * std::exp(-lt * 7.5f);
                float tone = std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                           + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f
                           + std::sin(math::TWO_PI * notes[k] * 3.0f * lt) * 0.10f;
                sum += tone * env * 0.35f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makeWrongBounce() {
    const std::size_t n = static_cast<std::size_t>(0.24f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float p1 = 0.0f, p2 = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 14.0f);
        float wobble = std::sin(math::TWO_PI * 22.0f * t) * 24.0f;
        p1 += math::TWO_PI * (215.0f - 70.0f * (t / 0.24f) + wobble) / kSampleRate;
        p2 += math::TWO_PI * (278.0f - 95.0f * (t / 0.24f) - wobble * 0.5f) / kSampleRate;
        s[i] = toSample((std::sin(p1) * 0.55f + std::sin(p2) * 0.45f) * env * 0.65f);
    }
    return s;
}

std::vector<std::int16_t> makeWallBounce() {
    const std::size_t n = static_cast<std::size_t>(0.09f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        phase += math::TWO_PI * (310.0f - 120.0f * (t / 0.09f)) / kSampleRate;
        s[i] = toSample(std::sin(phase) * std::exp(-t * 36.0f) * 0.55f);
    }
    return s;
}

std::vector<std::int16_t> makeMinionStun() {
    const std::size_t n = static_cast<std::size_t>(0.28f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float freq = 520.0f - 280.0f * (t / 0.28f) + std::sin(t * 90.0f) * 45.0f;
        phase += math::TWO_PI * freq / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.65f + std::sin(phase * 1.5f) * 0.25f) * std::exp(-t * 11.0f) * 0.72f);
    }
    return s;
}

std::vector<std::int16_t> makeCupidHurt() {
    const std::size_t n = static_cast<std::size_t>(0.34f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float p1 = 0.0f, p2 = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        p1 += math::TWO_PI * (340.0f - 210.0f * (t / 0.34f)) / kSampleRate;
        p2 += math::TWO_PI * (250.0f - 140.0f * (t / 0.34f)) / kSampleRate;
        float buzz = std::sin(p1) + 0.5f * std::sin(p2) + 0.25f * std::sin(p1 * 3.0f);
        s[i] = toSample(buzz * std::exp(-t * 9.5f) * 0.45f);
    }
    return s;
}

std::vector<std::int16_t> makeDarkCast() {
    const std::size_t n = static_cast<std::size_t>(0.30f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::sin(math::clamp(t / 0.04f, 0.0f, 1.0f) * math::PI * 0.5f) * std::exp(-t * 10.0f);
        phase += math::TWO_PI * (145.0f + 160.0f * std::exp(-t * 8.0f)) / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.55f + std::sin(phase * 1.414f) * 0.35f) * env * 0.72f);
    }
    return s;
}

std::vector<std::int16_t> makeBossHit() {
    const std::size_t n = static_cast<std::size_t>(0.46f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float lowPhase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        lowPhase += math::TWO_PI * (160.0f - 90.0f * (t / 0.46f)) / kSampleRate;
        float boom = std::sin(lowPhase) * 0.7f * std::exp(-t * 8.0f);
        float shimmer = (std::sin(math::TWO_PI * 880.0f * t) * 0.35f
                       + std::sin(math::TWO_PI * 1318.5f * t) * 0.25f) * std::exp(-t * 13.0f);
        s[i] = toSample((boom + shimmer) * 0.75f);
    }
    return s;
}

// Crisp crystalline ice shatter!
std::vector<std::int16_t> makeIceShatter() {
    const std::size_t n = static_cast<std::size_t>(0.32f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float bells[5] = {1567.98f, 2093.0f, 2637.02f, 3135.96f, 3520.0f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 5; ++k) {
            float off = k * 0.016f;
            if (t >= off) {
                float lt = t - off;
                sum += std::sin(math::TWO_PI * bells[k] * lt) * std::exp(-lt * 16.0f) * 0.26f;
            }
        }
        float crackle = std::sin(t * 17231.0f + std::sin(t * 5321.0f) * 8.0f) * 0.22f * std::exp(-t * 24.0f);
        s[i] = toSample(sum + crackle);
    }
    return s;
}

// Airy angel-wing dash whoosh!
std::vector<std::int16_t> makeDash() {
    const std::size_t n = static_cast<std::size_t>(0.19f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::sin(math::clamp(t / 0.025f, 0.0f, 1.0f) * math::PI * 0.5f) * std::exp(-t * 16.0f);
        phase += math::TWO_PI * (340.0f + 560.0f * (1.0f - t / 0.19f)) / kSampleRate;
        float air = std::sin(t * 11213.0f + std::sin(t * 4231.0f) * 5.0f) * 0.35f;
        s[i] = toSample((std::sin(phase) * 0.45f + air) * env * 0.78f);
    }
    return s;
}

// Sci-fi magical portal warp shimmer!
std::vector<std::int16_t> makePortalWarp() {
    const std::size_t n = static_cast<std::size_t>(0.30f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::sin(math::clamp(t / 0.03f, 0.0f, 1.0f) * math::PI * 0.5f) * std::exp(-t * 9.0f);
        float freq = 320.0f + 780.0f * std::sin(t * 28.0f) * 0.35f + 520.0f * (t / 0.30f);
        phase += math::TWO_PI * freq / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.6f + std::sin(phase * 1.5f) * 0.3f) * env * 0.72f);
    }
    return s;
}

// Golden FEVER MODE activation chord!
std::vector<std::int16_t> makeFeverStart() {
    const std::size_t n = static_cast<std::size_t>(0.72f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[5] = {587.33f, 739.99f, 880.0f, 1174.66f, 1479.98f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 5; ++k) {
            float off = k * 0.045f;
            if (t >= off) {
                float lt = t - off;
                float env = std::min(1.0f, lt / 0.01f) * std::exp(-lt * 5.2f);
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                      + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f) * env * 0.28f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

// Sharp high-pitched sniper lock-on ping!
std::vector<std::int16_t> makeSniperAim() {
    const std::size_t n = static_cast<std::size_t>(0.15f * kSampleRate);
    std::vector<std::int16_t> s(n);
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 22.0f);
        s[i] = toSample(std::sin(math::TWO_PI * 1240.0f * t) * env * 0.45f);
    }
    return s;
}

// Deep curse detonation rumble
std::vector<std::int16_t> makeCurseExplode() {
    const std::size_t n = static_cast<std::size_t>(0.48f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        phase += math::TWO_PI * (140.0f - 85.0f * (t / 0.48f)) / kSampleRate;
        float rumble = std::sin(phase) * 0.7f + std::sin(phase * 1.33f) * 0.35f;
        s[i] = toSample(rumble * std::exp(-t * 6.5f) * 0.78f);
    }
    return s;
}

std::vector<std::int16_t> makeLevelClear() {
    const std::size_t n = static_cast<std::size_t>(0.85f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[5] = {523.25f, 659.25f, 783.99f, 987.77f, 1046.50f};
    const float offsets[5] = {0.0f, 0.08f, 0.16f, 0.25f, 0.34f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 5; ++k) {
            if (t >= offsets[k]) {
                float lt = t - offsets[k];
                float env = std::min(1.0f, lt / 0.01f) * std::exp(-lt * 5.2f);
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                      + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f) * env * 0.30f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makeVictory() {
    const std::size_t n = static_cast<std::size_t>(1.4f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[7] = {392.00f, 493.88f, 587.33f, 783.99f, 987.77f, 1174.66f, 1567.98f};
    const float offsets[7] = {0.0f, 0.08f, 0.16f, 0.24f, 0.34f, 0.44f, 0.56f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 7; ++k) {
            if (t >= offsets[k]) {
                float lt = t - offsets[k];
                float env = std::min(1.0f, lt / 0.012f) * std::exp(-lt * 3.1f);
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                      + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.20f) * env * 0.24f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makeGameOver() {
    const std::size_t n = static_cast<std::size_t>(0.9f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[4] = {392.00f, 349.23f, 311.13f, 261.63f};
    const float offsets[4] = {0.0f, 0.16f, 0.32f, 0.48f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
            if (t >= offsets[k]) {
                float lt = t - offsets[k];
                float env = std::min(1.0f, lt / 0.015f) * std::exp(-lt * 4.5f);
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                      + std::sin(math::TWO_PI * notes[k] * 0.5f * lt) * 0.30f) * env * 0.32f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

} // namespace

SoundManager::SoundManager() = default;

void SoundManager::init() {
    bool ok = true;
    ok &= loadMono(m_bowShoot, makeBowShoot());
    ok &= loadMono(m_arrowLatch, makeArrowLatch());
    ok &= loadMono(m_heartCaught, makeHeartCaught());
    ok &= loadMono(m_heartLaunch, makeHeartLaunch());
    ok &= loadMono(m_loveMatch, makeLoveMatch());
    ok &= loadMono(m_wrongBounce, makeWrongBounce());
    ok &= loadMono(m_wallBounce, makeWallBounce());
    ok &= loadMono(m_minionStun, makeMinionStun());
    ok &= loadMono(m_cupidHurt, makeCupidHurt());
    ok &= loadMono(m_darkCast, makeDarkCast());
    ok &= loadMono(m_bossHit, makeBossHit());
    ok &= loadMono(m_iceShatter, makeIceShatter());
    ok &= loadMono(m_dash, makeDash());
    ok &= loadMono(m_portalWarp, makePortalWarp());
    ok &= loadMono(m_feverStart, makeFeverStart());
    ok &= loadMono(m_sniperAim, makeSniperAim());
    ok &= loadMono(m_curseExplode, makeCurseExplode());
    ok &= loadMono(m_levelClear, makeLevelClear());
    ok &= loadMono(m_victory, makeVictory());
    ok &= loadMono(m_gameOver, makeGameOver());
    m_initialized = ok;
}

void SoundManager::playBuffer(const sf::SoundBuffer& buffer, float volume, float pitch) {
    if (!m_initialized || m_muted) return;
    update();
    if (m_activeSounds.size() >= 30) {
        m_activeSounds.erase(m_activeSounds.begin());
    }
    auto sound = std::make_unique<sf::Sound>(buffer);
    sound->setVolume(volume);
    sound->setPitch(pitch);
    sound->play();
    m_activeSounds.push_back(std::move(sound));
}

void SoundManager::update() {
    m_activeSounds.erase(
        std::remove_if(m_activeSounds.begin(), m_activeSounds.end(),
                       [](const std::unique_ptr<sf::Sound>& s) {
                           return !s || s->getStatus() == sf::Sound::Status::Stopped;
                       }),
        m_activeSounds.end());
}

void SoundManager::playBowShoot() { playBuffer(m_bowShoot, 48.0f, 1.0f); }
void SoundManager::playArrowLatch() { playBuffer(m_arrowLatch, 56.0f, 1.0f); }
void SoundManager::playHeartCaught() { playBuffer(m_heartCaught, 44.0f, 1.05f); }
void SoundManager::playHeartLaunch(float chargeRatio) {
    playBuffer(m_heartLaunch, 55.0f + chargeRatio * 14.0f, 0.92f + chargeRatio * 0.35f);
}
void SoundManager::playLoveMatch(int combo, bool fever) {
    float semitones = static_cast<float>(std::min(combo - 1, 12));
    float pitch = std::pow(2.0f, semitones / 12.0f) * (fever ? 1.06f : 1.0f);
    playBuffer(m_loveMatch, fever ? 74.0f : 66.0f, pitch);
}
void SoundManager::playWrongBounce() { playBuffer(m_wrongBounce, 56.0f, 1.0f); }
void SoundManager::playWallBounce() { playBuffer(m_wallBounce, 35.0f, 1.0f); }
void SoundManager::playMinionStun() { playBuffer(m_minionStun, 64.0f, 1.0f); }
void SoundManager::playCupidHurt() { playBuffer(m_cupidHurt, 68.0f, 1.0f); }
void SoundManager::playDarkCast() { playBuffer(m_darkCast, 52.0f, 1.0f); }
void SoundManager::playBossHit() { playBuffer(m_bossHit, 74.0f, 1.0f); }
void SoundManager::playIceShatter() { playBuffer(m_iceShatter, 66.0f, 1.0f); }
void SoundManager::playDash() { playBuffer(m_dash, 52.0f, 1.05f); }
void SoundManager::playPortalWarp() { playBuffer(m_portalWarp, 62.0f, 1.0f); }
void SoundManager::playFeverStart() { playBuffer(m_feverStart, 72.0f, 1.0f); }
void SoundManager::playSniperAim() { playBuffer(m_sniperAim, 42.0f, 1.0f); }
void SoundManager::playCurseExplode() { playBuffer(m_curseExplode, 70.0f, 1.0f); }
void SoundManager::playLevelClear() { playBuffer(m_levelClear, 66.0f, 1.0f); }
void SoundManager::playVictory() { playBuffer(m_victory, 75.0f, 1.0f); }
void SoundManager::playGameOver() { playBuffer(m_gameOver, 70.0f, 1.0f); }
