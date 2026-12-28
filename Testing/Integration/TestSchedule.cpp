// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "calendar/calendar_single.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"
#include "schedule/schedule_parameters.h"

#include <gtest/gtest.h>

namespace
{
namespace dt = datetime;

TEST(SwapSchedule, AnnualFixedAndSemiannualFloatingLegs)
{
    // Explicit EUR-style fixture: weekend-only adjustment and a two-day fixing lag.
    const auto calendar =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    auto builder = dt::schedule_parameters::builder();
    builder.with_effective_date(dt::date(2023, 2, 3))
        .with_termination_date(dt::date(2033, 2, 3))
        .with_calculation_period_dates_roll_convention(
            dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
                dt::business_day_convention_enum::MODIFIED_FOLLOWING, calendar));
    const dt::schedule   fixed(builder.with_calculation_period_frequency(dt::tenor("1Y"))
            .with_day_count_fraction(
                dt::util::make_ptr_const<dt::day_count_fraction>(dt::day_count_fraction_enum::ISMA))
            .create());
    dt::reset_convention resets;
    resets.fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), calendar);
    const dt::schedule floating(builder.with_calculation_period_frequency(dt::tenor("6M"))
            .with_day_count_fraction(dt::util::make_ptr_const<dt::day_count_fraction>(
                dt::day_count_fraction_enum::ACT_360))
            .with_resets(resets)
            .create());

    ASSERT_EQ(fixed.periods().size(), 10);
    ASSERT_EQ(floating.periods().size(), 20);
    EXPECT_EQ(fixed.periods().front().adjusted_end_date_, dt::date(2024, 2, 5));
    EXPECT_DOUBLE_EQ(fixed.periods().front().year_fraction_, 362.0 / 360.0);
    EXPECT_EQ(floating.periods().front().reset_periods_.front().fixing_date_, dt::date(2023, 2, 1));
    EXPECT_DOUBLE_EQ(floating.periods().front().year_fraction_, 181.0 / 360.0);
    for (std::size_t i = 0; i < fixed.periods().size(); ++i)
    {
        EXPECT_EQ(fixed.periods()[i].adjusted_end_date_,
            floating.periods()[2 * i + 1].adjusted_end_date_);
    }
}
}  // namespace
