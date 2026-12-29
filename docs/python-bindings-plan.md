# Plan: the whole of DateTime in Python

This file records the 12 December 2026 plan. For the current binding surface,
see the [README](../README.md#language-bindings) and
[`bindings/xbind.toml`](../bindings/xbind.toml): Python exposes calendars,
conventions, day counts, dates and market tenors. Schedules, `calendar_dates`
and `meeting_date` remain C++.

Goal: Python users get conventions, calendars, day counts and swap schedules, with errors and
objects that behave as they expect. The package is installed locally; it is not published.

State on 2026-12-12. Today's package covers calendars, the calendar registry, day counts and
conventions. Convention types, date tools and schedules are missing.

Done, as decided on 2026-12-12:

- **Local install:** `pip install --no-build-isolation ./bindings` (XBind README).
- **Dates** accept `datetime.date`, Excel serials including fractional days, and date
  strings such as `"2026-12-25"` or `"25Dec2026"`. Results contain the calendar day.
- **From text:** `DayCountFraction("ACT/360")`, `BusinessDayConvention("FOLLOWING,GBLO")`.
- **Tenors** are plain strings (`"3M"`) in Python.

## What testing showed

`Testing/Python` runs every Strata reference case for day counts and business days (14,680)
through Python and compares the rest with independent calculations. No wrong date or year
fraction was found for valid input. The faults are at the edges. Each open one has a strict
`xfail` test in `test_python_behaviour.py`, which fails the suite once the fault is fixed, until
the marker is removed.

| # | Fault | Where | Effect |
|---|---|---|---|
| 1 | Fixed: `ACT_ACT_YEAR` never returned if a date was `None`; other day counts returned a meaningless number | DateTime | Now `ValueError` |
| 2 | Fixed: an error in a Python calendar's `has_weekends()` or `has_holidays()`, or leaving one out, ended the process | DateTime (C++ `noexcept`) | Now an ordinary Python error |
| 3 | `is_business_day(None)` is `True` | DateTime | Silent wrong result |
| 4 | Each calendar registration keeps 74 bytes for ever | XBind | Slow growth in a service |
| 5 | Fixed: bad arguments raised `RuntimeError` quoting C++ source | DateTime (`DATETIME_CHECK`) | Now `ValueError`; `DATETIME_CHECK_VALUE` / `DATETIME_THROW_VALUE` throw `std::invalid_argument` |
| 6 | A result outside years 1-9999 raises a `TypeError` about the return type | XBind | Misleading message |
| 7 | `context.reference_periods.append(...)` does nothing | XBind | Silent wrong input |
| 8 | No pickle or copy, useful `repr`, or value equality; abstract classes can be created | XBind | No multiprocessing, Dask or Spark |

Documentation only: `docs/business-day-conventions.md` says `IMMNZD` includes the 9th when it is a
Wednesday. The code, the headers and FpML say strictly after the 9th.

## Step 1. Fix the faults

Faults 1 and 2 are fixed. `calendar::has_weekends()` and `has_holidays()` are no longer
`noexcept`, and XBind now warns about `noexcept` virtual methods that scripts can override.
Fault 3 comes next, because it gives a wrong answer.

- **DateTime:** reject empty dates in `is_business_day`; use `DATETIME_CHECK_VALUE` for argument
  checks; correct the `IMMNZD` text.
- **XBind:** forget a calendar when it is unregistered or replaced; raise `OverflowError` for
  dates out of range; return lists as tuples, so that `append` fails; refuse to create abstract
  classes.

Done when faults 3 to 7 have no `xfail` left.

## Step 2. Teach XBind what the rest of the API needs

A trial annotation of the remaining headers (FpML aside) found three things it cannot do:

| C++ | Used by | Proposal for Python |
|---|---|---|
| `std::variant<date, tenor, relative_date_convention>` | start and end of a schedule | accept any of the three, as pybind11 already can |
| `std::chrono::weekday` | roll-to-weekday conventions | a `Weekday` enum |
| `create() const&` and `create() &&` | schedule builder | bind the first; today the generated code does not compile |

Python pickling and copying: `DayCountFraction` (pickled as its text and calendar; a `BUS/252`
copy equals the original) and conventions are picklable. A convention names its calendars, so
it can only be unpickled where they are registered. A calendar that C++ made
(`Calendar.from_holidays`, `Calendar.from_string`) is not picklable: the bindings expose
`Calendar` alone, which has no state to save. A script's own subclass of `Calendar` is pickled
by class and attributes, and refused with `pickle.PicklingError` when its class needs
constructor arguments.

The current XBind generator includes `__init__.pyi` and `py.typed` in newly
built Python packages. See the [documentation overview](documentation-overview.md)
for the generated reference and the [packaging guide](binding-packages.md)
for rebuilding the wheel.

Other Python goals include keyword arguments for plain structs
(`PaymentDates(term=True)`), `repr`, equality and pickle (fault 8), and `__version__`.

`std::variant` also needs a design for Java and Excel. Until then, use `DATETIME_ONLY("python")`.

## Step 3. Expose the rest of DateTime

| Part | Work |
|---|---|
| What the bindings show | Done: `BusinessDayConvention` (made from text; `adjust`, `roll`), `DayCountFraction` (made from text, with an optional calendar), and one calendar class, `Calendar` (`from_holidays`, `from_string`, the registry); the other calendar classes, the convention enum and `meeting_date` stay in C++. Tested in Python, Java, C# and Excel |
| Day count name of a type: `to_string` | Annotate, with a clearer name, because Python puts it at module level |
| Date tools: month ends, nth weekday, leap days | Small free functions, because a C++ `date` is a `datetime.date` in Python |
| Schedules: 11 structs, 4 enums, builder, `schedule` | Annotate, after step 2 |
| FpML conventions | Last, and optional: it adds libxml2 to the wheel |

Schedules were tried in a scratch copy with the three gaps worked around. All 13 Strata reference
swap schedules came out right from Python: dates, payments, fixings and year fractions. The
target is code like this:

```python
leg = ScheduleParameters(
    effective_date=date(2026, 1, 15), termination_date="5Y",
    calculation_period_frequency="3M",
    calculation_period_dates_adjustments=BusinessDayConvention.from_string("MODFOLLOWING,GBLO"),
    day_count_fraction=DayCountFraction("ACT/360"))
for period in Schedule(leg).periods():
    print(period.adjusted_start_date, period.adjusted_end_date, period.year_fraction)
```

Done when the Strata schedule files, including the 43 FX schedules, pass through Python.

## Step 4. Keep it working

1. Fix XBind's Windows CI. Its libclang (LLVM 20.1.8) cannot parse the headers there,
   probably because Visual Studio's newer standard library needs a newer Clang. Until then, a
   local install on Windows is not proven.
2. Add a `bindings` job to DateTime's CI: the local install on Linux, macOS and Windows, then
   `Testing/Python`.
3. Only if wheels are shared between machines: set `MACOSX_DEPLOYMENT_TARGET`. A wheel built on
   macOS 27 installs only on 27 or later.

Publishing to PyPI is not planned.

## Step 5. Speed for large data (if needed)

One call takes about 0.1 µs (`fraction`, `adjust`). Filling a million rows takes longer because of
the Python loop, not the calculation. Functions that take NumPy date arrays would remove it. Do
this only when someone has that need.

## Order

Steps 1 and 4 can start now and do not depend on each other. Step 3's convention types need
nothing from step 2. Schedules need step 2.

## Decisions needed

1. **Empty dates:** should every function refuse `None`, or should those that return a date keep
   returning `None`? Proposed: keep `None` for those, and refuse it elsewhere.
2. **FpML:** in this package, or separate?
