# GelliumDE

Translucent, animated X11 desktop environment written in C11. It pairs a native EWMH/ICCCM window manager and built-in compositor (`gellium-wm`) with a native desktop shell (`gellium-shell`), a reusable UI toolkit (`src/core/ui/`), and a custom 2D SDF renderer (`src/core/renderer/`).

Licensed under the [BSD 3-Clause License](LICENSE).

---

## Architecture

- **Window Manager & Built-in Compositor (`gellium-wm`, `src/wm/`)**
  - EWMH/ICCCM reparenting floating window manager with theme-synced titlebars, `_MOTIF_WM_HINTS` CSD detection, 8-way edge/corner resizing, live snap preview overlay, asymmetric multi-monitor struts, cross-monitor maximized/fullscreen adaptation, and `SIGHUP` in-place restart / `SIGUSR2` config reload.
  - Built-in compositor (`src/wm/comp/`, shaders in `src/wm/comp/shaders/`) with **GLX**, **Vulkan**, and **MIT-SHM Software** backends, Dual-Kawase background blur (including `_GELLIUM_BLUR_RECT` rounded pill blur for the dock), rounded corners, SDF shadows, and fullscreen unredirection.
- **2D Renderer (`src/core/renderer/`, shaders in `src/core/renderer/shaders/`)**
  - Custom SDF 2D renderer with **Vulkan 1.1** (GLSL-to-SPIR-V shaders compiled via `glslc`, prioritizing Discrete then Integrated GPUs while skipping software rasterizers) and **MIT-SHM Software** fallback.
  - FreeType + Fontconfig glyph atlas and `libpng`/`libjpeg` image loading.
- **Reusable UI Module (`src/core/ui/`)**
  - Shared primitives, vector icons, buttons, toggles, sliders, segmented controls, scrollbars, dropdown menus, and a UTF-8/clipboard-capable `VeilInput` text input bar reused across both `gellium-shell` and `gellium-wm`.
- **Desktop Shell (`gellium-shell`, `src/shell/components/`, `src/shell/services/`)**
  - **Top Bar (`veilBar`)**: Active application title, clock, launcher trigger, XKB layout indicator/switcher, network/volume/battery controls, tray host, and Control Center trigger (`All Monitors`, `Primary Only`, or `Active Monitor`).
  - **Floating Dock (`veilDock`)**: Pinned and running applications with spring magnification, launch bounce, running/active indicators, tooltips, auto-hide/intelligent hide, multi-monitor placement, and per-pill blurred glass background.
  - **Launcher (`veilLauncher`) & Run Modal**: `Alt+Space` application search and `Alt+F2` command runner.
  - **Control Center (`veilControl`)**: Quick toggles for Dark/Light theme, Reduced Motion, Dock visibility, volume slider, network toggle, and power actions.
  - **Settings (`veilSettings`)**: Live configuration for Appearance, Dock, Displays & Top Bar (interactive 2D pan/zoom monitor canvas, resolution and refresh rate dropdowns, rotation, primary selection, `xrandr` apply + `displays.sh` persistence), Shortcuts, Power, Wallpaper, and About (build metadata with embedded project and third-party license texts).
  - **Notifications (`veilNotify`), OSD (`veilOsd`), Window Switcher (`veilSwitcher`), Perf HUD (`veilPerfHud`)**: D-Bus `org.freedesktop.Notifications` daemon, volume/brightness/layout OSD, `Alt+Tab` window switcher with live thumbnails, and compositor frame-time overlay.
- **CLI Control (`gellium-ctl`, `src/ctl/ctl.c`)**
  - Talks to `gellium-shell` over its UNIX domain socket (`status`, `reload`, `restart`, `resume-refresh`, `launcher`, `run`, `control`, `settings`, `perf`, `switcher-next`, `switcher-prev`, `switcher-close`, `theme-toggle`, window snap/nudge/monitor commands, `quit`).

---

## Dependencies

### Build & Runtime Packages (Arch Linux / `pacman`)

```bash
sudo pacman -S \
  vulkan-headers vulkan-icd-loader shaderc mesa \
  freetype2 fontconfig libpng libjpeg-turbo dbus \
  libx11 libxext libxrandr libxfixes libxrender libxcomposite libxdamage libxcb \
  cmake ninja
```

### Optional Runtime & Test Tools

- `resvg` — optional CLI rasterizer for SVG application/desktop icons (`execl("/usr/bin/resvg", ...)`).
- `xorg-server-xephyr` + `python-pillow` — required to run the nested multi-monitor `wm_xephyr_integration` test suite.

---

## Build & Install

```bash
./scripts/install.sh
```

Or build manually with CMake + Ninja:

```bash
cmake -S . -B build -G Ninja
cmake --build build
```

To register an Xsession entry for display managers:

```bash
sudo install -m 0755 build/gellium-wm /usr/local/bin/gellium-wm
sudo install -m 0755 build/gellium-shell /usr/local/bin/gellium-shell
sudo install -m 0755 build/gellium-ctl /usr/local/bin/gellium-ctl
sudo install -m 0755 scripts/start-gellium.sh /usr/local/bin/start-gellium.sh
sudo install -m 0644 data/xsessions/gellium.desktop /usr/share/xsessions/gellium.desktop
```

Start a session via `~/.xinitrc` or display manager using `start-gellium.sh`.

---

## Tests

Run all unit tests and the Xephyr multi-monitor integration suite:

```bash
ctest --test-dir build --output-on-failure
```

Test targets:
1. `wm_layout` — monitor point lookup, workarea strut calculation, snap geometry, cross-monitor moves, size hint clamping
2. `config_tokens_anim` — config serialization/parsing, theme tokens, spring animations
3. `display_layout` — RandR resolution/refresh filtering, mode selection, monitor snapping and normalization
4. `renderer` — SDF canvas commands, Vulkan/Software renderer targets
5. `ui_module` — dropdown selection/clamping, `VeilInput` UTF-8 editing, selection, word navigation
6. `compositor` — compositor animations plus live `Vulkan`, `GLX`, and `Software` resize/render smoke tests
7. `wm_xephyr_integration` — end-to-end nested Xephyr session testing `gellium-wm` + `gellium-shell`, struts, SSD/CSD frames, 8-way resize, fullscreen/cross-monitor moves, live theme reload, monitor rearrangement, and `gellium-ctl restart`

To launch an interactive nested Xephyr test session:

```bash
./scripts/test-xephyr.sh
```

---

## Default Keybindings

Keybindings can be customized in **Settings -> Shortcuts** (or `~/.config/gellium/settings.conf`).

- `Alt+Space`: Toggle Quick Search (`launcher`)
- `Alt+F2`: Open Run dialog (`run`)
- `Super+Shift+R`: Hot-reload WM and Shell in place (`restart`)
- `Super+C`: Toggle Control Center (`control`)
- `Super+,`: Open Settings (`settings`)
- `Super+Enter`: Launch `$TERMINAL`
- `Super+Left` / `Super+Right` / `Super+Up` / `Super+Down`: Snap Left / Snap Right / Maximize / Restore or Minimize
- `Super+Shift+Left` / `Super+Shift+Right`: Move active window to previous / next display
- `Super+Shift+C`: Center active window on current display
- `Super+Ctrl+Left` / `Right` / `Down` / `Up`: Snap to quarter zones
- `Super+Alt+Arrows`: Nudge active window
- `Alt+Tab` / `Alt+Shift+Tab`: Switch windows
- `Super+Q` / `Alt+F4`: Close active window
- `Alt+F10` / `Alt+F11` / `Super+F11`: Toggle maximize / fullscreen

---

## License

GelliumDE's source code and shaders are licensed under the **BSD 3-Clause License** — see [LICENSE](LICENSE).

Linked system libraries use permissive licenses or permissive choices under dual licensing (`MIT`, `X11`, `HPND`, `Apache-2.0`, `BSD-3-Clause`, `libpng-2.0`, `FTL` for FreeType2, and `AFL-2.1` for D-Bus). Their license texts are tracked in `LICENSES/` and embedded into the Settings About page at build time from `LICENSES/manifest.txt`.
# Corban translations

Corban loads UTF-8 TOML catalogs with string values and tables. Translation keys are table-qualified, so `[common] cancel = "Cancel"` is read as `common.cancel`. Load the selected catalog and the English fallback, then request strings with `corbanI18nGet`. Missing translations resolve to the English value and then to the supplied fallback text (or the key when no fallback text is supplied). Set the active catalog with `corbanI18nSetCurrent` to translate static strings passed through Corban's text drawing and measurement functions; source strings are catalog keys in `[strings]`. Use the `Plain` text functions for user-provided or external text that must remain unchanged.

```c
CorbanI18n *translations = corbanI18nCreate();
if (translations == NULL || !corbanI18nLoad(translations, languagePath, englishPath))
{
	corbanI18nDestroy(translations);
	return false;
}
const char *cancelLabel = corbanI18nGet(translations, "common.cancel", "Cancel");
```

Catalogs are in `data/language` and install to `${CMAKE_INSTALL_DATADIR}/gellium/language`. The loader accepts basic TOML tables and quoted strings, including escaped quotes, backslashes, tabs, and newlines.

Settings includes a Language page for English, Ukrainian, and Belarusian. The choice is saved in the user configuration and loaded with the English catalog as fallback. Catalog entries cover the static labels and descriptions rendered by the desktop shell and Settings; dynamic values such as application names and window titles remain unchanged.
