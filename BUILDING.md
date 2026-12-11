# Building PandaManager — Cross-platform guide

PandaManager v1.0.0 compiles on **Linux** (CachyOS, Arch, Ubuntu, Fedora, openSUSE),
**macOS** (13 Ventura+, Apple Silicon & Intel), and **Windows** (10/11, MSVC 2022).

---

## Dependencies

| Library | Linux | macOS | Windows |
|---------|-------|-------|---------|
| Qt ≥ 6.6 (Base, Network, Multimedia) | distro pkg (`qt6-base`, `qt6-multimedia`) | `brew install qt@6` | aqtinstall |
| `KF6::WindowSystem` (optional) | distro pkg (`kwindowsystem`) | optional | optional |
| CMake ≥ 3.24 | ✓ | ✓ | ✓ |

Media metadata parsing (ID3v2, FLAC, OGG/Opus, RAW embedded JPEG), video/audio playback (`Qt6::Multimedia`),
and zero-idle adaptive cloud connections (`Qt6::Network`) are implemented natively without `FFmpeg`, `LibRaw`, `TagLib`, or `rclone`.

---

## Linux (CachyOS / Arch)

```bash
# CachyOS / Arch
sudo pacman -S qt6-base qt6-multimedia cmake ninja kwindowsystem

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
sudo cmake --install build
```

### Ubuntu 24.04
```bash
sudo apt install qt6-base-dev qt6-multimedia-dev libkf6windowsystem-dev cmake ninja-build

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### Fedora 40+
```bash
sudo dnf install qt6-qtbase-devel qt6-qtmultimedia-devel kf6-kwindowsystem-devel cmake ninja-build

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

### openSUSE Tumbleweed
```bash
sudo zypper install qt6-base-devel qt6-qtmultimedia-devel kf6-kwindowsystem-devel cmake ninja

cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j$(nproc)
```

---

## macOS (13 Ventura+)

```bash
brew install qt@6 cmake ninja

export PATH="$(brew --prefix qt@6)/bin:$PATH"

cmake -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$(brew --prefix qt@6)"
cmake --build build -j$(sysctl -n hw.logicalcpu)

# Optional: create .app bundle + .dmg
macdeployqt build/pandamanager.app -dmg
```

---

## Windows (10 / 11, MSVC 2022)

```powershell
# 1. Install Qt6 via aqtinstall
pip install aqtinstall
aqt install-qt windows desktop 6.7.0 win64_msvc2019_64 -m qtmultimedia

# 2. Install FFmpeg/libraw/taglib via vcpkg
git clone https://github.com/microsoft/vcpkg
.\vcpkg\bootstrap-vcpkg.bat
.\vcpkg\vcpkg install ffmpeg libraw taglib --triplet x64-windows

# 3. Configure & build
cmake -B build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_TOOLCHAIN_FILE="vcpkg/scripts/buildsystems/vcpkg.cmake" `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.7.0/msvc2019_64"
cmake --build build --config Release -j $env:NUMBER_OF_PROCESSORS

# 4. Deploy Qt DLLs
windeployqt build\Release\pandamanager.exe --release
```

**Windows-specific backends:**
- Secrets → Windows Credential Store (`wincred.h`)
- Devices → WMI Win32_DiskDrive (`wbemuuid`)
- Privileged ops → `ShellExecuteEx` with "runas" verb / SDelete for secure delete
- Cloud sync → rclone launched as a child process

---

## Feature matrix

| Feature | Linux + KF6 | Linux (no KF6) | macOS | Windows |
|---------|-------------|----------------|-------|---------|
| File manager UI | ✅ | ✅ | ✅ | ✅ |
| Media preview | ✅ | ✅ | ✅ | ✅ |
| Cloud sync (rclone) | ✅ D-Bus | ✅ process | ✅ process | ✅ process |
| Secret storage | ✅ KWallet | ⚠️ no backend | ✅ Keychain | ✅ WinCred |
| Device watcher | ✅ UDisks2+Solid | ⚠️ stub | ✅ DiskArbitration | ✅ WMI |
| Privileged ops | ✅ Polkit/D-Bus | ⚠️ stub | ✅ diskutil | ⚠️ partial |
| seccomp sandbox | ✅ | ✅ | ❌ (no-op) | ❌ (no-op) |
| Flatpak | ✅ | ✅ | ❌ | ❌ |

---

## Automated Rust Build & Flatpak Architecture (`panda-build`)

PandaManager includes a zero-dependency Rust build orchestrator (`tools/panda-build`):

```bash
# Configure & build Release (Linux, macOS, Windows)
cargo run --release --manifest-path tools/panda-build/Cargo.toml -- build

# Run CTest suite
cargo run --release --manifest-path tools/panda-build/Cargo.toml -- test

# Build & package single-file .flatpak bundle (Linux)
./scripts/build-flatpak.sh PandaManager-1.0.0.flatpak
```
