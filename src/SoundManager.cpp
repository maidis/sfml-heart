#include "SoundManager.hpp"
#include "MathUtils.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace {

constexpr unsigned int kSampleRate = 44100;
constexpr unsigned int kMusicRate = 22050;

bool loadMono(sf::SoundBuffer& buf, const std::vector<std::int16_t>& samples, unsigned int rate = kSampleRate) {
    return buf.loadFromSamples(samples.data(), samples.size(), 1, rate, {sf::SoundChannel::Mono});
}

std::int16_t toSample(float v) {
    return static_cast<std::int16_t>(math::clamp(v, -1.0f, 1.0f) * 30000.0f);
}

float midiToFreq(int midi) {
    return 440.0f * std::pow(2.0f, static_cast<float>(midi - 69) / 12.0f);
}

// Synthesize a clean seamless looping musical track from chord progression + arp pattern + bass
std::vector<std::int16_t> makeLoopTrack(float bpm,
                                        const std::array<std::array<int, 4>, 4>& chords,
                                        const std::array<int, 16>& arpPattern,
                                        bool drivingBass,
                                        bool darkTimbre) {
    const float beatSec = 60.0f / bpm;
    const float stepSec = beatSec * 0.25f; // 16th note
    const int totalBars = 4;
    const int stepsPerBar = 16;
    const float totalSec = stepSec * static_cast<float>(totalBars * stepsPerBar);
    const std::size_t n = static_cast<std::size_t>(totalSec * kMusicRate);
    std::vector<std::int16_t> out(n);

    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(kMusicRate);
        int globalStep = static_cast<int>(t / stepSec);
        int bar = (globalStep / stepsPerBar) % totalBars;
        int step = globalStep % stepsPerBar;
        float stepT = t - static_cast<float>(globalStep) * stepSec;
        float barT = t - static_cast<float>(bar * stepsPerBar) * stepSec;

        const auto& chord = chords[bar];

        // 1. Warm harmonic pad (root + 5th + 7th/3rd)
        float padEnv = std::min(1.0f, barT / 0.08f) * (1.0f - 0.15f * (barT / (stepSec * 16.0f)));
        float pad = 0.0f;
        for (int k = 0; k < 3; ++k) {
            float f = midiToFreq(chord[k]);
            pad += std::sin(math::TWO_PI * f * t) * 0.10f;
        }
        pad *= padEnv;

        // 2. Melodic plucked harp / synth arpeggio
        int noteIdx = arpPattern[step];
        float arp = 0.0f;
        if (noteIdx >= 0) {
            int midi = chord[noteIdx % 4] + (noteIdx >= 4 ? 12 : 0);
            float f = midiToFreq(midi);
            float env = std::min(1.0f, stepT / 0.008f) * std::exp(-stepT * (darkTimbre ? 11.0f : 8.5f));
            float wave = std::sin(math::TWO_PI * f * t) * 0.65f
                       + std::sin(math::TWO_PI * f * 2.0f * t) * (darkTimbre ? 0.30f : 0.22f)
                       + std::sin(math::TWO_PI * f * 3.0f * t) * (darkTimbre ? 0.15f : 0.06f);
            arp = wave * env * 0.28f;
        }

        // 3. Rhythmic bass pulse
        float bass = 0.0f;
        bool bassHit = drivingBass ? (step % 2 == 0) : (step == 0 || step == 6 || step == 8 || step == 14);
        if (bassHit) {
            float bf = midiToFreq(chord[0] - 12);
            float bEnv = std::min(1.0f, stepT / 0.006f) * std::exp(-stepT * (drivingBass ? 10.0f : 6.0f));
            bass = (std::sin(math::TWO_PI * bf * t) * 0.7f + std::sin(math::TWO_PI * bf * 2.0f * t) * 0.2f) * bEnv * 0.24f;
        }

        // 4. Soft rhythmic percussive tick (kick on 0/8, light hi-hat on offbeats)
        float perc = 0.0f;
        if (drivingBass && (step == 0 || step == 8)) {
            float kEnv = std::exp(-stepT * 26.0f);
            float kf = 52.0f + 95.0f * std::exp(-stepT * 38.0f);
            perc += std::sin(math::TWO_PI * kf * stepT) * kEnv * 0.22f;
        } else if (drivingBass && (step % 4 == 2)) {
            float hEnv = std::exp(-stepT * 55.0f);
            perc += std::sin(t * 14231.0f + std::sin(t * 4871.0f) * 5.0f) * hEnv * 0.08f;
        }

        // Smooth tiny fade at loop boundaries (first/last 15ms) to guarantee zero clicks
        float edge = 1.0f;
        if (t < 0.015f) edge = t / 0.015f;
        else if (totalSec - t < 0.015f) edge = (totalSec - t) / 0.015f;

        out[i] = toSample((pad + arp + bass + perc) * edge * 0.85f);
    }
    return out;
}

std::vector<std::int16_t> makeBowShoot() {
    const std::size_t n = static_cast<std::size_t>(0.18f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::exp(-t * 22.0f);
        phase += math::TWO_PI * (260.0f + 420.0f * std::exp(-t * 28.0f)) / kSampleRate;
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
        phase += math::TWO_PI * (220.0f + 620.0f * (1.0f - std::exp(-t * 16.0f))) / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.55f + std::sin(phase * 1.5f) * 0.25f) * std::exp(-t * 14.0f) * 0.75f);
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
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f
                      + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f
                      + std::sin(math::TWO_PI * notes[k] * 3.0f * lt) * 0.10f) * env * 0.35f;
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
        float wobble = std::sin(math::TWO_PI * 22.0f * t) * 24.0f;
        p1 += math::TWO_PI * (215.0f - 70.0f * (t / 0.24f) + wobble) / kSampleRate;
        p2 += math::TWO_PI * (278.0f - 95.0f * (t / 0.24f) - wobble * 0.5f) / kSampleRate;
        s[i] = toSample((std::sin(p1) * 0.55f + std::sin(p2) * 0.45f) * std::exp(-t * 14.0f) * 0.65f);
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
        phase += math::TWO_PI * (520.0f - 280.0f * (t / 0.28f) + std::sin(t * 90.0f) * 45.0f) / kSampleRate;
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
        s[i] = toSample((std::sin(p1) + 0.5f * std::sin(p2) + 0.25f * std::sin(p1 * 3.0f)) * std::exp(-t * 9.5f) * 0.45f);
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
        float shimmer = (std::sin(math::TWO_PI * 880.0f * t) * 0.35f + std::sin(math::TWO_PI * 1318.5f * t) * 0.25f) * std::exp(-t * 13.0f);
        s[i] = toSample((boom + shimmer) * 0.75f);
    }
    return s;
}

std::vector<std::int16_t> makeIceShatter() {
    const std::size_t n = static_cast<std::size_t>(0.32f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float bells[5] = {1567.98f, 2093.0f, 2637.02f, 3135.96f, 3520.0f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 5; ++k) {
            float off = k * 0.016f;
            if (t >= off) sum += std::sin(math::TWO_PI * bells[k] * (t - off)) * std::exp(-(t - off) * 16.0f) * 0.26f;
        }
        float crackle = std::sin(t * 17231.0f + std::sin(t * 5321.0f) * 8.0f) * 0.22f * std::exp(-t * 24.0f);
        s[i] = toSample(sum + crackle);
    }
    return s;
}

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

std::vector<std::int16_t> makePortalWarp() {
    const std::size_t n = static_cast<std::size_t>(0.30f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float env = std::sin(math::clamp(t / 0.03f, 0.0f, 1.0f) * math::PI * 0.5f) * std::exp(-t * 9.0f);
        phase += math::TWO_PI * (320.0f + 780.0f * std::sin(t * 28.0f) * 0.35f + 520.0f * (t / 0.30f)) / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.6f + std::sin(phase * 1.5f) * 0.3f) * env * 0.72f);
    }
    return s;
}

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
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f)
                       * std::min(1.0f, lt / 0.01f) * std::exp(-lt * 5.2f) * 0.28f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makeSniperAim() {
    const std::size_t n = static_cast<std::size_t>(0.15f * kSampleRate);
    std::vector<std::int16_t> s(n);
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        s[i] = toSample(std::sin(math::TWO_PI * 1240.0f * t) * std::exp(-t * 22.0f) * 0.45f);
    }
    return s;
}

std::vector<std::int16_t> makeCurseExplode() {
    const std::size_t n = static_cast<std::size_t>(0.48f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        phase += math::TWO_PI * (140.0f - 85.0f * (t / 0.48f)) / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.7f + std::sin(phase * 1.33f) * 0.35f) * std::exp(-t * 6.5f) * 0.78f);
    }
    return s;
}

std::vector<std::int16_t> makeAchievement() {
    const std::size_t n = static_cast<std::size_t>(0.65f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[4] = {659.25f, 880.0f, 1174.66f, 1318.51f};
    const float off[4] = {0.0f, 0.07f, 0.14f, 0.22f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
            if (t >= off[k]) {
                float lt = t - off[k];
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f)
                       * std::min(1.0f, lt / 0.008f) * std::exp(-lt * 6.0f) * 0.30f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makeUpgradePick() {
    const std::size_t n = static_cast<std::size_t>(0.45f * kSampleRate);
    std::vector<std::int16_t> s(n);
    const float notes[3] = {523.25f, 783.99f, 1046.50f};
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        float sum = 0.0f;
        for (int k = 0; k < 3; ++k) {
            float o = k * 0.055f;
            if (t >= o) {
                float lt = t - o;
                sum += std::sin(math::TWO_PI * notes[k] * lt) * std::exp(-lt * 7.0f) * 0.34f;
            }
        }
        s[i] = toSample(sum);
    }
    return s;
}

std::vector<std::int16_t> makePowerUp() {
    const std::size_t n = static_cast<std::size_t>(0.35f * kSampleRate);
    std::vector<std::int16_t> s(n);
    float phase = 0.0f;
    for (std::size_t i = 0; i < n; ++i) {
        float t = static_cast<float>(i) / kSampleRate;
        phase += math::TWO_PI * (440.0f + 760.0f * (t / 0.35f)) / kSampleRate;
        s[i] = toSample((std::sin(phase) * 0.6f + std::sin(phase * 2.0f) * 0.25f) * std::exp(-t * 8.0f) * 0.72f);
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
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.25f)
                       * std::min(1.0f, lt / 0.01f) * std::exp(-lt * 5.2f) * 0.30f;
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
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f + std::sin(math::TWO_PI * notes[k] * 2.0f * lt) * 0.20f)
                       * std::min(1.0f, lt / 0.012f) * std::exp(-lt * 3.1f) * 0.24f;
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
                sum += (std::sin(math::TWO_PI * notes[k] * lt) * 0.65f + std::sin(math::TWO_PI * notes[k] * 0.5f * lt) * 0.30f)
                       * std::min(1.0f, lt / 0.015f) * std::exp(-lt * 4.5f) * 0.32f;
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
    ok &= loadMono(m_achievement, makeAchievement());
    ok &= loadMono(m_upgradePick, makeUpgradePick());
    ok &= loadMono(m_powerUp, makePowerUp());
    ok &= loadMono(m_levelClear, makeLevelClear());
    ok &= loadMono(m_victory, makeVictory());
    ok &= loadMono(m_gameOver, makeGameOver());

    // 4 Synthesized Looping Music Tracks!
    // Menu: Dreamy romantic Cmaj7 - Am7 - Fmaj7 - G7
    ok &= loadMono(m_musicMenuBuf, makeLoopTrack(
        96.0f,
        {{{60, 64, 67, 71}, {57, 60, 64, 67}, {53, 57, 60, 64}, {55, 59, 62, 67}}},
        {{0, -1, 1, -1, 2, -1, 3, -1, 4, -1, 2, -1, 3, -1, 1, -1}},
        false, false), kMusicRate);

    // Gameplay: Energetic bright synth-harp groove (Am - F - C - G)
    ok &= loadMono(m_musicGameplayBuf, makeLoopTrack(
        126.0f,
        {{{57, 60, 64, 69}, {53, 57, 60, 65}, {60, 64, 67, 72}, {55, 59, 62, 67}}},
        {{0, 2, 1, 3, 4, 2, 3, 1, 0, 2, 4, 3, 2, 1, 3, -1}},
        true, false), kMusicRate);

    // Boss: Intense dark minor driving battle (Dm - Bb - Gm - A7)
    ok &= loadMono(m_musicBossBuf, makeLoopTrack(
        142.0f,
        {{{50, 53, 57, 62}, {46, 50, 53, 58}, {43, 46, 50, 55}, {45, 49, 52, 57}}},
        {{0, 3, 2, 3, 4, 3, 1, 2, 0, 4, 3, 2, 4, 2, 1, 3}},
        true, true), kMusicRate);

    // 2P Duel: Fast bouncy competitive party groove (F - G - Em - Am)
    ok &= loadMono(m_musicDuelBuf, makeLoopTrack(
        138.0f,
        {{{53, 57, 60, 65}, {55, 59, 62, 67}, {52, 55, 59, 64}, {57, 60, 64, 69}}},
        {{0, -1, 2, 3, 4, -1, 3, 2, 1, 2, 4, -1, 3, 1, 2, 0}},
        true, false), kMusicRate);

    m_initialized = ok;
}

void SoundManager::setMuted(bool muted) {
    m_muted = muted;
    applyMusicSettings();
}

void SoundManager::setMusicVolume(int percent) {
    m_musicVolume = std::clamp(percent, 0, 100);
    applyMusicSettings();
}

void SoundManager::setSfxVolume(int percent) {
    m_sfxVolume = std::clamp(percent, 0, 100);
}

void SoundManager::applyMusicSettings() {
    if (!m_musicPlayer) return;
    float vol = m_muted ? 0.0f : (static_cast<float>(m_musicVolume) * 0.42f);
    m_musicPlayer->setVolume(vol);
    m_musicPlayer->setPitch(m_feverPitch ? 1.07f : 1.0f);
}

void SoundManager::setMusicTrack(MusicTrack track, bool feverBoost) {
    if (!m_initialized) return;
    if (track == m_currentTrack) {
        if (m_feverPitch != feverBoost) {
            m_feverPitch = feverBoost;
            applyMusicSettings();
        }
        return;
    }

    m_currentTrack = track;
    m_feverPitch = feverBoost;

    if (m_musicPlayer) {
        m_musicPlayer->stop();
        m_musicPlayer.reset();
    }

    const sf::SoundBuffer* buf = nullptr;
    switch (track) {
        case MusicTrack::Menu:     buf = &m_musicMenuBuf; break;
        case MusicTrack::Gameplay: buf = &m_musicGameplayBuf; break;
        case MusicTrack::Boss:     buf = &m_musicBossBuf; break;
        case MusicTrack::Duel:     buf = &m_musicDuelBuf; break;
        case MusicTrack::None:     return;
    }

    if (buf) {
        m_musicPlayer = std::make_unique<sf::Sound>(*buf);
        m_musicPlayer->setLooping(true);
        applyMusicSettings();
        m_musicPlayer->play();
    }
}

void SoundManager::playBuffer(const sf::SoundBuffer& buffer, float baseVolume, float pitch) {
    if (!m_initialized || m_muted || m_sfxVolume <= 0) return;
    update();
    if (m_activeSounds.size() >= 30) {
        m_activeSounds.erase(m_activeSounds.begin());
    }
    auto sound = std::make_unique<sf::Sound>(buffer);
    sound->setVolume(baseVolume * (static_cast<float>(m_sfxVolume) / 100.0f));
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

void SoundManager::playBowShoot() { playBuffer(m_bowShoot, 58.0f, 1.0f); }
void SoundManager::playArrowLatch() { playBuffer(m_arrowLatch, 66.0f, 1.0f); }
void SoundManager::playHeartCaught() { playBuffer(m_heartCaught, 54.0f, 1.05f); }
void SoundManager::playHeartLaunch(float chargeRatio) {
    playBuffer(m_heartLaunch, 62.0f + chargeRatio * 15.0f, 0.92f + chargeRatio * 0.35f);
}
void SoundManager::playLoveMatch(int combo, bool fever) {
    float semitones = static_cast<float>(std::min(combo - 1, 12));
    float pitch = std::pow(2.0f, semitones / 12.0f) * (fever ? 1.06f : 1.0f);
    playBuffer(m_loveMatch, fever ? 82.0f : 74.0f, pitch);
}
void SoundManager::playWrongBounce() { playBuffer(m_wrongBounce, 64.0f, 1.0f); }
void SoundManager::playWallBounce() { playBuffer(m_wallBounce, 44.0f, 1.0f); }
void SoundManager::playMinionStun() { playBuffer(m_minionStun, 72.0f, 1.0f); }
void SoundManager::playCupidHurt() { playBuffer(m_cupidHurt, 76.0f, 1.0f); }
void SoundManager::playDarkCast() { playBuffer(m_darkCast, 60.0f, 1.0f); }
void SoundManager::playBossHit() { playBuffer(m_bossHit, 82.0f, 1.0f); }
void SoundManager::playIceShatter() { playBuffer(m_iceShatter, 74.0f, 1.0f); }
void SoundManager::playDash() { playBuffer(m_dash, 60.0f, 1.05f); }
void SoundManager::playPortalWarp() { playBuffer(m_portalWarp, 70.0f, 1.0f); }
void SoundManager::playFeverStart() { playBuffer(m_feverStart, 80.0f, 1.0f); }
void SoundManager::playSniperAim() { playBuffer(m_sniperAim, 52.0f, 1.0f); }
void SoundManager::playCurseExplode() { playBuffer(m_curseExplode, 78.0f, 1.0f); }
void SoundManager::playAchievement() { playBuffer(m_achievement, 80.0f, 1.0f); }
void SoundManager::playUpgradePick() { playBuffer(m_upgradePick, 75.0f, 1.0f); }
void SoundManager::playPowerUp() { playBuffer(m_powerUp, 74.0f, 1.0f); }
void SoundManager::playLevelClear() { playBuffer(m_levelClear, 74.0f, 1.0f); }
void SoundManager::playVictory() { playBuffer(m_victory, 84.0f, 1.0f); }
void SoundManager::playGameOver() { playBuffer(m_gameOver, 78.0f, 1.0f); }
