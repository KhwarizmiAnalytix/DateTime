#include <iostream>

#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "schedule/schedule.h"
#include "schedule/schedule_parameters.h"
#include "tenor.h"

int main()
{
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
    const auto     parameters = schedule_parameters::builder()
                                    .with_effective_date(from)
                                    .with_termination_date(to)
                                    .with_calculation_period_frequency(tenor("1M"))
                                    .create();
    const schedule accruals(parameters);
    if (accruals.periods().size() != 3 || accruals.unadjusted_dates().front() != from ||
        accruals.unadjusted_dates().back() != to)
    {
        return 1;
    }
    principal_exchange_dates exchanges;
    exchanges.initial_exchange_      = true;
    exchanges.intermediate_exchange_ = true;
    exchanges.final_exchange_        = true;
    const schedule mtm(schedule_parameters_builder(parameters)
            .with_payments(payment_dates{})
            .with_fx_resets(fx_reset_dates{})
            .with_principal_exchanges(exchanges)
            .create());
    if (mtm.payments().size() != 3 || mtm.payments().front().fx_fixing_date_ != from ||
        mtm.principal_exchanges().size() != 6 ||
        mtm.principal_exchanges().front().payment_date_ != from ||
        mtm.principal_exchanges().back().payment_date_ != to)
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << '\n';
    return 0;
}
