# DateTime performance assessment

18 December 2026 · Windows x64 · baseline `e172a62` against the optimized working tree

**The 30-year quarterly BUS/252 schedule used 94.8% less time**, saving 890 µs per schedule. Reading the corrected FpML swap and building both legs used **57.3% less time**, saving 1.17 ms per swap. The plain 30-year schedule stayed near 18 µs.

## Schedule, FpML and batch results

The first five numeric columns use the original three paired runs. The final column shows a separate confirmation run with the same binaries. Speedup divides the baseline time by the updated time. The reduction is the time saved divided by the baseline time. Calculations use the recorded process medians before rounding for display.

| Workload | Before | After | Time saved | Reduction | Speedup | Rerun speedup |
|---|---:|---:|---:|---:|---:|---:|
| Read the corrected FpML swap and build both legs | 2.042 ms | 0.8716 ms | 1.171 ms | 57.32% | 2.34× | 2.31× |
| Parse and validate the original FpML example | 2.951 ms | 1.21 ms | 1.741 ms | 58.98% | 2.44× | 2.51× |
| Validate 16 trades in a parsed document | 28.08 ms | 9.343 ms | 18.74 ms | 66.73% | 3.01× | 3.14× |
| 30-year quarterly BUS/252, two calendars | 938.7 µs | 48.84 µs | 889.8 µs | 94.80% | 19.22× | 18.41× |
| 30-year quarterly ACT/ACT ICMA, full supplied grid | 330.6 µs | 41.3 µs | 289.3 µs | 87.51% | 8.00× | 7.80× |
| 30 years of daily resets, 7,432 observations | 2.114 ms | 0.9405 ms | 1.174 ms | 55.52% | 2.25× | 2.17× |
| Validate, parse and reformat 4,096 varying timestamps | 109.2 ms | 0.5041 ms | 108.7 ms | 99.54% | 216.67× | 222.56× |

The two single-swap FpML rows use different inputs. The published example includes cashflows and produces an expected validation diagnostic. The corrected input omits those cashflows and supports generating both legs. Compare each row across builds.

## Individual operations

| Workload | Before | After | Time saved | Reduction | Speedup | Rerun speedup |
|---|---:|---:|---:|---:|---:|---:|
| Count 30 years, both centres open | 885.9 µs | 3.471 µs | 882.4 µs | 99.61% | 255.21× | 254.52× |
| Count 30 years, either centre open | 893.4 µs | 3.46 µs | 889.9 µs | 99.61% | 258.24× | 266.69× |
| Shift 7,500 business days, two centres | 893.1 µs | 4.122 µs | 888.9 µs | 99.54% | 216.64× | 212.46× |
| Shift two business days, two centres | 237.7 ns | 186 ns | 51.69 ns | 21.75% | 1.28× | 1.24× |
| Repeat a BUS/252 hash, two centres | 8.86 µs | 0.05883 µs | 8.801 µs | 99.34% | 150.59× | 160.46× |
| Resolve A+B and check one business day | 649.2 ns | 332.2 ns | 317 ns | 48.83% | 1.95× | 1.78× |
| Resolve A and check one business day | 409.6 ns | 108.8 ns | 300.8 ns | 73.45% | 3.77× | 3.37× |
| Validate a fixed ISO date | 13.55 µs | 0.008644 µs | 13.54 µs | 99.94% | 1,567.06× | 1,574.78× |
| Parse a fixed ISO timestamp | 3.475 µs | 0.03407 µs | 3.441 µs | 99.02% | 101.99× | 103.89× |
| Format a fixed ISO timestamp | 7.147 µs | 0.06401 µs | 7.083 µs | 99.10% | 111.66× | 120.03× |

**Why the gains vary.** The calendar code can skip whole weeks on long intervals. A two-day settlement saves only about 52 ns. The large date-validation result measures repeated calls on one fixed input with the Windows standard library. The 4,096-value batch above includes varying inputs and the cost of checking every output. None of these ratios represents an application-wide speedup.

**Remaining costs.** Daily resets still materialize 7,432 observations. Doubling a supplied ICMA grid from 120 to 240 quarters increased time from 41.3 to 84.0 µs after the change, compared with 331 µs to 1.24 ms before. In the updated build, the two live calendars cost 7.4 µs more per 30-year BUS/252 schedule than one precombined calendar.

## Small slowdowns and controls

Six of the 57 workloads had higher median times. Five also took longer in the confirmation run. A positive percentage below means more elapsed time.

| Workload | Before | After | Change in time | Rerun change |
|---|---:|---:|---:|---:|
| Construct a calendar from the combined holiday list | 9.340 µs | 9.634 µs | +3.15% | +1.62% |
| Single precombined BUS/252 calendar, 1 year | 2.144 µs | 2.183 µs | +1.80% | +1.62% |
| Single precombined BUS/252 calendar, 10 years | 13.789 µs | 14.067 µs | +2.02% | +1.72% |
| Single precombined BUS/252 calendar, 30 years | 40.836 µs | 41.464 µs | +1.54% | +1.84% |
| Plain quarterly schedule, 10 years | 6.804 µs | 6.875 µs | +1.03% | +2.49% |
| Automatic ICMA grid, 30 years | 32.866 µs | 33.501 µs | +1.93% | -3.73% |

These differences are small relative to the main gains. The automatic ICMA case changed direction on rerun. The supplied-grid improvement applies when callers provide nominal periods explicitly. Calendar construction remains worth monitoring for callers that build calendars frequently. The final implementation computes the holiday hash on first use to limit setup cost.

## What changed

- **Business days.** [Combined calendars](../src/calendar/calendar_combination.h#L20) check the current members on each query. Exact built-in singles with the same weekend rule use one calendar's week count, then correct for holidays. For two members the code merges only the sorted holidays in the requested interval. [Long shifts](../src/calendar/calendar_combination.h#L118) jump whole weeks and finish on a business day. Short shifts still step directly. Mixed weekends, nested combinations, subclasses and script calendars retain their existing virtual behavior.
- **Schedules.** [ACT/ACT ICMA](../src/schedule/schedule_extensions.cpp#L243) validates the entire supplied grid on the first accrual. Later periods binary-search the overlapping slice. For P periods, R references and K total overlaps, this reduces O(P × R) work to O(R + P log R + K). [Daily resets](../src/schedule/schedule_extensions.cpp#L634) reuse interior anchors, reserve output, and remember the last fixing for ordered observations. Custom reset adjustments retain a map because they can repeat a date out of order.
- **Text.** [ISO parsing](../src/date.cpp#L575) reads numeric fields directly and validates the calendar and clock. [Formatting and validation](../src/date.cpp#L675) avoid streams and regex compilation on standard ISO operations. The strict validator and the broader parser still accept different forms. Offsets remain unapplied and fractional seconds are discarded by the parser. Custom formats and years outside 0000–9999 keep the generic formatter.
- **FpML.** [Business rules](../src/fpml/rules.cpp#L285) resolve the schema type ancestry once per node. [Rule shared-11](../src/fpml/rules.cpp#L441) walks each trade's own subtree. Schema validation and reference checks still run.
- **Lookup and hashing.** [Simple registry expressions](../src/calendar/calendar_registry.cpp#L171) avoid allocating a full expression tree. Registry replacements stay visible. [Calendar hashing](../src/day_count_fraction/day_count_fraction.cpp#L617) computes the holiday hash on first use. Concurrent readers share it via an atomic. Copy and assignment start with an empty cache. The first hash still traverses the holidays.

**Compatibility.** Public method signatures are unchanged. Private storage in [calendar_single](../include/calendar/calendar_single.h#L208) changed. Rebuild C++ consumers, bindings and add-ins together before distribution. No installed binaries were replaced.

## How the measurements were made

The [standalone benchmark](../Testing/Cxx/BenchmarkDateTime.cpp) was compiled twice, each time against that revision's own headers, DateTime, DateTimeFpml and libxml2. Both builds used MSVC 19.44 x64, C++20, Release `/O2 /Ob2 /DNDEBUG`, static DateTime, no optional Logging or LTO. Both sides used the same local dependency sources. Both versions run the same calls. The precombined calendar is a separate control.

Each executable calibrated batches to at least 6 ms and reported the median of seven timed batches using `steady_clock`. Three paired runs on Windows used the same logical processor (16), reversing the execution order for the middle pair. For each build the main result is the median of those three process medians. Setup is excluded except where named. Schedule timings include destruction. These are warmed, single-threaded measurements. They do not establish application-wide throughput, cold schema initialization, Excel recalculation time or production latency percentiles.

- The [published FpML example](../Testing/Reference/fpml/ird-ex30-fpml-5-13.xml) is schema-valid with the expected `ird-57` diagnostic. For leg generation the benchmark follows [the repository test](../Testing/Cxx/TestFpmlDocument.cpp#L40), setting the roll to day 2 and removing supplied cashflows. Reading includes parsing, validation, mapping, both schedules and checks for 4 fixed periods, 8 floating periods, 4 floating payments and 24 observations. Both centres use weekend-only calendars. The 16-trade validation workload repeats the corrected trade with unique local IDs and shared parties. It reuses an already parsed document.
- Quarterly schedules start 2 January 2026 with no payment or roll rules. The two Saturday/Sunday calendars each use 396 synthetic holidays from 2025–2057 with four shared dates per year. BUS/252 uses the actual sequence in both builds. Daily resets use the same single calendar in both builds, without BUS/252. The full ICMA grid has one nominal interval per quarter.
- The timestamp batch validates, parses, formats and checks 4,096 different inputs created before timing. The individual string microbenchmarks repeat a fixed input. Regex costs are particularly sensitive to the standard library implementation.

## Correctness and limits

**Verification on 18 December 2026.** All 342 saved process medians (57 workloads across six executions) matched the detailed table below. Recalculating the ratios reproduced all 57 speedups at the displayed precision. A fourth pair of executions ran the same 57 cases, baseline first, on logical processor 16. Both exited successfully. Observation counts and date checksums matched across all eight executions for the 1-, 10- and 30-year schedules. The confirmation pair is reported separately and does not change the original medians.

- Original native suite passed 252 tests. The updated suite passed 257 of 257 through CTest, including the checked-in Strata reference and FpML tests. Five added cases cover ISO syntax, calendar reassignment, hash invalidation, repeated fixings and ICMA grid coverage.
- A separate comparison with seed 1769 produced byte-identical outputs for 4,180 ISO strings, 10,000 count/shift cases and 80 repeated hash pairs. It exercised all 10 weekend types, one to four calendars, both combination types, intraday endpoints and shifts in both directions. A direct MSVC `/fsanitize=address` build of the 28 core translation units ran the same comparison without an AddressSanitizer finding. The sanitizer run excluded FpML.
- Early unpinned runs encountered compiler failures and intermittent Windows process exits, including access violations in the original benchmark. The failures were not isolated to the modified code. Retries completed and all eight pinned executions used here passed. The root cause remains unresolved. The native suite and controlled comparisons do not establish stability under unrestricted scheduling. Bazel, language bindings and the installed Excel add-in were not tested.

## Reproduce the benchmark

Run the following from a DateTime checkout in an x64 Visual Studio Developer PowerShell with Ninja. For a baseline, use a separate checkout at `e172a62` and point `$harness` at the same benchmark source in the updated checkout. Build each version against its own headers and libraries. The local runs supplied existing pinned dependency trees through `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`, `FETCHCONTENT_SOURCE_DIR_DATETIME_TINYXML2` and `FETCHCONTENT_SOURCE_DIR_DATETIME_LIBXML2`. The commands below allow CMake to resolve them normally.

```powershell
$harness = (Resolve-Path Testing/Cxx/BenchmarkDateTime.cpp).Path
$fixture = (Resolve-Path Testing/Reference/fpml/ird-ex30-fpml-5-13.xml).Path
$headers = (Resolve-Path include).Path
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test.release --build-dir build-perf --compiler msvc --generator Ninja --shared=OFF --parallel 5 --cache-backend none -- -DKHWARIZMI_ENABLE_LOGGING=OFF
if ($LASTEXITCODE -ne 0) { throw 'Build or tests failed' }
Push-Location build-perf
try {
    cl /nologo /std:c++20 /Zc:__cplusplus /EHsc /MD /O2 /DNDEBUG /DDATETIME_STATIC_DEFINE /utf-8 "/I$headers" $harness DateTimeFpml.lib lib/DateTime.lib _deps/datetime_libxml2-build/libxml2s.lib bcrypt.lib /Fe:assess.exe
    if ($LASTEXITCODE -ne 0) { throw 'Benchmark build failed' }
    .\assess.exe $fixture
    if ($LASTEXITCODE -ne 0) { throw "Benchmark failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}
```

The benchmark is standalone and adds no timing threshold to the unit tests. The measured sessions set the benchmark shell's processor affinity to mask 65536 before launching both versions. Use the same available logical processor on the target system.

<details>
<summary>Original process medians in nanoseconds, in paired run order</summary>

Each triplet lists rounds 1, 2 and 3. Values below 1× indicate a slower median. The labels match the benchmark output.

| Case | Before (ns) | After (ns) | Speedup |
|---|---:|---:|---:|
| FpML parse and validate | 2951050, 2972600, 2925220 | 1218590, 1210390, 1207650 | 2.44× |
| FpML read and build both legs | 2042320, 2053820, 2019900 | 871612, 877750, 865550 | 2.34× |
| FpML validate 16 trades | 28601100, 27698300, 28081200 | 9616100, 9343300, 9101300 | 3.01× |
| validate 2026-12-18 | 13642.8, 13519.5, 13545.1 | 8.64363, 8.76389, 8.60109 | 1567.06× |
| parse 2026-12-18 | 1266.14, 1108.09, 1209.78 | 25.5783, 25.3845, 25.5516 | 47.35× |
| format 2026-12-18 | 5689.01, 5279.49, 5692.82 | 24.1316, 21.4781, 25.0723 | 235.75× |
| validate 2026-12-18T13:24:05 | 15607.8, 15890.4, 15556.2 | 13.6925, 13.5675, 13.5815 | 1149.20× |
| parse 2026-12-18T13:24:05 | 3771.73, 3147.68, 3475.34 | 33.9645, 34.0748, 34.1637 | 101.99× |
| format 2026-12-18T13:24:05 | 7147.07, 7158.5, 6980.27 | 63.6948, 64.0068, 65.1283 | 111.66× |
| 4096 timestamp round trips | 109222000, 106603000, 116510000 | 519862, 504088, 497262 | 216.67× |
| sequence hash | 8859.86, 8892.68, 8759.47 | 58.8326, 58.2909, 59.0729 | 150.59× |
| sequence isbiz | 63.5117, 62.7029, 63.3743 | 56.765, 55.9807, 57.9689 | 1.12× |
| sequence count 1 | 27837.1, 27889.1, 28083.6 | 215.68, 211.636, 208.719 | 131.78× |
| sequence count 10 | 292147, 298791, 297022 | 1296.75, 1258.17, 1274.61 | 233.03× |
| sequence count 30 | 880238, 907425, 885900 | 3471.24, 3511.47, 3426.71 | 255.21× |
| sequence shift 2 | 238.605, 233.844, 237.65 | 188.199, 185.959, 184.866 | 1.28× |
| sequence shift 250 | 27422.3, 27560.9, 27572.7 | 582.208, 585.486, 562.244 | 47.34× |
| sequence shift 7500 | 893062, 932550, 887362 | 4169.63, 4122.41, 4022.85 | 216.64× |
| merged hash | 7292.58, 7324.02, 7284.38 | 11.2091, 11.3678, 11.3489 | 642.58× |
| merged isbiz | 38.8813, 38.5014, 38.8004 | 35.054, 34.9651, 35.1551 | 1.11× |
| merged count 1 | 137.611, 137.987, 140.839 | 134.593, 135.451, 142.697 | 1.02× |
| merged count 10 | 834.692, 848.645, 858.862 | 816.223, 827.417, 823.022 | 1.03× |
| merged count 30 | 2219.51, 2221.7, 2223.78 | 2161.91, 2188.72, 2214.7 | 1.02× |
| merged shift 2 | 115.869, 116.794, 118.219 | 104.184, 107.448, 106.598 | 1.10× |
| merged shift 250 | 369.836, 370.343, 363.138 | 336.902, 341.187, 336.771 | 1.10× |
| merged shift 7500 | 2535.5, 2591.82, 2537.89 | 2489.94, 2504.59, 2494.46 | 1.02× |
| union hash | 9040.43, 8856.35, 8783.01 | 78.0525, 80.4176, 78.3455 | 113.04× |
| union isbiz | 49.2012, 49.6719, 49.3423 | 45.7985, 45.0123, 44.7815 | 1.10× |
| union count 1 | 29314.5, 30168, 28728.9 | 211.081, 207.7, 228.845 | 138.88× |
| union count 10 | 300069, 300538, 296772 | 1277.86, 1241.55, 1237.57 | 241.69× |
| union count 30 | 903850, 893400, 887850 | 3501.86, 3372.31, 3459.62 | 258.24× |
| union shift 2 | 215.558, 222.925, 219.058 | 177.098, 185.26, 178.517 | 1.23× |
| union shift 250 | 28883.2, 28591, 28152.7 | 584.778, 574.353, 577.631 | 49.50× |
| union shift 7500 | 901662, 898888, 858462 | 3714.79, 3680.08, 3662.7 | 244.26× |
| lookup+isbiz | 649.231, 652.295, 643.86 | 310.62, 336.45, 332.236 | 1.95× |
| lookup single | 409.589, 420.337, 393.347 | 102.628, 108.76, 111.047 | 3.77× |
| schedule 1 base | 1559.16, 1543.19, 1594.12 | 1492.07, 1506.27, 1390.87 | 1.04× |
| schedule 1 seq BUS | 30516.4, 30885.2, 30587.5 | 2301.03, 2252.22, 2496.95 | 13.29× |
| schedule 1 merged BUS | 2174.61, 2144.48, 2093.02 | 2198.34, 2123.07, 2183.08 | 0.98× |
| schedule 1 daily | 63221.9, 63043, 61807.8 | 32662.1, 32973.4, 32733.2 | 1.93× |
| schedule 10 base | 6804.49, 6714.06, 6807.03 | 6916.6, 6874.71, 6797.85 | 0.99× |
| schedule 10 seq BUS | 311478, 311388, 312956 | 15886.7, 16210.2, 15442.8 | 19.61× |
| schedule 10 merged BUS | 13789.1, 13565.8, 13881.6 | 14120.3, 14067.2, 13745.5 | 0.98× |
| schedule 10 daily | 681594, 675275, 685544 | 316700, 318059, 319584 | 2.14× |
| schedule 30 base | 18077.9, 17650, 18032.2 | 17996.5, 18024.8, 18065.8 | 1.00× |
| schedule 30 seq BUS | 942912, 922012, 938688 | 50357.8, 47460.2, 48840.6 | 19.22× |
| schedule 30 merged BUS | 41493.4, 40467.2, 40835.5 | 41463.7, 41714.1, 40278.1 | 0.98× |
| schedule 30 daily | 2118120, 2044920, 2114420 | 938888, 965788, 940475 | 2.25× |
| setup merged | 9339.94, 9313.67, 9454.49 | 9718.85, 9634.18, 9539.16 | 0.97× |
| schedule 1 auto ICMA | 2145.46, 2075.46, 2136.55 | 1980.4, 2055.27, 2095.02 | 1.04× |
| schedule 1 full ICMA | 2495.04, 2337.84, 2495.97 | 2209.38, 2233.2, 2168.6 | 1.13× |
| schedule 10 auto ICMA | 12613.1, 12372.1, 12411.3 | 12240.4, 11945.8, 12221.2 | 1.02× |
| schedule 10 full ICMA | 46169.1, 45786.3, 43539.5 | 13671.3, 14359.6, 13880.5 | 3.30× |
| schedule 30 auto ICMA | 32866, 35760.9, 31901.2 | 31931.2, 33500.8, 33548.4 | 0.98× |
| schedule 30 full ICMA | 330619, 332559, 329438 | 40939.8, 42575.4, 41302.7 | 8.00× |
| schedule 60 auto ICMA | 68628.1, 70114.1, 66004.7 | 67056.2, 64506.2, 64358.6 | 1.06× |
| schedule 60 full ICMA | 1252840, 1240750, 1242400 | 84052.3, 83955.5, 81433.6 | 14.80× |

</details>

## Schedule resolution and pricing on macOS

On 27 December 2026 the native CPU trace and a separate XBench allocation run
covered a ten-year schedule from 3 January 2024. The standalone
[DateTime driver](../Testing/Cxx/ProfileDateTime.cpp) produces 40 quarterly
calculation periods, one reset each and 20 semiannual payments. It made
52 allocations requesting 8,288 bytes per construction on macOS arm64 with
Clang 23.1.7, C++20 and static Release libraries. See the
[profiling instructions](../README.md#profiling) to repeat the run.

For a separate annual-pay €STR swap on the same horizon, the floating leg's
DateTime schedule took 0.95 µs. Building its overnight observations took
51.28 µs out of 55.08 µs for full swap resolution. Turning off merging of
equal adjusted dates yielded the same boundaries and 0.94 µs in this case.
The EURIBOR 3M floating schedule took 3.60 µs with resets and 2.71 µs
without resets and merging. These are isolated replay timings with tracing
off. They overlap with the time to resolve both legs.

The €STR schedule owned 2,561 daily rate periods in buffers sized for 3,653
calendar days. At 64 bytes per row this left 69,888 bytes unused. The caller
reserves those buffers before attaching them to DateTime. Adjust the producer's
reservation policy first and preserve the immutable schedule as the source
of resolved dates. A second date cache in the pricer would add storage and
another consistency obligation.

The new trace shows boundary generation, adjustment, reset and payment
construction, compounding, principal dates, finalization and rate attachment.
Use the combined Instruments driver for the overnight path. The DateTime
driver isolates schedule construction without any market or trade dependencies.
