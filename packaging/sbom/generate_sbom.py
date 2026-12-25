#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""
@file packaging/sbom/generate_sbom.py
@brief Software bill of materials of a macOS bundle (feature macos-sbom).

Writes an SPDX 2.3 JSON document that lists what TriMark.app contains. The Qt
and Chromium entries come from the SPDX documents that Qt installs in
<prefix>/sbom, the other components from THIRD_PARTY_NOTICES.md. A bundled
binary without an entry is an error, so an incomplete list is never written.
Standard library only; works with the Python 3.9 of the Xcode Command Line
Tools.
"""
import argparse
import datetime
import hashlib
import json
import os
import pathlib
import plistlib
import re
import sys
import uuid

REPOSITORY = "https://github.com/Zheng-Bote/trimark"
SUPPLIER = "Organization: Zheng-Bote"
TRIMARK_ID = "SPDXRef-Package-TriMark"
MACHO_MAGIC = {
    b"\xcf\xfa\xed\xfe",  # 64-bit
    b"\xca\xfe\xba\xbe",  # universal
    b"\xca\xfe\xba\xbf",  # universal, 64-bit offsets
}
# Modules that only carry build settings of Qt; nothing of them is shipped.
BUILD_ONLY_MODULES = re.compile(r"-qt-module-(Platform|GlobalConfig)")


class SbomError(Exception):
    """A reason why no complete bill of materials can be written."""


def macho_files(app):
    """Relative paths of all Mach-O files of the bundle, without symlinks."""
    found = []
    for folder, _, names in os.walk(app):
        for name in names:
            path = pathlib.Path(folder, name)
            if path.is_symlink():
                continue
            with open(path, "rb") as stream:
                if stream.read(4) in MACHO_MAGIC:
                    found.append(path.relative_to(app).as_posix())
    return sorted(found)


class QtDocuments:
    """The SPDX documents of a Qt installation; packages are (namespace, id)."""

    def __init__(self, prefix):
        self.packages = {}
        self.dependencies = {}
        self.owners = {}  # file name -> packages that contain the file
        self.licences = {}  # namespace -> extracted licences
        self.contains = {}  # namespace -> CONTAINS pairs between packages
        paths = sorted(pathlib.Path(prefix, "sbom").glob("*.spdx.json"))
        if not paths:
            raise SbomError(f"no SPDX documents of Qt in {prefix}/sbom")
        for path in paths:
            self._read(json.loads(path.read_text(encoding="utf-8")))

    def _read(self, document):
        namespace = document["documentNamespace"]
        external = {
            entry["externalDocumentId"]: entry["spdxDocument"]
            for entry in document.get("externalDocumentRefs", [])
        }
        files = {entry["SPDXID"]: entry["fileName"] for entry in document.get("files", [])}
        relations = document["relationships"]
        described = {
            entry["relatedSpdxElement"]
            for entry in relations
            if entry["relationshipType"] == "DESCRIBES"
        }
        for package in document["packages"]:
            self.packages[(namespace, package["SPDXID"])] = package
        self.licences[namespace] = document.get("hasExtractedLicensingInfos", [])
        self.contains[namespace] = []

        def resolve(identifier):
            if ":" in identifier:
                reference, local = identifier.split(":", 1)
                return external.get(reference), local
            return namespace, identifier

        for entry in relations:
            source, target = entry["spdxElementId"], entry["relatedSpdxElement"]
            if entry["relationshipType"] == "DEPENDS_ON":
                self.dependencies.setdefault(resolve(source), set()).add(resolve(target))
            elif entry["relationshipType"] == "CONTAINS":
                if target in files:
                    # The package of the whole repository contains every file.
                    if source not in described:
                        name = files[target].rsplit("/", 1)[-1]
                        self.owners.setdefault(name, set()).add((namespace, source))
                else:
                    self.contains[namespace].append((source, target))

    def reachable(self, roots):
        """The roots and everything whose code is part of them."""
        shared = {
            key
            for name, keys in self.owners.items()
            if not name.endswith((".a", ".lib"))
            for key in keys
        }
        selected, pending = set(), list(roots)
        while pending:
            key = pending.pop()
            if key in selected:
                continue
            selected.add(key)
            for target in self.dependencies.get(key, ()):
                if "-system-" in target[1] or BUILD_ONLY_MODULES.search(target[1]):
                    continue
                if target not in self.packages:
                    raise SbomError(f"Qt's SPDX documents do not describe {target[1]}")
                if target in shared and target not in roots:
                    continue
                pending.append(target)
        return selected

    def chromium(self):
        """The namespace of the document with the parts of Qt WebEngine."""
        found = [name for name in self.contains if "qtwebengine-chromium" in name]
        if len(found) != 1:
            raise SbomError("no single SPDX document of Qt lists the Chromium components")
        return found[0]


def notice_packages(notices):
    """One SPDX package per section of THIRD_PARTY_NOTICES.md, except Qt."""
    packages = []
    text = pathlib.Path(notices).read_text(encoding="utf-8")
    for section in re.split(r"^## ", text, flags=re.MULTILINE)[1:]:
        title = section.splitlines()[0].strip()
        if title.startswith("Qt "):
            continue
        name, _, version = title.rpartition(" ")
        source = re.search(r"^- Source: (https://\S+)$", section, re.MULTILINE)
        licence = re.search(r"^- Licence: ([A-Za-z0-9.+-]+)$", section, re.MULTILINE)
        if not name or not source or not licence:
            raise SbomError(f"notice '{title}' needs a version, a source and an SPDX licence")
        package = {
            "SPDXID": "SPDXRef-Package-" + re.sub(r"[^A-Za-z0-9.]+", "-", name),
            "name": name,
            "versionInfo": version,
            "downloadLocation": source.group(1),
            "licenseConcluded": licence.group(1),
            "licenseDeclared": licence.group(1),
            "copyrightText": "NOASSERTION",
            "filesAnalyzed": False,
        }
        github = re.fullmatch(r"https://github\.com/([^/]+/[^/]+?)/?", source.group(1))
        if github:
            package["externalRefs"] = [purl(f"pkg:github/{github.group(1)}@{version}")]
        packages.append(package)
    if not packages:
        raise SbomError(f"no component found in {notices}")
    return packages


def purl(locator):
    """An SPDX reference with a package URL."""
    return {
        "referenceCategory": "PACKAGE-MANAGER",
        "referenceType": "purl",
        "referenceLocator": locator,
    }


def copied_package(package):
    """A Qt package without its file list, which this document does not repeat."""
    copy = {
        key: value
        for key, value in package.items()
        if key not in ("packageVerificationCode", "hasFiles", "licenseInfoFromFiles")
    }
    copy["filesAnalyzed"] = False
    if "externalRefs" in copy:
        # Qt writes PACKAGE_MANAGER; the SPDX 2.3 schema prefers the hyphen.
        copy["externalRefs"] = [
            {**entry, "referenceCategory": entry["referenceCategory"].replace("_", "-")}
            for entry in copy["externalRefs"]
        ]
    return copy


def sha256(path):
    """SHA-256 of a file, read in blocks."""
    digest = hashlib.sha256()
    with open(path, "rb") as stream:
        for block in iter(lambda: stream.read(1 << 20), b""):
            digest.update(block)
    return digest.hexdigest()


def creation_time():
    """SOURCE_DATE_EPOCH if it is set, otherwise the current time."""
    epoch = os.environ.get("SOURCE_DATE_EPOCH")
    utc = datetime.timezone.utc
    if epoch:
        moment = datetime.datetime.fromtimestamp(int(epoch), utc)
    else:
        moment = datetime.datetime.now(utc)
    return moment.strftime("%Y-%m-%dT%H:%M:%SZ")


def build_document(app, artifact, qt_prefix, notices):
    """The complete SPDX document as a dictionary."""
    with open(pathlib.Path(app, "Contents", "Info.plist"), "rb") as stream:
        info = plistlib.load(stream)
    version = info["CFBundleShortVersionString"]
    program = "Contents/MacOS/" + info["CFBundleExecutable"]
    qt = QtDocuments(qt_prefix)

    roots, unknown = set(), []
    for path in macho_files(app):
        if path == program:
            continue  # TriMark itself
        name = path.rsplit("/", 1)[-1]
        # Qt describes QtWebEngineProcess as a package without a file.
        owners = qt.owners.get(name) or {
            key for key, package in qt.packages.items() if package["name"] == name
        }
        roots |= owners
        if not owners:
            unknown.append(path)
    if unknown:
        raise SbomError("no component known for " + ", ".join(unknown))
    if not roots:
        raise SbomError(f"{app} contains no Qt library; run macdeployqt first")

    selected = qt.reachable(roots)
    relations = [("SPDXRef-DOCUMENT", "DESCRIBES", TRIMARK_ID)]
    others = notice_packages(notices)
    relations += [(TRIMARK_ID, "CONTAINS", package["SPDXID"]) for package in others]
    relations += [(TRIMARK_ID, "CONTAINS", key[1]) for key in sorted(roots)]
    for key in sorted(selected):
        targets = qt.dependencies.get(key, set()) & selected
        relations += [(key[1], "DEPENDS_ON", target[1]) for target in sorted(targets)]

    for engine in sorted(key for key in roots if qt.packages[key]["name"] == "WebEngineCore"):
        namespace = qt.chromium()
        parts = {key for key in qt.packages if key[0] == namespace}
        pairs = [
            pair for pair in qt.contains[namespace]
            if all((namespace, identifier) in parts for identifier in pair)
        ]
        nested = {target for _, target in pairs}
        relations += [(source, "CONTAINS", target) for source, target in pairs]
        relations += [
            (engine[1], "CONTAINS", key[1]) for key in sorted(parts) if key[1] not in nested
        ]
        selected |= parts

    trimark = {
        "SPDXID": TRIMARK_ID,
        "name": "TriMark",
        "versionInfo": version,
        "supplier": SUPPLIER,
        "downloadLocation": f"git+{REPOSITORY}.git@v{version}",
        "packageFileName": pathlib.Path(artifact).name,
        "checksums": [{"algorithm": "SHA256", "checksumValue": sha256(artifact)}],
        "licenseConcluded": "Apache-2.0",
        "licenseDeclared": "Apache-2.0",
        "copyrightText": "NOASSERTION",
        "filesAnalyzed": False,
        "primaryPackagePurpose": "APPLICATION",
        "externalRefs": [purl(f"pkg:github/Zheng-Bote/trimark@v{version}")],
    }
    packages = [trimark] + others + [copied_package(qt.packages[key]) for key in sorted(selected)]
    identifiers = [package["SPDXID"] for package in packages]
    if len(identifiers) != len(set(identifiers)):
        raise SbomError("two components have the same SPDX identifier")

    used = set(re.findall(r"LicenseRef-[A-Za-z0-9.-]+", json.dumps(packages)))
    licences = {}
    for namespace in sorted({key[0] for key in selected}):
        for entry in qt.licences[namespace]:
            if entry["licenseId"] in used:
                licences.setdefault(entry["licenseId"], entry)
    missing = used - set(licences)
    if missing:
        raise SbomError("no licence text for " + ", ".join(sorted(missing)))

    name = pathlib.Path(artifact).stem
    digest = trimark["checksums"][0]["checksumValue"]
    return {
        "spdxVersion": "SPDX-2.3",
        "dataLicense": "CC0-1.0",
        "SPDXID": "SPDXRef-DOCUMENT",
        "name": name,
        "documentNamespace": f"{REPOSITORY}/spdxdocs/{name}-{uuid.uuid5(uuid.NAMESPACE_URL, digest)}",
        "creationInfo": {
            "created": creation_time(),
            "creators": [SUPPLIER, "Tool: trimark-generate_sbom.py"],
            "comment": "Lists what the disk image contains. The Qt and Chromium entries are"
            " copied from the SPDX documents that The Qt Company ships with Qt. Build tools"
            " and libraries of the operating system are left out.",
        },
        "packages": packages,
        "relationships": [
            {"spdxElementId": source, "relationshipType": kind, "relatedSpdxElement": target}
            for source, kind, target in dict.fromkeys(relations)
        ],
        "hasExtractedLicensingInfos": [licences[key] for key in sorted(licences)],
    }


def main(arguments=None):
    """Command line entry; returns the exit status."""
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--app", required=True, help="deployed TriMark.app")
    parser.add_argument("--artifact", required=True, help="finished disk image")
    parser.add_argument("--qt", required=True, help="Qt prefix with the folder sbom")
    parser.add_argument("--notices", required=True, help="THIRD_PARTY_NOTICES.md")
    parser.add_argument("--output", required=True, help="SPDX JSON file to write")
    options = parser.parse_args(arguments)

    output = pathlib.Path(options.output)
    temporary = output.with_name(output.name + ".tmp")
    try:
        output.unlink(missing_ok=True)
        document = build_document(options.app, options.artifact, options.qt, options.notices)
        temporary.write_text(
            json.dumps(document, indent=1, ensure_ascii=False) + "\n", encoding="utf-8"
        )
        temporary.replace(output)
    except (SbomError, OSError, KeyError, ValueError) as error:
        temporary.unlink(missing_ok=True)
        print(f"error: no bill of materials: {type(error).__name__}: {error}", file=sys.stderr)
        return 1
    print(f"{output.name}: {len(document['packages'])} components")
    return 0


if __name__ == "__main__":
    sys.exit(main())
