# SPDX-License-Identifier: Apache-2.0
"""Conan 2 recipe for TriMark's non-Qt dependencies (ADR 0002).

Qt is not managed by Conan. cmark-gfm is not in ConanCenter and comes via
FetchContent (cmake/Dependencies.cmake). Add requirements here only with an ADR.

    conan install . --output-folder=build --build=missing -s compiler.cppstd=23
    cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake ...
"""

from conan import ConanFile
from conan.tools.build import check_min_cppstd


class TriMarkConan(ConanFile):
    name = "trimark"
    license = "Apache-2.0"
    settings = "os", "compiler", "build_type", "arch"
    generators = "CMakeDeps", "CMakeToolchain"

    def validate(self):
        check_min_cppstd(self, "23")

    def requirements(self):
        # No Conan dependencies yet. Candidates for later features, each with
        # its own ADR: yaml-cpp (frontmatter templates), tree-sitter (native
        # syntax highlighting).
        pass
