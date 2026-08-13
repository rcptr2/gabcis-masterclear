# Gabci's MasterClear

> Tömör masterelő lánc: mono szubfókusz, dinamikus sárrendezés és csúcstényező-csökkentés egyetlen VST3-ban.

[![Licenc: AGPL v3](https://img.shields.io/badge/licenc-AGPL--3.0-blue.svg)](LICENSE)
[![Build](https://github.com/rcptr2/gabcis-masterclear/actions/workflows/build.yml/badge.svg)](https://github.com/rcptr2/gabcis-masterclear/actions/workflows/build.yml)
![Platform](https://img.shields.io/badge/platform-Windows%20x64%20%7C%20macOS%20Intel-lightgrey)
![Formátum](https://img.shields.io/badge/form%C3%A1tum-VST3%20%7C%20Standalone-green)

🇬🇧 *English documentation: [README.md](README.md)*

![A Gabci's MasterClear kezelőfelülete](docs/images/masterclear-ui.png)

*A spektrumkijelző a bemenetet (szürke) és a feldolgozott kimenetet (türkiz) veti össze; az árnyékolt sávok a Sub Focus és a De-Mud tartományát jelölik.*

A MasterClear egy háromfokozatú masterelő processzor, [JUCE](https://juce.com) alapon. Azt a három
problémát célozza, ami a legtöbb mixet visszatartja a kész hangzástól — az elkent sztereó szubbasszust,
a besűrűsödő alsó-közép tartományt, és azokat a tranziens csúcsokat, amelyek túl nagy munkára
kényszerítik a limitert —, és mindegyiket szándékosan olcsó, allokációmentes algoritmussal oldja meg.
A teljes `processBlock` helyben dolgozik, az audioszálon nincs heap-allokáció.

## Jelút

1. **Sub Focus (Mid/Side)** — a jel Mid/Side kódolást kap, majd egy negyedrendű (24 dB/oktáv)
   Linkwitz–Riley váltó **kizárólag** a Side csatornára kerül. A váltópont alatti tartalom nem
   átkerül a Midbe, hanem eldobódik a Side-ból — így a szubbasszus a L/R visszaalakításkor
   szerkezetileg monóvá válik.
2. **De-Mudder** — skálafüggetlen, dinamikus kétsávos korrektor nagyjából 350 Hz-en („sár") és
   3 kHz-en („élesség"). Minden sáv RMS-burkolója a *saját* szélessávú szintjéhez mérődik, nem
   abszolút küszöbhöz, így a viselkedés nem változik a bemeneti szinttel. A vágás sávonként legfeljebb
   −1,5 dB, és blokkonként újraszámolt peak IIR szűrőn keresztül érvényesül. Egy csendkapu
   megakadályozza, hogy a detektor a majdnem néma szakaszokra reagáljon.
3. **Crest-Factor Reductor** — csökkenti a csúcs/RMS arányt a lánc végén álló limiter előtt, így a
   limiternek kevesebb dolga marad, és kevésbé hallható a pumpálás.

Egy valós idejű spektrumkijelző mutatja a lánc eredményét.

## Paraméterek

| Paraméter | Tartomány | Alapérték | Leírás |
|---|---|---|---|
| Sub Focus Freq | 80 – 200 Hz | 120 Hz | Váltópont, amely alatt a Side csatorna tartalma eldobódik. |
| De-Mud Amount | 0 – 100 % | 100 % | A De-Mudder dinamikus korrekciójának mértéke. |
| Crest Reduction | 0 – 100 % | 100 % | A csúcs/RMS arány csökkentésének mértéke. |
| Output Trim | −12 – +12 dB | 0 dB | Végső kimeneti erősítés. |
| Bypass | be / ki | ki | A teljes lánc kihagyása. |

## Telepítés

A kész binárisok a [Releases](https://github.com/rcptr2/gabcis-masterclear/releases) oldalon
találhatók.

### Windows x64

1. Töltsd le a `MasterClear-vX.Y.Z-Windows-x64-VST3.zip` fájlt.
2. Csomagold ki, és másold a `MasterClear.vst3` mappát ide: `C:\Program Files\Common Files\VST3\`.
3. Futtass plugin-újrakeresést a DAW-odban.

### macOS (Intel)

A macOS bináris **x86_64 (Intel)**. Intel Maceken natívan fut, Apple Siliconon pedig Rosetta 2-vel,
Intel módban futó hosztban; arm64 változat nincs.

1. Töltsd le a `MasterClear-vX.Y.Z-macOS-Intel-VST3.zip` fájlt.
2. Csomagold ki, és másold a `MasterClear.vst3`-at ide: `/Library/Audio/Plug-Ins/VST3/`
   (vagy `~/Library/Audio/Plug-Ins/VST3/`, ha csak a saját felhasználódnak kell).
3. A build nincs notarizálva, ezért töröld róla a karantén jelzőt:
   ```bash
   xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/MasterClear.vst3"
   ```
4. Futtass plugin-újrakeresést a DAW-odban.

## Fordítás forrásból

### Követelmények

- CMake 3.24 vagy újabb
- C++20-as fordító — Windowson **Visual Studio 2022** („Desktop development with C++"),
  macOS-en **Xcode 15+**
- Git

A JUCE 9.0.0 verziója rögzítve van a `CMakeLists.txt`-ben, és a CMake `FetchContent` konfiguráláskor
automatikusan letölti. MinGW nem támogatott: a JUCE kifejezetten tiltja, és a Windows-backendje
MSVC-intrinsiceket, valamint a Direct2D/DirectWrite fejléceket igényel.

> **A build-mappa útvonalában nem lehet aposztróf.** A JUCE által generált VST3 `POST_BUILD` lépések
> nem escape-elik az aposztrófot az általuk kiadott shell-parancsláncokban. A `CMakeLists.txt` ezt
> ellenőrzi, és érthető hibaüzenettel áll le ahelyett, hogy később hasalna el.

### Windows

```bash
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DMASTERCLEAR_BUILD_LOADTEST=OFF
cmake --build build --config Release --target MasterClearPlugin_VST3
```

### macOS

```bash
cmake -S . -B build -G Xcode -DCMAKE_OSX_ARCHITECTURES=x86_64 -DMASTERCLEAR_BUILD_LOADTEST=OFF
cmake --build build --config Release --target MasterClearPlugin_VST3
```

A kész csomag ide kerül: `build/MasterClearPlugin_artefacts/Release/VST3/MasterClear.vst3`.

### CPU-terhelési teszt

A repóban van egy önálló konzolalkalmazás, amely a lánc blokkonkénti költségét méri:

```bash
cmake -S . -B build -DMASTERCLEAR_BUILD_LOADTEST=ON
cmake --build build --config Release --target MasterClearLoadTest
```

## Mappastruktúra

```
Source/          A plugin forrása — processzor, szerkesztő, DSP-fokozatok, megjelenés
Tests/           Önálló CPU-terhelési konzolalkalmazás
docs/            Tervezési blueprint
CMakeLists.txt   Build-definíció; rögzíti a JUCE 9.0.0-t
CHANGELOG.md     Fejlesztési előzmények
```

## Tesztelve

- **macOS** (Intel, x86_64) — FL Studio 2026
- **Windows 11 x64** — FL Studio 2026

## Állapot

0.1.0-s verzió. A főverzió `0` marad, amíg a blueprint teljesen meg nem valósul, és a plugin át nem
esik egy teljes DAW-tesztkörön; a részletek a [CHANGELOG.md](CHANGELOG.md)-ben.

## Teljesítmény

![FL Studio plugin-teljesítménymérő](docs/images/performance-monitor.png)

FL Studio 2026-ban mérve, Windows 11 x64 alatt, egy ASUS ZenBook 13-on, Intel
Core i7-1065G7 processzorral — ez egy alacsony fogyasztású, négymagos laptop-CPU,
nem munkaállomás. Mind a hét plugin egyszerre futott ugyanabban a projektben, két
gyári Image-Line pluginnal együtt, viszonyítási alapnak. A számok az FL Studio
sajátjai, *Reset on transport* bekapcsolva, hogy az egyszeri indulási tüskék
kimaradjanak.

| Plugin | CPU % | Time | Peak |
|---|---:|---:|---:|
| Gabci's AeroDynamics Pro | 17 | 251 | 353 |
| FLEX Bass *(Image-Line, viszonyítás)* | 9 | 125 | 275 |
| **Gabci's MasterClear** | **4** | **53** | **264** |
| Gabci's SmartMask Network *(1. példány)* | 3 | 43 | 554 |
| Gabci's PhaseLock Sub | 3 | 41 | 1306 |
| Emphasizer *(Image-Line, viszonyítás)* | 2 | 34 | 117 |
| Gabci's Acoustic Cloak | 2 | 36 | 191 |
| Gabci's MorphicPhaser | 2 | 27 | 152 |
| Gabci's SmartMask Network *(2. példány)* | 1 | 16 | 498 |
| Gabci's SpectralCarve Pro | 1 | 19 | 751 |

## Licenc

**GNU Affero General Public License v3.0 vagy újabb** alatt jelenik meg — lásd a [LICENSE](LICENSE)
fájlt.

Ez a választás nem önkényes. A MasterClear JUCE 9-cel készült, amely kettős licencű: AGPLv3 vagy
kereskedelmi JUCE-licenc. Az AGPLv3 ág az, ami ingyenesen engedi a forrásból épített bináris
terjesztését — cserébe minden származtatott művet ugyanezen feltételek alatt, elérhető forrással kell
kiadni.

## Attribúció

- [JUCE](https://juce.com) — © Raw Material Software Limited, itt AGPLv3 alatt használva.
- A VST® a Steinberg Media Technologies GmbH bejegyzett védjegye. A JUCE-szal szállított VST 3 SDK-t
  a Steinberg MIT licenc alatt terjeszti.

## Szerző

Tomori Gábor — *Gabci Audio*
