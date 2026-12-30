# DateTime — performance-first implementation plan

**Baseline:** reviewed main commit [e0467385eb8d4fc848f923d87c4779970c3106a0](https://github.com/KhwarizmiAnalytix/DateTime/commit/e0467385eb8d4fc848f923d87c4779970c3106a0), 30 December 2026. Rebase the plan against current main before implementation. This replaces the earlier correctness-heavy priority ranking, not the historical review record.

## 1. Objective and constraints

Make DateTime a low-latency, low-allocation financial calendar and schedule engine, optimized for production fixed income (OIS, IBOR, FX, BUS/252, curve stripping and scenario risk). The target is faster end-to-end date resolution, not simply faster trivial arithmetic.

Owner's constraint: financial dates within ±100 years of the relevant reference/valuation date. No effort on operating at chrono's ±32767-year limits. A configurable financial processing horizon is a reasonable interpretation of ±100 years; it is NOT a moving validity rule built into the date value type. A dated historical request must not become invalid merely because the system clock changes. Calendar coverage is distinct: dates inside the financial horizon may still lack known holiday data. The horizon is not permission to assume future holidays.

- Keep date's current semantics, time resolution and representation initially; do not change ABI to save a few bytes without profiling.
- Preserve explicit schedule constructor, NVI decision and all public interfaces where possible.
- Validate external inputs/relative shifts once, including oversized integers before narrowing; no new unconditional range checks in per-day hot loops.
- Retain generic custom calendar/convention paths. Specialize only exact built-in types where semantics are known; never infer that a derived type obeys base behavior.
- DateTime owns dates, calendars, conventions and schedules. Market owns reference-data versions/provenance; Instruments owns index/rate/coupon/leg semantics. Pricing owns amounts and projections.
- Do not alter tests or XBench Strata goldens to accept speed changes. Compare all results (including publication, effective, maturity dates and weights).
- No GPU date generation, broad template refactor, SIMD, new global cache, SoA or ABI redesign until evidence justifies it.
- Follow AGENTS.md naming, int enum and CMake/Bazel rules.

## 2. Known evidence and measurable priorities

The project's previous phase reported 339 ns -> 3 ns for a 30-year single calendar count, 914 -> 292 ns combined calendar count, 1056 -> 340 ns for a 7500-business-day shift, and 10.1 -> 3.9 us for a quarterly BUS/252 schedule. The project also reports daily schedule time ~87–92 us for 30 years, ~12 ns/reset, with profiling split approximately 45% build_resets, 26% one-day shifts, 11% row storage, 9% convention calls. These are project-reported on Apple M4 Pro, not targets transferable to another host.

Independent previous review: an O1 Linux 30-year count of two calendars with different weekends was 3.19 us unbounded versus 222.99 us bounded (~70x slower, same checksum). This is a targeted single-run observation, not a controlled benchmark; the algorithm difference is real (indexed_members rejects wrappers). 12,000 independent count/shift comparisons against a day-by-day membership oracle passed on e046738.

| Priority | Workload | Optimization focus |
|---|---|---|
| P0 | Bounded composite count/shift | Restore word-level path; eliminate per-day wrapper dispatch |
| P1 | 30y/60y daily OIS reset generation | Bulk enumeration, reserve exact storage, hoist rules |
| P1 | 1–5 business day settlement/fixing shift | Bit scan, no allocations or repeated dispatch |
| P1 | Repeated 10/30/100y counts and large shifts | Materialize hot composite index, rank/select |
| P1 | Portfolio curve/price scenarios | Reuse immutable resolved schedules/calendars; no generation on quote bumps |
| P2 | Month/quarter schedules with ICMA and payment grouping | Avoid repeated work and copies; profile first |
| P2 | Parsing, bindings, allocations and memory | Separate boundary overhead; optimize only measured costs |

## 3. Phase 0 — benchmark gate (one small PR)

Extend Testing/Cxx/BenchmarkDateTime.cpp (existing adaptive seven-sample median) and ProfileDateTime rather than start another framework. Add deterministic fixtures with realistic holidays, differing weekend patterns and coverage. Use XBench for financial value regression and local benchmark timing for performance. No numerical golden modifications.

### Benchmark matrix

- Calendar shapes: no holidays; sparse; dense; exact single; 2, 3, 5 constituent sequence/union; nested mixed expressions; bounded single/composite and identical/overlapping coverage; custom fallback.
- Membership: random vs sequential, hit/miss, holidays/weekends, intraday date preservation.
- Counts: 1d, 1m, 1y, 10y, 30y, 60y, 100y; positive, negative, zero; start/end near coverage.
- Shifts: ±1, ±2, ±5, ±20, ±250, ±7500, ±25000 business days; start open/closed; both within and outside coverage.
- Schedule: fixed/IBOR quarterly, OIS daily, grouped payments, IBOR subperiods, ICMA short/long stubs, BUS/252, FX resets and principal exchanges; 1, 10, 30, 60 and (where realistic) 100 years.
- Registry: distinct cold construction vs hot 1000 resolves of same expression, batch reload and read concurrency.
- Portfolio: 100, 1000, 10000 varied legs; cold and warm runs; repeated market bumps; count schedule builds and actual allocations.
- Bindings: separate text parsing/Excel handles/Python calls from underlying CPU kernel.
- Memory: sizeof(date), rate_period, calculation_period, short_vector; bytes/calendar, allocations/schedule, peak RSS for portfolio.

Build release with matched exact compiler/flags, NDEBUG, no instrumentation, compare old/new on same host. Record CPU, OS, compiler/STL, frequency/power policy, build flags, revision, input checksum, median and spread. Alternate baseline/candidate runs >=5 times, prefer CPU pinning if available, warm and cold separately, track p95 with enough samples. Avoid optimizer eliminating loops; vary input and consume complete output. Profile optimized build via existing Profiler or sampling platform tool, allocation profiler separately; never compare sanitizer performance.

Gates: all correctness tests and independent randomized oracle first; for timing use proposed relative thresholds (not promises): no >5% regression in stable common workloads; investigate noisy cases before accepting; improved workload should materially exceed noise (>=10% unless already near hardware floor). Record time, allocations and memory alongside throughput. No CI failure due solely to a noisy shared runner; dedicated stable host preferred.

## 4. Phase 1 — fix bounded calendar performance first

Files: src/calendar/calendar_combination.h, calendar_bounded.cpp, calendar_sequence.cpp, calendar_union.cpp, include/calendar/*.h, Testing/Cxx/TestCalendarCoverage.cpp and BenchmarkDateTime.cpp.

### 1A. Resolve coverage once per request

For a count over [a,b), validate all applicable coverage on [min(a,b), max(a,b)-1], before entering the hot loop. For empty counts no days are required. For direction-sensitive shifts validate the traversed interval, not merely the origin (origin may be adjacent outside coverage). Preserve next/previous inclusive and business-day shift exclusive semantics.

For fully covered exact built-in leaves, unwrap bounded wrappers after validation and use count_words. Resolve once per operation, no vector allocation in typical two-calendar path (stack/small view or pre-resolved index). For nested wrappers intersect their applicable bounds. Keep generic fallback otherwise. Never bypass a wrapper's unknown-date contract.

The current documented short-circuit semantics can make out-of-coverage behavior depend on order; recommended future contract is strict common coverage for combined calendars, because simpler and fast. This is a behavior choice, not implicit authorization to change it. First optimization preserves existing behavior outside fully covered fast path. Add explicit separately reviewed policy tests for both permutations of union and intersection and method consistency. If logical undecidability must be supported instead, use explicit tri-state validity, not catching generic exceptions. No unknown day is considered open.

### 1B. Benchmark complete coverage

Target: fully covered bounded count no per-day loop and <=1.15x unbounded count for medium/long intervals; for tiny intervals tolerate small absolute one-time overhead, record it separately. Compared to the prior ~70x gap, demonstrate recovery on matched Release. Count and signed shift must match day-by-day oracle inside coverage; outside behavior must be explicit and unchanged unless approved.

This PR may be sufficient for most use cases. Do not materialize every calendar combination by default in Phase 1.

## 5. Phase 2 — optimized calendar kernels within financial horizon

### 2A. Bit scan for short business-day shifts and adjustment

Current indexed single has weekend bitmap + prefix closed count, while many next/previous/shift series still step one day at a time. For exact built-ins with validated bounds:
- Next/previous inclusive: inspect open bits of first word after masking earlier/later dates. Use std::countr_zero or std::countl_zero on nonzero word; skip zero words. Respect partial coverage words.
- Shift n>0 starts from from+1; n<0 starts from from-1; zero returns original date. Try common ±1/2/5 using open word scans. Fall back to existing general shift for difficult shapes.
- Preserve time-of-day of input; use serial arithmetic in kernel. No allocation, no conversion to year/month/day for membership.
- Weekend-only calendar fast arithmetic remains; avoid slowing cheapest case. Evaluate single-word path vs existing iterative loop with measurement.

Target: >=15% improvement on representative 1/2-day shifts or no change if current path is faster; no regression on weekend-only and invalid inputs. Avoid hardware-specific intrinsics until portable C++20 measured.

### 2B. Hot compiled calendar combination (conditional on reuse)

Single calendars already have prefix rank. Per-call word composition is O(number_of_words x members). For long repeated queries, build an immutable compiled composite index over the approved finite coverage window. Use closed mask OR for sequence (AND of openness) and closed mask AND for union (OR of openness). Support nesting via expression evaluation; no flattening that changes precedence. For exact built-ins, materialize one epoch-aligned bitmap, mask edges, create prefix open/closed counts. Simple custom or unknown coverage calendars keep fallback. No silent extrapolation beyond known data.

Memory estimate: an entire ~200-year horizon has ~73,049–73,050 days depending on endpoints, ~1,142 64-bit words: ~8.9 KiB bitmap + ~4.5 KiB uint32 prefix (about 13.4 KiB plus headers). 100 years approximately half. This is small per calendar, but unbounded combinations can still consume large memory: use a bounded cache or hold only high-reuse objects. Measure actual memory and frequency.

Rank query: prefix + popcount partial word. Select zero-based open rank k: binary search cumulative open prefix (handle repeated ranks for zero-open words), select kth set bit of chosen word. For positive shift n, target rank = rank_open_before(from+1) + n - 1; negative n target rank = rank_open_before(from) - abs(n). Validate target rank within indexed coverage; if result not provably available, fall back/throw according to coverage contract. Count over [a,b) = rank(b)-rank(a). This provides O(1) count, O(log W) long shift and bit scan short shift. Keep direct word combination for one-off/small queries where setup is not amortized.

Decision rule: measured build cost B, old per-query time T_old, compiled T_new; reuse threshold Q > B/(T_old-T_new), if T_old>T_new. Cache only when reuse/memory economics justify. Example numbers must come from benchmark, not fabricated. Cache key includes full canonical expression structure and immutable constituent version identity; commutative normalization only where semantically safe. Never use calendar names alone. Market owns version identities; DateTime may hold immutable compiled kernels as resolved handles. Do not mutate existing registered objects after publication.

Target: compiled repeated 30/100y count within ~2x single-calendar count, long shift >=2x existing combined path if amortized. No slowdown cold/short path; report crossover and memory cost. Stage separately from 2A.

## 6. Phase 3 — optimize schedule generation, especially OIS daily

Files: src/schedule/schedule.cpp, schedule_extensions.cpp, include/schedule/calculation_period.h, reset_period.h, rate_period.h, rate_schedule.h, common/short_vector.h.

Baseline project reports 30-year daily ~87–92 us, ~12 ns/reset. A plausible target is 20–35% faster with less allocation, not an absolute machine-independent latency promise.

### 3A. Reduce calendar calls and grid work

Profile build_resets daily/weekly, per_calculation_period and explicit resets separately. For exact built-in daily PRECEDING-on-business-day rule where semantics equivalent, enumerate open bits in one clipped interval, including correct prior reset and end boundary. Use ctz and clear low bit per open day. Avoid repeated calls to next/previous/adjust for each emitted date. Do not assume every daily reset is that rule: offset/composition/custom/weekly/term/explicit/stub rules must stay generic unless proven equivalent.

Use known monotonic grid to avoid sorting/unique when safe; two-pointer walk against coupon boundaries and maintain cursor. Precompute rule classification outside loops, retain inherited adjustment behavior. Reserve output sizes with count of open business days or measured upper bound; no full pre-pass if it costs more than reallocations. Reuse scratch vectors across accruals when ownership is local. Retain first fixing override, repeated observations, lockout, rate cutoff, in-advance/arrears, explicit dates, holiday weighting and publication date semantics. Stay inside aggregate max_periods resource bound.

### 3B. Allocation and memory layout

Measure allocations and cache footprint first. Existing short_vector handles one observation inline; existing rate_schedule shares immutable storage. Retain common fast term path. For large OIS daily legs, compare:
- Current per-coupon vectors (baseline).
- Pre-reserved vectors and bulk append.
- One contiguous immutable observation backing store + range descriptors per coupon (only if proven improvement, public spans still valid).
- Optional SoA only downstream where vectorized pricing consumes numeric weights; avoid duplicate AoS and SoA memory by default.

No copy-on-write mutation of published schedules. Keep API compatibility; if unavoidable ABI break, coordinate separately. Do not introduce a custom allocator or thread-local storage until measured allocation overhead dominates. No shared scratch state that breaks reentrancy.

### 3C. General accrual/payment scheduling

Optimize monthly/quarterly grid from anchored date, reuse boundary and adjusted date where possible; preserve EOM/IMM/stub/FRN rules. Resolve conventions once, reduce repeated virtual calls only when tested invariant. ICMA supplied context: validate nominal grid once, use cursor or indexed slices rather than per-period full scan or copying; derive explicit schedule terms with exact semantics. Avoid duplicating reset/rate rows across pricing layers. Profile payment/principal/compounding independently.

Acceptance: identical all-date and fraction outputs for complete schedules including first/last stubs, OIS holidays, cutoff, IBOR subperiod, FX and BUS/252; 30-year daily candidate >=20% faster or skip/refine if workload evidence fails; quarterly and fixed schedules no >5% stable regression; report allocations, ns/reset, total schedule cost.

## 7. Phase 4 — integration optimization (largest portfolio gain)

Keep DateTime standalone; orchestrate caching in Market/Graph/Instruments using immutable schedule outputs. Cache full date resolution by trade-date terms, convention IDs, captured reference-data version/digest and valuation date only where relative. Resolve calendar expressions once per coherent snapshot. Avoid repeated string parsing and calendar lookup inside pricing loops. A quote bump must not regenerate schedule; fixing value change must not change fixing dates. Calendar reload invalidates only date-dependent consumers; changed index convention invalidates its dependent observation schedules, not unrelated currencies. Historical reconstruction uses captured version identity, not to_string text.

Suggested graph split:
1. Reference-data keys -> calendar/convention resolution.
2. Trade terms + ref-data keys -> accrual and payment date graph.
3. Index/rate terms + accruals -> immutable benchmark observation schedule and weights.
4. Quotes/curves/fixings + resolved date graph -> valuation.

Measure 100/1k/10k legs cold build, then 100 market scenarios. Acceptance: zero schedule constructions on quote-only/fixing-value-only bumps; affected schedules only on calendar revision; deterministic same schedule after serialization with pinned snapshot; report memory of bounded cache and latency of reload. No requirement to add a cache directly to DateTime if Graph already owns it.

## 8. Phase 5 — clean up measured remaining overhead

- Separate parse/format and binding overhead from native arithmetic. Use direct date serials and pre-resolved convention handles when bulk calls justify. Parse with robust external checks, avoid allocation where existing APIs allow.
- Keep calendar naming race and versioned snapshot contract focused on publication/resolution, not hot membership. Coordinate CMake ABI/SOVERSION and downstream rebuild; no production ABI guessing.
- Operational correctness: DateTime validates well-formed dates/ordered intervals/finite ratios; Instruments validates positive projected-rate denominator and rate-specific contracts; keep historical reference-data policy outside DateTime. External oversized integers must not silently narrow.
- Only if profiling shows date row size matters, examine representation (int32 serial + int32 seconds possible, 8 bytes); measure sizeof actual current implementation first. Do not use 16-bit serial for 200y horizon (~73k days exceeds 65536), do not redesign public layout unless overall portfolio memory/throughput gains justify ABI changes.
- SIMD is not a goal by itself: portable bitmap + popcount and rank/select likely sufficient. Consider architecture-specific vectorization only for long dense word scans where profiler confirms throughput bottleneck; verify scalar fallback and cross-platform equivalence.
- Date generation stays CPU; transfer immutable numerical arrays to pricing/GPU where needed.

## 9. Delivery sequence (small PRs, stop after each benchmark)

| PR | Scope | Acceptance |
|---|---|---|
| 0 | New benchmark fixtures, independent result checks | Reproducible baseline and checksum; no code change |
| 1 | Fully covered bounded composite fast path | Long bounds recover within 15% of unbounded target; outside semantics unchanged |
| 2 | Small shift / next-prev bit scan | >=15% representative gain, no common regression |
| 3 | Compiled composite rank/select prototype, conditional | Document break-even and memory, merge only if gains |
| 4 | Bulk daily reset enumeration and rule hoisting | Same complete schedule, >=20% daily gain target |
| 5 | Reduce schedule allocations and ICMA overhead | Measured fewer allocations, meaningful latency gains |
| 6 | Graph/Market/Instrument schedule reuse | Zero builds on quote-only bump; coherent reference data |
| 7 | Release and ABI verification | CMake/Bazel, sanitizers, XBench, Python/Java/Excel and dependent projects |

Each PR: one optimization, independent oracle tests, benchmarks before/after, exact revision and hardware, no unrelated API redesign. If gain is within noise or memory/cold cost outweighs speed, revert the experiment or do not merge. Re-run stable controls at every phase. Full test suite on each release platform before final delivery.

## 10. Explicitly deprioritized

Extreme chrono dates, blanket per-step range checks, new NVI pattern, constructor redesign, central-bank data provider in DateTime, larger day-count taxonomy, custom allocator, GPU date arithmetic, SIMD without evidence, generic broad redesign. Still maintain honest boundary validation and reference-data coverage.

## 11. Deliverables for Codex

For each phase produce a minimal patch, tests, benchmark table with median/p95 and allocations, a short profiling note, and a rollback explanation. Include bounded vs unbounded benchmarks for every relevant calendar workload. Start with PR 0 and PR 1 only. Do not implement all remaining ideas simultaneously. No benchmark or code was executed for this planning turn; previous evidence is tied to e046738 and should be remeasured.
