<div align="center">

# GelliumDE

**Translucent, animated X11 desktop environment written in C11.**

A native EWMH/ICCCM window manager and built-in compositor paired with a glassmorphic desktop shell, a custom 2D SDF renderer, the Corban UI toolkit, standalone system apps, and an adaptive mobile shell.

[![Language: C11](https://img.shields.io/badge/Language-C11-3b82f6?style=for-the-badge)](#architecture)
[![Display: X11](https://img.shields.io/badge/Display-X11%20%2F%20XRandR-6366f1?style=for-the-badge)](#architecture)
[![Render: Vulkan%20%7C%20GLX%20%7C%20SHM](https://img.shields.io/badge/Render-Vulkan%20%7C%20GLX%20%7C%20MIT--SHM-8b5cf6?style=for-the-badge)](#rendering--compositor)
[![License: BSD--3--Clause](https://img.shields.io/badge/License-BSD--3--Clause-10b981?style=for-the-badge)](LICENSE)

[Overview](#screenshots) • [Architecture](#architecture) • [Applications](#standalone-applications--portal) • [Build & Install](#build--install) • [Controls & Shortcuts](#keybindings--cli) • [Tests](#tests) • [Localization](#localization-corban-i18n)

</div>

---

## Screenshots

<table>
  <tr>
    <td width="50%" align="center">
      <img src="README_res/desktop-dark.png" alt="GelliumDE Dark Theme Desktop" />
      <br />
      <sub><strong>Desktop (Dark)</strong> - Top bar, floating dock with pill blur, and <code>gellium-settings</code></sub>
    </td>
    <td width="50%" align="center">
      <img src="README_res/desktop-light.png" alt="GelliumDE Light Theme Desktop" />
      <br />
      <sub><strong>Desktop (Light)</strong> - Live theme switching across shell, WM frames, and apps</sub>
    </td>
  </tr>
  <tr>
    <td width="50%" align="center">
      <img src="README_res/control-center.png" alt="GelliumDE Control Center" />
      <br />
      <sub><strong>Control Center</strong> - Volume, network, theme, dock auto-hide, motion, and power</sub>
    </td>
    <td width="50%" align="center">
      <img src="README_res/locator.png" alt="GelliumDE Locator Application Grid" />
      <br />
      <sub><strong>Locator</strong> - Full-screen searchable application grid (<code>gellium-locator</code>)</sub>
    </td>
  </tr>
  <tr>
    <td width="68%" align="center">
      <img src="README_res/canopener.png" alt="GelliumDE CanOpener File Dialog" />
      <br />
      <sub><strong>CanOpener</strong> - Native file open, save, and directory chooser (<code>gellium-canopener</code>)</sub>
    </td>
    <td width="32%" align="center">
      <img src="README_res/mobile-urenium.png" alt="GelliumDE Mobile Urenium Home" width="240" />
      <br />
      <sub><strong>Mobile Mode</strong> - Adaptive shell &amp; <code>gellium-urenium</code> grid (390&times;844)</sub>
    </td>
  </tr>
</table>

---

## Architecture

```mermaid
flowchart LR
    CTL["gellium-ctl\n(UNIX Socket CLI)"] -->|IPC| SHELL["gellium-shell\n(src/de/)"]
    SHELL <-->|EWMH / Atoms / Signals| WM["gellium-wm\n(src/wm/)"]
    WM --> COMP["Built-in Compositor\nVulkan / GLX / MIT-SHM"]
    SHELL --> APPS["Standalone Apps\nSettings · Locator · CanOpener · Urenium"]
    PORTAL["gellium-portal\n(XDG Desktop Portal)"] --> APPS
    SHELL & WM & APPS --> CORBAN["Corban UI Toolkit\n(src/corban/)"]
    CORBAN --> RENDER["2D SDF Renderer\nVulkan 1.1 / MIT-SHM\n(src/core/renderer/)"]
```

### Core Components

| Component | Binary / Target | Location | Responsibilities |
| :--- | :--- | :--- | :--- |
| **Window Manager & Compositor** | `gellium-wm` | [`src/wm/`](src/wm/) | EWMH/ICCCM reparenting floating WM, theme-synced titlebars, `_MOTIF_WM_HINTS` CSD detection, 8-way edge/corner resizing, live snap preview overlay, asymmetric multi-monitor struts, cross-monitor maximized/fullscreen adaptation, `SIGHUP` in-place restart, and `SIGUSR2` config reload. |
| **Desktop Shell** | `gellium-shell` | [`src/de/`](src/de/) | Top bar (`veilBar`), floating dock (`veilDock`), quick search (`veilLauncher`), control center (`veilControl`), D-Bus `org.freedesktop.Notifications` daemon (`veilNotify`), OSD (`veilOsd`), `Alt+Tab` live-thumbnail switcher (`veilSwitcher`), compositor perf HUD (`veilPerfHud`), boot splash (`veilBoot`), and adaptive mobile home (`veilMobileHome`). |
| **2D SDF Renderer** | `corban_renderer` | [`src/core/renderer/`](src/core/renderer/) | Custom signed-distance-field 2D renderer with **Vulkan 1.1** (GLSL-to-SPIR-V via `glslc`, prioritizing Discrete then Integrated GPUs while skipping software rasterizers) and **MIT-SHM Software** fallback, FreeType + Fontconfig glyph atlas, and `libpng`/`libjpeg` image loading. |
| **Corban UI Toolkit** | `corban`, `corban_x11` | [`src/corban/`](src/corban/) | Shared primitives, vector & flag icons, buttons, toggles, sliders, segmented controls, dropdowns, `VeilInput` (UTF-8 & clipboard), and TOML-based `corbanI18n` localization. |
| **CLI Control** | `gellium-ctl` | [`src/ctl/`](src/ctl/) | UNIX domain socket client for shell overlays, theme toggling, live inspection, session reload/restart, and window snapping/nudging. |

### Rendering & Compositor

The compositor ([`src/wm/comp/`](src/wm/comp/), shaders in [`src/wm/comp/shaders/`](src/wm/comp/shaders/)) supports **GLX**, **Vulkan**, and **MIT-SHM Software** backends with:

- Dual-Kawase background blur (including `_GELLIUM_BLUR_RECT` rounded pill blur for the floating dock)
- SDF rounded corners and drop shadows
- Fullscreen unredirection for zero-overhead full-screen applications

### Standalone Applications & Portal

- **`gellium-settings`** ([`src/apps/Settings/`](src/apps/Settings/)): Live configuration for Appearance, Dock & Windows, Displays & Top Bar (interactive 2D pan/zoom monitor canvas, mode/refresh dropdowns, rotation, primary toggle, `xrandr` apply + `displays.sh` persistence), Keyboard & Shortcuts, Power, Wallpaper, Language, and About (build metadata and embedded third-party licenses).
- **`gellium-locator`** ([`src/apps/Locator/`](src/apps/Locator/)): Full-screen, monitor-scoped searchable application grid.
- **`gellium-canopener`** ([`src/apps/CanOpener/`](src/apps/CanOpener/)): Native file open, save, and directory chooser dialog.
- **`gellium-urenium`** ([`src/apps/Urenium/`](src/apps/Urenium/)): Paginated touch/mobile home screen launcher with clock/date header and customizable app grid, automatically activated on displays with logical width between `220px` and `599px`.
- **`gellium-portal`** ([`src/de/services/portal/`](src/de/services/portal/)): `xdg-desktop-portal` backend (`org.freedesktop.impl.portal.desktop.gellium`) implementing `Settings` (dark/light appearance and accent color) and `FileChooser` (backed by `gellium-canopener`).

---

## Build & Install

### Quick Install

```bash
./scripts/install.sh
```

The installer checks/installs dependencies across supported distributions (`apt`, `dnf`, `pacman`, `zypper`, `apk`, `pkg`), compiles with CMake + Ninja, and installs binaries and session files.

<details>
<summary><strong>Dependencies by Distribution</strong></summary>

#### Arch Linux (`pacman`)

```bash
sudo pacman -S --needed \
  base-devel cmake ninja pkgconf shaderc \
  libx11 libxext libxrandr libxrender libxfixes libxcomposite libxdamage libxcb \
  vulkan-headers libglvnd freetype2 fontconfig libpng libjpeg-turbo dbus
```

#### Debian / Ubuntu (`apt`)

```bash
sudo apt install \
  build-essential cmake ninja-build pkg-config glslc \
  libx11-dev libxext-dev libxrandr-dev libxrender-dev libxfixes-dev \
  libxcomposite-dev libxdamage-dev libx11-xcb-dev libxcb1-dev libxcb-dri3-dev \
  libvulkan-dev libgl-dev libfreetype-dev libfontconfig1-dev libpng-dev libjpeg-dev libdbus-1-dev
```

#### Fedora / RHEL (`dnf`)

```bash
sudo dnf install \
  gcc cmake ninja-build pkgconf-pkg-config shaderc \
  libX11-devel libXext-devel libXrandr-devel libXrender-devel libXfixes-devel \
  libXcomposite-devel libXdamage-devel libx11-xcb-devel libxcb-devel \
  vulkan-headers mesa-libGL-devel freetype-devel fontconfig-devel libpng-devel libjpeg-turbo-devel dbus-devel
```

#### Optional Runtime & Test Tools

- `resvg` — optional CLI rasterizer for SVG application icons
- `xorg-server-xephyr`, `xorg-server-xvfb`, `xorg-xrandr`, `libxtst`, `python-pillow` — test-only tools for the nested `wm_xephyr_integration` and `GelliumMobile` suites (see [Test prerequisites](#test-prerequisites)); `scripts/install.sh` does not install these

</details>

### Manual CMake Build

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

Optional size-optimization flags in [`CMakeLists.txt`](CMakeLists.txt):
- `-DGELLIUM_SIZE_OPT=ON` - enables `-Os`, LTO, `--gc-sections`, `--as-needed`, and stripping
- `-DGELLIUM_NO_UNWIND=ON` - omits unwind tables for smaller binaries

Start a session via `~/.xinitrc` or a display manager using [`scripts/start-gellium.sh`](scripts/start-gellium.sh) and [`data/xsessions/gellium.desktop`](data/xsessions/gellium.desktop).

---

## Keybindings & CLI

Keybindings can be customized in **Settings -> Keyboard & Shortcuts** or `~/.config/gellium/settings.conf`.

| Shortcut | Action |
| :--- | :--- |
| `Alt+Space` | Toggle Quick Search (`launcher`) |
| `Alt+F2` | Open Run / Hot-Reload modal (`run`) |
| `Super+Shift+R` | Hot-reload WM and Shell in place (`restart`) |
| `Super+C` | Toggle Control Center (`control`) |
| `Super+,` | Open Settings (`settings`) |
| `Super+Enter` | Launch `$TERMINAL` |
| `Super+Left` / `Right` / `Up` / `Down` | Snap Left / Snap Right / Maximize / Restore or Minimize |
| `Super+Ctrl+Left` / `Right` / `Down` / `Up` | Snap to quarter zones |
| `Super+Shift+Left` / `Super+Shift+Right` | Move active window to previous / next display |
| `Super+Shift+C` | Center active window on current display |
| `Super+Alt+Arrows` | Nudge active window |
| `Alt+Tab` / `Alt+Shift+Tab` | Switch windows |
| `Alt+F10` / `Alt+F11` / `Super+F11` | Toggle maximize / fullscreen |
| `Super+Q` / `Alt+F4` | Close active window |

<details>
<summary><strong><code>gellium-ctl</code> Command Reference</strong></summary>

```text
Inspection:
  status           Show theme, displays, windows, and PIDs
  monitors         List detected XRandR displays
  windows          List managed windows

Shell & UI:
  launcher         Toggle Quick Search
  locator          Toggle Locator app grid
  run              Toggle Run / Hot-Reload modal
  control          Toggle Control Center
  settings         Open Settings window
  bootscreen       Show 5s boot screen animation
  perf             Toggle compositor performance HUD
  switcher-next    Open / advance Alt+Tab window switcher
  switcher-prev    Open / step backward in window switcher
  switcher-close   Close window switcher
  theme-toggle     Switch between Dark and Light theme

Session:
  reload           Reload config, apps, wallpaper, and theme
  restart          Hot-reload WM and Shell in place
  resume-refresh   Re-apply displays, keyboard, and compositor
  quit             Stop gellium-shell

Window Management:
  snap-left | snap-right | snap-max | snap-toggle-max | snap-down
  snap-tl | snap-tr | snap-bl | snap-br | snap-center
  move-mon-prev | move-mon-next
  nudge-left | nudge-right | nudge-up | nudge-down
```

</details>

---

## Tests

Run all unit tests and integration suites:

```bash
ctest --test-dir build --output-on-failure
```

Integration tests pick free X display numbers dynamically (`-displayfd`), so the suite is safe to run in parallel:

```bash
ctest --test-dir build -j4 --output-on-failure
```

### Test prerequisites

Unit tests (`wm_layout`, `config_tokens_anim`, `display_layout`, `renderer`, `ui_module`, `i18n_fallback`, `tray_monochrome`, `compositor`, `snap_preview`, `canopener_core`, `file_manager_core`) need only the build dependencies above plus `python3`/`ctest`. The integration suites need extra host tools:

| Tool | Needed for | If missing |
| :--- | :--- | :--- |
| `Xephyr` binary | `wm_xephyr_integration`, `GelliumMobile` | Tests print `SKIP` and pass |
| `Xvfb` binary | Same (recommended) | Xephyr instead attaches to your current `DISPLAY`, so test windows appear on your real monitors; install it for headless/CI runs |
| `xrandr` binary | `wm_xephyr_integration` (monitor layout setup) | Test fails |
| `python3-pillow` (`PIL` module) | `wm_xephyr_integration` (screenshots) | Test fails on import |
| `python3` | All integration tests | Tests cannot start |
| `dbus-run-session` + `gdbus` | `portal_settings`, `portal_file_chooser` | Tests are not registered by CMake at all |

Install the test tools on Arch Linux:

```bash
sudo pacman -S --needed \
  xorg-server-xephyr xorg-server-xvfb xorg-xrandr \
  python-pillow libxtst glib2 dbus
```

On Debian/Ubuntu:

```bash
sudo apt install \
  xserver-xephyr xvfb x11-xserver-utils \
  python3-pil libxtst6 libglib2.0-bin dbus
```

On other distributions, install the equivalents providing the `Xephyr`, `Xvfb`, `xrandr`, `gdbus`, and `dbus-run-session` binaries plus the Python `PIL` module.

Launch interactive nested Xephyr sessions:

```bash
./scripts/test-xephyr.sh   # Dual-monitor desktop session
./scripts/run-mobile.sh    # 390x844 mobile UI session
```

<details>
<summary><strong>Test Targets (<code>tests/CMakeLists.txt</code>)</strong></summary>

| Target | Scope |
| :--- | :--- |
| `wm_layout` | Monitor point lookup, workarea strut calculation, snap geometry, cross-monitor moves, size hint clamping |
| `config_tokens_anim` | Config serialization/parsing, theme tokens, spring animations |
| `display_layout` | RandR resolution/refresh filtering, mode selection, monitor snapping and normalization |
| `renderer` | SDF canvas commands, Vulkan/Software renderer targets |
| `ui_module` | Dropdown selection/clamping, `VeilInput` UTF-8 editing, selection, word navigation |
| `i18n_fallback` | TOML catalog loading and English/fallback resolution |
| `tray_monochrome` | Monochrome system tray icon normalization |
| `compositor` | Compositor animations plus live `Vulkan`, `GLX`, and `Software` resize/render smoke tests |
| `snap_preview` | Window snap preview overlay geometry and rendering |
| `canopener_core` | File chooser path handling, filtering, and URI formatting |
| `wm_xephyr_integration` | End-to-end nested Xephyr session testing `gellium-wm` + `gellium-shell`, struts, SSD/CSD frames, 8-way resize, fullscreen/cross-monitor moves, live theme reload, monitor rearrangement, and `gellium-ctl restart` |
| `GelliumMobile` | End-to-end nested Xephyr mobile viewport session (`gellium-shell` + `gellium-urenium`) |
| `portal_settings` | D-Bus `org.freedesktop.impl.portal.Settings` integration test (enabled when `dbus-run-session` and `gdbus` are present) |
| `portal_file_chooser` | D-Bus `org.freedesktop.impl.portal.FileChooser` integration test (enabled when `dbus-run-session` and `gdbus` are present) |

</details>

---

## Localization (Corban i18n)

Corban loads UTF-8 TOML catalogs from [`data/language/`](data/language/) (installed to `${CMAKE_INSTALL_DATADIR}/gellium/language`). Catalogs support **English**, **Ukrainian**, and **Belarusian**, selectable in **Settings -> Language**.

Translation keys are table-qualified (for example, `[common] cancel = "Cancel"` is queried as `common.cancel`). Missing entries fall back to the English catalog and then to the supplied fallback text:

```c
CorbanI18n *translations = corbanI18nCreate();
if (translations == NULL || !corbanI18nLoad(translations, languagePath, englishPath))
{
	corbanI18nDestroy(translations);
	return false;
}
const char *cancelLabel = corbanI18nGet(translations, "common.cancel", "Cancel");
```

Use `corbanI18nSetCurrent` to translate static UI labels passed through Corban's text drawing and measurement functions, and use the `Plain` text functions for user-provided or external strings (such as window titles and application names) that must remain untranslated.

---

## License

GelliumDE's source code and shaders are licensed under the **BSD 3-Clause License** - see [LICENSE](LICENSE).

Linked system libraries use permissive licenses or permissive choices under dual licensing (`MIT`, `X11`, `HPND`, `Apache-2.0`, `BSD-3-Clause`, `libpng-2.0`, `FTL`, and `AFL-2.1`). Their license texts are tracked in [`LICENSES/`](LICENSES/) and embedded into the Settings **About** page at build time from [`LICENSES/manifest.txt`](LICENSES/manifest.txt).
