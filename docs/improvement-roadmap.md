# DateTime improvement plan

Reviewed on 15 December 2026. Later fixes, including checked date-range
rolls, are recorded in
[the roll review resolution](business-day-convention-roll-review.md#resolution).
Use the topic guides for the current API.

Start with the paths that can silently change a result. Release the arithmetic and
binding fixes with matching downstream dependencies. Then add event lookup,
versioned calendars and central bank tenors. A caller must be able to reproduce a
valuation after reference data changes.

This is a proposed implementation plan. API sketches and acceptance cases below
describe intended behaviour. The existing public contract remains in force until
the corresponding change is implemented and released.

## Baseline and scope

| Repository | Reviewed revision | Responsibility |
| --- | --- | --- |
| DateTime | `ed19958` | Date arithmetic, calendars, conventions, schedules, FpML and binding tests |
| XBind | `2b14fb5` | Generated conversions, list properties, object lifetime and serialization |
| Market | `268a7cc` | Curve date calculations and DateTime dependency selection |
| Instruments | `4ad58d9` | Convention resolution, schedule integration and dependency selection |

The last local review passed 220 C++ tests on each Windows architecture, 201
DateTime Python tests, both Bazel targets, 88 Market tests and 125 Instruments
tests. XBind passed 103 tests with six Java or platform skips. The x64
Excel checks used a mock host. The downstream builds used sibling source
overrides. These results are historical evidence. Repeat them against the exact
release revisions, including the build discovery changes under development.

| Original phase | Where things stand | Completion evidence |
| --- | --- | --- |
| 1. Calculation defects | Main fixes landed | Keep the original reproductions as permanent tests |
| 2. Validation and arithmetic | Open, highest priority | Work items A through E below pass on clean builds |
| 3. Explicit event dates | Exact lookup exists | Strict and inclusive searches plus immutable registry snapshots |
| 4. Holiday data | Caller-supplied calendars work | Versioned, independently checked data for the first supported markets |
| 5. Adjustments and event tenors | Design available | Numeric and named bank queries agree across C++, Python and Excel |
| 6. Bindings | Core calendars and conventions exposed | Date tools and schedules match C++ results and diagnostics |
| 7. FpML and continuous integration | BUS/252 and fixture discovery improved | Automated binding tests, clean consumers and explicit coverage limits |
| 8. Performance | Earlier measurements available | Repeatable benchmarks and reviewed regression thresholds |

## Release 1. Correctness and compatibility

Start A, B and the clean-build checks in E together. C and D can proceed
independently. Publish the release only after the changes work together.

### A. Prevent arithmetic wraparound

**Reproduction.** Rolling 2026-01-15 by `23936532D` under `UNADJUSTED`
returned the starting date. Adding one more day returned 2026-01-16.
The day branch in [roll](../src/business_day_convention/business_day_convention.cpp)
bypasses the checked [date plus tenor](../src/date.cpp) path.

1. Add failing tests to [TestInputContracts.cpp](../Testing/Cxx/TestInputContracts.cpp)
   and [test_conventions.py](../Testing/Python/test_conventions.py). Include
   both signs, the largest representable result and the first step outside it.
2. Route calendar-day rolls through the checked date-plus-tenor implementation.
   Preserve the existing semantics of `0D` and nonzero calendar-day rolls.
   A nonzero day roll must not acquire a business-day adjustment.
3. Centralize civil-day and month range checks. Widen before multiplication,
   negation or addition. Validate the target before narrowing or constructing a
   chrono year. Audit the component constructors, `add_years`, `add_months`,
   integral operators, unary tenor negation and week jumps in
   [calendar_single](../src/calendar/calendar_single.cpp).
4. Reject impossible shifts before iterating composite calendars. Bound a
   business-day request by the remaining civil days in the direction of travel.
   Detect invalid or non-advancing results from custom calendars during strict
   shifts. Apply the same guards to schedule and FpML offset paths.
5. Keep valid month-end clamping and clock preservation. Preserve existing
   `noexcept` promises where an invalid date can represent failure. For an
   operation such as negating the minimum integer, decide explicitly whether
   to return an invalid tenor or change the exception contract before release.
   Never throw through a `noexcept` boundary.

**Acceptance.** Test `INT_MIN`, `INT_MAX`, years −32767 and 32767, leap days,
negative shifts, weekend jumps and years outside Python's 1–9999 range. An
unrepresentable result must never reappear as a different legal day. Run the
C++ cases with undefined-behaviour sanitization as well as x86 and x64 builds.

### B. Make reference-period mutations reliable

In the Python template at [XBind revision 2b14fb5](https://github.com/KhwarizmiAnalytix/XBind/commit/2b14fb5),
each property read currently returns an independent list that writes back the
whole vector. Two references can overwrite each other's changes.

Use this regression test with the generated DateTime module.

```python
from datetime import date
from khwarizmi.datetime import DayCountContext, DayCountFraction

ctx = DayCountContext()
ctx.coupons_per_year = 2
a, b = ctx.reference_periods, ctx.reference_periods
a.append(("2026-01-01", "2026-07-01"))
b.append(("2026-07-01", "2027-01-01"))
expected = [(date(2026, 1, 1), date(2026, 7, 1)),
            (date(2026, 7, 1), date(2027, 1, 1))]
assert list(a) == list(b) == ctx.reference_periods == expected
assert DayCountFraction("ACT/ACT.ICMA").fraction(
    "2026-01-01", "2027-01-01", ctx
) == 1.0
```

1. Implement the fix in the generator for writable vector properties. Keep
   read-only properties immutable. Do not patch generated DateTime files.
2. Prefer a view backed by the owning object. Read current values for iteration,
   indexing and mutations. Apply changes to a temporary vector, validate once
   through the setter and read back the canonical values after success.
3. Test two aliases, whole-property reassignment, slices, `+=`, deletion,
   failed conversions and owner lifetime. Failed edits must leave both views
   and C++ state unchanged. Copying or pickling a view should yield an
   independent list.
4. Test compatibility with existing Python callers that rely on a concrete
   list. If a sequence proxy changes that contract, document the migration and
   test the affected packages before switching.

**Acceptance.** The example passes. A generic XBind fixture reproduces
the same behaviour without DateTime. Regenerate and review the golden files.

### C. Make invalid-date handling predictable

Adopt the following proposed policy across single, combined and scripted
calendars. Record deliberate exceptions in the public headers.

| Operation | Proposed contract | Regression case |
| --- | --- | --- |
| Boolean queries | Reject missing dates | Both `is_weekend(None)` and `is_business_day(None)` raise `ValueError` |
| Holiday and event lists | Validate every input before sorting or compaction | A missing element reports its input index |
| Date adjustments | Propagate a missing date before accessing fields | IMM, TBILL, EOM and `(3,FRI)` agree on `None` |
| Fractions, counts and explicit event searches | Reject missing required operands | Missing start, end or reference fails deterministically |
| Optional context fields | Preserve absence | Unset maturity and coupon-end dates remain optional |

Check arguments before composite short-circuiting and before evaluating error
messages. A missing date must never produce a fictitious month or year.
Map invalid input to `std::invalid_argument` and Python `ValueError`, an absent
event position to `std::out_of_range` and `IndexError`, and an otherwise valid
date beyond Python's range to `OverflowError`. Exercise Excel blank cells,
invalid text and missing arguments through the XLL and check `DT.LASTERROR()`.

### D. Preserve value semantics and serialized state

| Issue | Implementation | Acceptance |
| --- | --- | --- |
| Unused calendar changes equality | Normalize the calendar to null for day counts that do not consume it. Apply the same construction rule after deserialization. | ACT/360 with and without a supplied calendar compares and hashes equally. Its `holiday_list` is empty. |
| BUS/252 identity | Preserve structural comparison for built-in single, sequence and union calendars and identity for custom implementations. | Copied nested calendars yield equal rules and hashes. Changing a holiday changes rule equality. |
| Python subclass loses slots | Preserve instance dictionary and supported slots across the inheritance chain. Respect an explicit `__reduce__`. Reject unsupported state with `PicklingError`. | A shift stored in a slot as 10 survives copy, deepcopy and pickle. No silent reset to zero. |
| Named calendar changes on restore | Version the serialized form. Store reconstructible calendar state or a pinned identifier, version and content digest. Fail explicitly if the required snapshot is unavailable. | Replacing the registry entry after serialization cannot silently change an adjustment from 3 August to 1 August 2026. |

For legacy name-only pickles, document that historical calendar identity cannot
be recovered. Keep a clearly identified compatibility path and test it separately
from the new reproducible format. Check serialization in a fresh Python process.

### E. Make builds reproduce the tested combination

1. **Dependency revisions.** Market and Instruments currently pin DateTime
   `6132e06` in their respective `Cmake/*Dependencies.cmake` and `MODULE.bazel`
   files. That revision predates SFE string parsing and the new exception
   contract. Test the current committed fixes with exact revisions, then update
   all four pins to the selected DateTime release. Check any Instruments pin
   on Market and refresh affected lockfiles through the build tools.
2. **Binary compatibility.** The public `business_day_convention` base gained
   a string member. Compare the last distributed headers and binary layout.
   If incompatible, bump the shared-library ABI version, synchronize CMake
   package and binding metadata and rebuild downstream libraries, interpreters
   and XLLs. Test that mixed versions fail clearly.
3. **Build discovery.** Test clean Windows shells and developer shells with
   clang-cl, the SDK resource compiler and explicit libclang overrides. Separate
   default language discovery from explicit requests. The current draft compares
   the language list by value, so an explicit request for all default languages
   can silently skip Java without a JDK. Add a test for that exact case.
4. **Test discovery.** CI must import the module produced by its own build,
   print the resolved module path and fail if it is absent. Cover two competing
   build directories and an existing `khwarizmi` namespace without DateTime.
   Verify child processes load the same binary. Keep newest-build lookup as a
   local convenience.
5. **Release rehearsal.** Test once with sibling checkouts, once without
   source overrides or previously installed packages, and once with the
   relocated installed package. Exercise both CMake and Bazel. Record exact
   compiler, dependency revisions, package versions and artifact checksums.

**Release order.** Publish the compatible XBind revision, then DateTime,
Market, Instruments and the interpreter and Excel bundles. Keep the previous
compatible set together for rollback. A downstream test using a local checkout
alone does not close the dependency issue.

## Release 2. Event dates and reference data

### Phase 3. Search explicit event dates

Extend [calendar_dates](../include/calendar/calendar_dates.h) in two changes.
First implement and test the searches. Then add the registry. Keep the existing
sorted input validation, move semantics, midnight normalization and duplicate
compaction. The object continues to store only `dates_`. Every query supplies its
own reference date.

| Proposed operation | Selection rule |
| --- | --- |
| `contains(d)` | Exact civil day membership |
| `next_date(d)`, `previous_date(d)` | First strictly later or last strictly earlier event |
| `next_or_same(d)`, `previous_or_same(d)` | Include the reference day if present |
| `nth_after(d, n)`, `nth_before(d, n)` | One-based strict search with positive `n` |
| `size()`, `empty()` | Inspect the sequence without copying it |
| Existing `relative_date(d, i)` | Require a listed day and apply a signed, zero-based offset |

Use `lower_bound` and `upper_bound` once per search. For the nth later event,
add `n - 1` to the upper-bound position. For the nth earlier event, subtract
`n` from the lower-bound position. Use checked signed arithmetic before
indexing. Searches should take O(log N) time and allocate no memory on success.

**Acceptance fixture.** Use the synthetic sequence 2027-02-04, 2027-03-18,
2027-04-29 in all three languages.

| Query | Expected result |
| --- | --- |
| `relative_date(2027-03-18, 0)` | 2027-03-18 |
| `relative_date(2027-03-01, 0)` | Invalid reference |
| `next_or_same(2027-03-18)` | 2027-03-18 |
| `next_date(2027-03-18)` | 2027-04-29 |
| `nth_after(2027-03-01, 2)` | 2027-04-29 |
| `nth_before(2027-03-18, 1)` | 2027-02-04 |
| `nth_before(2027-03-18, 0)` | Invalid count |
| `next_date(2027-04-29)` | Out of range |

Add empty and singleton cases, duplicates, intraday references, weekends and
extreme counts. Compare randomized searches with a simple linear scan.

**Registry.** Add a separate `calendar_dates_registry` following the existing
[calendar registry](../src/calendar/calendar_registry.cpp). Publish immutable
snapshots keyed by event code and version. Resolve a snapshot once at valuation
start. Reject different content under an existing version. A failed update
must leave the prior version usable. Test simultaneous reads, replacement,
unregistration and destruction outside the lock.

### Phase 4. Publish reproducible holiday data

1. Pilot GBLO, USNY and EUTA with explicit market scope and coverage dates.
   Use maintained source records and confirm redistribution rights before
   bundling data. Keep the pilot independent of the event search implementation.
2. Separate recurring rules, observed holidays, exceptional closures and
   working-day overrides. Specify precedence and reject conflicting overrides.
   Where weekend rules change historically, select the applicable rule by date.
3. Record source, retrieval date, version, coverage and checksum. Validate
   updates before publication. Return a coverage error outside a dataset's
   supported interval unless the caller explicitly selected another policy.
4. Compare each published year with an independently reviewed fixture. Include
   a historical rule change, a one-off closure, a weekend observation and a
   combined-calendar adjustment. Test replacement and rollback by version.

Holiday calendars answer whether a day is open. Explicit event calendars
select listed days, including events held on holidays. Preserve that distinction
throughout the API.

## Release 3. Adjustments, central bank tenors and bindings

### Phase 5. Resolve financial date instructions

**Date adjustment.** Extract shared offset and adjustment logic from
[relative_date_convention](../include/schedule/relative_date_convention.h) and
[schedule extensions](../src/schedule/schedule_extensions.cpp) into a reusable
value object. Capture the calendar and convention at construction. Apply the
offset first and the chosen final adjustment once. Preserve any explicit second
FpML adjustment. Test zero offsets, negative business days, month ends,
leap days and holiday boundaries against existing schedule fixtures.

**Meeting tenors.** Follow the [central bank proposal](central-bank-tenors.md).

1. Expose integer lookup by bank ID, signed count, reference day and a pinned
   schedule. Use the existing proposed IDs, including 1 for FOMC and 2 for ECB.
2. Add a parser at the resolution boundary. Delegate ordinary `3M` and `5B`
   strings to `tenor::from_string`. Represent a bank instruction separately
   with its ID and signed count. Keep the arithmetic tenor layout unchanged.
3. Map positive counts to `nth_after` and negative counts to `nth_before`.
   Validate the count before taking its magnitude. Reject zero, unknown IDs,
   overflow, malformed suffixes and unavailable schedule coverage.
4. Use the decision date by default. Store meeting start and effective date
   separately. Reject duplicate active decisions during loading, before the
   generic sequence compacts them. Publish a replacement version for corrections
   or cancellations. Keep holiday adjustment an explicit subsequent operation.
5. Reject event strings as regular payment frequencies and as unsupported
   FpML offsets. Require an explicit resolver wherever schedule data is needed.

**Acceptance.** On the synthetic phase 3 ECB fixture, `3ECB` and `3CB[2]`
from 2027-01-01 both select 2027-04-29. From 2027-03-18, `1ECB` skips that
day and selects 2027-04-29, while `-1ECB` selects 2027-02-04. Replacing the
registry must not change the result of an already pinned valuation.

### Phase 6. Expose usable workflows

| Delivery | Python and Excel behaviour | Verification |
| --- | --- | --- |
| Date helpers | Add tenor, month end, leap year and weekday helpers | Native dates, Excel doubles and supported text give the same calendar day |
| Explicit events | Search a sequence or resolve an event using a snapshot handle | Run the phase 3 and phase 5 tables in both bindings |
| Schedule input | Expose a small facade over the existing schedule parameter builder | Reject incompatible frequencies, missing calendars and conflicting stub terms early |
| Schedule output | Return immutable period records in Python and a rectangular table in Excel | Match C++ accrual boundaries, payment dates, fixing dates and year fractions |
| FpML loading | Return supported schedule terms and structured diagnostics | Preserve field paths, unsupported-term errors and calendar provenance |

Keep generated binding behaviour generic in XBind. Keep domain rules in
DateTime. Preserve current date-only return types, string tenors and explicit
handling of missing values. Include one end-to-end example that starts with a
calendar snapshot and ends with a resolved schedule in each target language.

## Continuous verification

### Phase 7. Run the checks that protect each release

Start these jobs with release 1 and extend their fixtures as capabilities land.

| Job | Required evidence |
| --- | --- |
| C++ and packaging | CMake x64 and x86, static and shared consumers, C++20 and 23, sanitizer run and [relocated consumer](../Testing/CMake/verify_integration.py) |
| Bazel | C++ and consumer targets, Windows manifest and symlink runfiles, FpML fixture lookup from outside the source directory |
| Day counts | Compare both overloads for 27 applicable conventions over every day of 2024–2027 with offsets −4, 0 and +4. Expect 118,341 agreements. Test ICMA separately with valid and invalid context. |
| Independent reference checks | Retain the Strata fixtures. Pin equal-date 30E+/360 on the 31st at 1/360 and reversed 1/2 and 1/4 at their signed results. Agreement between overloads alone cannot detect a shared bug. |
| Python | Run the full binding suite against the built module and installed wheel. Include subclass, serialization, registry, aliasing and fresh-process tests. |
| Excel | Run `Testing/Excel/check_dt_excel.py` against the generated XLL. Use matching x86 and x64 hosts. Check mixed ranges, diagnostics, handles and return values. Keep a separate real-Excel smoke test. |
| Java | Compile and run `Testing/Java/DateTimeJavaCheck.java` against the artifact from the same job. Keep the independent day counts, combined calendars, BUS/252 equality, exception mapping and callback tests. |
| XBind | Run pytest, strict mypy, Ruff, golden comparisons and compiled fixtures. Run Java with JDK 21 or later on a suitable runner and report skips by platform. |
| FpML and consumers | Verify BUS/252 with and without business centres, FRN month-end preservation, SFE, TBILL calendar requirements and unsupported rules. Run Market and Instruments with pinned revisions. |

The Excel and Java checks are present in the working tree. Include both sources
in the release and keep compiled class files out of Git. Let CI supply the
XBind mock-host location rather than assume a sibling checkout. Verify
that each job fails when its required artifact is missing.

Capture the exact inputs and first failing case in CI. Convert one-off review
probes into permanent tests before closing their issues. Refresh the
[Python plan](python-bindings-plan.md) and convention documentation when each
contract changes.

### Phase 8. Measure before optimizing

Create a small optional benchmark target with fixed datasets and a recorded
compiler, machine and build configuration. Start with ISO and Excel parsing,
positive and negative business-day shifts, registry lookups under contention,
event searches, long schedules with resets and Python scalar versus bulk calls.
Measure event sequences of 10, 1,000 and 100,000 dates.

Report median time, tail latency where relevant, allocations and workload size.
Use the [previous performance review](../code_review_2026-12-01.md) to select
workloads. Establish variance on a stable runner before choosing thresholds.
Require equivalent outputs and a repeatable improvement before adopting a
parser rewrite, caching, vectorization or a different container.

## First implementation sequence

| Change | Scope | Ready to merge when |
| --- | --- | --- |
| 1 | DateTime checked shifts and invalid-date policy | Previously silent failures have regression tests on both architectures |
| 2 | XBind writable containers and subclass state | Two references retain both periods and a slotted script object survives serialization |
| 3 | DateTime equality, calendar reconstruction and ABI decision | Equality, hashing, legacy serialization and mixed-version tests pass |
| 4 | Build discovery, package checks and downstream pins | A clean consumer uses the intended versions without local overrides |
| 5 | Explicit date searches | Exact-reference semantics remain unchanged and the search table passes |
| 6 | Registry and event resolver | Numeric and text queries agree under pinned data and concurrent updates |

Develop holiday datasets and schedule bindings alongside changes 5 and 6 once
their interfaces are stable. Keep each change independently reviewable and
record its test results, compatibility impact and rollback procedure.
