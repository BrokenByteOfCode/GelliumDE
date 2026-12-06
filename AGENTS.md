# Universal Engineering Style

Repository-wide engineering, architecture, code style, and anti-slop rules for any programming language (systems, CLI, libraries, native UI, tests). Apply these rules whenever designing, writing, editing, refactoring, or reviewing any code or UI. When the user writes `!freshlook`, spawn a fresh-context subagent to critique the code, architecture, and UI you just wrote.

## Language & Ecosystem Adaptation

- Respect existing repository conventions and `.editorconfig` / formatter configs when editing an established codebase.
- Obey hard language and compiler rules first (e.g. indentation in Python, `gofmt` brace placement in Go, `rustfmt` conventions in Rust). Never break language idioms just to force a C-family formatting rule.
- Standard library and native platform primitives come first. Add third-party dependencies only when they provide clear, non-trivial value.
- Pin dependency versions. Licenses must be permissive (`MIT`, `Apache-2.0`, `BSD`, `ISC`, `MPL-2.0` at most). Never use `GPL`, `AGPL`, or `LGPL`.

## Project Layout & Folder Separation

Never dump source files into the project root. The root directory holds only build manifests (`CMakeLists.txt`, `meson.build`, `Cargo.toml`, `pyproject.toml`, `go.mod`), config files, `README`, `AGENTS.md`, `CONTRIBUTING.md`, and a minimal thin entrypoint if the ecosystem requires one.

Split code cleanly into folders by responsibility and layer (adapt folder/package names to the language's idiomatic root such as `src/`, `internal/`, or the package directory):

- `core/` or `domain/`: pure models, core primitives, business rules, and invariants. Zero unguarded external I/O or platform-specific coupling unless explicitly isolated.
- `services/` or `usecases/`: application workflows and orchestration between domain/core and platform adapters.
- `adapters/` or `infra/` (e.g. `x11/`, `vulkan/`, `storage/`, `io/`): OS/window-system bindings, GPU backends, filesystem access, and external integrations.
- `cli/` / `ipc/` / `ui/` / `components/`: transport and presentation boundaries (CLI argument parsing, IPC handlers, UI controls, widgets, shaders).
- `state/`: explicit application state and configuration management when stateful.
- `utils/` or `shared/`: small, pure, stateless helpers. Never use `utils/` as a dumping ground for unrelated business logic.
- `tests/` (or language-idiomatic colocated test modules/files): mirror the source folder structure and separate `unit/` from `integration/`.

### Module & File Limits

- Target 200–350 lines per file; hard limit 500–700 lines. Split proactively by responsibility before reaching the limit.
- One clear responsibility per file/module.
- Strict acyclic dependency direction: `components/cli/ui` -> `services` -> `core`. Platform `adapters` implement or depend inward on `core`/`services` interfaces or contracts. Never create circular includes or imports.

## Naming

- Follow the target language's idiomatic casing:
  - `camelCase` for variables/functions and `PascalCase` for types/structs in C/C++ (when matching existing repo style), Java, Go (respecting exported capitalization rules), Swift, Kotlin.
  - `snake_case` for variables/functions/modules and `PascalCase` for types/structs in Python, Rust, Ruby, or standard POSIX C.
- Names carry the entire meaning. Because code has no comments, vague names (`data`, `info`, `item`, `manager`, `helper`, `handler`, `temp`, `misc`) are defects.
- Booleans start with predicates (`is`, `has`, `can`, `should`). Functions start with clear action verbs (`parse`, `validate`, `build`, `fetch`, `compute`).

## Neutral Naming for Referenced Designs or Products

- Never write the name of a real OS, product, brand, or trademark in file names, identifiers, tokens, UI strings, or chat replies. This includes abbreviations, versions, and nicknames.
- When the user references a real product as inspiration (visual or behavioral), extract its concrete traits and invent a neutral name yourself. Do not ask the user to name it.
- Invention is allowed only for code-level names (themes, modules, tokens, structs). It does not allow invented brands or labels in visible UI text.

### How to coin the name

1. List the traits that define the look or mechanic (bevelled edges, 16px steppers, dithered track, flat grey surfaces).
2. Pick one dominant trait and build a short idiomatic name from it (`bevelFrame` / `bevel_frame`, `slabWindow` / `slab_window`).
3. Use one prefix per project, chosen once, for everything in that style (`slab` -> `slabWindowManager`, `slabSurface`).
4. The name must not be a pun, misspelling, anagram, translation, abbreviation, or near-homophone of the real name.
5. Do not use era or decade labels (`90s`, `y2k`) when they point at one specific product.
6. State the chosen prefix once in the reply: "Style prefix: slab (bevelled grey surfaces, chunky steppers)." Never mention the original product.

## Formatting

- If the language has an official canonical formatter (`clang-format`, `gofmt`, `rustfmt`, `black`/`ruff`, `dart format`) or the repo provides a formatter config, run and obey it.
- Otherwise (greenfield C-family, etc.):
  - Tabs for indentation.
  - Allman-style braces (braces on their own line).
  - Always use braces for `if`/`for`/`while`/`else`, even for one-liners.
  - Semicolons always (where syntax supports them).

```c
int clamp_index(int index, int length)
{
	if (length <= 0)
	{
		return -1;
	}

	if (index < 0)
	{
		return 0;
	}

	if (index >= length)
	{
		return length - 1;
	}

	return index;
}
```

## Comments

Zero comments in code: no `//`, no `/* */`, no `#` comments, no docstrings, no section banners, no commented-out code. Express intent through types, names, and small well-structured functions. Only compiler/tool pragmas (`#!/usr/bin/env`, `#pragma`, `//go:embed`) or explicit user requests for public API docs are exempt. Explanations belong in the chat reply, kept short.

## Immutability & Control Flow

- Immutable bindings by default (`const`, `val`, `final`, `readonly`, non-`mut` bindings). Reassign only when strictly necessary.
- Never mutate function arguments, shared state, or global collections unexpectedly. Return new values/copies or pass explicit output pointers with `const` inputs instead of mutating shared state in place (local private mutation inside a tight hot loop that never escapes is acceptable).
- Keep configuration structs and lookup tables `const` / read-only after initialization.
- Prefer early returns (guard clauses) over nested `if/else` chains. Keep nesting shallow (at most 2–3 levels).

## Anti-Slop Code

Avoid characteristic AI-generated bloat:

- Speculative generality: never introduce interfaces, vtables, abstract base classes, factories, or registries for a single concrete implementation.
- Pass-through wrappers: never write functions or wrappers that only forward arguments to another call without adding validation, adaptation, or clarity.
- Defensive clutter: validate once at system/module boundaries; do not re-check impossible states deep inside typed internal functions.
- Dead artifacts: zero unused imports/includes, dead variables, unreachable branches, or leftover debug prints.

## Security & Boundary Safety

Validate and sanitize all untrusted inputs at boundaries (CLI args, env vars, config files, IPC messages, D-Bus/X11 payloads, sockets). Keep inner domain logic clean.

- **OS processes**: pass argument arrays (`execv`/`execvp`, `subprocess.run([...], shell=False)`, `Command::new`). Never interpolate untrusted inputs into shell command strings (`system`, `popen`, `sh -c`).
- **Filesystem**: canonicalize user-supplied paths and verify they stay within the allowed base directory (prevent path traversal). Check integer bounds before buffer allocations and copies.
- **Memory & Buffers**: check sizes before `memcpy`/`snprintf`, guard against integer overflow in size calculations, and never use unbounded string functions (`strcpy`, `strcat`, `sprintf`).
- **Secrets**: never hardcode API keys, passwords, tokens, or private keys in source code or binaries.

## Error Handling & Resilience

- Programs must fail loudly and visibly at boundaries rather than corrupting state silently.
- Never swallow errors: no ignored return codes on allocations, file/socket I/O, GPU/X11 initialization, or child processes.
- Propagate or wrap errors with concise operation context (without leaking secrets or sensitive paths).
- Enforce explicit timeouts, shutdown/cancellation signals, and bounded retries on external IPC or blocking I/O.

## Performance & Resource Management

- Deterministically release every acquired resource (heap memory, file descriptors, sockets, GPU buffers/pipelines, X11 pixmaps/windows, locks, timers).
- Stream large payloads and avoid buffering unbounded data into memory.
- Never run blocking synchronous I/O or heavy disk/process work inside the compositor or UI render loop.
- Avoid unnecessary heap allocations inside hot render/event loops.

## Testing & Verification

- Write unit tests for pure `core/` and `utils/` logic, and integration tests at `adapters/` and `ipc/cli` boundaries (using temp directories, nested display servers, or ephemeral test doubles where needed).
- Keep tests deterministic: inject clocks, RNGs, and external dependencies. Never rely on arbitrary `sleep` delays when event/condition synchronization is possible.
- Assert on observable state and outputs, not internal implementation details or mock call counts.
- **Verification Gate**: Before delivering changes, run the project's build, compiler warnings check, linter, and test suite. Report the exact commands run and whether they passed. Never claim tests or builds passed without running them; mark anything not run as `UNVERIFIED`.

## UI & Rendering Rules (apply whenever building or editing UI)

### Structure & Tokens

- Design tokens (colors, spacing, radii, typography, motion timings) live in a central token/theme module.
- Support both pointer and full keyboard navigation (focus management, Escape to close overlays/menus, accessible labels/hints where applicable).
- Batch draw commands and damage regions cleanly; respect `reduced-motion` settings across all animations.

### Anti-Slop UI

Test: if the visual identity could be swapped for a generic template and nobody would notice, it is slop. Every visible element must inform, enable an action, or answer the brief; otherwise delete it. The user's explicit brief overrides any visual default below; record overrides as `OVERRIDE: <what> [brief]`.

#### Never invent content

- Never invent a product name, customer, metric, logo, testimonial, model tag, serial number, version string, or decorative status label. Invention is P0.
- Use the user's exact name, or omit unknown proof.
- Sample data is allowed only when visibly labelled as sample data. Lorem ipsum, `[placeholder]`, and `TODO` text are banned.
- Fake chrome (dead buttons, fake window controls, unwired status indicators) is slop. If it looks interactive, it must work.

#### UI Severity & Delivery Gate

Closed severity vocabulary: `P0`, `HIGH`, `MEDIUM`, `LOW`. Any `P0` or 3+ `P0`/`HIGH` findings block delivery.

P0:
- Gradient-text headline.
- Purple/indigo/violet accent or purple/blue-cyan gradient without a brand source.
- Contrast below 4.5:1 for body text or 3:1 for large text/UI (verify light and dark themes if both exist).
- Purple left-border card accent (left borders only for semantic alerts).
- Missing reduced-motion handling.
- Invented brand, metric, testimonial, or decorative label; Lorem ipsum / `[placeholder]` / `TODO`.
- Overlays/modals without proper focus management or Escape-to-close handling.
- Icon-only controls without clear accessible labels or tooltips; custom dropdowns/lists without keyboard navigation.
- Hardcoded secrets/tokens in client or UI code.

HIGH:
- Generic default font pairing with poor hierarchy for display and body.
- Repetitive identical 3-column feature/card grid with icon-in-rounded-square templates.
- Scaling hover effects on interactive items.
- Emoji used as functional UI icons.
- Pill-shaped buttons everywhere.
- Invisible focus indicators, unlabeled form controls, inputs without validation states, colour as the only state indicator.

Before delivering UI, audit against this list and fix all `P0`/`HIGH` issues. Report only `FAIL` or `UNVERIFIED` items in the reply; stay silent if clean.

#### Visual, Motion & Copy Defaults

- **Colour & Type**: derive 4–6 named colour tokens from the subject (avoid stock cream/terracotta, near-black + acid accent, or indigo SaaS palettes). Pick 1–2 distinct fonts fitting the domain, <=3 weights, ~1.25 modular scale.
- **Layout & Restraint**: vary section anatomy and widths; spend boldness in one place; remove one decorative thing before finishing. Avoid template tells (ALL-CAPS eyebrow over every heading, middle-dot meta strings, arrows on every link, monospace everywhere, single accented headline word).
- **Adaptability**: verify across monitor resolutions, DPI/scale settings, and window sizes with zero clipping or unintended overlap.
- **Motion**: hover/feedback 100–150ms, entrances/exits 150–250ms, transitions <=300ms. At most one ambient animation per surface, paused when inactive, disabled under reduced motion.
- **Copy**: plain verbs, sentence case, active voice. Buttons state the exact outcome ("Save changes", not "Submit"). Errors explain what happened and how to fix it without apologizing.

## Language & Delivery

- Code, identifiers, UI strings, and commit-style text are in English. Chat replies follow the language the user writes in.
- Provide complete file contents unless the harness provides an edit/patch tool; then use targeted edits.
- No preamble, no flattery, no line-by-line recaps. State facts, trade-offs, and verification results directly.

## Subagents & !freshlook

Use subagents for independent parallel tasks, broad codebase exploration, or unbiased review. Do not spawn them for trivial edits.

When the user writes `!freshlook` (or after finishing a large change, proactively):

1. Spawn a fresh-context subagent. Give it only the changed files (or diff), folder tree, and this style guide - never your reasoning or intentions.
2. Instruct it to be blunt and list every defect (with file, line reference, and severity `P0`/`HIGH`/`MEDIUM`/`LOW`):
   - **Architecture & Layout**: files dumped in root, files over 500–700 lines, mixed responsibilities, circular imports, domain leaking I/O.
   - **Code & Safety**: comments in code, mutation of arguments/shared state, swallowed errors, resource leaks, shell/path/IPC injection, hardcoded secrets, anti-slop wrappers/dead code, missing or flaky tests.
   - **UI (if UI changed)**: all Anti-Slop UI `P0`/`HIGH` violations, missing reduced motion, invented copy, fake chrome.
3. Report its verdict honestly and unsoftened, then fix valid findings (or explain briefly if you disagree with a finding).
4. If the harness lacks subagent capability, state that explicitly and perform an adversarial self-review pass instead; never pretend it was a fresh context.
