# Calendar combination performance

30 December 2026. Covers the baseline and bounded-calendar steps of
[DateTime_Performance_Optimization_Plan.md](DateTime_Performance_Optimization_Plan.md),
then nested combinations. Baseline: `e046738`.

## Result

Every `calendar_sequence` and `calendar_union` built from the library's calendars now
runs on 64-day words: flat or nested, with or without coverage. A combination holding a
custom calendar still loops day by day.

| 30-year workload | `e046738` | Bounded step | Nested step (now) |
|---|---:|---:|---:|
| Bounded pair, count | 49.5 µs | 284 ns | 290 ns |
| Bounded pair, 7,500-day shift | 109 µs | 278 ns | 286 ns |
| Nested `(a~b)+c`, count | 41.0 µs | 54.0 µs | 1.02 µs |
| Nested `(a+b)~c`, count | 44.8 µs | 60.2 µs | 1.52 µs |
| Nested `(a~b)+c`, 7,500-day shift | 96 µs | 113 µs | 1.87 µs |
| Portfolio of 4,000 schedules, bounded | 110.5 ms | 23.5 ms | 23.7 ms |

The costs: **very short queries on nested combinations are slower**, and a few small
flat cases are too (see [Regressions](#regressions)).

## Behaviour changes

**A combined calendar does not check its members' coverage** (owner's decision). It
takes their holidays to cover every date it is asked about, in every method and at any
depth.

- Outside a member's loaded data, a holiday is read as a business day. Before, the
  combination threw `std::invalid_argument`.
- A `calendar_bounded` used on its own still checks its range, including one that wraps
  a combination.

**One degenerate case answers where it used to throw.** If a sub-combination has no
open weekday at all (say `a+b` with weekends that together cover the week) inside a
union, a multi-day shift now returns the union's next open days. Before, it failed with
"no business day common to all". `next_business_day` still throws.

## Changes

All in `src/calendar/`; no public type changes size or layout.

- `data_of()` reads through `calendar_bounded` wrappers.
- Counts and shifts pick one of three readers, resolved on each call:
  1. plain members, read directly;
  2. members with wrappers, unwrapped into a pointer list;
  3. nested combinations, flattened into a tree and evaluated per 64-day word
     (AND of open days for a sequence, OR for a union).
- No allocation up to four wrapped members, or eight tree nodes.
- Shifts walk words with `std::popcount` instead of jumping weeks. A one-day union
  shift keeps the plain step.

Using the tree for flat calendars too was tried and rejected: it made short bounded
queries twice as slow (portfolio 23 ms → 34 ms).

## Measurement

- Apple M4 Pro, macOS (Darwin 27.2.0), **on battery**, no CPU pinning.
- Homebrew clang 23.1.7, C++20, `-O3 -DNDEBUG`, shared library, no LTO or profiler.
- One benchmark binary run against three libraries; medians of 5 rotating runs.
- CPU cache counters were not collected.

`BenchmarkDateTime` takes `calendars`, `portfolio` or `core`.

### Counts and shifts (ns): `e046738` → now

| Shape | Workload | Plain | Bounded |
|---|---|---:|---:|
| single | count 30y | 3.3 → 3.3 | 5.5 → 5.5 |
| pair | count 1d | 5.1 → 5.2 | 6.8 → 8.5 |
| pair | count 1y | 14.8 → 15.2 | 1,642 → 18.9 |
| pair | shift 2 | 18.0 → 20.9 | 30.7 → 15.5 |
| pair | shift 250 | 46.3 → 32.7 | 3,699 → 37.8 |
| three | count 30y | 394 → 397 | 78,587 → 485 |
| three | shift 2 | 27.3 → 18.4 | 49.2 → 16.9 |
| `(a~b)+c` | count 1d | 6.3 → 26.0 | 8.1 → 26.8 |
| `(a~b)+c` | count 1m | 116 → 30.8 | 185 → 31.8 |
| `(a~b)+c` | count 1y | 1,374 → 59.8 | 2,156 → 61.0 |
| `(a~b)+c` | shift 1 | 17.4 → 41.8 | 27.5 → 42.2 |
| `(a~b)+c` | shift 250 | 3,283 → 116 | 6,405 → 117 |

A nested combination gains from about a week onwards. Below that, resolving the tree
costs more than looking at a few days.

### Schedules (µs or ms)

| Workload | `e046738` | Bounded step | Now |
|---|---:|---:|---:|
| Daily resets 30y, plain pair | 135.8 µs | 119.8 µs | 120.0 µs |
| Daily resets 30y, bounded pair | 180.1 µs | 136.2 µs | 138.2 µs |
| Daily resets 60y, bounded pair | 360.0 µs | 270.0 µs | 275.7 µs |
| Quarterly 30y, BUS/252 | 3.84 µs | 3.84 µs | 3.88 µs |
| Portfolio of 4,000, plain | 25.0 ms | 23.6 ms | 23.4 ms |
| Portfolio of 4,000, bounded | 110.5 ms | 23.5 ms | 23.7 ms |

The daily-reset schedule code is unchanged; optimising it is step 5.

### Memory and allocations

Allocation counts are unchanged in every measured workload. Flat and nested counts in
the benchmark allocate nothing. A 30-year daily schedule makes 139 allocations (388 KB)
and the portfolio 44,601 (77 MB).

## Regressions

Against `e046738`, more than 5% slower.

| Workload | Before → now (ns) | Cause |
|---|---:|---|
| Nested, count 1d | 6–10 → 26–27 | Resolving the tree |
| Nested `(a~b)+c`, shift ±1 or ±2 | 16–28 → 39–44 | Resolving the tree |
| Nested `(a+b)~c`, shift ±2 | 25–27 → 43 (plain) | Resolving the tree |
| `is_business_day`, two calendars | 2.7–2.9 → 3.3–3.8 | Wrapper check per member |
| Bounded count 1d, two calendars | 6.5–6.9 → 7.3–8.5 | Resolving the wrappers |
| Plain pair, shift ±2 | 15–19 → 20–22 | Unclear: timings swing between about 13 and 21 ns across runs |
| Wrapper around a plain sequence, shift ±1 | 13.9 → 17.6 | **Not explained** |
| Plain count 1d or 1m, shift ±1, some shapes | up to 2 ns | **Not explained** |

**Bounded three-member sequence counts** are still 200 times faster than the baseline
but 25% slower than after the bounded step (386 → 485 ns at 30 years), with no source
change to that loop. Keeping the loop out of line did not help. Loop timings here move
by up to 1.5× with code generation alone.

## Verification

- CMake: 263 unit tests and `datetime.xbench` (values and speeds against Strata) pass.
  The Strata reference files were not touched.
- AddressSanitizer and UBSan: the 263 unit tests pass.
- A differential test compares random combinations up to four levels deep, with
  coverage wrappers at any level, against a day-by-day oracle. Deliberately breaking
  the AND/OR rule, the member walk or the heap spill makes it fail.
- `lintrunner` is clean on the changed source files.
- Not run: Bazel, Windows, Linux, and the Python, Java, C# and Excel binding tests. No
  source file was added or removed.

## Remaining bottlenecks and next step

1. Daily-reset generation is dominated by per-day `next_business_day` and
   `is_business_day` calls (step 5). This is now the largest schedule cost.
2. Short business-day shifts and adjustments (step 3): `next_business_day` on a
   combination still steps day by day.
3. `business_days()` on a combination loops day by day.
4. The portfolio's allocations have not been profiled (step 6).

Materialising composite bitmaps is not justified: a flat 30-year count takes under
500 ns and a nested one about 1.5 µs.
