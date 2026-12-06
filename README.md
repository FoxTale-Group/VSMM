<h1 align="center"><b>Vintage Story Mod Manager (VSMM)</b></h1> 

<div align="center">

![Stable](https://img.shields.io/github/v/release/FoxTale-Group/VSMM?style=for-the-badge&logo=github&label=Stable&color=green)
![Pre-Release](https://img.shields.io/github/v/release/FoxTale-Group/VSMM?include_prereleases&style=for-the-badge&logo=github&label=Pre-Release&color=orange)
![Issues](https://img.shields.io/github/issues/FoxTale-Group/VSMM?style=for-the-badge&label=Issues&color=yellow)
![License](https://img.shields.io/github/license/FoxTale-Group/VSMM?style=for-the-badge&label=License&color=blue)

![Build Linux](https://img.shields.io/github/actions/workflow/status/FoxTale-Group/VSMM/build-linux.yml?branch=main&style=for-the-badge&label=Build%20%26%20Test%20Linux)
![Build Windows](https://img.shields.io/github/actions/workflow/status/FoxTale-Group/VSMM/build-windows.yml?branch=main&style=for-the-badge&label=Build%20%26%20Test%20Windows)
![CodeCov](https://img.shields.io/codecov/c/github/FoxTale-Group/VSMM?style=for-the-badge&logo=codecov&logoColor=%23F01F7A
)

</div>

---
<div align="center">
  
**A fast, lightweight desktop manager for [*Vintage Story*](https://www.vintagestory.at/) mods.**

VSMM scans your local mods folder and compares each installed mod with the official
[Vintage Story mod API](https://mods.vintagestory.at/). It shows which mods have updates,
in a custom, frameless, dark-themed UI.

</div>

> [!CAUTION]
> VSMM is in alpha until version 1.0. Until then, each minor version (for example, 0.3 to 0.4) can include breaking
> changes. If you find a bug, open a bug report (see [Reporting bugs and ideas](#reporting-bugs-and-ideas)).

## Features:

- **Automatic scans** of your local `Mods` folder
- **Update detection:** compares the installed versions with the latest release on
  [ModDB](https://mods.vintagestory.at/) with semantic versioning
- **Mod list** with icons, authors, tags and update badges
- **Mod updates:** update all mods, the selected mods or a single mod
- **Instant search, sort and filter**
- **Add mods from the GUI**
- **Custom frameless dark UI** built with Qt6

---

# Installation

> [!NOTE]
> [GitHub Actions](https://github.com/FoxTale-Group/VSMM/actions) builds every installer, package and archive from
> the tagged source in this repository, and you can read the [release workflow](.github/workflows/release.yml) and
> every build log. Releases are
> [immutable](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases).

> [!IMPORTANT]
> After the first start, open the app settings and set the path to the `VintagestoryData` folder. See
> [After Installation](#after-installation).

## Minimal Runtime Requirements

> [!NOTE]
> VSMM supports only 64-bit x86 CPUs.

### Windows:
- Windows 10 22H2, Windows 11 24H2 or newer
- Microsoft Visual C++ Redistributable 2015-2022 (x64)

### Linux:
- Ubuntu 26.04 LTS, Fedora 42 or Arch Linux
- [Qt 6.10](https://wiki.qt.io/Qt_6.10_Release) or newer, with its SQLite driver (`libqt6sql6-sqlite` on Ubuntu)
- [libzip](https://libzip.org/)

> [!IMPORTANT]
> VSMM has partial support for other Linux distributions that meet the minimal runtime requirements. On these
> distributions, more configuration steps can be necessary.
> 
> If the native packages do not work, use the AppImage.

#### AppImage:
Any Linux distribution with: 
- **glibc 2.39 or newer**
- OpenSSL 3
- A 64-bit kernel with a working X11 or Wayland session

---

## Windows

Go to the [releases page](https://github.com/FoxTale-Group/VSMM/releases/latest) and download one of the Windows
files of the latest release:
- `vintagestory-mod-manager-{version}-win64-installer.exe`: an installer made with
  [Inno Setup](https://jrsoftware.org/isinfo.php)
- `vintagestory-mod-manager-{version}-win64-portable.zip`: a portable version that needs no installation

> [!WARNING]
> When you run the installer, Windows usually shows a "Windows protected your PC" (SmartScreen) warning. This
> warning does not mean that VSMM is unsafe.
> Microsoft removes this warning only for developers who buy and register a code-signing certificate. A small
> open-source project cannot justify this cost.
> Windows shows the same warning for every unsigned installer from a small or new publisher.
>
> To continue, click **More info**, then **Run anyway**.
>
> VSMM is fully open source. To examine what you install, read the source code or build it from source (see
> [Building from source](#building-from-source)).

<details open>
<summary><h3>Installer steps:</h3></summary>

1. Download `vintagestory-mod-manager-{version}-win64-installer.exe` from the latest release.
2. Run the installer.
3. Complete the installer steps.
4. Start VSMM from the desktop shortcut, or search for it in the Start Menu.

</details>

<details open>
<summary><h3>Portable:</h3></summary>

1. Download `vintagestory-mod-manager-{version}-win64-portable.zip`.
2. Extract the archive with an archive manager, for example [7-Zip](https://www.7-zip.org/) (free and open source).
3. Go to the `/bin` directory and run `VSMM.exe`.
4. (Optional) Right-click `VSMM.exe` and select `Create desktop shortcut`.

</details>

---

## Linux

Go to the [releases page](https://github.com/FoxTale-Group/VSMM/releases/latest) and download the latest stable
package for your distribution.

> [!TIP]
> On Ubuntu-based and Fedora-based systems with GNOME or KDE Plasma, you can double-click the `.deb` or `.rpm` file.
> GNOME Software or KDE Discover then installs the package with a graphical interface.

> [!IMPORTANT]
> In the commands below, replace `{version}` with the version number.

<details>
<summary><h4>.deb package (Ubuntu based distros)</h4></summary>

```bash
# Download the .deb package from the releases page, or with curl:
curl -O https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-Linux.deb

# Install
sudo apt install ./vintagestory-mod-manager-{version}-Linux.deb
```

</details>

<details>
<summary><h4>.rpm package (Fedora based distros)</h4></summary>

```bash
# Download the .rpm package from the releases page, or with curl:
curl -O https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-Linux.rpm

# Install
sudo dnf install ./vintagestory-mod-manager-{version}-Linux.rpm
```

</details>

<details>
<summary><h4>.pkg.tar.zst package (Arch based distros)</h4></summary>

```bash
# Download the .pkg.tar.zst package from the releases page, or with curl:
curl -LO https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-1-x86_64.pkg.tar.zst

# Install
sudo pacman -U ./vintagestory-mod-manager-{version}-1-x86_64.pkg.tar.zst
```

> [!NOTE]
> The package is not signed, so pacman installs it from a downloaded file but not straight from a URL.
> For pre-releases, the file name has no hyphen before the pre-release part, for example `0.6.0alpha.1`.

</details>

---

### Other distributions

<details>
<summary><h4>TAR.GZ / TAR.XZ Archive</h4></summary>

1. Download the tar archive from the releases page, or with curl:

```bash
# tar.gz
curl -O https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-Linux.tar.gz

# tar.xz
curl -O https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-Linux.tar.xz
```
2. Extract the archive:
```bash
# tar.gz
tar -xzf vintagestory-mod-manager-{version}-Linux.tar.gz

# tar.xz
tar -xJf vintagestory-mod-manager-{version}-Linux.tar.xz
```
3. Start the app:
```bash
chmod +x vintagestory-mod-manager-{version}-Linux/usr/bin/VSMM
./vintagestory-mod-manager-{version}-Linux/usr/bin/VSMM
```

</details>

<details>
<summary><h4>AppImage</h4></summary>

```bash
# Download the AppImage from the releases page, or with curl:
curl -O https://github.com/FoxTale-Group/VSMM/releases/download/{version}/vintagestory-mod-manager-{version}-x86_64.AppImage

# Make the AppImage executable, then start it
chmod +x vintagestory-mod-manager-{version}-x86_64.AppImage
./vintagestory-mod-manager-{version}-x86_64.AppImage
```

</details>

---

## After Installation

On the first start, VSMM needs the path to the game data folder and to the game executable. With these paths, VSMM
finds your mods, reads the game version and starts the game.

1. Open the settings.

    <img src="docs/images/config1.png" alt="Vintagestory Mod Manager main window" width=500>

2. Open the "Configuration" tab. Paste the path to the `VintagestoryData` folder and the path to the game executable.
    
    <img src="docs/images/config2.png" alt="Vintagestory Mod Manager main window" width=500>

> [!TIP]
> For the Flatpak version of Vintage Story, the path can point to the shortcut or to the Flatpak executable. For a
> system-wide installation, the executable is usually
> `/var/lib/flatpak/app/at.vintagestory.VintageStory/x86_64/stable/active/export/bin/at.vintagestory.VintageStory`.
> To find the exact path, right-click the desktop entry
> `~/.local/share/applications/at.vintagestory.VintageStory.desktop` and select `Show target` or a similar option.

---

# Building from source

### Requirements:

- A compiler with C++23 support
- [CMake](https://cmake.org/) 4.2 or newer and [Ninja](https://ninja-build.org/)
- [Qt 6](https://www.qt.io/): `Core`, `Quick`, `Qml`, `Network`, `QuickControls2`, `Sql`
- [libzip](https://libzip.org/)

## On Linux:

Install the build dependencies with the package manager of your distribution.
```bash
# For Arch:
sudo pacman -S cmake ninja qt6-base qt6-declarative libzip 

# For Ubuntu:
sudo apt install cmake ninja-build qt6-{base,declarative}-dev libqt6sql6-sqlite libzip-dev

# For Fedora:
sudo dnf install cmake ninja-build libzip-devel qt6-qtbase-devel qt6-qtquickcontrols2-devel
```

#### Building

```bash
git clone https://github.com/FoxTale-Group/VSMM.git
cd VSMM
cmake -G Ninja -S . -B build-dir -DCMAKE_BUILD_TYPE=Release && cmake --build build-dir
```
> [!NOTE]
> `-DCMAKE_BUILD_TYPE=Release` gives an optimized build. `-DCMAKE_BUILD_TYPE=Debug` gives more detailed logs. Each
> build type needs its own build directory. The name `build-dir` is only an example.

## On Windows:

Install the build dependencies:
- [Visual Studio 2022 Community](https://visualstudio.microsoft.com/) (or the standalone Build Tools) with the
  **Desktop development with C++** workload
- [Qt 6.10](https://www.qt.io/download-qt-installer) with the `MSVC 2022 64-bit` component
- [CMake](https://cmake.org/download/) and [Ninja](https://github.com/ninja-build/ninja/releases). You can install
  both with this command:
```powershell
winget install Kitware.CMake Ninja-build.Ninja
```
- [vcpkg](https://github.com/microsoft/vcpkg), for `libzip`. The repository has a `vcpkg.json` manifest. When you
  configure the project for the first time, vcpkg installs `libzip` automatically. You only need vcpkg on your disk:
```powershell
git clone https://github.com/microsoft/vcpkg.git
.\vcpkg\bootstrap-vcpkg.bat
```

#### Building

Open an **x64 Native Tools Command Prompt for VS 2022** (search for it in the Start Menu). In this prompt, `cl.exe` is
on the `PATH`. Then run:

```bat
git clone https://github.com/FoxTale-Group/VSMM.git
cd VSMM

cmake -G Ninja -S . -B build-dir ^
  -DCMAKE_BUILD_TYPE=Release ^
  -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl ^
  -DCMAKE_PREFIX_PATH="C:\Qt\6.10.0\msvc2022_64" ^
  -DCMAKE_TOOLCHAIN_FILE="C:\path\to\vcpkg\scripts\buildsystems\vcpkg.cmake"

cmake --build build-dir --config Release
```

> [!NOTE]
> Set `CMAKE_PREFIX_PATH` to the location of your `6.10.0\msvc2022_64` folder from the Qt installer. Set
> `CMAKE_TOOLCHAIN_FILE` to the location of your vcpkg clone from the step above.

> [!IMPORTANT]
> On Windows, you cannot start the app directly from the build directory. `VSMM.exe` needs the Qt DLLs, and Windows
> finds them only through `PATH`. To build and run the app, use `py scripts\build.py -r` (see
> [Using the build script](#using-the-build-script)). The script sets `PATH` for you.

## Using the build script

After you install the dependencies above, `scripts/build.py` does the same steps for you on Linux and Windows. The
script needs [Python](https://www.python.org/) 3.10 or newer.

```bash
./scripts/build.py              # Release build into build/
./scripts/build.py -d -r        # Debug build into build-debug/, then run the app
./scripts/build.py -dr --no-tests  # same, but skip compiling the tests
./scripts/build.py -t           # Debug build, then run the tests
./scripts/build.py -dc          # delete build-debug/ and build it again from scratch
./scripts/build.py --rel-with-deb-info  # optimized build with debug info into build-relwithdebinfo/
```

On Windows, run the script as `py scripts\build.py`. The script loads the Visual Studio C++ environment, so any
terminal works. When the script runs the app or the tests, it adds the Qt and project DLLs to `PATH`. Give the
script the locations of vcpkg and Qt one time:

```bat
set VCPKG_ROOT=C:\path\to\vcpkg
py scripts\build.py -- -DCMAKE_PREFIX_PATH=C:\Qt\6.10.0\msvc2022_64
```

> [!NOTE]
> The script sends all arguments after `--` to the CMake configure step. CMake keeps `CMAKE_PREFIX_PATH` in the build
> directory, so later runs do not need it. For all options, run `./scripts/build.py --help`.

---

# Roadmap

The [project board](https://github.com/orgs/FoxTale-Group/projects/2/views/4) shows the full roadmap, the planned
features, ideas and bugs.

# Contributing

We welcome contributions. Read [CONTRIBUTING.md](CONTRIBUTING.md) before you start.

## Reporting bugs and ideas

To report a bug or give an idea, open a [new issue](https://github.com/FoxTale-Group/VSMM/issues/new/choose). Then
select one of these templates:

- **Bug report:** An error in VSMM. Give the steps to reproduce the bug, your operating system and the VSMM version.
- **Feature request:** An idea for a new function, or for a change to a function.
- **Feature implementation:** Only for features that the maintainers approved. This template sets the scope of the
  work.

For questions and help, use [GitHub Discussions](https://github.com/FoxTale-Group/VSMM/discussions), not issues.

# License & Acknowledgments

This project is licensed under the **GNU General Public License v3.0**. See the [LICENSE](LICENSE) file for details.

## Third-party resources

- Icons: [Material Symbols](https://fonts.google.com/icons) by Google, licensed under the [Apache License 2.0](https://www.apache.org/licenses/LICENSE-2.0)
- Fonts: 
  - [Nunito](https://fonts.google.com/specimen/Nunito) by [The Nunito Project Authors](https://github.com/googlefonts/nunito) licensed under the [SIL OPEN FONT LICENSE Version 1.1](https://openfontlicense.org/open-font-license-official-text/)
  - [Lora](https://fonts.google.com/specimen/Lora) by [The Lora Project Authors](https://github.com/cyrealtype/Lora-Cyrillic) licensed under the [SIL OPEN FONT LICENSE Version 1.1](https://openfontlicense.org/open-font-license-official-text/)
- [Apollo](https://lospec.com/palette-list/apollo) Color Palette by AdamCYounis
- [Qt](https://www.qt.io/) licensed under the GNU LGPL v3
- [libzip](https://libzip.org/) licensed under the BSD 3-Clause License
- [semver](https://github.com/Neargye/semver) licensed under the MIT License


## Artificial Intelligence Usage

AI tools (mainly Claude by Anthropic) are a regular part of our development process, but every line we ship has been read and approved by a human software engineer. **Most of our production code is written by humans. AI is a tool in our hands, not a replacement for them.**

We use AI to:
- analyze our codebase, investigate problems and look for better solutions
- suggest fixes and optimizations, and write small, clearly defined parts of the code
- speed up repetitive, time-consuming work such as documentation and tests
- draft some of our GitHub Actions workflows and non-production helper scripts
- streamline the build and packaging process for each supported operating system
- research topics and brainstorm ideas

Before merging, every commit is reviewed and approved by a human engineer (both in pull requests and locally before committing changes). During the review process, AI is sometimes used as an additional review layer. Then we examine and discuss its findings and decide whether each one fits the project and is technically possible. Any changes AI makes as a result go through review again.

AI does not replace engineering judgement, testing or responsibility for the code we ship. Used thoughtfully, however, it is a valuable software development tool that can speed up investigation and repetitive work, and help catch problems that might otherwise be missed.

## Acknowledgments

- The [Vintage Story](https://www.vintagestory.at/) team.
- [Modding](https://mods.vintagestory.at/) community
- ModDB [API](https://github.com/anegostudios/vsmoddb)
