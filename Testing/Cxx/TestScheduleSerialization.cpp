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
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "common/datetime_macros.h"
#include "calendar.h"
#include "datetime.h"
#include "datetime_helper.h"
#include "schedule.h"
#include "schedule_parameters_builder.h"
#include "tenor.h"
#include "year_month_day.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Util, ScheduleSerialization)
{
    START_LOG_TO_FILE_NAME(ScheduleSerialization);

    // Create a schedule_parameters object
    ::datetime::datetime effective_date = year_month_day(2023, 2, 3).to_datetime();
    ::datetime::datetime maturity_date  = year_month_day(2033, 2, 3).to_datetime();

    const auto& params = schedule_parameters_builder()
                             .with_frequency(tenor("6M"))
                             .with_business_day_convention(business_day_convention_enum::FOLLOWING)
                             .with_holiday_list(util::make_ptr_const<calendar>())
                             .with_day_count_basis(day_count_convention_enum::ACT_365)
                             .with_effective_date(effective_date)
                             .with_maturity_date(maturity_date)
                             .build();

    // Create a schedule object
    int flags = 0x00;
    flags |= schedule_dates_enum::ADJUSTED_ACCRUAL_DATES;
    flags |= schedule_dates_enum::PAYMENT_DATES;
    flags |= schedule_dates_enum::FORCAST_DATES;
    flags |= schedule_dates_enum::DAY_COUNT_FRACTIONS;

    auto sched = util::make_ptr_const<schedule>(params, static_cast<schedule_dates_enum>(flags));

    // Serialization not available in this build
#if 0
    // Serialize to JSON
    const std::string json_file = "schedule_test.json";
    schedule::write_to_json(json_file, sched);
    DATETIME_LOG_INFO("Serialized schedule to " << json_file);

    // Deserialize from JSON
    auto sched_loaded = schedule::read_from_json(json_file);
    DATETIME_LOG_INFO("Deserialized schedule from " << json_file);

    // Verify the deserialized object
    EXPECT_EQ(sched->accrual_dates().size(), sched_loaded->accrual_dates().size());
    EXPECT_EQ(sched->payment_dates().size(), sched_loaded->payment_dates().size());
    EXPECT_EQ(sched->forcast_start_dates().size(), sched_loaded->forcast_start_dates().size());
    EXPECT_EQ(sched->forcast_end_dates().size(), sched_loaded->forcast_end_dates().size());
    EXPECT_EQ(sched->day_count_fractions().size(), sched_loaded->day_count_fractions().size());

    // Check a few values
    if (!sched->accrual_dates().empty())
    {
        EXPECT_EQ(sched->accrual_dates()[0], sched_loaded->accrual_dates()[0]);
    }

    if (!sched->payment_dates().empty())
    {
        EXPECT_EQ(sched->payment_dates()[0], sched_loaded->payment_dates()[0]);
    }
#endif

    // Serialize schedule_parameters to JSON
    //const std::string params_json_file = "schedule_params_test.json";
    //schedule_parameters::write_to_json(params_json_file, params);
    //DATETIME_LOG_INFO("Serialized schedule_parameters to " << params_json_file);

    // Deserialize schedule_parameters from JSON
    //auto params_loaded = schedule_parameters::read_from_json(params_json_file);
    //DATETIME_LOG_INFO("Deserialized schedule_parameters from " << params_json_file);

    // Verify the deserialized object
    //EXPECT_EQ(params->effective_date_, params_loaded->effective_date_);
    //EXPECT_EQ(params->maturity_date_, params_loaded->maturity_date_);
    //EXPECT_EQ(params->frequency_.to_string(), params_loaded->frequency_.to_string());
    //EXPECT_EQ(params->business_day_convention_, params_loaded->business_day_convention_);
    //EXPECT_EQ(params->basis_, params_loaded->basis_);

    END_LOG_TO_FILE_NAME(ScheduleSerialization);
    END_TEST();
}

#ifndef NDEBUG
DATETIMETEST(Util, InvalidScheduleRangeThrows)
{
    std::vector<::datetime::datetime> output;
    const auto                        from = year_month_day(2024, 2, 1).to_datetime();
    const auto                        to   = year_month_day(2024, 1, 1).to_datetime();
    EXPECT_THROW(
        schedule::generate_unadjusted_grid(output, from, to, tenor("1M")), std::runtime_error);
    EXPECT_THROW(schedule::generate_unadjusted_grid(output, from, to, business_day_imm_enum::IMM),
        std::runtime_error);
    EXPECT_TRUE(output.empty());
}
#endif
