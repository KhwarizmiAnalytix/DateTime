#include <cmath>
#include <iostream>

#include "calendar.h"
#include "tenor.h"
#include "year_month_day.h"
#include "model/black_scholes.h"
#include "term_structure/vector_term_structure.h"

int main()
{
    using namespace datetime;
    const auto from = year_month_day(2026, 11, 16).to_datetime();
    const auto to = datetime_helper::add_tenor(from, tenor("3m"));
    calendar business_days(weekend_type_enum::SATURDAY_SUNDAY);
    vector_term_structure curve({from, to}, {0.03, 0.035});
    const double price = black_scholes::price(100.0, 100.0, 1.0, 0.2, 1.0, 1.0);
    if (to <= from || !business_days.is_business_day(from) ||
        curve.at(from) != 0.03 || std::abs(price - 7.965567455405804) > 1e-10)
    {
        return 1;
    }
    std::cout << "DateTime: " << from << " to " << to << ", call price " << price << '\n';
    return 0;
}
