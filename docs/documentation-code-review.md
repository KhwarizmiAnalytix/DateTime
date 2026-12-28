# Documentation versus code review

Reviewed on 28 December 2026 against the working tree of this checkout.
The review compares the hand-maintained Markdown guides with the public
headers, parsers, binding selection and tests.

## Disposition

The findings below were applied in the same checkout on 28 December 2026.
Topic guides, the README, XBench notes, `AGENTS.md` and the two stale public
header comments now follow the current code. Dated plans keep their original
text and carry a current-status note. `docs-util-origin.md` was removed
because it described an unrelated C++17 utility library.

## Verdict

The topic guides for tenors, calendars, business-day conventions, day counts
and swap schedules are mostly aligned with the current C++ API. The README
covers the same public surface and the binding model in
[`bindings/xbind.toml`](../bindings/xbind.toml).

Several documents still describe an earlier ICMA mapping, a missing
`schedule.h` forwarding header, or binding behaviour that `calendar_dates`
does not have. A few numeric limits and lint/build claims also disagree with
the implementation.

## Scope

Checked:

- [README](../README.md)
- Topic guides: [tenors](tenors.md), [business-day conventions](business-day-conventions.md),
  [day-count fractions](day-count-fractions.md), [central bank tenors](central-bank-tenors.md),
  [swap schedules](swap-schedules.md), [documentation overview](documentation-overview.md),
  [binding packages](binding-packages.md), [coverage](coverage.md)
- Plans and dated reviews under `docs/`
- [XBench comparison notes](../Testing/Reference/xbench/README.md)
- Public headers under `include/`, parsers in `src/`, `bindings/xbind.toml`,
  `CMakeLists.txt`, `.lintrunner.toml` and the matching tests

Not re-run: the C++ / Python / Excel test suites, workbook check counts, and
the historical performance numbers in the dated review files.

Command executed for the build-script claims:

```sh
python3 Scripts/setup.py --help
```

## High-priority mismatches

These statements would send a reader to the wrong type, the wrong string, or
an API that is not there.

### 1. ACT/ACT ICMA aliases in the day-count guide

[`docs/day-count-fractions.md`](day-count-fractions.md) still treats ICMA as
the legacy `ISMA` basis in several places, while the parser, README and
schedule guide already use `ACT_ACT_ICMA`.

| Location | Document says | Code does |
| --- | --- | --- |
| Enum table, `ISMA` row | Canonical name `ACT/ACT.ICMA`; 30E/360 in the two-date API | `to_string(ISMA)` returns `ISMA30E/360`. `ACT/ACT.ICMA` selects `ACT_ACT_ICMA`. |
| Enum table | No `ACT_ACT_ICMA` row | `ACT_ACT_ICMA = 26` requires coupon context. The two-date `fraction()` throws. |
| GS Quant aliases | `ActualActualICMA`, `ActActICMA` → `ISMA` | Both map to `ACT_ACT_ICMA` |
| Strata aliases | `ACT/ACT ICMA` → `ISMA` | Maps to `ACT_ACT_ICMA` |
| Project names | `ISMA30E/360` is absent | Accepted name for `ISMA` |

Evidence: [`src/day_count_fraction/day_count_fraction_from_string.cpp`](../src/day_count_fraction/day_count_fraction_from_string.cpp),
[`Testing/Cxx/TestDayCountFraction.cpp`](../Testing/Cxx/TestDayCountFraction.cpp),
[`README.md`](../README.md) lines 380–383,
[`docs/swap-schedules.md`](swap-schedules.md) lines 463–470.

The same stale claim is in
[`Testing/Reference/xbench/README.md`](../Testing/Reference/xbench/README.md):
“the legacy text `ACT/ACT ICMA` still means `ISMA`”.

The FpML tables in the day-count guide already map `ACT/ACT.ICMA` to
`ACT_ACT_ICMA`. The enum table and alias tables were not updated with them.

### 2. The original `schedule.h` include is gone

[`README.md`](../README.md) says “The original `schedule.h` include and
aggregate initialization remain available.”
[`docs/swap-schedules.md`](swap-schedules.md) says “The original `schedule.h`
remains a forwarding header for existing callers.”

There is no `include/schedule.h`. Callers include `schedule/schedule.h`.
Aggregate initialization of `schedule_parameters` is still supported.

[`docs/tenor-design-comparison.md`](tenor-design-comparison.md) is consistent
with the code here: it already says the legacy tenor forwarding headers were
removed.

### 3. `(n,WD)` accepts 1 through 5, not 1 through 7

[`docs/business-day-conventions.md`](business-day-conventions.md) says
`n` is 1 through 7. Construction rejects any other value:

```52:53:src/business_day_convention/business_day_convention_roll_nth_weekday.cpp
    DATETIME_CHECK_VALUE(n_ >= 1 && n_ <= 5, "n must be between 1 and 5 (inclusive) - got: {}", n_);
```

[`Testing/Python/test_conventions.py`](../Testing/Python/test_conventions.py)
treats `"(6,FRIDAY)"` as invalid text. The public header already documents
1–5.

### 4. `calendar_dates` is documented as a binding API

[`docs/central-bank-tenors.md`](central-bank-tenors.md) opens by saying
`calendar_dates` is C++ only. Later it reports Python `ValueError`, Excel
`#VALUE!`, and “Python and Excel accept date strings and Excel serials”.
The usage heading points to “C++, Python and Excel examples”, but the usage
section contains only C++.

`bindings/xbind.toml` does not expose `calendar_dates` or
`market_tenor::meeting_date`. Excel tests state that `MEETING_DATE` stays in
C++. [`docs/excel-testing.md`](excel-testing.md) still says a workbook
resolves `1ECB` against a supplied meeting schedule.

## Medium-priority mismatches

### Date type and parsing

[`README.md`](../README.md) describes `datetime::date` as a calendar-date
value that uses `std::chrono::year_month_day`. The class is a calendar day
plus a time of day in whole seconds, stored as `sys_days` plus a clock.
Conversion from `year_month_day` exists; the stored day is not that type.

The README Excel-serial section does mention a fractional day. The opening
API summary does not mention hours, minutes, seconds, ISO date-times, or
that calendars and day counts ignore the clock.

README date strings list `2026-12-25`, `2026-12-25T12:00:00`, `25Dec2026`
and `Dec2026`. The parser also accepts `BOCT27` / `EOCT27`, `Jan2024`,
`Jan24` with a reference date, a space instead of `T`, and a trailing `Z`
or offset that is stored but not applied. Those forms are in
[`include/date.h`](../include/date.h) and [`src/date.cpp`](../src/date.cpp).

### Business-day convention strings

The convention guide documents parenthesized rolls, IMM names and `EOM`.
It does not list the bare FpML rolls that the factory accepts:

- `"15"` is the same as `"(15)"`
- `"MON"` … `"SUN"` are the same as `"(NEXT_MON)"` …
- `"31"` is rejected; month-end is `EOM`

[`include/business_day_convention/business_day_convention.h`](../include/business_day_convention/business_day_convention.h)
and [`Testing/Cxx/TestBDCFactory.cpp`](../Testing/Cxx/TestBDCFactory.cpp)
document and test these forms.

The enum uses `LAST_DAY` and `LAST_BUSINESS_DAY`. The string factory maps
those to `EOM` and `EOM,<CALENDAR>`. `from_string("LAST_DAY")` throws. The
guides correctly teach `EOM`, but they never name the two enum values that
C++ callers construct.

The lenient string table omits the FpML alias `NEAREST` →
`NEAREST_FOLLOWING`. The strict FpML table in the same file includes it.

[`docs/swap-schedules.md`](swap-schedules.md) says supported schedule rolls
include numeric days `1..31`. The factory accepts `1` through `30` and
`EOM`. The `roll_day` class itself still allows 31.

README “common conventions” omit `FRN`, `SFE`, `TBILL` and the nearest
rules. The detailed guide covers them.

### Bindings, Java and setup help

[`README.md`](../README.md) and [`Cmake/DateTimeBindings.cmake`](../Cmake/DateTimeBindings.cmake)
say the Java archive needs JDK 21 or later. The generated
[`bindings/CMakeLists.txt`](../bindings/CMakeLists.txt) comment says JDK 22
or later.

[`README.md`](../README.md) says C++17 is not supported. That matches
`CMakeLists.txt`, which accepts only 20 or 23. `python3 Scripts/setup.py --help`
still advertises `--cxx-standard {17,20,23}` and the `cxx17` token.

[`docs/documentation-overview.md`](documentation-overview.md) and
[`docs/binding-packages.md`](binding-packages.md) use
`config.build.test.binding`. `Scripts/setup.py` accepts `binding` as an
alias of `bindings`, so the command still works. The README uses `bindings`.

Default binding languages in `xbind.toml` are Python, Java and Excel.
Weekend is the only bound enum. Those README claims match the selection
file. `calendar_generator`, schedule types and FpML stay in C++, as the
guides say.

### Lint and integration-test claims

[`README.md`](../README.md) says DateTime has 29 lint checks and that
Logging’s `COPYRIGHT` and `PYPIDEP` rules are omitted.
[`.lintrunner.toml`](../.lintrunner.toml) currently defines 33 linter codes,
including `COPYRIGHT` and `PYPIDEP`. The file header itself says 32 Logging
checks plus shared-policy enforcement.

[`README.md`](../README.md) says the standalone suite includes the calendar
and schedule tests in `Testing/Integration/`. CMake and Bazel do compile
`Testing/Integration/TestHolidayGeneratorsMarket.cpp` and
`Testing/Integration/TestSchedule.cpp`. Those two files use DateTime
calendars and schedules only. [`AGENTS.md`](../AGENTS.md) still says
`Testing/Integration/` is outside the standalone suite. The README matches
the current build; `AGENTS.md` does not.

### Public header comments that disagree with the guides

These are source comments, not Markdown, but they are the contract a C++
reader sees:

- [`include/day_count_fraction/day_count_fraction_enum.h`](../include/day_count_fraction/day_count_fraction_enum.h)
  comments `ACT_3656` as “Actual/365.25”. The value is 365.6; `ACT_365_25`
  is 365.25. The day-count guide is correct.
- [`include/calendar/calendar_single.h`](../include/calendar/calendar_single.h)
  says the weekend type is `NONE`, `SATURDAY`, `SUNDAY` or
  `SATURDAY_SUNDAY`. [`include/calendar/weekend_enum.h`](../include/calendar/weekend_enum.h)
  and the README list ten weekend values.

## Dated plans and reviews

These files are useful as history. They are not a current description of
the library.

| Document | Why it is no longer current |
| --- | --- |
| [`docs/python-bindings-plan.md`](python-bindings-plan.md) | Dated 12 December 2026. Still lists open faults, missing schedules, and a documentation bug about `IMMNZD` that the convention guide has already corrected. Tenors in Python are strings; `MarketTenor` is a class. |
| [`docs/improvement-roadmap.md`](improvement-roadmap.md) | Dated 15 December 2026. Still presents arithmetic wraparound as open work. The roll review records that fix. Bank queries “across C++, Python and Excel” overstate the binding surface. |
| [`docs/business-day-convention-roll-review.md`](business-day-convention-roll-review.md) | The findings describe pre-fix behaviour. The resolution section matches the current missing-date, CDS clock, range and sequence rules in the convention guide. |
| [`docs/relative-date-convention-review.md`](relative-date-convention-review.md) | The conclusion matches the current struct (`offset_` plus `relative_date_adjustments_`). The body still shows the old `calendar_` and `date_adjustments_` members, with a note that those sections are pre-merge. |
| [`docs/reset-convention-review.md`](reset-convention-review.md) | Status says `reset_roll_convention_` replaced the old weekly fields. The member table still lists `reset_calendar_`. |
| [`docs/swap-schedules.md`](swap-schedules.md) verification | Records 219 CMake tests and a specific clang-tidy run. Later reviews cite higher counts. Treat those numbers as a past run, not the current suite size. |
| [`docs/excel-testing.md`](excel-testing.md) | Workbook totals and desktop-Excel results are dated December 2026. This review did not reopen the workbooks. |
| [`docs-util-origin.md`](../docs-util-origin.md) | Describes a C++17 “Datetime Util Library” under a BSD licence. It is unrelated to the current DateTime README. |

## What already matches the code

These claims were checked and agree with the implementation:

- Weekend enum names and the `+` / `~` calendar combinations
- `calendar_registry` registration, case-sensitive calendar names, and
  convention strings such as `"FOLLOWING,GBLO"`
- Excel serials `46381.0` / `46381.5` as 25 December 2026, including the
  `[1, 2958466)` range and the rejection of serials in `[60, 61)`
- Duration, settlement, IMM, futures, named-month and policy-meeting labels
  in [`docs/tenors.md`](tenors.md)
- IMMNZD as the first Wednesday strictly after the 9th
- Binding surface: `BusinessDayConvention`, `DayCountFraction`, `Calendar`,
  `MarketTenor`; no bound convention or day-count enum; `meeting_date` hidden
- Schedule builder setters, `schedule/schedule.h`, payment/reset/FX fields
  and the ICMA correction in the schedule guide
- Coverage commands and the presence of `coverage.toml`
- `find_package(DateTime 1.0 CONFIG REQUIRED)` and target `DateTime::DateTime`
- 36 embedded FpML schema files, including `xmldsig-core-schema.xsd`
- Day-count names other than the ICMA/`ISMA` rows, including `BUS/252,<calendar>`
- Tenor duration rules: empty / `INVALID`, `12M` distinct from `1Y`, and
  business-day units resolved through a calendar

## Recommended documentation updates

1. Rewrite the ICMA / `ISMA` rows and alias tables in
   [`docs/day-count-fractions.md`](day-count-fractions.md), and correct the
   XBench note.
2. Point schedule includes at `schedule/schedule.h` only.
3. Change `(n,WD)` to `n` in 1 through 5.
4. Remove Python/Excel claims from the `calendar_dates` guide, or bind the
   type if those claims are intended.
5. Describe `date` as a day plus optional time of day, and list the extra
   parse forms.
6. Add bare FpML day/weekday rolls, `LAST_DAY` / `LAST_BUSINESS_DAY`, and
   the factory limit of day 30 to the convention and schedule guides.
7. Align lint-check counts, JDK notes, `cxx17` help text, and `AGENTS.md`
   with the files the build actually uses.
8. Mark or archive the dated plans, and remove or replace
   `docs-util-origin.md`.

The Markdown guides remain the right place for financial rules. After those
corrections, the README can stay the short overview and keep linking to the
topic files.
