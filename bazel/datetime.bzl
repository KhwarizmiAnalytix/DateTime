# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Shared compiler settings for the DateTime library and tests."""
def datetime_copts():
    return select({
        "//bazel:cxx23_windows": ["/std:c++latest", "/Zc:__cplusplus", "/Zc:preprocessor", "/EHsc", "/bigobj"],
        "//bazel:cxx23": ["-std=c++23"],
        "@platforms//os:windows": ["/std:c++20", "/Zc:__cplusplus", "/Zc:preprocessor", "/EHsc", "/bigobj"],
        "//conditions:default": ["-std=c++20", "-Wall", "-Wextra"],
    })
