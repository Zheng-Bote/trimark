---
status: accepted
date: 2026-12-10
supersedes: []
references: [docs/adr/0002-tech-stack.md, docs/design/mvp-reader.md, docs/prd/mvp-reader.md, constitution.md]
---

# ADR 0003 — Preview images limited to the document's folder, Qt Svg for icons

## Kontext

ADR 0002 restricts the preview's local resources to "the opened root folder". That leaves open which folder counts as root when a single file is opened by drag & drop, and it lets a document deep in a tree load images from anywhere above it within the opened folder. `data/prompt.md` lists `../docs/image.png` as an example; the owner decided on 2026-12-10 that images above the document's own folder are not shown.

Separately, the decision of 2026-12-10 replaced `QIcon::fromTheme()` with own bundled SVG icons that adapt to light and dark themes. Rendering and tinting SVGs needs the Qt module `Svg`, which ADR 0002 does not list.

## Entscheidung

1. The resource root of the preview is always **the directory of the Markdown file being shown**. The preview loads a local image only if its canonical path (after resolving `..` and symlinks) lies in that directory or one of its sub-directories. This applies equally to relative paths (`images/logo.png`), absolute paths and `file:` URLs. Anything above the document's directory (e.g. `../docs/image.png`) is not shown.
2. Only image files are served (`image/*`, MIME type detected by content via `QMimeDatabase`). Remote URLs stay blocked (ADR 0002).
3. `ResourcePolicy` implements this rule as a pure function of (document directory, requested path); `LocalImageUrlRewriter` uses it when rewriting `<img src>`, and `PreviewSchemeHandler` checks it again for every `trimark://doc` request.
4. Qt module `Svg` (`Qt6::Svg`) is added to the Qt modules of ADR 0002 for `IconProvider`.

This narrows the "opened root folder" rule of ADR 0002 for preview resources; the opened folder stays the root of the explorer and of local Markdown link navigation.

## Konsequenzen

Positive:

- A document can only show images that belong to it; a document cannot probe files elsewhere on disk.
- The rule is the same whether a folder or a single file was opened.
- Icons are crisp on high-DPI screens and follow the theme.

Negative:

- Documentation that shares an image folder above the documents (e.g. `docs/guide/page.md` → `../img/x.png`) shows placeholders instead of the images.
- Content-based MIME detection reads the first bytes of each requested file.

Constitution rules: Security rule 1 ("restricted to what an ADR explicitly allows") is made concrete by this ADR; no rule text changes.
