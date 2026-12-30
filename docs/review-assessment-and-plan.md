# Assessment of the 30 December 2026 independent review, and plan

## Scope and evidence

- Assessed: [DateTime_Independent_Review_2026-12-30.md](DateTime_Independent_Review_2026-12-30.md),
  written against commit `134a061`.
- Checked against `main` at `62d1f24`. The three commits in between change CI, Bazel, a test script and
  two headers, none under `src/`.
- Executed: a probe compiled with Homebrew clang++, `-std=c++20 -O1`, with and without `-DNDEBUG`,
  against `src/date.cpp`, `src/calendar`, `src/tenor`, `src/day_count_fraction` and
  `src/business_day_convention`. Both builds gave the same output.
- Not run: CMake or Bazel builds, GoogleTest, XBench, sanitizers, bindings, packaging.
- No source file was changed.

## Verdict

The review is accurate. No finding was found to be false. Its severity ratings are higher than the
evidence supports in places, and one recommendation conflicts with a decision already taken.

| ID | Checked by | Result | Priority here |
|---|---|---|---|
| D01 | Run | Confirmed: year 67562 gives 2026-01-01; `add_months` gives -32768-01-01; `+ (1LL << 32)` returns the same date | 1 |
| D02 | Run + source | Confirmed: `add_years(INT_MAX / 6)` returns 2025-09-01 | 1 |
| D03 | Source | Confirmed that `pin_this_module` is empty on Linux and macOS. It needs a host that unloads the module | 3 |
| D04 | Run | Confirmed: `CAL_A` stringifies as `CAL_B`; `" PAD "` registers but cannot be looked up | 1 |
| D05 | Run | Confirmed: unequal to plain ACT/360, and its text does not parse | 1 |
| D06 | Run | Confirmed: invalid holiday stored; `is_weekend(date{})` returns false | 1 |
| D07 | Run | Confirmed (the review had source only): a valid 8-day shift is rejected. Only near year 32767 | 3 |
| D08 | Source | A custom calendar that makes no progress would loop. Built-in calendars do not | 3 |
| D09 | Run + source | `ACT_29` gives 4.00274; the `ACT_365_A` comment still calls `ACT/365L` an alias | 3, documentation |
| D10 | Source | Confirmed: only the outer size is checked | 2 |
| D11 | Source | Confirmed: a static FpML build makes every consumer find LibXml2 | 2 |
| D12 | Source | The facts hold (four adjacent booleans, no central validation). See below | Not planned |
| D13 | Source | Confirmed: `meeting_date` is hidden from bindings. This is a missing feature | Later |
| D14 | Source | Confirmed: `datetime_macros.h` still names C++17 | 2 |

### Where this assessment differs

1. **D02 is wider than "release differs from debug".** The D01 and D02 probes give the same wrong
   dates in a debug build. Constructors, `add_months` and `add_years` are unchecked in both.
2. **D01 is silent but needs unusual input.** It is first here because it is cheap to fix and returns a
   plausible wrong date, not because ordinary dates are at risk.
3. **D03 and D07 are lower than P0 and P0/P1.** D03 needs `dlclose` of the publishing module. D07 needs
   a date within weeks of the upper limit.
4. **D12, the options struct, should not be done.** Separate constructor arguments with no parameter
   struct was requested on 28 December 2026. The non-virtual-interface change would break the ABI
   without fixing a reproduced defect. Validation can be added where each defect is.
5. **D07 does not need conservative 7.** The OR of the members' open-day masks is exact for built-in
   calendars. The same code path has no release range check for combinations with differing weekends,
   so fix it together with D02.
6. **Downstream pin.** Instruments pins DateTime `0937dc4`, which is older than the reviewed commit.
   Its next pin bump also takes in the removal of the Confirmation XML reader and the Excel
   `year_fraction` aliases. Check that before bumping; it was not checked here.

## Plan

Each step is one change on `main` with its failing test first. Every step builds and tests with both
CMake and Bazel. Nothing is committed or pushed without a request. No XBench reference value is
replaced.

### Phase 1: silent wrong results

| Step | Change | Done when |
|---|---|---|
| 1.1 | D01/D02: one range rule in `date`. Do arithmetic in `int64_t`; cover both civil constructors, `add_months`, `add_years`, the integral operators (unsigned too) and `+`/`-` of days. `noexcept` paths return the invalid date | Probe cases give invalid; boundary tests at years ±32767 and `INT_MIN`/`INT_MAX`; same results in debug and release; UBSan clean |
| 1.2 | D06: reject invalid holidays in `calendar_single`; make `is_weekend` reject an invalid date as `is_business_day` does | Tests for both, plus composites |
| 1.3 | D05: discard the calendar for every convention except BUS/252 | Equality, hash and text round trip agree for all conventions |
| 1.4 | D04, naming: do not write to the caller's calendar in a way that renames an earlier registration; reject names with leading or trailing spaces | Aliases keep their own names; concurrent register and read is clean under TSan |

Step 1.4 needs a short design first: `to_string()` reads a field on the calendar object, so two names
for one object cannot both be stored there. The smallest option is to keep the first registered name,
which changes the documented "last registered" behaviour.

Performance check for 1.1: `date` arithmetic is on hot paths. Run `BenchmarkDateTime` before and
after, five repetitions, and treat a median ratio above 1.05 as a regression.

### Phase 2: contracts and packaging

| Step | Change | Done when |
|---|---|---|
| 2.1 | D10: `with_rate_periods` checks each row (valid dates, ordered intervals, finite fractions). Repeated fixing dates and weights differing from projection stay allowed | Lockout and lookback cases still pass in Instruments |
| 2.2 | D11: find LibXml2 only when the FpML component is used | A core-only static consumer configures without LibXml2 |
| 2.3 | D14 and D09: fix the C++17 text and the `ACT_365_A` comment; document `ACT_29` as legacy, one leap year tested | Text only |

### Phase 3: robustness

| Step | Change | Done when |
|---|---|---|
| 3.1 | D07: OR of open-day masks for a union, and a range check on the plain-step path | The 8-day probe case succeeds |
| 3.2 | D08: fail when a custom calendar's step moves the wrong way; cap the search | A broken test calendar throws |
| 3.3 | D03: on Linux and macOS, keep the publishing module loaded (`RTLD_NODELETE`) | A load, unload, use test passes |

### Later, each needing its own design

- Versioned, immutable calendar snapshots with coverage dates (the rest of D04).
- Event calendar provider and bindings (D13).
- Performance work from section 6 of the review, only after profiling shows a hotspot.

## Decisions to confirm

The plan assumes these. Each changes behaviour that callers can see.

1. **D05:** a calendar passed with ACT/360 is discarded, not rejected. Rejecting is stricter but can
   break callers that pass one calendar to every convention.
2. **D01/D02:** `noexcept` arithmetic returns the invalid date. The alternative, throwing, changes
   published signatures.
3. **D12:** no options struct and no non-virtual-interface refactor.

## Phase 1 results, 30 December 2026

Implemented in the working tree. Nothing is committed.

### D01 and D02 were cut back

Range checks on every date operation were implemented first and then removed at the owner's
request: real dates do not come near the years -32767 to 32767, and the checks made day steps up to
29% slower. This replaces step 1.1 above.

- **Kept:** `date(y, m, d)` and `date(y, m, d, hour, minute, second)` return the invalid date when
  the result does not fit the supported years, instead of wrapping into another year.
- **Not done:** arithmetic (`add_months`, `add_years`, `+`, `-`) is not range checked, so the D01
  `add_months` and `1LL << 32` cases and the D02 `add_years` case still give wrong dates.
  `ACT/ACT Year` can still loop forever for an end date near year 32767.
- `IMMCDS` needed one guard: its next date after December 32767 is now invalid and must not be
  subtracted from.

### What else changed

- `calendar_single` rejects invalid holidays, and `is_weekend` rejects an invalid date.
- Only BUS/252 keeps a calendar. One existing assertion in `TestDayCountFraction.cpp` expected
  ACT/365 to keep it and was updated.
- A calendar registered under a second name keeps its first name while that name still refers to it.
  Names with leading or trailing spaces or tabs are rejected.

### Verification

| Check | Result |
|---|---|
| CMake Release tests | 249 of 249 passed |
| CMake Debug with AddressSanitizer and UndefinedBehaviorSanitizer | 250 of 250 passed |
| Bazel `build.test` | 2 of 2 test targets passed |
| Python bindings tests | passed |
| Instruments tests against this tree | 313 of 313 passed |
| clang-tidy on changed lines | no finding |

The range-limit sweep from the first version was not repeated, since arithmetic near the limits is
unchecked again. Not run: Java, C# and Excel bindings, Windows and Linux builds, XBench, install
verification.

### Performance

`BenchmarkDateTime`, old and new binaries alternated five times on one machine under load.

- Median ratio new/old over 54 rows: 0.99.
- Business-day counts: up to 1.9 times faster (0.53 to 0.94), from reading weekend bits in the
  holiday loop.
- One row above the 1.05 limit: `merged hash`, 5.6 to 6.1 ns. The code it runs did not change, so
  this is probably noise; it was not investigated.

## Phase 2 results, 30 December 2026

Performance was made the priority of this phase. Implemented in the working tree; nothing is
committed.

### Speed

- `calendar_single` keeps a running count of closed days per 64-day word, so one business-day count
  takes constant time.
- Sequences and unions of built-in calendars count 64 days at a time, also when their weekends
  differ. Before, differing weekends stepped one day at a time.
- This also fixes D07 (from phase 3): a union's weekly bound is now the union of its members' open
  weekdays.

`BenchmarkDateTime`, before and after this phase, five alternated runs each:

| Workload | Before | After |
|---|---:|---:|
| Count 30 years, one calendar | 339 ns | 3 ns |
| Count 30 years, two calendars | 914 ns | 292 ns |
| Shift 7,500 days, two calendars | 1,056 ns | 340 ns |
| 30-year quarterly BUS/252 schedule, two calendars | 10.1 us | 3.9 us |
| Count 30 years, differing weekends (separate probe) | 74 to 100 us | about 0.8 us |

Over 54 rows the median ratio is 0.99, with 21 rows below 0.95. Five are above 1.05: calendar
construction (`setup merged`, 13% slower, 2.3 to 2.6 us, for the running counts) and four rows of 5
to 8% (`validate`, `merged hash`, `union shift 2`, `lookup single`), at under 1 ns each. Their causes
were not investigated.

`calendar_single` gained a private member: rebuild C++ consumers, bindings and add-ins together.

Daily reset schedules did not change (about 92 us for 30 years) and are now the slowest workload.
Most of the time is in `build_resets` and single business-day shifts.

### Contracts and packaging

- **D10:** `with_rate_periods` rejects a row with an invalid date, an empty or reversed accrual or
  projection interval, or a non-finite year fraction. An existing test that attached a row holding
  only a fixing date now attaches a complete row.
- **D11:** FpML targets are exported separately. A static core-only consumer configures without
  LibXml2; `find_package(DateTime COMPONENTS Fpml)` still requires it.
- **D14, D09:** compiler messages name C++20 (the MSVC floor moved to 19.29), and the `ACT_365_A`
  and `ACT_29` comments are corrected.

### Verification

| Check | Result |
|---|---|
| CMake Release tests | 252 of 252 passed |
| CMake Debug with AddressSanitizer and UndefinedBehaviorSanitizer | 253 of 253 passed |
| Bazel `build.test` | 2 of 2 test targets passed |
| Python bindings tests | passed |
| Instruments tests against this tree | 313 of 313 passed |
| `verify_integration.py`, shared and static installs | passed |
| Static core consumer with LibXml2 disabled; Fpml component consumer | built |
| clang-tidy on changed lines | no finding |

Not run: Java, C# and Excel bindings, Windows and Linux builds. XBench was run later; see below.

### XBench against Strata (2026-12-30)

`datetime.xbench`, Release shared build, Apple M4 Pro: passed. Values match
OpenGamma Strata 2.12.78 in all C++ (112 of 112) and Python (30 of 30) cases.
No value reference file changed, and nothing was accepted.

The speed verdicts compare with saved DateTime timings, not with Strata, so
they do not measure this change. Against a run of the original code made the
same morning, the first run showed calendars without holidays up to 2.0x slower
on business-day counts. Those now use the direct arithmetic again. After the
fix, the median time against the original is 0.99 (C++) and 1.02 (Python), and
no case is more than 8% slower. Each side is a single run.

## Phase 3 results, 30 December 2026

Implemented in the working tree; nothing is committed. D07 was already fixed in phase 2.

### What changed

- **D08:** the combined calendars and `calendar::business_days` throw `std::invalid_argument` when a
  custom calendar returns an invalid date or one on the wrong side of the date asked. A sequence also
  throws after 36,600 moves, so members that never agree no longer loop. Still not detected: a custom
  calendar that returns a day which is not a business day.
- **D03:** on Linux and macOS, `pin_this_module` reopens its module with `RTLD_NODELETE`. Every copy
  of DateTime that shares the registry is now pinned, including one that only registers calendars.

On Linux the old code often stayed loaded anyway, because GCC's unique symbols or a symbol taken by
libstdc++ pin a module by accident. A module with its own static libstdc++ did unload.

### Verification

| Check | Result |
|---|---|
| New tests on the old code | failed (two by hanging) |
| CMake Release tests, shared and static | 257 of 257 each |
| CMake Debug with AddressSanitizer and UndefinedBehaviorSanitizer | 258 of 258 passed |
| Bazel `build.test` | 2 of 2 test targets passed |
| Python bindings tests and XBench | 258 of 258 passed; XBench passed, no value file changed |
| Instruments tests against this tree | 313 of 313 passed |
| `verify_integration.py`, shared and static installs | passed |
| Pin mechanism on Linux (Docker, Ubuntu 24.04 arm64) | old module unloads, new one stays loaded |
| clang-tidy on changed lines | no finding |

The unload test is built by CMake only; Bazel compiles it as empty. Not run: the full test suite on
Linux, Windows, Java, C# and Excel.

### Performance

`BenchmarkDateTime` against the phase 2 commit, five alternated runs: median ratio 1.00 over 54 rows.
One row is above 1.05: `union count 1`, 15.9 to 17.1 ns. Its code path did not change; not
investigated.

## Later items, 30 December 2026

Implemented in the working tree; nothing is committed.

- **D13, done:** `calendar_dates` is bound as `CalendarDates`, and `market_tenor::meeting_date` is no
  longer hidden. This reverses the earlier choice to keep both in C++; three Python tests that listed
  the bound surface were updated. No event registry or data provider was added: the caller supplies
  the dates, as the review suggests.
- **Daily reset speed, no change:** a 30-year daily schedule takes about 87 to 92 us, about 12 ns per
  reset. Sampling shows the time spread over `build_resets` (about 45%), one-day business shifts
  (26%), storing rows (11%) and convention calls (9%). No single hotspot justifies a special path
  that would bypass the convention interfaces.
- **Calendar snapshots (rest of D04):** built afterwards; see below.

Verification: the Release build with Python bindings passed 258 of 258 tests (476 Python tests
inside one of them). The Java bindings built with JDK 27, and a `meetingDate` call returned the
expected date. Excel and C# were not built; one assertion in `check_dt_excel.py` was updated for the
`DT.CALENDAR_DATES.*` names and has not been run.

### Coverage and reloading (rest of D04)

- `calendar::with_coverage(calendar, first_date, last_date)` returns a `calendar_bounded`, which
  throws `std::invalid_argument` where an answer depends on a day outside the range. Calendars
  without coverage are unchanged.
- `calendar::register_calendars(names, calendars)` registers all or none, and `from_string` reads
  the names of one expression under one lock. The registry table version is now 3, so a module built
  with an older DateTime keeps its own registry.
- Counting and listing the business days of a calendar, sequence or union now looks day by day when
  it has no fast path, so it never looks past the end of the interval. This replaces the D08 check in
  `business_days` added in phase 3.
- Not added: calendar versions, digests or provenance. Market owns the holiday data. A reload that
  registers names one at a time can still be read half done.

| Check | Result |
|---|---|
| CMake Release with Python bindings, and XBench | 263 of 263; XBench passed, no value file changed |
| AddressSanitizer and UndefinedBehaviorSanitizer | 263 of 263 passed |
| Static Release | 262 of 262 passed |
| Bazel `build.test` | 2 of 2 test targets passed |
| ThreadSanitizer, registration and input-contract tests | no report |
| Instruments tests against this tree | 313 of 313 passed |
| `verify_integration.py`, install; clang-tidy on changed lines | passed; no finding |
| Java bindings | built, with `registerCalendars` and `withCoverage` |

`BenchmarkDateTime` against the phase 2 commit: median ratio 1.00 over 54 rows. One row is above
1.05, `union count 1` (16.0 to 17.0 ns). Not run: Excel, C#, Windows, and the full suite on Linux.
