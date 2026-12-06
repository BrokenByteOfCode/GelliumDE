> [!NOTE]
> **GitHub is a mirror of the primary MSGroup repository.**
> Please submit pull requests on [MSGroup](https://git.msgroup.dev/BrokenByteOfCode/GelliumDE/pulls) whenever possible.

## Summary

Describe what changed and why. (Ukrainian or English is fine.)

## Scope

- [ ] Window Manager / Compositor (`gellium-wm`)
- [ ] Desktop Shell (`gellium-shell`)
- [ ] Renderer / UI (`src/core/renderer`, `src/core/ui`)
- [ ] CLI (`gellium-ctl`)
- [ ] Build / Tests / Docs

## Verification

- [ ] `cmake --build build` passes without new warnings
- [ ] `ctest --test-dir build --output-on-failure` passes
- [ ] Tested in Xephyr (`./scripts/test-xephyr.sh` or `wm_xephyr_integration`)
- [ ] Verified fallback backends if renderer or compositor changed (Vulkan / GLX / Software)

List exact commands run and any skipped checks:

```text
```

## AI / Agent Usage

- [ ] No AI tools used
- [ ] AI / agent assisted (all diffs reviewed line by line against `AGENTS.md` and regression tested)
