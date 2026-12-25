---
feature: macos-sbom
status: active
archive-after:
---

# Plan — Software bill of materials for the macOS disk image (`macos-sbom`)

Branch `feat/macos-sbom`, one pull request. Code by the architect, review by agy.

- [x] AC-2, AC-3, AC-4 `packaging/sbom/generate_sbom.py` with `tests/tools/test_generate_sbom.py`.
- [x] AC-1 Step and option `--no-sbom` in `packaging/macos/package-macos-dmg.sh`; tests in `test_package_macos_dmg.sh`.
- [x] AC-1, AC-2, AC-3, AC-4 README, arc42 and CHANGELOG; one real run with the SPDX validator.
