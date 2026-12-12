---
feature: update-check
status: archived
archive-after:
release: 0.5.0
---

# Plan — Check for a newer release (`update-check`)

Branch `feat/update-check`, ADR 0007 (accepted 2026-12-12). Code and tests by the architect, issue/PR and read-only review by OpenCode, README/arc42/CHANGELOG by agy.

- [x] AC-1, AC-2 `core::UpdateInfo`, settings keys; `tst_updateinfo`, `tst_settingsmanager`.
- [x] AC-3, AC-5 `app::UpdateChecker`; `tst_updatechecker`.
- [x] AC-4, AC-6 status-bar button, preference, `Application::startUpdateCheck`; `tst_updatechecker`, `tst_preferencesdialog`.
- [x] AC-7 German translations.
- [x] AC-8 README, arc42, CHANGELOG; `test_update_check_docs.sh`.
