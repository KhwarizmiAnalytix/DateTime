/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@date.co.uk
 * Website: https://www.date.co.uk
 */

#include "TestingDataSerializer.h"
#include "business_day_convention.h"
#include "calendar/calendar.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "datetimeTest.h"
#include "day_count_fraction/day_count_fraction.h"
#include "ir/common/future_convention.h"
#include "ir/common/swap_convention.h"
#include "schedule/schedule.h"
#include "schedule_parameters_builder.h"
#include "util/flat_hash.h"

using namespace datetime;

DATETIMETEST(Util, Schedule)
{
    const auto config = *TestingDataSerializer::currencySwapConvention("EUR", "IBOR");

    date today          = date(2023, 2, 1);
    date effective_date = date(2023, 2, 3);
    date maturity       = date(2033, 2, 3);

    const auto& hols = util::make_ptr_const<calendar_single>();

    const auto& fixed_params_schedule =
        schedule_parameters_builder()
            .with_frequency(tenor(config.fixed_frequency()))
            .with_business_day_convention(config.business_day_convention())
            .with_holiday_list(hols)
            .with_day_count_basis(config.fixed_basis())
            .with_effective_date(effective_date)
            .with_maturity_date(maturity)
            .build();

    int flags = 0x00;
    flags |= schedule_dates_enum::ADJUSTED_ACCRUAL_DATES;
    schedule fixed_schedule = datetime::schedule(fixed_params_schedule, (schedule_dates_enum)flags);

    const auto& float_params_schedule =
        schedule_parameters_builder()
            .with_frequency(tenor(config.forecast_frequency()))
            .with_business_day_convention(config.business_day_convention())
            .with_holiday_list(hols)
            .with_day_count_basis(config.forecast_basis())
            .with_effective_date(effective_date)
            .with_maturity_date(maturity)
            .with_fixing_days_adjustment(config.fixing_days())
            .build();

    flags |= schedule_dates_enum::FORCAST_DATES;
    flags |= schedule_dates_enum::DAY_COUNT_FRACTIONS;
    schedule float_schedule = datetime::schedule(float_params_schedule, (schedule_dates_enum)flags);

    END_TEST();
}
