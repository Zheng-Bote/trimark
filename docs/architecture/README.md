# Architecture diagrams

Index of the diagrams of TriMark. The explanations are in the arc42 documentation [`docs/arc42.md`](../arc42.md); this page only lists the diagrams, their sources and how to render them.

Stand: 2026-12-12, release 0.5.0.

| No. | Diagram | Focus | arc42 section | SVG |
|---|---|---|---|---|
| 00 | System context (D2) | user, file system, settings store, browser, OS, optional GitHub REST API, blocked preview web | 3 Kontextabgrenzung | [00-system-context.svg](00-system-context.svg) |
| 00 | System context (C4, Structurizr) | same context with relationship technologies | 3 Kontextabgrenzung | [SystemContext.svg](structurizr/SystemContext.svg), [legend](structurizr/SystemContext-key.svg) |
| 01 | Building blocks | the six CMake targets, their components and one-way dependencies | 5 Bausteinsicht | [01-building-blocks.svg](01-building-blocks.svg) |
| 02 | Render flow | edit → debounce → render pool (front matter, AST outline, anchors) → preview, outline & heading navigation | 6 Laufzeitsicht | [02-render-flow.svg](02-render-flow.svg) |
| 03 | Save and watch flow | auto save, pre-save hash check, atomic write, watcher, conflict dialog | 6 Laufzeitsicht | [03-save-and-watch-flow.svg](03-save-and-watch-flow.svg) |
| 04 | Preview trust boundary | CSP, scheme handler, resource and link policies, read-only bridge (`html`, `styles`, `scripts`, `fontSize`, `showFrontmatter`, `scrollTarget`, `colours` with `#rrggbb` re-validation) | 8 Querschnittliche Konzepte | [04-preview-trust-boundary.svg](04-preview-trust-boundary.svg) |
| 05 | Deployment | build inputs, static and dynamic linking, WebEngine process, packaging (AppImage, Windows Inno Setup installer, macOS DMG), CI | 7 Verteilungssicht | [05-deployment.svg](05-deployment.svg) |

## Sources

- Layering and targets: `constitution.md`, `CMakeLists.txt`, `src/CMakeLists.txt`, `cmake/Dependencies.cmake`
- Application wiring, single instance & update check: `src/app/Application.cpp`, `src/app/OpenRequest.{hpp,cpp}`, `src/app/SingleInstance.{hpp,cpp}`, `src/app/UpdateChecker.{hpp,cpp}`, `src/core/UpdateInfo.{hpp,cpp}`
- Documents and file operations: `src/core/DocumentManager.{hpp,cpp}`, `src/core/AutoSaveController.{hpp,cpp}`, `src/core/TextCodec.cpp`, `src/core/FileCreation.{hpp,cpp}`, `src/core/FileTrash.{hpp,cpp}`, `src/ui/MainWindow.cpp`
- Rendering and outline: `src/core/RenderScheduler.{hpp,cpp}`, `src/core/RenderPipeline.cpp`, `src/core/MarkdownRenderer.cpp`, `src/core/Outline.{hpp,cpp}`, `src/core/LocalUrlRewriter.cpp`, `src/core/extensions/*.hpp`, `src/extensions/FrontmatterExtension.{hpp,cpp}`
- Preview and panels: `src/widgets/SidePanelWidget.{hpp,cpp}`, `src/widgets/OutlineWidget.{hpp,cpp}`, `src/widgets/PreviewWidget.cpp`, `src/widgets/PreviewPage.cpp`, `src/widgets/PreviewBridge.hpp`, `src/widgets/PreviewSchemeHandler.cpp`, `src/widgets/SourceEditorWidget.{hpp,cpp}`, `src/core/ColourScheme.{hpp,cpp}`, `src/core/ResourcePolicy.cpp`, `src/core/LinkPolicy.hpp`, `src/extensions/GithubThemeAssets.cpp`, `resources/preview/shell.html`, `resources/preview/preview.{js,css}`, `resources/css/trimark-page-{light,dark}.css`
- Settings, layout, appearance, icons and preferences: `src/core/SettingsManager.cpp`, `src/core/LayoutState.hpp`, `src/ui/LayoutManager.cpp`, `src/ui/ApplicationAppearance.{hpp,cpp}`, `src/ui/IconProvider.{hpp,cpp}`, `src/ui/PreferencesDialog.{hpp,cpp}`, `resources/app-icon/*`, `tools/render-app-icon.sh`
- Packaging and CI: `packaging/linux/build_appimage.sh`, `packaging/linux/trimark.desktop`, `packaging/macos/package-macos-dmg.sh`, `packaging/windows/trimark.iss.in`, `packaging/windows/CMakeLists.txt`, `.github/workflows/sdd.yml`
- Decisions: `docs/adr/0001-sdd-governance.md`, `docs/adr/0002-tech-stack.md`, `docs/adr/0003-preview-images-and-svg.md`, `docs/adr/0004-macos-dmg-packaging.md`, `docs/adr/0005-open-with-single-instance.md`, `docs/adr/0006-packaging-layout-and-windows-installer.md`, `docs/adr/0007-update-check.md`, `docs/notes/mvp-reader-architecture.md`

## Rendering

Requirements: [D2](https://d2lang.com) ≥ 0.10 (TALA layout built in) and the [Structurizr CLI](https://docs.structurizr.com/cli).

```bash
docs/architecture/render.sh             # all D2 diagrams + the C4 view
docs/architecture/structurizr/render.sh # C4 view only (validate + export)
```

Every diagram has exactly one source (`.d2` or `workspace.dsl`); the committed SVGs are generated from it and never edited by hand.
