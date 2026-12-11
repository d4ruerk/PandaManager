<!--
SPDX-License-Identifier: GPL-3.0-or-later
SPDX-FileCopyrightText: 2026 PandaManager Contributors
-->

<div align="center">
  <img src="assets/panda_icon.png" alt="PandaManager" width="128"/>
  <h1>🐼 PandaManager</h1>
  <p><strong>File manager Next-Gen Dual-Pane & Hybrid per CachyOS / KDE Plasma 6</strong></p>

  [![License: GPL v3](https://img.shields.io/badge/License-GPLv3-blue.svg)](LICENSE)
  [![C++20](https://img.shields.io/badge/C%2B%2B-20-informational)](#)
  [![Qt6](https://img.shields.io/badge/Qt-6.7-green)](#)
  [![KDE Frameworks 6](https://img.shields.io/badge/KF6-6.x-blue)](#)
  [![CRA Compliant](https://img.shields.io/badge/EU_CRA-2024%2F2847-red)](#)
  [![GDPR](https://img.shields.io/badge/GDPR-Art.25-orange)](#)
  [![Codice Privacy](https://img.shields.io/badge/D.Lgs._196%2F2003-Conforme-orange)](#)
  [![NIS2 Italia](https://img.shields.io/badge/D.Lgs._138%2F2024-NIS2-red)](#)
  [![Legge Stanca](https://img.shields.io/badge/Legge_4%2F2004-Stanca-green)](#)
  [![CAD](https://img.shields.io/badge/CAD-D.Lgs._82%2F2005-blue)](#)
  [![publiccode.yml](https://img.shields.io/badge/publiccode.yml-0.3-brightgreen)](#)
</div>

---

## Caratteristiche principali

| Feature | Dettaglio |
|---------|-----------|
| **Esplora File Minimal** | Interfaccia ispirata a Esplora File Windows 11 con barra comandi, breadcrumb, viste Dettagli/Icone e animazioni fluide |
| **Dual-Pane** | Pannello doppio (F3) con inizializzazione lazy, modello condiviso e transizione animata |
| **Liquid Glass (default ON)** | Superfici traslucide con blur KDE (`KF6::WindowSystem` su Wayland/X11) e highlight speculari Light/Dark |
| **10 Lingue Automatiche** | Rilevamento automatico della lingua di sistema: IT, EN, RU, DE, FR, ES, JA, AR (RTL), HI, ZH |
| **Cloud ibrido adattivo** | Connettori nativi `Qt6::Network` (HTTPS/WebDAV, Google Drive, MEGA, Proton Drive, OneDrive, NAS) a consumo **0% a riposo**, risveglio su richiesta e timer adattivo (base 15 min, apprendimento dopo 7 giorni per servizio) |
| **Media & File Studio** | Riproduzione video/audio nativa (`Qt6::Multimedia`), parser puro C++20 per tag ID3v2/FLAC/OGG/Opus e anteprime RAW (`NativeMediaReader`), visualizzatore testo/hex |
| **Drag & Drop bidirezionale** | Trascinamento completo file e cartelle **interno ↔ esterno** dalle viste Dettagli, Icone e dalla barra laterale / Cloud |
| **Sicurezza** | Scritture atomiche (`SafeFileOps`), verifica SHA-256/512, cancellazione sicura, audit log |
| **GDPR Art. 17** | Zero telemetria, cancellazione sicura su richiesta |
| **Accessibilità** | AT-SPI2, WCAG 2.1 AA, EN 301 549, Legge Stanca n. 4/2004 |

---

## Dipendenze

### Runtime
- Qt 6.7+ (`Qt6::Core`, `Qt6::Gui`, `Qt6::Widgets`, `Qt6::Network`, `Qt6::Multimedia`, `Qt6::MultimediaWidgets`)

### Opzionali
- `KF6::WindowSystem` — effetto sfocatura nativa Liquid Glass su KDE Plasma Wayland/X11

### Build
- CMake ≥ 3.24
- GCC ≥ 13 o Clang ≥ 17
- Ninja (raccomandato)

---

## Installazione

### Arch Linux / CachyOS (nativo)

```bash
git clone https://github.com/d4ruerk/PandaManager
cd pandamanager
makepkg -si
```

### Flatpak

```bash
flatpak install flathub org.cachyos.PandaManager
```

### Build manuale

```bash
git clone https://github.com/d4ruerk/PandaManager
cd pandamanager
cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build --parallel
sudo cmake --install build
```

#### Build con sanitizers (sviluppo)

```bash
cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DENABLE_SANITIZERS=ON
cmake --build build --parallel
```

---

## Esecuzione test

```bash
cd build
ctest --output-on-failure -j$(nproc)
```

### Coverage report

```bash
cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Debug \
  -DENABLE_COVERAGE=ON
cmake --build build
ctest --test-dir build
lcov --capture --directory build -o coverage.info
genhtml coverage.info -o coverage_html
```

---

## Struttura del progetto

```
PandaManager/
├── src/                    # Sorgenti C++
├── include/                # Header pubblici
├── tests/                  # Suite QtTest / CTest
├── assets/                 # Icone, QRC, AppStream metainfo
├── flatpak/                # Manifest Flatpak
├── scripts/                # Firma GPG release
├── .github/workflows/      # CI/CD GitHub Actions
├── CMakeLists.txt
├── PKGBUILD                # Arch/CachyOS
└── pandamanager.spdx.json  # SBOM SPDX
```

---

## Conformità alle leggi italiane

| Norma | Descrizione | Stato |
|-------|-------------|-------|
| **D.Lgs. 196/2003** (Codice Privacy) | Codice in materia di protezione dei dati personali, come modificato dal D.Lgs. 101/2018 | ✅ Conforme |
| **D.Lgs. 138/2024** (NIS2 italiana) | Recepimento Direttiva NIS2 2022/2555 — notifica incidenti al CSIRT Italia e ACN | ✅ Conforme |
| **Legge n. 4/2004** (Legge Stanca) | Accessibilità strumenti informatici, modificata da L. 69/2019 e D.Lgs. 106/2018 | ✅ Conforme |
| **D.Lgs. 82/2005** (CAD) | Codice dell'Amministrazione Digitale, artt. 7, 53 (accessibilità) e 69 (riuso software open-source) | ✅ Conforme |
| **Legge n. 633/1941** | Protezione del diritto d'autore sul software (mod. D.Lgs. 518/1992) tramite licenza GPL v3.0 | ✅ Conforme |
| **publiccode.yml** (AgID) | Standard Developers Italia per il riuso del software pubblico | ✅ Presente |
| **Garante Privacy** | Autorità di controllo italiana ex Art. 77 GDPR / Art. 141 Codice Privacy | ✅ Indicato in PRIVACY.md |
| **AgID** | Procedura di reclamo accessibilità (Legge Stanca art. 3-quinquies) | ✅ Indicato in ACCESSIBILITY.md |

Vedi [PRIVACY.md](PRIVACY.md), [SECURITY.md](SECURITY.md) e [ACCESSIBILITY.md](ACCESSIBILITY.md) per i dettagli.

---

## Sicurezza

Per segnalare vulnerabilità, consultare [SECURITY.md](SECURITY.md).  
Il progetto aderisce al **Cyber Resilience Act (EU 2024/2847)**, al **D.Lgs. 138/2024 (NIS2 italiana)**
e mantiene una SBOM SPDX aggiornata.

---

## Licenza

Distribuito sotto licenza [GNU General Public License v3.0 (`GPL-3.0-or-later`)](LICENSE).  
Conforme agli standard **GitHub Open Source**, **REUSE/SPDX**, alla normativa **UE** (GDPR 2016/679, CRA 2024/2847, NIS2 2022/2555, EN 301 549) e **italiana** (D.Lgs. 196/2003, D.Lgs. 101/2018, D.Lgs. 138/2024, Legge 4/2004, D.Lgs. 82/2005, Legge 633/1941).
