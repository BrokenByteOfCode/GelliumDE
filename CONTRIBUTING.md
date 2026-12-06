# Contributing to GelliumDE

Thank you for contributing to GelliumDE. This project is a C11 desktop environment for X11 licensed under the BSD 3-Clause License.

## Scope and Principles

- Target C11 and native X11/Vulkan/GLX/SHM primitives with minimal external dependencies.
- Keep fallback paths working. Changes to Vulkan or GLX rendering must not break the Software renderer or Software compositor.
- Keep changes focused and small.

## Languages

- **Issues and Pull Requests:** Ukrainian or English. Using a translator is fine.
- **Code, identifiers, UI strings, and commit messages:** English only, as defined in [AGENTS.md](AGENTS.md).

## Development Setup

Install build and optional test dependencies as listed in [README.md](README.md).

Configure and build with Ninja and `compile_commands.json` enabled:

```bash
cmake -S . -B build -G Ninja -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build build
```

Run an interactive nested multi-monitor session in Xephyr:

```bash
./scripts/test-xephyr.sh
```

## Repository Map

- `src/core/`: Shared libraries (`state/` for config and tokens, `utils/`, `renderer/` with `shaders/`, and `ui/` with `x11/` adapter).
- `src/wm/`: Window manager (`gellium-wm`) and built-in compositor (`src/wm/comp/` with `shaders/`).
- `src/shell/`: Desktop shell (`gellium-shell`), including `main.c`, `ipc/`, `state/`, `services/`, and `components/`.
- `src/ctl/`: `gellium-ctl` CLI utility.
- `tests/`: Unit tests (`tests/unit/`) and the Python Xephyr integration suite (`tests/integration/testWmXephyr.py`).
- `scripts/` and `data/`: Session startup, install, test scripts, and Xsession desktop entry (`data/xsessions/gellium.desktop`).

Keep dependency boundaries clean. Shared modules in `src/core/` must not depend on `src/shell/` components or `src/wm/` internals.

## Code Style

All contributions must follow [AGENTS.md](AGENTS.md). Key rules:

- C11 with tabs for indentation and Allman braces.
- Zero comments in code (unless explicitly requested for public API docs).
- Target 200 to 350 lines per file (hard limit 500 to 700 lines).
- Explicit error checking and deterministic resource cleanup.
- No compiler warnings under `-Wall -Wextra`.

## AI and Agent-Assisted Contributions

Using AI coding tools and agents is allowed. Such contributions are held to strict verification standards:

- Run the full build and regression suite after your final edit. Never rely on unverified claims from an agent.
- Review every line of your diff against [AGENTS.md](AGENTS.md) for resource leaks, boundary validation, dead code, and unintended side effects.
- State honestly in the Pull Request which tests and rendering backends were actually run.

## Git Workflow and Commit Format

Create a dedicated branch per task (`feat/<scope>`, `fix/<scope>`, `refactor/<scope>`, `docs/<scope>`).

Use short English commit messages with a module prefix:

- `wm: ...` or `wm/comp: ...`
- `shell/<component>: ...` or `services/<name>: ...`
- `renderer: ...` or `ui: ...`
- `ctl: ...`, `tests: ...`, `build: ...`, `docs: ...`

Keep commits atomic and free of build artifacts.

## Testing and Regression Checklist

Before opening a Pull Request, verify all relevant items:

1. Clean build passes without new warnings:
   ```bash
   cmake --build build
   ```
2. Full test suite passes (`wm_layout`, `config_tokens_anim`, `display_layout`, `renderer`, `ui_module`, `compositor`, `wm_xephyr_integration`):
   ```bash
   ctest --test-dir build --output-on-failure
   ```
3. Changes to `src/core/renderer/` or `src/wm/comp/` are verified on hardware paths (Vulkan, GLX) and Software fallback.
4. UI changes are checked across monitor resolutions, DPI/scale settings, keyboard navigation, and `reduced-motion` mode.

## Reporting Issues

You may write issues in Ukrainian or English. Dedicated templates exist for:

- **Bug Reports (`[Bug]`):** Include GPU model, driver version, active backend (`Vulkan`, `GLX`, or `Software`), monitor layout (`xrandr`), reproduction steps, and logs from `gellium-wm`, `gellium-shell`, or Xephyr.
- **Feature Requests (`[Feature]`):** Describe the problem, proposed behavior, and constraints.
- **Language Requests (`[Language]`):** Ask for support for a specific language, explain why it is needed, and note whether you can help translate or test.
- **Kudos (`[Kudos]`):** Share general appreciation or positive feedback for the project.
- **Copyright or Licensing Notices (`[Copyright]`):** Kept open and marked as urgent (`copyright`, `urgent`, `priority: high`) for immediate maintainer review.

Issues are also automatically labeled on open and edit via GitHub Actions so blank issues are categorized as well.
