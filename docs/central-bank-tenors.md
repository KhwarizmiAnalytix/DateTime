# Calendar dates and central bank tenors

[`calendar_dates`](../include/calendar/calendar_dates.h) is available in C++,
Python and Excel. Callers supply the dates. The bank identifiers, meeting
data registry and tenor strings described below are proposed extensions.

## A calendar of explicit dates

Construct `datetime::calendar_dates` once from a sorted list of policy
decisions, auctions, coupon dates or other events. The only stored member
is `dates_`. Each call to `relative_date(reference_date, index)` supplies
its own reference day, which must be in the list.

Use [`calendar`](../include/calendar/calendar.h) for business days and
`calendar_dates` for explicit events. An event on a weekend or holiday
remains selectable. See the [C++, Python and Excel examples](#usage).

In C++, the constructor takes the vector by value. Passing an lvalue copies
it once and leaves the caller's dates unchanged. Pass a temporary or use
`calendar_dates events(std::move(dates))` to reuse the vector's
allocation. The constructor validates and compacts the input in place before
moving the strictly increasing days into `dates_`. A moved input may be
consumed even if validation fails.

### Lookup from a listed date

Supply dates in ascending calendar-day order. The
[constructor](../src/calendar/calendar_dates.cpp) checks the sequence in one
pass and reports the zero-based input index of the first day that precedes
its predecessor. Unsorted input, invalid dates and lists longer than `INT_MAX`
raise `std::invalid_argument` (Python `ValueError`, Excel `#VALUE!`).
Repeated days count once. C++ ignores the time of day and stores dates at
midnight. Python and Excel accept date strings and Excel serials, including
fractional days. Calendar lookups use only the calendar day.

The lookup uses binary search to find the exact calendar day in O(log n)
time. It adds the signed index to the position using 64-bit arithmetic
and checks the result before indexing. Each step counts one listed event.
Zero returns the reference day at midnight.

For the sequence `[2027-02-04, 2027-03-18, 2027-04-29]`, the same object
supports all these calls.

| Reference | Index | Result |
| --- | ---: | --- |
| 2027-02-04 | 2 | 2027-04-29 |
| 2027-03-18 | -1 | 2027-02-04 |
| 2027-03-18 | 0 | 2027-03-18 |
| 2027-03-18 | 1 | 2027-04-29 |
| 2027-04-29 | 1 | Out of range |
| 2027-03-01 | 0 | Missing reference |

An invalid or unlisted reference raises `std::invalid_argument` (Python
`ValueError`), including on an empty calendar. A shift past either end
raises `std::out_of_range` (Python `IndexError`). Excel returns `#VALUE!`
for both errors. Use `DT.LASTERROR()` for details.

## Proposed central bank application

Use `3ECB` or `3CB[2]` to select the third scheduled ECB policy decision
after a date. The leading number counts decisions. The number in brackets
identifies the central bank. Starting on 1 January 2027, both expressions
select 29 April 2027 in the published [ECB schedule](https://www.ecb.europa.eu/press/calendars/mgcgc/html/index.en.html).

### Syntax and bank identifiers

Accept a signed, nonzero integer followed by a bank code or `CB[bank_id]`.
Accept codes case-insensitively and serialize them in uppercase using the
named form. For example, `3CB[2]` and `3ecb` both serialize as `3ECB`.

| Bank ID | Code | Policy decisions | Example |
| ---: | --- | --- | --- |
| 1 | FOMC | US Federal Reserve | `2FOMC` or `2CB[1]` |
| 2 | ECB | European Central Bank | `3ECB` or `3CB[2]` |
| 3 | BOE | Bank of England | `1BOE` or `1CB[3]` |
| 4 | BOJ | Bank of Japan | `2BOJ` or `2CB[4]` |
| 5 | SNB | Swiss National Bank | `1SNB` or `1CB[5]` |
| 6 | BOC | Bank of Canada | `1BOC` or `1CB[6]` |
| 7 | RBA | Reserve Bank of Australia | `1RBA` or `1CB[7]` |
| 8 | RBNZ | Reserve Bank of New Zealand | `1RBNZ` or `1CB[8]` |
| 9 | NOB | Norges Bank | `1NOB` or `1CB[9]` |
| 10 | RIKS | Sveriges Riksbank | `1RIKS` or `1CB[10]` |

These are proposed DateTime identifiers. Keep the numbers stable once
published and never reuse a retired ID. Reject unknown codes, unknown IDs,
missing counts, zero counts and integer overflow.

### How a meeting count maps to a relative index

- A positive count starts strictly after the base date. A negative count
  starts strictly before it. On a decision date, `1ECB` skips today's decision.
- When the base date is listed, call `relative_date(base_date, k)`.
  Otherwise the proposed bank resolver must first find a listed date.
  For positive counts, start at the first decision after the base and
  shift by `k - 1`. For negative counts, start at the last decision before
  the base and shift by `k + 1`. Report an error if that decision is absent.
- Zero is a valid relative index. A bank tenor must have a nonzero count.
- Count scheduled monetary policy decisions once each. Exclude minutes,
  press conferences, non-policy meetings and cancelled meetings. Include
  emergency decisions only when the caller explicitly requests them.
- For a multi-day meeting, select the decision date by default. To request
  the meeting start or rate effective date, first select the meeting by its
  decision date, then return the requested field from that meeting.
- Return the published local calendar date. Apply any business-day adjustment
  or settlement lag separately. A missing effective date is an error.
- Fail if the base date or requested decision lies outside the schedule's
  coverage. Include the bank, base date, count and available range in the
  error. Never extrapolate a meeting from a typical interval.

### Examples for a fixed schedule

These expected results use the [Federal Reserve calendar](https://www.federalreserve.gov/monetarypolicy/fomccalendars.htm)
and [ECB calendar](https://www.ecb.europa.eu/press/calendars/mgcgc/html/index.en.html)
as consulted on 14 December 2026. Future dates can change.

| Base date | Expression | Selected decision |
| --- | --- | --- |
| 2027-01-01 | `1FOMC` | 2027-01-27 |
| 2027-01-01 | `2CB[1]` | 2027-03-17 |
| 2027-01-01 | `3FOMC` | 2027-04-28 |
| 2027-01-01 | `1ECB` | 2027-02-04 |
| 2027-01-01 | `2ECB` | 2027-03-18 |
| 2027-01-01 | `3CB[2]` | 2027-04-29 |
| 2027-02-04 | `1ECB` | 2027-03-18 |
| 2027-02-04 | `relative_date(2027-02-04, 0)` for ECB | 2027-02-04 |
| 2027-03-18 | `-1CB[2]` | 2027-02-04 |

## Design and relationship to OpenGamma Strata

Strata uses [Tenor](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/Tenor.html)
for a period, [DateSequence](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/DateSequence.html)
for a named series of dates and [SequenceDate](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/SequenceDate.html)
for selection instructions. Its [standard sequences](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/DateSequences.html)
include monthly and quarterly IMM dates and support named extensions. The
published list does not include central bank schedules.

Use one `calendar_dates` class for explicit dates. A bank registry can
provide versioned decision records. Filter those records first, construct
`calendar_dates` from the decision dates, then look up the
chosen record by decision date. Keep bank IDs, meeting types and effective
dates outside the generic class.

## Comparison with the current DateTime tenor

| Behaviour | [`datetime::tenor`](../include/tenor.h) | `calendar_dates` |
| --- | --- | --- |
| Stored data | Integer `n_` and unit `unit_` | Sorted, unique calendar days |
| Input | [Parser](../src/tenor.cpp) accepts frequency aliases and signed counts with a one-letter suffix such as `3M` or `5B` | A sorted list of civil dates |
| Calculation | [Date arithmetic](../src/date.cpp) supports D, W, M and Y. [Business-day rolls](../src/business_day_convention/business_day_convention.cpp) require a calendar for B. | Find the reference day and shift by the requested number of events |
| Zero | A zero roll applies the business-day convention | Return the listed reference day |
| Conversion | `months()` and `days(strict)` support selected conversions | A count of events has no fixed duration |
| Frequency | [Regular schedules](../src/schedule/schedule.cpp) require a positive D, W, M or Y step | Intervals can be irregular |

### Extension plan for tenor strings

Start with the integer API. It leaves the existing `tenor` layout, parser
and schedule code unchanged. For a future shared string API, introduce a
parser that returns either an ordinary `tenor` or a bank ID and signed
meeting count. Delegate ordinary strings to `tenor::from_string`. Resolve
bank strings against a particular schedule snapshot and valuation date.
This keeps event selection out of regular payment frequencies.

If direct `date + tenor("3ECB")` syntax becomes a requirement, extending
`tenor` itself would also require the following changes.

1. Add `tenor_unit_enum::CENTRAL_BANK = 5` without renumbering existing
   units. Add `bank_`, validate the bank and count together, and rebuild
   dependent libraries and bindings because the C++ layout changes.
2. Parse the full bank suffix and serialize it separately. The current
   formatter indexes a five-element `UNIT_CHARS` array by unit.
3. Include the bank in equality, hashing and unit compatibility. Preserve
   it on negation. The existing `compare()` only compares counts. Resolve
   dates before ordering different banks. Return `std::nullopt` for both
   day conversion modes and month conversion.
4. Resolve dates with a pinned schedule version. Keep any holiday
   adjustment separate. Reject event units in regular frequencies and
   unsupported offsets. Audit [relative offsets](../src/schedule/schedule_extensions.cpp)
   and [FpML offsets](../src/fpml/conventions.cpp) because their fallback
   branches could interpret a new unit as calendar days.

## Proposed central bank reference data

Store one CSV per bank under `data/central_bank/`. For example, a fragment
of `ECB.csv` could look like this.

```csv
decision_date,meeting_start,effective_date,status,meeting_type
2026-12-17,2026-12-16,,SCHEDULED,REGULAR
2027-02-04,2027-02-03,,SCHEDULED,REGULAR
2027-03-18,2027-03-17,,SCHEDULED,REGULAR
2027-04-29,2027-04-28,,SCHEDULED,REGULAR
```

Record the source URL, publication or retrieval date, coverage interval
and version with each snapshot. Validate dates and reject duplicate active
decisions before registration. Follow the existing
[calendar registry](../include/calendar/calendar_registry.h) pattern for
runtime registration. Publish immutable snapshots so a valuation can pin a
version while another caller loads updated data. Market and Instruments
should share the same snapshot for a valuation.

## Usage

### C++

```cpp
#include "calendar/calendar_dates.h"

using namespace datetime;
const calendar_dates ecb({date(2027, 2, 4), date(2027, 3, 18), date(2027, 4, 29)});
const auto previous = ecb.relative_date(date(2027, 3, 18), -1);  // 2027-02-04
const auto next = ecb.relative_date(date(2027, 3, 18), 1);       // 2027-04-29
```

### Python

```python
from datetime import date
from khwarizmi.datetime import CalendarDates

dates = [date(2027, 2, 4), date(2027, 3, 18), date(2027, 4, 29)]
ecb = CalendarDates(dates)
ecb.relative_date(date(2027, 3, 18), 1)  # 2027-04-29
```

### Excel XLL

Put the three dates above in `B1:B3` in ascending order. Enter the first
formula in `C1`. The second formula starts from the date in `B2` and
returns 29 April 2027.

```excel
=DT.CALENDAR_DATES.NEW(B1:B3)
=DT.CALENDAR_DATES.RELATIVE_DATE(C1,B2,1)
```

## Tests and remaining proposals

[C++ tests](../Testing/Cxx/TestCalendarDates.cpp) cover boundary indices,
normalization and all nonempty subsets of a seven-day window. The
[Python tests](../bindings/tests/test_python_behaviour.py) check the reference dates
and shifts, date conversions and exceptions.

1. Add the bank registry, schedule loader and version selection. Test
   cancelled, emergency, duplicate, missing and out-of-range data.
2. Add bank string selection. Test named and numeric equivalence,
   negative counts on and between events, and existing tenor behaviour.

Later, reuse the same class for `1IMM` (next quarterly IMM),
`1MIMM` (next monthly IMM) and `1CDSIMM` (next CDS IMM). Keep these
distinct from rolling a date by `3M` with the existing `IMM` convention,
which selects the third Wednesday of the resulting month.
