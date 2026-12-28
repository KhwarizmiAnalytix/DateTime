// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <iostream>
#include <optional>

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"
#include "tenor/tenor.h"
#ifdef DATETIME_EXAMPLE_FPML
#include "fpml/document.h"
#endif

int main()
try
{
#ifdef DATETIME_EXAMPLE_FPML
    const datetime::fpml::document xml(
        R"(<dataDocument xmlns="http://www.fpml.org/FpML-5/confirmation" fpmlVersion="5-13"/>)");
    if (!xml.validate().schema_valid_)
        return 1;
#endif
    using namespace datetime;
    const auto      from = ::datetime::date(2026, 11, 16);
    const auto      to   = from + tenor("3m");
    calendar_single business_days(weekend_enum::SATURDAY_SUNDAY);
    const auto      saturday = ::datetime::date(2026, 11, 21);
    const auto      monday   = ::datetime::date(2026, 11, 23);
    if (to != ::datetime::date(2027, 2, 16) || !business_days.is_business_day(from) ||
        business_days.is_business_day(saturday) ||
        business_days.next_business_day(saturday) != monday)
    {
        return 1;
    }
    calculation_period_convention monthly;
    monthly.calculation_period_frequency_ = tenor("1M");
    schedule_dates dates;
    dates.effective_date_   = from;
    dates.termination_date_ = to;
    // Conventions a leg does not have are null; the flags and the compounding frequency are stated.
    const schedule accruals(monthly,
        dates,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        false,
        false,
        false,
        false,
        std::nullopt);
    if (accruals.periods().size() != 3 || accruals.unadjusted_dates().front() != from ||
        accruals.unadjusted_dates().back() != to)
    {
        return 1;
    }
    principal_exchange_convention exchanges;
    exchanges.initial_exchange_      = true;
    exchanges.intermediate_exchange_ = true;
    exchanges.final_exchange_        = true;
    const payment_convention  payments;
    const fx_reset_convention fx_resets;
    const schedule            mtm(monthly,
        dates,
        nullptr,
        &payments,
        nullptr,
        &fx_resets,
        &exchanges,
        false,
        false,
        false,
        false,
        std::nullopt);
    if (mtm.payments().size() != 3 || mtm.payments().front().fx_fixing_date_ != from ||
        mtm.principal_exchanges().size() != 6 ||
        mtm.principal_exchanges().front().payment_date_ != from ||
        mtm.principal_exchanges().back().payment_date_ != to)
    {
        return 1;
    }
    relative_date_convention relative_end;
    relative_end.reference_ = "effectiveDate";
    relative_end.offset_roll_convention_ =
        util::make_ptr_const<business_day_convention_offset>(tenor("3M"));
    dates.termination_date_ = relative_end;
    const day_count_fraction act_act_icma(day_count_fraction_enum::ACT_ACT_ICMA);
    const schedule           icma(monthly,
        dates,
        &act_act_icma,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        false,
        false,
        false,
        false,
        std::nullopt);
    const business_day_convention_from_convention sfe(business_day_convention_enum::SFE);
    if (icma.periods().size() != 3 || icma.periods()[0].year_fraction_ != 1.0 / 12.0 ||
        sfe.adjust(::datetime::date(2024, 3, 1)) != ::datetime::date(2024, 3, 8))
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << '\n';
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
