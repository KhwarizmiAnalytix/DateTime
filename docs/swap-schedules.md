# Swap schedules from resolved FpML terms

Include `schedule/schedule.h` and construct one `datetime::schedule` for each swap leg.
`schedule/schedule_parameters.h` contains the parameters and fluent builder;
payment/reset configuration, period records and enums each have their own header
under `schedule/`. The implementation lives in `src/schedule/`.
The original `schedule.h` remains a forwarding header for existing callers.
The generator accepts resolved dates, frequencies, conventions and calendars;
XML parsing, business-centre lookup and FpML `href` resolution are the caller's
responsibility. Fixed and IBOR legs share the accrual/payment generator; a
floating leg additionally supplies reset/fixing rules.
Optional FX reset and principal exchange schedules support MTM cross-currency
legs while preserving separate interest-rate fixing rules.

The model follows FpML's
[CalculationPeriodDates](https://www.fpml.org/spec/fpml-5-7-9-rec-4/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-7_xsd/complexTypes/CalculationPeriodDates.html),
[PaymentDates](https://www.fpml.org/spec/fpml-5-8-9-rec-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-8_xsd/complexTypes/PaymentDates.html)
and [ResetDates](https://www.fpml.org/spec/fpml-5-3-2-wd-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-3_xsd/complexTypes/ResetDates.html)
components. It generates dates and year fractions, not interest amounts or
valuations.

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
        .with_payments(dt::payment_dates{})
        .with_fx_resets(dt::fx_reset_dates{})
        .create();
    const dt::schedule leg(parameters);
    return leg.periods().size() == 4 && leg.payments().size() == 4 ? 0 : 1;
}
```

Every parameter field has a matching one-argument `with_<field>(value)` setter,
without the data member's trailing underscore. Optional fields accept either a
value or `std::nullopt`; convention pointers accept `nullptr` to clear them.
The defaults match aggregate construction, which remains supported, including
designated initializers. Effective/termination inputs accept `date` or `tenor`.

`create()` returns a `schedule_parameters` value snapshot. It neither consumes
the builder nor generates dates: `schedule(parameters)` performs the existing
validation and throws for invalid terms. A later setter or creation does not
change an earlier parameter value. Convention/calendar pointers keep their
existing shared ownership. Use `schedule_parameters_builder(existing_parameters)`
to start from an existing configuration and change selected fields.

## Fixed and floating example

This complete example uses illustrative terms, with a 6M fixed leg and a 3M
floating leg. The calendar contains Saturday/Sunday weekends only; supply the
actual financial business-centre holiday lists for a real trade.

```cpp
#include "schedule/schedule.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_shift.h"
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
        if (period.fixing_date_)
        {
            std::cout << *period.fixing_date_;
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
    floating.calculation_period_dates_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::MODIFIED_FOLLOWING, cal);
    floating.day_count_fraction_ = dt::util::make_ptr_const<dt::day_count_fraction>(
        dt::day_count_fraction_enum::ACT_360);
    floating.payments_.emplace();
    floating.payments_->payment_days_offset_ =
        dt::util::make_ptr_const<dt::business_day_convention_shift>(2, cal);
    floating.payments_->payment_dates_adjustments_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::FOLLOWING, cal);
    floating.resets_.emplace();
    floating.resets_->fixing_dates_ =
        dt::util::make_ptr_const<dt::business_day_convention_shift>(-2, cal);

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
floating.fx_resets_->fixing_days_offset_ =
    dt::util::make_ptr_const<dt::business_day_convention_shift>(-2, cal);
floating.fx_resets_->fixing_dates_adjustments_ =
    dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
        dt::business_day_convention_enum::FOLLOWING, cal);
// Set true only when the caller supplies the first payment period's notional.
floating.fx_resets_->initial_notional_known_ = false;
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
and interest-rate fixing rules. Output is in the payment object's
`fx_reset_date_` (anchor) and `fx_fixing_date_` (observation). Use the accrual's
`payment_index_` to find the FX observation applying to its notional.
`initial_notional_known_` skips both dates for the entire first payment group.
Null FX offsets mean zero; index-specific defaults must be supplied by the caller.
For calendar-day offsets, use `business_day_convention_shift` with an empty
`calendar_single(weekend_enum::NONE)`, then apply the actual FX calendar's
fixing adjustment separately.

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

`intermediate_exchange_days_offset_` and
`intermediate_exchange_dates_adjustments_` independently shift/adjust the interim
date from the preceding coupon payment date. Resolve FpML `href` references into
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
| `stubPeriodType` | `stub_period_type_`: `NONE`, `SHORT_INITIAL`, `LONG_INITIAL`, `SHORT_FINAL`, `LONG_FINAL` |
| `firstPeriodStartDate` | `first_period_start_date_` and its optional adjustment |
| `firstRegularPeriodStartDate` | `first_regular_period_start_date_` |
| `lastRegularPeriodEndDate` | `last_regular_period_end_date_` |
| `calculationPeriodDatesAdjustments` | `calculation_period_dates_adjustments_` |
| Effective/termination date adjustments | Optional `effective_date_adjustments_` / `termination_date_adjustments_` |
| `dayCountFraction` | `day_count_fraction_`, constructed with the basis and optional BUS/252 calendar |
| `paymentDates` | Optional `payments_` configuration |
| `paymentFrequency` | `payments_->payment_frequency_`; omitted = accrual frequency; `term_ = true` means `T` |
| `payRelativeTo` | `payments_->pay_relative_to_`, calculation period start or end |
| `paymentDaysOffset` | `payments_->payment_days_offset_` |
| `paymentDatesAdjustments` | `payments_->payment_dates_adjustments_` |
| `resetRelativeTo` | `resets_->reset_relative_to_`, calculation period start or end |
| `resetDatesAdjustments` | `resets_->reset_dates_adjustments_` |
| `fixingDates` | `resets_->fixing_dates_` plus `fixing_dates_adjustments_` |
| `fxLinkedNotionalSchedule/varyingNotionalFixingDates` | `fx_resets_->fixing_relative_to_`, `fixing_days_offset_`, `fixing_dates_adjustments_`, after reference resolution |
| `fxLinkedNotionalSchedule/initialValue` | Caller retains the amount; set `fx_resets_->initial_notional_known_ = true` |
| `fxLinkedNotionalSchedule/varyingNotionalInterimExchangePaymentDates` | `principal_exchanges_->intermediate_exchange_days_offset_` and `intermediate_exchange_dates_adjustments_`, relative to preceding coupon payment |
| `principalExchanges` | `principal_exchanges_->initial_exchange_`, `intermediate_exchange_`, `final_exchange_` |
| `constantNotionalScheduleReference`, `varyingNotionalCurrency`, `fxSpotRateSource` | Caller-owned amounts, currency linkage and FX source; no date-generation input |

The FX mapping follows FpML's
[FxLinkedNotionalSchedule](https://www.fpml.org/spec/fpml-5-8-7-rec-1/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-8_xsd/complexTypes/FxLinkedNotionalSchedule.html)
and [PrincipalExchanges](https://www.fpml.org/spec/fpml-5-8-9-rec-2/html/confirmation/schemaDocumentation/schemas/fpml-shared-5-8_xsd/complexTypes/PrincipalExchanges.html).

Calendars are explicit `ptr_const<calendar>` values. `calendar`
(`calendar/calendar.h`) is the interface; `calendar_single` holds one weekend
rule and holiday list, and `calendar_sequence` combines several calendars: a
date is a business day only if it is one in every calendar, as Strata's
`CombinedHolidayCalendar`. Named calendars live in `calendar_registry`;
`calendar_registry::from_string("GBLO,USNY")` returns a `calendar_sequence` for
a list of names.

A nonzero business-day offset requires a calendar even if it has no
holidays. A zero offset leaves the anchor unchanged; its separate date
adjustment can still roll it.

## Generation rules

Regular boundaries are generated from their original anchor before business-day
adjustment. For example, a monthly grid from January 31 retains March 31 after
clamping the February date. Supported rolls are `NONE`, `EOM`, numeric days
1..31, `IMM`, `IMMAUD`, `IMMCAD`, `IMMNZD`, and `MON`..`SUN` for whole-week
frequencies. IMM variants use the same registered business-centre calendars as
the existing convention implementations.

Short/long initial stubs generate backwards from termination; final stubs
generate forwards from the start. A long stub absorbs the adjacent regular
period only when there is an irregular remainder. Alternatively, explicit
regular-start/end dates can specify initial and final stubs together. Explicit
boundaries must enclose at least one regular period, and cannot be mixed with
`stub_period_type_`. With `NONE`, an irregular remainder is an error; stubs are never
introduced silently. `first_period_start_date_` can precede the effective date.
`max_periods_` bounds generation work and output size, with a default of 100,000.

Accrual boundary adjustments default to the calculation-period adjustment;
endpoint overrides apply independently. Adjusted dates must remain strictly
increasing; the generator rejects collapsed periods. Year fractions use adjusted
accrual boundaries by default; set `use_adjusted_dates_for_day_count_ = false`
to use the unadjusted boundaries.

Payments use an adjusted calculation-period start/end anchor, apply a signed
calendar/business-day offset, then apply the payment adjustment. Regular
calculation periods may be grouped into coarser payments when the payment
frequency is an integral multiple and every group is complete. Payment objects
expose `first_period_` and `period_count_`; accrual periods expose `payment_index_`.
Term payments can cover an entire leg, including accrual stubs.

Resets use an adjusted accrual start/end, apply reset adjustments, then the
business-day fixing offset and fixing adjustment. Fixed legs can omit resets
entirely; legs without payment configuration generate accruals only.

## Coverage limits

This is a resolved swap-leg schedule API, not a complete FpML trade reader.
Relative effective dates use `anchor_date_`; relative termination dates use the
resolved effective date. Other FpML references must be resolved by the caller.
Payment schedules with their own explicit first/last regular payment dates,
coarser periodic payments over accrual stubs, incomplete payment groups, daily
averaging, reset subperiods, rate cut-offs, compounding, and bespoke initial
fixings are not represented by this API. Incompatible configurations that the
API can express are rejected rather than approximated. Schedule output does not
include floating rates, notional amounts, coupon amounts or principal amounts.
FX scheduling does not add currency/index validation, spot/forward FX data,
notional conversion, amortization schedules, netting or valuation.

ACT/ACT ICMA and schedule-dependent annual ACT/365L or maturity-specific
30E/360 ISDA semantics remain outside the two-date day-count API's supported
subset; see the [Strata reference mappings](../Testing/Reference/strata/README.md).

## Verification

`Testing/Cxx/TestSchedule.cpp` covers stubs, month-end anchoring, daily/weekly/IMM
grids, independent accrual/payment/reset calendars, endpoint overrides, payment
grouping, term dates, invalid inputs, and collapsed periods. Its Strata comparison
uses 13 scenarios and 43 period rows generated by the real pinned Strata
`PeriodicSchedule`, `DaysAdjustment`, and `DayCounts` APIs. The existing
reference generator regenerates `schedules.inc` along with BDC/DCF fixtures.
`Testing/Cxx/TestFxSchedule.cpp` additionally compares 43 MTM/constant-notional
scenarios against resolved Strata 2.12.78 product objects in `fx_schedules.inc`.
It checks all accrual/rate-fixing rows, payment groups, FX anchors/fixings and
principal events exactly, including independent calendars, every nonempty
exchange-flag combination, known initial notionals, stubs and grouped/term payments.
See the [reference coverage](../Testing/Reference/strata/README.md) for details.
`Testing/Cxx/TestFpmlSchedule.cpp` also builds both legs directly from the actual
FpML vanilla, cross-currency and FX-reset swap XML examples at test runtime.
Its test-only TinyXML2 adapter resolves the supported references and maps terms
into the public builder. Three scenario tests check dates, day counts and
principal events, known initial notionals, and invalid XML/references. See the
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
python3 Scripts/strata_reference.py --check --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Testing/CMake/verify_integration.py --build-dir build-strata-cmake
python3 Testing/CMake/verify_integration.py --build-dir build-schedule-shared
clang-tidy src/schedule/schedule.cpp src/schedule/schedule_parameters.cpp --quiet \
  -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
python3 -m ruff check Scripts/strata_reference.py
python3 -m ruff format --check Scripts/strata_reference.py
git diff --check
```

Validation passed: all 219 CMake tests in both static and shared builds, both
Bazel targets, relocated installed-package consumers for both library types,
offline fixture reproducibility, formatting and Ruff.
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
