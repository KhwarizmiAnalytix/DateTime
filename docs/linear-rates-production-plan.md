# Production implementation plan for convention based rates instruments

Status: implementation plan. Production release requires the gates below;
the proposed APIs are not implemented by this documentation change.

The objective is one reusable path:

```text
swap(start, end, EUR3M)
  -> select and capture the corresponding convention
  -> resolve dates and economics into a simple priceable
  -> price with supplied curves or calibrate curves against supplied quotes
```

Construction and resolution require reference data, not an already calibrated
curve. Market quotes remain separate from convention defaults. FpML imports
enter the same instrument model and use the same resolver and pricers.

This plan fixes the implementation choices in the
[architecture design](instrument-market-data-design.md) and sequences the
[FpML product coverage](fpml-linear-rates-plan.md). Where earlier sketches
differ, this plan governs construction, resolution and calibration.

## 1 Selected patterns from each library

“Selected” means best suited to these three objectives: reproducible defaults,
simple resolved priceables and reuse during curve calibration.

| Source | Adopt | Adaptation for this project |
| --- | --- | --- |
| GS Quant [instrument construction](https://developer.gs.com/docs/gsquant/pricing-and-risk/instruments/) | A short constructor with optional economic overrides and convention defaults | Local, versioned convention lookup; no network resolution or hidden repricing on property access |
| GS Quant [pricing context](https://developer.gs.com/docs/gsquant/pricing-and-risk/pricing-context/) | Explicit pricing date, market as-of, measures and scenario dimensions | An immutable request passed as an argument; no mutable global context |
| Strata [swap conventions](https://strata.opengamma.io/apidocs/com/opengamma/strata/product/swap/type/FixedIborSwapConvention.html) | Compose fixed and floating leg conventions, with explicit-start/end and trade-date construction paths | Select by canonical index and product family; preserve the difference between contractual start dates and spot-date construction |
| Strata [product model](https://strata.opengamma.io/product_model/) | Product/trade separation and resolved forms | Typed instrument terms above immutable, compact priceables |
| Strata [curve nodes](https://strata.opengamma.io/apidocs/com/opengamma/strata/market/curve/node/FixedIborSwapCurveNode.html) | An instrument/template plus a quote identifier describes a calibration node | Bind a quote or evaluate a model quote using the same resolved priceable |
| Strata [curve calibrator](https://strata.opengamma.io/apidocs/com/opengamma/strata/pricer/curve/RatesCurveCalibrator.html) | Reprice reference instruments against trial curve groups and validate residuals | Separate calibration orchestration from Instrument and MarketData; publish only successful builds |
| PRETORIAN `Library/Instrument/common/priceable.h` and `common/leg.h` | Collect dependencies and dates before pricing | Full-key observation requests and dense slots; one scalar pricing kernel for valuation and calibration |
| PRETORIAN `Library/Util/common/any_container_precomputed.h` | Supply precomputed numeric inputs to the hot path | Immutable typed arrays, checked layout identities and solver-local trial buffers |

Keep finite product and rate-computation dispatch through variants. External
curve/fixing providers use small abstract interfaces. Avoid a universal
instrument inheritance tree, compile-time expression templates and a general
formula interpreter in the initial delivery.

## 2 Construction and convention selection

### 2.1 Public experience

Proposed C++ API usage, with declarations omitted:

```cpp
using instrument::indices::EUR3M;

// Convenience overload captures the immutable bundled reference-data edition.
auto terms = instrument::swap(start, end, EUR3M);
auto priceable = instrument::resolve(terms);

// A market quote is supplied independently of the convention.
auto quoted = instrument::bind_quote(priceable, fixed_rate_quote);
auto pv = instrument::present_value(quoted, rates, request);
auto par = instrument::model_quote(priceable, rates, request);

// Production applications can select their reference-data edition explicitly.
auto factory = instrument::instrument_factory(reference_data);
auto same_kind = factory.swap(start, end, EUR3M);

// A calibration node reuses the resolved instrument.
auto node = calibration::node(priceable, swap_quote_id);
auto result = calibration::calibrate(curve_definition, nodes, quotes, known_curves);
```

The three-argument form constructs a unit-notional, pay-fixed/receive-floating
vanilla swap specification. These are documented convenience defaults, not a
representation of an executed transaction. Explicit notional, direction,
fixed rate, convention ID and leg overrides are available through options or
an immutable builder. A trade wrapper adds parties, trade identifiers and fees.

An absent fixed rate means an explicit quote parameter. It never means zero
or an automatically computed ATM rate. `model_quote` can determine the par
rate without binding that parameter; PV and cashflow amounts require it to be
bound. A confirmed FpML trade must have all mandatory economic terms and cannot
retain an unbound parameter. Implement equivalent quote parameters for deposit
rates, FRA rates and basis spreads only when their product phase is delivered.

### 2.2 Lookup and default precedence

The lookup chain is deterministic:

```text
EUR3M alias -> canonical EUR EURIBOR 3M index
  + FIXED_IBOR_SWAP product family
  + contractual effective date
  + optional convention/profile selector
  -> one convention ID and edition
  -> fixed-leg, floating-leg and index rules
```

`EUR3M` is a project convenience alias, not an FpML floating-rate-option code
and not sufficient to select a basis or cross-currency swap. Each product
family has an explicit selector. Never infer a 6M index from EUR alone when
the caller requested 3M. A catalog declares exactly one default per selector;
ambiguous or absent mappings fail instead of choosing an arbitrary entry.

Precedence is: explicit product/leg fields, explicit convention, selected
default convention, then documented structural defaults. Detect incompatible
currency/index or mutually exclusive terms. Distinguish an absent field from
an explicit zero spread, zero lag, `NONE` adjustment or false flag. Preserve
field provenance so a caller can inspect which convention supplied each value.

Capture an immutable catalog handle when constructing the instrument. The
three-argument overload uses a bundled edition identified by version and
digest; factories use an explicitly supplied edition. No runtime reload can
change an existing instrument. Every convention entry includes its selection
dates, index, both leg frequencies/day counts, adjustment rules, calendar IDs,
fixing/payment offsets, stubs, rolls and compounding method where applicable.

`start` and `end` in the short constructor are unadjusted contractual effective
and termination dates. Do not add a spot lag to them. A separate
`swap_from_trade_date(trade_date, tenor, index)` applies the convention's spot
lag. FpML date types retain their adjusted/unadjusted distinction and must not
be adjusted a second time.

Before publishing defaults, generate the chosen convention's exact fields from
Strata `v2.12.78` and reconcile any intended market-profile differences. The
earlier EUR 30E/360 table is a candidate, not an instruction to overwrite a
selected convention. A local Strata source inspection showed a 30U/360 EUR
fixed-leg definition, but that checkout is not tagged `v2.12.78`; the pinned
generator must settle the released profile. Keep alternative definitions under
distinct convention IDs. Calendar coverage and publication rules require
versioned data too; synthetic fixture calendars cannot ship as market defaults.

## 3 One resolver producing simple priceables

The resolver consumes captured conventions, explicit instrument terms and
calendars. It produces schedules, day-count fractions, notional/rate steps,
payment groups, observations and principal events. It does no curve lookup,
quote fetch, numerical calibration or market-relative rate selection.

The output is an immutable `priceable` with a finite operation set and typed
arrays. A vanilla `priceable_swap` contains fixed payment dates and accrual
weights, floating observations and payment groups, currency, direction,
notional schedule, optional quote binding and provenance. Keep fixing dates,
index effective/maturity dates and payment dates distinct. Grouped/compounded
coupons retain their period hierarchy; they cannot all become independent
single-fixing coupons.

```text
instrument terms + captured reference data
  -> resolved schedules and observations
  -> priceable + semantic input requirements

priceable + provider + calculation request
  -> prepare inputs -> evaluate cashflows, PV or model quote
```

Keep trade metadata and XML locations in a wrapper; the numeric priceable may
be shared across equivalent trades. Include terms and reference-data digests
in identity. DateTime remains the date engine with its existing API and
`datetime` namespace. `resolve(trade)` resolves its embedded instrument using
the same functions and preserves trade-level payments and perspective.

For a plain unit-notional pay-fixed swap, with no fees, caps, fixed-rate
compounding or other dependence on the fixed quote:

```text
A = sum(fixed_accrual_fraction_j * discount_factor(payment_j))
B = PV of the floating leg per unit notional
PV(K) = N * (B - K * A)
par_rate = B / A
calibration_residual = par_rate - observed_fixed_rate
```

This factorization is an optimization for verified affine cases. General
priceables evaluate their retained operations; nonlinear quote dependence
requires a product-specific model-quote solver or an explicit unsupported
measure error. Check zero/ill-conditioned denominators and missing quote
bindings. Binding a quote must not regenerate schedules.

Do not discard small principals, spreads, fees, compounding, rounding or
contractual discounting while simplifying. Record whether rate inputs are
published or projected. Missing historical fixings are errors under the default
publication policy, not permission to substitute a forward rate.

## 4 FpML and explicit terms use the same model

FpML-friendly means typed fields and conventions align with the supported
FpML terms; it does not require XML inside every product. Both entry paths
converge before resolution:

```text
short constructor + convention -> instrument terms --+
                                                  +-> resolver -> priceable
FpML validation + supported field mapping ----------+
```

| Internal term | FpML correspondence | Construction responsibility |
| --- | --- | --- |
| Effective/termination date terms | `calculationPeriodDates` | Constructor dates or explicit imported date structures |
| Currency and notional schedule | `notionalSchedule` | Unit-notional convenience default or explicit trade amounts/steps |
| Canonical floating index and tenor | `floatingRateIndex`, `indexTenor` | EUR3M alias resolves to the registry's FRO code plus a separate 3M tenor |
| Fixed quote/rate schedule | `fixedRateSchedule` | Quote parameter for an unquoted specification; mandatory agreed terms for a confirmed fixed leg |
| Accrual frequency, roll, stub and adjustment | `calculationPeriodFrequency`, `rollConvention` and date-adjustment/stub terms | Selected convention supplies defaults; imported fields remain explicit |
| Payment frequency and offsets | `paymentDates` | Convention defaults or explicit payment terms |
| Reset/fixing rules | `resetDates` | Index and convention defaults or explicit reset/fixing terms |
| Accrual basis | `dayCountFraction` | Selected leg convention or explicit imported basis |
| Rate transformation | `spreadSchedule`, `floatingRateMultiplierSchedule`, `compoundingMethod` | Explicit economic values with documented default provenance |

Require an explicit perspective for FpML parties. Explicit confirmation terms
win over convenience defaults. Importing a fully specified unusual leg must
not require it to match a standard convention. Use convention data only for
fields whose omission permits a default or whose meaning is implied by the
declared FRO. Retain original IDs and each value's source.

The adapter is `Instrument::Fpml`, using `DateTime::Fpml` validation and date
mapping. Keep `document::read_swap_legs()` unchanged. Start with the bounded
two-tree adapter already described in the architecture; share the original
immutable bytes, validate stream association and enforce aggregate resource
limits. Never expose private XML pointers as public instrument state.

Maintain a product/element support manifest with statuses for parsed, mapped,
resolved, cashflow-verified, priceable and calibratable. Required economic
terms that are unsupported cause a path-specific error. Schema validity,
implemented business-rule validity and complete certification are separate.
No partially mapped trade can enter a calibration run as a valid node.

## 5 MarketData and curve calibration contracts

### 5.1 Inputs and boundaries

`Instrument::Instrument` owns conventions, construction, resolution, priceables
and calculation contracts. `MarketData::MarketData` owns typed quotes, fixing
histories, immutable snapshots, curve evaluation, bindings and prepared inputs.
An optional `MarketData::Calibration` target consumes both and a numerical
solver adapter. It lives in the MarketData repository, outside its core target,
and is delivered and tested as part of the acceptance path. An external engine
may supply another calibration implementation through the same contracts.

Core dependencies remain `MarketData -> Instrument -> DateTime`; the optional
calibration target depends on both upper projects. No curve bootstrap or
optimizer enters DateTime or the MarketData core target.
Prototype calibration tests may use a local solver adapter; release builds
require its selected implementation, version and license in the dependency
manifest. GS services and the Strata JVM are not runtime dependencies.

Curve roles are explicit: EUR discounting and EURIBOR 3M projection are
different bindings. A single curve may serve several roles only when configured.
Trial providers expose the same lookup interface as valuation providers.
Their mutable numeric buffers are solver-local; immutable market snapshots
and completed priceables are never mutated by an iteration.

### 5.2 Calibration nodes

Each node contains a resolved priceable, quote ID and unit, calibration measure,
pillar-date rule, curve roles, label, scaling and tolerance profile. Select
pillars using the latest relevant model dependency when necessary, rather than
blindly taking the contractual termination date. Check duplicate pillars,
expired instruments, missing quotes, contradictory roles and the number and
rank of constraints before solving.

Resolve all instruments once before the solver starts. Every trial provider
reuses those observations, input layouts and the same evaluation kernels as
valuation. The observed quote remains fixed throughout solving:

```text
r_i(theta) = model_quote(priceable_i, trial_curves(theta)) - market_quote_i
```

A PV residual is permitted when the node explicitly binds the observed quote
and scales the amount into a documented residual unit. Never reset the coupon
to the trial par rate: that makes each trial trade trivially at par.
Exclude unsupported measures and nonlinear quote forms before iteration.

### 5.3 Solver and publication policy

The first calibration slice takes a known EUR discount curve and fits a
EURIBOR 3M projection curve to a swap strip. The next slice calibrates an EUR
overnight discount curve from deposits/OIS and uses it as a known curve for
the projection calibration. Coupled groups follow when basis products arrive.

Parameterize initial curves with log discount factors, anchored to one at
the base date, and explicitly selected log-linear interpolation. Positive
discount factors may exceed one; do not impose monotonicity as a proxy for
validity in negative-rate markets. Reject extrapolation unless a node's
definition explicitly supplies a tested policy and coverage.

Use a safeguarded bracketed scalar root method for verified triangular
bootstrap problems. Use a damped Newton method with checked linear solves
and line search for coupled square systems. Finite-difference Jacobians are
acceptable initially when step sizing and conditioning diagnostics are tested;
analytic derivatives are a later optimization. Do not silently switch an
under/overdetermined system to least squares or regularization.

Require bounded iterations/evaluations, cancellation, finite residuals, valid
curve domains and a configured maximum condition estimate. Failure returns
the offending node and solver diagnostics without publishing a replacement
snapshot. Stagnation or a tiny parameter step is not success when quote
residuals remain too large.

After solving, reprice every node through a freshly constructed normal
valuation provider, independently of solver trial caches. Each must meet its
unit-specific absolute/relative quote tolerance and a monetary reconciliation
budget. An initial clean synthetic rate-fixture target is `1e-10` in decimal
rate units; operational profiles also account for source quote precision and
conditioning. Futures use price-point/tick-based criteria instead of rate units.

Publish curves, bindings and a report atomically only after reconciliation.
The report includes quote/reference-data digests, timestamps, model versions,
parameter/pillar labels, residual units/values, tolerances, convergence status
and coverage. Store calibration Jacobians when generated. A later market-quote
risk measure uses their defined orientation and units; parameter risk must not
be labeled as market-quote PV01.

## 6 Production contracts

| Area | Required behavior |
| --- | --- |
| Determinism | Identical terms, convention/calendar edition, snapshot and request yield the same schedules and outputs within the documented floating-point contract |
| Ownership | Immutable published terms, priceables and snapshots; explicit owning buffers and bounded-lifetime views |
| Thread safety | Shared reference data and priceables support concurrent reads; request caches and solver buffers are isolated |
| Errors | Stable typed error codes plus readable context for missing conventions, missing quotes/fixings, unsupported features, domain failures and nonconvergence; preserve DateTime's exception contracts |
| Numeric behavior | IEEE double baseline, finite-input checks, formula-specific domain guards, stable summation/products where verified and exact contractual rounding rules |
| Units | Decimal rates internally; explicit quote conversions, currencies, FX direction, notional, futures scaling and settlement rounding |
| Time | Distinct contractual dates, pricing date and data as-of timestamp; versioned publication calendars and revisions prevent look-ahead |
| Limits | Configurable XML/node/period/observation/work budgets; solver time/evaluation budgets enforced before unbounded work |
| Reuse | Cache full terms/reference/layout identities; replace trial numeric inputs without rebuilding date schedules |
| Compatibility | Existing DateTime consumers unchanged; schema-versioned term/reference-data serialization; resolved priceables are rebuildable caches |
| ABI | New exported functions use project macros; no cross-compiler ABI promise for exposed STL/variant types; public variant changes require an explicit compatibility review and appropriate version bump |
| Diagnostics | Stage timings, counts, input digests and node residuals available through optional callbacks; core library performs no network or mandatory global logging |

An imported curve with no calibration metadata remains usable for ordinary PV.
An instrument with an unbound quote is usable for supported model-quote
calculations, but cannot masquerade as a fully specified trade. Amount
rounding used for settlement is kept distinct from smooth unrounded model
measures; a calibration node must declare which measure it fits.

## 7 Delivery sequence with completion gates

Implement the first three objectives before broadening the product surface.
Each milestone is a reviewable increment; sequence follows dependencies rather
than an unsupported calendar estimate.

| Milestone | Deliverables | Completion gate |
| --- | --- | --- |
| M0 Contract and scaffolding | Instrument and MarketData package skeletons, solver-adapter contract, support manifest, example API and dependency lock policy | Both projects build independently with expected dependency direction; architecture checks reject reverse dependencies |
| M1 Convention based construction | Index/FRO aliases, immutable catalog, default selectors, three-argument EUR3M swap, explicit override path and captured provenance | Constructor selects one verified convention; override/default/absence cases and unknown/ambiguous selections behave as specified |
| M2 Resolver and simple priceable | DateTime-backed schedules, typed observations, fixed/IBOR payment groups, quote parameter/binding, model quote and PV | Literal/reference period parity; binding does not re-resolve; plain-swap affine optimization matches general evaluation |
| M3 Market provider | Typed quote/fixing IDs, known-curve loading, discount/projection bindings, publication-aware sources and prepared arrays | Repeated scalar and prepared valuations agree; known fixings need no projection curve; missing/stale/incompatible inputs fail |
| M4 Calibration vertical slice | Node definitions and known-EUR-discount/EUR3M-projection swap-strip calibration | Every market quote reprices through ordinary valuation; repeated iterations perform zero convention/calendar/schedule resolution |
| M5 FpML and release hardening | Supported vanilla-swap adapter, shared instrument path, strict rejection, package consumers, diagnostics and release replay corpus | Equivalent constructor and FpML inputs produce equivalent terms, schedules, priceables and values; release gates below pass |
| M6 Discount curve and short end | Deposits, FRAs, plain compounded overnight OIS, verified conventions and settlement methods | Calibrate EUR discount from deposit/OIS data, then EUR3M projection; independently reprice both sets |
| M7 Linear extensions | Basis/steps/stubs, overnight shifts/averaging/index levels, futures specs and security/trade distinctions | Product-specific reference fixtures and calibration measures pass; each new support-manifest row is explicit |
| M8 Remaining planned families | Inflation, FX-reset cross-currency amounts, verified fallbacks/BRL and contractual-discounting extensions | Relevant published/reference examples, multi-currency reconciliation and declared curve-group calibration pass |

Release R1 comprises M0 through M5 with an explicitly supplied discount curve.
R2 adds M6 to construct discount and projection curves locally. R3 extends
coverage through M7/M8 without implying that every FpML swap variant is
supported. Instrumental caps/floors with projected rates do not add option
valuation. `ISDAYield`, `FRAYield`, disputed rounding/ordering and unverified
conventions stay rejected until their evidence gate passes.

## 8 Verification and release gates

Use Strata `v2.12.78` for independent convention, schedule, cashflow, PV and
calibration fixtures with all relevant artifacts pinned. Validate the loaded
JVM artifact versions during generation. Check in inputs and expected outputs
so C++ tests run without Java, credentials or network. Use authoritative worked
examples for semantics Strata does not support. GS Quant informs the API;
server-dependent defaults do not serve as reproducible local expected values.

Proposed test ownership is concrete:

| New test file | Project | Independent behavior verified |
| --- | --- | --- |
| `TestConventionSelection.cpp` | Instrument | EUR3M selects the pinned 3M profile; explicit overrides/absence and edition capture |
| `TestPriceableSwap.cpp` | Instrument | Reference schedules/cashflows, quote binding, annuity/par identities and general-versus-specialized evaluation |
| `TestRatesProvider.cpp` | MarketData | Correct discount/forecast roles and publication-aware fixing selection |
| `TestCurveCalibration.cpp` | Optional calibration target | Known-discount projection recovery, every-node ordinary repricing, invalid systems and unchanged schedules across iterations |
| `TestFpmlPriceable.cpp` | Instrument FpML | Constructor/import equivalence for supported explicit terms and strict rejection |
| `TestRateReplay.cpp` | Integration consumer | Rebuild terms, priceable, curves and values from a recorded replay bundle |

| Gate | Evidence required before the relevant release |
| --- | --- |
| Convention correctness | Every released default field and alias has provenance and a pinned expected-value fixture; calendar coverage is explicit |
| Economic correctness | Dates and links exact; amount/rate/PV tolerances use units, scale and conditioning; no blanket global epsilon |
| Calibration correctness | Known-curve and projection-curve fixtures, independent repricing of every node, stable ordering, invalid/rank-deficient/nonconvergent cases and held-out valuations |
| Failure behavior | Unknown aliases, absent/ambiguous conventions, missing quotes/fixings, stale reference data, duplicate pillars, invalid units/domains, unsupported economics and resource-budget exhaustion |
| FpML equivalence | Constructor/explicit terms/FpML equivalence for the supported subset, with all ignored economics prohibited |
| Numerical robustness | Negative rates, tiny/long periods, near-zero annuity, large/small notionals, cancellation-sensitive sums and nonsmooth rounding boundaries |
| Memory and concurrency | ASan/UBSan, supported TSan job for shared-read paths, no cross-request cache mutation, bounded allocations and malformed-XML fuzz corpus |
| Packaging | Independent CMake/Bazel jobs, static/shared linkage, C++20 baseline and C++23, XML-free core, installed/relocated and embedded consumers |
| Performance | Resolution/provider/kernel/solver measured separately; a regression workload verifies no schedule work inside iterations and reports evaluations, allocation volume and peak memory |
| Reproducibility | A replay bundle reconstructs a released instrument, selected conventions, priceable, inputs and calibration report from their recorded versions/digests |

Performance workloads include a short swap strip, a long-stub swap, a long
overnight leg and repeated calibration evaluations. Establish hardware/compiler
baselines during M2/M4 and set approved per-workload regression budgets before
R1. No fixed latency or throughput claim is made before measurement.

For DateTime impacts, the verified command forms are:

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup.py config.build.test --build-dir=build-rates-cmake
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup_bazel.py build.test --batch --output-root=/tmp/datetime-rates-bazel
python3 Testing/CMake/verify_integration.py --build-dir=build-rates-cmake
```

Use each future project's own setup scripts after implementing and inspecting
their help. Verify CMake and Bazel independently after registering sources or
tests. Keep their dependency editions synchronized between CMake and Bazel.
The existing standalone DateTime CI already supplies a packaging/matrix pattern;
new required jobs must be added rather than assumed to exist. Preserved external
Market/PDE and legacy Python suites do not count as standalone test results.

## 9 Adoption and release control

Develop the new libraries alongside DateTime and retain the current schedule
API. Replay a representative supported trade and calibration corpus before
switching a consumer. A changed convention/calendar edition creates a new
reference-data release; compare schedule, PV and calibration differences before
adoption. Never silently change defaults in a running process.

During a consumer rollout, retain the previous package versions, reference-data
edition and last accepted market snapshot. A failed calibration leaves that
snapshot available and reports its timestamp/staleness; it must not label the
previous curves as freshly calibrated. Consumers explicitly decide whether
that older snapshot remains acceptable. Rollback restores the previous package
and data edition together.

The first end-to-end acceptance example is intentionally small: construct
`swap(start, end, EUR3M)`, inspect its selected convention, resolve it once,
calibrate a projection curve to fixed swap quotes with an imported discount
curve, and reprice those instruments using the ordinary valuation API.
