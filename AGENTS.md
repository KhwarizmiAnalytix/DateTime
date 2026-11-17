# DateTime engineering guidance

DateTime is a standalone C++20/23 library (dates are `std::chrono` based). Public headers live in `include/`,
implementations in `src/`, and unit tests in `Testing/Cxx/`. Preserve the
`datetime` namespace and public API names. Use `DATETIME_API` for exported
functions and the repository's formatter configuration for C++.

Read the relevant shared AI-Engineering rules and skills before changing build,
package, or test behavior. They are guidance; verify commands against this
repository's actual scripts and CMake/Bazel definitions.

- Run `python3 Scripts/setup.py --help`, then use `config.build.test` for CMake.
- Run `python3 Scripts/setup_bazel.py --help`, then use `build.test` for Bazel.
- Check CMake and Bazel independently after changing source/test registration.
- Verify install changes with `Testing/CMake/verify_integration.py`.
- Keep dependency versions pinned in `MODULE.bazel` and `Cmake/DateTimeDependencies.cmake`.
- Preserve per-file license notices and unrelated changes.
- Report commands actually executed, failures, and missing toolchains.

`Testing/Integration/` and `Testing/LegacyPython/` preserve tests for external
Market/PDE components and parent-project Python bindings. They are not part of
the standalone unit suite. Do not claim they passed without those dependencies.
