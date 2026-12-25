#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""
@file tests/tools/test_generate_sbom.py
@brief Tests of packaging/sbom/generate_sbom.py (feature macos-sbom).

A made-up bundle and made-up SPDX documents of Qt stand in for the real ones, so
the test needs neither Qt nor macOS.
"""
import contextlib
import hashlib
import io
import json
import pathlib
import plistlib
import re
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "packaging" / "sbom"))
import generate_sbom  # noqa: E402

MACHO = b"\xcf\xfa\xed\xfe" + b"\0" * 12
NOTICES = """# Third-party notices

## parser 1.2

- Source: https://github.com/example/parser
- Licence: MIT

## Qt 6.12.1

- Source: https://www.qt.io/
- Licence: LGPLv3 (dynamic linking)
"""


def package(identifier, name, licence="LGPL-3.0-only"):
    return {
        "SPDXID": identifier,
        "name": name,
        "versionInfo": "6.12.1",
        "licenseConcluded": licence,
        "licenseDeclared": licence,
        "downloadLocation": "NOASSERTION",
        "copyrightText": "NOASSERTION",
        "filesAnalyzed": True,
        "packageVerificationCode": {"packageVerificationCodeValue": "0"},
        "externalRefs": [
            {
                "referenceCategory": "PACKAGE_MANAGER",
                "referenceType": "purl",
                "referenceLocator": "pkg:generic/" + name.replace(" ", "-"),
            }
        ],
    }


def relation(source, kind, target):
    return {"spdxElementId": source, "relationshipType": kind, "relatedSpdxElement": target}


BASE = "SPDXRef-Package-qtbase-"
WEB = "SPDXRef-Package-qtwebengine-"
CORE = BASE + "qt-module-Core"
CHROMIUM = "SPDXRef-Package-chromium-"


def qt_documents():
    base = {
        "documentNamespace": "https://qt.example/qtbase",
        "packages": [
            package(BASE + "root", "qtbase"),
            package(CORE, "Core"),
            package(BASE + "qt-module-Sql", "Sql"),
            package(BASE + "qt-module-Platform", "Platform"),
            package(BASE + "qt-bundled-Pcre", "BundledPcre", "LicenseRef-Pcre"),
            package(BASE + "system-3rdparty-ZLIB", "WrapZLIB"),
            package(BASE + "build-tool-CMake", "CMake"),
        ],
        "files": [
            {"SPDXID": "SPDXRef-File-Core", "fileName": "./lib/QtCore.framework/Versions/A/QtCore"},
            {"SPDXID": "SPDXRef-File-Sql", "fileName": "./lib/QtSql.framework/Versions/A/QtSql"},
            {"SPDXID": "SPDXRef-File-Pcre", "fileName": "./lib/libBundledPcre.a"},
        ],
        "relationships": [
            relation("SPDXRef-DOCUMENT", "DESCRIBES", BASE + "root"),
            relation(BASE + "root", "CONTAINS", "SPDXRef-File-Core"),
            relation(CORE, "CONTAINS", "SPDXRef-File-Core"),
            relation(BASE + "qt-module-Sql", "CONTAINS", "SPDXRef-File-Sql"),
            relation(BASE + "qt-bundled-Pcre", "CONTAINS", "SPDXRef-File-Pcre"),
            relation(CORE, "DEPENDS_ON", BASE + "qt-module-Platform"),
            relation(CORE, "DEPENDS_ON", BASE + "qt-module-Sql"),
            relation(CORE, "DEPENDS_ON", BASE + "qt-bundled-Pcre"),
            relation(CORE, "DEPENDS_ON", BASE + "system-3rdparty-ZLIB"),
        ],
        "hasExtractedLicensingInfos": [
            {"licenseId": "LicenseRef-Pcre", "extractedText": "text"},
            {"licenseId": "LicenseRef-Unused", "extractedText": "text"},
        ],
    }
    engine = {
        "documentNamespace": "https://qt.example/qtwebengine-6",
        "externalDocumentRefs": [
            {"externalDocumentId": "DocumentRef-base", "spdxDocument": base["documentNamespace"]}
        ],
        "packages": [
            package(WEB + "qt-module-WebEngineCore", "WebEngineCore"),
            package(WEB + "qt-tool-QtWebEngineProcess", "QtWebEngineProcess"),
        ],
        "files": [
            {
                "SPDXID": "SPDXRef-File-Engine",
                "fileName": "./lib/QtWebEngineCore.framework/Versions/A/QtWebEngineCore",
            }
        ],
        "relationships": [
            relation(WEB + "qt-module-WebEngineCore", "CONTAINS", "SPDXRef-File-Engine"),
            relation(WEB + "qt-module-WebEngineCore", "DEPENDS_ON", "DocumentRef-base:" + CORE),
        ],
    }
    chromium = {
        "documentNamespace": "https://qt.example/qtwebengine-chromium-webengine",
        "packages": [package(CHROMIUM + "all", "all parts"), package(CHROMIUM + "icu", "icu")],
        "relationships": [relation(CHROMIUM + "all", "CONTAINS", CHROMIUM + "icu")],
    }
    return {"qtbase": base, "qtwebengine": engine, "chromium": chromium}


class GenerateSbomTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.work = pathlib.Path(folder.name)
        self.app = self.work / "TriMark.app"
        self.write(self.app / "Contents/MacOS/TriMark", MACHO)
        self.add_binary("Frameworks/QtCore.framework/Versions/A/QtCore")
        info = plistlib.dumps(
            {"CFBundleShortVersionString": "1.2.3", "CFBundleExecutable": "TriMark"}
        )
        self.write(self.app / "Contents/Info.plist", info)
        self.image = self.work / "TriMark-1.2.3-macos-arm64.dmg"
        self.write(self.image, b"image")
        self.notices = self.work / "NOTICES.md"
        self.write(self.notices, NOTICES.encode())
        self.output = self.work / "TriMark-1.2.3-macos-arm64.spdx.json"
        for name, document in qt_documents().items():
            self.write(self.work / f"qt/sbom/{name}.spdx.json", json.dumps(document).encode())

    @staticmethod
    def write(path, data):
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)

    def add_binary(self, path):
        self.write(self.app / "Contents" / path, MACHO)

    def run_tool(self):
        """Exit status and error output of one run."""
        errors = io.StringIO()
        with contextlib.redirect_stderr(errors), contextlib.redirect_stdout(io.StringIO()):
            status = generate_sbom.main(
                ["--app", str(self.app), "--artifact", str(self.image), "--qt",
                 str(self.work / "qt"), "--notices", str(self.notices), "--output",
                 str(self.output)]
            )
        return status, errors.getvalue()

    def generate(self):
        status, errors = self.run_tool()
        self.assertEqual(status, 0, errors)
        return json.loads(self.output.read_text(encoding="utf-8"))

    def assert_fails(self, *causes):
        self.write(self.output, b"old")
        status, errors = self.run_tool()
        self.assertEqual(status, 1)
        for cause in causes:
            self.assertIn(cause, errors)
        self.assertEqual(list(self.work.glob("*.spdx.json*")), [])

    # macos-sbom AC-1: version of the bundle, name and hash of the disk image.
    def test_describes_the_disk_image(self):
        document = self.generate()
        self.assertEqual(document["spdxVersion"], "SPDX-2.3")
        trimark = document["packages"][0]
        self.assertEqual((trimark["name"], trimark["versionInfo"]), ("TriMark", "1.2.3"))
        self.assertEqual(trimark["packageFileName"], self.image.name)
        digest = hashlib.sha256(b"image").hexdigest()
        self.assertEqual(trimark["checksums"][0]["checksumValue"], digest)
        self.assertNotIn(str(self.work), self.output.read_text(encoding="utf-8"))

    # macos-sbom AC-2: bundled Qt code only; no other module, tool or system
    # library, and no Chromium without Qt WebEngine.
    def test_lists_only_bundled_qt_code(self):
        document = self.generate()
        names = {entry["name"] for entry in document["packages"]}
        self.assertEqual(names, {"TriMark", "parser", "Core", "BundledPcre"})
        core = next(entry for entry in document["packages"] if entry["name"] == "Core")
        self.assertEqual(core["licenseConcluded"], "LGPL-3.0-only")
        self.assertFalse(core["filesAnalyzed"])
        self.assertNotIn("packageVerificationCode", core)
        self.assertIn(relation(generate_sbom.TRIMARK_ID, "CONTAINS", CORE), document["relationships"])
        licences = [entry["licenseId"] for entry in document["hasExtractedLicensingInfos"]]
        self.assertEqual(licences, ["LicenseRef-Pcre"])

    # macos-sbom AC-2: Qt WebEngine brings its helper and the Chromium parts.
    def test_lists_chromium_parts(self):
        framework = "Frameworks/QtWebEngineCore.framework/Versions/A/"
        self.add_binary(framework + "QtWebEngineCore")
        self.add_binary(framework + "Helpers/QtWebEngineProcess.app/Contents/MacOS/QtWebEngineProcess")
        document = self.generate()
        names = {entry["name"] for entry in document["packages"]}
        self.assertLessEqual({"WebEngineCore", "QtWebEngineProcess", "all parts", "icu"}, names)
        engine = WEB + "qt-module-WebEngineCore"
        self.assertIn(relation(engine, "CONTAINS", CHROMIUM + "all"), document["relationships"])
        self.assertIn(relation(engine, "DEPENDS_ON", CORE), document["relationships"])

    # macos-sbom AC-3: every notice except Qt, with version, source and licence.
    def test_lists_the_notices(self):
        parser = next(e for e in self.generate()["packages"] if e["name"] == "parser")
        self.assertEqual(parser["versionInfo"], "1.2")
        self.assertEqual(parser["licenseConcluded"], "MIT")
        self.assertEqual(parser["downloadLocation"], "https://github.com/example/parser")

    # macos-sbom AC-3: the real notices are readable, and the version of
    # cmark-gfm is the one the build fetches.
    def test_reads_the_project_notices(self):
        packages = generate_sbom.notice_packages(ROOT / "resources/licenses/THIRD_PARTY_NOTICES.md")
        versions = {entry["name"]: entry["versionInfo"] for entry in packages}
        self.assertIn("github-markdown-css", versions)
        cmake = (ROOT / "cmake/Dependencies.cmake").read_text(encoding="utf-8")
        self.assertEqual(versions["cmark-gfm"], re.search(r"GIT_TAG (\S+)", cmake).group(1))

    # macos-sbom AC-4: an unknown binary, missing documents of Qt or an
    # incomplete notice stop the run; an old file does not stay either.
    def test_unknown_binary_fails(self):
        self.add_binary("Frameworks/libunknown.dylib")
        self.assert_fails("libunknown.dylib")

    # macos-sbom AC-4: a second program next to TriMark is not taken for TriMark.
    def test_unknown_helper_program_fails(self):
        self.add_binary("MacOS/helper")
        self.assert_fails("Contents/MacOS/helper")

    # macos-sbom AC-4: see above.
    def test_missing_qt_documents_fail(self):
        for path in (self.work / "qt/sbom").iterdir():
            path.unlink()
        self.assert_fails("no SPDX documents")

    # macos-sbom AC-4: see above.
    def test_incomplete_notice_fails(self):
        self.write(self.notices, b"## parser 1.2\n\n- Licence: MIT\n")
        self.assert_fails("parser 1.2")


if __name__ == "__main__":
    unittest.main()
