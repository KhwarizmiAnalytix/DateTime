# Instrument and MarketData design for FpML linear rates

Status: architecture supporting the
[production implementation plan](linear-rates-production-plan.md). The primary
flow is `swap(start, end, EUR3M)` selecting its convention, resolution to a
simple priceable, then valuation or calibration using that priceable.
Implement the [FpML linear rates plan](fpml-linear-rates-plan.md)
as two standalone C++20/23 projects, **Instrument** and **MarketData**, above
DateTime. Follow PRETORIAN's dependency direction: MarketData depends on
Instrument, which depends on DateTime. Instrument defines contracts and
calculations; MarketData supplies observations and valuation inputs.

OpenGamma Strata supplies the product-resolution and calculation patterns;
GS Quant supplies additional patterns for quote templates, calculation context,
market coordinates and scenario requests. The choices below adapt those
patterns to local C++ calculations and the existing FpML boundary.

This design assigns ownership to the proposed APIs in the linear rates plan.
Its product fields, formula verification requirements and unsupported-term
policy still apply. Existing DateTime APIs and the `datetime` namespace remain
unchanged. New APIs use `instrument` and `market_data` namespaces.

## 1 Project boundaries

Arrows mean “depends on”. All target names except the existing DateTime targets
are proposed.

```mermaid
flowchart TD
    App[Application or external calibration engine] --> MD[MarketData::MarketData]
    App --> C[MarketData::Calibration optional]
    C --> MD
    C --> I
    App --> IF[Instrument::Fpml]
    MD --> I[Instrument::Instrument]
    IF --> I
    IF --> DF[DateTime::Fpml]
    I --> D[DateTime::DateTime]
    DF --> D
```

| Project | Owns | Public dependencies |
| --- | --- | --- |
| DateTime | Civil dates, calendars, business-day conventions, tenors, day counts, schedule generation; existing FpML validation and date mapping | Existing dependencies |
| Instrument | Index definitions and FRO aliases, product conventions, trade terms, resolved observations and periods, deterministic amounts, abstract input contracts, dependency collection | DateTime |
| Instrument optional FpML component | Party selection, economic field mapping, product dispatch, economic validation and XML provenance | Instrument and DateTime FpML |
| MarketData | Typed market identifiers, quotes, fixing histories, immutable snapshots, concrete curves and forward sources, valuation bindings, input precomputation and scenario overlays | Instrument, transitively DateTime |
| MarketData optional Calibration component | Calibration nodes, trial-curve orchestration, bootstrapping, solver integration and calibration reports | Instrument, MarketData core and a numerical solver adapter |
| External engine | Application orchestration, alternative calibrators, model adjustments and risk orchestration | Instrument and MarketData; optional calibration component |

Instrument must compile and calculate fully fixed cashflows without MarketData,
XML, a solver, a tensor backend or a market-data service. MarketData must build
without the optional Instrument FpML component. DateTime must build without
either new project. Concrete curve evaluation belongs in MarketData; curve
construction from calibration quotes belongs in the optional calibration
component or a consuming external engine, outside both core targets.

## 2 Design references

### 2.1 PRETORIAN foundations

Source paths in this section are relative to the local PRETORIAN checkout,
whose inspected HEAD is `5e4ca5d4c`. These are design mappings, not a claim of
binary or source compatibility with XSigma.

| PRETORIAN source | Observed design | Proposed use |
| --- | --- | --- |
| `Library/Instrument/xsigma.module`, `Library/Market/xsigma.module` | Market declares a dependency on Instrument; Instrument lists Market only as a test dependency | Keep the production dependency direction |
| `Library/Instrument/common/priceable.h` | `dependency()`, `accumulate_dates()`, scalar `price()` and AAD entry points | Separate dependency collection, resolution and evaluation; leave AAD for a later extension |
| `Library/Instrument/common/leg.h`, `fixed_leg.h`, `float_leg.h` | Shared leg schedules and precomputed discount/rate inputs | Resolve dates once and evaluate contiguous input arrays |
| `Library/Instrument/ir/ir_swap.h`, `ir_basis_swap.h`, `ir_term_deposit.h`, `future.h` | Products and convention-based construction | Preserve the product vocabulary; represent the FpML economics explicitly |
| `Library/Instrument/fx/xccy_mtm_basis_swap.h`, `Library/Instrument/inflation/` | Cross-currency and inflation product families | Extend the common resolved-leg model in the later phases |
| `Library/Util/common/market_data.h` | Valuation date and `update_precomputed_container()` | Immutable market snapshots and a separate precomputation step |
| `Library/Util/common/any_container_precomputed.h` | Identifier-keyed maps of precomputed numbers | Typed requests and dense input slots with full-key equality |
| `Library/Market/ir/id/` | Separate discount, forecast and fixing identifiers | Distinguish curve selection from the contractual index |
| `Library/Market/ir/forecast_curve/forecast_config.h` | Fixing-to-effective and effective-to-maturity rules | Put index date rules in Instrument so resolution needs no curves |
| `Library/Market/ir/fixing/ir_fixing_rate_compounding.h`, `ir_fixing_rate_averaging.h` | Market objects exposing compounded or averaged period rates | Keep published observations in MarketData and contractual aggregation in Instrument |
| `Library/Engine/curve_calibration/curve_calibration_instrument_factory.h` | Calibration instrument factories and dependency discovery in Engine | Keep calibration orchestration external |

PRETORIAN also has a simulation-oriented `common/instrument.h` base. The first
release uses value types and a closed product variant instead of adopting its
simulation lifecycle or the `priceable` inheritance hierarchy. Free functions
provide the dependency, resolution and calculation stages. This retains the
useful separation without requiring simulation and AAD infrastructure.

### 2.2 OpenGamma and GS Quant design inputs

The following mappings distinguish source behavior from the proposed C++
design. OpenGamma means Strata here; numerical reference fixtures remain
pinned to `v2.12.78`. Linked documentation explains architecture and does not
replace the pinned oracle or establish current market conventions.

| Reference | Source behavior | C++ design decision |
| --- | --- | --- |
| Strata [product model](https://strata.opengamma.io/product_model/) | Data-oriented products, trades, securities and positions have separate roles; resolved forms use reference data | Keep legal product terms separate from trade metadata, listed security definitions and positions |
| Strata [calculation flow](https://strata.opengamma.io/calculation_flow/) | Trades and measures determine a calculation grid, with data preparation before execution | Add a measure-aware request and a result per trade, measure and scenario |
| Strata [calculation functions](https://strata.opengamma.io/add_measure/) | Requirements distinguish individual values, time series and output currencies | Collect only the inputs needed by each requested measure, including FX for reporting |
| Strata [curve nodes](https://strata.opengamma.io/apidocs/com/opengamma/strata/market/curve/CurveNode.html) and [curve groups](https://strata.opengamma.io/apidocs/com/opengamma/strata/market/curve/RatesCurveGroupDefinition.html) | Nodes create calibration trades; groups assign curves to discount currencies and forward indices | Define an external calibration boundary and explicit group bindings |
| GS Quant [instruments](https://developer.gs.com/docs/gsquant/pricing-and-risk/instruments/) | Resolution fills defaults and converts relative dates and market-relative strikes into absolute terms | Separate template materialization from deterministic schedule resolution |
| GS Quant [pricing context](https://developer.gs.com/docs/gsquant/pricing-and-risk/pricing-context/) | Pricing date and market-data as-of can differ; context can batch requests | Pass an immutable context explicitly and keep batching in the application runner |
| GS Quant [data coordinates](https://developer.gs.com/docs/gsquant/data/data-environment/data-coordinates/) | Immutable, comparable coordinates identify series using a measure, dataset and dimensions | Canonicalize typed vendor coordinates at ingestion and retain their mapping to economic IDs |
| GS Quant [scenarios](https://developer.gs.com/docs/gsquant/pricing-and-risk/scenarios/) | Market patterns select values for absolute/relative shocks and curve transformations | Describe scenario targets, units and transformation order explicitly |

For the IR instrument workflow, GS Quant's
[Instrument implementation](https://developer.gs.com/docs/gsquant/api/_modules/gs_quant/instrument/core.html)
routes resolution through `ResolvedInstrumentValues` and defaults to a
`GsRiskApi` provider. Its API is useful as a design reference; an installed
Python package alone does not supply an independent local IR pricing oracle.
No GS session or OpenGamma service is a runtime dependency of these projects.

## 3 Proposed repository layouts

Use the existing DateTime layout conventions in each future repository.
These trees describe future projects; they do not add economic code to DateTime.

```text
Instrument/
  include/instrument/
    common/       identifiers.h, money.h, trade_info.h, diagnostics.h
    index/        ibor_index.h, overnight_index.h, inflation_index.h,
                  fx_index.h, floating_rate_name.h, index_registry.h
    convention/   term_deposit_convention.h, fra_convention.h,
                  swap_convention.h, future_contract_spec.h
    product/      term_deposit.h, fra.h, rate_future.h, swap.h,
                  swap_leg_terms.h, trade.h, security.h, position.h
    template/     deposit_template.h, fra_template.h, swap_template.h
    resolved/     observation.h, rate_computation.h, accrual_period.h,
                  payment_period.h, principal_exchange.h, priceable.h,
                  priceable_swap.h, quote_binding.h, resolved_trade.h
    rate/         accrual_calculator.h, compounding.h, averaging.h,
                  contractual_discounting.h
    calculation/  resolve.h, requirements.h, input_source.h,
                  calculation_request.h, measure.h, calculation_result.h,
                  cashflows.h, present_value.h
    fpml/         reader.h, read_options.h
  src/            matching folders
  Testing/Cxx/    standalone unit tests
  Testing/Reference/strata/  pinned reference generators and fixtures
  Cmake/          package exports and pinned dependencies
  Scripts/        setup.py, setup_bazel.py
  CMakeLists.txt, MODULE.bazel, BUILD.bazel

MarketData/
  include/market_data/
    id/           quote_id.h, fixing_series_id.h, curve_id.h, data_coordinate.h
    quote/        quote.h, quote_set.h
    fixing/       fixing_series.h, publication_policy.h
    snapshot/     market_snapshot.h, snapshot_builder.h, provenance.h
    curve/        discount_curve.h, forward_curve.h, inflation_curve.h,
                  fx_forward_source.h, interpolated_discount_curve.h
    rates/        curve_bindings.h, curve_group.h, rates_provider.h,
                  prepare_inputs.h
    scenario/     scenario_overlay.h
    calibration/  node.h, curve_definition.h, solver_adapter.h,
                  calibrator.h, calibration_report.h  (optional target)
  src/            matching folders
  Testing/Cxx/, Testing/Reference/strata/, Cmake/, Scripts/
  CMakeLists.txt, MODULE.bazel, BUILD.bazel
```

Use `INSTRUMENT_API` and `MARKETDATA_API` for new exported functions. Existing
DateTime exports continue using `DATETIME_API`. All new enums explicitly use
`: int` and `UPPER_SNAKE_CASE` values; every data member ends with `_`, including
members in documentation and generated fixtures. Use `from_string` for parsers
and each project's formatter configuration. Preserve source license notices
when adapting existing code.

## 4 Instrument contracts and resolution

### 4.1 Reference data and trade terms

Instrument owns stable identifiers for currency, index, convention and contract
specification. An index identity includes its family and tenor where applicable;
EURIBOR 3M and 6M are distinct. FRO aliases map to a canonical index plus an
implied calculation method. Published overnight rates and compounded index
levels use distinct identities and units.

An immutable `reference_data` value contains versioned calendars, index
definitions, FRO aliases, conventions and futures specifications. Resolution
uses an explicit instance; it does not mutate a global registry. Existing
DateTime registry APIs remain available to their current callers.

Trade terms retain party identifiers, payer/receiver relationships, notional
and rate schedules, fees and source locations. Party selection produces an
explicit perspective. Resolved amounts use that perspective exactly once;
negative interest may reverse a payment without changing the original parties.
Do not reduce an N-leg FpML swap to a fixed two-leg representation.

Explicit FpML terms take precedence over convention defaults. An implied
method from an FRO name is recorded as such; a conflicting explicit method
fails validation. Ordinary market conventions cannot overwrite explicit dates,
rates, calendars or payment lags. Fallback application requires versioned,
effective-dated contractual rules; an index cessation date alone cannot rewrite
a trade.

Following Strata's product/trade/security distinction, an OTC `trade` embeds
its product and `trade_info`. A listed `security` identifies one concrete
futures expiry resolved from a contract specification; a `security_trade`
adds transaction quantity and price, while a `position` represents holdings.
Keep execution price with the transaction. Retain transaction or settlement
history when margin/P&L needs it; net quantity alone is insufficient.

### 4.2 Resolved products

The short constructor selects and captures a convention immediately. Its
omitted quote is an explicit parameter, allowing par-rate calculations and
calibration without needing a pre-calibrated curve at construction. The
[production plan](linear-rates-production-plan.md) defines selection precedence,
reference-data capture, quote binding and the constructor's unit-notional
defaults. Complete FpML trades retain their explicit agreed rate.

Expose the stages as proposed free functions:

```text
swap(start, end, index) -> instrument terms with selected convention
resolve(instrument) -> priceable with optional quote parameter
bind_quote(priceable, quote) -> quoted_priceable
model_quote(priceable, input_source, calculation_request) -> quote
resolve(trade, reference_data) -> resolved_trade containing priceable
requirements(resolved_trade, calculation_request) -> input_requirements
calculate_cashflows(resolved_trade, input_source, calculation_request)
    -> cashflow_result
present_value(cashflow_result, discount_source, calculation_request)
    -> multi_currency_amount
```

Resolution constructs the linear rates plan's `ibor_observation`, overnight
windows, accrual periods, payment groups, FX-reset observations and principal
events using DateTime. Store index fixing, publication, effective and maturity
dates separately from contractual accrual dates. Inflation observations retain
reference months and interpolation weights. DateTime computes calendar and
day-count quantities; Instrument chooses their economic interpretation.

`resolved_trade` owns immutable period arrays and a reference-data version or
digest. It contains no curves, mutable fixing cache, snapshot identifier or
valuation date. Reuse it across snapshots. Observation changes caused by
contract amendments or reference-data changes require resolution again.

Use a `std::variant` for the finite rate-computation and product families from
the existing plan. Fixed cashflows, known amounts, principal exchanges and fees
remain explicit events with currency and payment date. Zero-coupon, basis,
amortizing, inflation and cross-currency swaps compose these events and legs.

### 4.3 Input interfaces

Instrument owns small abstract interfaces, with no concrete MarketData types.
For example, the first rate interface can have this shape; included domain
types are declared in the corresponding Instrument headers:

```cpp
namespace instrument
{
enum class input_origin : int
{
    FIXING,
    PROJECTION,
    CONTRACTUAL
};

struct rate_input
{
    double value_ = 0;
    input_origin origin_ = input_origin::FIXING;
};

class rate_source
{
public:
    virtual ~rate_source() = default;
    virtual rate_input ibor_rate(const ibor_observation& observation) const = 0;
    virtual rate_input overnight_rate(const overnight_observation& observation) const = 0;
};
}
```

Add separate interfaces for compounded index levels, inflation levels, FX
observations and discount factors as their phases arrive. A valuation request
supplies a curve-selection context to the discount source. Instrument refers
to an opaque context identifier, currencies and dates; MarketData binds these
to concrete curve identifiers. No concrete curve name enters legal trade terms.

The source owns the fixing-versus-projection policy and returns the origin of
each value. The calculator owns averaging, compounding, gearing, spread,
rounding, negative-rate treatment and contractual discounting. MarketData must
not apply these transformations again.

A fixing-only source is sufficient for deterministic calculations. Missing
required observations throw with the index, date and source trade location;
they never become zero or an interpolated historical fixing. Results distinguish
fully known cashflows from amounts containing projected inputs. Rounding and
rate post-processing marked **verify** in the original plan stay blocked until
their reference cases are established.

### 4.4 Quote templates and completed trades

The direct `swap(start, end, EUR3M)` path already has absolute contractual
dates and can resolve with an explicit unbound fixed-rate parameter. It does
not need the market-dependent template materialization described next.

GS Quant's resolution examples combine relative dates, default conventions
and market-relative prices. Introduce an earlier `materialize` stage for those
inputs, keeping `resolve(trade, reference_data)` deterministic:

```text
template + anchor date + convention + explicit quote inputs
  -> materialize -> completed trade terms
  -> resolve using reference data -> resolved trade
```

A “5Y EUR swap at 3.00%” needs an anchor date and convention, but no curve to
set its fixed rate. A “5Y EUR swap at ATM + 20bp” additionally needs a par-rate
calculation under specified curves. The external orchestration layer obtains
that rate, adds `0.0020` and passes the absolute rate to Instrument's factory.
Store the original template, anchor, convention version, supplied quote and
snapshot identity in materialization provenance.

FpML confirmation terms enter as completed trades. They never acquire an ATM
rate or a new effective date from the current pricing context. Materialization
returns a new value; schedule resolution and ordinary field access cannot
mutate the input or fetch market data. A completed trade retains its agreed
rate across scenarios. Re-materializing an ATM template in each scenario is a
separate request producing different hypothetical trades.

## 5 MarketData storage and identity

### 5.1 Typed identifiers

Keep heterogeneous data behind typed lookup methods. A `quote_id` cannot be
used to retrieve a fixing series or a discount curve. Store and compare the
complete identifier; a hash is an indexing aid, not object identity.

| Identifier | Required dimensions |
| --- | --- |
| Quote | Source/scheme, instrument or security, field and quote convention |
| Fixing series | Canonical index including tenor, value kind and source |
| Discount curve | Currency, curve name, collateral/funding context |
| Forward curve | Canonical index including tenor, curve name and context |
| Inflation curve | Price index, curve name and context |
| FX spot or forward source | Ordered base/quote pair, source and context |

Snapshot and scenario identities belong to the lookup context and cache keys,
so the same economic identifier can be reused in another snapshot. Fixing
series identify observations by fixing date, or reference month for inflation;
publication timestamps and revisions identify the available versions of each
observation. A rate series cannot accept compounded index levels as rates.

Quote units are explicit: decimal rates, basis points, futures price points,
index levels and FX quote-per-base units. Normalize once at ingestion and
retain the original quote and convention for audit. Trade prices, market
prices and futures settlement prices are separate fields.

Inspired by GS Quant coordinates, keep a separate ingestion `data_coordinate`
containing provider, dataset, field, frequency and a canonical map of dimensions
such as index, tenor or contract expiry. Dimension insertion order must not
affect equality or hashing. A versioned mapping translates this provider
coordinate to the typed economic ID; a display ticker alone is insufficient.
Coordinate lookup belongs to ingestion, not Instrument's calculation loop.

### 5.2 Immutable snapshots

`market_snapshot` contains the valuation date, UTC as-of timestamp, snapshot
identity, reference-data version, quote set, published fixing histories,
curve handles, bindings and provenance. All published contents are immutable.
A mutable builder validates and freezes them; updating data creates another
snapshot. Readers can share a snapshot across threads; providers must not
mutate it through hidden lazy caches.

Reject duplicate conflicting identifiers, nonfinite values, inconsistent
curve base dates/currencies, invalid units and incompatible reference-data
versions. Curve handles may share immutable storage. Snapshot construction
records source, source timestamp, revision and transformation history.
File loading and optional serialization produce validated values before
publication; neither products nor calculations perform network fetches.

Keep portfolio-derived outputs outside the market snapshot. Strata's
[market-data model](https://strata.opengamma.io/market_data/) distinguishes
observable inputs and derived curves from trade-dependent values such as PV.
Store calculation results and their provenance in a separate result object.

### 5.3 Fixing availability

Fixing availability is evaluated against the snapshot as-of timestamp and a
versioned publication policy, including the relevant business calendar and
time zone. A trade's fixing date alone does not determine whether the fixing
is already available.

| State at the snapshot as-of time | Default behavior |
| --- | --- |
| Eligible fixing exists and its publication timestamp is not later than as-of | Use the eligible revision |
| Fixing is expected to have been published but is missing | Fail with a missing-fixing diagnostic |
| Fixing is not yet due, including an earlier fixing date with a publication lag | Project only if the calculation request allows projection |
| Input revision was published after as-of | Exclude it from the snapshot |
| Fixing-only calculation lacks any observation | Fail without querying a forward curve |

Historical backtests must load the history available at that historical as-of
time, rather than today's revised series. An explicit research override may
allow historical projection, but its results carry that policy and projected
origin. Published inflation revisions require the same as-of treatment.

## 6 Market providers and precomputation

### 6.1 Curves and bindings

Provide read-only discount, IBOR forward, overnight forward, inflation and FX
interfaces. MarketData's `rates_provider` implements the Instrument sources
using a snapshot, bindings and the calculation request. This follows Strata's
[RatesProvider](https://strata.opengamma.io/apidocs/com/opengamma/strata/pricer/rate/RatesProvider.html)
separation of environmental inputs from products; its provider contract also
requires immutable, thread-safe implementations.

Bindings map a contractual index to a projection curve, and a payment currency
plus valuation context to a discount curve. Multiple projection curves can
coexist within one currency. Do not derive an IBOR curve from the discount
currency alone or assume the projection and discount curves are identical.

A named `curve_group` collects those bindings and any shared curve handles.
It can assign one curve to several roles without making that an implicit
default. Validate that every bound currency/index is compatible with its curve
and that no role has conflicting assignments. Include the group version in
the valuation context and cache identity. This adopts Strata's curve-group
mapping while keeping collateral/funding context explicit in this design.

An initial concrete discount curve accepts dated positive discount factors,
uses explicitly selected log-linear interpolation and rejects extrapolation
unless a policy is supplied. A discount factor may exceed one. Store the base
date and validate the factor at that date. More interpolation methods are
independent extensions with their own tests.

Forward projection uses the resolved index effective/maturity dates and index
year fraction. A discount-factor-ratio projection is a selected model, not a
generic assumption about every forward source. For overnight coupons, evaluate
daily observations and contractual weights; use a period shortcut only when
its equivalence conditions are proven, including the absence of shifts,
cut-offs, lockouts and daily caps or floors. Index-level computations use
index levels, not reconstructed daily products unless explicitly modeled.

### 6.2 Requirements and prepared inputs

Preserve PRETORIAN's date collection and precomputation idea with this flow:

```text
resolved trades + calculation request
  -> collect semantic requests and remove duplicates
  -> bind requests to snapshot data and valuation context
  -> check fixings, projection permissions and curve coverage
  -> prepare typed contiguous input arrays
  -> calculate cashflows and optional PV
```

An input request carries the full observation, not just a fixing date. Its
identity includes index, observation dates, index year fraction and requested
value kind; discount requests include currency, payment date and context.
Keep request-to-trade locations so a failed shared request can identify every
affected trade. Resolve publication availability before demanding a projection
curve: a completely fixed coupon should not require one.

The collector assigns deterministic dense slots after sorting full keys. A
prepared bundle carries the request-layout digest, reference-data digest,
snapshot ID, scenario ID and calculation-policy digest. Evaluation rejects a
bundle with any incompatible identity or shape. The bundle owns its arrays;
views cannot outlive it. Results do not expose unowned pointers into a builder.

Overnight observations and weights are stored in aligned arrays with matching
lengths. Repeated lockout observations may share rate slots while retaining
their separate accrual weights. The scalar path is the correctness baseline;
an optional scenario matrix uses `[scenario][request_slot]` ordering. Batch
results must match repeated scalar calculations before adding SIMD or GPU
backends. No performance improvement is assumed without measurement.

For T trades and R raw input requests, collection and ordering can use
O(R log R) work and O(R) storage. Prepared valuation then visits each required
observation and payment once per scenario, excluding source-specific curve
lookup costs. Calendars and schedule generation stay outside that loop.

### 6.3 Calculation context and measure requirements

Adopt the explicit dimensions of GS Quant's pricing context with an immutable
`calculation_request` passed to each stage. It contains pricing date, snapshot
and market-as-of identity, requested measures, reporting currency, curve-group
and collateral context, scenario identity, fixing/projection policy and payment
inclusion policy. Template anchor date is an additional input to materialization,
not an implicit synonym for pricing date.

Source timestamp and curve base date are distinct. Previous-close quotes can
be inputs to curves prepared for today's pricing date. Require compatible curve
base dates by default; using a curve based on another date requires an explicit
rebasing/roll policy and recorded provenance. Do not silently change the pricing
date to the date on which a quote was observed.

Use measure identifiers rather than an ambiguous `price` request. Initial
measures are `CASHFLOWS`, `PRESENT_VALUE`, `PAR_RATE`, `PAR_SPREAD` and
`ACCRUED_INTEREST`, enabled only for supported product/measure pairs. Futures
add `MODEL_QUOTE` and `SETTLEMENT_AMOUNT` with their phase. Declare result units,
natural currencies and scalar versus structured shape for each measure.

Requirements follow the requested measure. Fully known `CASHFLOWS` need no
discount curve; `PRESENT_VALUE` adds discounting and optionally reporting FX;
`PAR_RATE` needs the product-specific pricing inputs and may require numerical
solution. Unsupported combinations fail before input preparation. A result
grid is indexed by stable trade ID, measure and scenario. A missing FX rate
may fail a reporting-currency result while leaving native-currency cashflows
available. The application runner records supported domain failures per result;
strict FpML ingestion still rejects unsupported trades.

Cache keys include completed-trade digest, reference-data digest, snapshot and
as-of identity, curve-group/context, measure parameters, scenario, policies and
calculator version. Mutable templates and live sources cannot be cached under
a timeless instrument ID. The runner may batch or schedule independent work,
but the core scalar calculator remains synchronous and stateless.

### 6.4 External calibration boundary

Use Strata's curve-node pattern without moving a calibrator into either core
project. Instrument owns convention-based templates and product calculations;
MarketData owns quotes, evaluated curves, group bindings and curve metadata.
The optional `MarketData::Calibration` component owns node recipes that associate a template with quote
IDs, quote units, pillar-date rules, calibration measure and residual scaling.

```text
node definitions + quotes + reference data
  -> completed calibration trades -> resolved trades
  -> external solver evaluates residuals using trial curve groups
  -> validated curves + bindings + calibration metadata
  -> immutable MarketData snapshot
```

Known curves are explicit inputs. Coupled discount/forward curves can be
solved as a group instead of assuming a fixed one-curve bootstrap. Reject
cyclic build prerequisites; coupled equations inside a declared solver group
are not a build-prerequisite cycle. Trial providers remain local to the solver.
Only a converged, validated group is published as a snapshot. Do not materialize
a calibration instrument at the trial par rate: its contractual quote must
remain fixed while the trial curves change.

Calibration metadata records ordered quote IDs and units, parameter labels,
curve representation, pillar dates, residuals, tolerances, algorithm version
and, when available, a dimensioned calibration Jacobian. The Jacobian is not
required to read or value an externally supplied curve; it becomes necessary
for the analytic market-quote sensitivity path described below.

### 6.5 Scenario semantics

Following GS Quant's scenario separation, each overlay names its target typed
IDs or coordinate pattern, absolute/relative shock, units and composition order.
Resolve patterns to an explicit target set and reject incompatible units.
Published historical fixings stay fixed unless the request explicitly describes
a hypothetical fixing change.

A quote shock requires rebuilding dependent calibrated curves in the external
engine; a curve-parameter shock changes an existing curve directly. They have
different scenario identities and cannot share results. Date-roll scenarios
also specify curve evolution, payment inclusion and fixing realization.
They must not publish projected future fixings as historical observations.
Changing reference calendars or contractual terms requires resolution again;
an ordinary curve shock reuses the resolved trade. Verify every batch scenario
against the same calculation run independently.

## 7 FpML adapter and compatibility

The proposed `instrument::fpml::read_trades(xml, options, reference_data)`
returns trade values with mapping diagnostics and source locations. Its
`our_party_` option is required for the selected perspective. Schema validation,
implemented business-rule validation and complete economic support are separate
statuses. Do not promote DateTime's existing partial validation report into
full FpML certification.

Use DateTime's existing validator and `read_swap_legs()` for swap date mapping.
For an initial adapter, parse the same immutable XML bytes into a second,
namespace-aware tree for economic terms, with external resources and DTDs
disabled and the same input/node limits. Match swap streams to the returned
date mappings in document order, checking counts and all available stream IDs.
Use document position as an internal key when an optional ID is absent. Call
`read_swap_legs()` only when swap streams exist: the current API throws when
there are none. Preserve cross-trade references by validating the full document.

This initially parses XML twice. It avoids exposing DateTime's private libxml2
state or copying its swap date rules. A later shared read-only XML facility is
an optional optimization, subject to a separate API design. Apply aggregate
resource limits to both trees and economic arrays. FRA and deposit mapping
uses public DateTime date operations, with adapter-owned economic validation.

The existing plan's proposed `datetime::fpml::document::read_trades()` becomes
the Instrument adapter entry point. Do not implement existing
`document::read_swap_legs()` through it: that would create a reverse dependency
and impose new party/economic requirements on existing date-only callers.

The adapter dispatches deposits, FRAs, N-leg swaps and the planned futures
route. It rejects unsupported economic children with their XML path, including
the optionality and yield-discounting cases blocked in the original plan.
Cached interest and cashflow amounts are reconciled only when the required
inputs are known; otherwise record a pending reconciliation rather than claim
a successful check. Contradictory known values fail. Unknown products never
become partially usable trades.

## 8 Calculation and valuation semantics

Contractual discounting changes the amount payable, as for FRA settlement or
the swap `discounting` element. Market discounting converts that payable
cashflow to PV under a selected valuation context. They are separate stages
with separate diagnostics and inputs.

Cashflow results retain payment currency, date, signed amount, trade/leg/period
identity, input origins and rounding decisions. PV first sums by currency.
Reporting-currency conversion requires an explicit as-of FX spot source and
is reported separately. FX-reset notional calculations require their own
contractual FX observations; reporting FX cannot substitute for them.

The calculation request specifies valuation date, as-of policy, fixing-only or
projection mode, treatment of payments on the valuation date and whether past
payments are excluded. Past payment inclusion is not an accidental consequence
of a curve extrapolation rule.

Futures expose model quote, final settlement calculation and margin/P&L as
distinct results. Contract specs define quote conversion, settlement rounding,
tick size/value and reference dates. Do not treat the trade price as a rate or
discount a futures notional as though it were a deposit. Daily variation margin
requires settlement history and a margin convention. A forward-based futures
quote without convexity adjustment is explicitly identified as an approximation;
convexity models remain external.

Caps/floors embedded in a deterministic rate calculation can clamp supplied
realized or projected observations. Using projected rates in that calculation
does not produce an option-adjusted market value. Standalone cap/floor products,
swaptions and cancellation rights remain outside the linear plan.

### 8.1 Sensitivity definitions for a later risk engine

Keep coupon annuity, sensitivity to calibrated curve parameters and sensitivity
to calibration quotes as distinct measures. Strata's
[MarketQuoteSensitivityCalculator](https://strata.opengamma.io/apidocs/com/opengamma/strata/pricer/sensitivity/MarketQuoteSensitivityCalculator.html)
converts parameter sensitivities using calibration Jacobians; GS Quant's
[measure definitions](https://developer.gs.com/docs/gsquant/pricing-and-risk/measures/)
likewise specify the shocked quantity and scaling for interest-rate risk.

For a future quote-risk measure, define `J_ij = d(parameter_i)/d(quote_j)`
in recorded normalized units. Then `dPV/dquote = dPV/dparameter * J`.
Apply a one-basis-point multiplier only to decimal rate quotes; futures price
points and FX quotes need their own documented scaling. Results retain bucket
labels, currency, shock units, derivative versus bumped-P&L convention and sign.
A fixed-leg annuity alone must not be reported as market-quote PV01.

If calibration Jacobians are absent, an external risk engine can use declared
bump-and-recalibrate calculations; it must not substitute curve-parameter risk
under a market-quote label. Validate future analytic risk against that independent
path, including cross-curve effects. Analytic sensitivities and calibration
implementation remain outside the initial deterministic delivery.

## 9 Product coverage phases and acceptance criteria

These are product-coverage phases, not the implementation sequence. The
[production milestones](linear-rates-production-plan.md) prioritize a
convention-based EUR3M swap, its simple priceable and actual curve calibration
before the wider product rollout.

| Phase | Instrument delivery | MarketData delivery | Acceptance evidence |
| --- | --- | --- | --- |
| 0 | Identifiers, versioned reference data, rate-computation variant, measure/request and source contracts | Typed IDs, canonical coordinates, fixing series, immutable snapshots and fixing-only provider | Index/FRO parity, complete-key and coordinate-order equality, snapshot validation, as-of revisions and measure-specific requirements |
| 1 | Deposits and FRAs, quote templates, resolved observations, contractual settlement, party selection, optional FpML adapter | IBOR projection/discount interfaces and curve-group bindings | Independent deposit/FRA amounts and PV fixtures; immutable materialization; strict economic rejection; unchanged DateTime consumers |
| 2 | Fixed/IBOR swap economics, N-leg composition, steps, stubs, compounding, fees, known amounts | Prepared inputs, curve coverage and result-grid support | Strata period/cashflow/PV parity, native/reporting currency failures, missing inputs, cache isolation and stale-bundle rejection |
| 3 | Overnight methods, index levels, shift/lockout/cut-off, verified fallback and BRL calculations | Publication-aware overnight histories and daily projections | Partially fixed coupons, weekend weights, publication boundaries and scalar/prepared equivalence |
| 4 | Futures specs, security/trade/position split, direct constructor and supported FpML mapping | Futures quote and settlement history ingestion | Rulebook-pinned dates/units/tick values, distinct transaction, quote and margin results |
| 5 | Inflation, FX-reset amounts, principal exchanges and verified swap contractual discounting | Inflation/FX sources, multiple currency contexts and scenario overlays | Publication/revision/interpolation cases, principal amounts, currency-separated PV, conversion and scenario/scalar equivalence |

Phases correspond to the original linear rates plan. Abstract source contracts
arrive early to allow independent development; concrete inflation and FX
implementations arrive with their product phases. The optional calibration
component is delivered with the initial swap pricing path, then extended as
each additional product's calibration measure is verified.

Generate expected amounts and PVs from pinned Strata `v2.12.78`, extending the
existing DateTime reference-generator pattern with `strata-pricer` pinned to
the same version. Keep offline C++ fixtures with explicit input data, units,
perspective, as-of policy and version. Strata fixtures do not establish formulas
that Strata does not implement; use authoritative worked examples for those,
or retain explicit rejection. PRETORIAN supplies architecture references,
not the sole numerical oracle.

GS Quant informs the API and workflow design through the cited primary
documentation. Its server-resolved defaults and entitled pricing results are
not checked-in numerical fixtures. A future comparison must record SDK version,
service/model context, all resolved terms, market inputs, units and permissions
needed to reproduce it. Architecture examples using swaptions do not extend
this project's supported product scope.

New projects must independently verify CMake and Bazel, static/shared package
consumers and operation without XML. Use their implemented setup scripts only
after checking `--help`. DateTime changes, if needed during implementation,
follow its actual `config.build.test` and Bazel `build.test` workflows, with
install changes checked through `Testing/CMake/verify_integration.py`.
No current external Market/PDE or legacy Python suite is implied by these
standalone acceptance criteria.

The first implementation increment is M0/M1 in the production plan: establish
the package contracts and make the short swap constructor capture its verified
convention. The first vertical acceptance gate includes its resolver, simple
priceable and projection-curve calibration. DateTime's public date boundary
remains unchanged.
