# DateTime — independent technical review, 30 December 2026

Repository: https://github.com/KhwarizmiAnalytix/DateTime  
Branch: main; inspected commit [134a06150bf2ca45aa75dc3f76a6ec34c31a1086](https://github.com/KhwarizmiAnalytix/DateTime/commit/134a06150bf2ca45aa75dc3f76a6ec34c31a1086), committed 29 December 2026, 21:57 CET.

## 1. Executive conclusion

DateTime is now a substantial standalone financial scheduling engine, not merely a date utility. This is a useful foundational layer for Market, Instruments, curve construction, risk, and other pricing frameworks. The latest commit's removal of full Confirmation XML parsing is the right boundary. DateTime should own date arithmetic, calendar semantics, day count and date-only schedules; Instruments owns contract interpretation, Market owns reference/market-data acquisition, and pricing owns rates, accrual cash amounts, and valuation.

My qualitative assessment is 7.5/10: strong architecture and breadth, weak input/range safety and historical reproducibility. Prioritize a correctness and integration release before adding more functionality. This is not a certification or a measured test-pass score.

Scope: actual shallow clone, public headers and key implementations, build definitions, CI, binding configuration, test and regression structure, prior design reports, and targeted C++ reproduction. I did not perform a full build, numerical comparison with another library, or independently validate the holiday data or CI status.

## 2. Findings ranked by severity

Severity is engineering priority: P0 = potential silent corruption, hang or process instability; P1 = contract/reference-data risk; P2 = design or maintainability. For each, the status distinguishes executed reproductions from source examination.

| ID | Priority | Status | Finding |
|---|---|---|---|
| D01 | P0 | Reproduced | Integer date constructor wraps year 67562 to 2026; unchecked add_months can leave supported range; 2^32 integral day offset narrows to zero. |
| D02 | P0 | Source | Range checking differs under NDEBUG; unchecked integer arithmetic and negation can overflow. |
| D03 | P0 | Source | Cross-module calendar registry publishes a function table but Linux/macOS pin_this_module is a no-op; unloading owning DSO can leave dangling function pointers. ABI and calendar destructor lifetimes also need ownership guarantees. |
| D04 | P0/P1 | Reproduced + source | Registering one immutable calendar under two aliases mutates its source_text_; readers can race with writes; persisted names can resolve to different content. |
| D05 | P1 | Reproduced | ACT/360 constructor accepts unused calendar, changes equality and yields a string its own parser rejects. |
| D06 | P1 | Reproduced | calendar_single accepts an invalid holiday, and is_weekend accepts invalid sentinel instead of rejecting like is_business_day. |
| D07 | P1 | Source | Union business-day weekly bound uses max of member open-day counts rather than union; can overestimate minimum required span and incorrectly reject valid near-limit shifts. |
| D08 | P1 | Source | Combined calendars trust custom calendars to make directional progress; missing/invalid or non-progressing results can create incorrect shifts or nontermination. |
| D09 | P1 | Source | Day-count contexts can be under-specified or inconsistent; legacy ACT_29 is not robust across multiple leap years, and enum comment for ACT_365_A is stale. |
| D10 | P1 | Source | with_rate_periods only checks outer size; invalid observation intervals/weights may enter a detached pricing request. |
| D11 | P1 | Source | Static core-only CMake package with FpML enabled still requires LibXml2 from package config. |
| D12 | P2 | Source | Calendar/BDC public virtual API has no central NVI validation boundary; schedule has a long positional constructor with four adjacent booleans. |
| D13 | P2 | Source | Market event date lookup works natively but bank calendar snapshot/provider and bindings are absent. |
| D14 | P2 | Source | Public metadata and compiler diagnostic still refer to C++17; actual code requires C++20 with chrono and format support. |

### D01/D02 — date invariants, release safety

Files: [include/date.h](https://github.com/KhwarizmiAnalytix/DateTime/blob/134a06150bf2ca45aa75dc3f76a6ec34c31a1086/include/date.h), [src/date.cpp](https://github.com/KhwarizmiAnalytix/DateTime/blob/134a06150bf2ca45aa75dc3f76a6ec34c31a1086/src/date.cpp), [src/date_range.h](https://github.com/KhwarizmiAnalytix/DateTime/blob/134a06150bf2ca45aa75dc3f76a6ec34c31a1086/src/date_range.h).

The compact value object stores sys_days and seconds since midnight; calendar arithmetic preserves the clock; financial calculations ignore it. Excel's fictitious 1900-02-29 and nonfinite serials are explicitly rejected. The checked tenor path widens numbers before multiplication and verifies month/day targets. These are strengths, and the earlier DAY-tenor wrapping issue in the December 15 roadmap is fixed.

The lower-level API does not enforce its own claimed supported range (-32767..32767). from_civil computes m-1, y+year_shift, d-1 in int and constructs chrono::year without validating first. add_months uses chrono arithmetic directly; add_years multiplies 12*n in int. Integral operator templates cast to int. Raw sys_days constructor accepts arbitrary days; raw +/- are unchecked. Date plus a large integral count is not equivalent to checked date plus a tenor. In release, debug_checked_date is deliberately an identity; this trades away correctness in public paths. A valid chrono civil representation cannot be inferred merely by ymd().ok() after narrowing. A raw date can appear to be a legal but different date.

Executed results:
- date(67562,1,1) => valid 2026-01-01.
- date(32767,12,1).add_months(1) => valid -32768-01-01 (outside stated supported range).
- date(2026,1,1) + (1LL<<32) => valid 2026-01-01, rather than invalid/exception.

Fix: define a single invariant: valid civil day within supported range plus 0..86399 seconds, or explicit invalid sentinel. Perform arithmetic in int64_t before casting; check raw chrono constructors, month normalization, time normalization, integer template operators (including unsigned), negative minimum and day subtraction. For noexcept operations return invalid on overflow, or introduce checked public operations with a documented exception contract. Use an internal unchecked operation only after a caller proves the bounds. Keep validation equally strong under NDEBUG. Add checked strict date creation for imported contracts; retain normalizing constructors explicitly by policy rather than making 31 February silently acceptable in import.

Acceptance: identical debug/release end results; property tests on leap dates, centuries, INT_MIN/MAX, int64 and unsigned narrowing, years ±32767, Excel supported endpoints, and invalid sentinel. Run UBSan. No unrepresentable result may turn into a different legal day.

### D03/D04/D06/D07/D08 — calendar mechanics and reference data

Files: src/calendar/calendar_registry.cpp, process_shared.cpp, calendar_single.cpp, calendar_sequence.cpp, calendar_union.cpp, calendar_combination.h; include/calendar/calendar.h.

The calendar model is good: single implements weekend+holidays; sequence is intersection of open days; union is union of open days. '+' and '~' expressions have defined precedence. Signed counts use [start,end), and business-day shifts step strictly beyond the starting date. This is an important distinction for settlement and BUS/252. Sorted holiday vectors and a bounded packed closed-day bitset optimize common case lookup; complete-week jumps and merged holiday slices improve shifts and counts. Keep generic virtual calendars for client extension.

**Registry and snapshots.** register_calendar receives shared_ptr<const calendar> but writes mutable source_text_ prior to taking the registry mutex. Registering the same object as CAL_A then CAL_B causes lookup CAL_A to stringify CAL_B (executed); readers of source_text_ can race with registration. Whitespace-only or padded names are accepted by register but parsing trims names, producing inaccessible registrations. Replacement changes what subsequent resolution of a name means; a stored pointer may still refer to old content. Multi-name resolution locks per lookup, so concurrent reload can produce a composite from different generations. The current mutable global registry is useful for interactive Excel/REPL but not enough for reproducible pricing. Put identifiers on registry entries/handles rather than mutating values. Use atomically published immutable reference-data snapshots. Resolve all members of an expression against one snapshot. Separate descriptive labels from structural fingerprints.

**Cross-module registry.** The current table is shared through OS memory to accommodate static copies in Python, Excel and Java modules. Windows pins the supplying module; POSIX pin_this_module() is empty. Static DSO unload can invalidate table pointers and shared_ptr deleters; table version alone does not establish full object ABI compatibility. Prefer a single shared runtime library loaded once, or host-owned registry with an explicit ABI and shutdown contract. If continuing static sharing, test dlopen/dlclose of both producer and consumer, concurrent publication, plugin-defined calendar lifetimes, fork behavior, orderly shutdown, and version mismatch. Do not silently fall back to isolated registry when interoperability is mandatory.

**Invalid input.** calendar_single::initialize normalizes holiday days without validating them. A vector containing date{} is accepted (executed); is_weekend(date{}) returns false in a Sat/Sun calendar (executed), whereas is_business_day rejects it. Normalize/validate before sorting; validate before any composite short-circuit. calendar_dates already rejects invalid events: reuse its policy.

**Union span bound.** calendar_combination.h weekly_business_days uses max(member open-day counts) for union. Two different weekend patterns can cover all seven days even if each opens only five. The union upper bound should be popcount(OR of open masks) for exact built-ins, or conservatively 7 if uncertain; intersection uses AND or a conservative minimum. Example: Sat/Sun versus Thu/Fri weekends gives seven open days; a shift of eight calendar days near upper limit must not be rejected based on a five-day bound. Add a dedicated boundary test. This is a source-derived defect, not independently executed.

**Progress.** common_business_day loops until all calendars agree and assumes each virtual step progresses. Establish contract for custom calendars: same day only if open, strictly directional where required, valid result and finite horizon; cap searches and return precise failure rather than hanging. Test maliciously broken-but-local custom test doubles and dense closures. Do not claim a hang for ordinary built-in calendars.

**Market data design.** Registry/snapshot descriptor should carry id, version/as-of date, coverage interval, weekday regime history, exceptional closures/openings and provenance/digest. Current fixed weekends are inadequate for markets whose weekend rules change over time. Outside coverage choose explicit fail/warn/forecast policy; silently treating unknown holidays as open is unsafe for valuations. Market supplies versioned holiday data, DateTime evaluates it. Avoid putting data ingestion/Bloomberg calls inside DateTime.

### D05/D09 — financial day-count layer

Files: include/day_count_fraction/*, src/day_count_fraction/*, src/schedule/schedule_extensions.cpp.

28 non-invalid enumerators cover standard actual, 30/360, no-leap, BUS/252, schedule-dependent ICMA, AFB and legacy variants. ACT_3656 actually uses 365.6, not 365; ACT_365 is the fixed 365 rule. Keep legacy aliases explicit and document their distinction. Different codes with same numerical operation may be important for legal representation. Preserve original convention metadata above the pure calculator.

Confirmed bug: day_count_fraction(ACT_360, cal) compares unequal to ACT_360 without cal, despite the header saying only BUS/252 uses a calendar; to_string() produces ACT/360,CAL_B and from_string rejects that string. Normalize unused calendars to null for legacy compatibility or consistently reject any non-BUS/252 calendar; use the same policy for serialization, equality and hash. An unnamed BUS/252 cannot be reconstructed by text alone: retain full calendar snapshot or reference ID/digest.

ACT/365A versus ACT/365L is implemented distinctly but the ACT_365_A enum comment still says ACT/365L is an alias. Fix documentation. ACT/365L is context-sensitive (annual coupons use leap-day inclusion; other frequencies use coupon end year). Two-date fallback uses end year. Expose a strict pricing mode that requires proper schedule information rather than allowing callers to accidentally select the fallback. Validate context coupon end >= accrual end where required, positive frequency and appropriate maturity. ICMA correctly requires nominal contiguous reference periods for nonzero accrual; verify automatic nominal grid generation across business-adjusted stubs against independently derived examples. Test ACT/ACT ICMA on short and long first/final stubs, explicit reference periods and off-grid adjusted boundaries. Do not impose additivity across arbitrary partitions on non-additive day counts.

Legacy ACT_29 tests only one endpoint leap year (and uses 0 as sentinel); a 2024-03-01 to 2028-03-01 period returns 1461/365 = 4.002739726 despite 2028-02-29 being included. Whether that violates the intended rule requires the legacy product definition; specify or deprecate it, do not silently relabel as ACT/365A. 30E+/360 equal 31 January returns 1/360 by deliberate endpoint-rule design and test compatibility; this is not classified as a defect. Document fixed ratio conventions and any exceptions to f(d,d)=0, antisymmetry, or additivity.

Recommended test layers: ISO/ISDA/FpML independent example fixtures, Strata via XBench exactly as AGENTS.md requires, then optional separate comparisons against QuantLib and rateslib with explicit matched conventions. A legacy alias is not automatically equivalent to a similarly named provider convention. BUS/252 uses [start,end); ensure downstream accrual APIs use exactly the same inclusion semantics.

## 3. Business day convention and NVI design

Files: include/business_day_convention/, src/business_day_convention/.

One interface combines named adjustment rules, offsets, rolling to a specific day/weekday, and ordered composition. IMM, IMMCDS, IMMAUD, IMMCAD, IMMNZD and EOM are distinct from duration arithmetic. A simple string interface is convenient at system boundaries. Calendar-specific FRN behavior justifies specialization of roll, because the start date matters. Public virtual adjust and roll allow derived rules to bypass validation; the project presently has interface polymorphism rather than a strict Non-Virtual Interface. Do not introduce NVI solely for aesthetic reasons, but it can centralize invalid sentinel handling, range check, and consistent exceptions.

Suggested incremental design (breaking change only in a major ABI release): keep current public function names adjust/roll; make nonvirtual checked wrappers dispatch to protected virtual do_adjust and do_roll, while retaining FRN and custom implementations. Rule composition invokes the checked wrappers. Consider analogous calendar wrappers with protected hooks. Avoid duplicate validation inside hot loops; distinguish internal prevalidated kernels from external contracts. Benchmark the true overhead before removing safeguards. Avoid confusing a roll grid operation, a business-day adjustment, and a signed relative offset in downstream APIs; separate method names/types internally where useful without changing existing DSL meanings.

## 4. Tenors and central-bank dates

Files: include/tenor/, src/tenor/market_tenor.cpp, src/calendar/calendar_dates.cpp, docs/central-bank-tenors.md.

Good decision: tenor is a simple duration D/B/W/M/Y, whereas market_tenor is a tagged variant for durations, ON/TN/SN/SPOT, signed IMM month shifts, futures contract month, named month and monetary-policy meetings. It prevents applying contract codes in ordinary date arithmetic. Settlement codes require spot lag and joint calendar. Futures month identifies a contract month rather than inferring a product-specific expiry. Product calendars/expiry rules belong in Instruments or product convention metadata; dates stay in DateTime. For cross-asset futures, do not force a single IMM convention onto every product.

calendar_dates supports sorted compact dates, exact relative_date and strict nth_event using binary search and widened index arithmetic. This is already implemented, so the prior improvement roadmap's proposed strict search is partly complete. Still missing: a provider and versioned event schedule registry, inclusive next/previous lookup if needed, binding exposure (meeting_date hidden and calendar_dates C++ only). Allow explicit as-of publication and revisions, decision date versus effective date, and distinguish announced from forecast event dates. Use stable IDs; never infer market events from periodicity when official dates are necessary. Two-digit futures years are fixed to 2000–2099 in parser; preserve compatibility, offer explicit year form for archive/long-horizon usage.

## 5. Schedule engine

Files: include/schedule/, src/schedule/schedule.cpp and schedule_extensions.cpp; docs/swap-schedules.md.

Current pipeline:
1. Generate unadjusted grid anchored by tenor and roll rule, using explicit regular boundaries and stub policy.
2. Adjust boundaries independently. Optionally combine collapsed periods and re-evaluate stub markers.
3. Build calculation periods, including adjusted/unadjusted dates and coupon fractions.
4. Build reset/fixing observations.
5. Group accruals into payment periods; resolve anchor, offset and adjustment.
6. Apply rate cut-off and FX reset observation rules, then build principal exchanges and optional date-only compounding periods.
7. Attach resolved benchmark observation schedules supplied by the caller via with_rate_periods.

Good aspects: independent payment/reset/FX rules; grouping by indexes avoids duplication; fixed versus floating amount computation belongs to caller. Explicit adjusted/reference dates support confirmations. rate_schedule shares immutable storage by aliasing shared_ptr for a vector or single allocation for term rates. This can be shared by pricing requests and scenario graphs. rate_period explicitly separates fixing and publication dates, observation weight start/end and factor, and projection effective/maturity and fixing fraction. That is vital for overnight lookback versus observation shift and lockout.

Concerns:
- Long positional schedule constructor includes payments/reset/FX/exchange raw pointers and four consecutive bools. Introduce a schedule_request or schedule_generation_options aggregate with named fields, keep compatibility constructor forwarding. Use a staged internal pipeline and named invariant checks; keep result immutable.
- with_rate_periods currently checks only rate count equals coupon count. Define validation/factory: each row contains valid required dates, positive intervals/fractions where applicable, explicit policy for known or fixed coupons, finite weights, legal projection lengths, and correct coverage relative to observation convention. Do not require fixing dates to increase strictly (lockout repeats them), nor coupon weights to equal projection intervals (lookback). Do not require sum of weights to equal accrual fraction for all conventions: only validate when the specified weighting rule ensures that identity. Establish complete/incomplete schedule state so a pricer cannot treat an unresolved floating coupon as fixed/known amount.
- Define one canonical bridge from legacy reset_periods to resolved rate_periods. Rate cut-off in finish_observations rewrites fixing_date only within final accrual; when attaching benchmark rows, propagate the same fixing/projection identity, not merely the date. Tests in Instruments should exercise payment groups with multiple accruals, OIS lockout and rate cutoff. Clarify exact cutoff scope, including rejection when it extends outside final accrual (explicit current policy), rather than quietly applying both a reset cutoff and an index lockout. Avoid double application.
- Validate total budget for all generated rows, including stubs, resets, FX/principal and compounded subperiods. Existing max_periods protects local loops; ensure aggregate budget to prevent large allocations with many nested grids. Verify size/ordinal arithmetic overflow and consistent date-only policy for intraday endpoints.
- The explicit context slicing strategy validates entire supplied ICMA grid on first call, then selects overlap: good; revisit per-period frequency and supplied coupon end semantics for a leg-wide context.
- Introduce granular builds: accrual only, payments only as applicable, full observation schedule, detached rate requests. Avoid materializing irrelevant layers for fixed legs. Keep retained copies immutable.

### 5.1 Recommended separation for the user's three convention levels

Do not move whole IR market conventions into DateTime. The DateTime primitives and generic schedule are usable independent of a pricing library.

| Level | Owner | Responsibility |
|---|---|---|
| Index convention | Market/reference data (or dedicated index package) | Index identity, tenor, fixing/publication calendar and lag, effective/maturity offset, index DCC, benchmark definition. |
| Rate convention | Instruments/index rate resolver | fixing_relative_to, averaging/compounding observation method, observation shift/lookback, rate cutoff/lockout; generates benchmark rate_period rows using captured index calendars. |
| Coupon convention | Instruments | Coupon accrual frequency/roll, DCC, gearing, spread, cap/floor and amount compounding policy; references DateTime date-only periods. |
| Leg convention | Instruments | Payment frequency/lag/calendar, payment_relative_to, notional exchanges, FX reset and leg-level aggregation. |
| DateTime | Shared infrastructure | Date arithmetic, calendar operations, BDC, year fraction, grid generation, immutable date-only schedule structures. |
| Pricing | Pricer / XScript | Reading fixings and curves, projections, averaging, interest amount, payment discounting, sensitivities. |

For a weighted rate R = sum(delta_i*r_i)/sum(delta_i), delta_i is the specified observation/accrual weight, not automatically the index projection fraction. Distinguish coupon year fraction from total weight and fixing_year_fraction. OIS compounded factor is product(1+r_i*delta_i) minus 1. Straight, flat and spread-exclusive amount rules belong in coupon/pricing, not DateTime. Index calendar, leg adjustment calendar and payment calendar must remain independent. Fixing relative-to should stay on rate convention as previously chosen; payment convention remains on the leg. Do not overwrite index calendars with FpML trade business centres.

### 5.2 Integration with Market / Graph / XScript

Use reference data snapshot as an explicit graph dependency. Cache resolved dates/schedules by (instrument date terms, convention identifiers, calendar snapshot fingerprint, evaluation/as-of date only if relative) and retain immutable owners. Market graph resolves spot/effective/maturity for quotes, then curve calibration nodes depend on quote values plus these dates. Instruments reuses exactly the same reference-data snapshot for schedule/rate observations. XScript consumes resolved dates and observations, not the registry; numerical pricing stays date-independent after resolution. A quote bump should invalidate affected curve/pricer nodes only, not schedules. A calendar revision invalidates affected date nodes, then their dependent curves and cash flows. A change to a fixing value changes pricing, not the fixing schedule. A roll of valuation date may change event selection and relative trade dates; absolute trade schedules can be reused.

## 6. Performance engineering

Good foundations: compact trivially-copyable date, direct actual/360 and actual/365 paths, compact holiday bitmap, sorted holiday slices, week jumping, small-vector reset storage, shared rate observations, explicit input limit. Avoid general-purpose allocation/virtual dispatch inside each overnight pricing scenario; resolve dates once outside pricing, store small read-only arrays. CPU benefit should come from eliminating repeated date-work as well as faster date operations.

Proposed sequence:
1. Baseline Release on GCC, Clang and MSVC (same host/flags, warm and cold, repeated medians and p95); track ns/op, allocations, output checksum and memory. Separate C++ from binding overhead and reference-data construction from lookup.
2. Benchmark plain dates, ACT/360/365, contextual fractions, shifts ±1/2/5/250, intersection/union with differing weekends, holiday lookup for 30y, monthly/quarterly schedules, daily overnight schedules and 1000-leg batches.
3. For long date ranges and composites used repeatedly consider snapshot-owned bitmask and prefix-popcount/holiday rank index to get fast counts and rank-select for shifts. Measure hot/cold memory trade-offs. Keep generic custom calendar fallback.
4. Measure size/alignment of date, rate_period, calculation_period, short_vector; compare AoS versus SoA for very large OIS batches only if profiling shows memory bandwidth matters. Avoid GPU date generation by default; transfer resolved numerical weights/indices to GPU.
5. Keep XBench numerical goldens independent; do not overwrite Strata outputs. Separate timing records and environment metadata. The repository's previous short-final XBench note reported a broad timing regression and not a numerical difference; rerun before attributing to implementation. This review did not execute XBench or measure performance.

## 7. FpML, bindings, build and CI

Latest commit explicitly removes Confirmation XML reader and Excel year_fraction alias, retaining DT.YEARFRAC via fraction(). DateTime::DateTime is separate from DateTime::Fpml; the latter maps exact FpML codes and standalone adjustment/offset XML. This is a good boundary; full Confirmation schema and trade parsing should live in Instruments. Current parser restricts size, external resource loading and DTDs. Preserve this distinction and ensure FpML exact-code roundtrips do not silently map distinct conventions to a near equivalent.

Static package issue: Cmake/DateTimeConfig.cmake.in conditionally find_dependency(LibXml2) if FpML enabled and static, even for a customer linking core only. Split exported component targets into core and optional Fpml config with explicit requested component; test core-only consumer without XML. The current native tests require Serialization::Xml even when FpML is disabled; split pure native tests from fixture parsing to make minimal smoke test truly dependency-free. Both CMake and Bazel should run similar suites. No build-system changes proposed in this review.

Bindings use XBind with seven exposed classes (calendar, BDC, date, day_count_context, day_count_fraction, tenor, market_tenor); configured default languages Python, Java, Excel. C# may be targeted outside default configuration; do not claim this was executed. Schedule and event calendar are not directly exposed. Date conversion annotations currently use calendar-day value, so time is lost on returned dates: document explicitly or offer a separate datetime mapping. Expose immutable schedule DTO / inspection interface, not mutating arbitrary vectors or raw lifetime-sensitive views. Event calendars can then be exposed with caller-supplied snapshot. Tests: Python date/Excel serial boundary and invalid date behavior, read-only views, serialization under registry replacement, multi-extension registration and unloading, Java/C# equivalent input/output, real Excel vs mock host. Package version 1.0.0 SOVERSION 1; ABI changes require deliberate bump and synchronized XBind, Instruments, Market rebuild. Repository is dual-licensed (noncommercial or commercial); verify commercial-use permissions for external bank use.

CI source includes CMake shared/static and OS/compiler matrix; Bazel; sanitizers; coverage; lint; Excel Windows x86/x64 and conditional desktop Excel. Presence is not proof of green checks. Keep pinned dependencies, clean relocated installation tests, and source/installed parity. Existing test layout includes GoogleTest, bindings and XBench (224 C++ JSON files, including timings; not 224 distinct cases). I counted 264 TEST/TEST_F declarations in Testing/Cxx/Test*.cpp, not test executions or complete total. Existing docs use historical results; rerun on this exact revision.

## 8. Proposed delivery plan

| Phase | Tasks | Acceptance criteria |
|---|---|---|
| 0 — core correctness | D01/D02/D06, robust range/invalid policy; union bound and progress guards | All repro cases fixed; release/debug parity; UBSan; independent randomized calendar oracle. |
| 1 — convention correctness | D05/D09, audit context, legacy contract documentation | Non-BUS calendar semantics roundtrip; actual/365 A/L, ICMA stub and BUS/252 reference tests; no golden replacement. |
| 2 — snapshot/runtime | D03/D04, immutable registry generations, split naming/content, cross-module lifecycle | Concurrent resolver uses single generation; old schedule matches original after reload; producer unload safe; content digest recorded. |
| 3 — downstream contract | D10, named options, canonical rate/reset bridge | Market, Instruments integration with different index/leg/payment calendars; OIS lookback/shift/lockout and IBOR subperiod tests; quote-bump cache reuse. |
| 4 — distribution | D11, ABI/metadata, package tests, multilingual surfaces and event provider contract | Both build methods and relocated consumer; core-only package without XML; ABI policy; real and mock Excel; no generated-file manual patches. |
| 5 — performance | Baseline, profile, optimize bitmap/rank and allocation only as evidence warrants | Fixed golden outputs, repeatable regressions by workload, benchmark metadata and downstream end-to-end timings. |

Do not merge all phases into one large patch. One bug with its failing test per PR; release compatible downstream pins together. Avoid adding new calendar or schedule types until the invariants are dependable.

## 9. Reproduction and verification record

Environment: Linux, GCC 14.2.0. Direct C++20 compilation with NDEBUG, -O1, no optional Logging and no XML. The following is a minimal reproduction program (not intended as an upstream fix):

```cpp
#include "date.h"
#include "calendar/calendar_registry.h"
#include "calendar/calendar_single.h"
#include "day_count_fraction/day_count_fraction.h"
#include <iostream>
using namespace datetime;
int main() {
  auto print = [](date d) { std::cout << d.invalid() << " " << d.year()
      << "-" << d.month() << "-" << d.day() << "\n"; };
  print(date(67562, 1, 1));
  print(date(32767,12,1).add_months(1));
  print(date(2026,1,1) + (1LL << 32));
  auto c = util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY);
  calendar_registry::register_calendar("CAL_A",c);
  calendar_registry::register_calendar("CAL_B",c);
  std::cout << calendar_registry::from_string("CAL_A")->to_string() << "\n";
  day_count_fraction a(day_count_fraction_enum::ACT_360,c), b(day_count_fraction_enum::ACT_360);
  std::cout << (a==b) << " " << a.to_string() << "\n";
  try { auto q = day_count_fraction::from_string(a.to_string()); }
  catch(const std::exception& e) { std::cout << e.what() << "\n"; }
  calendar_single invalid_holiday(weekend_enum::NONE,{date{}});
  std::cout << invalid_holiday.dates().size() << " " << c->is_weekend(date{}) << "\n";
}
```

Actual command (the executed extended probe also printed equal-date 30E+ and multi-year ACT_29):
```sh
g++ -std=c++20 -DNDEBUG -O1 -Iinclude -I. /tmp/datetime_probe.cpp \
  src/date.cpp src/calendar/*.cpp src/tenor/*.cpp src/day_count_fraction/*.cpp \
  src/business_day_convention/*.cpp -ldl -pthread -o /tmp/datetime_probe
/tmp/datetime_probe
```

Observed:
```text
year 65536+2026: invalid=0 ymd=2026-1-1
month after upper boundary: invalid=0 ymd=-32768-1-1
int64 days narrowing: invalid=0 ymd=2026-1-1
CAL_A string after alias: CAL_B
ACT360 with calendar: equal=0 text=ACT/360,CAL_B
roundtrip failed: Only BUS/252 takes a calendar, got 'ACT/360,CAL_B'
invalid holiday accepted: 1
invalid weekend accepted: 0
30E+ equal Jan31: 0.00277778
ACT29 multi leap actual ratio: 4.00274
```

No full GoogleTest, Bazel, CMake, XBench, sanitizer, bindings or schedule execution in this environment. CMake was absent; the setup help was inspected, but build was not attempted via that route. No actual code modifications, no commit/push. Source-derived findings should be independently reproduced before fixing. This assessment intentionally preserves the user's existing C++ style, int enum rule, field naming and three-level rate/index/coupon plus leg-payment design.

## 10. Final recommendation

DateTime can be the common financial date engine for KhwarizmiAnalytix and other libraries. Its domain boundaries and performance ideas are sound. The remaining bottleneck for institutional use is deterministic correctness and reproducibility, not breadth. Fix public invariants, freeze versioned calendar state, harden detached rate schedule contracts, and prove downstream consistency. Then optimize based on measured workloads.
