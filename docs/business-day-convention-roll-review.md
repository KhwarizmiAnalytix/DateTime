# Does business_day_convention::roll cover all use cases?

**No.** Both overloads cover ordinary signed durations and explicit IMM offsets.
The most consequential gaps are a missing date that can become a real date,
a time-of-day error that can move a CDS roll by a quarter, and unchecked
arithmetic near date and integer limits. There is also a separate issue in how
callers choose a maturity rule. DateTime already has the conditional month-end
behavior needed by the sampled IBOR fixtures.

This review covers the [two overloads](../src/business_day_convention/business_day_convention.cpp#L38),
the [FRN override](../src/business_day_convention/business_day_convention_from_convention.cpp#L230)
and the local Market and Instruments callers. The findings describe the code
before the fix. The recommendations are now implemented; see
[Resolution](#resolution).

## Findings in priority order

### 1. A missing date can become a real CDS date

**High priority.** The duration overload calls `adjust` for zero and for W/M/Y
without first checking for a missing date. The [CDS branch](../src/business_day_convention/business_day_convention_from_convention.cpp#L186)
reads the month and year of the missing sentinel. With this C++ build,
`IMMCDS.roll(date{}, "1M")` returned a non-missing date in year 20599. The
Python binding reported an overflow for that year. The exact year depends on
the implementation. The defect is that the missing value acquired a date.

For the same missing start and duration, `FOLLOWING,WK` and `EOM` propagated
the missing date. `TBILL,WK` and `NEAREST_PRECEDING,WK` rejected a business-day
query. `(3,FRI)` reported a nonexistent weekday in a fictitious month.
An actual IMM offset such as `1IM` already rejects a missing reference.

**Recommendation.** Validate the tenor first. For valid durations, handle a
missing date before calendar arithmetic and before the FRN override enters
`advance`. Cover direct `adjust` calls too. Propagating the missing date agrees
with the existing [duration tests](../Testing/Python/test_tenor.py) and the
[proposed missing-date policy](improvement-roadmap.md). Keep the explicit
invalid-reference error for IMM offsets.

### 2. A clock value can change the CDS quarter

**High priority for timestamp inputs.** The [date type](../include/date.h#L32)
includes seconds in comparisons. The CDS rule builds its candidate at midnight
and compares it with the entire input timestamp. In a native C++ probe the same
quarterly date gave two different results.

| Start | Convention | Offset | Actual result |
| --- | --- | --- | --- |
| 2027-03-20 00:00 | `IMMCDS` | `0IM` | 2027-03-20 00:00 |
| 2027-03-20 12:00 | `IMMCDS` | `0IM` | 2027-06-20 00:00 |
| 2027-01-15 12:00 | `IMMCDS` | `1IM` | 2027-03-20 00:00 |

**Recommendation.** Compare calendar days for the on-or-after test and
preserve the input clock when moving to the selected date. Test midnight,
noon and the last second of each quarterly 20th, including December. This
also affects ordinary duration rolls that reach the same `adjust` branch.

### 3. Day and business-day paths can leave the supported date range

**High priority for unrestricted inputs.** [Date plus tenor](../src/date.cpp#L513)
checks years −32767 through 32767. The [calendar-day branch](../src/business_day_convention/business_day_convention.cpp#L84)
uses integer addition directly. From 32767-12-31, `NONE` with `1D` returned a
day outside the supported range, while direct addition of `tenor("1D")` and
rolling by `1W` threw. The lower limit with `-1D` failed symmetrically.
`FOLLOWING,WK` with `1B` and `IMMCDS` with `0IM` also produced out-of-range
results at the upper limit.

There is a separate integer risk in [calendar_single::add_business_days](../src/calendar/calendar_single.cpp#L62).
The signed count can be `INT_MIN`. Multiplying it by −1 in an `int` overflows.
The whole-week jump `direction * 7 * weeks` can also overflow for large
counts. These are source-level findings. The probes did not execute those
overflowing expressions.

**Recommendation.** Use checked `d + t` for nonzero D without applying
`adjust`. Widen the business-day count before taking its magnitude, bound
jumps and check results after adjustments. Reject impossible offsets before
iterating. Test both year limits, `INT_MIN`, `INT_MAX`, a holiday crossing
the limit and a December CDS roll into the next year.

### 4. A sequence loses start-dependent behavior

**Composition limitation.** A [sequence](../src/business_day_convention/business_day_convention_sequence.cpp#L13)
calls each child's `adjust` and has no calendar of its own. On a weekend-only
calendar `WK`, 2026-05-29 is the last business day of May.

| Rule | `1M` from 2026-05-29 | `1B` from 2026-05-29 |
| --- | --- | --- |
| `FRN,WK` | 2026-06-30 | 2026-06-01 |
| `FRN,WK&NONE` | 2026-06-29 | Missing calendar error |
| `EOM,WK` | 2026-06-30 | 2026-06-01 |
| `EOM&PRECEDING,WK` | 2026-06-30 | Missing calendar error |

Even appending an identity adjustment to FRN changes the maturity. If the
contract requires a start-dependent roll followed by another adjustment,
perform the FRN roll first and then adjust its result. For a business-day
shift, choose the shift calendar explicitly. A sequence can name several
different calendars. Silently selecting one would be ambiguous.

## Where the caller needs a different maturity rule

Market's `src/rate/rate_observation.cpp` and
`src/curve/forecasting/forecasting_curve_options.cpp` both call `roll` with
an effective date and an index tenor. The term index carries one
`maturity_adjustment_` string. The choice of string matters.

For the stored EUR-EURIBOR-1M observation effective 2023-12-29, plain
`MODFOLLOWING,EUTA` produced 2024-01-29. The fixture expects 2024-01-31.
`FRN,EUTA` preserved the month-end start and produced January 31.
`EOM,EUTA` also produced January 31, but it forces month-end even for
mid-month starts.

I used the 14 index definitions and calendars in the sibling Instruments
file `Testing/Reference/strata/observations.tsv`. Each replay starts at the
fixture's **effective date** to isolate maturity. The numbers below count
rows with a different maturity, including repeated effective dates.

| Fixture addition rule | Rows | Modified following | FRN | EOM with calendar |
| --- | ---: | ---: | ---: | ---: |
| Conditional last business day | 1,397 | 27 | 0 | 1,311 |
| No special addition rule | 381 | 0 | 4 | 340 |

The 27 differences represent 19 distinct index and effective-date pairs.
Selecting FRN only for the conditional rows and modified following for the
others matched all 1,778 maturities. This does not verify fixing-to-effective
conversion, year fractions or pricing. Instruments already excludes some
month-end comparisons in `Testing/Cxx/TestConventionConformance.cpp` and
allows differences in `Testing/Cxx/TestSwapResolution.cpp`.

**Recommendation.** Test that selective mapping in the index profile
construction path before changing defaults. Keep the addition policy and
final adjustment distinguishable when their calendars or rules differ.
The fixture covers modified following with month tenors. It does not justify
changing all modified-following profiles to FRN.

## Supported behavior and intentional limits

| Request | Current behavior |
| --- | --- |
| Empty or invalid duration | Throws before checking the count |
| Zero count, including `0B` | Calls `adjust(d)`. No business-day shift occurs. |
| Nonzero `D` | Adds calendar days. Friday plus one day can be Saturday under `FOLLOWING`. |
| Nonzero `B` | Shifts on the convention's calendar, excluding the starting date. No further adjustment. |
| Nonzero `W`, `M`, `Y` | Adds the duration, clamps month and year targets where needed, then adjusts. FRN preserves a last-business-day start for M and Y in either direction. |
| Duration inside `market_tenor` | Delegates to the virtual duration overload, including FRN |
| Signed `nIM`, including zero | Requires an explicit `IMM`, `IMMCDS`, `IMMAUD`, `IMMCAD` or `IMMNZD`. Applies that convention to the month shift. Sequences and non-IMM rules throw. |
| Settlement, future, named month or policy meeting | Rejected by `roll`. Use the [market tenor APIs](tenors.md) with the required context. |

A roll need not move strictly in the direction of its tenor. For example,
`IMM` with `1W` from 2027-01-21 returned January 20, and `IMMCDS` with
`-1IM` from 2027-03-20 returned March 20. Use [next or previous](../include/business_day_convention/business_day_convention_from_convention.h#L145)
when a strictly moving result is required and handle failure. Use the
[schedule grid](../src/schedule/schedule.cpp#L148) for repeated dates.
Repeated clamped month additions can drift from the original anchor.

One documentation inconsistency affects `IMMNZD`. The implementation,
[enum](../include/business_day_convention/business_day_convention_enum.h#L73),
[tests](../Testing/Cxx/TestImmConvention.cpp#L66) and [embedded schema](../src/fpml/embedded_schemas.inc#L17243)
use the first Wednesday strictly after the ninth. The implementation comment
and convention guide describe an inclusive rule. September 2026 gives the
16th, since the 9th itself was a Wednesday.

## Resolution

All four findings are fixed in DateTime. Six regression tests in
[TestInputContracts.cpp](../Testing/Cxx/TestInputContracts.cpp) reproduce them.

| Finding | Fix |
| --- | --- |
| 1. Missing date | `roll` validates the tenor, then returns a missing date unchanged. Every `adjust` does the same. `1IM` still rejects a missing reference. |
| 2. CDS clock | `IMMCDS` selects the quarter by calendar day and keeps the input clock. |
| 3. Date range | Counts are widened to 64 bits. Every build rejects a D or W tenor, an always-open shift or a business-day shift of more than a week that would leave years −32767 to 32767; long shifts check a lower bound on their span before iterating, so `INT_MIN`, `INT_MAX` and other unreachable counts fail immediately. Debug builds also check every start and result of `adjust`, `roll` and short shifts. Release builds skip those checks, because they cost 5–20% on single calls. |
| 4. Sequences | `business_day_convention_sequence::roll` lets its first step roll W, M and Y, then adjusts with the rest. `FRN,WK&NONE` now matches `FRN,WK`. A `B` tenor shifts on the one calendar the steps name and throws when they name none or several. |

The `IMMNZD` comment and the convention guide now say "strictly after the 9th".

For the caller issue, the Instruments Strata fixtures map
`maturityAddition = LastBusinessDay` with `ModifiedFollowing,X` to `FRN,X`.
All 117 such rows use modified following. The EURIBOR test profiles use
`FRN,EUTA`. The month-end exemptions in `TestConventionConformance.cpp` and
`TestSwapResolution.cpp` are removed, so those rows compare exactly. The
remaining skipped IBOR observations come only from the separate
effective-date limitation. No Market production code or data changed.

Verified against the local checkouts: all 279 DateTime tests, including bindings,
all 144 Market tests and all 161 Instruments tests passed.

## Verification of the original review

- Ran `python3.13 Scripts/setup.py ctest --test-dir build_ninja --output-on-failure`
  against the existing build. All 274 tests passed, including 10 binding tests.
- A separate Python check covered every date in 2024–2027 with counts −2
  through +2 for D, B, W, M and Y. It checked NONE, following, preceding,
  modified following, FRN and both forms of EOM. It omitted nonzero B for
  rules without a calendar. The test calendar closed weekends, January 1,
  March 31, June 30, August 31, December 25 and December 31.
  All 243,987 duration cases and the same cases wrapped in `market_tenor`
  matched independent calendar arithmetic.
- All 36,525 checks comparing `nIM` with `nM` on the five IMM conventions
  matched. This checks dispatch. The two forms share the adjustment code,
  so this comparison alone would miss the CDS clock defect.
- Temporary C++20 probes linked against `build_ninja/lib/libDateTime`
  reproduced the boundary, missing-date, clock and sequence results above.
  The Python binding reproduced the missing-date inconsistencies.
  No Market or Instruments binaries were rebuilt for the fixture comparison.
