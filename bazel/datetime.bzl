"""Shared compiler settings for the DateTime library and tests."""
def datetime_copts():
    return select({
        "//bazel:cxx17_windows": ["/std:c++17", "/Zc:__cplusplus", "/EHsc", "/bigobj"],
        "//bazel:cxx23_windows": ["/std:c++latest", "/Zc:__cplusplus", "/EHsc", "/bigobj"],
        "//bazel:cxx17": ["-std=c++17"],
        "//bazel:cxx23": ["-std=c++23"],
        "@platforms//os:windows": ["/std:c++20", "/Zc:__cplusplus", "/EHsc", "/bigobj"],
        "//conditions:default": ["-std=c++20", "-Wall", "-Wextra"],
    })
