---
feature: mvp-reader-1-core
status: archived
archive-after:
touches: ["CMakeLists.txt", "src/CMakeLists.txt", "src/core/**", "src/extensions/**", "tests/**", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# Tech Spec — MVP 1 — core rendering and extension interfaces (`mvp-reader-1-core`)

Setzt das PRD `docs/prd/mvp-reader-1-core.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

This feature implements the following sections of the shared architecture `docs/notes/mvp-reader-architecture.md`; they are binding for this feature as part of this Tech Spec: "Architektur" (targets), "Source tree" (`src/core/**`, `src/extensions/**`), "Rendering flow" steps 1–3, "URL rewriting", the `MarkdownRenderer` bullet of "Preview security", "Document handling" (`TextCodec`, asynchronous load, `diskHash`), "Extension interfaces", "Testing conventions".

## Schnittstellen

As specified in the sections named above; no further interfaces.

## Datenmodell

As specified in "Datenmodell" of `docs/notes/mvp-reader-architecture.md`, as far as the sections above use it.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `MarkdownRenderer` | `tst_markdownrenderer` |
| AC-2 | `MarkdownRenderer` (safe mode, `tagfilter`) | `tst_markdownrenderer` |
| AC-3 | `RenderScheduler` (debounce) | `tst_renderscheduler` |
| AC-4 | `RenderScheduler` (own pool, generations) | `tst_renderscheduler` |
| AC-5 | `PathGuard`, `ResourcePolicy`, `LocalUrlRewriter`, `PreviewUrl` | `tst_resourcepolicy`, `tst_localurlrewriter`, `tst_markdownrenderer` |
| AC-6 | `LinkPolicy`, `LocalUrlRewriter`, `PreviewUrl` | `tst_linkpolicy`, `tst_localurlrewriter`, `tst_markdownrenderer` |
| AC-7 | `TextCodec`, `DocumentManager` | `tst_textcodec`, `tst_documentmanager` |
| AC-8 | `DocumentManager`, `RenderScheduler` | `tst_documentmanager`, `tst_renderscheduler` |
| AC-9 | `ExtensionRegistry`, `RenderPipeline`, interfaces | `tst_extensionregistry` |

Each test function carries `// mvp-reader-1-core AC-<n>: …` in the line directly above it.

## Sicherheit

Security rule 1: safe mode + `tagfilter`, AST URL rewriting, `PathGuard` lexical rejection before any file-system access, canonical containment, MIME allowlist (ADR 0003). Security rule 4: cmark-gfm (BSD-2-Clause) via FetchContent; no new dependency. Strict rule 8: load failures never produce an empty document that could later be saved.

## Offene Punkte

- None.
