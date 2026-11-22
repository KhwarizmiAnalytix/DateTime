# Swap schedules from resolved FpML terms

Include `schedule.h` and construct one `datetime::schedule` for each swap leg.
The generator accepts resolved dates, frequencies, conventions and calendars;
XML parsing, business-centre lookup and FpML `href` resolution are the caller's
responsibility. Fixed and IBOR legs share the accrual/payment generator; a
floating leg additionally supplies reset/fixing rules.

The model follows FpML's
[CalculationPeriodDates](https://www.fpml.org/spec/fpml-5-7-9-rec-4/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-7_xsd/complexTypes/CalculationPeriodDates.html),
[PaymentDates](https://www.fpml.org/spec/fpml-5-8-9-rec-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-8_xsd/complexTypes/PaymentDates.html)
and [ResetDates](https://www.fpml.org/spec/fpml-5-3-2-wd-2/html/confirmation/schemaDocumentation/schemas/fpml-ird-5-3_xsd/complexTypes/ResetDates.html)
components. It generates dates and year fractions, not interest amounts or
valuations.

## Fixed and floating example

This complete example uses illustrative terms, with a 6M fixed leg and a 3M
floating leg. The calendar contains Saturday/Sunday weekends only; supply the
actual financial business-centre holiday lists for a real trade.

```cpp
#include "schedule.h"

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
    floating.roll_convention_ = "EOM";
    floating.calculation_period_dates_adjustments_ = {
        dt::business_day_convention_enum::MODIFIED_FOLLOWING, cal};
    floating.day_count_basis_ = dt::day_count_fraction_enum::ACT_360;
    floating.payments_.emplace();
    floating.payments_->payment_days_offset_ = {2, dt::schedule_day_type::BUSINESS, cal};
    floating.payments_->payment_dates_adjustments_ = {
        dt::business_day_convention_enum::FOLLOWING, cal};
    floating.resets_.emplace();
    floating.resets_->fixing_dates_ = {-2, dt::schedule_day_type::BUSINESS, cal};

    auto fixed = floating;
    fixed.calculation_period_frequency_ = dt::tenor("6M");
    fixed.day_count_basis_ = dt::day_count_fraction_enum::B_30E_360;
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
| `stubPeriodType` | `stub_type_`: `NONE`, `SHORT_INITIAL`, `LONG_INITIAL`, `SHORT_FINAL`, `LONG_FINAL` |
| `firstPeriodStartDate` | `first_period_start_date_` and its optional adjustment |
| `firstRegularPeriodStartDate` | `first_regular_period_start_date_` |
| `lastRegularPeriodEndDate` | `last_regular_period_end_date_` |
| `calculationPeriodDatesAdjustments` | `calculation_period_dates_adjustments_` |
| Effective/termination date adjustments | Optional `effective_date_adjustments_` / `termination_date_adjustments_` |
| `dayCountFraction` | `day_count_basis_`; BUS/252 also needs `day_count_calendar_` |
| `paymentDates` | Optional `payments_` configuration |
| `paymentFrequency` | `payments_->payment_frequency_`; omitted = accrual frequency; `term_ = true` means `T` |
| `payRelativeTo` | `payments_->pay_relative_to_`, calculation period start or end |
| `paymentDaysOffset` | `payments_->payment_days_offset_` |
| `paymentDatesAdjustments` | `payments_->payment_dates_adjustments_` |
| `resetRelativeTo` | `resets_->reset_relative_to_`, calculation period start or end |
| `resetDatesAdjustments` | `resets_->reset_dates_adjustments_` |
| `fixingDates` | `resets_->fixing_dates_` plus `fixing_dates_adjustments_` |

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
`stub_type_`. With `NONE`, an irregular remainder is an error; stubs are never
introduced silently. `first_period_start_date_` can precede the effective date.
`max_periods_` bounds generation work and output size, with a default of 100,000.

Accrual boundary adjustments default to the calculation-period adjustment;
endpoint overrides apply independently. Adjusted dates must remain strictly
increasing; the generator rejects collapsed periods. Year fractions use adjusted
accrual boundaries by default; set `use_adjusted_dates_for_day_count = false`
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

This is a resolved vanilla swap-leg schedule API, not a complete FpML trade
reader. Relative effective/termination dates must be resolved before construction.
Payment schedules with their own explicit first/last regular payment dates,
coarser periodic payments over accrual stubs, incomplete payment groups, daily
averaging, reset subperiods, rate cut-offs, compounding, and bespoke initial
fixings are not represented by this API. Incompatible configurations that the
API can express are rejected rather than approximated. Schedule output does not
include floating rates, notionals, coupons or principal exchanges.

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

Commands used in this checkout:

```sh
python3 Scripts/setup.py --help
python3 Scripts/setup_bazel.py --help
python3 Scripts/setup.py config.build.test --build-dir build-strata-cmake \
  --cache off --shared OFF --prefix-path /opt/homebrew --parallel 4
python3 Scripts/setup_bazel.py build.test --batch --output-root /tmp/datetime-strata-bazel \
  --target //Testing/Cxx:DateTimeCxxTests --target //:datetime_consumer_test --jobs 4
python3 Scripts/strata_reference.py --check --offline \
  --maven /tmp/apache-maven-3.9.11/bin/mvn --java-home /opt/homebrew/opt/openjdk@21
python3 Testing/CMake/verify_integration.py --build-dir build-strata-cmake
clang-tidy src/schedule.cpp --quiet -- -std=c++20 -Iinclude -DDATETIME_STATIC_DEFINE
python3 -m ruff check Scripts/strata_reference.py
python3 -m ruff format --check Scripts/strata_reference.py
git diff --check
```

Validation passed: 202 CMake tests, both Bazel targets, the relocated installed
package consumer, offline fixture reproducibility, clang-tidy, formatting and
Ruff. The complete C++ example above was compiled against the library and run;
its CSV contains two fixed and four floating periods, with fixing dates on the
floating leg. Existing unrelated compiler warnings remain in older tests.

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
