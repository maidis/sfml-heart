# Cupid's Arrow: Kırık Kalplerin Gölgesi (`sfml-heart`)

Orijinal `sfml-heart` parametrik kalp eğrisi (`16·sin³(t)`, `13·cos(t) - 5·cos(2t) - 2·cos(3t) - cos(4t)`) üzerine kurulu, **C++17 + SFML 3** ile yazılmış **8 bölümlük hikâyeli Cupid nişancılık/eşleştirme oyunu** ve **2 kişilik yerel düello (Aşk Düellosu)** modu.

## Özellikler

- **8 Bölümlük Hikâye Modu (1P):** Ayrılık Lordu **Lord Malakor**'un parçaladığı Ebedi Aşk Kristali'ni kurtarmak için karakter portreli diyaloglar ve 8 farklı görsel diyar teması.
- **Tekrarsız Bölüm Mekanikleri:**
  - **Buzul Kalpler:** Önce okla veya çarparak buzunu kır, sonra çek.
  - **Rüzgâr Girdapları (Vortex):** Kalplerin ve okların yörüngesini büker.
  - **Lanetli Saatli Kalpler:** Süre dolmadan eşleştirip kurtarma bonusu kazan.
  - **Işınlanma Portalları:** Kalpleri bir portaldan atıp ötekinden hızlandırarak çıkar.
  - **Nabızlı Karanlık Lazerler & Sabit/Hareketli Engeller.**
  - **Altın Joker Kalp:** Her renkle eşleşir.
- **4 Minyon Tipi + 3 Fazlı Baş Kötü (Lord Malakor):** Engelleyici, Ayrılık Cini, Lazer Nişanlı Gölge Okçusu (Sniper), Hücum Muhafızı ve 8. bölümde 900 HP'li Lord Malakor savaşı (eşleşen her kalp çifti Malakor'a **Aşk Işını** gönderir!).
- **Bağımlılık Döngüsü:** Bölüm sayacı, **3 Yıldız (`★ ★ ★`)** derecelendirmesi, kombo erime çubuğu, x4'te **Aşk Ateşi (`2x Skor & Hız`)**, `Space/Shift` ile **Melek Atılması (Dash)** ve final sonrası **Sonsuz Ustalık Modu**.
- **2 Kişilik Yerel Düello (2P Aşk Düellosu):** 90 saniyelik halat çekme skor yarışı (+ eşitlikte Altın Kalp Uzatması), 3 farklı düello arenası, **rakibin elinden okla kalp çalma**, **fırlatılan kalple rakibi sersemletme** ve P2 için **Akıllı Hedef Kilidi**.
- **Prosedürel Grafik & Ses:** Harici asset gerektirmeden `sf::BlendAdd` optik ışık parlamaları, 3D gölgeli kalpler, 2.5D engeller ve sentezlenmiş SFML ses efektleri.

## Kontroller

### 1P Hikâye Modu
| Tuş / Fare | İşlev |
| --- | --- |
| `W A S D` / Ok Tuşları | Cupid'i hareket ettir |
| Fare | 360° nişan al |
| `Sol Tık` | Ok at / Elindeki kalbi fırlat (basılı tut: güçlü atış) / Minyon sersemlet |
| `Sağ Tık` / `E` | Elindeki kalbi bırak / Oku geri çağır |
| `Space` / `Shift` | Melek Atılması (Dash) |
| `R` / `P` / `Esc` / `M` | Yenile / Duraklat / Atla / Sesi Aç-Kapat |

### 2P Aşk Düellosu (`V` veya `Tab` ile ana menüden)
| Oyuncu | Hareket & Nişan | Ok At / Fırlat | Dash | Kalbi Bırak |
| --- | --- | --- | --- | --- |
| **P1 — Altın Cupid** | `W A S D` + Fare | `Sol Tık` | `Space` / `Sol Shift` | `Sağ Tık` / `E` |
| **P2 — Turkuaz Cupid** | `Ok Tuşları` + Akıllı Kilit | `Enter` / `L` | `Sağ Shift` / `K` | `Backspace` / `J` |

## Derleme ve Çalıştırma (SFML 3)

```bash
brew install sfml cmake
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/sfml-heart
```
