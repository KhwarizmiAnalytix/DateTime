# Schedule design and performance review

27 December 2026 · revision `e62c1b5` · Apple M4 Pro, Clang (Homebrew LLVM), Release `-O3`, static library

**Conclusion.** The model is sound: dates are rolled unadjusted first, then each date type is adjusted independently, and the result is immutable. The cost is in the layers around it. A prototype that keeps every public signature built a 30-year quarterly floating leg 3.4× faster, the same leg with the settings Instruments uses 4.2× faster, and daily resets 5.2× faster. Its output was identical to the current code in every comparison. The review also found two defects in existing behaviour, listed first because they affect results.

**Status.** Both defects are fixed and the speed changes are applied, on top of `e62c1b5`. See [Implementation](#implementation) for the final measurements. Everything below that section describes the code and the prototype as reviewed, so its line links refer to `e62c1b5`.

## Implementation

**Defect 1.** Compounding at the accrual frequency now repeats the accruals. At another frequency, a leg without a roll convention keeps the day of the month it is generated from. Two further cases now work: a leg with a roll convention and an initial stub that starts off its roll day, and accruals that were combined or given as explicit dates.

**Defect 2.** Payment boundaries are generated from the stated dates, then moved to the boundary that replaced them.

**What changes for callers.** Compounding dates and fractions change for legs that had defect 1. Terms that used to throw because of either defect now produce a schedule. In 90,000 random parameter sets, no schedule that was already valid changed its accruals, payments, resets or exchanges.

**Speed.** Original code against final code, as thread CPU time; instruction counts in thousands.

| Workload | Before | After | Faster | Instructions | Allocations |
|---|---:|---:|---:|---:|---:|
| 1Y quarterly floating leg | 2.8 µs | 0.6 µs | 4.5× | 42 → 13 | 25 → 13 |
| 30Y quarterly floating leg | 65.8 µs | 12.2 µs | 5.4× | 898 → 226 | 271 → 134 |
| Same, Instruments settings | 80.7 µs | 12.3 µs | 6.6× | 1,079 → 228 | 284 → 134 |
| Same, Instruments settings, two calendars | 124.9 µs | 17.2 µs | 7.3× | 1,495 → 310 | 284 → 134 |
| 30Y, 1M accruals, 3M payments | 177.1 µs | 37.5 µs | 4.7× | 2,430 → 658 | 765 → 368 |
| 30Y monthly compounding | 198.7 µs | 52.9 µs | 3.8× | 2,825 → 904 | 1,241 → 258 |
| 30Y ACT/ACT ICMA | 69.1 µs | 17.5 µs | 4.0× | 967 → 345 | 391 → 254 |
| 30Y per-period resets | 252.8 µs | 31.2 µs | 8.1× | 3,509 → 596 | 1,711 → 256 |
| 30Y daily resets | 1,368.8 µs | 165.4 µs | 8.3× | 17,814 → 3,141 | 525 → 148 |
| 30Y daily resets, adjusted | 2,079.3 µs | 205.5 µs | 10.1× | 25,455 → 3,910 | 8,178 → 161 |
| 20Y daily accruals, combined | 2,603.5 µs | 126.2 µs | 20.6× | 37,297 → 2,176 | 27 → 6 |

Calendar construction did not get slower in any way that matters: 1.45 µs before, 1.62 µs after, for 396 holidays. The weekend pattern is now filled a word at a time.

**Verification.** The fixed code before and after the speed changes gave identical results, error messages included, on more than 200,000 random parameter sets. These include supplied accrual dates, supplied ICMA grids and notional changes, which the review had not covered. XBench found all 284 values equal to the Strata references. It still reports a failure, because all 86 C++ speeds are 1.3–6.6× faster than the stored ones and its speed tolerance is 15%; the stored speeds were not updated. AddressSanitizer and UndefinedBehaviorSanitizer reported nothing. Instruments was not built, because its Market dependency needs a Numericals package that was not available. Windows and Linux were not tested.

**Consumers must be rebuilt.** The layout of `calendar_single` changed and small `date` functions are now inline.

**Still open.** Splitting the constructor, variants for exclusive modes, flat reset storage and link-time optimisation were not part of this change. Neither was a third defect, described next.

**Third defect, not fixed: ICMA stubs at month end.** Without a roll convention, a final stub that starts on a short month end gets its nominal period from the short day. For a monthly leg from 31 January to 20 March 2024 with a short final stub, the stub 29 February – 20 March is measured against 29 February – 29 March and gives 0.057471. With `LAST_DAY` it is measured against 29 February – 31 March and gives 0.053763. The original code does the same. Until it is fixed, set a month-end roll convention on such legs.

## Defects

### 1. Compounding dates do not follow the accruals at month end

`build_compounding` generates a new grid from the start of each payment period ([schedule_extensions.cpp:1157](../src/schedule/schedule_extensions.cpp#L1157)). Accruals are generated from the start of the leg. Without a roll convention, the original day is lost as soon as a payment period starts on a shorter month.

Example: 31 January to 31 July 2024, monthly accruals, 3M payments, monthly compounding, ACT/ACT ICMA, no roll convention.

| Accrual | Compounding period | Problem |
|---|---|---|
| 29 Feb – 31 Mar, 0.08333 | 29 Feb – 31 Mar, **0.08871** | Regular period treated as a stub |
| 30 Apr – 31 May | 30 Apr – **30 May** | Wrong boundary |
| 31 May – 30 Jun | **30 May** – 30 Jun | Wrong boundary |
| 30 Jun – 31 Jul | 30 Jun – **30 Jul**, then **30 Jul – 31 Jul** | Extra one-day period |

The 0.08871 has a second cause. [Line 1182](../src/schedule/schedule_extensions.cpp#L1182) classifies a stub by stepping forwards only, whereas accruals step both ways ([schedule.cpp:482](../src/schedule/schedule.cpp#L482)). With an explicit `EOM` roll all six periods are correct.

**Fix.** When the compounding frequency equals the accrual frequency, reuse the accrual boundaries. Otherwise anchor the grid on the leg. Use one stub test for both. This changes results, so it needs its own change and tests.

### 2. Combining equal dates breaks an ungrouped payment frequency

`combine_equal_adjusted_dates_` removes accrual boundaries, but `payment_groups` regenerates the payment grid without knowing which were removed ([schedule_extensions.cpp:536](../src/schedule/schedule_extensions.cpp#L536)). Daily accruals from 6 to 22 January 2026, FOLLOWING, with 4D payments throw "Payment boundaries must coincide with calculation boundaries", because 10 January is a Saturday.

Setting `group_calculation_periods_` avoids it, and Instruments always does. **Fix:** map a removed payment boundary to the one that replaced it, or reject the two options together with a message that names them.

### Minor

- An effective date with a time of day is rejected as "Date reference resolves to an invalid date". The message should say that a midnight date is required.

## Where the time goes

Sampling a 30-year quarterly leg shows most time in one-line `date` accessors and in business-day checks, not in schedule logic.

| Cause | Location | Effect |
|---|---|---|
| Small `date` functions are compiled out of line | [date.cpp](../src/date.cpp) | Every `invalid()`, `ymd()` or `+ 1` is a function call |
| Holiday lookup is a binary search for every day tested | [calendar_single.cpp:106](../src/calendar/calendar_single.cpp#L106) | Repeated for each step of each offset |
| Combining dates generates the grid twice | [schedule.cpp:430](../src/schedule/schedule.cpp#L430) | Instruments sets this flag on every rate leg; about 20% more instructions even when nothing is combined |
| Combining erases from the middle of a vector | [schedule.cpp:290](../src/schedule/schedule.cpp#L290) | Quadratic for daily accruals |
| Up to six roll adjustments per period to classify a stub | [schedule.cpp:480](../src/schedule/schedule.cpp#L480) | The same tests are evaluated twice |
| Payment grouping and compounding copy all parameters (960 bytes plus containers) | [schedule_extensions.cpp:536](../src/schedule/schedule_extensions.cpp#L536), [1133](../src/schedule/schedule_extensions.cpp#L1133) | Copies and repeated endpoint resolution |
| Endpoints go through string-keyed maps even when both are plain dates | [schedule_extensions.cpp:97](../src/schedule/schedule_extensions.cpp#L97) | Paid for every grid, including sub-grids |
| Per-period resets build a complete `schedule` for each accrual | [schedule_extensions.cpp:621](../src/schedule/schedule_extensions.cpp#L621) | Only its boundaries are used |
| A temporary boundary vector per accrual, and a `std::map` node per adjusted reset | [schedule_extensions.cpp:848](../src/schedule/schedule_extensions.cpp#L848), [920](../src/schedule/schedule_extensions.cpp#L920) | 8,178 allocations for 30 years of adjusted daily resets |

## Measured improvement

The prototype was built in three cumulative steps. Values are thousands of retired instructions per schedule, which other processes disturb far less than time.

| Workload | Now | 1. Inline `date` | 2. Calendar bitmap | 3. Schedule code | Fewer instructions | CPU time |
|---|---:|---:|---:|---:|---:|---:|
| 1Y quarterly floating leg | 42 | 31 | 27 | 13 | 3.3× | 2.8× |
| 30Y quarterly floating leg | 899 | 617 | 499 | 228 | 3.9× | 3.4× |
| Same, Instruments settings | 1,079 | 738 | 593 | 230 | 4.7× | 4.2× |
| Same, Instruments settings, two calendars | 1,496 | 989 | 694 | 313 | 4.8× | 4.8× |
| 30Y, 1M accruals, 3M payments | 2,430 | 1,699 | 1,434 | 662 | 3.7× | 2.8× |
| 30Y monthly compounding | 2,825 | 2,082 | 1,842 | 727 | 3.9× | 3.2× |
| 30Y ACT/ACT ICMA | 967 | 700 | 583 | 347 | 2.8× | 2.5× |
| 30Y per-period resets | 3,533 | 2,616 | 2,251 | 604 | 5.8× | 4.9× |
| 30Y daily resets | 17,815 | 10,541 | 6,306 | 3,210 | 5.5× | 5.2× |
| 30Y daily resets, adjusted | 25,455 | 17,168 | 12,009 | 3,995 | 6.4× | 6.0× |
| 20Y daily accruals, combined | 37,297 | 32,205 | 30,872 | 2,080 | 17.9× | 14.3× |

In CPU time, the 30-year leg fell from 65.7 to 19.2 µs, the Instruments version from 80.7 to 19.3 µs, and daily resets from 1,362 to 264 µs. Allocations for the 30-year leg fell from 271 to 134.

**Link-time optimisation alone** (`DATETIME_LTO_MODE=thin`, no source change) gave 1.5× on the 30-year leg and 1.9× on daily resets. It is off by default. It overlaps with step 1; the combination was not measured.

**Cost.** The bitmap raised construction of a calendar with 396 holidays from about 1.5 to 14 µs. The prototype fills it one day at a time; filling the weekend pattern a word at a time should reduce that. Memory is about 1.5 KB for 33 years, and spans over 400 years keep the binary search.

## Recommended changes

| Order | Change | Risk |
|---|---|---|
| 1 | Fix defects 1 and 2, with tests | Changes results for defect 1 |
| 2 | Inline the small `date` functions in [date.h](../include/date.h) | Consumers must be rebuilt |
| 3 | Add the bitmap to `calendar_single` | Changes its layout; consumers must be rebuilt |
| 4 | Restructure schedule generation, as below | Internal only |
| 5 | Enable thin LTO for release builds, if it still helps after 2–4 | Toolchain support |
| 6 | Consider flat reset storage | Breaks the public API |

Step 4 consists of:

- one internal grid function that takes resolved dates, used by accruals, payments, resets and compounding instead of copied `schedule_parameters`;
- combining dates in a single pass over boundaries already generated;
- a direct path when both endpoints are plain dates;
- one stub test that evaluates each roll once and shares it between neighbouring periods;
- a cursor over the ordered reset grid, and a sorted vector in place of the map;
- skipping the coupon context for day counts that do not read it.

## Design improvements

**Modes expressed as flags.** `schedule_parameters` allows combinations that are only rejected at run time. A payment convention is one of term, frequency or grouped; a reset convention is one of per accrual, periodic grid, explicit dates, term or divided per accrual. A `std::variant` for each would make invalid combinations impossible to state and let the builder report errors early. `combine_equal_adjusted_dates_`, `stub_by_period_length_`, `group_calculation_periods_` and `per_calculation_period_` all select Strata behaviour, so one named preset could set them consistently.

**One long constructor.** The `schedule` constructor resolves, generates, adjusts, classifies, counts and assigns payments in about 150 lines ([schedule.cpp:427](../src/schedule/schedule.cpp#L427)). Named phases would be easier to test. `frequency`, the valid-date check and the null-safe adjustment each exist twice, in `schedule.cpp` and `schedule_extensions.cpp`.

**Reset storage (applied for one reset).** Each accrual owned a vector of resets. This accounted for 120 of the remaining 134 allocations on the 30-year leg. `calculation_period::reset_periods_` is now a [`short_vector`](../include/common/short_vector.h), which stores a single reset without allocating. An accrual with several resets still allocates once. One vector on the schedule with an offset per accrual would remove that too, but `reset_periods_` is public and Instruments reads it.

**Not recommended.**

- *Vectorization.* Rolls and adjustments are virtual calls, and business-day steps depend on the previous day.
- *A cache inside the library.* Parameters have no equality or hash, and calendars are shared pointers. A caller that prices many identical legs can keep the schedule itself, which is immutable.

## Benchmark coverage

- The schedule cases in [BenchmarkDateTime.cpp](../Testing/Cxx/BenchmarkDateTime.cpp) have no payments, roll, accrual adjustment or fixing offset. That omits most of the work above. Add the 30-year floating leg with Instruments settings, and combined daily accruals.
- XBench schedule cases have at most 12 accruals, so they do not show costs that grow with length.
- The untracked C++ `.new.json` files of 27 December are 1.3–1.9× slower than the accepted speeds in every group, including day counts. The schedule values are unchanged. A uniform change points to a busy machine rather than a regression; other builds were running during this review. Do not accept those speeds. Measure again on an idle machine.

## Method and limits

- Each variant ran twice, interleaved. Every run took the best of nine batches. The machine was under heavy load, so prefer the instruction counts to the times. Times are thread CPU time.
- Output digests cover every date, index, stub flag and year fraction. Baseline and final prototype agreed on 90,000 random parameter sets, of which 29,059 were valid; the rest threw the same message. Steps 1 and 2 agreed on a separate 60,000. The generator covers rolls, stubs, relative dates, payments, resets, FX, principal and compounding. Supplied accrual dates, supplied ICMA grids and notional change dates were not covered.
- The prototype preserves both defects, so their fixes are not included in these numbers.
- The C++ suite passed 241 of 241 tests on both the current code and the prototype. AddressSanitizer and UndefinedBehaviorSanitizer reported nothing on 16,000 random cases.
- Not tested: Windows, Linux, shared-library speed, Bazel, language bindings and Instruments itself.
