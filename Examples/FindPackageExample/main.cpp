#include <iostream>

#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "schedule.h"
#include "tenor.h"

int main()
{
    using namespace datetime;
    const auto from = ::datetime::date(2026, 11, 16);
    const auto to   = from + tenor("3m");
    calendar_single   business_days(weekend_enum::SATURDAY_SUNDAY);
    const auto saturday = ::datetime::date(2026, 11, 21);
    const auto monday   = ::datetime::date(2026, 11, 23);
    if (to != ::datetime::date(2027, 2, 16) || !business_days.is_business_day(from) ||
        business_days.is_business_day(saturday) ||
        business_days.next_business_day(saturday) != monday)
    {
        return 1;
    }
    schedule_parameters parameters;
    parameters.effective_date_               = from;
    parameters.termination_date_             = to;
    parameters.calculation_period_frequency_ = tenor("1M");
    const schedule accruals(parameters);
    if (accruals.periods().size() != 3 || accruals.unadjusted_dates().front() != from ||
        accruals.unadjusted_dates().back() != to)
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << '\n';
    return 0;
}
