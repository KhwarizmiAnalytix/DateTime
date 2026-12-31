# DateTime

[![CI](https://github.com/KhwarizmiAnalytix/DateTime/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/KhwarizmiAnalytix/DateTime/actions/workflows/ci.yml)
[![Coverage](https://codecov.io/gh/KhwarizmiAnalytix/DateTime/branch/main/graph/badge.svg)](https://app.codecov.io/gh/KhwarizmiAnalytix/DateTime)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)](CMakeLists.txt)
[![Platforms: Linux, macOS, Windows](https://img.shields.io/badge/platform-Linux%20%7C%20macOS%20%7C%20Windows-lightgrey.svg)](https://github.com/KhwarizmiAnalytix/DateTime/actions/workflows/ci.yml)
[![License: noncommercial or commercial](https://img.shields.io/badge/license-noncommercial%20%2F%20commercial-blue.svg)](LICENSE)

[Quick start](#cmake) · [Documentation](docs) · [Examples](Examples) · [Issues](https://github.com/KhwarizmiAnalytix/DateTime/issues)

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

On Windows, both setup scripts accept `--bits 32` (x86) and `--bits 64` (x64).
Omitting the option keeps the existing defaults. CMake uses separate
`build-x86` and `build-x64` directories unless you specify `--build-dir`.
For Ninja, use the matching Visual Studio developer prompt with clang-cl or
MSVC. For Visual Studio generators, the flag selects Win32 or x64 directly.
Bazel uses the Windows target platform and the MSVC cross compiler for x86.

```

**Optional Logging.** CMake reuses `Logging::Logging` from the parent project,
then looks for a package with `find_package(Logging CONFIG)`, then tries a
sibling `../Logging` checkout with its Git submodules initialized. Set
`-DKHWARIZMI_LOGGING_SOURCE_DIR=<checkout>` to select a source tree explicitly,
or `-DKHWARIZMI_ENABLE_LOGGING=OFF` to use the standalone implementation.
An enabled installation requires the Logging package on the consumer's
`CMAKE_PREFIX_PATH`.

Failures throw `std::invalid_argument` for a rejected value,
`std::out_of_range`, `std::logic_error` or `std::runtime_error`, with or
without Logging. With Logging, DateTime's error, check and log macros are
Logging's own: the thrown object is also a `logging::exception`, whose
`category()` and `backtrace()` give more detail, and Logging's `LOG_FATAL` mode
terminates instead of throwing.

Bazel uses the sibling checkout's `//:Logging` target when available. Use
`--repo_env=KHWARIZMI_LOGGING_SOURCE_DIR=<checkout>` for another checkout or
`--repo_env=KHWARIZMI_ENABLE_LOGGING=OFF` for the fallback. Bazel packages
built with Logging also require its CMake package when installed.

powershell
python Scripts/setup.py config.build.test.release --bits 32
python Scripts/setup_bazel.py build.test.release --bits 64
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

## Date calendars, business-day conventions and day-count fractions

DateTime separates calendar and date-adjustment rules:

- `datetime::date` is a calendar day plus an optional time of day in whole
  seconds. It converts from `std::chrono::year_month_day`, keeps the clock
  through calendar arithmetic, and supports string parsing. Day-count
  fractions and holiday calendars use the calendar day only.
- `datetime::calendar` determines weekends and holidays.
  `datetime::calendar_single` combines a `datetime::weekend_enum` with holiday
  dates; `datetime::calendar_sequence` combines multiple calendars so a date
  must be a business day in every one of them, and `datetime::calendar_union`
  combines them so a date is a business day if it is one in any of them.
- `datetime::business_day_convention` moves dates according to
  `datetime::business_day_convention_enum` and/or a registered holiday calendar.
- `datetime::day_count_fraction` calculates the year fraction between two
  dates using `datetime::day_count_fraction_enum`.

```cpp
#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "day_count_fraction/day_count_fraction.h"

namespace dt = datetime;

auto calendar = dt::util::make_ptr_const<dt::calendar_single>(
    dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY));
dt::calendar_registry::register_calendar("MY_CALENDAR", calendar);

const dt::date start(2024, 1, 31);
const dt::date end(2024, 7, 31);

const dt::day_count_fraction act360(
    dt::day_count_fraction_enum::ACT_360, calendar);
double year_fraction = act360.fraction(start, end);

const auto convention =
    dt::business_day_convention::from_string("MODFOLLOWING,MY_CALENDAR");
dt::date adjusted = convention->adjust(dt::date(2024, 8, 31));
```

### Excel serial dates in C++

Construct a `datetime::date` explicitly from a serial in Excel's 1900 date
system. The fractional part represents time and rounds to the nearest
whole second within the same day.

```cpp
const datetime::date christmas(46381.0);  // 2026-12-25 00:00:00
const datetime::date noon(46381.5);       // 2026-12-25 12:00:00
```

The constructor throws `std::invalid_argument` for non-finite values,
serials outside `[1, 2958466)` and serials in `[60, 61)`, which represent
the fictitious 1900-02-29.

### Date and tenor arguments in Python and Excel

Where a function expects a date, pass an Excel serial, including a fractional
day, or text accepted by `date::from_string`. Supported formats include
`2026-12-25`, `2026-12-25T12:00:00`, `25Dec2026`, `Dec2026` (the first of
the month), `BOCT27` and `EOCT27`. Python also accepts `datetime.date`.
Pass tenors as strings. Binding date results contain only the calendar day.

```python
from khwarizmi.datetime import BusinessDayConvention

imm = BusinessDayConvention("IMM")
imm.roll("2026-12-25", "3M")  # datetime.date(2027, 3, 17)
imm.roll(46381.5, "3M")       # same IMM date
```

In Excel, the text of a convention stands for the convention, so
`=DT.BUSINESS_DAY_CONVENTION.ROLL("IMM","2026-12-25","3M")` works as it is. To make the
convention once, put `=DT.BUSINESS_DAY_CONVENTION.FROM_STRING("IMM")` in A1 and use
`=DT.BUSINESS_DAY_CONVENTION.ROLL(A1,"2026-12-25","3M")` in other cells.

### Market tenors

See the [tenor reference](docs/tenors.md) for every supported label, futures month code, central bank ID and date rule.

Use [`datetime::tenor`](include/tenor/tenor.h) for D, B, W, M and Y durations. Migrate market
strings previously passed to `tenor` to [market_tenor](include/tenor/market_tenor.h).
The mixed parser also accepts durations. It rejects an empty input and
bare month names such as `OCT`.

| Input | Type and interpretation |
| --- | --- |
| `3M`, `-2B` | Duration, formatted as `3m`, `-2b` |
| `ON`, `TN`, `SN`, `SPOT` | Settlement with a supplied joint calendar and spot lag. Slash aliases such as `O/N` are accepted. |
| `0IM`, `+1IM`, `-2IM` | Signed IMM month offset. Zero selects the reference month. |
| `H27`, `MAR27` | March 2027 futures contract month, formatted as `H27` |
| `DEC27`, `Z27` | December 2027 futures contract month, formatted as `Z27` |
| `BOCT`, `EOCT` | First or last calendar day of October in a caller-supplied year |
| `1ECB`, `-1ECB`, `3CB[2]` | [Policy decisions](docs/central-bank-tenors.md) from a supplied calendar |

In Python, Java and C# a `tenor` is a string and `MarketTenor` is made from one. In Excel, a cell
that holds `3M`, `1ECB`, `Z27` or `2IM` is read as a market tenor wherever one is expected, for
example `=DT.MARKET_TENOR.TO_STRING("1ECB")`. `DT.MARKET_TENOR.FROM_STRING` is only needed to make one
handle that many cells share.

Parse fixed dates with `date::start_fwd` or `date::from_string`. For example,
`BOCT27` and `EOCT27` yield 1 and 31 October 2027 before holiday adjustment.
The market tenor parser rejects both fixed dates.

Two-digit years cover 2000–2099. Futures codes use `FGHJKMNQUVXZ` for
January through December. A contract month alone cannot determine a product's
expiry or delivery date. Market codes are case-insensitive.

```cpp
#include "business_day_convention/business_day_convention.h"
#include "tenor/market_tenor.h"

const datetime::market_tenor contract("DEC27");
const int year = contract.year();   // 2027
const int month = contract.month(); // 12

const auto first = datetime::date::start_fwd("BOCT27");
const auto last = datetime::market_tenor("EOCT").month_boundary(2027);
const datetime::date base(2027, 1, 31);
const auto shifted = base + datetime::tenor("1M"); // February 28
const auto imm = datetime::business_day_convention::from_string("IMM");
const auto rolled = imm->roll(base, datetime::market_tenor("1IM")); // February 17
```

An IMM offset such as `1IM` requires an explicit IMM convention.
`IMM` selects the third Wednesday of the target month. `IMMCDS`, `IMMAUD`,
`IMMCAD` and `IMMNZD` apply their own rules. Other conventions throw
`std::invalid_argument` for IMM offsets. Ordinary durations still use
the usual `roll(base, tenor)` rules.

In Excel, use `=DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR("IMM","2027-01-31","1IM")`.
Use `imm_tenor::months()` to pass only the month shift to a schedule offset.

```cpp
const calendar_dates decisions({date(2027, 2, 4), date(2027, 3, 18)});
const auto next_ecb = market_tenor("1ECB").meeting_date(date(2027, 2, 4), 2, decisions);
assert(next_ecb == date(2027, 3, 18));
```

Python, Java, C# and Excel make the dates with `CalendarDates`, from a sorted list, and pass
them to `meeting_date`.

### Date calendars

Create a single calendar with a weekend rule and optional holiday dates:

```cpp
const auto calendar = dt::util::make_ptr_const<dt::calendar_single>(
    dt::calendar_single(
        dt::weekend_enum::SATURDAY_SUNDAY,
        {dt::date(2024, 1, 1), dt::date(2024, 12, 25)}));
```

The weekend enum includes `NONE`, `SATURDAY`, `SUNDAY`,
`SATURDAY_SUNDAY`, `FRIDAY_SATURDAY`, `THURSDAY_FRIDAY`,
`FRIDAY_SATURDAY_SUNDAY`, `THURSDAY_FRIDAY_SATURDAY`,
`THURSDAY_FRIDAY_SUNDAY`, and `THURSDAY_FRIDAY_SATURDAY_SUNDAY`.
Register named calendars with `calendar_registry::register_calendar` (and remove
them with `unregister_calendar`); the
convention factory combines them with `+` (a business day in every calendar,
`"MODFOLLOWING,GBLO+USNY"`) or `~` (a business day in any calendar,
`"MODFOLLOWING,GBLO~USNY"`), as Strata's calendar identifiers. Calendar operations include
`is_business_day`, `next_business_day`, `previous_business_day`,
`add_business_days`, and half-open business-day counts in
`[from_date, to_date)`.

#### Generate holiday dates from a script

`calendar_generator` parses a script once. Call `generate(start_year, end_year)`
for sorted, unique dates in those calendar years, including both endpoints.
The following example defines a custom calendar.

```cpp
#include "calendar/calendar_generator.h"

namespace dt = datetime;
const auto weekend = dt::weekend_enum::SATURDAY_SUNDAY;
const dt::calendar_generator rules(R"(
    fixed 01-01 following   # New Year
    nth 3 Mon 1             # Third Monday in January
    easter -2               # Good Friday
    easter +1               # Easter Monday
    last Mon 5              # Last Monday in May
    fixed 12-25 following
    fixed 12-26 following
    exclude 2026-05-25      # Move this year's May closure
    date 2026-05-29
)", weekend);
const auto holidays = rules.generate(2025, 2030);
const dt::calendar_single calendar(weekend, holidays);
```

The generator is C++ only. Python, Java, C# and Excel see one calendar class, `Calendar`:
`Calendar.from_holidays(weekend, holidays)` makes a calendar from a weekend and a list of
holidays, `register_calendar`, `unregister_calendar` and `is_registered` manage the registry,
and `Calendar.from_string("GBLO+USNY~JPTO")` combines registered calendars (`+` closes a day
closed in any of them, `~` only a day closed in all of them).

```python
from datetime import date
import khwarizmi.datetime as kdt

holidays = [date(2023, 1, 2), date(2023, 4, 7), date(2023, 5, 29)]
kdt.Calendar.register_calendar("MINE", kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, holidays))
calendar = kdt.Calendar.from_string("MINE")
assert not calendar.is_business_day(date(2023, 4, 7))
```

**Coverage.** `Calendar.with_coverage(calendar, first_date, last_date)` states the dates the
holidays are known for. An answer that depends on a day outside them raises an error instead of
taking an unknown holiday for an open day. A calendar without coverage answers for any date.
The range applies to the calendar used on its own: a combination such as `"GBLO+USNY"` takes its
members' holidays to cover every date and does not check their ranges.

**Reloading.** `Calendar.register_calendars(names, calendars)` registers several calendars at
once. `from_string` reads the names of one expression together, so `"GBLO+USNY"` never mixes a
calendar from before a reload with one from after it.

Use one rule per line. Keywords and English weekdays are case insensitive.
Weekdays accept full names or three-letter abbreviations. Months run from
1 to 12 and `nth` takes an occurrence from 1 to 5. Missing occurrences and
February 29 in non-leap years are skipped. `easter` uses Gregorian Easter
Sunday with an optional offset of −365 to 365 calendar days.

Annual rules keep the original date unless you add `following`, `preceding`
or `nearest`. These move weekend holidays to the next, previous or closest
free day respectively. Ties go forward. The default weekend is Saturday
and Sunday. Explicit `date` closures and unshifted holidays take priority,
then substitutes are assigned in original date order. A substitute is
included in the year it lands in. `exclude` removes a final date and does
not change the calendar's weekend rule.

### Business-day conventions

Use `business_day_convention::from_string` for FpML names and the library's
roll conventions. Calendar-adjusting conventions require a registered calendar
name, for example `"FOLLOWING,GBLO"` or `"MODFOLLOWING,GBLO+USNY"`.

Common conventions include `UNADJUSTED`/`NONE`, `FOLLOWING`, `PRECEDING`,
`MODIFIED_FOLLOWING`/`MODFOLLOWING`, `MODIFIED_PRECEDING`/`MODPRECEDING`,
`MODIFIED_FOLLOWING_BI_MONTHLY` (Strata `ModifiedFollowingBiMonthly`, no FpML code),
`NEAREST`/`NEAREST_FOLLOWING`, `NEAREST_PRECEDING`, `FIRST_DAY`,
`FIRST_BUSINESS_DAY`, `FRN`, `SFE` and `TBILL`.

Use `EOM` for the last calendar day of the month (`LAST_DAY`) or `EOM,GBLO`
for the last business day on the registered GBLO calendar (`LAST_BUSINESS_DAY`).

Special roll conventions include `(15)` or the bare FpML day `15`,
`(3,FRIDAY)` for the third Friday, `(LAST_FRIDAY)`, `MON` for the same or
next Monday, and sequences such as `"(15) & (LAST_FRIDAY)"`. FpML IMM rolls
include `IMM`, `IMMCAD`, `IMMAUD`, `IMMNZD`, and `IMMCDS`.

The enum `datetime::business_day_convention_enum` exposes these conventions
for C++ configuration. Its names use `UPPER_SNAKE_CASE`; the convention
factory also accepts case-insensitive FpML and project-specific strings.
The bindings do not expose the enum: Python, Java, C# and Excel make a convention from its text,
`BusinessDayConvention("FOLLOWING,GBLO")`, with the calendar registered under its name; see
[the bindings section](docs/business-day-conventions.md#from-python-java-c-and-excel).

### Day-count fractions

Construct `day_count_fraction` from a
`day_count_fraction_enum` and, when the selected rule counts business days,
an optional holiday calendar:

```cpp
day_count_fraction act365(day_count_fraction_enum::ACT_365);
day_count_fraction business252(day_count_fraction_enum::BUS_252, calendar);

double value = act365.fraction(start, end);
```

Supported families include actual-day fractions (`ACT_365`, `ACT_360`,
`ACT_ACT`, `ACT_ACT_AFB`, `ACT_ACT_YEAR`, `ACT_ACT_ICMA`, `ACT_365_A`, `ACT_365L`,
`ACT_364`, `ACT_29`, `ACT_365_25`, `ACT_1230D`), fixed 30/360 rules (`B_30_360`,
`B_30E_360`, `B_30E_360_ISDA`, `B_30G_360`, `B_30U_360`,
`B_30U_360_NOEOM`, `B_30_360_1`, `ISMA`), business-day and no-leap rules
(`BUS_252`, `NL_365`, `NL_360`), and fixed numerators such as `B_1_1`,
`B_1_2`, `B_1_4`, and `FIXED_360`.

`day_count_fraction::fraction(start, end)` returns the year fraction.
`day_count_fraction::from_string` accepts FpML names such as
`"Actual365Fixed"`, `"ACT/360"`, `"ACT/ACT.ISDA"`, `"30/360"`,
`"30E/360"`, and `"BUS/252,BRBD"`: BUS/252 names its registered calendar after a comma,
as a `calendar_registry` expression. `to_string` returns the canonical name and, for BUS/252,
the calendar's own `calendar::to_string()` (its registered name, or the expression
`calendar_registry::from_string` built it from), so `from_string(to_string())` rebuilds it. Python, Java, C# and
Excel make a day count from this text only: `DayCountFraction("ACT/360")`,
`DayCountFraction("BUS/252,BRBD")`; `to_string()` gives the text back. `day_count_fraction_enum`, the enum constructor and `type()` are C++ only. The same goes
for `tenor_unit_enum`, `market_tenor_kind_enum` and `market_tenor::kind()`: `weekend_enum` is the only
enum the bindings expose. ACT/ACT ICMA aliases are recognized, but they do not supply
coupon-schedule semantics in the two-date API. ACT/ACT.ICMA now has a distinct
ACT_ACT_ICMA basis requiring coupon context; the schedule supplies this context.
The legacy ISMA basis remains 30E/360 under the name ISMA30E/360.

For the complete rule definitions and accepted string forms, see:

- [Business-day conventions](docs/business-day-conventions.md)
- [Day-count fractions](docs/day-count-fractions.md)
- [Building binding packages](docs/binding-packages.md) covers generating
  DateTime's Python wheel.
- [Documentation overview](docs/documentation-overview.md) explains how to
  generate a Markdown API reference and where to find the Python type stubs.
- [Code comments and calculation guidance](docs/code-comments-and-calculations.md)

Use [calendar_dates](docs/central-bank-tenors.md) to select events from a
sorted list of dates. For example, `events.relative_date(reference_date, 1)`
returns the next event after a reference date in the list.

## Language bindings

`bindings` (or `binding`) in either setup script triggers XBind, which must be installed
in the Python that runs the script (`pip install -e "<XBind>[build]"`).
Binding tests require an XBind installation that provides `xbind_add_binding_tests`.
Older installations can report the same version without providing this command. Use `python -m xbind cmake-dir`
to check the package location and pass it as `-DXBind_DIR=<path>` when
reusing a build directory configured with an older package. On Windows, set
`XBIND_LIBCLANG` to LLVM's `libclang.dll`.

Bindings are off by default. When on, they cover Python, Java and the Excel add-in; compiling
the Java archive needs JDK 21 or later (`JAVA_HOME`). To build fewer, set
`DATETIME_BINDINGS_LANGUAGES`, for example `-DDATETIME_BINDINGS_LANGUAGES=python`.
An existing build folder keeps its cached list.

```sh
python3 Scripts/setup.py config.build.bindings       # generate and compile
python3 Scripts/setup.py config.build.bindings.test  # ... and test every language
python3 Scripts/setup_bazel.py bindings              # generate only
```

Use `--cxx`, `--python`, `--java` or `--excel` to select which parts to build and
test. You can combine flags. A binding flag enables bindings automatically.
`--cxx` alone disables them. `--csharp` builds the C# assembly and its checks; it needs a .NET 8 or
later runtime and a C# compiler (a .NET SDK or Visual Studio), and the default language list leaves
it out. Bazel does not generate C#, so `setup_bazel.py --csharp` stops with an error.

```sh
python Scripts/setup.py config.build.test --python
python Scripts/setup.py config.build.bindings.test --cxx --java --excel
python Scripts/setup.py test --java
python Scripts/setup_bazel.py bindings --python --excel
```

`config` saves the selection in the build folder. Without `config`, select
from the languages already configured in that folder. Use `--build-dir`
to point to an existing build. `--test-filter` and `--test-label` narrow
the selected tests further. Bazel can generate binding sources and run
native tests. Use the CMake setup script for binding tests.

With `test`, ctest runs the binding tests with the C++ tests: XBind's
`xbind_add_binding_tests(DateTime)` adds one per test file of each language built.
`DateTime.bindings.python` runs pytest on `Testing/Python` (needs pytest),
`DateTime.bindings.java.DateTimeJavaCheck` runs `Testing/Java`,
`DateTime.bindings.csharp.DateTimeCSharpCheck` runs `Testing/CSharp`, and
`DateTime.bindings.excel.check_dt_excel` runs the add-in in XBind's mock Excel host. In a
static 64-bit Windows build with Excel installed, `DateTime.bindings.excel_app` also runs the
spreadsheets of `Testing/Excel/spreadsheets` in Excel (`-DXBIND_TEST_EXCEL_APP=OFF` leaves
it out). `ctest -L bindings` runs these only. Under ctest a Python module that does not import
fails instead of skipping.

With CMake, the Python module is built in the build tree. Bazel has no rules that compile
bindings, so `setup_bazel.py` writes `api.json` and the generated sources under
`build-bazel-bindings/` (`--bindings-dir` to change it), using Bazel's include paths and
defines. It combines with other actions, as in `config.build.bindings`.

## Build and debug from Python

`datetimepython` is a Python interpreter built with the library, for debugging a script into the
C++ (as `vtkpython` is used in VTK). It takes the same arguments as `python`. It needs sibling
checkouts of `XBind`, Python 3.10 or later with its development files, a C++20 compiler and
libclang. The commands are for Windows (PowerShell, clang-cl and Ninja); on Linux and macOS,
drop the two compiler options and `XBIND_LIBCLANG`, use `/` in paths and `:` between
`PYTHONPATH` entries.

### Build

From the DateTime checkout:

```powershell
python -m pip install -e "../XBind[build]" pytest   # once
cmake -S bindings -B build-debug `
  -G Ninja -DCMAKE_BUILD_TYPE=Debug -DBINDINGS_LANGUAGES=python `
  -DCMAKE_C_COMPILER=clang-cl -DCMAKE_CXX_COMPILER=clang-cl `
  -DXBIND_LIBCLANG=C:/LLVM/bin/libclang.dll
cmake --build build-debug --target datetimepython
```

### Run

```powershell
build-debug\datetimepython.exe script.py
build-debug\datetimepython.exe -m pytest Testing\Python   # needs pytest
```

A script to try, with a breakpoint in `src/day_count_fraction/day_count_fraction.cpp`:

```python
import datetime as dt
import khwarizmi.datetime as kdt

day_count = kdt.DayCountFraction("ACT/360")
print(day_count.fraction(dt.date(2026, 1, 15), dt.date(2026, 7, 15)))
```

### Debug

A breakpoint in a `.cpp` file stays pending until the script imports the module. While stopped
in C++, `python_stack()` prints the Python line that led there.

**VS Code** with the CodeLLDB extension: add this to `.vscode/launch.json`, set a breakpoint in
a `.cpp` file (or a function breakpoint on `datetime::day_count_fraction::fraction`), open the
Python script and press F5. Evaluate `python_stack()` in the Debug Console. On Linux and macOS,
drop `.exe`.

```json
{
  "version": "0.2.0",
  "configurations": [{
    "name": "datetimepython: current file",
    "type": "lldb",
    "request": "launch",
    "program": "${workspaceFolder}/build-debug/datetimepython.exe",
    "args": ["${file}"],
    "cwd": "${workspaceFolder}"
  }]
}
```

**Visual Studio**: run `devenv /debugexe build-debug\datetimepython.exe script.py`, open the
`.cpp` file, set the breakpoint and press F5. Call `python_stack()` in the Immediate window.

**Linux and macOS**: `lldb -- build-debug/datetimepython script.py` (or `gdb --args`).

To stop where the C++ throws, and for more, see XBind's
[debugging guide](https://github.com/KhwarizmiAnalytix/XBind/blob/main/docs/debugging.md).

## Bazel

```sh
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test.release.clang --batch --output-root=/tmp/datetime-bazel
python3 Scripts/setup_bazel.py build.test.shared.cxx23 --target=//Testing/Cxx:DateTimeCxxTests
python3 Scripts/setup_bazel.py build --target=//:datetime_pkg_tar
```

Bazel also accepts the analysis and launcher feature tokens:

```sh
ICECC=disable python3 Scripts/setup_bazel.py \
  build.test.clangtidy.iwyu.cppcheck.coverage.ICECC.SCCACHE.lto.config \
  --batch --output-root=/tmp/datetime-bazel --jobs=4
```

Clang-tidy, IWYU and cppcheck run over first-party library compilation commands
extracted from Bazel's action graph. Reports and `compile_commands.json` are
written to `build-bazel-analysis/` (override with `--analysis-dir`). IWYU searches
Bazel's dependency include paths before the selected compiler's system headers.
Compiler/parser errors and the repository's clang-tidy errors fail the command;
nonfatal tool suggestions remain in the reports. A missing requested tool is an error.

As in CMake, coverage/sanitizers disable LTO and ICECC takes precedence over
SCCACHE; use a separate run without ICECC to exercise SCCACHE. Launcher wrappers
preserve the selected C/C++ drivers, launch only first-party compilations, and
bypass dependency compilation and linking. `ICECC=disable` is forwarded to
compiler actions and selects ICECC's documented local mode without contacting
workers. Omit it only when using an explicitly trusted ICECC cluster.
When coverage is requested it performs the instrumented build and test run;
the helper then writes LCOV and optional HTML reports. LLVM macro coverage may
refer to an EOF+1 boundary in generated fixture includes; HTML generation
tolerates that range diagnostic while retaining the LCOV report.

`REPO.bazel` excludes `build-*`, `build_*`, and `cmake-build-*` directories from
recursive target discovery, so generated build trees and in-repository Bazel
caches do not become packages under `//...`.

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
The public API lives under `include/schedule/`; include `schedule/schedule.h`
and pass the constructor the leg's accrual rules, dates and optional conventions.
Every argument is stated except `max_periods`, which has a default.
Optional FX resets add independent fixing dates per payment period and principal
exchange events for MTM cross-currency schedules. Amounts and valuation belong
to the caller.
The resolved schedule API additionally supports payment stubs and all FpML payment
anchor types, relative-date chains, daily/weekly reset observations and cut-offs,
calculation-period FX resets, independent principal settlement dates, compounding
subperiods and schedule-dependent day counts. These controls target FpML 5.13
Confirmation date terms. The optional `DateTime::Fpml` component converts FpML
codes and standalone adjustment sections. Callers supply resolved schedule
parameters; DateTime does not read a Confirmation document.
See the [C++ example, FpML field mapping and supported rules](docs/swap-schedules.md).

## Linting

DateTime uses Logging's `.lintrunner.toml` and `lint_tool.adapters` approach,
with 33 checks for C++, CMake, Python, Bazel, workflows, shell scripts,
whitespace, spelling, EditorConfig, and project metadata.
Install the pinned tooling in a virtual environment:

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r requirements-lint.txt
python3 Scripts/lint.py --init
python3 Scripts/lint.py --all-files --take CMAKE,CMAKEFORMAT,CMAKE_MINIMUM_REQUIRED,RUFF,PYFMT,IMPORT_LINTER,PYPROJECT,GHA,BAZEL_LINTER,LINTRUNNER_VERSION
python3 Scripts/lint.py --all-files --take MYPY
python3 Scripts/lint.py --all-files --take MYPYSTRICT
python3 Scripts/lint.py --all-files --take PYREFLY,IMPORT_LINTER
python3 Scripts/lint.py --take CLANGFORMAT,CLANGTIDY src/date.cpp
```

On Windows activate `.venv\Scripts\activate` instead. Lintrunner defaults to
changed files; `--all-files` checks the complete configured scope.
`--apply-patches` explicitly applies formatter suggestions. C++ formatting uses
this repository's `.clang-format`, and clang-tidy uses the compilation database.
Python typing uses `mypy.ini`, `mypy-strict.ini`, and `pyrefly.toml`;
Pyrefly checks the configured project scope even when individual paths are given.
Run `MYPY` and `MYPYSTRICT` separately locally: the pinned adapter shares one
`dmypy` daemon between configurations, which can race during simultaneous runs.
`lintrunner init` installs pinned adapter tools and downloads actionlint using
lint-tool's platform manifest. `clang-tidy` must be installed separately.
Logging's logger-facade rule is omitted. `COPYRIGHT` and `PYPIDEP` remain
configured in `.lintrunner.toml`.
The `lint` and `lint-init` actions are also available from either setup script;
CMake exposes `datetime_lint`. Generated files, dependencies, and preserved
external/legacy tests are excluded. CI runs the build-tool and script checks;
C++ linting and the additional Python, spelling, and suppression checks can
report existing findings. Running `python3 Scripts/lint.py --all-files` enables
all configured checks and requires a compilation database for clang-tidy.

The standalone suite includes the calendar and schedule tests in
`Testing/Integration/`. They use explicit holiday rules and swap conventions.
The earlier tests for parent-project models and Market data are available at
`9955a69`. The tests in `Testing/LegacyPython/` still need the parent bindings.

The CTest `datetime.xbench` compares day counts, business days, rolls and schedules with
OpenGamma Strata 2.12.78, in C++ and Python, and times every case. It needs
[XBench](https://github.com/KhwarizmiAnalytix/XBench) and runs offline. See
[the cases, mappings and what is left out](Testing/Reference/xbench/README.md).

## Profiling

Tracing is off by default. With tests enabled, point `PROFILER_PREFIX` at
a shared KhwarizmiAnalytix Profiler installation (native CPU backend).
The driver builds a ten-year quarterly schedule with resets and semiannual payments.
See the [schedule measurements](docs/performance-review.md#schedule-resolution-and-pricing-on-macos).

```sh
cmake -S . -B build-profile -DCMAKE_BUILD_TYPE=Release \
  -DKHWARIZMI_ENABLE_PROFILER=ON -DCMAKE_PREFIX_PATH="$PROFILER_PREFIX"
cmake --build build-profile --target ProfileDateTime
ctest --test-dir build-profile -L Profiler --output-on-failure
```

Open `build-profile/profiles/DateTime.json` in a Chrome trace viewer.
The adjacent CSV contains event timings. For Bazel, run
`bazelisk run -c opt --config=profile --repo_env=PROFILER_PREFIX="$PROFILER_PREFIX" //Testing/Cxx:ProfileDateTime -- "$PWD/build-profile/profiles"`.
Use an absolute installation path with headers in `include` and libraries in `lib`.

For allocation counts, configure a separate static test build with XBench
available and tracing off. Run the diagnostic independently of the regression suite.

```sh
cmake -S . -B build-alloc -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF
cmake --build build-alloc --target ProfileDateTimeAllocations
XBENCH_OUTPUT="$PWD/build-alloc/allocations.json" build-alloc/bin/ProfileDateTimeAllocations
```

## Related projects

- [Market](https://github.com/KhwarizmiAnalytix/Market): curves, fixings and rate indices
- [Instruments](https://github.com/KhwarizmiAnalytix/Instruments): interest-rate instruments

## License

<!-- license:begin (managed by lint-tool license) -->
Dual licensed:

- **Free for noncommercial use**, including research, study and academic work, under [PolyForm-Noncommercial-1.0.0](LICENSE).
- **Commercial use requires a commercial licence** from XSigma: <licensing@xsigma.co.uk>.

Third-party material keeps its own licence.
<!-- license:end -->

## Author

Developed and maintained by [KhwarizmiAnalytix](https://github.com/KhwarizmiAnalytix).
