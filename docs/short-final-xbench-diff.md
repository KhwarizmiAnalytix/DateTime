# ShortFinal XBench Diff

The comparison for `swap_schedule/ShortFinal` has only one changed field:

| Field | Existing reference | `.new.json` | Change |
| --- | ---: | ---: | ---: |
| `speed.Apple M4 Pro, Darwin arm64.cpu_time_ns` | 2159.3 ns | 3121.62 ns | +962.32 ns (+44.57%) |

All schedule values and the benchmark metadata are unchanged. In particular, the
`case`, schema, tolerance, environment, and complete `value` object are identical.
This is therefore a measured speed regression or a timing fluctuation, not a
correction to the Strata reference values.

The new time exceeds the repository's 15% XBench speed tolerance:
3121.62 / 2159.3 = 1.445663, so the measured result is 44.57% slower. XBench
files benchmark timings by machine and environment; accept the `.new.json`
only after a confirmed rerun shows the slowdown is reproducible and the change
is intended. Its schedule value must not be replaced by a DateTime result.

## What may explain it

The JSON files do not establish a single root cause. They report the same
machine and compiler labels (`Apple M4 Pro, Darwin arm64`, `clang 23.1.7`), but
do not record build flags, CPU load, clock/thermal state, or run-to-run spread.
There is no local CMake build cache in this checkout to verify the build used
for the new measurements.

The slowdown is broader than this schedule: across the 112 paired C++ cases
with matching machine entries, the median new/old time ratio is 1.572 and
every case is more than 15% slower. Unrelated `day_count` cases have a median
ratio of 1.608. The 29 paired Python cases are also all more than 15% slower
(median ratio 1.380). Since these include code paths unrelated to schedule
construction and business-day offsets, the overall pattern points more toward
a changed measurement/build condition than a regression caused only by
`business_day_convention_offset`.

There are changes that could add work to schedule timings specifically. The
current schedule constructor initializes per-period rate schedules, and the
benchmark now extracts reset/fixing dates from each period's reset list rather
than reading direct fields. The offset implementation also checks the tenor
unit before dispatching to the calendar. These are plausible contributors to
the `ShortFinal` result, but the saved timings cannot separate their effects
from the broad slowdown or measurement noise.

To identify the cause, rerun the old and new builds in the same optimized,
shared-library, non-instrumented configuration, alternating runs on an idle
machine. Compare multiple medians and run the schedule case separately from
unrelated controls such as `day_count/ACT_365`. If the controls remain slower
by a similar factor, investigate the build and host conditions first; if only
schedule cases regress reproducibly, profile schedule construction and result
extraction.

Related files:

- [Existing reference](../Testing/Reference/xbench/cpp/swap_schedule/ShortFinal.json); its timing
  is now in the `ShortFinal_cpu_*.json` file beside it
- The new result, `ShortFinal.new.json`, was not kept: git ignores these files
