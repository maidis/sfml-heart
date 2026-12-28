#pragma once

#include <SFML/Graphics.hpp>
#include <SFML/System/String.hpp>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace math {

constexpr float PI = 3.14159265358979323846f;
constexpr float TWO_PI = 2.0f * PI;

inline float lengthSq(sf::Vector2f v) { return v.x * v.x + v.y * v.y; }
inline float length(sf::Vector2f v) { return std::sqrt(lengthSq(v)); }

inline sf::Vector2f normalize(sf::Vector2f v) {
    float len = length(v);
    if (len < 1e-5f) return {1.0f, 0.0f};
    return {v.x / len, v.y / len};
}

inline float dot(sf::Vector2f a, sf::Vector2f b) { return a.x * b.x + a.y * b.y; }
inline float distance(sf::Vector2f a, sf::Vector2f b) { return length(a - b); }
inline float clamp(float val, float lo, float hi) { return std::max(lo, std::min(hi, val)); }
inline float lerp(float a, float b, float t) { return a + (b - a) * t; }
inline sf::Vector2f lerp(sf::Vector2f a, sf::Vector2f b, float t) { return {lerp(a.x, b.x, t), lerp(a.y, b.y, t)}; }
inline float angleOf(sf::Vector2f v) { return std::atan2(v.y, v.x); }
inline sf::Vector2f fromAngle(float radians) { return {std::cos(radians), std::sin(radians)}; }

inline sf::String utf8(const std::string& text) {
    return sf::String::fromUtf8(text.begin(), text.end());
}

inline sf::Color withAlpha(sf::Color c, std::uint8_t a) {
    return sf::Color(c.r, c.g, c.b, a);
}

inline sf::Color darken(sf::Color c, float factor) {
    return sf::Color(
        static_cast<std::uint8_t>(clamp(c.r * factor, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(clamp(c.g * factor, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(clamp(c.b * factor, 0.0f, 255.0f)),
        c.a
    );
}

inline sf::Color brighten(sf::Color c, float add) {
    return sf::Color(
        static_cast<std::uint8_t>(clamp(c.r + add, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(clamp(c.g + add, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(clamp(c.b + add, 0.0f, 255.0f)),
        c.a
    );
}

// Parametric heart curve from the original sfml-heart project
inline std::vector<sf::Vector2f> generateHeartPoints(int segments = 64) {
    std::vector<sf::Vector2f> pts;
    pts.reserve(segments);
    for (int i = 0; i < segments; ++i) {
        float t = TWO_PI * static_cast<float>(i) / static_cast<float>(segments);
        float s = std::sin(t);
        float x = 16.0f * s * s * s;
        float y = -(13.0f * std::cos(t) - 5.0f * std::cos(2.0f * t)
                    - 2.0f * std::cos(3.0f * t) - std::cos(4.0f * t));
        pts.emplace_back(x / 16.0f, (y - 2.2f) / 16.0f);
    }
    return pts;
}

struct HeartPaletteEntry {
    sf::Color fill;
    sf::Color deep;
    sf::Color glow;
    sf::Color highlight;
    const char* name;
};

inline const std::array<HeartPaletteEntry, 7>& heartPalette() {
    static const std::array<HeartPaletteEntry, 7> kPalette = {{
        {sf::Color(255, 48, 92),  sf::Color(158, 16, 52),  sf::Color(255, 86, 134),  sf::Color(255, 205, 218), "Kirmizi"},
        {sf::Color(36, 212, 255), sf::Color(12, 112, 165), sf::Color(90, 232, 255),  sf::Color(212, 250, 255), "Turkuaz"},
        {sf::Color(255, 204, 38), sf::Color(168, 108, 12), sf::Color(255, 224, 96),  sf::Color(255, 250, 206), "Altin"},
        {sf::Color(44, 238, 146), sf::Color(14, 132, 76),  sf::Color(92, 252, 178),  sf::Color(210, 255, 232), "Zumrut"},
        {sf::Color(196, 98, 255), sf::Color(108, 36, 168), sf::Color(218, 148, 255), sf::Color(244, 220, 255), "Lavanta"},
        {sf::Color(255, 118, 46), sf::Color(168, 56, 16),  sf::Color(255, 162, 92),  sf::Color(255, 228, 198), "Mercan"},
        {sf::Color(255, 92, 196), sf::Color(162, 28, 114), sf::Color(255, 146, 218), sf::Color(255, 224, 245), "Pembe"},
    }};
    return kPalette;
}

struct RealmTheme {
    sf::Color skyTop;
    sf::Color skyBottom;
    sf::Color auroraColor;
    sf::Color arenaTint;
    sf::Color borderColor;
    sf::Color floorAccent;
    sf::Color pillarFill;
    sf::Color pillarTrim;
    sf::Color ambientMote;
    bool stormyLightning = false;
    bool volcanicEmbers = false;
    bool eclipseMoon = false;
};

inline RealmTheme realmThemeForLevel(int levelNumber) {
    int idx = (levelNumber <= 8) ? (levelNumber - 1) : ((levelNumber - 1) % 8);
    switch (idx) {
        case 0: // 1: Uyanis Bahcesi (Rose-Indigo Blossom Garden)
            return {sf::Color(22, 11, 44), sf::Color(62, 20, 68), sf::Color(255, 95, 165, 36),
                    sf::Color(18, 8, 34, 125), sf::Color(255, 168, 210, 110), sf::Color(255, 195, 225, 28),
                    sf::Color(86, 62, 118), sf::Color(255, 205, 175), sf::Color(255, 180, 218), false, false, false};
        case 1: // 2: Tas Sutunlar Vadisi (Golden Twilight Temple)
            return {sf::Color(24, 15, 42), sf::Color(74, 38, 52), sf::Color(255, 180, 80, 34),
                    sf::Color(22, 14, 32, 130), sf::Color(255, 210, 130, 120), sf::Color(255, 218, 140, 30),
                    sf::Color(102, 82, 108), sf::Color(255, 216, 145), sf::Color(255, 224, 145), false, false, false};
        case 2: // 3: Ruzgar ve Kapilar Gecidi (Emerald Aurora Skybridge)
            return {sf::Color(8, 26, 44), sf::Color(16, 56, 66), sf::Color(55, 240, 195, 32),
                    sf::Color(8, 24, 38, 130), sf::Color(105, 240, 215, 115), sf::Color(110, 245, 220, 28),
                    sf::Color(36, 76, 98), sf::Color(125, 245, 225), sf::Color(145, 255, 232), false, false, false};
        case 3: // 4: Golge Pusu Ormani (Deep Amethyst Forest)
            return {sf::Color(20, 8, 42), sf::Color(48, 14, 68), sf::Color(175, 70, 255, 36),
                    sf::Color(16, 7, 32, 135), sf::Color(195, 118, 255, 118), sf::Color(195, 125, 255, 28),
                    sf::Color(62, 34, 96), sf::Color(215, 145, 255), sf::Color(210, 150, 255), false, false, false};
        case 4: // 5: Firtina Bulutlari (Sapphire Storm Sky + Lightning)
            return {sf::Color(10, 18, 42), sf::Color(24, 42, 74), sf::Color(110, 185, 255, 36),
                    sf::Color(10, 18, 38, 132), sf::Color(140, 210, 255, 120), sf::Color(160, 220, 255, 28),
                    sf::Color(48, 66, 102), sf::Color(165, 225, 255), sf::Color(190, 235, 255), true, false, false};
        case 5: // 6: Boyut Kapilari Kalesi (Volcanic Obsidian Citadel + Embers)
            return {sf::Color(26, 7, 22), sf::Color(68, 16, 26), sf::Color(255, 85, 45, 36),
                    sf::Color(22, 6, 18, 138), sf::Color(255, 122, 78, 125), sf::Color(255, 135, 85, 30),
                    sf::Color(62, 24, 38), sf::Color(255, 128, 72), sf::Color(255, 155, 80), false, true, false};
        case 6: // 7: Kizil Tutulma Avlusu (Blood-Moon Eclipse Courtyard)
            return {sf::Color(24, 5, 24), sf::Color(62, 8, 34), sf::Color(245, 42, 95, 42),
                    sf::Color(20, 5, 22, 138), sf::Color(255, 76, 126, 135), sf::Color(255, 82, 132, 32),
                    sf::Color(56, 18, 44), sf::Color(255, 88, 145), sf::Color(255, 110, 155), false, true, true};
        default: // 8: Lord Malakor'un Tahti (Shattered Crystal Cathedral)
            return {sf::Color(18, 4, 28), sf::Color(58, 10, 48), sf::Color(230, 48, 160, 44),
                    sf::Color(16, 4, 26, 140), sf::Color(255, 92, 180, 145), sf::Color(255, 195, 125, 34),
                    sf::Color(52, 18, 66), sf::Color(245, 105, 225), sf::Color(255, 200, 140), true, true, true};
    }
}

} // namespace math
