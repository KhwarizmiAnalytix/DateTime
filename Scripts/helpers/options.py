# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""DateTime options adapted from Logging's public option registry."""

from typing import TypedDict


class _RequiredOption(TypedDict):
    name: str
    cache: str
    kind: str


class Option(_RequiredOption, total=False):
    """One named setup option and the CMake cache variable it sets."""

    choices: list[str]


OPTIONS: list[Option] = [
    {"name": "shared", "cache": "BUILD_SHARED_LIBS", "kind": "bool"},
    {
        "name": "compile-commands",
        "cache": "CMAKE_EXPORT_COMPILE_COMMANDS",
        "kind": "bool",
    },
    {
        "name": "install-includedir",
        "cache": "CMAKE_INSTALL_INCLUDEDIR",
        "kind": "string",
    },
    {"name": "install-libdir", "cache": "CMAKE_INSTALL_LIBDIR", "kind": "string"},
    {"name": "prefix-path", "cache": "CMAKE_PREFIX_PATH", "kind": "string"},
    {
        "name": "cache-backend",
        "cache": "DATETIME_CACHE_BACKEND",
        "kind": "enum",
        "choices": ["none", "auto", "ccache", "sccache", "buildcache"],
    },
    {
        "name": "cxx-standard",
        "cache": "DATETIME_CXX_STANDARD",
        "kind": "string",
        "choices": ["17", "20", "23"],
    },
    {"name": "cache", "cache": "DATETIME_ENABLE_CACHE", "kind": "bool"},
    {"name": "clangtidy", "cache": "DATETIME_ENABLE_CLANGTIDY", "kind": "bool"},
    {"name": "coverage", "cache": "DATETIME_ENABLE_COVERAGE", "kind": "bool"},
    {"name": "examples", "cache": "DATETIME_ENABLE_EXAMPLES", "kind": "bool"},
    {"name": "bindings", "cache": "DATETIME_ENABLE_BINDINGS", "kind": "bool"},
    {"name": "fix", "cache": "DATETIME_ENABLE_FIX", "kind": "bool"},
    {"name": "icecc", "cache": "DATETIME_ENABLE_ICECC", "kind": "bool"},
    {"name": "iwyu", "cache": "DATETIME_ENABLE_IWYU", "kind": "bool"},
    {"name": "sanitizer", "cache": "DATETIME_ENABLE_SANITIZER", "kind": "bool"},
    {"name": "testing", "cache": "DATETIME_ENABLE_TESTING", "kind": "bool"},
    {
        "name": "lto-mode",
        "cache": "DATETIME_LTO_MODE",
        "kind": "enum",
        "choices": ["off", "thin", "full", "ipo", "auto"],
    },
    {"name": "sanitizer-types", "cache": "DATETIME_SANITIZER_TYPE", "kind": "string"},
]


BOOLEAN_OPTIONS = {
    "testing": "ON",
    "examples": "OFF",
    "bindings": "OFF",
    "shared": "ON",
    "cache": "ON",
    "sanitizer": "OFF",
    "coverage": "OFF",
    "clangtidy": "OFF",
    "fix": "OFF",
    "iwyu": "OFF",
    "icecc": "OFF",
    "lto": "OFF",
}
