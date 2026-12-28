# Comparison with Strata

[XBench](https://github.com/KhwarizmiAnalytix/XBench) is the only place where DateTime is compared with
OpenGamma Strata. The CTest `datetime.xbench` runs every case, checks what DateTime returns against
Strata 2.12.78, and times it.

| Path | Holds |
| --- | --- |
| `<language>/<case>.json` | Strata's result (`value`) and tolerance |
| `<language>/<case>_cpu_<platform>.json` | CPU timing on that platform |
| `<language>/<case>_gpu_<platform>.json` | GPU timing on that platform |
| `inputs/` | What the cases are given: dates, conventions, calendars and schedule terms. No results |

`Testing/Cxx/RegressionDateTime.cpp` runs the C++ cases. `Testing/Python/regression_datetime.py` runs
`day_count` and `business_day` through the Python binding.

## Run

```sh
python3 -m pip install git+https://github.com/KhwarizmiAnalytix/XBench.git
python3 Scripts/setup.py config.build.test --build-dir build
# The comparison only, after building, with every timing:
ctest --test-dir build -R datetime.xbench -V
# Some of its cases:
XBENCH_FILTER=day_count ctest --test-dir build -R datetime.xbench -V
```

Install XBench for the Python that CMake uses; without it, CMake warns and skips the comparison.
Bazel does not run it. Speeds are compared within 15%, for an optimized build of the shared
library without instrumentation; other builds compare values only.

## Change a file

**`value` is Strata's. Never replace it with a result of DateTime.** `xbench` writes a `.new.json` file
beside a case when its value differs, and a separate platform timing file when its timing differs.
Beside each new file, a `.diff.json` file lists only what it changes: the reference, the new number
and how far apart they are. `xbench accept` puts the new files in place and removes the diffs:

```sh
python3 -m xbench compare Testing/Reference/xbench
python3 -m xbench accept Testing/Reference/xbench
git diff Testing/Reference/xbench   # only the timing files may change
```

If a value differs, DateTime changed: fix it, or document the difference below. A new case, or a new
input row, needs its result from Strata 2.12.78, in the order of the rows.

## Cases

| Cases | Compared with | Inputs |
| --- | --- | --- |
| `day_count/` | `DayCount.relativeYearFraction` | `day_counts.inc`: 4,150 periods |
| `business_day/` | `BusinessDayConvention.adjust` | `business_days.inc`: 10,780 dates on four calendars |
| `business_day_shift/` | `HolidayCalendar.shift` | `business_day_counts.inc`: 7,920 rows |
| `business_day_count/` | `HolidayCalendar.daysBetween` | `business_day_counts.inc`: 4,752 rows |
| `roll_adjust/`, `roll_next/`, `roll_previous/` | `RollConvention` | `rolls.inc`: 8,869 dates |
| `swap_schedule/` | `PeriodicSchedule`, `DaysAdjustment` | `schedules.inc`: 13 schedules |
| `fx_schedule/` | Resolved `RateCalculationSwapLeg` with `FxResetCalculation` | `fx_schedules.inc`: 43 schedules |

Dates are compared exactly, as `yyyymmdd` numbers. Day counts allow
`32 * double_epsilon * max(1, abs(expected))`: a few operations' rounding, far below one day.

The calendars are test calendars, not market ones: no holidays, Sat/Sun, Fri/Sat, and Sat/Sun with
an explicit holiday list. `roll_*` uses the London, Toronto, Montreal and Sydney holidays of Strata.
The FX schedules cover the seven exchange-flag combinations, both FX anchors, known and observed
initial notionals, stubs, grouped and term payments, and offsets of either sign. They check dates and
event linkage, not cashflow amounts.

## Left out

- `IMMNZD` in a month whose 9th is a Wednesday. Strata rolls to the 9th; DateTime follows FpML,
  "the first Wednesday after the ninth", and rolls to the 16th (`TestImmConvention.cpp`).
- `TBILL`. Strata takes the Monday on or after the date, so a weekly roll skips the auction after a
  Tuesday one. DateTime takes the Monday of the date's week, which gives every Treasury auction
  (`TestIsdaFpmlReferences.cpp`).
- `IMMCDS` and `FRN`, which Strata does not have.
- `ACT_29`, `ACT_3656` (a 365.6 denominator), `B_1_2` and `B_1_4`, which have no Strata day count.
- Annual ACT/365L and the maturity exception of 30E/360 ISDA: DateTime's two-date call cannot
  express them. ACT/ACT ICMA needs a coupon schedule. The text `ACT/ACT ICMA` selects
  `ACT_ACT_ICMA`; the legacy 30E/360 basis is `ISMA`, named `ISMA30E/360`.
- `NEAREST_PRECEDING` and the month-start and month-end transforms, which have no Strata counterpart.

## Day counts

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

Reversed periods negate the forward result for the 30/360 conventions and `B_1_1`.

## Business days

| DateTime enum | Strata convention |
| --- | --- |
| `UNADJUSTED` | `NoAdjust` |
| `FOLLOWING` | `Following` |
| `PRECEDING` | `Preceding` |
| `MODIFIED_FOLLOWING` | `ModifiedFollowing` |
| `MODIFIED_FOLLOWING_BI_MONTHLY` | `ModifiedFollowingBiMonthly` |
| `MODIFIED_PRECEDING` | `ModifiedPreceding` |
| `NEAREST_FOLLOWING` | `Nearest` |

Strata's `Nearest` goes by weekday: a holiday on Sunday or Monday moves forward, any other backward,
even when that is farther away.
