# Code and performance review, 2026-12-01

## 1. Summary

- **Scope:** design, correctness and performance of the DateTime core library and its FpML component.
- **Versions:** `358ca64` (main), `9167d34` (branch `datetime-check-format`), and the working tree on
  that branch. The working tree holds the changes in section 2, uncommitted when this was written.
- **Result of the changes:** a 30-year daily-reset schedule on two calendars drops from 24.5 s to
  2.9 ms. An ordinary 30-year quarterly schedule drops from 70 µs to 32 µs.
- **Remaining potential, measured on tested prototypes:** a further 2.6x on both of those, about 185x
  on `date::to_string`, about 650x on `date::is_date`, and 2.7x on FpML validation.
- **Best next step:** replace the two `valid_date` helpers with a range comparison. It is two lines
  per file and takes about 40% off quarterly schedules (section 6, item 1).
- **Costs added by this branch:** larger code, slower library builds, and a few small slowdowns.
  They are listed in section 4.3.

## 2. Changes made

35 tracked files changed (476 insertions, 395 deletions) relative to `9167d34`, plus one new test file.

### 2.1 API contracts

| Change | Reason |
|---|---|
| `schedule_parameters_builder::create()` returns by value; an rvalue overload moves | `9167d34` returned a reference. It dangled (use-after-scope under ASan), and later setters changed earlier snapshots |
| `DATETIME_CHECK_VALUE` throws `std::invalid_argument` with the formatted message only | It was an unused alias of `DATETIME_CHECK`. The design follows PyTorch's `TORCH_CHECK_VALUE` |
| Checks that threw `invalid_argument` before `9167d34` use it again | The headers document that type |
| Three `std::logic_error` sites restored | Internal-state errors: moved-from document, unassigned payment, missing payment terms |
| Validation in `roll_day`, `roll_weekday`, `roll_nth_weekday`, `weekday` and `sequence` throws `invalid_argument` | The headers always documented it; the code threw `runtime_error`, also on main |
| Header comments corrected for `tenor`, `date + tenor`, `calendar` and `from_convention::adjust` | They named a type that does not exist, or omitted the contract |

### 2.2 Performance

| Change | Location |
|---|---|
| Binary search instead of a linear scan of the sorted holidays | `calendar_single::is_business_day` |
| Daily reset loop tests whether the next reset reaches the end, instead of counting every remaining business day at each step | `build_resets` in `src/schedule/schedule_extensions.cpp` |
| The same loop is bounded by calendar days, so a step such as `2147483647D` is not walked day by day | same |
| `date + tenor` decodes the civil date once | `src/date.cpp` |

### 2.3 Correctness

| Problem | Behaviour now |
|---|---|
| Infinite loops on invalid dates in `calendar_single` and `calendar_sequence` | Functions returning a date return an invalid date; `number_of_business_days` throws `invalid_argument` |
| Date formatting and parsing followed the global C++ locale (`2.024-01-05` under `de_DE`; `01Jan2024` rejected under `fr_FR`) | Independent of the global locale |
| Error messages and convention names followed the process locale | Classic locale; ASCII upper-casing |
| Debug and Release disagreed on tenor parsing, `date + tenor` and `(WD<=d)` | Identical in every build (section 2.4) |

### 2.4 Behaviour choices that need owner approval

Debug and Release disagreed in these cases, so one behaviour had to be chosen:

1. **Tenor values:** `0d` and large values such as `2000d` are accepted. The Debug limits contradicted
   each other (±1000 against ±36500 days). Integer overflow still throws.
2. **Tenor units:** an unknown unit (`3x`) throws in every build. Release used to return an empty tenor.
3. **Empty tenor string:** `""` gives an empty tenor, as documented. Debug used to throw.
4. **`date + tenor` range:** the Debug-only 1900–3000 limit is removed. Every build throws outside
   years ±32767, where Release used to wrap silently.
5. **`date + tenor` on an invalid date:** the result is invalid. Debug used to throw.
6. **`(MONDAY<=3)`:** may return a date in the previous month, like the other anchored rules.

### 2.5 Tests

- New file `Testing/Cxx/TestInputContracts.cpp`: 12 tests.
- Seven test files that `9167d34` had loosened to `std::exception` check exact types again.
- Malformed-date assertions in `TestDatetimeHelper.cpp` now run in Release as well as Debug.
- Against `9167d34`, with the compile-time return-type assertions removed so the file builds, 9 of the
  12 new tests fail in Release and 10 in Debug. The holiday-lookup and reset-grid tests pass on the
  old code in both, which shows that the performance changes do not alter results.

## 3. Verification

| Check | Result |
|---|---|
| Release, shared, C++20 | 161/161 |
| Debug, shared, C++20 | 161/161 |
| Debug with ASan and UBSan | 161/161, no reports |
| Release, static, C++23 | 161/161 |
| Bazel, static | pass |
| Relocated installed-package consumer | pass |
| clang-tidy on every changed source file and the new test | 0 project findings (100 in vendored libxml2 headers) |
| Windows, Linux, Bazel shared | not run |

## 4. Performance: measured comparison

### 4.1 Method

- Apple M4 Pro (10 performance and 4 efficiency cores), macOS 27.2.1, Homebrew clang 22.1.2,
  `-O3 -DNDEBUG`, shared library, system libc++. The machine was on battery.
- The same benchmark source and flags for every version, with correctness-equivalent work.
- Each figure is the median over three interleaved process runs of the median of 15 repetitions after
  warm-up. Runs longer than 0.5 s are timed once per process.
- Calendars hold 1,313 holidays (1970–2070). "Two calendars" is a `calendar_sequence` of two of them.
- **Noise:** the spread between runs is typically about 1%, but in some rounds a process ran about 40%
  slower throughout. The median of three rejects one such round. Differences under 5% are not
  significant.
- Allocation counts come from a replaced global `operator new`. Compare ratios, not absolute times,
  across machines.

### 4.2 Results

`9167d34` is within noise of `358ca64` on nearly every timing, so it is omitted.

| Operation | `358ca64` | Now | Speed-up |
|---|---:|---:|---:|
| Daily resets 30y, two calendars | 24.5 s | 2.91 ms | 8,400x |
| Daily resets 10y, two calendars | 2.73 s | 0.94 ms | 2,900x |
| Daily resets 5y, two calendars | 683 ms | 0.46 ms | 1,500x |
| Daily resets 1y, two calendars | 29.3 ms | 88 µs | 333x |
| Daily resets 30y, one calendar | 19.5 ms | 2.28 ms | 8.5x |
| Daily resets 10y, one calendar | 5.27 ms | 0.74 ms | 7.1x |
| Schedule 30y 3M, one calendar | 70.0 µs | 31.7 µs | 2.2x |
| Schedule 30y 3M, two calendars | 116 µs | 35.3 µs | 3.3x |
| Schedule 30y 3M, FRN roll | 341 µs | 73.1 µs | 4.7x |
| Schedule 30y 3M, compounding | 152 µs | 84.1 µs | 1.8x |
| ICMA 30y 1M, derived periods | 252 µs | 105 µs | 2.4x |
| ICMA 30y 1M, explicit 360-period context | 2.10 ms | 1.96 ms | 1.07x |
| `is_business_day`, one calendar | 296 ns | 22.9 ns | 13x |
| `is_business_day`, two calendars | 511 ns | 39.5 ns | 13x |
| `next_business_day`, one calendar | 445 ns | 32.7 ns | 14x |
| `add_business_days(2)`, one calendar | 849 ns | 57 ns | 15x |
| `add_business_days(252)`, one calendar | 1,445 ns | 194 ns | 7.4x |
| `add_business_days(252)`, two calendars | 230 µs | 13.4 µs | 17x |
| `number_of_business_days` 20y, one calendar | 955 ns | 944 ns | 1.0x |
| `number_of_business_days` 20y, two calendars | 4.45 ms | 0.26 ms | 17x |
| MODIFIED_FOLLOWING `adjust`, one calendar | 464 ns | 39 ns | 12x |

### 4.3 Costs added by this branch

| Cost | `358ca64` | Now | Cause |
|---|---:|---:|---|
| `date + tenor(3M)` | 12.6 ns | 13.8 ns (+9%) | Range check. The first version of this change cost 21.2 ns; this review found and fixed it |
| `date::from_string`, ISO | 141 ns | 155 ns (+10%) | Classic locale on the stream; removed by item 4 in section 6 |
| BUS/252 fraction | 57 ns | 62 ns (+10%) | Invalid-date check; removed by items 2 and 3 |
| Failing `bdc::from_string` | 33.6 µs | 40.2 µs (+20%) | `std::format` message; error path only |
| Library `__text` | 205 KB | 244 KB (+19%) | `std::format` in checks; `9167d34` was 257 KB |
| Exception tables | 11.6 KB | 25.3 KB | same |
| Core library build, CPU time | 11.2 s | 19.4 s (+74%) | same; also `9167d34` |

### 4.4 Scaling

Daily resets, two calendars. The old code is quadratic and the new code is linear. This run used a
different holiday set from section 4.2.

| Years | `358ca64` | Now |
|---:|---:|---:|
| 1 | 29.0 ms | 0.046 ms |
| 2 | 111 ms | 0.094 ms |
| 5 | 686 ms | 0.249 ms |
| 10 | 2,758 ms | 0.532 ms |
| 20 | not run | 1.09 ms |
| 50 | not run | 2.88 ms |

`is_business_day` against the number of holidays:

| Holidays | `358ca64` | Now |
|---:|---:|---:|
| 100 | 36 ns | 31 ns |
| 1,000 | 200 ns | 33 ns |
| 10,000 | 1,814 ns | 46 ns |
| 100,000 | 10,992 ns | 58 ns |

A `calendar_sequence` still costs time proportional to its members: 34, 47, 70 and 112 ns for 1, 2, 4
and 8 calendars. `add_business_days(252)` on it walks day by day: 7.6, 12.8, 23 and 46 µs.

### 4.5 Threads

Throughput of the current working tree with all threads sharing one calendar:

| Threads | Registry lookup (M/s) | `bdc::from_string` (M/s) | `is_business_day` (M/s) | Schedule 10y (k/s) | Daily resets 10y (k/s) | `to_string` (M/s) |
|---:|---:|---:|---:|---:|---:|---:|
| 1 | 80.8 | 6.35 | 45 | 93 | 1.5 | 0.52 |
| 2 | 51.2 | 3.49 | 90 | 170 | 2.4 | 0.68 |
| 4 | 23.1 | 3.41 | 180 | 318 | 5.6 | 1.84 |
| 8 | 27.1 | 2.12 | 360 | 613 | 9.5 | 2.12 |
| 10 | 32.0 | 2.44 | 450 | 748 | 10.1 | 2.12 |

- Calendar queries scale linearly, and schedules about 8x on 10 threads.
- **Registry lookups and `from_string` get slower with more threads.** All lookups share one mutex and
  one `shared_ptr` reference count. Resolve conventions once and reuse them, or publish the map as an
  immutable snapshot.
- `to_string` stops scaling at about 8 threads. It performs 53 allocations per call.

### 4.6 Where the time goes

CPU samples of the current working tree, excluding idle frames. Categories overlap little, but the
rows do not add up to 100%.

| Workload | Civil-date conversion | Calendar | Allocation and tree nodes | Other |
|---|---:|---:|---:|---|
| Schedule 30y 3M | 68% | 15% | 1% | |
| Compounding 30y | 56% | 10% | 11% | 527 allocations per schedule |
| Daily resets 30y, two calendars | 14% | 65% | 6% | `build_resets` itself 16% |
| FpML validation | 3% | 0% | 8% | type-inheritance string lookups 78% |

### 4.7 FpML

Corrected `ird-ex30` fixture (10 KB, two legs):

| Step | Time |
|---|---:|
| Parse | 65 µs |
| Validate, warm | 748 µs |
| `read_swap_legs` | 792 µs |
| Building the two schedules alone | 19 µs |
| First `validate()` in the process | 38.6 ms, +21 MB resident, 10.4 MB of C++ allocations |

- `read_swap_legs` validates on every call, then builds each schedule and discards it.
- `reader::calendar_for` builds a new `calendar_sequence` for each adjustment node that lists several
  business centres.
- The first call copies 2.4 MB of schemas to the heap, builds the type maps and compiles the XSD.

### 4.8 Memory, start-up and headers

- `date` is 4 bytes and `tenor` 8. `calculation_period` is 104, `schedule_parameters` 888, and
  `relative_date_offset` 88. `optional<size_t>` takes 16 bytes in `calculation_period`.
- A 30-year daily-reset schedule on one calendar makes 8,828 allocations (805 KB). With section 6
  items 1 to 8 combined that becomes 168 allocations (279 KB).
- Loading the library adds about 0.3 ms to process start.
- Including `date.h` costs 0.53 s of front-end time. `<chrono>` alone costs 0.43 s, so trimming the
  project's own headers can save at most about 20%.

## 5. Corrections to earlier statements in this review

1. **Code size:** the first report said 246 KB to 328 KB. Those were page-rounded segment sizes. The
   `__text` section grew from 205 KB to 257 KB in `9167d34` and is 244 KB now.
2. **Out-of-line failure functions:** the first report recommended them for code size. Measured on
   `DATETIME_CHECK_VALUE`, they save only 1% of `__text` and about 8 KB of exception tables. Most of
   the growth is `std::format` itself. `DATETIME_CHECK` was not measured separately.
3. **Bitmap calendars:** they help queries greatly, but cost about 0.2 ms to build. Merging on each
   `from_string("…,GBLO,USNY")` call made it roughly 1,000x slower in the prototype (0.27 µs to 262 µs),
   and `read_swap_legs` 5x slower. Merged calendars must be cached.
4. **Reset-loop one-liner:** the version first suggested would have walked very long steps day by day.
   The implemented version is bounded and has a test.

## 6. Remaining optimisations, measured on prototypes

Each item was built in a scratch copy. All of them combined pass 161/161 tests in Release and under
ASan and UBSan. Differential checks found no mismatches:

- 24,000 random dates, 5 calendar functions each, across random weekends and holiday sets;
- 522,324 date strings formatted, and round-tripped for years 1000–9999;
- 60,000 fuzzed `is_date` inputs;
- 3.7 million `valid_date` inputs.

Ordered by benefit for effort:

| # | Optimisation | Measured effect (now → prototype, item alone unless noted) | Effort and risk |
|---:|---|---|---|
| 1 | `valid_date` and `valid`: compare against the chrono year range instead of three civil conversions ([schedule.cpp:50](src/schedule/schedule.cpp#L50), [schedule_extensions.cpp:22](src/schedule/schedule_extensions.cpp#L22)) | Schedule 30y 3M 31.6 → 18.5 µs; compounding 83.5 → 52.1 µs; daily 30y, one calendar 2.27 → 1.65 ms | Very small, low |
| 2 | Inline `date` in the header (later `constexpr`) | Date difference 1.42 → 0.08 ns; y+m+d 13.6 → 3.2 ns; schedule 30y 31.5 → 21.8 µs | Small. Changes the binary interface; check the Windows exports |
| 3 | Bitmap calendars with prefix counts (Strata's `ImmutableHolidayCalendar` approach), with a merged bitmap for sequences | `is_business_day` 22.9 → 1.8 ns, two calendars 39.7 → 2.1 ns; 20y count 841 → 4 ns, two calendars 259 µs → 4 ns; add 252 on two calendars 13.3 µs → 36 ns | Medium. Cache merged calendars, bound the range, and scan bits directly for small steps. Alone it does not speed up one-calendar daily resets |
| 4 | Remove regex and streams from `to_string`, `is_date` and ISO parsing ([date.cpp:364](src/date.cpp#L364), [date.cpp:525](src/date.cpp#L525)) | `to_string` 1,886 → 10 ns, 53 → 0 allocations; `is_date` 2,594 → 4 ns, 96 → 0 allocations; ISO parse 156 → 6 ns | Small, low. Also lets malformed dates be rejected |
| 5 | Copy only the overlapping periods of an explicit ICMA context ([schedule_extensions.cpp:260](src/schedule/schedule_extensions.cpp#L260)) | 1.95 ms → 125 µs; 1.14 MB → 103 KB allocated | Small. Keep whole-context validation, once per schedule |
| 6 | Reset loop: sorted vector instead of `std::map`; reuse and reserve vectors ([schedule_extensions.cpp:598](src/schedule/schedule_extensions.cpp#L598)) | Daily 30y, one calendar 2.26 → 1.71 ms; far fewer allocations | Small, low |
| 7 | Decode each date once in 30/360 and ACT/ACT | 30/360 28.7 → 14.4 ns; 30E/360 ISDA 40.2 → 17.9 ns; 30U/360 35.6 → 15.9 ns | Small, low |
| 8 | FpML: cache the ancestor chain instead of walking string maps for every rule ([rules.cpp:21](src/fpml/rules.cpp#L21)) | Validate 748 → 273 µs; `read_swap_legs` 792 → 317 µs | Small, low |
| 9 | FpML: cache calendars by business-centre set; reuse the validation result and built schedule | Not measured; required before item 3 | Medium |
| 10 | Compounding: call the grid directly instead of building full parameters per payment ([schedule_extensions.cpp:911](src/schedule/schedule_extensions.cpp#L911)) | Not measured; targets most of the 527 allocations | Small |
| 11 | Registry: immutable snapshot instead of one mutex | Not measured; see section 4.5 | Medium |
| 12 | FpML: embed schemas as `string_view` instead of heap strings | Not measured; about 2.4 MB less heap | Small |

**Items 1 to 8 combined:**

| Operation | `358ca64` | Now | Prototype |
|---|---:|---:|---:|
| Schedule 30y 3M, one calendar | 70.0 µs | 31.6 µs | 12.0 µs |
| Schedule 30y 3M, two calendars | 116 µs | 35.2 µs | 12.1 µs |
| Schedule 30y 3M, compounding | 152 µs | 83.5 µs | 39.1 µs |
| Schedule 30y 3M, FRN roll | 341 µs | 74.1 µs | 28.0 µs |
| Daily resets 30y, one calendar | 19.5 ms | 2.27 ms | 1.12 ms |
| Daily resets 30y, two calendars | 24.5 s | 2.88 ms | 1.09 ms |
| ICMA 30y 1M, explicit context | 2.10 ms | 1.96 ms | 62 µs |

**LTO:** a static ThinLTO build of the current tree gives 22.4 µs for the 30-year quarterly schedule,
about the same as item 2. Once `date` is inline, LTO adds almost nothing, so item 2 is the better
investment.

## 7. Open findings, not changed

**Correctness**

- Malformed dates are accepted: `2024-01-1x`, `01January`, `1Jan20245`.
- Dates built outside chrono's year range wrap (`date(40000, 1, 1)`); an invalid date prints as a real one.
- 1/2 and 1/4 day counts change value or sign when a context is passed.
- The convention parser accepts `(15)junk` and `(15,)`, rejects `SFE`, `TBILL` and weekday rolls, and
  maps `FRN` to modified following.
- `roll_nth_weekday` accepts n = 6 and 7, which can never succeed; the header documents 1 to 5.
- ACT/29 uses 365 for 2021–2025, although the period contains 29 February 2024. The intended rule needs
  confirming.
- FpML diagnostics are iterated in pointer order, so the first one reported can vary (code reading only).
- FpML BUS/252 legs always fail because no calendar is passed (code reading only).

**Design**

- Headers install as `date.h`, `tenor.h` and `common/hash.h` at the include root. Move them under
  `datetime/`.
- The day-count `from_string` is an untagged free function, so no other enum can have one.
- The overflow-checked date shift exists in four places, and FpML's `leg` and `implied_grid` overlap.
- About 40 public macros are unused, and the header defines global `__uint32_t`-style aliases.
- `DATETIME_API` is shared by both libraries, so building the FpML DLL on Windows marks core symbols as
  exports (code reading only).
- libxml2 is built shared and may come from `find_package`, against the rule that private leaf
  libraries are static and bundled.
- Double-negated conditions such as `DATETIME_CHECK_VALUE(!(!x), …)` remain from `9167d34`.
- There is no benchmark suite in the repository, which is why the quadratic reset loop went unnoticed.

## 8. Recommended order

1. Review section 2.4, then commit the current changes.
2. Items 1, 4, 5, 6, 7 and 8 of section 6: small, local and already prototyped.
3. Item 2 (inline `date`), checked on Windows and Linux.
4. Items 9 and 3, in that order.
5. Add a benchmark suite with the workloads of section 4.2, and run it in CI.
6. Items 10 to 12 and the open findings of section 7.

The benchmark harness and prototype patches used here are scratch files and are not in the repository.
