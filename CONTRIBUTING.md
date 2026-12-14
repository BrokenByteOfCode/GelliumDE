# Contributing to GelliumDE

Welcome! GelliumDE is a lightweight C11 desktop environment for X11 licensed under the BSD 3-Clause License. Whether you want to fix a bug, add a translation, test on a different Linux distribution, or build a new feature, we are glad to have you here.

## Ways to Contribute

You do not need to be a C or X11 expert to help out:

- **Translations:** Add or improve UI strings in `data/language/*.toml` (great first contribution).
- **Testing & Bug Reports:** Try GelliumDE on different distributions, init systems, audio/network backends, or multi-monitor setups and report what breaks.
- **Documentation:** Improve setup instructions, distro notes, or troubleshooting tips in `README.md` and `CONTRIBUTING.md`.
- **Code:** Fix bugs or build features in the window manager, compositor, shell, Corban UI toolkit, or desktop apps.

## Getting Started

1. Install the build and optional test dependencies listed in [README.md](README.md), or run `./scripts/install.sh --i-wanna-be-developer` to install all `-devel` and test packages for your distro automatically.
2. Configure and build with Ninja:

```bash
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
```

3. Run the test suite:

```bash
ctest --test-dir build --output-on-failure --parallel
```

4. Launch an interactive nested multi-monitor session in Xephyr to test your changes safely:

```bash
./scripts/test-xephyr.sh
```

## Repository Map

- `src/core/`: Core primitives (`state/` for config and design tokens, `utils/`, `renderer/` with `shaders/`).
- `src/corban/`: Shared Corban UI toolkit (`ui/` widgets, icons, ribbon, file-browser components, and `ui/x11/` X11 helpers).
- `src/wm/`: Window manager (`gellium-wm`) and built-in compositor (`src/wm/comp/` with `shaders/`).
- `src/de/`: Desktop shell (`gellium-shell`), including `services/` (audio, network, power, tray, X11, IPC) and `components/` (bar, dock, launcher, notifications, OSD, switcher).
- `src/apps/`: Built-in desktop applications:
  - `FileManager/` (organized into `core/`, `ui/`, `input/`)
  - `Settings/` (organized into `window/`, `system/`, `tabs/appearance/`, `tabs/displays/`, `tabs/keyboard/`, `tabs/general/`)
  - `CanOpener/` (`core/`, `ui/`, `input/`), `Locator/` (`ui/`), `Urenium/` (`ui/`, `window/`)
- `src/portal/`: XDG Desktop Portal backend (`gellium-portal`).
- `src/ctl/`: `gellium-ctl` CLI utility.
- `data/`: Language files (`data/language/`), icons, and Xsession desktop entry (`data/xsessions/gellium.desktop`).
- `tests/`: Unit tests (`tests/unit/`) and Python Xephyr/portal integration tests (`tests/integration/`).
- `scripts/`: Session startup, install, and test scripts.

Keep dependency boundaries clean: shared modules in `src/core/` and `src/corban/` must not depend on `src/de/` components or `src/wm/` internals.

## Coding Style & Architecture

- **Language & Dependencies:** Target C11 with standard library and native X11/Vulkan/GLX/SHM primitives. Any third-party dependency must use a permissive license (`MIT`, `Apache-2.0`, `BSD`, `ISC`, or `MPL-2.0` at most; no `GPL`/`AGPL`/`LGPL`).
- **Formatting:** Use tabs for indentation, Allman-style braces, and braces on all `if`/`for`/`while`/`else` blocks.
- **File & Function Size:** Keep files focused (aim for 200–350 lines, hard limit 500–700 lines) and split by responsibility when a folder grows large.
- **Self-Documenting Code:** Use clear, descriptive names and small functions instead of noisy inline comments.
- **Safety & Fallbacks:** Validate untrusted inputs at boundaries, check errors, free acquired resources, and keep the Software renderer/compositor working when changing Vulkan or GLX paths.
- **Zero Warnings:** Code must compile cleanly under `-Wall -Wextra`.

For the full, detailed engineering ruleset (including UI tokens and accessibility checks), see [AGENTS.md](AGENTS.md).

## Git Workflow & Pull Requests

1. Create a focused branch for your change (`feat/<scope>`, `fix/<scope>`, `refactor/<scope>`, `docs/<scope>`, `i18n/<lang>`).
2. Write short English commit messages with a clear module prefix:
   - `wm:` or `wm/comp:`
   - `corban:` or `ui:`
   - `de/<component>:` or `services/<name>:`
   - `apps/<name>:`
   - `portal:`, `ctl:`, `i18n:`, `tests:`, `build:`, `docs:`
3. Keep commits atomic and free of `build/` artifacts.
4. Before opening a Pull Request, verify:
   - `cmake --build build` passes with zero warnings.
   - `ctest --test-dir build --output-on-failure` passes.
   - Renderer/compositor changes work on both hardware (Vulkan/GLX) and Software fallback.
   - UI changes behave cleanly across resolutions, DPI scaling, keyboard navigation, and `reduced-motion` mode.

## AI-Assisted Contributions

Using AI coding tools or agents is welcome, provided a human reviews the diff and runs `cmake --build build` and `ctest --test-dir build --output-on-failure` after the final edit. In your Pull Request, state honestly which tests and backends you actually ran.

## Languages & Reporting Issues

- **Issues and Pull Requests:** Ukrainian or English (using a translator is completely fine).
- **Code, identifiers, UI strings, and commit messages:** English only (UI translations live in `data/language/*.toml`).

When reporting a bug, please include your distribution/init system, GPU model and driver, active backend (`Vulkan`, `GLX`, or `Software`), monitor layout (`xrandr`), steps to reproduce, and relevant logs from `gellium-wm`, `gellium-shell`, or Xephyr.
