---
status: accepted
date: 2026-12-10
supersedes: []
references: [constitution.md, sdd.config.yaml, AGENTS.md]
---

# ADR 0001 — sdd governance, agent roles and initial constitution

## Kontext

TriMark is a new project (Apache-2.0) for a cross-platform Markdown reader and editor in C++23/Qt 6. It is meant to grow over time (syntax highlighting, Mermaid, frontmatter templates, MCP connectivity). Several agents work on it, so rules have to be explicit and checked, not left to reading discipline. The owner's other projects (e.g. desktop-gallery, ADR 0001 there) already use the `sdd` CLI with the same CI workflow.

## Entscheidung

1. The project is governed by the `sdd` CLI, configured in `sdd.config.yaml` (profile `standard`). `.github/workflows/sdd.yml` runs `sdd gate pre-merge` on every pull request and `sdd gate pre-release` on `release/**`.
2. `constitution.md` is the highest-ranking artifact. Its initial rules cover layering (`core` / `widgets` / `ui` / `app` / `extensions`), the extension-first principle, non-blocking GUI thread, preview security, licence policy, Conan-first dependency policy, coding standards, tests per acceptance criterion and no data loss.
3. Precedence on contradictions: constitution → ADR → Tech Spec → PRD → Plan.
4. Roles: Claude is architect and coordinator (ADRs, Tech Specs, PRDs, issue content, review decisions). OpenCode creates issues, branches and pull requests and implements code, tests, README and CHANGELOG. Antigravity (agy) reviews pull requests for architecture compliance, security, dependencies and doc/code consistency. The human decides ADRs, the baseline and merges.
5. Every change goes issue (template `.github/ISSUE_TEMPLATE/feature_spec.md`) → feature branch → pull request with `Closes #<n>`. No direct commits to `main`. No AI attribution in commits, issues or pull requests.

## Konsequenzen

Positive:

- Constitution rules, acceptance criteria and their tests are checked on every pull request.
- One workflow for humans and all agents, documented in `AGENTS.md`.

Negative:

- Every change to `constitution.md` needs an ADR in the same pull request.
- CI depends on the `Zheng-Bote/sdd_studio` action.

Constitution rules: this ADR introduces all initial rules of `constitution.md`; no earlier rules exist.
