# DateTime

DateTime is a standalone C++20/23 date, calendar, business-day adjustment,
tenor, day-count and schedule library. Public headers live in `include/`,
implementations in `src/`, and standalone GoogleTest tests in `Testing/Cxx/`.

The build follows the Logging repository's design: setup entry points copied from Logging,
Python helpers under `Scripts/helpers/`, per-target CMake feature modules,
Bzlmod dependencies, relocatable installed packages, and lintrunner adapters.
DateTime keeps its own `datetime` namespace and `DateTime::DateTime` CMake target.

## CMake

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test.release.ninja.clang
python3 Scripts/setup.py config.build.test --shared=OFF --build-dir=build-static
python3 Scripts/setup.py config.build.test.clangtidy.iwyu.cppcheck.coverage.ICECC.SCCACHE.lto
```

Named options override dotted shortcuts. C++ standard shortcuts are `cxx20`
and `cxx23` (C++17 is not supported: dates use `std::chrono` calendar types); `--parallel` and `--jobs` select the build concurrency.
`CMakePresets.json` also provides debug, release, static, asan and coverage presets.
Like Logging, bare dotted commands use Release/Ninja/Clang and create
`build_ninja` with feature suffixes. Use `--build-dir=build` to retain the
previous explicit directory. Executables go under `bin/` and libraries under `lib/`
in the selected build directory.

Like Logging, LTO modes are `off`, `thin`, `full`, `ipo` and `auto`:
`--lto-mode=thin` selects ThinLTO with Clang. Coverage and sanitizers take
precedence and explicitly skip LTO to keep instrumented profiles usable.
Compiler caches are per target: `--cache-backend=none|auto|ccache|sccache|buildcache`.
ICECC takes launcher precedence; verify SCCACHE separately with
`config.build.test.sccache` and a separate `--build-dir`.

After moving a checkout, CMake caches contain obsolete absolute paths. Either
select a fresh `--build-dir`, or preserve the old build and recreate it:

```sh
python3 Scripts/setup.py cleanbuild.config.build.test
```

`cleanbuild` renames a recognized CMake build directory to a timestamped
backup under `.build-backups/`. It refuses source directories and directories without `CMakeCache.txt`.
Dry runs never move or write files.

## Installed and embedded consumers

```sh
python3 Scripts/setup.py install --build-dir=build_ninja --install-prefix=/tmp/datetime-install
python3 Testing/CMake/verify_integration.py --build-dir=build_ninja
```

Use `find_package(DateTime 1.0 CONFIG REQUIRED)` and link `DateTime::DateTime`.
`add_subdirectory(path/to/DateTime)` exposes the same target and leaves the parent
project identity intact. Embedded tests are off by default; enable
`DATETIME_ENABLE_TESTING` when needed. Dependencies remain pinned in
`Cmake/DateTimeDependencies.cmake` and `MODULE.bazel`.

## Bazel

```sh
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test.release.clang --batch --output-root=/tmp/datetime-bazel
python3 Scripts/setup_bazel.py build.test.shared.cxx23 --target=//Testing/Cxx:DateTimeCxxTests
python3 Scripts/setup_bazel.py build --target=//:datetime_pkg_tar
```

`--target` may be repeated. Compiler selection uses Bazel repository environment
flags so its C++ toolchain follows the requested compiler. Lockfiles default to
`error`, matching Logging; intentional dependency updates use
`config --lockfile-mode=update`. Output-root convenience links stay under that
output root. `//:DateTime` selects static/shared linkage, and
`//:datetime_consumer_test` verifies the public API independently of the unit suite.
`coverage` uses Bazel's LCOV support; The copied CMake workflow uses Logging's optional `coverage-tool` package for
coverage reporting; install it before using the `coverage` token. Bazel coverage
uses Logging's LLVM-native collection and LCOV validation.

## Swap schedules

`datetime::schedule` generates accrual, payment, reset and fixing dates from
resolved FpML swap-leg terms, using the existing calendars, BDCs and DCFs.
See the [C++ example, FpML field mapping and supported rules](docs/swap-schedules.md).

## Linting

DateTime uses Logging's `.lintrunner.toml` and `lint_tool.adapters` approach.
Install the pinned tooling in a virtual environment:

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements-lint.txt
python3 Scripts/lint.py --init
python3 Scripts/lint.py --all-files --take CMAKE,CMAKEFORMAT,RUFF,PYFMT,GHA,BAZEL_LINTER
python3 Scripts/lint.py --take CLANGFORMAT,CLANGTIDY src/datetime.cpp
```

On Windows activate `.venv\Scripts\activate` instead. Lintrunner defaults to
changed files; `--all-files` checks the complete configured scope.
`--apply-patches` explicitly applies formatter suggestions. C++ formatting uses
this repository's `.clang-format`, and clang-tidy uses the compilation database.
CMake, Python, Bazel, workflows, and whitespace have their own adapters.
The `lint` and `lint-init` actions are also available from either setup script;
CMake exposes `datetime_lint`. Generated files, dependencies, and preserved
external/legacy tests are excluded. CI runs the build-tool and script checks;
C++ linting can report existing source-style findings.

`Testing/Integration/` and `Testing/LegacyPython/` retain external Market/PDE and
parent Python-binding tests. They require those dependencies and are separate
from the standalone unit suite.

BDC and DCF correctness fixtures can be regenerated using a pinned OpenGamma
Strata reference. The C++ tests run offline; Java/Maven are needed only to
regenerate the fixtures. See [reference tooling, mappings, and coverage
limits](Testing/Reference/strata/README.md).

## License

BSD-3-Clause License

Copyright (c) 2024 QuarismAnalytix

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its
   contributors may be used to endorse or promote products derived from
   this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.

## Author

**QuarismAnalytix**
- GitHub: [@QuarismAnalytix](https://github.com/QuarismAnalytix)
- Organization: [QuarismAnalytix](https://github.com/QuarismAnalytix)
