---
feature: mvp-reader-1-core
status: archived
archive-after:
release: 0.1.0
---

# Plan — MVP 1 — core rendering and extension interfaces (`mvp-reader-1-core`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/mvp-reader-1-core`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [ ] AC-9 Targets `trimark_core`/`trimark_extensions`, interfaces, `ExtensionRegistry`, `RenderPipeline`, CTest wiring.
- [ ] AC-1 AC-2 `MarkdownRenderer` with RAII cmark wrappers, GFM extensions, `std::call_once` registration, safe mode.
- [ ] AC-5 AC-6 `PathGuard`, `ResourcePolicy`, `LinkPolicy`, `PreviewUrl`, `LocalUrlRewriter` on the AST.
- [ ] AC-7 AC-8 `TextCodec`, `Document`, asynchronous `DocumentManager` load.
- [ ] AC-3 AC-4 AC-8 `RenderScheduler` (debounce, own pool, generation counter, superseded tasks skipped).
