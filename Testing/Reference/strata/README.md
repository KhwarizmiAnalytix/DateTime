# Strata correctness reference

`Scripts/strata_reference.py` runs the real OpenGamma Strata JVM library to
generate checked-in inputs and expected results for
`Testing/Cxx/TestStrataReference.cpp`. These are correctness benchmarks; this
tool does not measure execution speed. DateTime is never used to calculate the
expected answers.

The oracle is pinned to `com.opengamma.strata:strata-basics:2.12.78` in
[`pom.xml`](pom.xml). The generator checks the loaded jar's version before
writing results. See the [release source](https://github.com/OpenGamma/Strata/tree/v2.12.78),
[day-count API](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/DayCounts.html),
and [business-day API](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/BusinessDayConventions.html).
Java and Maven are optional developer tools, outside the CMake/Bazel dependency
graph. Ordinary C++ builds and tests use the fixtures offline.
FX-reset fixtures additionally use `strata-product` at the same pinned version.
Both packages' loaded runtime versions are checked before writing fixtures.

## Generate and verify

Install JDK 17+ and Maven 3.9+, then run from the repository root:

```sh
python3 Scripts/strata_reference.py --help
python3 Scripts/strata_reference.py
python3 Scripts/strata_reference.py --check
# Once dependencies have been downloaded:
python3 Scripts/strata_reference.py --check --offline
```

Use `--java-home /path/to/jdk` and `--maven /path/to/mvn` for tools outside PATH.
Downloads and compiled classes live in ignored `build-strata/`; `--build-dir`
changes that location. `--output-dir` selects an alternative fixture directory.
`--check` regenerates into a temporary directory and returns 1 with a unified
diff if any fixture differs, including missing fixtures. JVM/Maven failures
return nonzero without replacing checked-in results.

The generator uses fixed edge cases and `java.util.Random(20261121L)`.
It writes UTF-8, stable LF newlines, no timestamps, and round-trippable decimal
doubles. The `.inc` files are readable C++ macro rows, included directly in the
test executable; no runtime file paths or CSV parser are required.

## Run the C++ comparisons

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test --build-dir build-strata-cmake
# Reference tests only, after building:
build-strata-cmake/bin/DateTimeCxxTests '--gtest_filter=StrataReference.*'

python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test --target //Testing/Cxx:DateTimeCxxTests
```

On Windows use the corresponding built executable path. Both build systems
discover the new test source; Bazel explicitly declares the fixture inputs.
Date comparisons are exact. DCF comparisons allow
`32 * double_epsilon * max(1, abs(expected))`, accommodating rounding in a few
arithmetic operations while remaining far below a one-day convention error.

The BDC/DCF fixtures contain 14,680 rows: 3,900 DCF and 10,780 BDC. Their suite has
30 enabled tests checking every row. There are no disabled reference tests or
excluded compatibility categories.

The schedule extension adds 13 scenarios with 43 generated period rows in
`schedules.inc`, compared by `StrataReference.SwapSchedules`. They cover regular,
initial/final/both-stub, EOM/day/IMM/weekday, term and daily/weekly schedules,
including adjusted accruals, year fractions and business-day payment/fixing
offsets. Expected dates come from Strata's actual `PeriodicSchedule` and
`DaysAdjustment` APIs. See [swap schedule generation](../../../docs/swap-schedules.md).

The FX extension adds 43 scenarios (178 accrual, 162 payment and 222 exchange
rows) in `fx_schedules.inc`, checked by
`StrataReference.FxResetSchedules`. `FxScheduleReference.java` resolves real
`RateCalculationSwapLeg` objects with `FxResetCalculation`, `NotionalSchedule`
and `PaymentSchedule`, then exports accrual/rate fixing dates, payment groups,
FX fixing dates and every principal exchange event. It exercises all seven
nonempty exchange-flag combinations with start/end FX anchors and known/observed
initial notionals, grouped/term payments, short/long initial/final stubs,
positive/negative/zero business/calendar-day offsets and payment in advance.
The constant-notional case checks that intermediate exchanges are omitted.
Accrual, coupon and FX calendars are explicit and different, including holidays
and a Friday/Saturday FX weekend; no market-calendar data are assumed.

Each exported principal event is matched to its payment period using Strata's
actual FX observation. Interim return/reset events remain separate and retain
their respective fixing dates. Tests compare dates and indices exactly and
verify that every generated row and every DateTime output is checked.
This validates schedule dates and event linkage, not FX conversion, cashflow
amounts, netting, pricing or arbitrary FpML relative-date references. The custom
interim exchange offset is covered by a separate deterministic C++ test; Strata's
resolved swap legs use the preceding coupon date without that extra offset.

To save the full comparison as JSON:

```sh
build-strata-cmake/bin/DateTimeCxxTests \
  '--gtest_filter=StrataReference.*' \
  --gtest_output=json:build-strata-cmake/strata-comparison.json
```

This command passes with the corrected implementation. Any future failure gives
the convention enum, calendar index, input dates, DateTime result, and Strata
result. Passing validates the mapped conventions and schedule assumptions below;
it does not cover Strata features that DateTime cannot express.

## DCF mapping and assumptions

| DateTime enum | Strata convention | Scope |
| --- | --- | --- |
| `ACT_365` | `Act/365F` | Fixed 365 denominator |
| `ACT_360`, `FIXED_360`, `ACT_1230D` | `Act/360` | Existing DateTime aliases |
| `ACT_ACT` | `Act/Act ISDA` | Splits at each 1 January |
| `B_30_360`, `B_30_360_1` | `30/360 ISDA` | Bond Basis; forward, reverse, equal |
| `B_30E_360` | `30E/360` | Forward, reverse, equal |
| `ACT_365_25` | `Act/365.25` | Fixed denominator |
| `ACT_365_A` | `Act/365 Actual` | Leap day in `(start, end]` |
| `NL_365`, `NL_360` | `NL/365`, `NL/360` | Excludes leap days in `(start, end]` |
| `ACT_364` | `Act/364` | Fixed denominator |
| `ISMA` | `30E/360` | Eurobond/ISMA endpoint rules |
| `B_30G_360` | `30E+/360` | Rolls end day 31 to next month's first; February unchanged |
| `B_30U_360` | `30U/360 EOM` | Forward, reverse, equal |
| `B_30U_360_NOEOM` | `30U/360` | Explicit `ScheduleInfo.isEndOfMonthConvention() = false` |
| `B_1_1` | `1/1` | +1 for forward/equal dates, -1 for reverse |
| `ACT_ACT_AFB` | `Act/Act AFB` | Original-end year rollback; stub uses `[start, end)` |
| `ACT_ACT_YEAR` | `Act/Act Year` | Original-start anniversaries forward; stub divided by the following anniversary year length |
| `B_30E_360_ISDA` | `30E/360 ISDA` | Explicit schedule maturity after the period end |
| `ACT_365L` | `Act/365L` | Explicit non-annual frequency, next coupon date = later endpoint |
| `BUS_252` | `DayCount.ofBus252(calendarId)` | NoHolidays, Sat/Sun, and Fri/Sat calendars |

There are 156 periods per mapping, covering forward/reverse/equal dates,
February 28/29, month ends, multi-year periods, and the 1900/2000/2100 leap-year
rules. DCF calendar indices are 0 = `NO_HOLIDAYS`, 1 = `SAT_SUN`, 2 = `FRI_SAT`,
3 = `SYNTHETIC` (the last is only used for BDC). These C++ enum identifiers follow
the repository's uppercase enum rule; the Strata calendar IDs are unchanged.

DateTime's 30/360 conventions and `B_1_1` now match Strata's
`relativeYearFraction`: reversed periods negate the forward result after applying
the convention in chronological order. Equal dates retain each convention's
own rule; for example, 1/1 returns +1.

Strata's ACT/365L also supports annual schedules, and 30E/360 ISDA treats a
February maturity specially. DateTime's two-date API cannot express these
inputs. The supplied schedule assumptions test the subset it can express;
annual ACT/365L and the maturity exception are not claimed as supported.

`ACT_29`, `ACT_3656` (actually a 365.6 denominator), `B_1_2`, and `B_1_4` have no
direct Strata day-count counterpart and are not mapped. `INVALID` is not a
financial convention. Strata's ACT/ACT ICMA needs coupon schedule information
and is not implemented by DateTime's `ACT_ACT` or `ISMA`. Legacy strings named
ACT/ACT ICMA still resolve to `ISMA` for API compatibility; they calculate
30E/360 and do not provide schedule-based ICMA behavior.

## BDC mapping and assumptions

| DateTime enum | Strata convention |
| --- | --- |
| `UNADJUSTED` | `NoAdjust` |
| `FOLLOWING` | `Following` |
| `PRECEDING` | `Preceding` |
| `MODIFIED_FOLLOWING` | `ModifiedFollowing` |
| `MODIFIED_FOLLOWING_BI_MONTHLY` | `ModifiedFollowingBiMonthly` |
| `MODIFIED_PRECEDING` | `ModifiedPreceding` |
| `NEAREST_FOLLOWING` | `Nearest` |

Every date from 2023-12-20 through 2025-01-05, plus 2026-11-14 and 2026-10-31,
is checked on four calendars:
no weekends/holidays, Sat/Sun, Fri/Sat, and Sat/Sun plus a synthetic explicit
holiday list. The same inputs construct both libraries' calendars. The
synthetic list includes consecutive holidays, month/year boundaries and an
isolated midweek holiday for a distance tie; it is not a named market calendar.
This tests adjustment rules independently of market-holiday data quality.

DateTime's `NEAREST_FOLLOWING` now matches Strata `Nearest`: it chooses following
for non-business Sundays/Mondays and preceding on other weekdays, even when
that is farther away. Business days are unchanged. For example, on the Fri/Sat
calendar, 2023-12-23 adjusts to 2023-12-21 in both libraries. `NEAREST_PRECEDING`
retains its distance-based behavior and is outside this reference mapping.

The remaining DateTime enums (`NEAREST_PRECEDING`, month-start/end transforms,
and IMM roll rules) have no direct counterpart
in Strata's `BusinessDayConventions` API and are outside this BDC mapping.
Roll conventions would require a separate mapping to Strata's roll API.

`MODIFIED_FOLLOWING_BI_MONTHLY` matches Strata's `ModifiedFollowingBiMonthly`:
Following falls back to Preceding from the original date if it crosses month
end or moves an original day 1-15 past day 15. The fallback has no additional
boundary restriction. The internal enum name and Strata name are accepted by
the factory with an explicit calendar; this convention has no FpML code.

## Corrected behavior

The original reference audit found 279 mismatches. The implementation now uses
AFB leap-day inclusion on `[start, stub_end)` with year anniversaries anchored
to the original end date, 30E+/360 without a February adjustment, 30E/360 for
ISMA, signed reversal for 30/360 and 1/1, and Strata's weekday-based Nearest.
These are observable behavior corrections; public API names and enum values
are preserved.

All 12,696 original input/result rows were retained with their expected values
unchanged. One additional forward/reverse AFB boundary was added across all DCF
mappings, giving 12,744 total rows before the Act/Act Year extension. That
extension adds the mapping and four forward/reverse boundaries, including the
Javadoc example and February 29 anniversaries, giving 13,092 total rows.
The executable Strata 2.12.78 oracle returns
`4 + 1/365` for AFB from 2004-02-28 to 2008-02-29: after four whole years, the
one-day stub ends at February 29, which is excluded. An extra hand-written test
initially expected `4 + 1/366`; that expectation was corrected against the JVM
result, without changing the implementation or original reference values.

## Validation in this checkout

Fixture generation and a second offline `--check` were executed with Homebrew
OpenJDK 21.0.9 and temporary Apache Maven 3.9.11. Maven was absent from PATH;
no system-wide Java/Maven installation was changed. The actual commands used
were:

```sh
python3 Scripts/strata_reference.py --maven /tmp/apache-maven-3.9.11/bin/mvn \
  --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/strata_reference.py --check --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/setup.py config.build.test --build-dir build-strata-cmake \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup_bazel.py build.test --batch \
  --output-root /tmp/datetime-strata-bazel --target //Testing/Cxx:DateTimeCxxTests --jobs 4
python3 -m ruff check Scripts/strata_reference.py
python3 -m ruff format --check Scripts/strata_reference.py
clang-format --dry-run --Werror Testing/Cxx/TestStrataReference.cpp
clang-tidy src/day_count_fraction/day_count_fraction.cpp \
  src/business_day_convention/business_day_convention_from_convention.cpp \
  --quiet -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
git diff --check
```

Initial reference-tooling downloads required a network-enabled retry for Maven
Central and the Bazel registry. Later generation and reproducibility checks used
the offline cache. Scoped C++ formatting used `clang-format --lines` selected
from `git diff --unified=0`, since `git-clang-format` could not create its
temporary index under the workspace's read-only `.git` permission.

After the schedule extension, all 202 CMake tests passed with none disabled,
including the 29 reference groups: 12,744 BDC/DCF rows and 43 schedule period
rows. The Bazel C++ suite and consumer target passed independently. Fixture
regeneration passed the offline byte-for-byte check. Ruff, C++ formatting and
`git diff --check` passed. Clang-tidy for the earlier day-count correction
reported one existing `performance-enum-size` warning for `dcc_30_360_type`;
the new schedule implementation passed clang-tidy without diagnostics.

No install/export changes were made. External Market/PDE and legacy Python
integration tests were not run.

### Act/Act Year extension

The real Strata 2.12.78 JVM confirmed all five supplied examples and the
2004-02-29 to 2008-03-01 result of `4 + 1/365`. All 156 `ACT_ACT_YEAR` fixture
rows passed in both CMake and Bazel; each complete C++ suite passed 147 tests.
The generated fixtures passed the offline reproducibility check. Commands used:

```sh
python3 Scripts/strata_reference.py --maven /tmp/apache-maven-3.9.11/bin/mvn \
  --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/strata_reference.py --check --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/setup.py config.build.test --build-dir build-act-act-year \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup_bazel.py build.test --batch \
  --output-root /tmp/datetime-act-act-year-bazel \
  --target //Testing/Cxx:DateTimeCxxTests --jobs 4
clang-tidy src/day_count_fraction/day_count_fraction.cpp \
  src/day_count_fraction/day_count_fraction_from_string.cpp \
  --quiet -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
git diff --check
```

Clang-tidy reported no diagnostics, and `clang-format --dry-run --Werror` passed
for all changed C++ ranges. Maven was absent from PATH and downloaded to `/tmp`;
the initial offline Maven attempt lacked the exec plugin. Restricted-network
dependency fetches required network-enabled retries for Maven, CMake and Bazel.
No toolchain blockers remain. External integration suites were not run.

### ModifiedFollowingBiMonthly extension

Both complete C++ suites passed 149 tests, including 1,540 reference rows for
the new convention. The Sat/Sun fixtures confirm 2026-11-14 becomes 2026-11-13
and 2026-10-31 becomes 2026-10-30. Separate C++ cases check the 15th/16th
boundary, holidays, unchanged business days, calendar requirements, factory
names and a Preceding fallback crossing month end. These are explicit test
calendars, not a validation of AUSY market-holiday data.

Commands executed (reusing the preceding build/cache directories):

```sh
python3 Scripts/strata_reference.py --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/strata_reference.py --check --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Scripts/setup.py config.build.test --build-dir build-act-act-year \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup_bazel.py build.test --batch \
  --output-root /tmp/datetime-act-act-year-bazel \
  --target //Testing/Cxx:DateTimeCxxTests --jobs 4
clang-tidy src/business_day_convention/business_day_convention_from_convention.cpp \
  src/business_day_convention/business_day_convention.cpp \
  --quiet -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
git diff --check
```

All commands passed; clang-tidy reported no diagnostics. Changed C++ ranges
passed `clang-format --dry-run --Werror`. No toolchains were missing, and no
network retry was needed for this extension. External integration suites were
not run.
