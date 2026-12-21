# DateTime tenor design comparison

For supported inputs and current API examples, see the [tenor reference](tenors.md).

## Implementation status

The [public header](../include/tenor/market_tenor.h) and [usage examples](../README.md#market-tenors)
describe the implemented interface. The design and roadmap below record
the broader proposal. The current API uses typed operations for each category
instead of a generic context. For floating months callers supply the year.
E means the last calendar day and B always means day 1. Adjust these dates
separately if the instrument requires it. Meeting lookup accepts a supplied
decision schedule. Automatic vendor cutoffs, effective-date data and product
expiry rules are outside the parser.

### File layout

Include the header for the type you use. Public declarations live in
[include/tenor](../include/tenor/) and implementations in
[src/tenor](../src/tenor/). For example, use `#include "tenor/named_month.h"`
for calendar boundaries and `#include "tenor/market_tenor.h"` for mixed
strings. Include `tenor/tenor.h` for durations, frequency and unit enums.
The legacy forwarding headers have been removed.

Each class or struct has its own header. Each enum is public inside its owner.

| Owner | Nested enums |
| --- | --- |
| `tenor` | `tenor_unit_enum` |
| `market_tenor` | `market_tenor_kind` |
| `named_month` | `month_qualifier` |
| `settlement_tenor` | `settlement_code` |

For example, use `datetime::tenor::tenor_unit_enum::MONTH`. Namespace aliases
preserve the previous enum names. Rebuild native clients
because the nested types change C++ symbol names. XBind sees the same nested
enums; `bindings/xbind.toml` hides them, so no binding exposes the tenor units
or the market tenor kinds.
The shared bank identifiers remain private in
[policy_banks.h](../src/tenor/policy_banks.h).

## Proposed DateTime design

Reserve `datetime::tenor` for signed durations. Its only fields remain
`n_` and `unit_`. Keep the existing numeric values and reserve the retired
values 5–10 so old serialized market codes cannot acquire a new meaning.

```cpp
class tenor
{
public:
    enum class DATETIME_EXPOSE tenor_unit_enum : int
    {
        INVALID      = -1,
        DAY          = 0,
        BUSINESS_DAY = 1,
        WEEK         = 2,
        MONTH        = 3,
        YEAR         = 4
    };
};
```

`INVALID` denotes the empty value. A zero duration such as `0M` is valid.
Business days remain durations whose resolution requires a calendar.

### Separate market types

| Type | Stored data | Examples |
| --- | --- | --- |
| `tenor` | Signed count and duration unit | `3M`, `-2B` |
| `settlement_tenor` | `code_` from a dedicated settlement enum | `ON`, `TN`, `SN`, `SPOT` |
| `imm_tenor` | Signed `months_` | `-1IM`, `0IM`, `2IM` |
| `futures_contract` | Validated `year_` and `month_` | `H27`, `Z27`, `DEC27` |
| `named_month` | `month_`, `qualifier_` | `BOCT`, `EOCT` |
| `policy_meeting` | `bank_` and nonzero signed `count_` | `1ECB`, `-1ECB` |

### Named month grammar

| Form | Example | Parsed type | Year |
| --- | --- | --- | --- |
| `BMMM` or `EMMM` | `BOCT`, `EOCT` | `named_month`, beginning or end | Floating |
| `BMMMYY` or `EMMMYY` | `BOCT27`, `EOCT27` | `date` via `date::start_fwd` | 2027 |
| `MMMYY` | `OCT27` | `futures_contract`, equivalent to `V27` | 2027 |

Apply this grammar to all twelve English month abbreviations. Interpret
two-digit years as 2000–2099. A named month requires a B or E prefix.
Reject bare month abbreviations such as `OCT`.

```cpp
struct named_month
{
    enum class month_qualifier : int
    {
        BEGINNING = 1,
        END       = 2
    };

    std::chrono::month month_;
    month_qualifier    qualifier_;
};
```

Use the month and qualifier for equality and hashing. The caller supplies
the year to `boundary(year)`. Parse fixed labels with `date::start_fwd` or
`date::from_string`. The market tenor parser rejects them.
`BEGINNING` always selects calendar day 1, including weekends and holidays.
Any requested business-day adjustment is a separate operation. For example,
`BOCT27` selects 1 October 2027 and `BMAY27` selects Saturday 1 May 2027.
The enum value for `END` is a tag, not a day of the month.

Use these types directly when the instrument knows the required input.
Use `market_tenor` only for mixed input such as an Excel cell or a quote feed.
It wraps exactly one of the six types. Keep the existing duration constructor,
formatting, hashing and equality. There is no frequency enum and the parser
accepts no frequency names: write a frequency as a tenor, such as `3M` or
`tenor(3, tenor_unit_enum::MONTH)`. Reject market labels and names such as
`QUARTERLY` in both `tenor(string)` and `tenor::from_string`.

**Migration impact.** Removing the six market enumerators breaks callers
that name them. Existing strings like `tenor("H27")` still compile but will
fail at runtime. Move `contract_year()` and `contract_month()` to
`futures_contract`. Decode persisted legacy values in an import adapter
before constructing the new types. Rebuild affected bindings and consumers.

### Public interface

The following C++20 sketch shows the proposed API in namespace `datetime`.
The context types represent caller-supplied conventions and schedules.

```cpp
struct settlement_interval
{
    date start_date_;
    date end_date_;
};

class market_tenor
{
public:
    enum class market_tenor_kind : int
    {
        DURATION, SETTLEMENT, IMM, FUTURE, NAMED_MONTH, POLICY_MEETING
    };

    DATETIME_API static market_tenor from_string(std::string_view text);
    DATETIME_API market_tenor_kind kind() const noexcept;
    DATETIME_API std::string to_string() const;
    DATETIME_API std::optional<tenor> as_duration() const;
};

DATETIME_API date resolve_date(
    const market_tenor& value, const date& reference, const date_context& context);

DATETIME_API settlement_interval resolve_fx_interval(
    const market_tenor& value, const date& trade_date, const fx_context& context);
```

Use private storage of type `std::variant<tenor, settlement_tenor, imm_tenor,
futures_contract, named_month, policy_meeting>`. Derive the kind from the
active alternative. Reject empty durations in the wrapper. Expose validated
factories and typed accessors without exposing the variant to bindings.

| Input | Stored value | Required resolution inputs |
| --- | --- | --- |
| `3M`, `2B` | Existing duration | Explicit anchor, business calendar for B, optional roll and adjustment |
| `ON`, `TN`, `SN`, `SPOT` | Settlement code | Trade date, pair calendars and spot convention |
| `1IM` | Signed IMM offset | Month shift followed by the selected IMM convention |
| `H27` | Futures contract, March 2027 | Product rule and requested date such as expiry or delivery |
| `BOCT`, `EOCT` | Qualified month | Supply the year and use the first or last calendar day |
| `DEC27`, `Z27` | Futures contract, December 2027 | Product rule and requested date such as expiry or delivery |
| `1ECB`, `-1ECB`, `3CB[2]` | Stable bank ID and signed nonzero count | Versioned policy schedule and requested event field |

### Parsing and identity

1. Recognize complete settlement, IMM, futures, bank and month tokens before delegating durations to
   `tenor::from_string`. Match the full qualified month before considering
   unqualified futures codes. Never strip B or E before classification.
2. Reject unknown banks, zero meeting counts, overflow and trailing text.
   Never infer a missing year during parsing or interpret a malformed market
   label as a duration.
3. Use canonical fields for equality and hashing. For example, `3CB[2]` and
   `3ECB` share a key, as do `DEC27` and `Z27`. Store the
   original vendor spelling on the quote for exact export. Exclude it from
   the canonical key.

### How callers use it

```cpp
auto next = market_tenor::from_string("1ECB");
auto decision = resolve_date(next, date(2027, 1, 1), ecb_context);
// 4 February 2027 with the policy schedule below

auto sn = market_tenor::from_string("SN");
auto interval = resolve_fx_interval(sn, trade_date, eur_usd_context);

auto contract = market_tenor::from_string("H27");
auto expiry = resolve_date(contract, trade_date, futures_expiry_context);
```

### Resolution rules and failure cases

- Use the supplied reference as the anchor for ordinary offsets. In FX,
  calculate spot from trade date first for spot-starting tenors. Apply the
  offset once, then the configured roll and business-day adjustment.
- Return a single date for SPOT. Require the interval API for ON, TN and SN.
  Reject SPOT as a standalone interval. Avoid implicit selection of either
  leg when a caller requests a single date.
- For a meeting, select the decision strictly before or after the reference
  according to the sign, then retrieve the requested field from that meeting.
  With 4 February 2027 as reference, `1ECB` selects 18 March. With 18 March
  as reference, `-1ECB` selects 4 February. Never extrapolate missing events.
- For a futures contract, preserve the year even if the reference date is later.
  For a floating month, apply the supplied cutoff rule. Reject unresolved
  Bloomberg conventions, missing schedules and unsupported date kinds with
  an error identifying the label and missing input.
- Keep duration arithmetic in `date + tenor`. Do not add `date + market_tenor` because
  it cannot supply product conventions. Only `as_duration()` results may
  enter ordinary period arithmetic. Schedule generation must still check
  that the duration is a valid positive recurrence.

## Step-by-step implementation plan

**First milestone** — callers can parse, classify and round-trip market labels
without needing a calendar. Keep the duration API and migrate market callers explicitly.
Each step below is a separately reviewable change with its own tests.

| Step | Deliverable | Depends on |
| --- | --- | --- |
| 1 | Compatibility tests and notation table | Existing implementation |
| 2 | Typed market tenor and parser | 1 |
| 3 | Explicit resolution inputs and errors | 2 |
| 4 | ECB meeting dates | 3 and a supplied schedule |
| 5 | FX settlement and named months | 3, plus verified rules for vendor-specific dates |
| 6 | IMM and futures dates | 3 and product rules |
| 7 | Bindings and release checks | 2 for parsing, 4–6 for each corresponding resolver |

Steps 4–6 are independent. Start collecting Bloomberg examples during step 1.
Missing vendor data only blocks the specific mapping or date rule it affects.

### Step 1 — Record existing behaviour and agree on notation

- Review [tenor.h](../include/tenor/tenor.h), [tenor.cpp](../src/tenor/tenor.cpp),
  [date.cpp](../src/date.cpp) and [TestTenor.cpp](../Testing/Cxx/TestTenor.cpp).
  Reuse existing cases and fill gaps for aliases, malformed inputs, hashing,
  overflow, negative offsets and month-end arithmetic.
- Record the expected kind, canonical string and permitted operations for each
  input in the table above. Identify which spellings are DateTime proposals.
- Collect Bloomberg screen or field names, currency pair, valuation timestamp,
  label and displayed date for BOCT, EOCT, BOCT27, EOCT27 and ECB quotes. Include examples
  on both sides of a roll boundary.

**Done when** the baseline suite passes or pre-existing failures are recorded,
and each proposed behaviour has an example or an explicit open question.

### Step 2 — Split the types and migrate callers

1. Add the five dedicated market types and the mixed parser in
   `include/tenor/market_tenor.h` and `src/tenor/market_tenor.cpp`. Move market parsing,
   formatting and validation to the owning types. Test them in
   `Testing/Cxx/TestMarketTenor.cpp`. Check registration in CMake and Bazel.
2. Migrate market callers before narrowing the parser. Replace the IMM branch
   in `src/date.cpp` with an explicit month shift on `imm_tenor`. Give
   `src/schedule/schedule_extensions.cpp` a typed IMM offset path that retains
   the existing adjustment order. Keep regular schedule steps duration-only.
   Update binding conversions, README examples and IMM tests in the same change.
3. Restrict `include/tenor/tenor.h` and `src/tenor/tenor.cpp` to the six enum entries
   above. Remove market-only methods and reject retired raw tags. Keep
   duration tests in `Testing/Cxx/TestTenor.cpp` and add negative cases for
   every market family. Check bindings at this point as well as at release.

**Done when** every market label fails in the duration parser and round-trips
through the mixed parser, equivalent spellings hash equally, `M27` differs
from `27M`, and `DEC27` equals `Z27`. Reject `0ECB`, `H7`, `DEC2X`
and unknown banks. Verify the retained numeric values and search for references
to retired enumerators before merging.

### Step 3 — Define how a label becomes a date

- Implement the two entry points sketched above. Supply a reference date and
  only the context needed by the selected operation. Reuse existing calendar,
  roll and business-day logic for ordinary offsets.
- Separate invalid syntax from missing conventions, unsupported operations
  and absent schedule coverage. Include the input label in resolution errors.
- Test leap day, month end, holidays and an incompatible context. Verify that
  a policy meeting or futures contract cannot become a payment frequency.

**Done when** the same inputs reproduce the same result, and a missing rule
produces a specific error without silently choosing a calendar or date.

### Step 4 — Resolve ECB meetings first

- Implement the [signed meeting index](central-bank-tenors.md) against a
  caller-supplied, versioned schedule using the existing `calendar_dates`
  facilities. Use a small fixed fixture for tests. Avoid a live data dependency.
- Select by decision date before returning a requested effective date.
  Keep vendor aliases separate from the internal bank identifiers.

**Done when** the ECB table below passes, including a reference on a decision
day. Test a negative count, both schedule boundaries and a missing effective
date. Reject an unverified Bloomberg alias until its meaning is established.

### Step 5 — Resolve FX settlements and month labels

- Implement SPOT and ON/TN/SN first. Test T+1 and T+2 spot, a weekend and a
  holiday affecting only one side of the pair. Check both interval endpoints.
- Test named months with a supplied year and fixed dates through `date::start_fwd`.
  Cover leap years and December-to-January rollover.
- Enable each Bloomberg rule only after reproducing its sample quotes.
  Until then, allow canonical labels to round-trip and report missing rules
  when asked for a date.

**Done when** BOCT, EOCT, BOCT27 and EOCT27 remain distinct,
fixed labels retain their year across the cutoff, and each enabled rule has a matching expected-date fixture.

### Step 6 — Resolve IMM and futures contracts

- Use `tenor("1M")` for plain month arithmetic and `imm_tenor` for IMM intent. Test explicit IMM
  rolls separately for monthly and quarterly schedules and on an IMM date.
- Decode `H27` as March 2027 and `DEC27` as December 2027. Require the product and requested date kind before
  returning an expiry or delivery date. Use a documented contract example.

**Done when** the existing January 31 to February 28 example still passes,
and a contract month alone cannot silently produce an expiry.

### Step 7 — Expose and verify each completed capability

- Expose parsing first, then each verified resolver. Mirror C++ cases under
  `Testing/Python`, `Testing/Java` and `Testing/Excel` for supported bindings.
  Check canonical strings, dates and errors across languages.
- Before changing build or test behaviour, review the shared engineering
  guidance and confirm available commands with both setup scripts. At each
  registration change, run CMake and Bazel independently. Planned commands
  from the repository root are below.

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test
python3 Scripts/setup.py config.build.bindings.test
```

- If installation changes, verify the installed consumer with
  `Testing/CMake/verify_integration.py`. Record actual commands, failures and
  unavailable toolchains. Keep external integration and legacy Python results
  separate from the standalone suite.

**Done when** each exposed capability has passing coverage on the supported
targets tested, documentation lists the enabled conventions, and any untested
platform or unresolved vendor mapping is explicitly identified.

## Design choices

| Library | Design | Lesson for DateTime |
| --- | --- | --- |
| [DateTime](../include/tenor/tenor.h) | Before migration a single value represents intervals and market labels. | Restrict tenor to durations and route mixed input through market_tenor. |
| [Strata Tenor](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/Tenor.html) and [MarketTenor](https://strata.opengamma.io/apidocs/com/opengamma/strata/basics/date/MarketTenor.html) | A period describes length. A market tenor can override the conventional spot lag. | Resolve settlement labels to a start and an end date. |
| [QuantLib Period](https://github.com/lballabio/QuantLib/blob/master/ql/time/period.cpp) | Integer and unit with compatible arithmetic, normalization and range-based comparison. Ambiguous comparisons can throw. | Convert compatible units exactly and represent ambiguous ordering explicitly. |
| [GS Quant RelativeDate](https://github.com/goldmansachs/gs-quant/blob/master/gs_quant/datetime/relative_date.py) | Evaluates a sequence of date rules from a base date. | Give compound expressions such as `1M-2B` a separate evaluator that preserves operation order. |
| [Rateslib Tenor](https://rateslib.com/py/en/latest/api/rateslib.scheduling.Tenor.html) | The development API combines frequency with an optional adjuster, calendar and end-of-month rule. | Offer a reusable adjustment object while keeping calendar ownership outside the basic value. |

## Comparison and equality

The current [header](../include/tenor/tenor.h) documents that `compare()` compares
numeric components only. Equality and hashing use both the component and unit.
The distinction matters when sorting curve tenors or using them as map keys.

| Inputs | Current numeric comparison | Proposed duration comparison |
| --- | ---: | --- |
| `1Y`, `6M` | -5 | Greater |
| `12M`, `1Y` | 11 | Equivalent |
| `7D`, `1W` | 6 | Equivalent |
| `1M`, `30D` | -29 | Unordered without a start date |
| `ON`, `TN` | 0 | Outside the duration domain |

Preserve structural equality so `12M` and `1Y` remain distinct keys. Add
`normalized()`, `equivalent()` and `compare_duration()` with C++20
`std::partial_ordering`. For chronological sorting, resolve each maturity
against the same reference date and conventions before sorting.

The [conversion implementation](../src/tenor/tenor.cpp) estimates `12M` as 360 days
and `1Y` as 365. Use one annual basis for estimates and keep estimates separate
from exact conversion. Business-day conversion requires a start date and a
calendar for an exact result.

## Market date resolution

With a Monday trade date, T+2 spot and no holidays, ON spans Monday to Tuesday,
TN spans Tuesday to Wednesday and SN spans Wednesday to Thursday. Returning
both dates preserves the different starts. Pass the spot lag and calendar to
the resolver.

Before migration the [tenor tests](../Testing/Cxx/TestTenor.cpp) establish that adding `1IM`
to 31 January 2027 produces 28 February 2027. Preserve that month shift and
provide a separate IMM resolver specifying monthly or quarterly dates and
whether the reference date itself is eligible.

The futures label `H27` identifies March 2027. Its former encoded value `202703`
is unsuitable for interval arithmetic. Use the contract year and month
accessors and apply product rules separately to determine expiry.

## Bloomberg FX month labels and futures

Preserve the original labels when importing a quote. Parse the month first and
resolve a date only when the instrument conventions are available.

| Input | Parsed meaning | Date resolution | Parser status |
| --- | --- | --- | --- |
| `BOCT`, `EOCT` | Beginning or end of October | Resolve the year, then use day 1 for B or the end rule for E. | Supported |
| `BOCT27`, `EOCT27` | Beginning or end of October 2027 | Use 1 or 31 October. | Supported by `date::start_fwd` |
| `DEC27` | December 2027 futures contract month, equivalent to `Z27` | Apply the product expiry or delivery rule. | Supported |
| `H27` | March 2027 futures contract | Apply the product's expiry, last-trading-day or delivery rule according to the date requested. | Supported as a contract month |

[BidFX's FX feed specification](https://docs.bidfx.com/api-historical-price-data/branch-feed.html)
lists `BOCT` alongside `ESEP` and `EDEC`. This supports preserving a distinct
label. It does not establish Bloomberg's calendar, cutoff or date definition.
Confirm those against a Bloomberg example with currency pair, valuation date,
instrument and displayed value or expiry date. Until then, return an unresolved
label when the required convention is missing.

### Parsing and acceptance checks

- Match English month abbreviations case-insensitively and emit uppercase.
  Match the entire token. Reject bare month names such as `OCT` and `DEC`.
- For `MMMYY`, use 2000–2099 consistently with the existing futures parser.
  Parse all twelve `MMMYY` forms as `futures_contract`. Test equality and
  identical hashes against each short code. Use short codes for canonical
  output, so `DEC27` becomes `Z27` and `MAR27` becomes `H27`.
- Keep the year absent for `BOCT` and `EOCT` at parse time. For a next-occurrence
  rule, test immediately before and after the October cutoff and specify how
  the cutoff itself is treated. Test holidays in both currency calendars.
- Round-trip `boct` and `eoct`. Parse `boct27` and `eoct27` as dates and reject
  them as market tenors. Verify that
  `OCT27` equals `V27`. Reject `BOCT2`, `EOCT2027` and `BEOCT27`. Also reject `OCT2`, `DEC2X` and `H7`. Preserve the existing distinction between
  `M27` (June 2027 futures) and `27M` (a duration of 27 months).

## Bloomberg FX and ECB dates

The [central bank proposal](central-bank-tenors.md) uses `1ECB` for the first
policy decision strictly after the reference date. This is proposed DateTime
syntax. I could not verify Bloomberg FX's exact spelling, numbering or roll
cutoff from public sources. Keep the original Bloomberg label on import and
leave it unresolved until the field mapping is confirmed.

| Reference date | Proposed DateTime label | ECB policy decision |
| --- | --- | --- |
| 1 January 2027 | `1ECB` | 4 February 2027 |
| 1 January 2027 | `2ECB` | 18 March 2027 |
| 4 February 2027 | `1ECB` | 18 March 2027 |

Use the [ECB meeting schedule](https://www.ecb.europa.eu/press/calendars/mgcgc/html/index.en.html)
for policy decisions. The [reserve maintenance calendar](https://www.ecb.europa.eu/press/pr/date/2026/html/ecb.pr260630~9f54a0a4fb.en.html)
is a separate series. An FX value date or option expiry also needs its own
product convention. Store the date kind alongside the event index.

To validate the mapping, capture the Bloomberg function, currency pair,
valuation timestamp, exact tenor text and displayed date. Compare quotes
before and after a decision to identify when the first label rolls forward.

### Which ECB notation do Strata and GS Quant use?

Neither API below uses `ECB1` or `1ECB` as its standard meeting selector.

- [Strata MarketTenor.parse](https://github.com/OpenGamma/Strata/blob/main/modules/basics/src/main/java/com/opengamma/strata/basics/date/MarketTenor.java#L147-L167)
  accepts ON, TN, SN, SW and ordinary tenors. It has no ECB meeting syntax.
- [GS Quant policy_rate_expectation](https://github.com/goldmansachs/gs-quant/blob/master/gs_quant/timeseries/measures_rates.py#L2910-L2962)
  accepts an explicit meeting date or an integer through `meeting_date`.
  The asset supplies the market context. Zero selects the last meeting,
  one the next and two the following meeting.

Follow GS Quant's positive meeting numbers for DateTime's proposed `1ECB`
and `2ECB`. Keep the existing decision-day rule explicit. Avoid mapping
GS Quant's zero directly to `calendar_dates.relative_date(reference, 0)`,
which selects the reference event itself and requires it to be listed.

## Related duration and scheduling improvements

1. Test the comparison table, normalization, hashing and consistent estimates.
2. Add checked arithmetic within compatible unit families, such as years and
   months or weeks and days. Reject incompatible sums in the basic type.
3. Add ordered relative-date expressions when needed. Use the existing
   [explicit event calendar](central-bank-tenors.md) for meeting dates.

These related improvements remain proposals.

## Implementation verification

On macOS the full CMake run passed 245 tests and the relocated install
consumer passed. Both Bazel targets passed. The separate binding build
disabled FpML and passed 218 C++ tests plus Python (211 pytest cases) and
Java. Excel sources were generated. The mock host requires Windows.

These are the successful build and verification commands for this machine.

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup.py config.build.test --compiler=clang --build-dir=build_ninja_clang++ --cxx -- -DDATETIME_ENABLE_CXX_TESTS=ON -DDATETIME_ENABLE_BINDINGS=OFF
python3 Testing/CMake/verify_integration.py --build-dir build_ninja_clang++
python3 Scripts/setup_bazel.py build.test
export JAVA_HOME=/opt/homebrew/opt/openjdk@21/libexec/openjdk.jdk/Contents/Home
export PATH="$JAVA_HOME/bin:$PATH"
CCACHE_DIR=$PWD/build_ninja_market/ccache .venv/bin/python3 Scripts/setup.py config.build.bindings.test --compiler=clang --build-dir=build_ninja_market --cxx --python --java --excel -- -DDATETIME_ENABLE_FPML=OFF -DPython3_EXECUTABLE=$PWD/.venv/bin/python3 -DPython3_INCLUDE_DIR=/Library/Frameworks/Python.framework/Versions/3.12/include/python3.12 -DPython3_LIBRARY=/Library/Frameworks/Python.framework/Versions/3.12/lib/libpython3.12.dylib
.venv/bin/ruff check Testing/Python/test_market_tenor.py Testing/Python/test_conventions.py Testing/Python/test_python_behaviour.py Testing/Excel/check_dt_excel.py
clang-format --dry-run --Werror include/tenor/market_tenor.h src/tenor/market_tenor.cpp Testing/Cxx/TestMarketTenor.cpp
git diff --check
```

Earlier runs encountered a blocked libxml2 download, an unwritable Bazel
cache, a compiler cache permission error, missing Python development
detection and a cached build with C++ tests disabled. The successful runs
used the populated Clang build, approved Bazel cache access, a workspace
compiler cache and explicit Python and Java paths. A compilation error in
the tenor overflow helper and six Python migration failures were fixed
before rerunning the suites.

### Nested enum verification

The first binding run after nesting the enums reported four Python failures.
XBind had dropped the three module-level enum exports. Exposing the
same definitions at namespace scope during binding discovery restored them.
The binding suite then passed, including 211 Python cases and the Java check.
The bindings later stopped exposing those enums, and the namespace-scope view
(`#ifndef __XSIGMA_WRAP__` in `tenor.h` and `market_tenor.h`) was removed.
The native build verifies alias identity with compile-time assertions. All
eight remaining tenor headers also passed separate
Clang syntax checks using the CMake compilation database.
