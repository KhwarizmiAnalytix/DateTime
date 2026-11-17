#include <iostream>

#include "calendar.h"
#include "datetime_helper.h"
#include "tenor.h"
#include "year_month_day.h"

int main()
{
    using namespace datetime;
    const auto from = year_month_day(2026, 11, 16).to_datetime();
    const auto to   = datetime_helper::add_tenor(from, tenor("3m"));
    calendar   business_days(weekend_type_enum::SATURDAY_SUNDAY);
    const auto saturday = year_month_day(2026, 11, 21).to_datetime();
    const auto monday   = year_month_day(2026, 11, 23).to_datetime();
    if (to != year_month_day(2027, 2, 16).to_datetime() || !business_days.is_business_day(from) ||
        business_days.is_business_day(saturday) ||
        business_days.next_business_day(saturday) != monday)
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << '\n';
    return 0;
}
