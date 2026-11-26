# Plan: linear rates products from FpML

Status: product coverage proposal supporting the
[production implementation plan](linear-rates-production-plan.md). The primary
objective is convention-based construction such as `swap(start, end, EUR3M)`,
resolution to a simple priceable and reuse in rate-curve calibration.
Scope: term deposits, FRAs, short-term interest-rate futures
and the supported linear swap families below, read from FpML 5.13 Confirmation documents,
with the conventions, rate calculation methods (IBOR, averaging, compounding)
and contractual discounting needed to turn trade terms into deterministic
cashflow amounts.

Project ownership and integration are detailed in
[Instrument and MarketData design](instrument-market-data-design.md). That
design places the economic types and trade reader proposed below in Instrument,
and concrete market inputs in MarketData, above the existing DateTime APIs.
The code sketches below describe the economic model; they do not require
adding these layers to the DateTime target or its `datetime` namespace.

FpML element names below were checked against the official FpML 5.13
Recommendation 2 Confirmation schemas embedded in
`src/fpml/embedded_schemas.inc`. Conventions and formulas use OpenGamma Strata
(pinned `v2.12.78`, see `Testing/Reference/strata/`) as the reference for
correctness, with GS Quant as a secondary product and workflow design reference.
The companion design applies both libraries to quote templates, pricing context,
measure-specific requirements, curve groups, scenarios and the external
calibration boundary. Values marked **(verify)** are not yet confirmed and
must be pinned by a reference test
before they are relied on.

Contents:

1. [Starting point and boundary](#1-starting-point-and-boundary)
2. [Architecture](#2-architecture)
3. [Trade fields](#3-trade-fields)
4. [Floating-rate calculation methods](#4-floating-rate-calculation-methods)
5. [Discounting](#5-discounting)
6. [Market defaults for the major currencies](#6-market-defaults-for-the-major-currencies)
7. [FpML reader changes](#7-fpml-reader-changes)
8. [Verification strategy](#8-verification-strategy)
9. [Phased roadmap](#9-phased-roadmap)
10. [Implementation decisions](#10-implementation-decisions)
11. [References](#11-references)

---

## 1. Starting point and boundary

### 1.1 What exists

| Component | Location | Capability |
| --- | --- | --- |
| FpML document | `include/fpml/document.h`, `src/fpml/` | XSD validation, IRD business rules, coding-scheme hook, `read_swap_legs()` |
| Schedule engine | `include/schedule/`, `src/schedule/` | accrual, payment, reset and fixing dates; compounding periods; FX resets; principal exchanges |
| Day counts | `include/day_count_fraction/` | ACT/360, ACT/365F, ACT/ACT (ISDA, ICMA, AFB), 30/360 family, BUS/252, NL/365 and others |
| Calendars and BDC | `include/calendar/`, `include/business_day_convention/` | joint calendars, offsets, MF/F/P, EOM, IMM, FRN, TBILL, IMMAUD, IMMCAD |

`read_swap_legs()` maps each `swapStream` into `schedule_parameters`. The schedule
layer is dates only: `reset_dates.h` states that amount averaging and
compounding are caller-owned, and `compoundingMethod` is read only as an on/off
switch for compounding-period dates.

### 1.2 What this plan adds

The date engine stays unchanged. Three layers are added on top of it:

1. **Index and convention data**: what an ISDA floating rate option (FRO) name
   means, and per-currency market conventions.
2. **Product model and resolution**: trade terms resolved into accrual and
   payment periods, each carrying a rate computation (Strata's
   `Fra` → `ResolvedFra`, `RateCalculationSwapLeg` → `ResolvedSwapLeg` split).
3. **Deterministic calculation**: cashflow amounts given known fixings, plus
   contractual discounting (FRA discounting, the swap `discounting` element).

### 1.3 Out of scope

- Curve construction and model-based valuation. The library exposes only an
  abstract discount and forward hook (section 5.3). This is consistent with
  `AGENTS.md`, which treats Market/PDE components as external.
- Futures convexity adjustments (model-dependent).
- In phase 1 the reader rejects, with an explicit error, `capFloor`, `swaption`,
  `cancelableProvision`, `extendibleProvision`, `earlyTerminationProvision`,
  `formula`, `settlementProvision` (non-deliverable settlement) and
  `termDeposit/features/dualCurrency`. This keeps the current policy of throwing
  rather than silently dropping terms.

---

## 2. Architecture

### 2.1 Layout

```text
include/index/        ibor_index.h, overnight_index.h, inflation_index.h,
                      floating_rate_name.h   (ISDA FRO name -> index + implied method)
                      index_registry.h
include/convention/   term_deposit_convention.h, fra_convention.h,
                      fixed_overnight_swap_convention.h, fixed_ibor_swap_convention.h,
                      basis_swap_convention.h, xccy_swap_convention.h,
                      inflation_swap_convention.h,
                      ibor_future_contract_spec.h, overnight_future_contract_spec.h
include/product/      trade_info.h, term_deposit.h, fra.h, rate_future.h,
                      swap.h, swap_leg_terms.h, rate_calculation.h
include/rate/         rate_computation.h, fixing_series.h, accrual_calculator.h,
                      compounding.h, averaging.h, discounting.h
include/fpml/         document.h: read_trades() added, read_swap_legs() kept
src/<same folders>/   implementations
```

### 2.2 Core types (sketch)

```cpp
namespace datetime
{
enum class rate_computation_kind : int
{
    FIXED,
    IBOR,
    IBOR_INTERPOLATED,
    OVERNIGHT_COMPOUNDED,
    OVERNIGHT_AVERAGED,
    OVERNIGHT_AVERAGED_DAILY,
    OVERNIGHT_COMPOUNDED_ANNUAL,
    COMPOUNDED_INDEX,
    INFLATION_MONTHLY,
    INFLATION_INTERPOLATED,
    KNOWN_AMOUNT
};

enum class compounding_method_enum : int { NONE, STRAIGHT, FLAT, SPREAD_EXCLUSIVE };
enum class averaging_method_enum : int { UNWEIGHTED, WEIGHTED };
enum class negative_rate_method_enum : int
{
    NEGATIVE_INTEREST_RATE_METHOD,
    ZERO_INTEREST_RATE_METHOD,
    ZERO_INTEREST_RATE_METHOD_EXCLUDING_SPREAD
};
enum class fra_discounting_enum : int { NONE, ISDA, AFMA, ISDA_YIELD };
enum class discounting_type_enum : int { STANDARD, FRA, FRA_YIELD };
enum class overnight_shift_enum : int { NONE, LOOKBACK, OBSERVATION_SHIFT, LOCKOUT };

struct ibor_observation
{
    ptr_const<ibor_index> index_;
    date                  fixing_date_;
    date                  effective_date_;   // fixing + index spot lag
    date                  maturity_date_;    // effective + tenor, index BDC/EOM
    double                year_fraction_ = 0; // index day count, used for projection
};

/// Built once at resolve time; stored as separate arrays so evaluation is a
/// contiguous reduction and can run over a batch of scenario fixings.
struct overnight_window
{
    ptr_const<overnight_index> index_;
    overnight_shift_enum       shift_ = overnight_shift_enum::NONE;
    std::vector<date>          observation_dates_; // after lookback/shift/lockout/cut-off
    std::vector<double>        weights_;           // n_i calendar days
    double                     total_days_ = 0;    // d
    std::optional<double>      daily_cap_;
    std::optional<double>      daily_floor_;
};

using rate_computation = std::variant<fixed_rate, ibor_rate, ibor_interpolated_rate,
    overnight_compounded_rate, overnight_averaged_rate, overnight_compounded_annual_rate,
    compounded_index_rate, inflation_rate, known_amount>;

struct rate_accrual_period
{
    date                      start_;
    date                      end_;
    date                      unadjusted_start_;
    date                      unadjusted_end_;
    double                    year_fraction_ = 0;
    double                    notional_      = 0;
    double                    gearing_       = 1;
    double                    spread_        = 0;
    rate_computation          rate_;
    std::optional<double>     cap_;
    std::optional<double>     floor_;
    std::optional<rounding>   final_rate_rounding_;
    negative_rate_method_enum negative_rate_ = negative_rate_method_enum::NEGATIVE_INTEREST_RATE_METHOD;
};

struct rate_payment_period
{
    date                             payment_date_;
    std::string                      currency_;
    std::vector<rate_accrual_period> accruals_;
    compounding_method_enum          compounding_ = compounding_method_enum::NONE;
    std::optional<swap_discounting>  discounting_;
    std::optional<fx_reset_terms>    fx_reset_;
};
}  // namespace datetime
```

Each product exposes `resolve(...)`, which applies calendars and conventions and
returns the resolved form. Amount calculation takes the resolved form plus a
`fixing_series` (and optionally a forward source, section 5.3).

### 2.3 Design references

PyTorch and Eigen as design references:

- **Separate what from how.** The resolved period describes what to compute;
  fixings and forward sources supply the inputs. This mirrors PyTorch separating
  an operator from its backend, and Eigen separating an expression from its
  evaluator.
- **Closed dispatch.** Dispatch is `std::visit` over a closed variant, not
  virtual classes, because the ISDA methods are a fixed, known set, similar to
  Eigen's fixed set of expression node types.
- **Deviation from Eigen:** no compile-time expression templates. Terms come
  from XML at run time, so templates gain nothing.
- **Contiguous reductions and batching.** `overnight_window` stores dates and
  weights as separate arrays. Compounding `prod(1 + r_i * n_i / D)` is one
  contiguous reduction, as with Eigen's array reductions, and an `S x days`
  scenario matrix of fixings can be evaluated in one pass, like PyTorch's batch
  dimension. All calendar work happens once, in `resolve()`.

Strata as the semantic reference: the `Resolved*` split, `OvernightAccrualMethod`,
`CompoundingMethod`, `FraDiscountingMethod`, `NegativeRateMethod`,
`FloatingRateName`, `IborIndexObservation`, `IborInterpolatedRateComputation`.

### 2.4 Repository rules that apply

- Enums use `: int` and `UPPER_SNAKE_CASE` values.
- Every data member ends with `_`.
- String-to-type parsers are named `from_string` only.
- Future and FRA date rules are compositions of the existing
  `business_day_convention` types. No new roll enum; business day conventions
  stay unified. The IMMAUD and IMMCAD rolls already in `src/fpml/reader.cpp` are
  reused for ASX and legacy BAX dates.
- Exported functions use `DATETIME_API`.
- New sources are registered in both CMake and Bazel and checked independently.

---

## 3. Trade fields

### 3.1 Common trade wrapper

| FpML | Target | Notes |
| --- | --- | --- |
| `trade/tradeHeader/tradeDate` | `trade_info::trade_date_` | |
| `tradeHeader/partyTradeIdentifier` | `trade_info::ids_` | |
| `party` elements | `trade_info::parties_` | |
| `read_options::our_party_` (new) | direction | FpML is party-neutral; needed to turn buyer/seller and payer/receiver into BUY/SELL and PAY/RECEIVE (Strata `FpmlPartySelector`) |
| `additionalPayment`, `otherPartyPayment` | `fees_` | bullet payments with payer, receiver, amount, date |

### 3.2 Term deposit: `termDeposit`

XSD sequence: `PayerReceiver.model`, `startDate`, `maturityDate`,
`FxTenor.model` (optional), `principal`, `fixedRate`, `dayCountFraction`,
`features` (optional), `interest` (optional), `payment*`.

| FpML | Target | Notes |
| --- | --- | --- |
| `payerPartyReference`, `receiverPartyReference` | direction | the initial payer is the depositor (lender) |
| `startDate` (`xsd:date`) | `start_` | already adjusted; no BDC applied |
| `maturityDate` (`xsd:date`) | `end_` | already adjusted |
| `tenorName` or `tenorPeriod` (optional) | `tenor_` | informational; cross-checked against the convention |
| `principal` (`PositiveMoney`) | `currency_`, `notional_` | |
| `fixedRate` (`PositiveDecimal`) | `rate_` | negative-rate deposits cannot be expressed in FpML |
| `dayCountFraction` | `day_count_` | |
| `features/dualCurrency` | rejected in phase 1 | |
| `interest` (optional `Money`) | `stated_interest_` | checked against `N * r * tau` within currency rounding |
| `payment*` | `fees_` | |

Calculation:

```text
interest = N * r * tau(start, end)
cashflows: -N at start, +N + interest at end (from the lender's side)
```

Strata `TermDeposit` is the reference. Strata applies a business day adjustment
to its dates; FpML dates are final, so the adjustment is NONE here.

### 3.3 FRA: `fra`

XSD sequence: `BuyerSeller.model`, `adjustedEffectiveDate`,
`adjustedTerminationDate`, `paymentDate`, `fixingDateOffset`,
`dayCountFraction`, `calculationPeriodNumberOfDays` (optional), `notional`,
`fixedRate`, `floatingRateIndex`, `indexTenor` (1 or 2), `fraDiscounting`,
`additionalPayment*`.

| FpML | Target | Notes |
| --- | --- | --- |
| `buyerPartyReference`, `sellerPartyReference` | direction | BUY = pay fixed, receive floating |
| `adjustedEffectiveDate` (`RequiredIdentifierDate`) | `start_` | its `id` is the anchor for `fixingDateOffset` |
| `adjustedTerminationDate` | `end_` | |
| `paymentDate` (`AdjustableDate`) | `payment_date_` | unadjusted date plus adjustments; usually the effective date |
| `fixingDateOffset` (`RelativeDateOffset`) | `fixing_date_` | typically -2 business days; reuses the existing relative-date resolver |
| `dayCountFraction` | `day_count_` | |
| `calculationPeriodNumberOfDays` (optional) | check | must equal `end - start` in calendar days |
| `notional` (`Money`) | `currency_`, `notional_` | |
| `fixedRate` | `K` | |
| `floatingRateIndex` | `index_` | resolved through the FRO registry |
| `indexTenor` x1 | `ibor_rate` | |
| `indexTenor` x2 | `ibor_interpolated_rate` | linear interpolation (section 4.2) |
| `fraDiscounting` | `fra_discounting_enum` | `ISDA`, `AFMA`, `NONE`, `ISDAYield` |
| `additionalPayment*` | `fees_` | |

Settlement amount, paid on `payment_date_`, from the buyer's side
(`F` = floating fixing, `K` = fixed rate, `tau` = DCF(start, end)):

```text
NONE      : N * (F - K) * tau
ISDA      : N * (F - K) * tau / (1 + F * tau)
AFMA      : N * (1 / (1 + K * tau) - 1 / (1 + F * tau))
ISDAYield : not in Strata (FraDiscountingMethod has NONE, ISDA, AFMA only)
```

`ISDAYield` is rejected until its formula is confirmed from the ISDA 2021
Definitions. This is a deliberate, recorded deviation from Strata, which does
not support it at all.

The floating rate's own period (fixing date, then the index spot lag, then the
index tenor with the index BDC and EOM rule) is kept in `ibor_observation`,
separate from the FRA accrual dates. It matters only when projecting the rate,
as with Strata's `IborIndexObservation`.

### 3.4 Futures: `instrumentTradeDetails` with a `future` asset

The Confirmation view has no interest-rate future product. The substitution
group `product` contains `fra`, `swap`, `termDeposit`, `capFloor`, `swaption`,
`bulletPayment`, `genericProduct`, `standardProduct` and
`instrumentTradeDetails`. The only structured route is `instrumentTradeDetails`
whose `underlyingAsset` is a `future`.

| FpML | Target | Notes |
| --- | --- | --- |
| `buyerPartyReference`, `sellerPartyReference` | direction | |
| `future/instrumentId` (with scheme) | security id | e.g. exchange code or ISIN |
| `future/exchangeId` | exchange MIC | e.g. XCME, IFEU, XEUR, XASX, XMOD |
| `future/futureContractReference` | contract code | e.g. `SR3` |
| `future/maturity` or `future/contractYearMonth` | contract month | gives the reference period through the spec |
| `future/multiplier` | check | compared with the spec |
| `future/settlementType` | check | cash |
| `quantity/number` | `quantity_` | number of contracts |
| `pricing/quote` | `trade_price_` | |

FpML carries no accrual terms for a future, so the economics come from a
contract-spec registry, the way Strata uses `IborFutureContractSpec` and
`OvernightFutureContractSpec`. Spec fields:

| Field | Description |
| --- | --- |
| `index_` | IBOR or overnight index |
| `date_sequence_` | quarterly IMM, monthly, or ASX second Friday |
| `reference_period_` | rule from contract month to start and end dates |
| `last_trade_date_` | rule, as a `business_day_convention` composition |
| `accrual_method_` | IBOR fixing, compounded or averaged |
| `notional_`, `accrual_factor_` | e.g. 1,000,000 and 0.25 |
| `tick_size_`, `tick_value_` | |
| `price_rule_` | `price = 100 - 100 * R` |
| `settlement_rounding_` | final settlement rate rounding |

Futures positions usually arrive from exchange or clearing feeds, so a
constructor from `(spec, contract month, quantity, price)` that does not need
FpML is provided as well.

### 3.5 Swaps: `swap` with N `swapStream`

`Swap` XSD sequence: `swapStream+`, `earlyTerminationProvision`,
`cancelableProvision`, `extendibleProvision`, `additionalPayment*`,
`additionalTerms`. `InterestRateStream` sequence: `PayerReceiver.model`,
`calculationPeriodDates`, `paymentDates`, `resetDates`,
`calculationPeriodAmount`, `stubCalculationPeriodAmount`, `principalExchanges`,
`cashflows`, `settlementProvision`, `formula`.

#### 3.5.1 Already mapped (dates)

`calculationPeriodDates`, `paymentDates`, `resetDates` (including weekly and
TBILL resets, `initialFixingDate`, `rateCutOffDaysOffset`), `principalExchanges`,
`fxLinkedNotionalSchedule` date terms, notional step dates and currency, and
compounding-period dates. See `docs/swap-schedules.md`.

#### 3.5.2 New economic fields

`Calculation` sequence: choice of `notionalSchedule` or
`fxLinkedNotionalSchedule`; choice of `fixedRateSchedule` (+ optional
`futureValueNotional`) or `rateCalculation`; `dayCountFraction`; `discounting`;
`compoundingMethod`.

| FpML (relative to `calculationPeriodAmount/calculation` unless noted) | Target | Notes |
| --- | --- | --- |
| `notionalSchedule/notionalStepSchedule` initial value and steps | per-period notional | today only dates and currency are read |
| `notionalSchedule/notionalStepParameters` | step rule | amortising by amount or percentage |
| `fxLinkedNotionalSchedule` | FX reset terms | `constantNotionalScheduleReference`, `initialValue`, `varyingNotionalCurrency`, `fxSpotRateSource`, fixing and interim payment dates |
| `fixedRateSchedule` initial value and steps | fixed rate per period | step-up and step-down |
| `futureValueNotional` (`calculationPeriodNumberOfDays`, `valueDate`) | zero-coupon future value | BRL CDI style |
| `floatingRateCalculation/floatingRateIndex` | index | FRO registry |
| `floatingRateCalculation/indexTenor` | tenor | present means IBOR; absent means overnight |
| `calculationParameters/calculationMethod` | `Averaging`, `Compounding`, `CompoundedIndex` | 2021 Definitions; when absent, the method is implied by a 2006 FRO name |
| `calculationParameters/applicableBusinessDays` | observation calendar | |
| `calculationParameters/lookback/offsetDays` | lookback | choice 1 of 3 |
| `calculationParameters/observationShift` | observation shift | `offsetDays`, `observationPeriodDates` (`SetInAdvance`, `Standard`, `FixingDate`), `additionalBusinessDays` |
| `calculationParameters/lockout/offsetDays` | lockout | choice 3 of 3 |
| `calculationParameters/observationCapRate`, `observationFloorRate` | daily cap and floor | applied to each daily rate |
| `floatingRateMultiplierSchedule` | `gearing_` | |
| `spreadSchedule` (+ `type`) | `spread_` per period | |
| `rateTreatment` | `BondEquivalentYield` or `MoneyMarketYield` | US T-bill and CP conversion |
| `capRateSchedule`, `floorRateSchedule` | `cap_`, `floor_` | phase 5; buyer and seller recorded |
| `initialRate` | first-period known rate | |
| `finalRateRounding` | `roundingDirection` (`Up`, `Down`, `Nearest`), `precision` | |
| `averagingMethod` | `Unweighted` or `Weighted` | used when there are several resets per calculation period |
| `negativeInterestRateTreatment` | `negative_rate_method_enum` | |
| `fallbackRate` | IBOR fallback terms | section 5.4 |
| `inflationRateCalculation` | inflation leg | `inflationLag`, `indexSource`, `mainPublication`, `interpolationMethod`, `initialIndexLevel`, `fallbackBondApplicable`, `calculationMethod`, `calculationStyle`, `finalPrincipalExchangeCalculation` |
| `dayCountFraction` | accrual day count | already read |
| `discounting` | `swap_discounting` | `discountingType` (`Standard`, `FRA`, `FRAYield`), `discountRate`, `discountRateDayCountFraction` |
| `compoundingMethod` | `compounding_method_enum` | `None`, `Flat`, `Straight`, `SpreadExclusive` |
| `calculationPeriodAmount/knownAmountSchedule` | `known_amount` | fixed cashflow amounts |
| `stubCalculationPeriodAmount/initialStub`, `finalStub` | stub rate | choice of `stubRate`, `stubAmount`, or `floatingRate` (1 or 2, interpolated) |
| `cashflows` with `cashflowsMatchParameters = true` | test oracle | optional cross-check |
| `settlementProvision`, `formula`, provisions | rejected in phase 1 | |

#### 3.5.3 Swap types and how they are detected

| Swap type | Detection | Rate computation |
| --- | --- | --- |
| Fixed vs IBOR | one `fixedRateSchedule` stream, one IBOR `floatingRateCalculation` | `FIXED`, `IBOR` |
| IBOR vs IBOR basis | two IBOR streams, different tenors or indices | `IBOR` |
| IBOR in arrears | `resetRelativeTo = CalculationPeriodEndDate` | `IBOR` (date choice only) |
| IBOR compounding | payment frequency coarser than calculation frequency, `compoundingMethod` set | `IBOR` + section 4.8 |
| Averaging of resets | reset frequency finer than calculation frequency, `averagingMethod` | `IBOR` + section 4.3 |
| T-bill / CP swaps | weekly TBILL resets, `rateTreatment` | `IBOR` + averaging + yield conversion |
| OIS compounded | overnight index, Compounding (2021) or `-COMPOUND` FRO (2006) | `OVERNIGHT_COMPOUNDED` |
| OIS averaged | overnight index, Averaging, usually with rate cut-off | `OVERNIGHT_AVERAGED` |
| Compounded index | `calculationMethod = CompoundedIndex` or index FRO | `COMPOUNDED_INDEX` |
| OIS vs IBOR basis | one overnight stream, one IBOR stream | mixed |
| Cross-currency, constant notional | two currencies, `principalExchanges` | any |
| Cross-currency MTM | `fxLinkedNotionalSchedule` | any + FX reset |
| Fixed zero-coupon | `paymentFrequency` T, compounding on the fixed stream | `FIXED` + compounding |
| BRL CDI | BUS/252, `futureValueNotional` | `OVERNIGHT_COMPOUNDED_ANNUAL` |
| Amortising or accreting | notional steps | any |
| Step-up | fixed-rate or spread steps | any |
| Stubs | `stubCalculationPeriodAmount` | stub rate or `IBOR_INTERPOLATED` |
| Known amounts | `knownAmountSchedule` | `KNOWN_AMOUNT` |
| Inflation zero-coupon and year-on-year | `inflationRateCalculation`, `calculationStyle` | `INFLATION_*` |

---

## 4. Floating-rate calculation methods

Notation: `N` notional, `s` spread, `m` gearing (multiplier), `tau` accrual year
fraction, `D` index day-count basis (360 or 365), `d` total calendar days of the
period, `r_i` daily or reset rate, `n_i` calendar days rate `i` applies.

### 4.1 Term IBOR

```text
r = fixing(index, fixing_date)
```

In-arrears resets change only the fixing date. Projection, when there is no
fixing, uses the index period from `ibor_observation`.

### 4.2 Linear interpolation (stubs and FRAs with two tenors)

ISDA 2006 section 8.3:

```text
r = r_1 + (r_2 - r_1) * (t - t_1) / (t_2 - t_1)
```

`t` is the stub length in days; `t_1` and `t_2` are the day counts to the two
index maturities. Follow Strata's `IborInterpolatedRateComputation`, which
measures actual days from the index effective date to each tenor's maturity.

### 4.3 Averaging several resets in one period

```text
unweighted: R = (1 / n) * sum(r_i)
weighted:   R = sum(r_i * d_i) / sum(d_i)      d_i = calendar days rate i is in effect
```

### 4.4 Overnight compounding

ISDA 2021 Overnight Rate Compounding, Strata `OvernightCompoundedRateComputation`:

```text
R = (prod_i (1 + r_i * n_i / D) - 1) * D / d
```

`i` runs over the applicable business days of the observation period.

| Variant | FpML | Rates `r_i` | Weights `n_i` |
| --- | --- | --- | --- |
| None | no shift element | interest period | interest period |
| Lookback L | `lookback/offsetDays` | taken L business days earlier | interest period |
| Observation shift L | `observationShift` | shifted period | shifted period |
| Lockout L | `lockout/offsetDays` | last L rates repeat the rate L days before the end | interest period |
| Rate cut-off L | `resetDates/rateCutOffDaysOffset` | last L rates frozen (already in `reset_dates`) | interest period |
| Daily cap/floor | `observationCapRate`, `observationFloorRate` | each `r_i` clamped before compounding | unchanged |

Other rules:

- The spread is added after compounding.
- The publication lag (0 for GBP and CHF, 1 for USD, EUR, JPY and CAD) affects
  which rates are known on a given date, not the formula.
- Standard OIS has no shift; the payment lag on the payment date provides the
  operational delay.

### 4.5 Overnight averaging

```text
R = sum_i (r_i * n_i) / d
```

Weekend and holiday days carry the previous business day's rate. The same
lookback, shift, lockout and cut-off variants apply. Strata distinguishes
`AVERAGED` and `AVERAGED_DAILY`; both are reference fixtures.

### 4.6 Compounded index

```text
R = (I(end) / I(start) - 1) * D / d
```

`I` is read at the (usually shifted) start and end dates. Index values are
rounded as published (for example the SOFR Index to 8 decimals).

### 4.7 BRL CDI

Strata `OVERNIGHT_COMPOUNDED_ANNUAL_RATE`:

```text
factor = prod_i (1 + r_i) ^ (1 / 252)
```

Used with the BUS/252 day count and `futureValueNotional`.

### 4.8 Compounding IBOR sub-periods within a payment period

ISDA 2006 section 6.3, Strata `CompoundingMethod`. `A_j` is the amount for
sub-period `j`, and `S_j = sum(A_k for k < j)`:

```text
None            : total = sum_j N * (r_j + s) * tau_j
Straight        : A_j = (N + S_j) * (r_j + s) * tau_j
Flat            : A_j = N * (r_j + s) * tau_j + S_j * r_j * tau_j
SpreadExclusive : A_j = (N + S_j) * r_j * tau_j + N * s * tau_j
```

A fixed zero-coupon leg uses the same mechanism with `r_j = K` and `s = 0`.

### 4.9 Order of rate post-processing

```text
observed or compounded rate
  -> * gearing
  -> + spread
  -> cap / floor
  -> finalRateRounding
  -> amount = N * rate * tau
  -> negative interest rate treatment on the amount
```

This order must be pinned by Strata parity tests **(verify)**.

Negative rate treatment:

| FpML | Effect |
| --- | --- |
| `NegativeInterestRateMethod` | a negative amount is paid by the other party |
| `ZeroInterestRateMethod` | amount (including spread) floored at zero |
| `ZeroInterestRateMethodExcludingSpread` | rate floored at zero before the spread is added |

Default rounding when FpML gives none (ISDA 2006 section 8.1): rates to
1e-5 percent, amounts to the currency's smallest unit **(verify against the
applicable definitions)**.

### 4.10 Inflation

```text
zero coupon : N * (I(end - lag) / I(start - lag) - 1)
year on year: N * (I(end_j - lag) / I(start_j - lag) - 1) per period j
```

Reference index interpolation: `MONTHLY`, `INTERPOLATED` (linear in day of
month), and the Japan variant (Strata `INTERPOLATED_JAPAN`).

---

## 5. Discounting

### 5.1 FRA discounting

See section 3.3.

### 5.2 Swap `discounting` element

```text
paid = A / (1 + r_d * tau_d)
```

| `discountingType` | `r_d` |
| --- | --- |
| `Standard` | `discountRate` |
| `FRA` | the period's floating rate |
| `FRAYield` | yield-form discount; confirm against ISDA 2006 section 8.4 before implementing |

`tau_d` uses `discountRateDayCountFraction`, otherwise the leg's day count.
Strata's swap legs do not model this element, so it is an extension to record as
a deviation.

### 5.3 Valuation hook (no curves in this library)

```cpp
struct discount_source
{
    virtual ~discount_source() = default;
    virtual double discount_factor(std::string_view currency, const date& when) const = 0;
};

struct forward_source
{
    virtual ~forward_source() = default;
    virtual double ibor_forward(const ibor_observation& observation) const = 0;
    virtual double overnight_forward(const overnight_index& index, const date& start,
                                     const date& end) const = 0;
    virtual double index_value(const inflation_index& index, const date& month) const = 0;
};
```

Past fixings always come from `fixing_series`. PV is then `sum(cf * DF)`. The
split mirrors Strata's `RatesProvider`. A compounded OIS forward derived from
discount factors, `(DF(s) / DF(e) - 1) / tau`, is exact only when there is no
lookback, lockout, cut-off or daily cap.

### 5.4 Legacy IBOR fallbacks

Legacy LIBOR trades still appear in FpML. The fallback rate is the overnight
replacement rate compounded in arrears with a 2-business-day backward shift,
plus a fixed spread adjustment:

| Index | 1M | 3M | 6M | 12M |
| --- | --- | --- | --- | --- |
| USD LIBOR | 0.11448% | 0.26161% | 0.42826% | 0.71513% |
| GBP LIBOR | | 0.1193% | 0.2766% | |

Other spread adjustments are loaded as data from the published ISDA fallback
table rather than hard-coded.

---

## 6. Market defaults for the major currencies

These defaults serve three purposes:

- creating trades from conventions, mainly curve instruments from a tenor and a
  quote;
- filling in terms when FpML leaves them out (for example the overnight method
  implied by a 2006 FRO name);
- warning about non-standard terms.

Every row is a fixture to verify against Strata (`IborIndexData.csv`,
`OvernightIndexData.csv`, `FloatingRateNameData.csv`, and the `*Conventions`
classes), not ground truth. The library carries its own data table; Strata's
Apache-licensed CSVs are not vendored.

### 6.1 Overnight indices

2021 FRO names. An alias table maps 2006 names, for example
`USD-SOFR-COMPOUND`, `EUR-EuroSTR-COMPOUND`, `GBP-SONIA-COMPOUND`.

| Ccy | Index | FRO | Day count | Fixing calendar | Publication lag |
| --- | --- | --- | --- | --- | --- |
| USD | SOFR | `USD-SOFR` | ACT/360 | USGS | 1 |
| USD | Fed Funds (EFFR) | `USD-Federal Funds` | ACT/360 | USNY | 1 |
| EUR | €STR | `EUR-EuroSTR` | ACT/360 | EUTA | 1 |
| GBP | SONIA | `GBP-SONIA` | ACT/365F | GBLO | 0 |
| JPY | TONA | `JPY-TONA` | ACT/365F | JPTO | 1 |
| CHF | SARON | `CHF-SARON` | ACT/360 | CHZU | 0 |
| CAD | CORRA | `CAD-CORRA` | ACT/365F | CATO | 1 |
| AUD | AONIA | `AUD-AONIA` | ACT/365F | AUSY | 0 |

### 6.2 IBOR indices

| Index | Tenors | Day count | Fixing | Effective / maturity |
| --- | --- | --- | --- | --- |
| EUR EURIBOR | 1M, 3M, 6M, 12M | ACT/360 | T-2 TARGET (EUTA) | spot T+2; MF with EOM |
| AUD BBSW | 1M, 3M, 6M | ACT/365F | T+0 AUSY | **(verify)** BDC |
| JPY TIBOR | 1M, 3M, 6M | ACT/365F | T-2 JPTO | MF **(verify)** |
| SEK STIBOR, NOK NIBOR, DKK CIBOR | 1M, 3M, 6M | ACT/360 | T-2 **(verify)** | MF |

Ceased: USD, GBP, CHF and JPY LIBOR, and CAD CDOR (June 2024). These are kept
for legacy trades with the fallbacks of section 5.4. New FRAs exist mainly in
EUR, AUD, NZD and the Scandinavian currencies.

### 6.3 Term deposits

| Ccy | Spot lag | Day count | Calendar | BDC |
| --- | --- | --- | --- | --- |
| USD | T+2 | ACT/360 | USNY | MF, EOM for month tenors |
| EUR | T+2 | ACT/360 | EUTA | MF, EOM |
| GBP | T+0 | ACT/365F | GBLO | MF, EOM |
| JPY | T+2 | ACT/365F | JPTO | MF, EOM |
| CHF | T+2 | ACT/360 | CHZU | MF, EOM |
| CAD | T+0 **(verify)** | ACT/365F | CATO | MF, EOM |
| AUD | T+1 **(verify)** | ACT/365F | AUSY | MF, EOM |

Short deposits: ON starts T+0, TN starts T+1, SN starts on spot; each runs one
business day.

### 6.4 FRAs

| Ccy | Index | Day count | Dates | Discounting |
| --- | --- | --- | --- | --- |
| EUR | EURIBOR 3M, 6M | ACT/360 | spot T+2; start = spot + m months (MF, EOM); end = start + index tenor; fixing T-2 TARGET; paid at start | ISDA |
| AUD | BBSW 3M, 6M | ACT/365F | fixing on start date **(verify)** | AFMA |
| NZD | BKBM 3M | ACT/365F | **(verify)** | AFMA |
| SEK, NOK, DKK | STIBOR, NIBOR, CIBOR | ACT/360 | spot T+2 **(verify)** | ISDA |

`m x n` notation: start = spot + m months, end = spot + n months.

### 6.5 OIS swaps

All use MF. Tenors up to 1Y are one period paid at maturity. Longer tenors pay
annually, compounded in arrears, with a short initial stub when needed and EOM
rolls when the start is a month end.

| Ccy | Index | Spot | Fixed leg | Float leg | Payment lag | Calendar |
| --- | --- | --- | --- | --- | --- | --- |
| USD | SOFR | T+2 | 1Y ACT/360 | 1Y ACT/360 | 2 business days | USNY (fixing USGS) |
| EUR | €STR | T+2 | 1Y ACT/360 | 1Y ACT/360 | 1 business day | EUTA |
| GBP | SONIA | T+0 | 1Y ACT/365F | 1Y ACT/365F | 0 | GBLO |
| JPY | TONA | T+2 | 1Y ACT/365F | 1Y ACT/365F | 2 business days | JPTO |
| CHF | SARON | T+2 | 1Y ACT/360 | 1Y ACT/360 | 2 business days | CHZU |
| CAD | CORRA | **(verify)** | **(verify)** | **(verify)** | **(verify)** | CATO |
| AUD | AONIA | **(verify)** | **(verify)** | **(verify)** | **(verify)** | AUSY |

### 6.6 IBOR swaps

| Ccy | Spot | Fixed leg | Float leg |
| --- | --- | --- | --- |
| EUR | T+2 | annual; day count must match the selected convention profile **(verify)** | EURIBOR tenor selected explicitly, e.g. EUR3M maps to 3M regardless of swap length; ACT/360, MF, EUTA |
| AUD | T+1 | up to 3Y: quarterly ACT/365F; above 3Y: semi-annual ACT/365F | BBSW 3M up to 3Y, BBSW 6M above |

### 6.7 Short-term interest-rate futures

Check each row against the exchange rulebook.

| Contract | Exchange | Index and method | Reference period | Last trade date | Value |
| --- | --- | --- | --- | --- | --- |
| 3M SOFR (SR3) | CME | SOFR, compounded | IMM date of contract month to next IMM date | business day before the period ends | $25/bp |
| 1M SOFR (SR1) | CME | SOFR, averaged | calendar month | last business day | per rulebook |
| 30D Fed Funds (ZQ) | CME | EFFR, averaged | calendar month | last business day | $41.67/bp |
| 3M SONIA | ICE | SONIA, compounded | IMM to IMM | business day before the period ends | £25/bp |
| 3M EURIBOR | ICE | EURIBOR 3M fixing | starts on the 3rd Wednesday | 2 TARGET days before the 3rd Wednesday | €25/bp |
| 3M €STR | ICE, Eurex | €STR, compounded | IMM to IMM | per rulebook | per rulebook |
| 3M SARON | ICE, Eurex | SARON, compounded | IMM to IMM | per rulebook | per rulebook |
| 3M CORRA (CRA) | MX | CORRA, compounded | IMM to IMM | per rulebook | per rulebook |
| 3M TONA | JPX, CME | TONA, compounded | IMM to IMM | per rulebook | per rulebook |
| 90-day bank bill (IR) | ASX | BBSW 3M, yield basis | from the 2nd Friday | business day before the 2nd Friday (existing IMMAUD rule) | A$1M face |
| 30-day interbank cash rate (IB) | ASX | cash rate, averaged | calendar month | per rulebook | per rulebook |

### 6.8 Inflation

| Index | Lag | Interpolation |
| --- | --- | --- |
| USD CPURNSA (US CPI-U NSA) | 3M | interpolated |
| EUR HICPxT | 3M | monthly |
| GBP UK RPI | 2M | monthly |
| FRF CPI ex-tobacco | 3M | interpolated |
| JPY CPI ex-fresh food | 3M | Japan interpolation |

---

## 7. FpML reader changes

### 7.1 API

The trade reader belongs to the optional Instrument adapter. Existing
`datetime::fpml::document::read_swap_legs()` keeps its current contract and
does not depend on the new reader.

```cpp
namespace instrument::fpml
{
struct read_options
{
    datetime::fpml::read_options validation_options_;
    /// Party id or href identifying "us"; required by read_trades().
    std::string our_party_;
};

INSTRUMENT_API std::vector<trade> read_trades(
    std::string_view xml,
    const read_options& options,
    const reference_data& references);
}  // namespace instrument::fpml
```

### 7.2 Product dispatch

`read_trades()` inspects the element in the `product` substitution group under
each `trade`:

| Element | Handling |
| --- | --- |
| `termDeposit` | section 3.2 |
| `fra` | section 3.3 |
| `instrumentTradeDetails` with `future` | section 3.4 |
| `swap` | section 3.5 |
| `bulletPayment` | fee-style cashflow (optional, phase 2) |
| anything else | `std::invalid_argument` naming the element |

### 7.3 Strictness

- Each product has an allow-list of supported elements. An unsupported element
  that changes economics throws with its path; nothing is silently dropped.
- Cached values (`interest`, `calculationPeriodNumberOfDays`, `adjustedDate`,
  `cashflows` with `cashflowsMatchParameters = true`) are checked and
  contradictions throw, as the reader already does for cached adjusted dates.
- Missing calendars throw, as today.

### 7.4 Business rules

Implement product-specific economic validation for `fra` and `termDeposit`
in the Instrument adapter, reusing the invalid-document fixture approach in
`Testing/Reference/fpml/validation/`. Continue using DateTime's schema, reference
and implemented business-rule validation without introducing economic product
types into DateTime.

---

## 8. Verification strategy

Three independent sources of expected values, never the code under test:

1. **FpML examples.** `cashflows` blocks with `cashflowsMatchParameters = true`
   in the FpML 5.13 archive examples.
2. **Strata reference generator.** Extend `Testing/Reference/strata/` (pinned
   `2.12.78`) with generators, for example `FraReference`,
   `TermDepositReference`, `OvernightComputationReference` and
   `ConventionReference`, emitting `.inc` fixtures like the existing
   `schedules.inc` and `day_counts.inc`.
3. **Hand-worked ISDA examples.** Literal expected values from the ISDA 2006 and
   2021 Definitions worked examples (compounding methods, linear interpolation,
   overnight compounding with lookback and shift).

For the IR workflow considered here, GS Quant's
[Instrument implementation](https://developer.gs.com/docs/gsquant/api/_modules/gs_quant/instrument/core.html)
dispatches instrument resolution through `ResolvedInstrumentValues` with a
default `GsRiskApi` provider. Use its product model and pricing workflow as
design references, not as an offline numerical oracle. The companion design
separates market-dependent template materialization from deterministic trade
resolution and records requirements for any future service comparison.

Test files (new, registered in CMake and Bazel):

| Test | Covers |
| --- | --- |
| `TestRateIndex.cpp` | registry, FRO aliases, index data parity |
| `TestTermDeposit.cpp` | conventions, interest, FpML mapping |
| `TestFra.cpp` | dates, all discounting methods, interpolation, FpML mapping |
| `TestRateComputation.cpp` | sections 4.1 to 4.10 |
| `TestSwapEconomics.cpp` | notional steps, stubs, compounding, negative rates, rounding |
| `TestRateFuture.cpp` | contract specs, reference periods, last trade dates |
| `TestFpmlTrades.cpp` | `read_trades()` dispatch, party selector, strictness |

Every phase reports the commands actually run (`Scripts/setup.py`,
`Scripts/setup_bazel.py`) and any missing toolchains.

---

## 9. Phased roadmap

These phases describe eventual product coverage. The production plan's
milestones govern implementation order and deliver the short-constructor swap,
resolver, priceable and working calibration slice before expanding coverage.
New economic tests belong in the new projects and are registered independently
in their CMake and Bazel definitions.

| Phase | Scope | New fixtures |
| --- | --- | --- |
| 0 | Index registry, FRO aliases (2006 and 2021), `fixing_series`, `rate_computation` variant | Strata index data parity |
| 1 | Term deposits and FRAs end to end; `read_trades()`; party selector | FpML 5.13 archive FRA and term-deposit examples (file names to confirm); Strata `FraReference` |
| 2 | Swap economics: fixed and IBOR, notional amounts, steps, stubs with interpolation, compounding methods, negative rates, rounding, known amounts | archive examples ex02 (stub, amortising), ex03 (compounding), ex04 (arrears, step-up, fee), ex05 (long stub) |
| 3 | Overnight: compounding, averaging and compounded index with lookback, shift, lockout and cut-off; daily caps; IBOR fallbacks; BRL | ex07 (OIS) and the existing ex30; Strata overnight computations |
| 4 | Futures contract specs, the `instrumentTradeDetails` route, trades created from conventions | dates checked against rulebooks |
| 5 | Inflation, cross-currency MTM amounts, the swap `discounting` element, valuation hook, caps and floors | |

---

## 10. Implementation decisions

1. **Construction.** Short constructors select immutable, versioned conventions;
   explicit FpML terms override eligible defaults. A missing calibration quote
   remains an explicit parameter and is not silently set to ATM or zero.
2. **Resolution.** One DateTime-backed resolver produces reusable simple
   priceables for ordinary valuation and calibration; solver iterations do no
   schedule generation or convention lookup.
3. **Boundary.** Product economics live in Instrument, concrete inputs in
   MarketData and calibration in its optional `MarketData::Calibration` target.
   DateTime's public API remains date-focused.
4. **Unverified formulas.** Reject `ISDAYield`, `FRAYield` and other unverified
   calculations until authoritative examples and reference fixtures establish
   their behavior.
5. **Unsupported terms.** Reject unsupported economic terms with diagnostics;
   partially mapped trades cannot be priced or used as calibration nodes.
6. **Futures input.** Support both the verified FpML route and direct construction
   from versioned exchange specifications in the futures product phase.

---

## 11. References

- FpML 5.13 Recommendation 2, Confirmation view (embedded schemas,
  archive SHA-256 in `Testing/Reference/fpml/README.md`).
- ISDA 2006 Definitions: section 6.3 (compounding), section 8.1 (rounding),
  section 8.3 (linear interpolation), section 8.4 (discounting).
- ISDA 2021 Interest Rate Derivatives Definitions: overnight rate compounding
  and averaging, compounded index, FRA yield discounting.
- OpenGamma Strata `v2.12.78`: `Fra`, `TermDeposit`, `RateCalculationSwapLeg`,
  `OvernightRateCalculation`, `OvernightAccrualMethod`, `CompoundingMethod`,
  `FraDiscountingMethod`, `NegativeRateMethod`, `FloatingRateName`,
  `IborFutureContractSpec`, `OvernightFutureContractSpec`, and the
  `*Conventions` classes.
- OpenGamma Strata architecture: [product model](https://strata.opengamma.io/product_model/),
  [calculation flow](https://strata.opengamma.io/calculation_flow/),
  [measure requirements](https://strata.opengamma.io/add_measure/) and
  [curve groups](https://strata.opengamma.io/apidocs/com/opengamma/strata/market/curve/RatesCurveGroupDefinition.html).
- GS Quant: `IRSwap`, `IRBasisSwap`, `IRXccySwap`, `InflationSwap` instrument
  fields; [instrument resolution](https://developer.gs.com/docs/gsquant/pricing-and-risk/instruments/),
  [pricing context](https://developer.gs.com/docs/gsquant/pricing-and-risk/pricing-context/),
  [measures](https://developer.gs.com/docs/gsquant/pricing-and-risk/measures/) and
  [scenarios](https://developer.gs.com/docs/gsquant/pricing-and-risk/scenarios/)
  (product and workflow design references).
- Exchange rulebooks: CME, ICE Futures Europe, Eurex, Montréal Exchange, JPX, ASX.
- Repository: `docs/swap-schedules.md`, `docs/day-count-fractions.md`,
  `docs/business-day-conventions.md`.
