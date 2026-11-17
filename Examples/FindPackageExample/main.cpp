#include <iostream>

#include "calendar.h"
#include "datetime_helper.h"
#include "tenor.h"
#include "datetime.h"

int main()
{
    using namespace datetime;
    const auto from = ::datetime::datetime(2026, 11, 16);
    const auto to   = datetime_helper::add_tenor(from, tenor("3m"));
    calendar   business_days(weekend_type_enum::SATURDAY_SUNDAY);
    const auto saturday = ::datetime::datetime(2026, 11, 21);
    const auto monday   = ::datetime::datetime(2026, 11, 23);
    if (to != ::datetime::datetime(2027, 2, 16) || !business_days.is_business_day(from) ||
        business_days.is_business_day(saturday) ||
        business_days.next_business_day(saturday) != monday)
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << '\n';
    return 0;
}
