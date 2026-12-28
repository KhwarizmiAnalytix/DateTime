// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention_from_convention.h"
#include "business_day_convention/business_day_convention_offset.h"
#include "calendar/calendar_single.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/schedule.h"

#include <gtest/gtest.h>

#include <optional>

namespace
{
namespace dt = datetime;

TEST(SwapSchedule, AnnualFixedAndSemiannualFloatingLegs)
{
    // Explicit EUR-style fixture: weekend-only adjustment and a two-day fixing lag.
    const auto calendar =
        dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    dt::schedule_dates dates;
    dates.effective_date_   = dt::date(2023, 2, 3);
    dates.termination_date_ = dt::date(2033, 2, 3);
    dt::calculation_period_convention annual;
    annual.calculation_period_frequency_ = dt::tenor("1Y");
    annual.calculation_period_dates_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_from_convention>(
            dt::business_day_convention_enum::MODIFIED_FOLLOWING, calendar);
    auto semiannual                          = annual;
    semiannual.calculation_period_frequency_ = dt::tenor("6M");
    dt::reset_convention resets;
    resets.fixing_roll_convention_ =
        dt::util::make_ptr_const<dt::business_day_convention_offset>(dt::tenor("-2B"), calendar);
    const dt::day_count_fraction isma(dt::day_count_fraction_enum::ISMA);
    const dt::day_count_fraction act_360(dt::day_count_fraction_enum::ACT_360);
    const dt::schedule           fixed(annual,
        dates,
        &isma,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        false,
        false,
        false,
        false,
        std::nullopt);
    const dt::schedule           floating(semiannual,
        dates,
        &act_360,
        nullptr,
        &resets,
        nullptr,
        nullptr,
        false,
        false,
        false,
        false,
        std::nullopt);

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
