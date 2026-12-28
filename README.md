# Cupid's Arrow: Shadow of Broken Hearts (`sfml-heart`)

Orijinal `sfml-heart` parametrik kalp eğrisi (`16·sin³(t)`, `13·cos(t) - 5·cos(2t) - 2·cos(3t) - cos(4t)`) üzerine kurulu, **C++17 + SFML 3** ile geliştirilmiş **8 bölümlük hikâyeli aksiyon/eşleştirme oyunu**, **Roguelite yükseltme sistemi** ve **2 kişilik yerel / AI Bot düello** modu.

## Öne Çıkan Özellikler

- **Görsel & Shader Pipeline:** `sf::RenderTexture` + **GLSL Post-Processing Bloom, Fever Chromatic Aberration & Vignette Shader**, `sf::BlendAdd` ışık parlamaları, 8 benzersiz diyar atmosferi, 3D gölgeli kalpler ve açılabilir **Renk Körlüğü Kalp Sembolleri**.
- **Prosedürel Müzik & Mikser:** 4 döngülü sentezlenmiş oyun müziği (*Menü*, *Diyar*, *Boss*, *2P Düello* — Aşk Ateşi'nde dinamik hızlanır!) + ayrı **Müzik / SFX** ses kontrolleri.
- **8 Bölümlük Hikâye + 3 Boss:** Ara Boss **Komutan Vex (Bölüm 4)**, Ara Boss **Portal Büyücüsü Nyx (Bölüm 6)** ve 3 fazlı Final Boss **Lord Malakor (Bölüm 8)** + Sonsuz Ustalık Modu.
- **Roguelite Yükseltme Kartları & Meta-İlerleme:** Her bölüm sonunda 8 benzersiz güçlendirme kartından 3'ü rastgele sunulur (*Hızlı Yay, Mıknatıs İpi, Aşk Patlaması, Yıldırım Kanat, Sektirme Ustası, Aşk Ateşi Kalbi, Zaman Kristali, Melek Kalkanı*). Toplanan yıldızlarla **4 Cupid Kostümü** açılır!
- **2P Aşk Düellosu + AI Bot & Güçlendirmeler:** 3 farklı arena, 90 sn halat çekme skor yarışı + Altın Kalp Uzatması, kalp çalma, rakip sersemletme, 4 arena güçlendirmesi ve tek başına oynamak için **AI Bot** seçeneği.
- **Steam Hazırlığı:** Kalıcı Save (`save.cfg`), **12 Başarım + Canlı Toast Bildirimleri**, **Türkçe / English** canlı dil geçişi, **Gamepad (`sf::Joystick`)** desteği, `SteamBridge` SDK entegrasyon katmanı ve **Windows / macOS / Linux GitHub Actions CI** derleme hattı.

## Kontroller

| Eylem | Klavye / Fare (1P) | 2P Klavye (P2) | Gamepad |
| --- | --- | --- | --- |
| Hareket | `W A S D` | `Ok Tuşları` | Sol Analog |
| Nişan | Fare | Akıllı Hedef Kilidi | Sağ Analog |
| Ok At / Fırlat (Basılı: Güçlü) | `Sol Tık` | `Enter` / `L` | `A` / `RB` |
| Melek Atılması (Dash) | `Space` / `LShift` | `RShift` / `K` | `X` / `LB` |
| Kalbi Bırak | `Sağ Tık` / `E` | `Backspace` / `J` | `B` |
| Ayarlar / Başarımlar / AI Bot | `O` / `T` / `B` | — | `Start` (Duraklat) |

## Derleme ve Çalıştırma (SFML 3)

```bash
brew install sfml cmake
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/sfml-heart
```

macOS `.app` paketi oluşturmak için:
```bash
cmake -B build-app -DCMAKE_BUILD_TYPE=Release -DBUILD_MACOS_BUNDLE=ON
cmake --build build-app -j
```
