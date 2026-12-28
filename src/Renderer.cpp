#include "Renderer.hpp"
#include "Localization.hpp"
#include "MathUtils.hpp"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iomanip>
#include <sstream>
#include <vector>

namespace {

const char* kPostFragShader = R"(
uniform sampler2D u_tex;
uniform vec2 u_texel;
uniform float u_fever;
uniform float u_time;

void main() {
    vec2 uv = gl_TexCoord[0].xy;

    // Subtle chromatic aberration during Fever Mode
    float ca = u_fever * 0.0022;
    vec3 base;
    base.r = texture2D(u_tex, uv + vec2(ca, 0.0)).r;
    base.g = texture2D(u_tex, uv).g;
    base.b = texture2D(u_tex, uv - vec2(ca, 0.0)).b;

    // 8-tap bright-pass optical bloom
    vec3 bloom = vec3(0.0);
    vec2 offs[8];
    offs[0] = vec2( 2.5,  0.0); offs[1] = vec2(-2.5,  0.0);
    offs[2] = vec2( 0.0,  2.5); offs[3] = vec2( 0.0, -2.5);
    offs[4] = vec2( 2.0,  2.0); offs[5] = vec2(-2.0,  2.0);
    offs[6] = vec2( 2.0, -2.0); offs[7] = vec2(-2.0, -2.0);

    for (int i = 0; i < 8; ++i) {
        vec3 s = texture2D(u_tex, uv + offs[i] * u_texel * 2.2).rgb;
        float lum = dot(s, vec3(0.299, 0.587, 0.114));
        bloom += s * smoothstep(0.42, 0.95, lum);
    }
    bloom *= (0.048 + u_fever * 0.025);

    vec3 col = base + bloom;

    // Cinematic subtle radial vignette
    vec2 d = uv - vec2(0.5);
    float vig = 1.0 - dot(d, d) * (0.42 - u_fever * 0.08);
    col *= clamp(vig, 0.72, 1.04);

    gl_FragColor = vec4(col, 1.0);
}
)";

struct UpgradeMeta {
    const char* titleTr;
    const char* titleEn;
    const char* descTr;
    const char* descEn;
    sf::Color color;
};

UpgradeMeta upgradeMeta(UpgradeId id) {
    switch (id) {
        case UpgradeId::SwiftArrow:
            return {"HIZLI YAY", "SWIFT BOW", "Ok ve kalp çekme hızı +%28 artar.", "Arrow & reel speed +28%.", sf::Color(255, 215, 85)};
        case UpgradeId::MagneticTether:
            return {"MIKNATIS İPİ", "MAGNETIC TETHER", "Kanca alanı genişler; fırlatılan kalp eşine yönelir!", "Wider hook + gentle soulmate homing on launch!", sf::Color(195, 125, 255)};
        case UpgradeId::LoveNova:
            return {"AŞK PATLAMASI", "LOVE NOVA", "Her eşleşme yakındaki buzları kırar & minyonları sersemletir!", "Every match shatters nearby ice & stuns minions!", sf::Color(255, 92, 155)};
        case UpgradeId::FlashWings:
            return {"YILDIRIM KANAT", "FLASH WINGS", "Dash bekleme süresi -%28, hareket hızı +%14!", "Dash cooldown -28% & move speed +14%!", sf::Color(85, 235, 255)};
        case UpgradeId::RicochetMaster:
            return {"SEKTİRME USTASI", "RICOCHET MASTER", "Sektirme bonusu 2x, Boss Aşk Işını hasarı +%30!", "2x bounce bonus & +30% Boss Love Beam damage!", sf::Color(255, 150, 75)};
        case UpgradeId::FeverHeart:
            return {"AŞK ATEŞİ KALBİ", "FEVER HEART", "Aşk Ateşi x3 komboda başlar ve +3 sn uzun sürer!", "Love Fever triggers at x3 Combo & lasts +3s!", sf::Color(255, 230, 90)};
        case UpgradeId::ChronoCrystal:
            return {"ZAMAN KRİSTALİ", "CHRONO CRYSTAL", "Her bölüme +10 sn, her eşleşmeye ekstra +1.5 sn!", "+10s chapter timer & +1.5s extra per match!", sf::Color(115, 248, 195)};
        default:
            return {"MELEK KALKANI", "ANGEL SHIELD", "+1 Maksimum Can kazan ve tüm canını yenile!", "+1 Max HP and full heal immediately!", sf::Color(110, 255, 165)};
    }
}

struct SkinColors {
    sf::Color wingFill, wingEdge, bodyEdge, sash, hair, halo, bow;
};

SkinColors skinPalette(int skinIdx) {
    switch (skinIdx) {
        case 1: // Lunar Silver & Cyan
            return {sf::Color(225, 248, 255, 240), sf::Color(115, 220, 255, 215), sf::Color(52, 210, 255),
                    sf::Color(42, 178, 255), sf::Color(175, 232, 255), sf::Color(115, 242, 255, 245), sf::Color(115, 232, 255)};
        case 2: // Solar Flame
            return {sf::Color(255, 235, 195, 245), sf::Color(255, 130, 55, 225), sf::Color(255, 95, 45),
                    sf::Color(255, 72, 42), sf::Color(255, 175, 48), sf::Color(255, 220, 75, 250), sf::Color(255, 135, 55)};
        case 3: // Shadow Hunter Violet
            return {sf::Color(232, 200, 255, 240), sf::Color(195, 75, 255, 220), sf::Color(215, 82, 255),
                    sf::Color(165, 45, 235), sf::Color(235, 155, 255), sf::Color(245, 125, 255, 245), sf::Color(220, 95, 255)};
        default: // Classic Gold & Rose
            return {sf::Color(255, 250, 255, 238), sf::Color(235, 200, 240, 195), sf::Color(255, 130, 168),
                    sf::Color(255, 92, 136), sf::Color(255, 206, 84), sf::Color(255, 228, 110, 240), sf::Color(255, 206, 86)};
    }
}

void drawThickLine(sf::RenderTarget& target,
                   sf::Vector2f a,
                   sf::Vector2f b,
                   float thickness,
                   sf::Color color,
                   sf::RenderStates states = sf::RenderStates::Default) {
    sf::Vector2f diff = b - a;
    float len = math::length(diff);
    if (len < 0.001f) return;

    sf::RectangleShape rect({len, thickness});
    rect.setOrigin({0.0f, thickness * 0.5f});
    rect.setPosition(a);
    rect.setRotation(sf::radians(math::angleOf(diff)));
    rect.setFillColor(color);
    target.draw(rect, states);
}

void drawRoundedPanel(sf::RenderTarget& target,
                      sf::FloatRect rect,
                      sf::Color fill,
                      sf::Color outline,
                      float outlineThickness = 2.0f) {
    sf::RectangleShape panel(rect.size);
    panel.setPosition(rect.position);
    panel.setFillColor(fill);
    panel.setOutlineColor(outline);
    panel.setOutlineThickness(outlineThickness);
    target.draw(panel);
}

sf::Color rainbowGoldColor(float time) {
    float r = 215.0f + 40.0f * std::sin(time * 5.0f);
    float g = 180.0f + 65.0f * std::sin(time * 5.0f + 1.8f);
    float b = 120.0f + 115.0f * std::sin(time * 5.0f + 3.6f);
    return sf::Color(
        static_cast<std::uint8_t>(math::clamp(r, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(math::clamp(g, 0.0f, 255.0f)),
        static_cast<std::uint8_t>(math::clamp(b, 0.0f, 255.0f))
    );
}

} // namespace

Renderer::Renderer() {
    m_unitHeartPoints = math::generateHeartPoints(56);
    m_heartShape.setPointCount(m_unitHeartPoints.size());
    for (std::size_t i = 0; i < m_unitHeartPoints.size(); ++i) {
        m_heartShape.setPoint(i, m_unitHeartPoints[i]);
    }

    auto miniPts = math::generateHeartPoints(24);
    m_miniHeartShape.setPointCount(miniPts.size());
    for (std::size_t i = 0; i < miniPts.size(); ++i) {
        m_miniHeartShape.setPoint(i, miniPts[i]);
    }

    buildGlowTexture();
}

void Renderer::buildGlowTexture() {
    constexpr unsigned int kSize = 128;
    sf::Image img({kSize, kSize}, sf::Color::Transparent);
    const float half = static_cast<float>(kSize) * 0.5f;

    for (unsigned int y = 0; y < kSize; ++y) {
        for (unsigned int x = 0; x < kSize; ++x) {
            float dx = (static_cast<float>(x) + 0.5f - half) / half;
            float dy = (static_cast<float>(y) + 0.5f - half) / half;
            float d = std::sqrt(dx * dx + dy * dy);
            if (d < 1.0f) {
                float falloff = std::pow(1.0f - d, 2.35f);
                auto a = static_cast<std::uint8_t>(math::clamp(falloff * 255.0f, 0.0f, 255.0f));
                img.setPixel({x, y}, sf::Color(255, 255, 255, a));
            }
        }
    }
    m_glowLoaded = m_glowTexture.loadFromImage(img);
    if (m_glowLoaded) m_glowTexture.setSmooth(true);
}

void Renderer::drawBloom(sf::RenderTarget& target, sf::Vector2f pos, float radius, sf::Color color) {
    if (!m_glowLoaded || color.a == 0) return;
    sf::Sprite sp(m_glowTexture);
    sp.setOrigin({64.0f, 64.0f});
    sp.setPosition(pos);
    float s = radius / 64.0f;
    sp.setScale({s, s});
    sp.setColor(color);
    target.draw(sp, sf::RenderStates(sf::BlendAdd));
}

void Renderer::drawStar(sf::RenderTarget& target, sf::Vector2f center, float outerR, float innerR,
                        sf::Color fill, sf::Color outline) {
    sf::ConvexShape star(10);
    for (int i = 0; i < 10; ++i) {
        float a = -math::PI * 0.5f + static_cast<float>(i) * (math::PI / 5.0f);
        float r = (i % 2 == 0) ? outerR : innerR;
        star.setPoint(i, {std::cos(a) * r, std::sin(a) * r});
    }
    star.setPosition(center);
    star.setFillColor(fill);
    if (outline.a > 0) {
        star.setOutlineColor(outline);
        star.setOutlineThickness(1.6f);
    }
    target.draw(star);
}

bool Renderer::loadFont() {
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/HelveticaNeue.ttc",
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Avenir Next.ttc",
        "/System/Library/Fonts/SFNS.ttf",
        "/System/Library/Fonts/Helvetica.ttc",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/google-noto/NotoSans-Black.ttf",
        "C:/Windows/Fonts/arial.ttf"
    };

    for (const auto& path : candidates) {
        if (std::filesystem::exists(path) && m_font.openFromFile(path)) {
            m_fontLoaded = true;
            return true;
        }
    }
    m_fontLoaded = false;
    return false;
}

void Renderer::initPostProcess(unsigned int width, unsigned int height) {
    m_postReady = false;
    if (!sf::Shader::isAvailable()) return;
    if (!m_worldTex.resize({width, height})) return;
    m_worldTex.setSmooth(true);
    if (m_postShader.loadFromMemory(kPostFragShader, sf::Shader::Type::Fragment)) {
        m_postReady = true;
    }
}

void Renderer::drawHeartSymbol(sf::RenderTarget& target, int colorIndex, sf::Vector2f pos, float size) {
    sf::Color symCol(255, 255, 255, 165);
    float r = size * 0.30f;
    switch (colorIndex % 7) {
        case 0: { // Ring
            sf::CircleShape c(r, 18); c.setOrigin({r, r}); c.setPosition(pos);
            c.setFillColor(sf::Color::Transparent); c.setOutlineColor(symCol); c.setOutlineThickness(2.0f);
            target.draw(c); break;
        }
        case 1: { // Diamond
            sf::CircleShape d(r * 1.15f, 4); d.setOrigin({r * 1.15f, r * 1.15f}); d.setPosition(pos);
            d.setFillColor(symCol); target.draw(d); break;
        }
        case 2: { // Star
            drawStar(target, pos, r * 1.25f, r * 0.55f, symCol); break;
        }
        case 3: { // Plus
            sf::RectangleShape h({r * 2.1f, r * 0.65f}); h.setOrigin(h.getSize() * 0.5f); h.setPosition(pos); h.setFillColor(symCol);
            sf::RectangleShape v({r * 0.65f, r * 2.1f}); v.setOrigin(v.getSize() * 0.5f); v.setPosition(pos); v.setFillColor(symCol);
            target.draw(h); target.draw(v); break;
        }
        case 4: { // Triangle
            sf::CircleShape t(r * 1.2f, 3); t.setOrigin({r * 1.2f, r * 1.2f}); t.setPosition(pos + sf::Vector2f{0.0f, r * 0.15f});
            t.setFillColor(symCol); target.draw(t); break;
        }
        case 5: { // Square
            sf::RectangleShape sq({r * 1.55f, r * 1.55f}); sq.setOrigin(sq.getSize() * 0.5f); sq.setPosition(pos);
            sq.setFillColor(symCol); target.draw(sq); break;
        }
        default: { // Twin Dots
            for (float dx : {-r * 0.65f, r * 0.65f}) {
                sf::CircleShape d(r * 0.45f, 12); d.setOrigin({r * 0.45f, r * 0.45f}); d.setPosition(pos + sf::Vector2f{dx, 0.0f});
                d.setFillColor(symCol); target.draw(d);
            }
            break;
        }
    }
}

void Renderer::draw(sf::RenderWindow& window, const RenderScene& scene) {
    window.clear(sf::Color(14, 6, 24));

    sf::View baseView = window.getView();
    sf::Vector2u logicalSize{
        static_cast<unsigned int>(baseView.getSize().x),
        static_cast<unsigned int>(baseView.getSize().y)
    };

    const int themeLevel = (scene.state == GameState::Title || !scene.currentLevel) ? 1 : scene.currentLevel->levelNumber;
    const math::RealmTheme theme = math::realmThemeForLevel(themeLevel);
    const bool useShader = m_postReady && (!scene.save || scene.save->settings.bloomShader);

    if (useShader) {
        m_worldTex.clear(sf::Color(14, 6, 24));
        sf::View texView(sf::FloatRect({0.0f, 0.0f}, {static_cast<float>(logicalSize.x), static_cast<float>(logicalSize.y)}));
        m_worldTex.setView(texView);
        drawWorld(m_worldTex, logicalSize, scene, theme);
        m_worldTex.display();

        window.setView(baseView);
        sf::Sprite screenSprite(m_worldTex.getTexture());
        m_postShader.setUniform("u_tex", sf::Shader::CurrentTexture);
        m_postShader.setUniform("u_texel", sf::Glsl::Vec2(1.0f / static_cast<float>(logicalSize.x),
                                                          1.0f / static_cast<float>(logicalSize.y)));
        m_postShader.setUniform("u_fever", scene.feverRatio);
        m_postShader.setUniform("u_time", scene.elapsedTime);
        window.draw(screenSprite, &m_postShader);
    } else {
        window.setView(baseView);
        drawWorld(window, logicalSize, scene, theme);
        window.setView(baseView);
    }

    if (scene.lightningFlash > 0.01f) {
        sf::RectangleShape flash({static_cast<float>(logicalSize.x), static_cast<float>(logicalSize.y)});
        flash.setFillColor(sf::Color(205, 232, 255, static_cast<std::uint8_t>(scene.lightningFlash * 72.0f)));
        window.draw(flash, sf::RenderStates(sf::BlendAdd));
    }

    if (scene.duelMode && (scene.state == GameState::DuelPlaying || scene.state == GameState::Paused || scene.state == GameState::DuelResult)) {
        drawDuelHud(window, logicalSize, scene);
    } else if (scene.state == GameState::Playing || scene.state == GameState::Paused ||
               scene.state == GameState::LevelClear || scene.state == GameState::StoryIntro ||
               scene.state == GameState::GameOver || scene.state == GameState::UpgradePick) {
        drawHud(window, logicalSize, scene);
    }

    if (scene.boss && scene.boss->active &&
        (scene.state == GameState::Playing || scene.state == GameState::Paused)) {
        drawBossHpBar(window, logicalSize, *scene.boss);
    }

    if (scene.state == GameState::Title)             drawTitleOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::StoryIntro)   drawStoryIntroOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::UpgradePick)  drawUpgradePickOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::Settings)     drawSettingsOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::Achievements) drawAchievementsOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::LevelClear)   drawLevelClearOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::GameOver)     drawGameOverOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::DuelResult)   drawDuelResultOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::Victory)      drawVictoryOverlay(window, logicalSize, scene);
    else if (scene.state == GameState::Paused)       drawPauseOverlay(window, logicalSize, scene);

    drawAchievementToasts(window, logicalSize, scene);

    if (scene.state == GameState::Playing || scene.state == GameState::DuelPlaying) drawCrosshair(window, scene);

    window.display();
}

void Renderer::drawWorld(sf::RenderTarget& target, sf::Vector2u logicalSize,
                         const RenderScene& scene, const math::RealmTheme& theme) {
    sf::View origView = target.getView();
    drawBackground(target, logicalSize, scene, theme);

    sf::View worldView = origView;
    worldView.move(scene.shakeOffset);
    target.setView(worldView);

    drawArenaFrame(target, scene.arenaBounds, scene.elapsedTime, theme, scene.feverRatio);

    if (scene.vortices)        drawVortices(target, *scene.vortices, scene.elapsedTime);
    if (scene.portals)         drawPortals(target, *scene.portals, scene.elapsedTime);
    if (scene.powerUps)        drawPowerUps(target, *scene.powerUps, scene.elapsedTime);
    if (scene.staticObstacles) drawStaticObstacles(target, *scene.staticObstacles, theme);
    if (scene.movingObstacles) drawMovingObstacles(target, *scene.movingObstacles, scene.elapsedTime);
    if (scene.lasers)          drawLasers(target, *scene.lasers, scene.elapsedTime);
    if (scene.bumpers)         drawBumpers(target, *scene.bumpers, scene.elapsedTime);
    if (scene.shockwaves)      drawShockwaves(target, *scene.shockwaves);

    if ((scene.state == GameState::Playing || scene.state == GameState::DuelPlaying) && scene.cupid && scene.arrow) {
        drawAimPreviewFor(target, *scene.cupid, *scene.arrow, scene);
    }
    if (scene.state == GameState::DuelPlaying && scene.cupid2 && scene.arrow2) {
        drawAimPreviewFor(target, *scene.cupid2, *scene.arrow2, scene);
    }

    int heldColor1 = -1; bool heldWild1 = false;
    int heldColor2 = -1; bool heldWild2 = false;
    if (scene.hearts) {
        for (const auto& h : *scene.hearts) {
            if (!h.alive) continue;
            if (scene.cupid && h.id == scene.cupid->heldHeartId)   { heldColor1 = h.colorIndex; heldWild1 = h.wildcard; }
            if (scene.cupid2 && h.id == scene.cupid2->heldHeartId) { heldColor2 = h.colorIndex; heldWild2 = h.wildcard; }
        }
    }

    const bool cbSym = (!scene.save || scene.save->settings.colorblindSymbols);
    if (scene.hearts) {
        for (const auto& h : *scene.hearts) {
            if (!h.alive || h.state == HeartState::Held) continue;
            bool match1 = (heldColor1 != -1 || heldWild1) && !h.frozen && (heldWild1 || h.wildcard || h.colorIndex == heldColor1);
            bool match2 = (heldColor2 != -1 || heldWild2) && !h.frozen && (heldWild2 || h.wildcard || h.colorIndex == heldColor2);
            drawHeart(target, h, match1 || match2, cbSym, scene.elapsedTime);

            if (scene.state == GameState::DuelPlaying && scene.cupid2 && h.id == scene.cupid2->lockTargetHeartId) {
                float r = h.radius + 14.0f + 3.0f * std::sin(scene.elapsedTime * 10.0f);
                sf::CircleShape lock(r, 4);
                lock.setOrigin({r, r}); lock.setPosition(h.pos);
                lock.setRotation(sf::degrees(scene.elapsedTime * 75.0f));
                lock.setFillColor(sf::Color::Transparent);
                lock.setOutlineColor(sf::Color(85, 245, 255, 225));
                lock.setOutlineThickness(2.4f);
                target.draw(lock, sf::RenderStates(sf::BlendAdd));
            }
        }
    }

    if (scene.minions) drawMinions(target, *scene.minions, scene.elapsedTime);
    if (scene.boss && scene.boss->active) drawBoss(target, *scene.boss, scene.elapsedTime);

    drawProjectilesAndBeams(target, scene);

    if (scene.cupid && scene.arrow && scene.state != GameState::Title) drawArrowAndTether(target, *scene.cupid, *scene.arrow, scene.elapsedTime);
    if (scene.cupid2 && scene.arrow2 && scene.state == GameState::DuelPlaying) drawArrowAndTether(target, *scene.cupid2, *scene.arrow2, scene.elapsedTime);

    bool fever1 = scene.duelMode && scene.duelStats ? ((*scene.duelStats)[0].feverTimer > 0.0f) : (scene.feverRatio > 0.0f);
    bool fever2 = scene.duelMode && scene.duelStats ? ((*scene.duelStats)[1].feverTimer > 0.0f) : false;

    if (scene.dashGhosts) drawDashGhosts(target, *scene.dashGhosts, fever1, fever2);

    if (scene.cupid) {
        drawCupid(target, *scene.cupid, scene.elapsedTime, fever1);
        if (scene.state == GameState::DuelPlaying) {
            drawCenteredText(target, "P1", 13, scene.cupid->pos + sf::Vector2f{0.0f, -44.0f}, sf::Color(255, 226, 120), true);
        }
    }
    if (scene.cupid2) {
        drawCupid(target, *scene.cupid2, scene.elapsedTime, fever2);
        if (scene.state == GameState::DuelPlaying) {
            std::string p2Tag = (scene.save && scene.save->settings.duelVsBot) ? "BOT" : "P2";
            drawCenteredText(target, p2Tag, 13, scene.cupid2->pos + sf::Vector2f{0.0f, -44.0f}, sf::Color(115, 245, 255), true);
        }
    }

    if (scene.hearts) {
        for (const auto& h : *scene.hearts) {
            if (h.alive && h.state == HeartState::Held) drawHeart(target, h, false, cbSym, scene.elapsedTime);
        }
    }

    if (scene.particles)     drawParticles(target, *scene.particles);
    if (scene.floatingTexts) drawFloatingTexts(target, *scene.floatingTexts);
    target.setView(origView);
}

void Renderer::drawPowerUps(sf::RenderTarget& target, const std::vector<PowerUp>& powerUps, float time) {
    for (const auto& pu : powerUps) {
        if (!pu.alive) continue;
        sf::Vector2f p = pu.pos + sf::Vector2f{0.0f, std::sin(time * 5.0f + pu.age) * 4.0f};
        sf::Color col;
        const char* sym = "+";
        if (pu.kind == PowerUpKind::SpeedBoost)      { col = sf::Color(95, 255, 215);  sym = ">>"; }
        else if (pu.kind == PowerUpKind::Magnet)     { col = sf::Color(205, 130, 255); sym = "M"; }
        else if (pu.kind == PowerUpKind::RivalShock) { col = sf::Color(255, 90, 145);  sym = "!"; }
        else                                         { col = sf::Color(255, 224, 85);  sym = "2x"; }

        drawBloom(target, p, pu.radius * 2.5f, math::withAlpha(col, 125));
        sf::CircleShape orb(pu.radius, 6);
        orb.setOrigin({pu.radius, pu.radius});
        orb.setPosition(p);
        orb.setRotation(sf::degrees(time * 65.0f));
        orb.setFillColor(sf::Color(28, 12, 48, 225));
        orb.setOutlineColor(col);
        orb.setOutlineThickness(2.6f);
        target.draw(orb);
        drawCenteredText(target, sym, 14, p, col, true);
    }
}

void Renderer::drawBackground(sf::RenderTarget& target, sf::Vector2u winSize,
                              const RenderScene& scene, const math::RealmTheme& theme) {
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);

    // Rich vertical atmospheric sky gradient
    sf::VertexArray grad(sf::PrimitiveType::TriangleStrip, 4);
    grad[0] = sf::Vertex{{0.0f, 0.0f}, theme.skyTop};
    grad[1] = sf::Vertex{{w, 0.0f}, math::brighten(theme.skyTop, 10.0f)};
    grad[2] = sf::Vertex{{0.0f, h}, theme.skyBottom};
    grad[3] = sf::Vertex{{w, h}, math::darken(theme.skyBottom, 0.85f)};
    target.draw(grad);

    // Soft additive drifting nebula / aurora blooms
    float t = scene.elapsedTime;
    drawBloom(target, {w * 0.25f + std::sin(t * 0.28f) * 80.0f, h * 0.35f}, 360.0f, theme.auroraColor);
    drawBloom(target, {w * 0.76f + std::cos(t * 0.24f) * 90.0f, h * 0.68f}, 420.0f, theme.auroraColor);
    if (scene.feverRatio > 0.0f) {
        float fp = 0.5f + 0.5f * std::sin(t * 7.0f);
        drawBloom(target, {w * 0.5f, h * 0.5f}, 540.0f,
                  sf::Color(255, 190, 75, static_cast<std::uint8_t>((28.0f + fp * 22.0f) * scene.feverRatio)));
    }

    // Giant Blood-Moon Eclipse silhouette for Chapters 7 & 8!
    if (theme.eclipseMoon) {
        sf::Vector2f moonPos{w * 0.5f, h * 0.52f};
        drawBloom(target, moonPos, 290.0f, sf::Color(255, 42, 105, 65));
        sf::CircleShape corona(152.0f, 56);
        corona.setOrigin({152.0f, 152.0f});
        corona.setPosition(moonPos);
        corona.setFillColor(sf::Color(24, 5, 22, 165));
        corona.setOutlineColor(sf::Color(255, 78, 128, 120));
        corona.setOutlineThickness(3.5f);
        target.draw(corona);
    }

    // Ambient realm motes / blossom petals / rising volcanic embers
    if (scene.stars) {
        for (const auto& s : *scene.stars) {
            float alpha = 0.25f + 0.65f * (0.5f + 0.5f * std::sin(s.twinklePhase));
            sf::Color col = math::withAlpha(theme.ambientMote, static_cast<std::uint8_t>(alpha * 195.0f));
            if (theme.volcanicEmbers) {
                drawBloom(target, s.pos, s.radius * 4.5f, math::withAlpha(theme.ambientMote, static_cast<std::uint8_t>(alpha * 80.0f)));
            }
            sf::CircleShape dot(s.radius, 8);
            dot.setOrigin({s.radius, s.radius});
            dot.setPosition(s.pos);
            dot.setFillColor(col);
            target.draw(dot);
        }
    }
}

void Renderer::drawArenaFrame(sf::RenderTarget& target, const sf::FloatRect& arena, float time,
                              const math::RealmTheme& theme, float feverRatio) {
    // Translucent tinted arena floor
    sf::Color borderCol = (feverRatio > 0.0f)
        ? sf::Color(255, 215, 95, static_cast<std::uint8_t>(180 + 70 * std::sin(time * 9.0f)))
        : theme.borderColor;

    drawRoundedPanel(target, arena, theme.arenaTint, borderCol, feverRatio > 0.0f ? 3.2f : 2.2f);

    // Subtle geometric sanctuary floor grid
    const float gridStep = 86.0f;
    sf::Color gridCol = math::withAlpha(theme.floorAccent, 18);
    for (float x = arena.position.x + gridStep; x < arena.position.x + arena.size.x; x += gridStep) {
        drawThickLine(target, {x, arena.position.y + 4.0f}, {x, arena.position.y + arena.size.y - 4.0f}, 1.0f, gridCol);
    }
    for (float y = arena.position.y + gridStep; y < arena.position.y + arena.size.y; y += gridStep) {
        drawThickLine(target, {arena.position.x + 4.0f, y}, {arena.position.x + arena.size.x - 4.0f, y}, 1.0f, gridCol);
    }

    // Ornate rotating celestial mandala rings in center of arena floor!
    sf::Vector2f center{arena.position.x + arena.size.x * 0.5f, arena.position.y + arena.size.y * 0.5f};
    for (int k = 0; k < 2; ++k) {
        float r = (k == 0) ? 140.0f : 235.0f;
        sf::CircleShape ring(r, k == 0 ? 48 : 8);
        ring.setOrigin({r, r});
        ring.setPosition(center);
        ring.setRotation(sf::degrees((k == 0 ? 1.0f : -0.6f) * time * 10.0f));
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineColor(theme.floorAccent);
        ring.setOutlineThickness(1.3f);
        target.draw(ring);
    }

    // Inner hairline trim
    sf::FloatRect inner({arena.position.x + 7.0f, arena.position.y + 7.0f},
                        {arena.size.x - 14.0f, arena.size.y - 14.0f});
    drawRoundedPanel(target, inner, sf::Color::Transparent, math::withAlpha(theme.borderColor, 48), 1.0f);

    // Fever edge glow!
    if (feverRatio > 0.0f) {
        float fp = 0.55f + 0.45f * std::sin(time * 8.0f);
        sf::Color fg(255, 200, 85, static_cast<std::uint8_t>(95.0f * fp * feverRatio));
        drawThickLine(target, arena.position, {arena.position.x + arena.size.x, arena.position.y}, 6.0f, fg, sf::RenderStates(sf::BlendAdd));
        drawThickLine(target, {arena.position.x, arena.position.y + arena.size.y},
                      arena.position + arena.size, 6.0f, fg, sf::RenderStates(sf::BlendAdd));
    }

    // Corner filigree hearts
    float pulse = 1.0f + 0.08f * std::sin(time * 2.8f);
    const sf::Vector2f corners[4] = {
        {arena.position.x + 16.0f, arena.position.y + 16.0f},
        {arena.position.x + arena.size.x - 16.0f, arena.position.y + 16.0f},
        {arena.position.x + 16.0f, arena.position.y + arena.size.y - 16.0f},
        {arena.position.x + arena.size.x - 16.0f, arena.position.y + arena.size.y - 16.0f}
    };
    for (const auto& c : corners) {
        drawParametricHeart(target, c, 7.0f * pulse, 0.0f, math::withAlpha(theme.borderColor, 165));
    }
}

void Renderer::drawVortices(sf::RenderTarget& target, const std::vector<Vortex>& vortices, float /*time*/) {
    for (const auto& v : vortices) {
        bool ccw = (v.swirlStrength >= 0.0f);
        sf::Color coreCol = ccw ? sf::Color(70, 245, 220) : sf::Color(180, 125, 255);

        drawBloom(target, v.pos, v.radius * 1.05f, math::withAlpha(coreCol, 42));

        // Outer influence boundary ring
        sf::CircleShape outer(v.radius, 44);
        outer.setOrigin({v.radius, v.radius});
        outer.setPosition(v.pos);
        outer.setFillColor(math::withAlpha(coreCol, 12));
        outer.setOutlineColor(math::withAlpha(coreCol, 72));
        outer.setOutlineThickness(1.5f);
        target.draw(outer);

        // 4 curved swirling wind arms!
        for (int arm = 0; arm < 4; ++arm) {
            float baseA = v.phase + static_cast<float>(arm) * (math::PI * 0.5f);
            sf::Vector2f prev = v.pos + math::fromAngle(baseA) * 14.0f;
            for (int step = 1; step <= 12; ++step) {
                float t = static_cast<float>(step) / 12.0f;
                float r = math::lerp(14.0f, v.radius * 0.90f, t);
                float a = baseA + (ccw ? 1.0f : -1.0f) * t * 1.9f;
                sf::Vector2f pt = v.pos + math::fromAngle(a) * r;
                auto alpha = static_cast<std::uint8_t>((1.0f - t) * 145.0f);
                drawThickLine(target, prev, pt, 2.8f * (1.0f - t * 0.6f), math::withAlpha(coreCol, alpha),
                              sf::RenderStates(sf::BlendAdd));
                prev = pt;
            }
        }

        // Glowing vortex eye
        sf::CircleShape eye(10.0f, 18);
        eye.setOrigin({10.0f, 10.0f});
        eye.setPosition(v.pos);
        eye.setFillColor(sf::Color(225, 255, 255, 195));
        target.draw(eye, sf::RenderStates(sf::BlendAdd));
    }
}

void Renderer::drawPortals(sf::RenderTarget& target, const std::vector<PortalPair>& portals, float time) {
    for (const auto& pr : portals) {
        // Subtle dashed link arc showing which two portals connect!
        sf::Vector2f diff = pr.posB - pr.posA;
        float dist = math::length(diff);
        if (dist > 10.0f) {
            int dots = static_cast<int>(dist / 26.0f);
            for (int i = 2; i < dots - 1; ++i) {
                float t = static_cast<float>(i) / static_cast<float>(dots);
                sf::Vector2f pt = math::lerp(pr.posA, pr.posB, t);
                sf::CircleShape d(1.8f, 6);
                d.setOrigin({1.8f, 1.8f});
                d.setPosition(pt);
                sf::Color mix(
                    static_cast<std::uint8_t>(math::lerp(pr.colorA.r, pr.colorB.r, t)),
                    static_cast<std::uint8_t>(math::lerp(pr.colorA.g, pr.colorB.g, t)),
                    static_cast<std::uint8_t>(math::lerp(pr.colorA.b, pr.colorB.b, t)),
                    42
                );
                d.setFillColor(mix);
                target.draw(d);
            }
        }

        auto drawOnePortal = [&](sf::Vector2f pos, sf::Color col, float flash, float dirSign) {
            float r = pr.radius + flash * 8.0f;
            drawBloom(target, pos, r * 2.2f, math::withAlpha(col, static_cast<std::uint8_t>(95 + flash * 120)));

            // Dark starry core
            sf::CircleShape core(r * 0.85f, 32);
            core.setOrigin({r * 0.85f, r * 0.85f});
            core.setPosition(pos);
            core.setFillColor(sf::Color(12, 6, 28, 225));
            core.setOutlineColor(col);
            core.setOutlineThickness(3.0f);
            target.draw(core);

            // Counter-rotating rune hexagons
            sf::CircleShape rune1(r * 1.08f, 6);
            rune1.setOrigin({r * 1.08f, r * 1.08f});
            rune1.setPosition(pos);
            rune1.setRotation(sf::degrees(dirSign * time * 75.0f));
            rune1.setFillColor(sf::Color::Transparent);
            rune1.setOutlineColor(math::withAlpha(col, 175));
            rune1.setOutlineThickness(1.8f);
            target.draw(rune1, sf::RenderStates(sf::BlendAdd));

            sf::CircleShape rune2(r * 0.55f, 6);
            rune2.setOrigin({r * 0.55f, r * 0.55f});
            rune2.setPosition(pos);
            rune2.setRotation(sf::degrees(-dirSign * time * 115.0f));
            rune2.setFillColor(math::withAlpha(col, 55));
            rune2.setOutlineColor(sf::Color(255, 255, 255, 195));
            rune2.setOutlineThickness(1.4f);
            target.draw(rune2, sf::RenderStates(sf::BlendAdd));
        };

        drawOnePortal(pr.posA, pr.colorA, pr.flashA, 1.0f);
        drawOnePortal(pr.posB, pr.colorB, pr.flashB, -1.0f);
    }
}

void Renderer::drawStaticObstacles(sf::RenderTarget& target, const std::vector<StaticObstacle>& obstacles,
                                   const math::RealmTheme& theme) {
    for (const auto& obs : obstacles) {
        const sf::FloatRect& r = obs.rect;
        float f = obs.hitFlash;

        // 2.5D Cast Shadow
        sf::RectangleShape shadow(r.size);
        shadow.setPosition(r.position + sf::Vector2f{7.0f, 11.0f});
        shadow.setFillColor(sf::Color(4, 1, 10, 145));
        target.draw(shadow);

        // Dark 3D extruded front wall face at bottom
        constexpr float kDepth = 8.0f;
        sf::RectangleShape baseFace({r.size.x, r.size.y});
        baseFace.setPosition(r.position + sf::Vector2f{0.0f, kDepth * 0.5f});
        baseFace.setFillColor(math::darken(theme.pillarFill, 0.52f));
        baseFace.setOutlineColor(math::darken(theme.pillarTrim, 0.55f));
        baseFace.setOutlineThickness(1.6f);
        target.draw(baseFace);

        // Raised beveled top surface
        sf::FloatRect topRect({r.position.x, r.position.y - kDepth * 0.5f}, r.size);
        sf::Color topFill(
            static_cast<std::uint8_t>(math::lerp(static_cast<float>(theme.pillarFill.r), 235.0f, f)),
            static_cast<std::uint8_t>(math::lerp(static_cast<float>(theme.pillarFill.g), 195.0f, f)),
            static_cast<std::uint8_t>(math::lerp(static_cast<float>(theme.pillarFill.b), 255.0f, f)),
            248
        );
        sf::Color topBorder = math::withAlpha(theme.pillarTrim, static_cast<std::uint8_t>(185 + f * 70));
        drawRoundedPanel(target, topRect, topFill, topBorder, 2.2f);

        // Top specular rim highlight
        drawThickLine(target, topRect.position + sf::Vector2f{3.0f, 3.0f},
                      {topRect.position.x + topRect.size.x - 3.0f, topRect.position.y + 3.0f},
                      2.0f, sf::Color(255, 255, 255, 78));

        // Inner carved frame & glowing rune diamond
        if (r.size.x > 18.0f && r.size.y > 18.0f) {
            sf::FloatRect inner({topRect.position.x + 6.0f, topRect.position.y + 6.0f},
                                {topRect.size.x - 12.0f, topRect.size.y - 12.0f});
            drawRoundedPanel(target, inner, sf::Color::Transparent, math::withAlpha(theme.pillarTrim, 75), 1.0f);
        }

        sf::Vector2f center{topRect.position.x + topRect.size.x * 0.5f, topRect.position.y + topRect.size.y * 0.5f};
        float emSize = std::min(r.size.x, r.size.y) * 0.25f;
        drawBloom(target, center, emSize * 3.0f, math::withAlpha(theme.pillarTrim, static_cast<std::uint8_t>(45 + f * 120)));
        sf::CircleShape diamond(emSize, 4);
        diamond.setOrigin({emSize, emSize});
        diamond.setPosition(center);
        diamond.setFillColor(math::withAlpha(theme.pillarTrim, 175));
        target.draw(diamond);
    }
}

void Renderer::drawMovingObstacles(sf::RenderTarget& target, const std::vector<MovingObstacle>& obstacles, float time) {
    for (const auto& mov : obstacles) {
        drawThickLine(target, mov.startCenter, mov.endCenter, 5.0f, sf::Color(145, 55, 210, 58));
        drawThickLine(target, mov.startCenter, mov.endCenter, 1.6f, sf::Color(235, 145, 255, 130), sf::RenderStates(sf::BlendAdd));

        for (sf::Vector2f endPt : {mov.startCenter, mov.endCenter}) {
            drawBloom(target, endPt, 18.0f, sf::Color(220, 110, 255, 90));
            sf::CircleShape cap(5.5f, 12);
            cap.setOrigin({5.5f, 5.5f});
            cap.setPosition(endPt);
            cap.setFillColor(sf::Color(245, 175, 255, 215));
            target.draw(cap);
        }

        sf::FloatRect r = mov.rect();
        float f = mov.hitFlash;
        float glowPulse = 0.5f + 0.5f * std::sin(time * 6.5f + mov.phase);

        // 2.5D shadow
        sf::RectangleShape shadow(r.size);
        shadow.setPosition(r.position + sf::Vector2f{5.0f, 8.0f});
        shadow.setFillColor(sf::Color(5, 2, 12, 135));
        target.draw(shadow);

        drawBloom(target, mov.currentCenter, std::max(r.size.x, r.size.y) * 0.72f,
                  sf::Color(215, 65, 245, static_cast<std::uint8_t>(36 + glowPulse * 28 + f * 85)));

        sf::Color fill(
            static_cast<std::uint8_t>(math::lerp(56.0f, 200.0f, f)),
            static_cast<std::uint8_t>(math::lerp(20.0f, 95.0f, f)),
            static_cast<std::uint8_t>(math::lerp(94.0f, 245.0f, f)),
            248
        );
        drawRoundedPanel(target, r, fill, sf::Color(255, 135, 230, static_cast<std::uint8_t>(190 + glowPulse * 60)), 2.2f);

        bool horiz = (r.size.x >= r.size.y);
        sf::Vector2f barSize = horiz ? sf::Vector2f{r.size.x * 0.74f, 4.5f} : sf::Vector2f{4.5f, r.size.y * 0.74f};
        sf::RectangleShape core(barSize);
        core.setOrigin(barSize * 0.5f);
        core.setPosition(mov.currentCenter);
        core.setFillColor(sf::Color(255, 195, 250, static_cast<std::uint8_t>(175 + glowPulse * 80)));
        target.draw(core, sf::RenderStates(sf::BlendAdd));
    }
}

void Renderer::drawLasers(sf::RenderTarget& target, const std::vector<LaserGate>& lasers, float time) {
    for (const auto& l : lasers) {
        int st = l.stateAt(time);

        // Emitter pylons
        for (sf::Vector2f p : {l.start, l.end}) {
            sf::Color eCol = (st == 2) ? sf::Color(255, 60, 125) : (st == 1 ? sf::Color(255, 205, 80) : sf::Color(145, 95, 175));
            drawBloom(target, p, st == 2 ? 32.0f : 18.0f, math::withAlpha(eCol, st == 2 ? 155 : 80));
            sf::CircleShape node(8.5f, 16);
            node.setOrigin({8.5f, 8.5f});
            node.setPosition(p);
            node.setFillColor(sf::Color(34, 12, 48));
            node.setOutlineColor(eCol);
            node.setOutlineThickness(2.4f);
            target.draw(node);
        }

        if (st == 1) {
            // Telegraph warning laser!
            float blink = 0.45f + 0.55f * std::sin(time * 28.0f);
            drawThickLine(target, l.start, l.end, 2.4f,
                          sf::Color(255, 185, 85, static_cast<std::uint8_t>(blink * 195.0f)),
                          sf::RenderStates(sf::BlendAdd));
        } else if (st == 2) {
            // Blazing active plasma beam!
            float jitter = 1.0f + 0.18f * std::sin(time * 42.0f);
            drawThickLine(target, l.start, l.end, 16.0f * jitter, sf::Color(255, 35, 115, 75), sf::RenderStates(sf::BlendAdd));
            drawThickLine(target, l.start, l.end, 7.5f * jitter, sf::Color(255, 95, 175, 215), sf::RenderStates(sf::BlendAdd));
            drawThickLine(target, l.start, l.end, 2.8f, sf::Color(255, 248, 255, 250), sf::RenderStates(sf::BlendAdd));
        }
    }
}

void Renderer::drawBumpers(sf::RenderTarget& target, const std::vector<CloudBumper>& bumpers, float /*time*/) {
    for (const auto& b : bumpers) {
        float bob = std::sin(b.bobPhase) * 3.5f;
        sf::Vector2f p = b.pos + sf::Vector2f{0.0f, bob};

        drawBloom(target, p, b.radius * 2.0f + b.hitFlash * 25.0f,
                  sf::Color(185, 225, 255, static_cast<std::uint8_t>(55 + b.hitFlash * 115)));

        sf::CircleShape base(b.radius, 32);
        base.setOrigin({b.radius, b.radius});
        base.setPosition(p);
        base.setFillColor(sf::Color(
            static_cast<std::uint8_t>(math::lerp(222.0f, 255.0f, b.hitFlash)),
            static_cast<std::uint8_t>(math::lerp(214.0f, 245.0f, b.hitFlash)),
            static_cast<std::uint8_t>(math::lerp(248.0f, 225.0f, b.hitFlash)),
            232));
        base.setOutlineColor(sf::Color(255, 248, 255, 210));
        base.setOutlineThickness(2.5f);
        target.draw(base);

        const sf::Vector2f puffOffsets[4] = {
            {-b.radius * 0.42f, -b.radius * 0.14f},
            {b.radius * 0.42f, -b.radius * 0.14f},
            {0.0f, -b.radius * 0.36f},
            {0.0f, b.radius * 0.22f}
        };
        for (const auto& off : puffOffsets) {
            float pr = b.radius * 0.42f;
            sf::CircleShape puff(pr, 20);
            puff.setOrigin({pr, pr});
            puff.setPosition(p + off);
            puff.setFillColor(sf::Color(255, 252, 255, 165));
            target.draw(puff);
        }
        drawParametricHeart(target, p, b.radius * 0.25f, 0.0f, sf::Color(255, 196, 125, 195));
    }
}

void Renderer::drawParametricHeart(sf::RenderTarget& target,
                                   sf::Vector2f pos,
                                   float radius,
                                   float rotationDeg,
                                   sf::Color fill,
                                   sf::Color outline,
                                   float outlineThickness) {
    m_heartShape.setPosition(pos);
    m_heartShape.setScale({radius, radius});
    m_heartShape.setRotation(sf::degrees(rotationDeg));
    m_heartShape.setFillColor(fill);
    m_heartShape.setOutlineColor(outline);
    m_heartShape.setOutlineThickness(radius > 1.0f ? (outlineThickness / radius) : 0.0f);
    target.draw(m_heartShape);
}

void Renderer::drawHeart(sf::RenderTarget& target, const Heart& heart, bool isSoulmateHighlight,
                         bool showSymbol, float time) {
    const auto& pal = math::heartPalette()[heart.colorIndex];
    sf::Color mainFill = heart.wildcard ? rainbowGoldColor(time) : pal.fill;
    sf::Color deepFill = heart.wildcard ? sf::Color(185, 120, 18) : pal.deep;
    sf::Color glowCol  = heart.wildcard ? sf::Color(255, 232, 125) : pal.glow;

    // Ground floating shadow for 3D depth!
    sf::CircleShape shadow(heart.radius * 0.72f, 20);
    shadow.setOrigin({heart.radius * 0.72f, heart.radius * 0.72f});
    shadow.setScale({1.15f, 0.42f});
    shadow.setPosition(heart.pos + sf::Vector2f{0.0f, heart.radius * 0.96f});
    shadow.setFillColor(sf::Color(5, 2, 12, 95));
    target.draw(shadow);

    // Radiant ribbon trail when launched
    if (!heart.trail.empty()) {
        const std::size_t count = heart.trail.size();
        for (std::size_t i = 0; i < count; ++i) {
            float t = 1.0f - static_cast<float>(i) / static_cast<float>(count);
            float r = heart.radius * (0.32f + 0.56f * t);
            drawBloom(target, heart.trail[i], r * 1.8f, math::withAlpha(glowCol, static_cast<std::uint8_t>(t * t * 75.0f)));
            drawParametricHeart(target, heart.trail[i], r, heart.rotation,
                                math::withAlpha(glowCol, static_cast<std::uint8_t>(t * t * 125.0f)));
        }
    }

    float beat = 1.0f + 0.048f * std::sin(heart.pulsePhase);
    float drawR = heart.radius * beat * heart.scalePop;

    // Additive optical glow halo
    drawBloom(target, heart.pos, drawR * (heart.wildcard ? 2.8f : 2.25f),
              math::withAlpha(glowCol, heart.state == HeartState::Launched ? 135 : 82));

    // Soulmate beacon ring when Cupid holds a matching heart!
    if (isSoulmateHighlight) {
        float rp = 0.5f + 0.5f * std::sin(time * 9.0f);
        float ringR = drawR + 10.0f + rp * 8.0f;
        sf::CircleShape ring(ringR, 36);
        ring.setOrigin({ringR, ringR});
        ring.setPosition(heart.pos);
        ring.setFillColor(math::withAlpha(glowCol, static_cast<std::uint8_t>(18 + rp * 26)));
        ring.setOutlineColor(sf::Color(255, 236, 138, static_cast<std::uint8_t>(155 + rp * 100)));
        ring.setOutlineThickness(2.4f);
        target.draw(ring);
    }

    // Shy heart fluttering wings
    if (heart.shy && heart.state == HeartState::Floating) {
        float flap = std::sin(time * 13.0f + heart.pulsePhase) * 0.38f;
        for (int side : {-1, 1}) {
            sf::ConvexShape wing(4);
            wing.setPoint(0, {0.0f, 0.0f});
            wing.setPoint(1, {side * drawR * 0.74f, -drawR * 0.46f});
            wing.setPoint(2, {side * drawR * 0.94f, -drawR * 0.08f});
            wing.setPoint(3, {side * drawR * 0.48f, drawR * 0.16f});
            wing.setPosition(heart.pos + sf::Vector2f{side * drawR * 0.65f, -drawR * 0.15f});
            wing.setRotation(sf::radians(side * flap));
            wing.setFillColor(sf::Color(255, 245, 255, 145));
            target.draw(wing);
        }
    }

    // Sculpted 3-layer Gemstone Heart!
    sf::Color outlineCol = (heart.state == HeartState::Launched || heart.state == HeartState::Held || heart.wildcard)
        ? sf::Color(255, 244, 185, 245)
        : math::withAlpha(pal.highlight, 195);
    float outlineThick = (heart.state == HeartState::Launched || heart.state == HeartState::Held || heart.wildcard) ? 2.6f : 1.7f;

    // Layer 1: Deep shaded outer bevel
    drawParametricHeart(target, heart.pos, drawR, heart.rotation, deepFill, outlineCol, outlineThick);
    // Layer 2: Rich main body slightly shifted up-left
    drawParametricHeart(target, heart.pos + sf::Vector2f{-drawR * 0.04f, -drawR * 0.05f}, drawR * 0.89f, heart.rotation, mainFill);
    // Layer 3: Inner lit pillow core
    drawParametricHeart(target, heart.pos + sf::Vector2f{-drawR * 0.09f, -drawR * 0.11f}, drawR * 0.64f, heart.rotation,
                        math::brighten(mainFill, 38.0f));

    // Glossy specular crescent & star glint
    float radAngle = heart.rotation * math::PI / 180.0f;
    sf::Vector2f localGloss{-drawR * 0.36f, -drawR * 0.28f};
    sf::Vector2f rotGloss{
        localGloss.x * std::cos(radAngle) - localGloss.y * std::sin(radAngle),
        localGloss.x * std::sin(radAngle) + localGloss.y * std::cos(radAngle)
    };
    sf::CircleShape gloss(drawR * 0.17f, 14);
    gloss.setOrigin({gloss.getRadius(), gloss.getRadius()});
    gloss.setPosition(heart.pos + rotGloss);
    gloss.setScale({1.3f, 0.72f});
    gloss.setRotation(sf::degrees(heart.rotation - 28.0f));
    gloss.setFillColor(sf::Color(255, 255, 255, 165));
    target.draw(gloss);

    // Wildcard sparkling star emblem OR Colorblind accessibility symbol!
    if (heart.wildcard) {
        drawStar(target, heart.pos, drawR * 0.42f, drawR * 0.18f, sf::Color(255, 252, 210), sf::Color(255, 195, 45));
    } else if (showSymbol) {
        drawHeartSymbol(target, heart.colorIndex, heart.pos + sf::Vector2f{0.0f, drawR * 0.04f}, drawR);
    }

    // Frozen crystal ice casing!
    if (heart.frozen) {
        drawBloom(target, heart.pos, drawR * 2.2f, sf::Color(115, 235, 255, 85));
        sf::CircleShape prism(drawR * 1.24f, 6);
        prism.setOrigin({drawR * 1.24f, drawR * 1.24f});
        prism.setPosition(heart.pos);
        prism.setRotation(sf::degrees(15.0f));
        prism.setFillColor(sf::Color(150, 238, 255, 92));
        prism.setOutlineColor(sf::Color(215, 252, 255, 235));
        prism.setOutlineThickness(2.6f);
        target.draw(prism);

        // Ice facet highlight lines
        drawThickLine(target, heart.pos + sf::Vector2f{-drawR * 0.7f, -drawR * 0.5f},
                      heart.pos + sf::Vector2f{drawR * 0.2f, -drawR * 0.9f}, 2.0f, sf::Color(255, 255, 255, 175));
        drawThickLine(target, heart.pos + sf::Vector2f{drawR * 0.4f, -drawR * 0.2f},
                      heart.pos + sf::Vector2f{-drawR * 0.3f, drawR * 0.75f}, 1.8f, sf::Color(210, 248, 255, 145));
    }

    // Cursed ticking ring + countdown number!
    if (heart.cursed) {
        float ratio = math::clamp(heart.curseTimer / std::max(0.1f, heart.curseMaxTime), 0.0f, 1.0f);
        bool urgent = (heart.curseTimer < 4.5f);
        sf::Color curseCol = urgent ? sf::Color(255, 55, 95) : sf::Color(210, 82, 255);
        drawBloom(target, heart.pos, drawR * 2.1f, math::withAlpha(curseCol, urgent ? 125 : 75));

        const int segs = 28;
        int litSegs = std::max(1, static_cast<int>(std::ceil(ratio * segs)));
        float arcR = drawR + 9.0f;
        for (int i = 0; i < litSegs; ++i) {
            float a1 = -math::PI * 0.5f + math::TWO_PI * static_cast<float>(i) / static_cast<float>(segs);
            float a2 = -math::PI * 0.5f + math::TWO_PI * static_cast<float>(i + 1) / static_cast<float>(segs);
            drawThickLine(target, heart.pos + math::fromAngle(a1) * arcR,
                          heart.pos + math::fromAngle(a2) * arcR, 3.2f, curseCol, sf::RenderStates(sf::BlendAdd));
        }
        int secs = static_cast<int>(std::ceil(heart.curseTimer));
        drawCenteredText(target, std::to_string(secs) + "s", urgent ? 17 : 14,
                         heart.pos + sf::Vector2f{0.0f, -drawR - 18.0f},
                         urgent ? sf::Color(255, 120, 140) : sf::Color(238, 175, 255), true);
    }
}

void Renderer::drawMinions(sf::RenderTarget& target, const std::vector<Minion>& minions, float time) {
    for (const auto& m : minions) {
        if (!m.alive) continue;
        sf::Vector2f p = m.pos + sf::Vector2f{0.0f, std::sin(m.animPhase) * 3.0f};
        bool stunned = (m.stunTimer > 0.0f);

        // Sniper laser sight telegraph!
        if (m.kind == MinionKind::Sniper && m.telegraphTimer > 0.0f && !stunned) {
            float urgency = 1.0f - math::clamp(m.telegraphTimer / 0.85f, 0.0f, 1.0f);
            sf::Vector2f farEnd = p + m.aimDir * 680.0f;
            sf::Color laserCol(255, static_cast<std::uint8_t>(160 - urgency * 120),
                               static_cast<std::uint8_t>(255 - urgency * 140),
                               static_cast<std::uint8_t>(110 + urgency * 140));
            drawThickLine(target, p, farEnd, 1.8f + urgency * 2.5f, laserCol, sf::RenderStates(sf::BlendAdd));
        }

        // Chaser lunge dash telegraph!
        if (m.kind == MinionKind::Chaser && m.telegraphTimer > 0.0f && !stunned) {
            drawBloom(target, p, m.radius * 2.8f, sf::Color(255, 45, 75, 145));
            drawThickLine(target, p, p + m.aimDir * 110.0f, 4.0f, sf::Color(255, 75, 105, 185), sf::RenderStates(sf::BlendAdd));
        }

        sf::Color bodyCol, outlineCol, eyeCol;
        if (m.kind == MinionKind::Blocker) {
            bodyCol = sf::Color(86, 36, 138); outlineCol = sf::Color(198, 128, 255); eyeCol = sf::Color(255, 224, 75);
        } else if (m.kind == MinionKind::Disruptor) {
            bodyCol = sf::Color(44, 58, 142); outlineCol = sf::Color(130, 200, 255); eyeCol = sf::Color(115, 255, 240);
        } else if (m.kind == MinionKind::Sniper) {
            bodyCol = sf::Color(58, 18, 92); outlineCol = sf::Color(245, 95, 235); eyeCol = sf::Color(255, 110, 255);
        } else {
            bodyCol = sf::Color(122, 20, 54); outlineCol = sf::Color(255, 90, 120); eyeCol = sf::Color(255, 75, 75);
        }

        if (m.hitFlash > 0.1f) bodyCol = sf::Color(255, 235, 175);
        else if (stunned)      bodyCol = sf::Color(bodyCol.r / 2 + 40, bodyCol.g / 2 + 40, bodyCol.b / 2 + 50, 215);

        drawBloom(target, p, m.radius * 1.9f, math::withAlpha(outlineCol, stunned ? 30 : 65));

        float flap = stunned ? 0.0f : std::sin(m.animPhase * 2.0f) * 0.45f;
        for (int side : {-1, 1}) {
            sf::ConvexShape wing(4);
            wing.setPoint(0, {0.0f, 0.0f});
            wing.setPoint(1, {side * 20.0f, -13.0f});
            wing.setPoint(2, {side * 24.0f, 2.0f});
            wing.setPoint(3, {side * 10.0f, 8.0f});
            wing.setPosition(p + sf::Vector2f{side * (m.radius * 0.55f), -2.0f});
            wing.setRotation(sf::radians(side * flap));
            wing.setFillColor(sf::Color(35, 14, 52, 225));
            wing.setOutlineColor(math::withAlpha(outlineCol, 160));
            wing.setOutlineThickness(1.2f);
            target.draw(wing);
        }

        if (m.kind == MinionKind::Blocker && !stunned) {
            sf::CircleShape shield(m.radius + 5.5f, 6);
            shield.setOrigin({m.radius + 5.5f, m.radius + 5.5f});
            shield.setPosition(p);
            shield.setRotation(sf::degrees(time * 50.0f));
            shield.setFillColor(sf::Color(155, 90, 245, 38));
            shield.setOutlineColor(sf::Color(225, 175, 255, 205));
            shield.setOutlineThickness(2.4f);
            target.draw(shield);
        }

        sf::CircleShape body(m.radius, 24);
        body.setOrigin({m.radius, m.radius});
        body.setPosition(p);
        body.setFillColor(bodyCol);
        body.setOutlineColor(outlineCol);
        body.setOutlineThickness(2.2f);
        target.draw(body);

        for (int side : {-1, 1}) {
            sf::ConvexShape horn(3);
            horn.setPoint(0, {side * 6.0f, -m.radius + 4.0f});
            horn.setPoint(1, {side * 15.0f, -m.radius - 10.0f});
            horn.setPoint(2, {side * 13.0f, -m.radius + 7.0f});
            horn.setPosition(p);
            horn.setFillColor(sf::Color(42, 16, 56));
            horn.setOutlineColor(outlineCol);
            horn.setOutlineThickness(1.2f);
            target.draw(horn);
        }

        // Sniper dark bow emblem
        if (m.kind == MinionKind::Sniper && !stunned) {
            sf::Vector2f bPos = p + m.aimDir * (m.radius + 6.0f);
            sf::Vector2f perp{-m.aimDir.y, m.aimDir.x};
            drawThickLine(target, bPos - perp * 12.0f, bPos + perp * 12.0f, 2.6f, sf::Color(255, 110, 235));
        }

        for (int side : {-1, 1}) {
            sf::Vector2f ep = p + sf::Vector2f{side * 6.5f, -3.0f};
            if (stunned) {
                sf::CircleShape dizzy(3.6f, 10);
                dizzy.setOrigin({3.6f, 3.6f});
                dizzy.setPosition(ep);
                dizzy.setFillColor(sf::Color::Transparent);
                dizzy.setOutlineColor(sf::Color(255, 232, 130));
                dizzy.setOutlineThickness(1.5f);
                target.draw(dizzy);
            } else {
                sf::CircleShape eye(3.6f, 10);
                eye.setOrigin({3.6f, 3.6f});
                eye.setPosition(ep);
                eye.setFillColor(eyeCol);
                target.draw(eye);
                drawThickLine(target, ep + sf::Vector2f{-side * 4.5f, -2.5f},
                              ep + sf::Vector2f{side * 4.5f, -6.0f}, 2.2f, sf::Color(24, 8, 32));
            }
        }

        if (stunned) {
            for (int k = 0; k < 3; ++k) {
                float a = time * 7.0f + k * (math::TWO_PI / 3.0f);
                sf::Vector2f sp = p + sf::Vector2f{std::cos(a) * 19.0f, -m.radius - 7.0f + std::sin(a) * 5.0f};
                drawStar(target, sp, 5.2f, 2.2f, sf::Color(255, 236, 110));
            }
        }
    }
}

void Renderer::drawBoss(sf::RenderTarget& target, const Boss& boss, float time) {
    sf::Vector2f p = boss.pos + sf::Vector2f{0.0f, std::sin(time * 3.0f) * 5.0f};
    float rage = (boss.phase == 3) ? 1.0f : (boss.phase == 2 ? 0.5f : 0.0f);

    drawBloom(target, p, boss.radius * 3.2f,
              sf::Color(static_cast<std::uint8_t>(185 + rage * 70), 35,
                        static_cast<std::uint8_t>(225 - rage * 100), 115));

    // Orbiting dark crystal shards around Malakor!
    for (int k = 0; k < 4 + boss.phase; ++k) {
        float a = time * (1.8f + rage * 1.4f) + math::TWO_PI * static_cast<float>(k) / static_cast<float>(4 + boss.phase);
        sf::Vector2f shardPos = p + sf::Vector2f{std::cos(a) * (boss.radius + 26.0f),
                                                 std::sin(a) * (boss.radius * 0.65f + 16.0f)};
        sf::CircleShape sh(6.0f, 4);
        sh.setOrigin({6.0f, 6.0f});
        sh.setPosition(shardPos);
        sh.setRotation(sf::degrees(time * 120.0f));
        sh.setFillColor(boss.phase == 3 ? sf::Color(255, 78, 125, 220) : sf::Color(210, 88, 255, 210));
        target.draw(sh, sf::RenderStates(sf::BlendAdd));
    }

    float capeWave = std::sin(time * 5.5f) * 0.18f;
    for (int side : {-1, 1}) {
        sf::ConvexShape wing(5);
        wing.setPoint(0, {0.0f, -10.0f});
        wing.setPoint(1, {side * 70.0f, -42.0f});
        wing.setPoint(2, {side * 86.0f, -4.0f});
        wing.setPoint(3, {side * 60.0f, 36.0f});
        wing.setPoint(4, {side * 16.0f, 28.0f});
        wing.setPosition(p);
        wing.setRotation(sf::radians(side * capeWave));
        wing.setFillColor(sf::Color(30, 9, 46, 242));
        wing.setOutlineColor(sf::Color(static_cast<std::uint8_t>(195 + rage * 55), 55, 175, 215));
        wing.setOutlineThickness(2.4f);
        target.draw(wing);
    }

    sf::CircleShape body(boss.radius, 36);
    body.setOrigin({boss.radius, boss.radius});
    body.setPosition(p);
    body.setFillColor(boss.hitFlash > 0.15f ? sf::Color(255, 215, 235) : sf::Color(42, 12, 60));
    body.setOutlineColor(boss.phase == 3 ? sf::Color(255, 72, 105) : sf::Color(210, 88, 255));
    body.setOutlineThickness(3.6f);
    target.draw(body);

    for (int side : {-1, 1}) {
        sf::ConvexShape horn(4);
        horn.setPoint(0, {side * 14.0f, -boss.radius + 8.0f});
        horn.setPoint(1, {side * 44.0f, -boss.radius - 26.0f});
        horn.setPoint(2, {side * 35.0f, -boss.radius + 4.0f});
        horn.setPoint(3, {side * 22.0f, -boss.radius + 14.0f});
        horn.setPosition(p);
        horn.setFillColor(sf::Color(26, 8, 38));
        horn.setOutlineColor(sf::Color(238, 92, 212));
        horn.setOutlineThickness(2.0f);
        target.draw(horn);
    }

    drawParametricHeart(target, p + sf::Vector2f{0.0f, 14.0f}, 18.0f, 0.0f,
                        sf::Color(118, 16, 66), sf::Color(248, 100, 190), 1.8f);
    drawThickLine(target, p + sf::Vector2f{-3.0f, 4.0f}, p + sf::Vector2f{4.0f, 14.0f}, 2.4f, sf::Color(255, 225, 248));
    drawThickLine(target, p + sf::Vector2f{4.0f, 14.0f}, p + sf::Vector2f{-2.0f, 25.0f}, 2.4f, sf::Color(255, 225, 248));

    sf::Color eyeColor = (boss.phase == 3) ? sf::Color(255, 232, 95) : sf::Color(255, 65, 118);
    for (int side : {-1, 1}) {
        sf::Vector2f ep = p + sf::Vector2f{side * 16.0f, -14.0f};
        drawBloom(target, ep, 22.0f, math::withAlpha(eyeColor, 165));
        sf::ConvexShape eye(3);
        eye.setPoint(0, {-side * 7.5f, 2.0f});
        eye.setPoint(1, {side * 7.5f, -5.5f});
        eye.setPoint(2, {side * 4.5f, 5.5f});
        eye.setPosition(ep);
        eye.setFillColor(eyeColor);
        target.draw(eye);
    }

    if (boss.tauntTimer > 0.0f && !boss.tauntText.empty() && m_fontLoaded) {
        sf::Vector2f bPos = p + sf::Vector2f{0.0f, -boss.radius - 38.0f};
        sf::Text measure(m_font, math::utf8(boss.tauntText), 15);
        float bw = measure.getLocalBounds().size.x + 28.0f;
        drawRoundedPanel(target, sf::FloatRect({bPos.x - bw * 0.5f, bPos.y - 16.0f}, {bw, 32.0f}),
                         sf::Color(26, 8, 42, 232), sf::Color(235, 90, 200, 215), 1.6f);
        drawCenteredText(target, boss.tauntText, 15, bPos, sf::Color(255, 215, 245), true);
    }
}

void Renderer::drawProjectilesAndBeams(sf::RenderTarget& target, const RenderScene& scene) {
    if (scene.darkOrbs) {
        for (const auto& orb : *scene.darkOrbs) {
            if (!orb.alive) continue;
            if (orb.fastArrow) {
                sf::Vector2f dir = math::normalize(orb.vel);
                drawBloom(target, orb.pos, 26.0f, sf::Color(255, 70, 205, 135));
                drawThickLine(target, orb.pos - dir * 24.0f, orb.pos + dir * 8.0f, 5.0f,
                              sf::Color(255, 75, 195, 225), sf::RenderStates(sf::BlendAdd));
                drawThickLine(target, orb.pos - dir * 20.0f, orb.pos + dir * 8.0f, 2.2f,
                              sf::Color(255, 240, 255), sf::RenderStates(sf::BlendAdd));
            } else {
                drawBloom(target, orb.pos, orb.radius * 2.8f, sf::Color(215, 55, 245, 120));
                sf::CircleShape core(orb.radius, 18);
                core.setOrigin({orb.radius, orb.radius});
                core.setPosition(orb.pos);
                core.setFillColor(sf::Color(58, 12, 86));
                core.setOutlineColor(sf::Color(255, 92, 192));
                core.setOutlineThickness(2.4f);
                target.draw(core);

                sf::CircleShape center(orb.radius * 0.42f, 12);
                center.setOrigin({center.getRadius(), center.getRadius()});
                center.setPosition(orb.pos);
                center.setFillColor(sf::Color(255, 215, 250));
                target.draw(center);
            }
        }
    }

    if (scene.loveBeams) {
        for (const auto& beam : *scene.loveBeams) {
            if (!beam.alive) continue;
            drawThickLine(target, beam.start, beam.pos, 12.0f, math::withAlpha(beam.color, 95), sf::RenderStates(sf::BlendAdd));
            drawThickLine(target, beam.start, beam.pos, 4.0f, sf::Color(255, 244, 195, 235), sf::RenderStates(sf::BlendAdd));
            drawBloom(target, beam.pos, 42.0f, math::withAlpha(beam.color, 185));
            drawParametricHeart(target, beam.pos, 16.0f, scene.elapsedTime * 360.0f,
                                beam.color, sf::Color(255, 248, 210), 2.0f);
        }
    }
}

void Renderer::drawAimPreviewFor(sf::RenderTarget& target, const Cupid& cupid, const Arrow& arrow,
                                 const RenderScene& scene) {
    if (arrow.state != ArrowState::Idle || cupid.stunTimer > 0.0f) return;

    sf::Vector2f dir = math::fromAngle(cupid.aimAngle);
    const bool isP2 = (cupid.playerIndex == 1);

    if (cupid.heldHeartId == -1) {
        sf::Vector2f start = cupid.pos + dir * (cupid.radius + 18.0f);
        float maxDist = 290.0f;
        for (float d = 14.0f; d < maxDist; d += 18.0f) {
            sf::Vector2f p = start + dir * d;
            if (!scene.arenaBounds.contains(p)) break;
            bool blocked = false;
            if (scene.staticObstacles)
                for (const auto& obs : *scene.staticObstacles) if (obs.rect.contains(p)) { blocked = true; break; }
            if (!blocked && scene.movingObstacles)
                for (const auto& mov : *scene.movingObstacles) if (mov.rect().contains(p)) { blocked = true; break; }
            if (blocked) break;

            float fade = 1.0f - (d / maxDist);
            sf::CircleShape dot(2.5f, 8);
            dot.setOrigin({2.5f, 2.5f});
            dot.setPosition(p);
            sf::Color baseCol = isP2 ? sf::Color(115, 240, 255) : sf::Color(255, 224, 135);
            dot.setFillColor(math::withAlpha(baseCol, static_cast<std::uint8_t>(fade * 135.0f)));
            target.draw(dot);
        }
        return;
    }

    const Heart* held = nullptr;
    if (scene.hearts)
        for (const auto& h : *scene.hearts) if (h.id == cupid.heldHeartId && h.alive) { held = &h; break; }
    if (!held) return;

    const auto& pal = math::heartPalette()[held->colorIndex];
    sf::Color dotCol = held->wildcard ? sf::Color(255, 242, 165) : pal.highlight;
    float chargeRatio = cupid.charging ? math::clamp(cupid.chargeTime / Cupid::kMaxCharge, 0.0f, 1.0f) : 0.0f;
    float previewDist = math::lerp(350.0f, 640.0f, chargeRatio);

    sf::Vector2f curPos = held->pos;
    sf::Vector2f curDir = dir;
    const float left = scene.arenaBounds.position.x + held->radius;
    const float right = scene.arenaBounds.position.x + scene.arenaBounds.size.x - held->radius;
    const float top = scene.arenaBounds.position.y + held->radius;
    const float bottom = scene.arenaBounds.position.y + scene.arenaBounds.size.y - held->radius;

    float traveled = 0.0f;
    int bounces = 0;
    while (traveled < previewDist) {
        curPos += curDir * 16.0f;
        traveled += 16.0f;
        if (bounces < 1) {
            if (curPos.x < left)        { curPos.x = left;   curDir.x = std::abs(curDir.x);  bounces++; }
            else if (curPos.x > right)  { curPos.x = right;  curDir.x = -std::abs(curDir.x); bounces++; }
            if (curPos.y < top)         { curPos.y = top;    curDir.y = std::abs(curDir.y);  bounces++; }
            else if (curPos.y > bottom) { curPos.y = bottom; curDir.y = -std::abs(curDir.y); bounces++; }
        } else if (!scene.arenaBounds.contains(curPos)) break;

        float fade = 1.0f - (traveled / previewDist);
        float r = 2.6f + fade * 2.2f + chargeRatio * 1.1f;
        sf::CircleShape dot(r, 10);
        dot.setOrigin({r, r});
        dot.setPosition(curPos);
        dot.setFillColor(math::withAlpha(dotCol, static_cast<std::uint8_t>(fade * (170.0f + chargeRatio * 75.0f))));
        target.draw(dot);
    }

    if (cupid.charging) {
        sf::Vector2f barPos{cupid.pos.x - 32.0f, cupid.pos.y + cupid.radius + 16.0f};
        drawRoundedPanel(target, sf::FloatRect(barPos, {64.0f, 8.0f}),
                         sf::Color(20, 10, 35, 200), sf::Color(255, 225, 155, 160), 1.5f);
        sf::RectangleShape fill({60.0f * chargeRatio, 4.0f});
        fill.setPosition(barPos + sf::Vector2f{2.0f, 2.0f});
        fill.setFillColor(sf::Color(255,
                                    static_cast<std::uint8_t>(math::lerp(220.0f, 110.0f, chargeRatio)),
                                    static_cast<std::uint8_t>(math::lerp(110.0f, 200.0f, chargeRatio))));
        target.draw(fill);
    }
}

void Renderer::drawArrowAndTether(sf::RenderTarget& target, const Cupid& cupid, const Arrow& arrow, float time) {
    if (arrow.state == ArrowState::Idle) return;

    sf::Vector2f bowAnchor = cupid.pos + math::fromAngle(cupid.aimAngle) * (cupid.radius + 10.0f);
    sf::Vector2f ropeVec = arrow.tip - bowAnchor;
    float ropeLen = math::length(ropeVec);

    const bool isP2 = (cupid.playerIndex == 1);
    if (ropeLen > 2.0f) {
        sf::Vector2f ropeDir = ropeVec / ropeLen;
        sf::Vector2f perp{-ropeDir.y, ropeDir.x};
        const int segs = 22;
        float waveAmp = (arrow.state == ArrowState::ReelingHeart) ? 2.0f : 5.5f;
        sf::Color ropeColor = isP2
            ? ((arrow.state == ArrowState::ReelingHeart) ? sf::Color(130, 248, 255, 245) : sf::Color(95, 215, 255, 230))
            : ((arrow.state == ArrowState::ReelingHeart) ? sf::Color(255, 185, 220, 240) : sf::Color(255, 226, 130, 230));

        sf::Vector2f prev = bowAnchor;
        for (int i = 1; i <= segs; ++i) {
            float t = static_cast<float>(i) / static_cast<float>(segs);
            float wave = std::sin(t * 10.0f - arrow.ropeWavePhase) * waveAmp * std::sin(t * math::PI);
            sf::Vector2f pt = bowAnchor + ropeVec * t + perp * wave;
            drawThickLine(target, prev, pt, 4.0f, math::withAlpha(ropeColor, 85), sf::RenderStates(sf::BlendAdd));
            drawThickLine(target, prev, pt, 1.7f, ropeColor);
            prev = pt;
        }
    }

    sf::Vector2f dir = (ropeLen > 2.0f) ? (ropeVec / ropeLen) : arrow.dir;
    float angleRad = math::angleOf(dir);
    drawBloom(target, arrow.tip, 24.0f, isP2 ? sf::Color(95, 230, 255, 125) : sf::Color(255, 180, 140, 115));
    drawThickLine(target, arrow.tip - dir * 24.0f, arrow.tip, 3.2f,
                  isP2 ? sf::Color(165, 242, 255) : sf::Color(255, 215, 105));
    float tipPulse = 1.0f + 0.1f * std::sin(time * 16.0f);
    drawParametricHeart(target, arrow.tip, 7.8f * tipPulse, angleRad * 180.0f / math::PI - 90.0f,
                        isP2 ? sf::Color(46, 215, 255) : sf::Color(255, 92, 145),
                        isP2 ? sf::Color(225, 252, 255) : sf::Color(255, 240, 175), 1.4f);
}

void Renderer::drawDashGhosts(sf::RenderTarget& target, const std::vector<DashGhost>& ghosts, bool fever1, bool fever2) {
    for (const auto& g : ghosts) {
        float lifeT = 1.0f - math::clamp(g.age / g.lifetime, 0.0f, 1.0f);
        bool p2 = (g.playerIndex == 1);
        bool fv = p2 ? fever2 : fever1;
        sf::Color col = p2
            ? (fv ? sf::Color(150, 255, 230, static_cast<std::uint8_t>(lifeT * 145.0f))
                  : sf::Color(85, 225, 255, static_cast<std::uint8_t>(lifeT * 130.0f)))
            : (fv ? sf::Color(255, 220, 105, static_cast<std::uint8_t>(lifeT * 135.0f))
                  : sf::Color(255, 185, 235, static_cast<std::uint8_t>(lifeT * 125.0f)));
        drawBloom(target, g.pos, 32.0f * lifeT, col);
        sf::CircleShape sil(18.0f * (0.7f + 0.3f * lifeT), 18);
        sil.setOrigin({sil.getRadius(), sil.getRadius()});
        sil.setPosition(g.pos);
        sil.setFillColor(col);
        target.draw(sil, sf::RenderStates(sf::BlendAdd));
    }
}

void Renderer::drawCupid(sf::RenderTarget& target, const Cupid& cupid, float time, bool fever) {
    if (cupid.invulnTimer > 0.0f && static_cast<int>(time * 18.0f) % 2 == 0) return;

    const bool isP2 = (cupid.playerIndex == 1);
    const SkinColors sk = skinPalette(cupid.skinIndex);
    sf::Vector2f p = cupid.pos;
    p.y += std::sin(time * 3.8f + (isP2 ? 2.0f : 0.0f)) * 2.5f;

    sf::CircleShape shadow(18.0f, 16);
    shadow.setOrigin({18.0f, 18.0f});
    shadow.setScale({1.1f, 0.42f});
    shadow.setPosition(cupid.pos + sf::Vector2f{0.0f, 24.0f});
    shadow.setFillColor(sf::Color(5, 2, 12, 105));
    target.draw(shadow);

    sf::Color auraCol = cupid.hurtFlash > 0.1f ? sf::Color(255, 70, 110, 155)
                      : (fever ? sf::Color(255, 215, 85, 138) : math::withAlpha(sk.bodyEdge, 82));
    drawBloom(target, p, fever ? 74.0f : 52.0f, auraCol);

    float wingFlap = (cupid.stunTimer > 0.0f) ? 0.0f : std::sin(cupid.wingPhase) * 0.44f;
    for (int side : {-1, 1}) {
        sf::ConvexShape outerWing(5);
        outerWing.setPoint(0, {0.0f, 0.0f});
        outerWing.setPoint(1, {side * 25.0f, -19.0f});
        outerWing.setPoint(2, {side * 36.0f, -4.0f});
        outerWing.setPoint(3, {side * 27.0f, 10.0f});
        outerWing.setPoint(4, {side * 10.0f, 12.0f});
        outerWing.setPosition(p + sf::Vector2f{side * 10.0f, -2.0f});
        outerWing.setRotation(sf::radians(side * wingFlap));
        outerWing.setFillColor(fever ? sf::Color(255, 248, 210, 245) : sk.wingFill);
        outerWing.setOutlineColor(fever ? sf::Color(255, 205, 85, 220) : sk.wingEdge);
        outerWing.setOutlineThickness(1.6f);
        target.draw(outerWing);

        sf::ConvexShape innerWing(4);
        innerWing.setPoint(0, {side * 4.0f, 2.0f});
        innerWing.setPoint(1, {side * 20.0f, -8.0f});
        innerWing.setPoint(2, {side * 22.0f, 5.0f});
        innerWing.setPoint(3, {side * 10.0f, 9.0f});
        innerWing.setPosition(p + sf::Vector2f{side * 10.0f, -2.0f});
        innerWing.setRotation(sf::radians(side * wingFlap));
        innerWing.setFillColor(math::withAlpha(sk.wingEdge, 155));
        target.draw(innerWing);
    }

    sf::CircleShape body(cupid.radius * 0.86f, 28);
    body.setOrigin({body.getRadius(), body.getRadius()});
    body.setPosition(p + sf::Vector2f{0.0f, 2.0f});
    body.setFillColor(sk.wingFill);
    body.setOutlineColor(fever ? sf::Color(255, 208, 72) : sk.bodyEdge);
    body.setOutlineThickness(2.3f);
    target.draw(body);

    drawThickLine(target, p + sf::Vector2f{-11.0f, -6.0f}, p + sf::Vector2f{11.0f, 10.0f}, 4.5f, sk.sash);
    drawParametricHeart(target, p + sf::Vector2f{0.0f, 2.0f}, 5.5f, 0.0f, sk.halo);

    sf::Vector2f headPos = p + sf::Vector2f{0.0f, -11.0f};
    sf::CircleShape head(10.5f, 24);
    head.setOrigin({10.5f, 10.5f});
    head.setPosition(headPos);
    head.setFillColor(sf::Color(255, 224, 206));
    head.setOutlineColor(sf::Color(255, 190, 168));
    head.setOutlineThickness(1.2f);
    target.draw(head);

    for (int i = -1; i <= 1; ++i) {
        sf::CircleShape curl(4.5f, 12);
        curl.setOrigin({4.5f, 4.5f});
        curl.setPosition(headPos + sf::Vector2f{i * 5.2f, -7.5f + std::abs(i) * 1.5f});
        curl.setFillColor(sk.hair);
        target.draw(curl);
    }

    sf::Vector2f look = math::fromAngle(cupid.aimAngle) * 2.0f;
    for (float ex : {-3.6f, 3.6f}) {
        sf::CircleShape eye(1.6f, 8);
        eye.setOrigin({1.6f, 1.6f});
        eye.setPosition(headPos + sf::Vector2f{ex, -0.5f} + look * 0.5f);
        eye.setFillColor(sf::Color(48, 22, 42));
        target.draw(eye);
    }

    sf::CircleShape haloRing(11.5f, 24);
    haloRing.setOrigin({11.5f, 11.5f});
    haloRing.setScale({1.18f, 0.40f});
    haloRing.setPosition(headPos + sf::Vector2f{0.0f, -15.5f + std::sin(time * 5.0f) * 1.2f});
    haloRing.setFillColor(sf::Color::Transparent);
    haloRing.setOutlineColor(fever ? sf::Color(255, 245, 145) : sk.halo);
    haloRing.setOutlineThickness(fever ? 3.0f : 2.4f);
    target.draw(haloRing);

    if (cupid.stunTimer > 0.0f) {
        for (int k = 0; k < 3; ++k) {
            float a = time * 8.0f + k * (math::TWO_PI / 3.0f);
            sf::Vector2f sp = headPos + sf::Vector2f{std::cos(a) * 18.0f, -18.0f + std::sin(a) * 5.0f};
            drawStar(target, sp, 5.2f, 2.2f, sf::Color(255, 236, 110));
        }
    }

    if (cupid.dashCooldown > 0.0f) {
        float ready = 1.0f - math::clamp(cupid.dashCooldown / Cupid::kDashCooldown, 0.0f, 1.0f);
        sf::Vector2f dp{cupid.pos.x - 18.0f, cupid.pos.y + cupid.radius + 9.0f};
        sf::RectangleShape bg({36.0f, 3.5f}); bg.setPosition(dp); bg.setFillColor(sf::Color(20, 10, 35, 180));
        target.draw(bg);
        sf::RectangleShape fg({36.0f * ready, 3.5f}); fg.setPosition(dp); fg.setFillColor(sk.bow);
        target.draw(fg);
    }

    sf::Vector2f aimDir = math::fromAngle(cupid.aimAngle);
    float pullBack = cupid.recoil * 4.0f + (cupid.charging ? (cupid.chargeTime / Cupid::kMaxCharge) * 7.0f : 0.0f);
    sf::Vector2f bowCenter = p + aimDir * (cupid.radius + 5.0f - cupid.recoil * 3.0f);

    const int arcSegs = 8;
    const float bowRadius = 20.0f;
    const float maxArc = 1.15f;
    sf::Vector2f topTip{}, botTip{}, prevPt{};
    for (int i = 0; i <= arcSegs; ++i) {
        float t = -1.0f + 2.0f * (static_cast<float>(i) / static_cast<float>(arcSegs));
        float a = cupid.aimAngle + t * maxArc;
        sf::Vector2f pt = (bowCenter - aimDir * (bowRadius * 0.52f)) + math::fromAngle(a) * bowRadius;
        if (i == 0) topTip = pt;
        if (i == arcSegs) botTip = pt;
        if (i > 0) drawThickLine(target, prevPt, pt, 3.4f, sk.bow);
        prevPt = pt;
    }

    sf::Vector2f stringMid = (topTip + botTip) * 0.5f - aimDir * (3.0f + pullBack);
    drawThickLine(target, topTip, stringMid, 1.5f, sf::Color(255, 240, 210, 215));
    drawThickLine(target, stringMid, botTip, 1.5f, sf::Color(255, 240, 210, 215));

    if (cupid.heldHeartId == -1 && cupid.recoil < 0.25f) {
        sf::Vector2f arrowTip = bowCenter + aimDir * 15.0f;
        drawThickLine(target, stringMid, arrowTip, 2.4f, sk.bow);
        drawParametricHeart(target, arrowTip, 5.8f, cupid.aimAngle * 180.0f / math::PI - 90.0f,
                            sk.sash, sf::Color(255, 245, 210), 1.0f);
    }
}

void Renderer::drawParticles(sf::RenderTarget& target, const std::vector<Particle>& particles) {
    for (const auto& p : particles) {
        float lifeT = 1.0f - math::clamp(p.age / p.lifetime, 0.0f, 1.0f);
        auto alpha = static_cast<std::uint8_t>(lifeT * 245.0f);
        sf::Color col = math::withAlpha(p.color, alpha);

        if (p.kind == ParticleKind::MiniHeart) {
            float sz = p.size * (0.45f + 0.65f * lifeT);
            m_miniHeartShape.setPosition(p.pos);
            m_miniHeartShape.setScale({sz, sz});
            m_miniHeartShape.setRotation(sf::degrees(p.rotation));
            m_miniHeartShape.setFillColor(col);
            target.draw(m_miniHeartShape);
        } else if (p.kind == ParticleKind::IceShard) {
            sf::ConvexShape shard(4);
            shard.setPoint(0, {0.0f, -p.size});
            shard.setPoint(1, {p.size * 0.55f, 0.0f});
            shard.setPoint(2, {0.0f, p.size});
            shard.setPoint(3, {-p.size * 0.55f, 0.0f});
            shard.setPosition(p.pos);
            shard.setRotation(sf::degrees(p.rotation));
            shard.setFillColor(col);
            target.draw(shard, sf::RenderStates(sf::BlendAdd));
        } else if (p.kind == ParticleKind::BrokenPiece) {
            sf::ConvexShape shard(3);
            shard.setPoint(0, {0.0f, -p.size});
            shard.setPoint(1, {p.size * 0.85f, p.size * 0.65f});
            shard.setPoint(2, {-p.size * 0.75f, p.size * 0.45f});
            shard.setPosition(p.pos);
            shard.setRotation(sf::degrees(p.rotation));
            shard.setFillColor(col);
            target.draw(shard);
        } else {
            float r = p.size * lifeT;
            drawBloom(target, p.pos, r * 3.0f, math::withAlpha(p.color, static_cast<std::uint8_t>(lifeT * 110.0f)));
            sf::CircleShape dot(r, 8);
            dot.setOrigin({r, r});
            dot.setPosition(p.pos);
            dot.setFillColor(col);
            target.draw(dot, sf::RenderStates(sf::BlendAdd));
        }
    }
}

void Renderer::drawShockwaves(sf::RenderTarget& target, const std::vector<Shockwave>& shockwaves) {
    for (const auto& sw : shockwaves) {
        float lifeT = 1.0f - math::clamp(sw.age / sw.lifetime, 0.0f, 1.0f);
        sf::CircleShape ring(sw.radius, 42);
        ring.setOrigin({sw.radius, sw.radius});
        ring.setPosition(sw.pos);
        ring.setFillColor(sf::Color::Transparent);
        ring.setOutlineColor(math::withAlpha(sw.color, static_cast<std::uint8_t>(lifeT * 235.0f)));
        ring.setOutlineThickness(1.8f + lifeT * 4.5f);
        target.draw(ring, sf::RenderStates(sf::BlendAdd));
    }
}

void Renderer::drawFloatingTexts(sf::RenderTarget& target, const std::vector<FloatingText>& texts) {
    if (!m_fontLoaded) return;
    for (const auto& ft : texts) {
        float lifeT = 1.0f - math::clamp(ft.age / ft.lifetime, 0.0f, 1.0f);
        auto alpha = static_cast<std::uint8_t>(std::min(1.0f, lifeT * 1.4f) * 255.0f);
        drawCenteredText(target, ft.text, ft.fontSize, ft.pos,
                         math::withAlpha(ft.color, alpha), true,
                         sf::Color(15, 5, 25, static_cast<std::uint8_t>(alpha * 0.75f)));
    }
}

void Renderer::drawHud(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const bool fever = (scene.feverRatio > 0.0f);

    drawRoundedPanel(target, sf::FloatRect({24.0f, 10.0f}, {w - 48.0f, 66.0f}),
                     sf::Color(18, 8, 34, 218),
                     fever ? sf::Color(255, 215, 90, 210) : sf::Color(255, 170, 210, 95),
                     fever ? 2.2f : 1.5f);

    if (scene.currentLevel) {
        std::string lvlLabel = scene.currentLevel->chapterLabel + "  •  " + scene.currentLevel->title;
        sf::Text leftText(m_font, math::utf8(lvlLabel), 17);
        leftText.setStyle(sf::Text::Bold);
        leftText.setFillColor(sf::Color(255, 224, 155));
        leftText.setPosition({42.0f, 18.0f});
        target.draw(leftText);

        std::string subStr = scene.currentLevel->isBossLevel
            ? "Kalpleri aşık et -> Lord Malakor'a Aşk Işını vur!"
            : ("Kalan Çift: " + std::to_string(scene.remainingPairs) + "   |   " + scene.currentLevel->subtitle);
        sf::Text subText(m_font, math::utf8(subStr), 12);
        subText.setFillColor(sf::Color(225, 195, 235, 215));
        subText.setPosition({42.0f, 46.0f});
        target.draw(subText);
    }

    // Countdown Timer Pill!
    bool lowTime = (scene.timeRemaining < 12.0f);
    int secs = static_cast<int>(std::ceil(scene.timeRemaining));
    std::string timeStr = std::to_string(secs) + " sn";
    sf::FloatRect timerPill({w * 0.44f - 46.0f, 20.0f}, {92.0f, 44.0f});
    drawRoundedPanel(target, timerPill,
                     lowTime ? sf::Color(115, 18, 42, 225) : sf::Color(32, 16, 56, 215),
                     lowTime ? sf::Color(255, 90, 120, 230) : sf::Color(175, 195, 255, 130), 1.6f);
    drawCenteredText(target, timeStr, lowTime ? 22 : 20, {w * 0.44f, 42.0f},
                     lowTime ? sf::Color(255, 170, 180) : sf::Color(215, 240, 255), true);

    // Center-Right Score + Combo Decay + Fever Bar
    float cx = w * 0.62f;
    drawCenteredText(target, "SKOR: " + std::to_string(scene.score), 21, {cx, 27.0f},
                     fever ? sf::Color(255, 234, 115) : sf::Color(255, 248, 255), true);

    if (fever) {
        drawCenteredText(target, "AŞK ATEŞİ 2x  •  KOMBO x" + std::to_string(scene.combo),
                         14, {cx, 48.0f}, sf::Color(255, 215, 85), true);
        // Fever remaining bar
        sf::RectangleShape bg({150.0f, 5.0f});
        bg.setPosition({cx - 75.0f, 61.0f});
        bg.setFillColor(sf::Color(35, 15, 50, 200));
        target.draw(bg);
        sf::RectangleShape fg({150.0f * scene.feverRatio, 5.0f});
        fg.setPosition({cx - 75.0f, 61.0f});
        fg.setFillColor(sf::Color(255, 210, 75));
        target.draw(fg);
    } else if (scene.combo >= 1) {
        drawCenteredText(target, "KOMBO x" + std::to_string(scene.combo) + "  (x4 -> AŞK ATEŞİ)",
                         13, {cx, 48.0f}, sf::Color(255, 220, 125), true);
        sf::RectangleShape bg({130.0f, 4.5f});
        bg.setPosition({cx - 65.0f, 61.0f});
        bg.setFillColor(sf::Color(35, 15, 50, 200));
        target.draw(bg);
        sf::RectangleShape fg({130.0f * scene.comboTimerRatio, 4.5f});
        fg.setPosition({cx - 65.0f, 61.0f});
        fg.setFillColor(sf::Color(255, 125, 195));
        target.draw(fg);
    } else {
        drawCenteredText(target, "[SPACE] Dash  •  [Sol Tık] Çek/Fırlat", 12, {cx, 52.0f},
                         sf::Color(255, 195, 225, 205), false);
    }

    // Cupid Vitality Hearts (4 HP)
    if (scene.cupid) {
        float startX = w - 185.0f;
        for (int i = 0; i < scene.cupid->maxHp; ++i) {
            bool filled = (i < scene.cupid->hp);
            sf::Vector2f hpPos{startX + i * 26.0f, 29.0f};
            if (filled) drawBloom(target, hpPos, 18.0f, sf::Color(255, 70, 120, 70));
            drawParametricHeart(target, hpPos, filled ? 9.6f : 8.4f, 0.0f,
                                filled ? sf::Color(255, 58, 108) : sf::Color(55, 28, 68, 160),
                                filled ? sf::Color(255, 228, 165) : sf::Color(160, 115, 170, 140),
                                1.6f);
        }
    }

    std::string rightStr = std::string("[R] Yenile  [P] Duraklat  [M] Ses: ") +
                           (scene.muted ? "Kapalı" : "Açık");
    sf::Text rightText(m_font, math::utf8(rightStr), 12);
    rightText.setFillColor(sf::Color(215, 190, 230, 210));
    auto rb = rightText.getLocalBounds();
    rightText.setPosition({w - 42.0f - rb.size.x, 51.0f});
    target.draw(rightText);
}

void Renderer::drawBossHpBar(sf::RenderTarget& target, sf::Vector2u winSize, const Boss& boss) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const float barW = 490.0f;
    const float barH = 18.0f;
    const float bx = (w - barW) * 0.5f;
    const float by = 102.0f;

    drawRoundedPanel(target, sf::FloatRect({bx - 16.0f, by - 22.0f}, {barW + 32.0f, 52.0f}),
                     sf::Color(26, 8, 42, 222), sf::Color(240, 72, 168, 195), 1.8f);

    std::string bName = boss.displayName.empty() ? "LORD MALAKOR" : boss.displayName;
    int maxPhase = (boss.kind == BossKind::Malakor) ? 3 : 2;
    drawCenteredText(target, bName + "  (" + std::to_string(boss.phase) + "/" + std::to_string(maxPhase) + ")",
                     14, {w * 0.5f, by - 10.0f}, sf::Color(255, 200, 230), true);

    drawRoundedPanel(target, sf::FloatRect({bx, by + 4.0f}, {barW, barH}),
                     sf::Color(40, 12, 54, 230), sf::Color(255, 175, 220, 140), 1.2f);

    float ratio = math::clamp(static_cast<float>(boss.hp) / static_cast<float>(std::max(1, boss.maxHp)), 0.0f, 1.0f);
    sf::RectangleShape fill({(barW - 4.0f) * ratio, barH - 4.0f});
    fill.setPosition({bx + 2.0f, by + 6.0f});
    fill.setFillColor(boss.phase == 3 ? sf::Color(255, 56, 98) : sf::Color(218, 58, 182));
    target.draw(fill);

    for (float mark : {0.30f, 0.65f}) {
        sf::RectangleShape notch({2.0f, barH});
        notch.setPosition({bx + barW * mark, by + 4.0f});
        notch.setFillColor(sf::Color(255, 235, 180, 195));
        target.draw(notch);
    }

    drawCenteredText(target, std::to_string(boss.hp) + " / " + std::to_string(boss.maxHp) + " HP",
                     12, {w * 0.5f, by + 13.0f}, sf::Color::White, true);
}

void Renderer::drawSpeakerPortrait(sf::RenderTarget& target, SpeakerKind speaker, sf::Vector2f center, float time) {
    sf::CircleShape frame(54.0f, 36);
    frame.setOrigin({54.0f, 54.0f});
    frame.setPosition(center);

    if (speaker == SpeakerKind::Cupid)        { frame.setFillColor(sf::Color(52, 22, 72)); frame.setOutlineColor(sf::Color(255, 224, 130)); }
    else if (speaker == SpeakerKind::Malakor) { frame.setFillColor(sf::Color(42, 10, 44)); frame.setOutlineColor(sf::Color(235, 65, 145)); }
    else if (speaker == SpeakerKind::Minion)  { frame.setFillColor(sf::Color(36, 16, 62)); frame.setOutlineColor(sf::Color(175, 115, 255)); }
    else                                      { frame.setFillColor(sf::Color(30, 18, 56)); frame.setOutlineColor(sf::Color(255, 175, 215)); }
    frame.setOutlineThickness(3.0f);
    target.draw(frame);

    if (speaker == SpeakerKind::Cupid) {
        Cupid preview;
        preview.pos = center + sf::Vector2f{0.0f, 6.0f};
        preview.aimAngle = -0.35f;
        preview.wingPhase = time * 6.0f;
        drawCupid(target, preview, time, false);
    } else if (speaker == SpeakerKind::Malakor) {
        drawBloom(target, center, 62.0f, sf::Color(225, 55, 170, 70));
        sf::CircleShape head(26.0f, 28);
        head.setOrigin({26.0f, 26.0f});
        head.setPosition(center + sf::Vector2f{0.0f, 6.0f});
        head.setFillColor(sf::Color(42, 12, 58));
        head.setOutlineColor(sf::Color(225, 78, 210));
        head.setOutlineThickness(2.5f);
        target.draw(head);
        for (int side : {-1, 1}) {
            sf::ConvexShape horn(3);
            horn.setPoint(0, {side * 8.0f, -18.0f});
            horn.setPoint(1, {side * 28.0f, -38.0f});
            horn.setPoint(2, {side * 22.0f, -12.0f});
            horn.setPosition(center + sf::Vector2f{0.0f, 6.0f});
            horn.setFillColor(sf::Color(26, 8, 38));
            horn.setOutlineColor(sf::Color(235, 85, 195));
            horn.setOutlineThickness(1.6f);
            target.draw(horn);

            sf::ConvexShape eye(3);
            eye.setPoint(0, {-side * 5.0f, 2.0f});
            eye.setPoint(1, {side * 6.0f, -4.0f});
            eye.setPoint(2, {side * 3.0f, 4.0f});
            eye.setPosition(center + sf::Vector2f{side * 10.0f, 2.0f});
            eye.setFillColor(sf::Color(255, 65, 110));
            target.draw(eye);
        }
        drawParametricHeart(target, center + sf::Vector2f{0.0f, 20.0f}, 9.5f, 0.0f,
                            sf::Color(115, 16, 64), sf::Color(255, 115, 195), 1.4f);
    } else if (speaker == SpeakerKind::Minion) {
        Minion preview;
        preview.kind = MinionKind::Sniper;
        preview.pos = center + sf::Vector2f{0.0f, 4.0f};
        preview.radius = 23.0f;
        preview.animPhase = time * 6.0f;
        std::vector<Minion> single{preview};
        drawMinions(target, single, time);
    } else {
        float beat = 1.0f + 0.08f * std::sin(time * 4.0f);
        drawBloom(target, center, 56.0f, sf::Color(255, 100, 175, 95));
        drawParametricHeart(target, center, 28.0f * beat, 0.0f,
                            sf::Color(255, 82, 145), sf::Color(255, 232, 165), 2.5f);
    }
}

void Renderer::drawTitleOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const Language lg = scene.save ? scene.save->settings.language : Language::Turkish;

    sf::FloatRect card({w * 0.5f - 375.0f, h * 0.5f - 285.0f}, {750.0f, 570.0f});
    drawRoundedPanel(target, card, sf::Color(18, 7, 34, 228), sf::Color(255, 155, 208, 175), 2.5f);

    float pulse = 1.0f + 0.08f * std::sin(scene.elapsedTime * 4.2f);
    drawBloom(target, {w * 0.5f - 210.0f, card.position.y + 62.0f}, 54.0f, sf::Color(255, 65, 115, 110));
    drawBloom(target, {w * 0.5f + 210.0f, card.position.y + 62.0f}, 54.0f, sf::Color(45, 220, 255, 110));
    drawParametricHeart(target, {w * 0.5f - 210.0f, card.position.y + 62.0f}, 24.0f * pulse, -14.0f,
                        sf::Color(255, 62, 104), sf::Color(255, 220, 232), 2.0f);
    drawParametricHeart(target, {w * 0.5f + 210.0f, card.position.y + 62.0f}, 24.0f * pulse, 14.0f,
                        sf::Color(46, 213, 255), sf::Color(210, 248, 255), 2.0f);

    drawCenteredText(target, "CUPID'S ARROW", 52, {w * 0.5f, card.position.y + 56.0f}, sf::Color(255, 234, 175), true);
    drawCenteredText(target, loc(lg, "Kırık Kalplerin Gölgesi  •  8 Diyar, 3 Boss & 2P Düello",
                                     "Shadow of Broken Hearts  •  8 Realms, 3 Bosses & 2P Duel"),
                     18, {w * 0.5f, card.position.y + 102.0f}, sf::Color(255, 148, 205), true);

    drawCenteredText(target, loc(lg, "Roguelite Kartlar • Portallar • Girdaplar • Lazerler • Gamepad & AI Bot",
                                     "Roguelite Upgrades • Portals • Vortices • Lasers • Gamepad & AI Bot"),
                     14, {w * 0.5f, card.position.y + 140.0f}, sf::Color(165, 240, 255), true);

    drawCenteredText(target, loc(lg, "KONTROLLER", "CONTROLS"), 16, {w * 0.5f, card.position.y + 182.0f}, sf::Color(255, 224, 130), true);
    drawCenteredText(target, loc(lg, "WASD / Gamepad: Hareket   •   [SPACE / SHIFT]: Melek Atılması (Dash)",
                                     "WASD / Gamepad: Move   •   [SPACE / SHIFT]: Angel Dash"),
                     15, {w * 0.5f, card.position.y + 212.0f}, sf::Color(245, 238, 255));
    drawCenteredText(target, loc(lg, "Sol Tık: Ok At / Fırlat (Basılı Tut: Güçlü)   •   Sağ Tık / E: Bırak",
                                     "Left Click: Shoot / Launch (Hold: Charge)   •   Right Click / E: Drop"),
                     15, {w * 0.5f, card.position.y + 240.0f}, sf::Color(245, 238, 255));
    drawCenteredText(target, loc(lg, "x4 Kombo -> AŞK ATEŞİ (2x Skor)   •   Rekor: ",
                                     "x4 Combo -> LOVE FEVER (2x Score)   •   High Score: ") + std::to_string(scene.highScore),
                     15, {w * 0.5f, card.position.y + 274.0f}, sf::Color(255, 215, 110), true);

    // Chapter Star Progress Strip (1..8)
    if (scene.chapterStars) {
        int totStars = scene.save ? scene.save->totalStars() : 0;
        drawCenteredText(target, loc(lg, "BÖLÜM YILDIZLARI (", "CHAPTER STARS (") + std::to_string(totStars) +
                                 loc(lg, "/24)  •  1–8 Tuşlarıyla Hızlı Geçiş", "/24)  •  Press 1–8 to Jump"),
                         13, {w * 0.5f, card.position.y + 332.0f}, sf::Color(215, 195, 235));
        float startX = w * 0.5f - 280.0f;
        for (int i = 0; i < 8; ++i) {
            float bx = startX + i * 80.0f;
            int st = (*scene.chapterStars)[i];
            bool bossCh = (i == 3 || i == 5 || i == 7);
            drawRoundedPanel(target, sf::FloatRect({bx - 32.0f, card.position.y + 350.0f}, {64.0f, 44.0f}),
                             sf::Color(32, 14, 54, 210),
                             st > 0 ? sf::Color(255, 216, 105, 195) : sf::Color(150, 120, 180, 95), 1.4f);
            drawCenteredText(target, std::to_string(i + 1), 15, {bx, card.position.y + 364.0f},
                             bossCh ? sf::Color(255, 115, 175) : sf::Color(245, 238, 255), true);
            for (int k = 0; k < 3; ++k) {
                drawStar(target, {bx - 13.0f + k * 13.0f, card.position.y + 384.0f}, 5.5f, 2.5f,
                         k < st ? sf::Color(255, 224, 85) : sf::Color(70, 50, 92));
            }
        }
    }

    float ctaPulse = 0.5f + 0.5f * std::sin(scene.elapsedTime * 5.0f);
    sf::FloatRect btn1P({w * 0.5f - 346.0f, card.position.y + 444.0f}, {330.0f, 54.0f});
    drawRoundedPanel(target, btn1P,
                     sf::Color(232, 56, 112, static_cast<std::uint8_t>(210 + ctaPulse * 45)),
                     sf::Color(255, 232, 165, 235), 2.2f);
    drawCenteredText(target, loc(lg, "1P HİKÂYE MODU  (ENTER)", "1P STORY CAMPAIGN  (ENTER)"), 17,
                     {btn1P.position.x + btn1P.size.x * 0.5f, btn1P.position.y + btn1P.size.y * 0.5f},
                     sf::Color::White, true);

    sf::FloatRect btn2P({w * 0.5f + 16.0f, card.position.y + 444.0f}, {330.0f, 54.0f});
    drawRoundedPanel(target, btn2P,
                     sf::Color(28, 148, 228, static_cast<std::uint8_t>(210 + (1.0f - ctaPulse) * 45)),
                     sf::Color(165, 248, 255, 238), 2.2f);
    drawCenteredText(target, loc(lg, "2P AŞK DÜELLOSU  (V / TAB)", "2P CUPID DUEL  (V / TAB)"), 17,
                     {btn2P.position.x + btn2P.size.x * 0.5f, btn2P.position.y + btn2P.size.y * 0.5f},
                     sf::Color::White, true);

    // Secondary Utility Row: Settings | Achievements | Duel Bot Toggle
    int achCount = 0;
    if (scene.save) for (bool b : scene.save->achievements) if (b) achCount++;
    bool vsBot = (scene.save && scene.save->settings.duelVsBot);

    sf::FloatRect btnSet({w * 0.5f - 346.0f, card.position.y + 508.0f}, {220.0f, 38.0f});
    drawRoundedPanel(target, btnSet, sf::Color(40, 18, 66, 220), sf::Color(210, 175, 245, 160), 1.5f);
    drawCenteredText(target, loc(lg, "[O] AYARLAR & KOSTÜM", "[O] SETTINGS & SKINS"), 14,
                     {btnSet.position.x + 110.0f, btnSet.position.y + 19.0f}, sf::Color(242, 232, 255), true);

    sf::FloatRect btnAch({w * 0.5f - 110.0f, card.position.y + 508.0f}, {220.0f, 38.0f});
    drawRoundedPanel(target, btnAch, sf::Color(40, 18, 66, 220), sf::Color(255, 215, 115, 175), 1.5f);
    drawCenteredText(target, loc(lg, "[T] BAŞARIMLAR (", "[T] ACHIEVEMENTS (") + std::to_string(achCount) + "/12)", 14,
                     {btnAch.position.x + 110.0f, btnAch.position.y + 19.0f}, sf::Color(255, 228, 130), true);

    sf::FloatRect btnBot({w * 0.5f + 126.0f, card.position.y + 508.0f}, {220.0f, 38.0f});
    drawRoundedPanel(target, btnBot, sf::Color(22, 42, 74, 225),
                     vsBot ? sf::Color(115, 250, 210, 210) : sf::Color(125, 215, 255, 160), 1.5f);
    drawCenteredText(target, vsBot ? loc(lg, "[B] DÜELLO: VS AI BOT", "[B] DUEL: VS AI BOT")
                                   : loc(lg, "[B] DÜELLO: 2P İNSAN", "[B] DUEL: 2P HUMAN"),
                     14, {btnBot.position.x + 110.0f, btnBot.position.y + 19.0f}, sf::Color(165, 245, 255), true);
}

void Renderer::drawUpgradePickOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.upgradeChoices) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const Language lg = scene.save ? scene.save->settings.language : Language::Turkish;

    sf::RectangleShape dim({w, h});
    dim.setFillColor(sf::Color(10, 4, 22, 175));
    target.draw(dim);

    drawCenteredText(target, loc(lg, "BİR YÜKSELTME KARTI SEÇ!", "CHOOSE AN UPGRADE CARD!"),
                     34, {w * 0.5f, h * 0.5f - 205.0f}, sf::Color(255, 228, 130), true);
    drawCenteredText(target, loc(lg, "Karta tıkla veya klavyeden [1] [2] [3] tuşla", "Click a card or press [1] [2] [3]"),
                     16, {w * 0.5f, h * 0.5f - 166.0f}, sf::Color(225, 200, 245));

    for (int k = 0; k < 3; ++k) {
        UpgradeMeta meta = upgradeMeta((*scene.upgradeChoices)[k]);
        float cx = w * 0.5f + (k - 1) * 280.0f;
        sf::FloatRect cardRect({cx - 122.0f, h * 0.5f - 140.0f}, {244.0f, 290.0f});
        bool hovered = cardRect.contains(scene.mousePos);

        if (hovered) drawBloom(target, {cx, h * 0.5f}, 185.0f, math::withAlpha(meta.color, 90));
        drawRoundedPanel(target, cardRect,
                         hovered ? sf::Color(40, 16, 68, 248) : sf::Color(24, 10, 42, 240),
                         meta.color, hovered ? 3.2f : 2.0f);

        drawCenteredText(target, "[" + std::to_string(k + 1) + "]", 16, {cx, cardRect.position.y + 24.0f}, meta.color, true);
        drawBloom(target, {cx, cardRect.position.y + 92.0f}, 54.0f, math::withAlpha(meta.color, 110));
        drawParametricHeart(target, {cx, cardRect.position.y + 92.0f}, 26.0f, 0.0f, meta.color, sf::Color(255, 250, 225), 2.2f);
        drawStar(target, {cx, cardRect.position.y + 92.0f}, 11.0f, 5.0f, sf::Color::White);

        drawCenteredText(target, loc(lg, meta.titleTr, meta.titleEn), 19, {cx, cardRect.position.y + 158.0f}, meta.color, true);
        drawWrappedText(target, loc(lg, meta.descTr, meta.descEn), 15,
                        {cardRect.position.x + 20.0f, cardRect.position.y + 188.0f}, 204.0f,
                        sf::Color(242, 234, 255), 1.35f);
    }
}

void Renderer::drawSettingsOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.save) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const auto& s = scene.save->settings;
    const Language lg = s.language;

    sf::RectangleShape dim({w, h}); dim.setFillColor(sf::Color(10, 4, 22, 185)); target.draw(dim);

    sf::FloatRect card({w * 0.5f - 340.0f, h * 0.5f - 275.0f}, {680.0f, 550.0f});
    drawRoundedPanel(target, card, sf::Color(20, 8, 38, 245), sf::Color(255, 200, 225, 200), 2.5f);

    drawCenteredText(target, loc(lg, "AYARLAR & KOSTÜMLER", "SETTINGS & SKINS"), 30,
                     {w * 0.5f, card.position.y + 42.0f}, sf::Color(255, 228, 140), true);

    static const char* kSkinTr[4] = {"Altın Cupid (0★)", "Gümüş Ay (6★)", "Alev Kanat (12★)", "Gölge Avcısı (18★)"};
    static const char* kSkinEn[4] = {"Gold Cupid (0★)", "Lunar Silver (6★)", "Solar Flame (12★)", "Shadow Hunter (18★)"};

    const std::string rows[10][2] = {
        {loc(lg, "Dil / Language", "Language / Dil"), lg == Language::Turkish ? "Türkçe" : "English"},
        {loc(lg, "Müzik Sesi", "Music Volume"), std::to_string(s.musicVolume) + "%"},
        {loc(lg, "Efekt (SFX) Sesi", "SFX Volume"), std::to_string(s.sfxVolume) + "%"},
        {loc(lg, "Ekran Modu", "Display Mode"), s.fullscreen ? loc(lg, "Tam Ekran", "Fullscreen") : loc(lg, "Pencere", "Windowed")},
        {loc(lg, "GLSL Bloom Shader", "GLSL Bloom Shader"), s.bloomShader ? loc(lg, "Açık", "ON") : loc(lg, "Kapalı", "OFF")},
        {loc(lg, "Ekran Sarsıntısı", "Screen Shake"), s.screenShake ? loc(lg, "Açık", "ON") : loc(lg, "Kapalı", "OFF")},
        {loc(lg, "Renk Körlüğü Simgeleri", "Colorblind Heart Symbols"), s.colorblindSymbols ? loc(lg, "Açık", "ON") : loc(lg, "Kapalı", "OFF")},
        {loc(lg, "Cupid Kostümü", "Cupid Skin"), loc(lg, kSkinTr[s.selectedSkin], kSkinEn[s.selectedSkin])},
        {loc(lg, "Düello P2 Rakibi", "Duel P2 Opponent"), s.duelVsBot ? loc(lg, "Yapay Zekâ (AI Bot)", "AI Bot") : loc(lg, "2. Oyuncu (İnsan)", "2P Human")},
        {loc(lg, "GERİ DÖN (ESC)", "BACK (ESC)"), ""}
    };

    const float startY = h * 0.5f - 205.0f;
    for (int r = 0; r < 10; ++r) {
        bool sel = (r == scene.settingsSelectedRow);
        sf::FloatRect rr({w * 0.5f - 310.0f, startY + r * 43.0f}, {620.0f, 38.0f});
        drawRoundedPanel(target, rr,
                         sel ? sf::Color(68, 26, 98, 235) : sf::Color(30, 12, 52, 185),
                         sel ? sf::Color(255, 224, 120, 235) : sf::Color(150, 115, 185, 90),
                         sel ? 2.0f : 1.0f);

        sf::Text lbl(m_font, math::utf8(rows[r][0]), 16);
        lbl.setStyle(sel ? sf::Text::Bold : sf::Text::Regular);
        lbl.setFillColor(sel ? sf::Color(255, 238, 165) : sf::Color(235, 224, 248));
        lbl.setPosition({rr.position.x + 20.0f, rr.position.y + 8.0f});
        target.draw(lbl);

        if (!rows[r][1].empty()) {
            sf::Text val(m_font, math::utf8("◀  " + rows[r][1] + "  ▶"), 16);
            val.setStyle(sf::Text::Bold);
            val.setFillColor(sf::Color(155, 242, 255));
            auto vb = val.getLocalBounds();
            val.setPosition({rr.position.x + rr.size.x - 20.0f - vb.size.x, rr.position.y + 8.0f});
            target.draw(val);
        }
    }

    drawCenteredText(target, loc(lg, "Toplam Yıldız: ", "Total Stars: ") + std::to_string(scene.save->totalStars()) +
                             loc(lg, "★  •  Ayarlar otomatik kaydedilir", "★  •  Settings auto-save"),
                     13, {w * 0.5f, card.position.y + card.size.y - 20.0f}, sf::Color(215, 195, 235));
}

void Renderer::drawAchievementsOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.save) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const Language lg = scene.save->settings.language;

    sf::RectangleShape dim({w, h}); dim.setFillColor(sf::Color(10, 4, 22, 185)); target.draw(dim);

    sf::FloatRect card({w * 0.5f - 410.0f, h * 0.5f - 280.0f}, {820.0f, 560.0f});
    drawRoundedPanel(target, card, sf::Color(20, 8, 38, 245), sf::Color(255, 215, 115, 210), 2.5f);

    int unlocked = 0;
    for (bool b : scene.save->achievements) if (b) unlocked++;
    drawCenteredText(target, loc(lg, "BAŞARIMLAR (", "ACHIEVEMENTS (") + std::to_string(unlocked) + "/12)",
                     30, {w * 0.5f, card.position.y + 40.0f}, sf::Color(255, 228, 125), true);

    const auto& list = allAchievements();
    for (int i = 0; i < 12; ++i) {
        int col = i % 2;
        int row = i / 2;
        bool ok = scene.save->achievements[i];
        sf::FloatRect box({card.position.x + 28.0f + col * 392.0f, card.position.y + 78.0f + row * 72.0f}, {372.0f, 62.0f});
        drawRoundedPanel(target, box,
                         ok ? sf::Color(48, 22, 74, 235) : sf::Color(26, 12, 42, 185),
                         ok ? sf::Color(255, 218, 95, 225) : sf::Color(120, 95, 145, 95),
                         ok ? 1.8f : 1.0f);

        drawStar(target, {box.position.x + 28.0f, box.position.y + 31.0f}, 14.0f, 6.5f,
                 ok ? sf::Color(255, 224, 78) : sf::Color(68, 52, 88));

        sf::Text t1(m_font, math::utf8(loc(lg, list[i].titleTr, list[i].titleEn)), 15);
        t1.setStyle(sf::Text::Bold);
        t1.setFillColor(ok ? sf::Color(255, 236, 145) : sf::Color(175, 158, 192));
        t1.setPosition({box.position.x + 54.0f, box.position.y + 10.0f});
        target.draw(t1);

        sf::Text t2(m_font, math::utf8(loc(lg, list[i].descTr, list[i].descEn)), 12);
        t2.setFillColor(ok ? sf::Color(235, 225, 248) : sf::Color(145, 130, 165));
        t2.setPosition({box.position.x + 54.0f, box.position.y + 34.0f});
        target.draw(t2);
    }

    drawCenteredText(target, loc(lg, "Kapatmak için Tıkla veya [ESC]", "Click or press [ESC] to close"),
                     15, {w * 0.5f, card.position.y + card.size.y - 24.0f}, sf::Color(215, 195, 235));
}

void Renderer::drawAchievementToasts(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.toasts || scene.toasts->empty()) return;
    const float w = static_cast<float>(winSize.x);

    float yOff = 84.0f;
    for (const auto& toast : *scene.toasts) {
        float slideIn = math::clamp(toast.age / 0.30f, 0.0f, 1.0f);
        float fadeOut = math::clamp((toast.lifetime - toast.age) / 0.45f, 0.0f, 1.0f);
        float alpha = std::min(slideIn, fadeOut);
        float x = w - 310.0f + (1.0f - slideIn) * 120.0f;

        sf::FloatRect box({x, yOff}, {288.0f, 60.0f});
        drawRoundedPanel(target, box,
                         sf::Color(28, 12, 48, static_cast<std::uint8_t>(235 * alpha)),
                         sf::Color(255, 220, 95, static_cast<std::uint8_t>(240 * alpha)), 2.2f);
        drawStar(target, {x + 28.0f, yOff + 30.0f}, 14.0f, 6.5f,
                 sf::Color(255, 224, 80, static_cast<std::uint8_t>(255 * alpha)));

        sf::Text t1(m_font, math::utf8(toast.title), 12);
        t1.setStyle(sf::Text::Bold);
        t1.setFillColor(sf::Color(255, 218, 95, static_cast<std::uint8_t>(255 * alpha)));
        t1.setPosition({x + 52.0f, yOff + 10.0f});
        target.draw(t1);

        sf::Text t2(m_font, math::utf8(toast.subtitle), 15);
        t2.setStyle(sf::Text::Bold);
        t2.setFillColor(sf::Color(255, 250, 255, static_cast<std::uint8_t>(255 * alpha)));
        t2.setPosition({x + 52.0f, yOff + 29.0f});
        target.draw(t2);

        yOff += 70.0f;
    }
}

void Renderer::drawDuelHud(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.duelStats) return;
    const float w = static_cast<float>(winSize.x);
    const auto& p1 = (*scene.duelStats)[0];
    const auto& p2 = (*scene.duelStats)[1];

    drawRoundedPanel(target, sf::FloatRect({24.0f, 10.0f}, {w - 48.0f, 66.0f}),
                     sf::Color(18, 8, 34, 224), sf::Color(210, 180, 245, 115), 1.6f);

    // P1 Block (Left - Rose/Gold)
    drawRoundedPanel(target, sf::FloatRect({34.0f, 16.0f}, {380.0f, 54.0f}),
                     sf::Color(54, 16, 46, 175),
                     p1.feverTimer > 0.0f ? sf::Color(255, 220, 90, 235) : sf::Color(255, 125, 175, 165), 1.6f);
    sf::Text p1Title(m_font, math::utf8("P1 ALTIN CUPID   •   SKOR: " + std::to_string(p1.score)), 16);
    p1Title.setStyle(sf::Text::Bold);
    p1Title.setFillColor(sf::Color(255, 228, 145));
    p1Title.setPosition({48.0f, 21.0f});
    target.draw(p1Title);

    std::string p1Sub = (p1.feverTimer > 0.0f)
        ? ("AŞK ATEŞİ 2x!  Kombo x" + std::to_string(p1.combo))
        : (p1.combo >= 2 ? ("Kombo x" + std::to_string(p1.combo) + "  |  WASD + Fare + Space(Dash)")
                         : "WASD + Fare  •  Sol Tık: Çek/Fırlat  •  Space: Dash");
    sf::Text p1SubT(m_font, math::utf8(p1Sub), 12);
    p1SubT.setFillColor(p1.feverTimer > 0.0f ? sf::Color(255, 224, 90) : sf::Color(245, 200, 228));
    p1SubT.setPosition({48.0f, 45.0f});
    target.draw(p1SubT);

    // Center Timer + Tug-of-War Bar!
    const float cx = w * 0.5f;
    bool urgent = (!scene.duelOvertime && scene.duelTimeRemaining < 15.0f);
    std::string timeLbl = scene.duelOvertime
        ? "ALTIN UZATMA!"
        : (std::to_string(static_cast<int>(std::ceil(scene.duelTimeRemaining))) + " sn");
    drawCenteredText(target, timeLbl, scene.duelOvertime ? 18 : 23, {cx, 28.0f},
                     scene.duelOvertime ? sf::Color(255, 224, 80) : (urgent ? sf::Color(255, 110, 130) : sf::Color::White), true);

    // Tug-of-war score ratio bar
    const float barW = 260.0f;
    float totalScore = static_cast<float>(std::max(1, p1.score + p2.score));
    float p1Share = (p1.score == p2.score) ? 0.5f : math::clamp(static_cast<float>(p1.score) / totalScore, 0.08f, 0.92f);
    sf::RectangleShape barBg({barW, 9.0f});
    barBg.setPosition({cx - barW * 0.5f, 47.0f});
    barBg.setFillColor(sf::Color(35, 190, 245));
    target.draw(barBg);
    sf::RectangleShape barP1({barW * p1Share, 9.0f});
    barP1.setPosition({cx - barW * 0.5f, 47.0f});
    barP1.setFillColor(sf::Color(255, 76, 134));
    target.draw(barP1);
    sf::RectangleShape midTick({2.0f, 13.0f});
    midTick.setPosition({cx - 1.0f, 45.0f});
    midTick.setFillColor(sf::Color::White);
    target.draw(midTick);

    drawCenteredText(target, "[TAB] Arena Değiştir  •  [R] Rövanş  •  [P] Duraklat", 11, {cx, 66.0f},
                     sf::Color(210, 190, 232, 200));

    // P2 Block (Right - Cyan/Silver)
    drawRoundedPanel(target, sf::FloatRect({w - 414.0f, 16.0f}, {380.0f, 54.0f}),
                     sf::Color(14, 40, 66, 185),
                     p2.feverTimer > 0.0f ? sf::Color(125, 255, 225, 235) : sf::Color(75, 220, 255, 175), 1.6f);
    sf::Text p2Title(m_font, math::utf8("P2 TURKUAZ CUPID  •  SKOR: " + std::to_string(p2.score)), 16);
    p2Title.setStyle(sf::Text::Bold);
    p2Title.setFillColor(sf::Color(135, 245, 255));
    p2Title.setPosition({w - 400.0f, 21.0f});
    target.draw(p2Title);

    std::string p2Sub = (p2.feverTimer > 0.0f)
        ? ("AŞK ATEŞİ 2x!  Kombo x" + std::to_string(p2.combo))
        : (p2.combo >= 2 ? ("Kombo x" + std::to_string(p2.combo) + "  |  Oklar + Enter + RShift(Dash)")
                         : "Ok Tuşları  •  Enter/L: Çek/Fırlat  •  RShift/K: Dash");
    sf::Text p2SubT(m_font, math::utf8(p2Sub), 12);
    p2SubT.setFillColor(p2.feverTimer > 0.0f ? sf::Color(135, 255, 220) : sf::Color(185, 236, 255));
    p2SubT.setPosition({w - 400.0f, 45.0f});
    target.draw(p2SubT);
}

void Renderer::drawDuelResultOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.duelStats) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const auto& p1 = (*scene.duelStats)[0];
    const auto& p2 = (*scene.duelStats)[1];
    const bool p1Won = (scene.duelWinner == 0);

    sf::RectangleShape dim({w, h});
    dim.setFillColor(sf::Color(10, 4, 22, 165));
    target.draw(dim);

    sf::FloatRect card({w * 0.5f - 360.0f, h * 0.5f - 245.0f}, {720.0f, 490.0f});
    sf::Color winCol = p1Won ? sf::Color(255, 218, 105) : sf::Color(90, 238, 255);
    drawRoundedPanel(target, card, sf::Color(20, 8, 38, 242), winCol, 2.8f);

    drawBloom(target, {w * 0.5f, card.position.y + 72.0f}, 95.0f, math::withAlpha(winCol, 115));
    Cupid winnerPreview;
    winnerPreview.playerIndex = scene.duelWinner;
    winnerPreview.pos = {w * 0.5f, card.position.y + 74.0f};
    winnerPreview.aimAngle = -0.35f;
    winnerPreview.wingPhase = scene.elapsedTime * 8.0f;
    drawCupid(target, winnerPreview, scene.elapsedTime, true);

    drawCenteredText(target, p1Won ? "OYUNCU 1 KAZANDI!  (ALTIN CUPID)" : "OYUNCU 2 KAZANDI!  (TURKUAZ CUPID)",
                     30, {w * 0.5f, card.position.y + 148.0f}, winCol, true);
    drawCenteredText(target, "DAHA İYİ CUPID BELLİ OLDU!", 17,
                     {w * 0.5f, card.position.y + 182.0f}, sf::Color(245, 225, 255));

    // Side-by-side P1 vs P2 Comparison Table
    sf::FloatRect leftBox({card.position.x + 36.0f, card.position.y + 210.0f}, {305.0f, 162.0f});
    drawRoundedPanel(target, leftBox, sf::Color(50, 14, 44, 185), sf::Color(255, 130, 180, 195), p1Won ? 2.5f : 1.4f);
    drawCenteredText(target, "OYUNCU 1 (ALTIN)", 17, {leftBox.position.x + 152.0f, leftBox.position.y + 24.0f}, sf::Color(255, 224, 135), true);
    drawCenteredText(target, "Skor: " + std::to_string(p1.score), 22, {leftBox.position.x + 152.0f, leftBox.position.y + 58.0f}, sf::Color::White, true);
    drawCenteredText(target, "Eşleşme: " + std::to_string(p1.matches) + "   •   Max Kombo: x" + std::to_string(p1.maxCombo),
                     14, {leftBox.position.x + 152.0f, leftBox.position.y + 96.0f}, sf::Color(245, 215, 238));
    drawCenteredText(target, "Kalp Çalma: " + std::to_string(p1.steals) + "   •   Sersemletme: " + std::to_string(p1.bonks),
                     14, {leftBox.position.x + 152.0f, leftBox.position.y + 126.0f}, sf::Color(255, 200, 145));

    sf::FloatRect rightBox({card.position.x + card.size.x - 341.0f, card.position.y + 210.0f}, {305.0f, 162.0f});
    drawRoundedPanel(target, rightBox, sf::Color(14, 38, 64, 195), sf::Color(85, 228, 255, 195), !p1Won ? 2.5f : 1.4f);
    drawCenteredText(target, "OYUNCU 2 (TURKUAZ)", 17, {rightBox.position.x + 152.0f, rightBox.position.y + 24.0f}, sf::Color(125, 245, 255), true);
    drawCenteredText(target, "Skor: " + std::to_string(p2.score), 22, {rightBox.position.x + 152.0f, rightBox.position.y + 58.0f}, sf::Color::White, true);
    drawCenteredText(target, "Eşleşme: " + std::to_string(p2.matches) + "   •   Max Kombo: x" + std::to_string(p2.maxCombo),
                     14, {rightBox.position.x + 152.0f, rightBox.position.y + 96.0f}, sf::Color(200, 240, 255));
    drawCenteredText(target, "Kalp Çalma: " + std::to_string(p2.steals) + "   •   Sersemletme: " + std::to_string(p2.bonks),
                     14, {rightBox.position.x + 152.0f, rightBox.position.y + 126.0f}, sf::Color(145, 250, 215));

    sf::FloatRect btn({w * 0.5f - 190.0f, card.position.y + 394.0f}, {380.0f, 50.0f});
    drawRoundedPanel(target, btn, sf::Color(232, 64, 118, 238), sf::Color(255, 235, 170), 2.0f);
    drawCenteredText(target, "RÖVANŞ!  (TIKLA / ENTER)", 18,
                     {w * 0.5f, btn.position.y + btn.size.y * 0.5f}, sf::Color::White, true);

    drawCenteredText(target, "[TAB] Farklı Arenada Rövanş   •   [ESC] Ana Menü", 14,
                     {w * 0.5f, card.position.y + 464.0f}, sf::Color(210, 190, 232));
}

void Renderer::drawStoryIntroOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.currentLevel || scene.currentLevel->introStory.empty()) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);

    sf::RectangleShape dim({w, h});
    dim.setFillColor(sf::Color(10, 4, 22, 145));
    target.draw(dim);

    const std::size_t idx = std::min(scene.storyLineIndex, scene.currentLevel->introStory.size() - 1);
    const StoryLine& line = scene.currentLevel->introStory[idx];

    sf::FloatRect banner({w * 0.5f - 330.0f, h * 0.5f - 205.0f}, {660.0f, 82.0f});
    drawRoundedPanel(target, banner, sf::Color(26, 10, 44, 236), sf::Color(255, 215, 130, 195), 2.2f);
    drawCenteredText(target, scene.currentLevel->chapterLabel, 16,
                     {w * 0.5f, banner.position.y + 24.0f}, sf::Color(255, 168, 212), true);
    drawCenteredText(target, scene.currentLevel->title, 30,
                     {w * 0.5f, banner.position.y + 56.0f}, sf::Color(255, 232, 155), true);

    sf::FloatRect box({w * 0.5f - 395.0f, h * 0.5f - 95.0f}, {790.0f, 230.0f});
    sf::Color borderCol = (line.speaker == SpeakerKind::Malakor) ? sf::Color(240, 72, 150, 225)
                        : (line.speaker == SpeakerKind::Minion)  ? sf::Color(180, 120, 255, 225)
                                                                 : sf::Color(255, 218, 135, 225);
    drawRoundedPanel(target, box, sf::Color(20, 8, 36, 244), borderCol, 2.5f);

    drawSpeakerPortrait(target, line.speaker, {box.position.x + 86.0f, box.position.y + 104.0f}, scene.elapsedTime);

    sf::Text nameText(m_font, math::utf8(line.speakerName), 18);
    nameText.setStyle(sf::Text::Bold);
    nameText.setFillColor(borderCol);
    nameText.setPosition({box.position.x + 168.0f, box.position.y + 24.0f});
    target.draw(nameText);

    drawWrappedText(target, line.text, 19, {box.position.x + 168.0f, box.position.y + 60.0f},
                    box.size.x - 196.0f, sf::Color(248, 240, 255), 1.38f);

    const std::size_t total = scene.currentLevel->introStory.size();
    for (std::size_t i = 0; i < total; ++i) {
        float dx = box.position.x + 174.0f + static_cast<float>(i) * 18.0f;
        sf::CircleShape dot(i == idx ? 5.0f : 3.5f, 12);
        dot.setOrigin({dot.getRadius(), dot.getRadius()});
        dot.setPosition({dx, box.position.y + box.size.y - 24.0f});
        dot.setFillColor(i == idx ? borderCol : sf::Color(150, 125, 175, 130));
        target.draw(dot);
    }

    std::string contLabel = (idx + 1 < total) ? "DEVAM ET  (TIKLA / ENTER)  ▸" : "SAVAŞA BAŞLA!  (TIKLA / ENTER)  ▸";
    sf::Text contText(m_font, math::utf8(contLabel), 15);
    contText.setStyle(sf::Text::Bold);
    contText.setFillColor(sf::Color(255, 228, 145));
    auto cb = contText.getLocalBounds();
    contText.setPosition({box.position.x + box.size.x - 24.0f - cb.size.x, box.position.y + box.size.y - 34.0f});
    target.draw(contText);

    if (!scene.currentLevel->mechanicHint.empty()) {
        sf::FloatRect tipBox({w * 0.5f - 395.0f, box.position.y + box.size.y + 16.0f}, {790.0f, 44.0f});
        drawRoundedPanel(target, tipBox, sf::Color(30, 14, 52, 230), sf::Color(150, 232, 255, 155), 1.5f);
        drawCenteredText(target, scene.currentLevel->mechanicHint, 14,
                         {w * 0.5f, tipBox.position.y + 22.0f}, sf::Color(175, 242, 255), true);
    }

    drawCenteredText(target, "[ESC] Diyaloğu Atla", 13,
                     {w * 0.5f, box.position.y + box.size.y + 82.0f}, sf::Color(200, 175, 220, 190));
}

void Renderer::drawLevelClearOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded || !scene.currentLevel) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);

    sf::FloatRect card({w * 0.5f - 300.0f, h * 0.5f - 210.0f}, {600.0f, 420.0f});
    drawRoundedPanel(target, card, sf::Color(22, 9, 38, 238), sf::Color(255, 215, 125, 210), 2.5f);

    drawCenteredText(target, scene.currentLevel->chapterLabel + " TAMAMLANDI!", 32,
                     {w * 0.5f, card.position.y + 46.0f}, sf::Color(255, 228, 130), true);
    drawCenteredText(target, scene.currentLevel->title, 19,
                     {w * 0.5f, card.position.y + 82.0f}, sf::Color(255, 165, 210));

    // Big 3-Star Rating Display!
    for (int k = 0; k < 3; ++k) {
        bool earned = (k < scene.lastLevelStars);
        sf::Vector2f sp{w * 0.5f - 62.0f + k * 62.0f, card.position.y + 138.0f};
        if (earned) drawBloom(target, sp, 38.0f, sf::Color(255, 215, 70, 120));
        drawStar(target, sp, earned ? 25.0f : 20.0f, earned ? 11.0f : 9.0f,
                 earned ? sf::Color(255, 224, 78) : sf::Color(65, 45, 86),
                 earned ? sf::Color(255, 250, 200) : sf::Color(125, 95, 150));
    }

    int timeBonus = static_cast<int>(scene.timeRemaining * 15.0f);
    drawCenteredText(target, "Kalan Süre Bonusu: +" + std::to_string(timeBonus) +
                             "  (" + std::to_string(static_cast<int>(std::ceil(scene.timeRemaining))) + " sn)",
                     17, {w * 0.5f, card.position.y + 194.0f}, sf::Color(175, 240, 255));

    if (scene.levelWrongHits == 0) {
        drawCenteredText(target, "Kusursuz Eşleştirme Bonusu: +300", 17,
                         {w * 0.5f, card.position.y + 224.0f}, sf::Color(110, 250, 185), true);
    } else {
        drawCenteredText(target, "Yanlış Çarpışma: " + std::to_string(scene.levelWrongHits), 16,
                         {w * 0.5f, card.position.y + 224.0f}, sf::Color(255, 175, 190));
    }

    drawCenteredText(target, "Toplam Skor: " + std::to_string(scene.score) +
                             "   •   En Yüksek Kombo: x" + std::to_string(scene.maxCombo),
                     18, {w * 0.5f, card.position.y + 264.0f}, sf::Color(255, 235, 175), true);

    sf::FloatRect btn({w * 0.5f - 190.0f, card.position.y + 308.0f}, {380.0f, 52.0f});
    drawRoundedPanel(target, btn, sf::Color(232, 64, 118, 238), sf::Color(255, 235, 170), 2.0f);
    drawCenteredText(target, "SONRAKİ BÖLÜM  (TIKLA / ENTER)", 18,
                     {w * 0.5f, btn.position.y + btn.size.y * 0.5f}, sf::Color::White, true);

    drawCenteredText(target, "[R] 3 Yıldız İçin Tekrar Dene", 14,
                     {w * 0.5f, card.position.y + 384.0f}, sf::Color(210, 185, 230));
}

void Renderer::drawGameOverOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);

    sf::RectangleShape dim({w, h});
    dim.setFillColor(sf::Color(18, 4, 24, 178));
    target.draw(dim);

    sf::FloatRect card({w * 0.5f - 305.0f, h * 0.5f - 205.0f}, {610.0f, 410.0f});
    drawRoundedPanel(target, card, sf::Color(28, 8, 38, 244), sf::Color(240, 68, 125, 225), 2.6f);

    drawSpeakerPortrait(target, SpeakerKind::Malakor, {w * 0.5f, card.position.y + 84.0f}, scene.elapsedTime);

    drawCenteredText(target, "GÖLGELER KAZANDI...", 34,
                     {w * 0.5f, card.position.y + 174.0f}, sf::Color(255, 105, 145), true);
    drawCenteredText(target, scene.gameOverReason.empty() ? "Malakor bu diyarı karanlığa boğdu!" : scene.gameOverReason,
                     16, {w * 0.5f, card.position.y + 216.0f}, sf::Color(242, 205, 235));
    drawCenteredText(target, "Skor: " + std::to_string(scene.score), 20,
                     {w * 0.5f, card.position.y + 258.0f}, sf::Color(255, 230, 165), true);

    sf::FloatRect btn({w * 0.5f - 205.0f, card.position.y + 298.0f}, {410.0f, 52.0f});
    drawRoundedPanel(target, btn, sf::Color(225, 52, 108, 238), sf::Color(255, 228, 165), 2.0f);
    drawCenteredText(target, "BÖLÜMÜ TEKRAR DENE  (TIKLA / ENTER)", 18,
                     {w * 0.5f, btn.position.y + btn.size.y * 0.5f}, sf::Color::White, true);

    drawCenteredText(target, "[ESC] Ana Menüye Dön", 14,
                     {w * 0.5f, card.position.y + 378.0f}, sf::Color(205, 180, 220));
}

void Renderer::drawVictoryOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);

    sf::FloatRect card({w * 0.5f - 365.0f, h * 0.5f - 258.0f}, {730.0f, 516.0f});
    drawRoundedPanel(target, card, sf::Color(24, 8, 40, 234), sf::Color(255, 185, 220, 225), 2.8f);

    float beat = 1.0f + 0.08f * std::sin(scene.elapsedTime * 5.0f);
    drawBloom(target, {w * 0.5f, card.position.y + 108.0f}, 125.0f, sf::Color(255, 65, 120, 130));
    drawParametricHeart(target, {w * 0.5f, card.position.y + 108.0f}, 60.0f * beat, 0.0f,
                        sf::Color(255, 52, 96, 230), sf::Color(255, 228, 165), 3.0f);

    drawCenteredText(target, "I LOVE U", 44, {w * 0.5f, card.position.y + 105.0f},
                     sf::Color(255, 250, 252), true);

    drawCenteredText(target, "LORD MALAKOR YENİLDİ — AŞK KAZANDI!", 28,
                     {w * 0.5f, card.position.y + 206.0f}, sf::Color(255, 226, 130), true);

    drawCenteredText(target, "Saf Aşk Işını Lord Malakor'un taşlaşmış kalbini bile yumuşattı!", 17,
                     {w * 0.5f, card.position.y + 248.0f}, sf::Color(245, 232, 255));
    drawCenteredText(target, "Ebedi Aşk Kristali yeniden birleşti ve sekiz diyara ışık geri döndü.", 16,
                     {w * 0.5f, card.position.y + 276.0f}, sf::Color(230, 198, 245));

    drawCenteredText(target, "Final Skoru: " + std::to_string(scene.score) +
                             "   •   En Yüksek Kombo: x" + std::to_string(scene.maxCombo),
                     22, {w * 0.5f, card.position.y + 328.0f}, sf::Color(255, 235, 165), true);

    sf::FloatRect btn({w * 0.5f - 215.0f, card.position.y + 378.0f}, {430.0f, 54.0f});
    drawRoundedPanel(target, btn, sf::Color(232, 64, 118, 238), sf::Color(255, 235, 170), 2.2f);
    drawCenteredText(target, "SONSUZ USTALIK MODUNA GEÇ  (TIKLA / ENTER)", 16,
                     {w * 0.5f, btn.position.y + btn.size.y * 0.5f}, sf::Color::White, true);

    drawCenteredText(target, "[R] Hikâyeyi Baştan Oyna   •   [ESC] Ana Menü", 15,
                     {w * 0.5f, card.position.y + 466.0f}, sf::Color(215, 190, 228));
}

void Renderer::drawPauseOverlay(sf::RenderTarget& target, sf::Vector2u winSize, const RenderScene& scene) {
    if (!m_fontLoaded) return;
    const float w = static_cast<float>(winSize.x);
    const float h = static_cast<float>(winSize.y);
    const Language lg = scene.save ? scene.save->settings.language : Language::Turkish;

    sf::RectangleShape dim({w, h});
    dim.setFillColor(sf::Color(10, 4, 20, 155));
    target.draw(dim);

    sf::FloatRect card({w * 0.5f - 220.0f, h * 0.5f - 155.0f}, {440.0f, 310.0f});
    drawRoundedPanel(target, card, sf::Color(24, 10, 42, 242), sf::Color(255, 195, 220, 185), 2.2f);

    drawCenteredText(target, loc(lg, "DURAKLATILDI", "PAUSED"), 34, {w * 0.5f, card.position.y + 48.0f},
                     sf::Color(255, 228, 145), true);
    drawCenteredText(target, loc(lg, "[ESC / P / Tıkla]  Devam Et", "[ESC / P / Click]  Resume"), 17, {w * 0.5f, card.position.y + 110.0f}, sf::Color(245, 238, 255));
    drawCenteredText(target, loc(lg, "[O]  Ayarlar & Kostümler", "[O]  Settings & Skins"), 17, {w * 0.5f, card.position.y + 144.0f}, sf::Color(165, 242, 255));
    drawCenteredText(target, loc(lg, "[R]  Yeniden Başlat", "[R]  Restart"), 17, {w * 0.5f, card.position.y + 178.0f}, sf::Color(245, 238, 255));
    drawCenteredText(target, loc(lg, "[M]  Sesi Aç / Kapat", "[M]  Mute / Unmute"), 17, {w * 0.5f, card.position.y + 212.0f}, sf::Color(245, 238, 255));
    drawCenteredText(target, loc(lg, "[Q]  Ana Menüye Dön", "[Q]  Main Menu"), 17, {w * 0.5f, card.position.y + 248.0f}, sf::Color(255, 170, 195));
}

void Renderer::drawCrosshair(sf::RenderTarget& target, const RenderScene& scene) {
    sf::Vector2f p = scene.mousePos;
    sf::Color col = (scene.cupid && scene.cupid->heldHeartId != -1)
        ? sf::Color(255, 185, 220, 225)
        : sf::Color(255, 228, 130, 220);

    drawBloom(target, p, 16.0f, math::withAlpha(col, 65));
    sf::CircleShape ring(11.0f, 24);
    ring.setOrigin({11.0f, 11.0f});
    ring.setPosition(p);
    ring.setFillColor(sf::Color::Transparent);
    ring.setOutlineColor(col);
    ring.setOutlineThickness(1.6f);
    target.draw(ring);

    sf::CircleShape dot(2.2f, 10);
    dot.setOrigin({2.2f, 2.2f});
    dot.setPosition(p);
    dot.setFillColor(col);
    target.draw(dot);
}

void Renderer::drawCenteredText(sf::RenderTarget& target,
                                const std::string& utf8Str,
                                unsigned int size,
                                sf::Vector2f center,
                                sf::Color color,
                                bool bold,
                                sf::Color shadow) {
    if (!m_fontLoaded) return;
    sf::Text text(m_font, math::utf8(utf8Str), size);
    if (bold) text.setStyle(sf::Text::Bold);

    auto bounds = text.getLocalBounds();
    text.setOrigin({bounds.position.x + bounds.size.x * 0.5f,
                    bounds.position.y + bounds.size.y * 0.5f});

    if (shadow.a > 0) {
        text.setFillColor(shadow);
        text.setPosition(center + sf::Vector2f{1.5f, 2.0f});
        target.draw(text);
    }
    text.setFillColor(color);
    text.setPosition(center);
    target.draw(text);
}

void Renderer::drawWrappedText(sf::RenderTarget& target,
                               const std::string& utf8Str,
                               unsigned int size,
                               sf::Vector2f topLeft,
                               float maxWidth,
                               sf::Color color,
                               float lineSpacing) {
    if (!m_fontLoaded) return;

    std::istringstream iss(utf8Str);
    std::string word, currentLine;
    std::vector<std::string> lines;

    sf::Text measure(m_font, "", size);
    while (iss >> word) {
        std::string candidate = currentLine.empty() ? word : (currentLine + " " + word);
        measure.setString(math::utf8(candidate));
        if (measure.getLocalBounds().size.x > maxWidth && !currentLine.empty()) {
            lines.push_back(currentLine);
            currentLine = word;
        } else {
            currentLine = candidate;
        }
    }
    if (!currentLine.empty()) lines.push_back(currentLine);

    float y = topLeft.y;
    float stepY = static_cast<float>(size) * lineSpacing;
    for (const auto& ln : lines) {
        sf::Text t(m_font, math::utf8(ln), size);
        t.setFillColor(sf::Color(10, 4, 18, 175));
        t.setPosition({topLeft.x + 1.2f, y + 1.6f});
        target.draw(t);

        t.setFillColor(color);
        t.setPosition({topLeft.x, y});
        target.draw(t);
        y += stepY;
    }
}
