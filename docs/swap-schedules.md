# Swap schedules from resolved FpML terms

Include `schedule/schedule.h` and construct one `datetime::schedule` for each swap leg.
`schedule/schedule_parameters.h` contains the parameters and fluent builder;
payment/reset configuration, period records and enums each have their own header
under `schedule/`. The implementation lives in `src/schedule/`.
Include `schedule/schedule.h`. Aggregate initialization of `schedule_parameters`
remains supported.
The generator accepts resolved dates, frequencies, conventions and calendars;
callers can supply parameters directly or use the optional `DateTime::Fpml`
XML component described below. Holiday calendars remain caller-supplied.
Fixed and IBOR legs share the accrual/payment generator; a
floating leg additionally supplies reset/fixing rules.
Optional FX reset and principal exchange schedules support MTM cross-currency
legs while preserving separate interest-rate fixing rules.

The model follows FpML's
[CalculationPeriodDates](https://www.fpml.org/spec/fpml-5-7-9-rec-4/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-7_xsd/complexTypes/CalculationPeriodDates.html),
[PaymentDates](https://www.fpml.org/spec/fpml-5-8-9-rec-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-8_xsd/complexTypes/PaymentDates.html)
and [ResetDates](https://www.fpml.org/spec/fpml-5-3-2-wd-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-3_xsd/complexTypes/ResetDates.html)
components. It generates dates and year fractions, not interest amounts or
valuations.

## Coupon and rate periods

A schedule is the date source for one leg. A coupon accrual is a
`calculation_period`. Both `coupon_periods()` and `periods()` return the same
vector. `coupon_periods(payment)` returns a span over the accruals grouped into
one payment. The payment's `first_period_` is the index of its first coupon in
the full vector.

Each coupon has contractual `reset_periods_`. The schedule also holds one
[rate schedule](../include/schedule/rate_schedule.h) per coupon, beside the
accruals rather than inside `calculation_period`, because the benchmark dates
are resolved after the grid is generated. A rate schedule contains one
[rate period](../include/schedule/rate_period.h) per benchmark observation.
Read the rows with `schedule.rate_periods(coupon)` using the leg-wide coupon
index. For a payment and an accrual within it, use
`schedule.coupon_rates(payment, accrual)`. This accessor checks both indices
before returning the immutable rate schedule. Copying that handle lets a
detached request keep the observations alive. Each row gives the fixing and publication dates,
the effective and maturity dates for projection, and the interval and fraction
used to weight a daily observation. A lockout can give successive rows the same
fixing and projection dates while their weighting intervals advance.

DateTime generates the contractual grid. A caller with the benchmark calendars
can finish it with `std::move(schedule).with_rate_periods(std::move(rates))`.
Supply one `rate_schedule` per coupon in order, including an empty one for each
coupon without market observations. A different count throws
`std::invalid_argument`. Standalone DateTime schedules initially have empty
rate schedules. Copies of a rate schedule share its immutable rows.

The optional `trade_date()` and `value_date()` preserve the stated dates.
The generator leaves them absent when unspecified.

## Parameter builder

```cpp
#include "schedule/schedule.h"
#include "schedule/schedule_parameters.h"

int main()
{
    namespace dt = datetime;
    const auto parameters = dt::schedule_parameters::builder()
        .with_effective_date(dt::date(2024, 1, 31))
        .with_termination_date(dt::date(2025, 1, 31))
        .with_calculation_period_frequency(dt::tenor("3M"))
        .with_roll_convention(dt::business_day_convention::from_string("EOM"))
        .with_payments(dt::payment_convention{})
        .with_fx_resets(dt::fx_reset_convention{})
        .create();
    const dt::schedule leg(parameters);
    return leg.periods().size() == 4 && leg.payments().size() == 4 ? 0 : 1;
}
```

Every parameter field has a matching one-argument `with_<field>(value)` setter,
without the data member's trailing underscore. Optional fields accept either a
value or `std::nullopt`; convention pointers accept `nullptr` to clear them.
The defaults match aggregate construction, which remains supported. Set the
fields by name or with the builder: C++ does not allow designated initializers
for the inherited fields. Effective/termination inputs accept `date` or `tenor`.

`create()` returns a `schedule_parameters` value snapshot. It neither consumes
the builder nor generates dates: `schedule(parameters)` performs the existing
validation and throws for invalid terms. A later setter or creation does not
change an earlier parameter value. Convention/calendar pointers keep their
existing shared ownership. Use `schedule_parameters_builder(existing_parameters)`
to start from an existing configuration and change selected fields.

## Rules and dates

Static rules and trade dates are separate types, so one market convention serves
every trade:

| Type | Holds |
| --- | --- |
| `calculation_period_convention` | Accrual frequency, roll, stub type and adjustments |
| `payment_convention`, `reset_convention`, `fx_reset_convention`, `principal_exchange_convention` | The rules of each optional part |
| `schedule_dates` | Every date of one leg: endpoints, stub boundaries, reference, payment, reset, fixing, exchange and notional-change dates |
| `schedule_parameters` | All of the above by value. It inherits `calculation_period_convention` and `schedule_dates` |
| `schedule_inputs` | References to all of the above, for one call |

Use `schedule_parameters` for a standalone leg. A caller that already holds its
conventions passes `schedule_inputs`, which copies none of them:

```cpp
const dt::schedule leg(dt::schedule_inputs{
    .periods_ = periods, .dates_ = dates, .payments_ = &payments});
```

`schedule_inputs` owns nothing. Build it in the call and never store or return it.

A payment, reset, fixing, exchange or notional-change date without the convention that
uses it throws `std::invalid_argument`, as does `initial_notional_known_` without `fx_resets_`.

## Fixed and floating example

This complete example uses illustrative terms, with a 6M fixed leg and a 3M
floating leg. The calendar contains Saturday/Sunday weekends only; supply the
actual financial business-centre holiday lists for a real trade.

```cpp
#include "schedule/schedule.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_sequence.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "calendar/calendar_single.h"

#include <iomanip>
#include <iostream>
#include <string_view>

void print_leg(std::string_view name, const datetime::schedule& leg)
{
    for (std::size_t i = 0; i < leg.periods().size(); ++i)
    {
        const auto& period = leg.periods()[i];
        const auto& payment = leg.payments()[period.payment_index_.value()];
        std::cout << name << ',' << i << ',' << period.unadjusted_start_date_ << ','
                  << period.unadjusted_end_date_ << ',' << period.adjusted_start_date_ << ','
                  << period.adjusted_end_date_ << ',' << payment.payment_date_ << ',';
        if (!period.reset_periods_.empty())
        {
            std::cout << period.reset_periods_.front().fixing_date_;
        }
        std::cout << ',' << std::setprecision(17) << period.year_fraction_ << '\n';
    }
}

int main()
{
    namespace dt = datetime;
    const auto cal = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);

    dt::schedule_parameters floating;
    floating.effective_date_ = dt::date(2024, 1, 31);
    floating.termination_date_ = dt::date(2025, 1, 31);
    floating.calculation_period_frequency_ = dt::tenor("3M");
    floating.roll_convention_ = dt::business_day_convention::from_string("EOM");
    floating.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::MODIFIED_FOLLOWING, cal);
    floating.day_count_fraction_ = dt::util::make_ptr_const<dt::day_count_fraction>(
        dt::day_count_fraction_enum::ACT_360);
    floating.payments_.emplace();
    // Offset then adjustment, as one convention.
    floating.payments_->payment_dates_roll_convention_ = dt::business_day_convention_sequence::compose(
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("2B"), cal),
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal));
    floating.resets_.emplace();
    floating.resets_->fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), cal);

    auto fixed = floating;
    fixed.calculation_period_frequency_ = dt::tenor("6M");
    fixed.day_count_fraction_ = dt::util::make_ptr_const<dt::day_count_fraction>(
        dt::day_count_fraction_enum::B_30E_360);
    fixed.resets_.reset();

    std::cout << "leg,period,unadjusted_start,unadjusted_end,accrual_start,accrual_end,"
                 "payment_date,fixing_date,year_fraction\n";
    print_leg("fixed", dt::schedule(fixed));
    print_leg("floating", dt::schedule(floating));
}
```

Link the example with `DateTime::DateTime` in CMake or `//:DateTime` in Bazel.
`Examples/FindPackageExample/main.cpp` also compiles and exercises the public
schedule API through the installed package.

## Optional FX resets and principal exchanges

Starting with the floating-leg parameters above, add the following before
constructing the schedule. This snippet reuses the illustrative calendar;
the FX fixing and interim settlement calendars can each be different.

```cpp
floating.fx_resets_.emplace();
floating.fx_resets_->fixing_roll_convention_ = dt::business_day_convention_sequence::compose(
    dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), cal),
    dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING, cal));
// Set true only when the caller supplies the first payment period's notional.
floating.initial_notional_known_ = false;
floating.principal_exchanges_.emplace();
floating.principal_exchanges_->initial_exchange_ = true;
floating.principal_exchanges_->intermediate_exchange_ = true;
floating.principal_exchanges_->final_exchange_ = true;
const dt::schedule mtm(floating);

for (const auto& payment : mtm.payments())
{
    if (payment.fx_fixing_date_)
    {
        std::cout << "FX fixing: " << *payment.fx_fixing_date_ << '\n';
    }
}
for (const auto& exchange : mtm.principal_exchanges())
{
    std::cout << "Principal: " << exchange.payment_date_
              << ", notional from payment " << exchange.payment_index_ << '\n';
}
```

Both extensions require `payments_`; either may be omitted independently.
Without them, payment FX dates are empty and there are no principal events.
FX resets occur once per **payment period**, including grouped or term payments.
The anchor is its adjusted start (default) or end, selected by
`fixing_relative_to_`; the FX offset and adjustment are independent of coupon
and interest-rate fixing rules. The observation is the payment object's
`fx_fixing_date_`; the anchor is not kept. Use the accrual's
`payment_index_` to find the FX observation applying to its notional.
`initial_notional_known_` skips the observation for the entire first payment group.
Null FX offsets mean zero; index-specific defaults must be supplied by the caller.
For calendar-day offsets, use `business_day_convention_offset`, for example with
`tenor("-2D")`, composed with the actual FX calendar's fixing adjustment.

The initial principal exchange is at the adjusted accrual start without the
coupon lag. Final exchange is on the last coupon payment date. As in Strata,
interim exchanges default to the preceding coupon payment date and retain two
events: `INTERMEDIATE_RETURN` references the old payment period's notional;
`INTERMEDIATE_RESET` references the new one. Each carries its own optional
`fx_fixing_date_`. `INITIAL` and `INTERMEDIATE_RESET` run opposite to the swap
leg's pay/receive direction; `INTERMEDIATE_RETURN` and `FINAL` run with it.
Events are emitted in payment-period order, start movement then end movement,
and are not sorted or netted. The caller converts notionals before netting.
If there are no FX observations, the notional is treated as constant and
intermediate exchanges are omitted. Initial/final exchanges remain available.

`intermediate_exchange_roll_convention_` shifts and then adjusts the interim date
from the preceding coupon payment date (compose the offset and its adjustment
with `business_day_convention_sequence::compose`). Resolve FpML `href` references into
that supported anchor before supplying the offset; arbitrary reference graphs
are not interpreted. These overrides leave coupon and initial/final exchange
dates unchanged.

## FpML field mapping

All C++ enums explicitly use `int` as their underlying type, with
`UPPER_SNAKE_CASE` enumerators, as required by [AGENTS.md](../AGENTS.md).
Class and struct data members, including public configuration fields, end in
`_`. Member functions and accessors keep their existing names.

| FpML term | C++ input |
| --- | --- |
| `effectiveDate/unadjustedDate` | `effective_date_` |
| `terminationDate/unadjustedDate` | `termination_date_` |
| `calculationPeriodFrequency` | `calculation_period_frequency_ = tenor("3M")`, etc. |
| Frequency `T` | Leave `calculation_period_frequency_` unspecified |
| `rollConvention` | `roll_convention_` |
| `stubPeriodType` | `stub_period_type_`: `NONE`, `SHORT_INITIAL`, `LONG_INITIAL`, `SHORT_FINAL`, `LONG_FINAL`; ignored when a regular boundary is stated |
| `firstPeriodStartDate` | `first_period_start_date_` and its optional adjustment |
| `firstRegularPeriodStartDate` | `first_regular_period_start_date_` |
| `lastRegularPeriodEndDate` | `last_regular_period_end_date_` |
| `calculationPeriodDatesAdjustments` | `calculation_period_dates_roll_convention_` |
| Effective/termination date adjustments | Optional `effective_date_roll_convention_` / `termination_date_roll_convention_` |
| `dayCountFraction` | `day_count_fraction_`, constructed with the basis and optional BUS/252 calendar |
| `paymentDates` | Optional `payments_` configuration |
| `paymentFrequency` | `payments_->payment_frequency_`; omitted = accrual frequency; `payment_term_ = true` means `T` |
| `payRelativeTo` | `payments_->pay_relative_to_`, calculation period start or end |
| `paymentDaysOffset` + `paymentDatesAdjustments` | `payments_->payment_dates_roll_convention_`, composed in that order |
| `resetRelativeTo` | `resets_->reset_relative_to_`, calculation period start or end |
| `resetDatesAdjustments` | `resets_->reset_dates_roll_convention_` |
| `fixingDates` | `resets_->fixing_roll_convention_` (offset then its adjustment) |
| `fxLinkedNotionalSchedule/varyingNotionalFixingDates` | `fx_resets_->fixing_relative_to_` and `fixing_roll_convention_` (offset then its adjustment), after reference resolution |
| `fxLinkedNotionalSchedule/initialValue` | Caller retains the amount; set `initial_notional_known_ = true` |
| `fxLinkedNotionalSchedule/varyingNotionalInterimExchangePaymentDates` | `principal_exchanges_->intermediate_exchange_roll_convention_` (offset then its adjustment), relative to preceding coupon payment |
| `principalExchanges` | `principal_exchanges_->initial_exchange_`, `intermediate_exchange_`, `final_exchange_` |
| `constantNotionalScheduleReference`, `varyingNotionalCurrency`, `fxSpotRateSource` | Caller-owned amounts, currency linkage and FX source; no date-generation input |

The FX mapping follows FpML's
[FxLinkedNotionalSchedule](https://www.fpml.org/spec/fpml-5-8-7-rec-1/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-8_xsd/complexTypes/FxLinkedNotionalSchedule.html)
and [PrincipalExchanges](https://www.fpml.org/spec/fpml-5-8-9-rec-2/html/confirmation/schemaDocumentation/schemas/fpml-shared-5-8_xsd/complexTypes/PrincipalExchanges.html).

Calendars are explicit `ptr_const<calendar>` values. `calendar`
(`calendar/calendar.h`) is the interface; `calendar_single` holds one weekend
rule and holiday list, and `calendar_sequence` combines several calendars: a
date is a business day only if it is one in every calendar, as Strata's
`CombinedHolidayCalendar`. `calendar_union` is the opposite combination: a
date is a business day if it is one in any calendar. Named calendars live in
`calendar_registry`; `calendar_registry::from_string("GBLO+USNY")` returns a
`calendar_sequence` and `calendar_registry::from_string("GBLO~USNY")` a
`calendar_union`, as Strata's `LinkedHolidayCalendar`. `+` binds tighter
than `~`.

A nonzero business-day offset requires a calendar even if it has no
holidays. A zero offset leaves the anchor unchanged; its separate date
adjustment can still roll it.

## Generation rules

Regular boundaries are generated from their original anchor before business-day
adjustment. For example, a monthly grid from January 31 retains March 31 after
clamping the February date. Supported rolls are `NONE`, `EOM`, numeric days
1..30, `IMM`, `IMMAUD`, `IMMCAD`, `IMMNZD`, and `MON`..`SUN` for whole-week
frequencies. The factory rejects `31`; use `EOM` for month-end. IMM variants
use the same registered business-centre calendars as the existing convention
implementations.

Short/long initial stubs generate backwards from termination; final stubs
generate forwards from the start. A long stub absorbs the adjacent regular
period only when there is an irregular remainder. Alternatively, explicit
regular-start/end dates can specify initial and final stubs together. Explicit
boundaries must enclose at least one regular period. They win over
`stub_period_type_`, which is then ignored everywhere, including ICMA nominal periods,
payment grouping and compounding. With `NONE`, an irregular remainder is an error; stubs are never
introduced silently. `first_period_start_date_` can precede the effective date.
`max_periods_` bounds generation work and output size, with a default of 100,000.

Accrual boundary adjustments default to the calculation-period adjustment;
endpoint overrides apply independently. Adjusted dates must remain strictly
increasing; the generator rejects collapsed periods. Year fractions use adjusted
accrual boundaries by default; set `use_adjusted_dates_for_day_count_ = false`
to use the unadjusted boundaries.

Payments use an adjusted calculation-period start/end anchor, apply a signed
calendar/business-day offset, then apply the payment adjustment. Calculation periods may be grouped into coarser payments when the payment
frequency is an integral multiple. Initial/final payment stubs are supported;
each payment boundary must coincide with an unadjusted calculation boundary. Payment objects
expose `first_period_` and `period_count_`; accrual periods expose `payment_index_`.
Term payments can cover an entire leg, including accrual stubs.

Resets use an adjusted accrual start/end, apply reset adjustments, then the
business-day fixing offset and fixing adjustment. A separate reset frequency
can produce several observation intervals within one accrual. Fixed legs can omit resets
entirely; legs without payment configuration generate accruals only.

### Unstated adjustments

One rule covers every adjustment left null: it inherits
`calculation_period_dates_roll_convention_`.

| Field | Null means | Stated `NONE` means |
| --- | --- | --- |
| `effective_date_roll_convention_`, `termination_date_roll_convention_`, `first_period_start_date_roll_convention_` | The accrual rule | Unadjusted |
| `payment_dates_roll_convention_`, `reset_dates_roll_convention_` | The accrual rule | Unadjusted |
| `fixing_roll_convention_`, exchange and cut-off rules, relative-date rules | No move | No move |

An endpoint stated relative to another date is already adjusted, so it inherits nothing.
A stated payment offset without an adjustment is complete and inherits nothing either:
compose it with the adjustment it needs. Build a stated `NONE` with
`business_day_convention::from_string("NONE")`.

### Payment and reset adjustment fields

`payment_convention` has two payment offsets because they are different kinds of value:

- `payment_calendar_offset_` is a `tenor` (for example `1M`) added to the payment anchor by
  plain date arithmetic. It is FpML `paymentDaysOffset` with `dayType = Calendar`.
- `payment_dates_roll_convention_` is a `business_day_convention`: the business-day
  `paymentDaysOffset` composed with `paymentDatesAdjustments`.

The calendar offset applies first, then the business-day rule. FpML states only one
`paymentDaysOffset`, so FpML input sets at most one of them. The DateTime FpML reader
puts a calendar offset inside `payment_dates_roll_convention_` as a `business_day_convention_offset`.
The Instruments resolver uses `payment_calendar_offset_`, because its string payment
rule counts only business days.

`reset_convention` has one reset adjustment, `reset_dates_roll_convention_` (FpML
`resetDatesAdjustments`). A second field, `reset_period_dates_adjustments_`, used to
adjust the boundaries that `per_calculation_period_` divides. It was removed because
no published standard has it:

- FpML `resetDates` has only `resetDatesAdjustments`.
- GS Quant `IRSwap`, `IRBasisSwap` and `IRXccySwap` have no reset or fixing adjustment,
  only one business-day convention per leg (`gs_quant/target/instrument.py`).
- Only Strata `ResetSchedule.businessDayAdjustment` had a matching field.

With `per_calculation_period_`, `reset_dates_roll_convention_` now adjusts the dividing
boundaries, including the accrual's own ends. Null inherits the accrual's adjustment.
Each boundary then becomes a reset date after a second pass of the
same rule, which changes nothing for the usual conventions (FOLLOWING, MODFOLLOWING,
PRECEDING).

## FpML 5.13 Confirmation date controls

The target is the resolved swap-leg date components of FpML 5.13 Confirmation.
The core library generates dates and weights. `DateTime::Fpml` additionally reads
5.13 Confirmation XML and validates it against the official Recommendation 2
schemas and implemented semantic checks. Complete business-rule coverage is still
unfinished. Passing the unit suite is not a claim of 100% FpML conformance.
The older adapter, which reads XML through the Serialization library, remains local
to the tests for the three 5.8 fixtures and the official 5.13 relative-date example.

| FpML term | Public date control |
| --- | --- |
| `relativeEffectiveDate`, `relativeTerminationDate`, `dateRelativeTo` | `relative_date_convention` in the effective/termination variant; `reference_dates_` supplies named dates or reference chains |
| `AdjustedRelativeDateOffset` | `offset_roll_convention_` (a `business_day_convention_offset` composed with its adjustment), then `relative_date_roll_convention_` |
| Explicit cashflow calculation dates | `explicit_unadjusted_dates_` and optional `explicit_adjusted_dates_` |
| `firstPaymentDate`, `lastRegularPaymentDate` | Same-named snake-case members of `schedule_dates`; dates identify payment anchors before lag/adjustment |
| `payRelativeTo` | All five values: calculation start/end, reset, valuation and last pricing |
| `resetDatesReference`, `valuationDatesReference` | Resolve the reference to `schedule_dates::payment_reference_dates_`, one anchor per payment; reset-relative payments can also use the last reset of their group |
| `resetFrequency` | `reset_frequency_`; omitted retains one reset per accrual, `term_` shares one observation across the leg |
| `weeklyRollConvention` | `reset_roll_convention_`: a weekday rule such as `(NEXT_MON)`, or TBILL on the New York calendar; or externally resolved `explicit_reset_dates_` |
| `initialFixingDate` | `initial_fixing_date_`, or the `initial_fixing_roll_convention_` rule (offset then its adjustment) |
| `rateCutOffDaysOffset` | `rate_cut_off_roll_convention_`, a shift back on the business centers of `resetDatesAdjustments`; only the final calculation period contributing to each payment is affected |
| Calculation-period FX notionals | `fx_reset_convention::frequency_ = CALCULATION_PERIOD`, independent of payment grouping |
| `firstCompoundingPeriodEndDate` | `first_compounding_period_end_date_` with `compounding_ = true`; `compounding_frequency_` defaults to calculation frequency |
| Principal settlement references | Resolved initial/final exchange dates, independent endpoint offsets/adjustments, and existing interim offset/adjustment |
| Non-FX notional steps | `notional_change_dates_` identifies internal adjusted accrual boundaries for paired principal movements |
| Schedule-dependent day counts | `day_count_context`, inferred from the leg or supplied explicitly with `with_day_count_context` |

Named date references are resolved without recursive calls. Missing IDs, cycles,
invalid dates and overflowing offsets throw. `effectiveDate` and `terminationDate`
are reserved IDs for this leg's inputs and cannot be redefined. Relative offsets
reference their adjusted endpoint anchors. A relative endpoint is not subsequently
readjusted using the calculation calendar unless an explicit endpoint override is
supplied. Optional cached `adjusted_date_` values must agree with the derived date
before `relative_date_roll_convention_`. Convenience tenor
inputs retain their old semantics: effective tenor relative to `anchor_date_`,
termination tenor relative to the resolved effective date. XML IDs referring to
other legs or non-date objects must be resolved/typed by the caller before they
are supplied here. The reference map is not an XML reference validator.

Explicit unadjusted accruals must be strictly increasing and match the resolved
accrual endpoints. Explicit adjusted boundaries must have the same count and
remain strictly increasing. These inputs preserve supplied cashflow dates;
they do not reconcile an entire FpML `cashflows` document against its parameters.
`calculation_period::is_stub_` records irregular or explicitly designated stubs.

A coarser periodic payment frequency must be an integral multiple of calculation
frequency, as required by FpML. An arbitrary non-divisible legacy payment grid is
not accepted. In arrears, the first-payment anchor closes the initial payment
group and the last-regular anchor closes the regular grid. In advance, the first
payment references the first calculation start and the last regular payment
references the start of its regular group. Offsets/adjustments are applied after
group construction. Resolved valuation/pricing references are mandatory for those
payment bases; they are never guessed from accrual dates.
With `combine_equal_adjusted_periods_`, the payment grid counts from the stated
dates. A payment boundary that is dropped moves to the boundary it joins, and a
payment left without accruals joins the next one.

`calculation_period::reset_periods_` contains every observation and its applicable
`[start_date_, end_date_)` interval, retaining weekend weights. It is empty without
rate resets, and its first entry is the period's first observation. Daily resets
require `reset_roll_convention_`, PRECEDING on the reset calendar, and use
start-relative observations.
Daily, weekly and monthly reset grids keep one phase across calculation-period
boundaries; coarser observations are shared rather than restarted at each accrual.
Weekly resets require a `reset_roll_convention_` that names one day per week (a
weekday or TBILL), or explicit observation dates. TBILL uses
Monday, or Tuesday when that Monday is a New York holiday. Explicit dates can
represent externally determined auction dates. Initial fixing rules apply once
per leg. Rate cut-offs retain reset dates and weights, repeating the observation
in effect at the cut-off. Observation counts across the leg are bounded by
`max_periods_`. Rate averaging, observation-shift methodologies and rate formulas
remain the caller's responsibility.

The original FX default remains one observation per payment period. In
`CALCULATION_PERIOD` mode, observations are stored on calculation periods and a
known initial notional skips only the first calculation period. A grouped payment
has no single FX observation; its payment-level FX fields remain empty.
Principal movements carry `calculation_period_index_` when they refer to these
notionals or explicit amortization changes. Calculation-period interim movements
use the adjusted accrual boundary before interim offset/adjustment; the original
payment-period mode retains the previous coupon payment anchor. Initial/final
exchange dates and their calendars can now be configured independently.

`compounding_periods()` provides unadjusted/adjusted subperiod boundaries,
year fractions and payment indices. The first compounding end must lie in the
first payment period. Compounding terms require `compounding_` to be enabled;
they do not implement the monetary effects of `compoundingMethod`.
At the accrual frequency the compounding periods are the accruals themselves,
including their stubs and adjusted dates. At another frequency each payment
period is divided from its own start. A month-based leg without a roll convention
keeps the day it is generated from, so one that starts on 31 January compounds to
31 May, not 30 May.

For the FpML rolls that differ from existing aliases, use
`business_day_convention_from_convention` with `business_day_convention_enum::FRN`,
`SFE` or `TBILL`. FRN adjusts like MODIFIED_FOLLOWING, but the schedule chains
its dates through `next()` (or `previous()` for a backward schedule). These
keep a last-business-day date on the last business day of each later or earlier
month (ISDA 2000 §4.11). Like Strata's `RollConvention.next/previous`, both take
a positive frequency. When a step does not move a month-pinned rule, they retry
with one month. If the result still does not move, they throw rather than
return a date out of order. `advance()` is the signed form: a positive step
calls `next()`, a negative one `previous()`. FRN and TBILL require explicit calendars. The FpML IMMNZD rule
uses Wednesday strictly after the ninth through the bare `IMMNZD` alias. The bare `FRN` string maps to
`business_day_convention_enum::FRN`, so its month-end rule applies; `SFE` and `TBILL` are also accepted. `NEAREST` is accepted as the
FpML business-day convention name. Other existing numeric/EOM/IMM/weekday rolls
remain available.

ACT/ACT ICMA now uses nominal coupon context, including long/short stubs.
ACT/365L uses the coupon frequency and includes leap days in `(start, couponEnd]`
for annual coupons. 30E/360 ISDA retains the February maturity exception.
The standalone two-date APIs retain their existing ACT/365L and 30E/360 ISDA
subsets. ICMA throws without schedule context. **Compatibility correction:**
`ACT/ACT.ICMA` and its aliases now select `ACT_ACT_ICMA`, rather than the old
30E/360 calculation. The legacy `ISMA` enum retains its numeric value and 30E/360
behavior, with the unambiguous canonical name `ISMA30E/360`.

Historical business-centre holiday data and monetary rate/notional calculation
remain external to the date API. Complete FpML business-rule conformance requires
additional rule implementations and validation beyond the checks below.

## Production FpML XML component

Include `fpml/document.h` and link `DateTime::Fpml` with CMake or `//:Fpml` with
Bazel. `DATETIME_ENABLE_FPML=OFF` builds the CMake core without an XML dependency.
The CMake component is enabled by default and exports its own target; libxml2
2.15.4 is pinned in both build systems. An exact installed package is used when
available; otherwise CMake fetches the hash-pinned upstream archive. Installed
static consumers also receive the libxml2 dependency through the package config.
The Bazel archive/install distribution currently packages the core library;
use the Bazel `//:Fpml` target directly for XML support.

```cpp
#include "fpml/document.h"
#include "schedule/schedule.h"

datetime::fpml::read_options options;
options.calendars_["GBLO"] = london_calendar;
options.calendars_["USNY"] = new_york_calendar;
datetime::fpml::document input(xml_text, options);
const auto report = input.validate();
// schema_valid_ is only the XSD result. Inspect diagnostics_, incomplete_checks_
// and fully_valid() separately before treating the document as fully validated.
const auto legs = input.read_swap_legs();
datetime::schedule dates(legs.front().parameters_);
```

The reader accepts namespace prefixes, resolves same-document references and
requires the Confirmation namespace and `fpmlVersion="5-13"`. All 36 XSD files
from the official release are embedded, retaining their license notices. Input
schema locations are ignored. XML DTDs and external resources are rejected;
byte/node/work limits constrain parsing and date generation. Validation copies
the input tree before XSD processing, so repeated and concurrent validation do
not modify the indexed document. A private `fpml513:///` libxml2 input scheme
serves only immutable embedded schemas; caller XML uses a deny-all resource loader.

`read_swap_legs()` returns parameters for supported parametric swap streams after
XSD and implemented-rule checks. It maps relative endpoints, endpoint adjustments,
stubs, payment anchors/lags, reset frequencies/weekly rolls/cutoffs/initial fixings,
FX fixing/interim settlement rules, notional step dates and compounding dates.
It rejects missing holiday calendars, unsupported civil-date representations,
unresolved valuation/pricing schedules, unsupported FX payment-reference
combinations and cashflows marked `cashflowsMatchParameters=false`. Explicit
cashflows must not be silently replaced with regenerated dates.

Semantic checks use schema-derived types, including inheritance and `xsi:type`,
and report FpML rule IDs. Implemented checks cover reference target types,
shared offset/convention consistency, party/account/reference-bank uniqueness,
date/time ordering, calculation/payment/reset frequency relationships, payment
and step-date alignment, stub requirements, early termination and roll restrictions.
The official 5.13 example is XSD-valid but violates `ird-57` because it uses
monthly frequency with `NONE` roll. The production test checks that failure and
uses an explicitly modified parameter-only version for schedule generation.

**Full validation remains unfinished.** `business_rules_complete_` remains false:
the business-process, messaging and other product rule sets are not implemented
in full, and the date/grid checks do not cover every representation or context.
`incomplete_checks_` records this coverage gap. Coding schemes are checked through
the caller's `coding_scheme_validator_(uri, code)`, which returns `true`/`false`
for checked values and `nullopt` for unavailable schemes. Scheme defaults come
from the pinned XSD metadata. The caller must supply authoritative, versioned
code data; unknown schemes keep `coding_schemes_complete_` false. A document with
no detected errors is not automatically fully valid.

Regenerate schema/type data and official negative fixtures from the pinned archive:

```sh
python3 Scripts/embed_fpml_schemas.py confirmation-5-13_xml.zip --negative-tests
```

The generator verifies the release archive SHA-256 and normalizes whitespace.
`Testing/Reference/fpml/validation/manifest.tsv` records original and normalized
checksums. The regression corpus contains 144 active reference/shared/IRD cases;
its exclusions and source provenance are documented in the fixture README.

## Verification

`Testing/Cxx/TestSchedule.cpp` covers stubs, month-end anchoring, daily/weekly/IMM
grids, independent accrual/payment/reset calendars, endpoint overrides, payment
grouping, term dates, invalid inputs, and collapsed periods.
`Testing/Cxx/TestFpml513Schedule.cpp` covers the added relative references,
payment stubs/bases, reset intervals/cut-offs, FX frequency, principal settlement,
compounding dates, ICMA/365L/maturity day counts and FpML-specific rolls.
The XBench suite `datetime.xbench` compares 13 swap schedules and 43 FX-reset schedules with
Strata 2.12.78: every accrual, fixing, payment and principal exchange date. See
[the comparison with Strata](../Testing/Reference/xbench/README.md).
`Testing/Cxx/TestFpmlSchedule.cpp` also builds both legs directly from the actual
FpML vanilla, cross-currency and FX-reset swap XML examples at test runtime.
Its test-only adapter reads the XML through the Serialization library, resolves the
supported references and maps terms into the public builder. Four scenario tests check dates, day counts and
principal events, known initial notionals, relative references, compounding
intervals and invalid XML/references. See the
[FpML fixture sources, calendars and commands](../Testing/Reference/fpml/README.md).

Commands used in this checkout:

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup.py config.build.test --build-dir build-strata-cmake \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup.py config.build.test --build-dir build-schedule-shared \
  --cache off --shared ON --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup_bazel.py build.test --batch --output-root /tmp/datetime-fx-bazel \
  --target //Testing/Cxx:DateTimeCxxTests --target //:datetime_consumer_test --jobs 4
python3 Testing/CMake/verify_integration.py --build-dir build-strata-cmake
python3 Testing/CMake/verify_integration.py --build-dir build-schedule-shared
clang-tidy src/schedule/schedule.cpp src/schedule/schedule_parameters.cpp --quiet \
  -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
git diff --check
```

Validation passed: all 219 CMake tests in both static and shared builds, both
Bazel targets, relocated installed-package consumers for both library types,
and formatting.
Clang-tidy completed with the pre-existing unchecked optional warning in the
relative-date resolver. The complete C++ example above was compiled against
the library and run; its CSV contains two fixed and four floating periods,
with fixing dates on the floating leg. Existing unrelated compiler warnings
remain in older tests.
The optional FX extension of that example was also compiled and run.
The parameter builder example was also compiled and run. Builder tests cover
FX/rate payment grouping, reusable snapshots, optional clearing, relative dates,
explicit stubs, endpoint overrides, day-count inputs and deferred validation.
The initial builder-test run used the wrong monthly-period index for an expected
date/fraction; the corrected expectation passes in both build systems.
Bazel's initial sandboxed run could not resolve `bcr.bazel.build`; rerunning with
network access passed. The pinned Java reference uses Maven 3.9.11 and JDK 21;
neither tool is required for the ordinary C++ build or offline tests.

The first reference-generator run used a nonexistent Strata `Day31` name; it
was corrected to the actual `RollConvention.ofDayOfMonth(31)` API. The first
Debug Bazel run caught the existing tenor parser rejecting a zero string before
the schedule test could run; the test now constructs invalid tenor values
directly and checks the schedule's validation in both build modes. External
Market/PDE and legacy Python integration tests are outside this standalone suite.

Member-style validation additionally ran `clang-tidy` with
`--checks=-*,readability-identifier-naming` over all 34 standalone translation
units, using the repository headers and GoogleTest include path. The broad
initial scan also encountered the preserved `TestStandalone.cpp`, which requires
the unavailable parent-project header `common/interpolator_double_factory.h`;
the final scan excludes it consistently with CMake/Bazel's standalone targets.
The C++17 span fallback was compiled and run separately, and a temporary lint
probe confirmed rejection of missing suffixes on instance/static/constexpr
members. All naming checks passed after the migration.
