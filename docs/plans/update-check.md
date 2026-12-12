---
feature: update-check
status: draft
archive-after:
---

# Plan — Check for a newer release (`update-check`)

Branch `feat/update-check`, ADR 0007 (accepted 2026-12-12). Code and tests by the architect, issue/PR and read-only review by OpenCode, README/arc42/CHANGELOG by agy.

- [ ] AC-1, AC-2 `core::UpdateInfo`, settings keys; `tst_updateinfo`, `tst_settingsmanager`.
- [ ] AC-3, AC-5 `app::UpdateChecker`; `tst_updatechecker`.
- [ ] AC-4, AC-6 status-bar button, preference, `Application::startUpdateCheck`; `tst_mainwindow`, `tst_preferencesdialog`.
- [ ] AC-7 German translations.
- [ ] AC-8 README, arc42, CHANGELOG; `test_update_check_docs.sh`.
