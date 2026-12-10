---
name: Feature (sdd)
about: Propose a feature, extension (syntax highlighting, Mermaid, frontmatter, MCP …), UI/layout enhancement or other change to TriMark, managed with sdd.
title: 'feat: '
labels: ''
assignees: ''
---
<!-- DOCTOC SKIP -->

## Intent
*What should change, and why? Keep it to a few sentences.*

## Feature slug
*Kebab-case slug for `sdd new --feature <slug>`, e.g. `mermaid-preview`. Leave empty for a small change without PRD.*

## Scope
*Which components does this touch? (`src/core` — DocumentManager, MarkdownRenderer, SettingsManager, extension interfaces · `src/widgets` — Explorer, Preview, Source · `src/ui` — MainWindow, layout, menus, toolbar · `src/extensions` · `resources/` (CSS, JS, icons) · `i18n/` · build/CMake/Conan · CI · docs.) List the paths you expect to change; they become `touches:` in the PRD.*

## Extension point
*Does this add or use an extension interface (render pipeline stage, preview asset, command)? If it needs changes to `MainWindow` or `MarkdownRenderer` instead, explain why.*

## Constitution check (`constitution.md`)
- [ ] **Layering:** `core` stays free of Qt Widgets/WebEngine; dependencies point `ui` → `widgets` → `core`; new features go through extension interfaces.
- [ ] **Responsiveness:** large-file I/O, rendering of large documents and network calls do not block the GUI thread.
- [ ] **Preview security:** document HTML stays escaped/sanitised; no new JS, file or network access in the preview without an ADR; external links open in the system browser.
- [ ] **No data loss:** saves are atomic (`QSaveFile`); external file changes are never overwritten silently.
- [ ] **Standards:** C++23, no warnings on GCC/Clang/Apple Clang/MSVC, SPDX Apache-2.0 header, English comments, `tr()` for UI strings (`i18n/trimark_de.ts`, `i18n/trimark_en.ts`).
- [ ] **Dependencies:** Conan first, FetchContent only if not in ConanCenter; permissive licence only (no GPL/AGPL).
- [ ] **ADR:** a new dependency, extension interface, preview capability (JS/network/file access), storage or protocol (e.g. MCP) has an ADR in `docs/adr/` first.

## Acceptance criteria
*Each criterion gets an id and at least one Qt Test that names it, e.g. `// <slug> AC-1: <what the test checks>`.*

- [ ] AC-1: …
- [ ] AC-2: …

## Out of scope
*What this issue deliberately does not do.*

## Definition of done
- [ ] PRD, Tech Spec and Plan exist (`sdd new --feature <slug>`), if the change needs them.
- [ ] Builds on Linux, macOS and Windows (MSVC); `ctest` passes.
- [ ] `sdd gate pre-merge` passes locally and in CI.
- [ ] CHANGELOG.md, README and developer docs are up to date.
