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

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

#include "calendar.h"
#include "datetime.h"
#include "datetime_helper.h"
#include "tenor.h"
#include "year_month_day.h"
#include "datetimeTest.h"
#include "datetimeTesting.h"

using namespace datetime;

namespace
{
int year = 2021;

auto valuation_date = ::datetime::year_month_day(year, 1, 19).to_datetime();

std::vector<::datetime::datetime> calendar_dates{
    ::datetime::year_month_day(year, 1, 18).to_datetime(),  // Monday
    ::datetime::year_month_day(year, 1, 25).to_datetime(),  // Monday
    ::datetime::year_month_day(year, 2, 5).to_datetime(),   // Friday
    ::datetime::year_month_day(year, 2, 20).to_datetime(),  // Saturday
    ::datetime::year_month_day(year, 2, 28).to_datetime(),  // Sunday
    ::datetime::year_month_day(year, 3, 2).to_datetime(),   // Tuesday
    ::datetime::year_month_day(year, 3, 3).to_datetime(),   // Wednesday
    ::datetime::year_month_day(year, 3, 4).to_datetime()    // Thursday
};

/**
 * @brief Tests the functionality of a calendar object
 *
 * This function tests various aspects of the calendar behavior including:
 * - Business day identification
 * - Adding business days (positive and negative shifts)
 * - Counting business days between dates
 * - Calculating the number of business days in a year
 * - Leap year detection
 *
 * @param cal The calendar object to test
 * @return int Test result code (PASSED or FAILED)
 */
int test_calendar(const ptr_const<calendar>& cal)
{
    bool weekend     = cal->has_weekends();
    bool has_holiday = cal->has_holidays();

    // Test basic business day identification
    auto d = valuation_date;
    EXPECT_TRUE(cal->is_business_day(d));

    // Test that holiday is properly recognized when calendar contains holidays
    d = calendar_dates[1];  // Monday
    if (has_holiday)
        EXPECT_FALSE(cal->is_business_day(d));

    // Test various business day shifts and business day counting
    {
        int  shift = 7;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 7-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = -7;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 7-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = 6;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 6-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = -6;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 6-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = 5;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 5-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = -5;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 5-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = 30;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test 30-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = -30;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative 30-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = 326;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test long-term 326-day shift
        EXPECT_TRUE(num == shift);
    }
    {
        int  shift = -326;
        auto d1    = cal->add_business_days(d, shift);
        int  num   = cal->number_of_business_days(d, d1);  // Test negative long-term 326-day shift
        EXPECT_TRUE(num == shift);
    }

    // Log business day information for this year
    DATETIME_LOGF(
        INFO,
        "Number of business days in year %d is: %d",
        year,
        cal->number_of_business_days_in_year(year));

    // Test leap year functionality
    EXPECT_FALSE(::datetime::calendar::is_leap_year(year));
    EXPECT_TRUE(::datetime::calendar::is_leap_year(2020));

    return ::datetime::datetimeTesting::PASSED;
}
}  // namespace

DATETIMETEST(Util, Calendar)
{
    START_LOG_TO_FILE_NAME(Calendar);

    auto type = ::datetime::weekend_type_enum::NONE;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::FRIDAY_SATURDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::FRIDAY_SATURDAY_SUNDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::SATURDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::SATURDAY_SUNDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::SUNDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::THURSDAY_FRIDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::THURSDAY_FRIDAY_SATURDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    type = ::datetime::weekend_type_enum::THURSDAY_FRIDAY_SATURDAY_SUNDAY;
    {
        auto cal_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type, calendar_dates);
        test_calendar(cal_h);
        auto cal_no_h = ::datetime::util::make_ptr_const<::datetime::calendar>(type);
        test_calendar(cal_no_h);
    }

    // Testing the new weekend_type_enum functionality
    DATETIME_LOG(INFO, "Testing weekend_type_enum::SATURDAY calendar");
    auto cal_sat =
        ::datetime::util::make_ptr_const<::datetime::calendar>(::datetime::weekend_type_enum::SATURDAY);

    // Check that only Saturday is a weekend day
    auto saturday = ::datetime::year_month_day(year, 2, 20).to_datetime();  // Saturday
    auto sunday   = ::datetime::year_month_day(year, 2, 21).to_datetime();  // Sunday
    EXPECT_FALSE(cal_sat->is_business_day(saturday));
    EXPECT_TRUE(cal_sat->is_business_day(sunday));

    DATETIME_LOG(INFO, "Testing weekend_type_enum::SUNDAY calendar");
    auto cal_sun =
        ::datetime::util::make_ptr_const<::datetime::calendar>(::datetime::weekend_type_enum::SUNDAY);

    // Check that only Sunday is a weekend day
    EXPECT_TRUE(cal_sun->is_business_day(saturday));
    EXPECT_FALSE(cal_sun->is_business_day(sunday));

    DATETIME_LOG(INFO, "Testing weekend_type_enum::SATURDAY_SUNDAY calendar");
    auto cal_sat_sun =
        ::datetime::util::make_ptr_const<::datetime::calendar>(::datetime::weekend_type_enum::SATURDAY_SUNDAY);

    // Check that both Saturday and Sunday are weekend days
    EXPECT_FALSE(cal_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(cal_sat_sun->is_business_day(sunday));

    // Test the FRIDAY_SATURDAY weekend type
    DATETIME_LOG(INFO, "Testing weekend_type_enum::FRIDAY_SATURDAY calendar");
    auto cal_fri_sat =
        ::datetime::util::make_ptr_const<::datetime::calendar>(::datetime::weekend_type_enum::FRIDAY_SATURDAY);

    // Set up days for testing
    auto friday = ::datetime::year_month_day(year, 2, 19).to_datetime();  // Friday
    auto monday = ::datetime::year_month_day(year, 2, 22).to_datetime();  // Monday

    // Check that Friday and Saturday are weekend days but Sunday is not
    EXPECT_FALSE(cal_fri_sat->is_business_day(friday));
    EXPECT_FALSE(cal_fri_sat->is_business_day(saturday));
    EXPECT_TRUE(cal_fri_sat->is_business_day(sunday));
    EXPECT_TRUE(cal_fri_sat->is_business_day(monday));

    // Test the THURSDAY_FRIDAY weekend type
    DATETIME_LOG(INFO, "Testing weekend_type_enum::THURSDAY_FRIDAY calendar");
    auto cal_thu_fri =
        ::datetime::util::make_ptr_const<::datetime::calendar>(::datetime::weekend_type_enum::THURSDAY_FRIDAY);

    // Set up Thursday for testing
    auto thursday = ::datetime::year_month_day(year, 2, 18).to_datetime();  // Thursday

    // Check that Thursday and Friday are weekend days but Saturday and Sunday are not
    EXPECT_FALSE(cal_thu_fri->is_business_day(thursday));
    EXPECT_FALSE(cal_thu_fri->is_business_day(friday));
    EXPECT_TRUE(cal_thu_fri->is_business_day(saturday));
    EXPECT_TRUE(cal_thu_fri->is_business_day(sunday));

    // Test adding business days with different weekend configurations
    // With SATURDAY as weekend, adding 1 business day to Friday should be Sunday
    auto next_day = cal_sat->add_business_days(friday, 1);
    EXPECT_EQ(next_day, sunday);

    // With SUNDAY as weekend, adding 1 business day to Friday should be Saturday
    next_day = cal_sun->add_business_days(friday, 1);
    EXPECT_EQ(next_day, saturday);

    // With SATURDAY_SUNDAY as weekend, adding 1 business day to Friday should be Monday
    next_day = cal_sat_sun->add_business_days(friday, 1);
    EXPECT_EQ(next_day, monday);

    // With FRIDAY_SATURDAY as weekend, adding 1 business day to Thursday should be Sunday
    next_day = cal_fri_sat->add_business_days(thursday, 1);
    EXPECT_EQ(next_day, sunday);

    // With THURSDAY_FRIDAY as weekend, adding 1 business day to Wednesday should be Saturday
    auto wednesday = ::datetime::year_month_day(year, 2, 17).to_datetime();  // Wednesday
    next_day       = cal_thu_fri->add_business_days(wednesday, 1);
    EXPECT_EQ(next_day, saturday);

    // Test merging calendars with different weekend types
    DATETIME_LOG(INFO, "Testing merged calendars with different weekend types");
    auto merged_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar>(cal_sat, cal_sun);

    // Merged calendar should treat both Saturday and Sunday as weekends
    EXPECT_FALSE(merged_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_sat_sun->is_business_day(sunday));

    // Test merging calendars with FRIDAY_SATURDAY and SUNDAY weekend types
    auto merged_fri_sat_sun = ::datetime::util::make_ptr_const<::datetime::calendar>(cal_fri_sat, cal_sun);

    // Merged calendar should treat Friday, Saturday and Sunday as weekends
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(friday));
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_fri_sat_sun->is_business_day(sunday));

    // Test merging calendars with THURSDAY_FRIDAY and SATURDAY_SUNDAY weekend types
    DATETIME_LOG(INFO, "Testing merging of THURSDAY_FRIDAY and SATURDAY_SUNDAY weekend types");
    auto merged_thu_fri_sat_sun =
        ::datetime::util::make_ptr_const<::datetime::calendar>(cal_thu_fri, cal_sat_sun);

    // Merged calendar should treat Thursday, Friday, Saturday and Sunday as weekends
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(thursday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(friday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(saturday));
    EXPECT_FALSE(merged_thu_fri_sat_sun->is_business_day(sunday));
    EXPECT_TRUE(merged_thu_fri_sat_sun->is_business_day(monday));

    // Test that the merging properly combines bitwise enum values rather than just using the first calendar's weekend type
    auto wednesday_for_test =
        ::datetime::year_month_day(year, 2, 24).to_datetime();  // another Wednesday

    // In this merged calendar, 4 days should be added to Wednesday to get to Tuesday
    // (skipping Thursday, Friday, Saturday, and Sunday)
    next_day             = merged_thu_fri_sat_sun->add_business_days(wednesday_for_test, 1);
    auto monday_for_test = ::datetime::year_month_day(year, 3, 1).to_datetime();  // Tuesday (March 2)
    auto tuesday         = ::datetime::year_month_day(year, 3, 2).to_datetime();  // Tuesday (March 2)
    EXPECT_EQ(next_day, monday_for_test);

    next_day = merged_thu_fri_sat_sun->add_business_days(wednesday_for_test, 2);
    EXPECT_EQ(next_day, tuesday);

    auto cal3_empty = ::datetime::util::make_ptr_const<::datetime::calendar>();

    auto d1 = cal3_empty->add_business_days(valuation_date, 2);
    EXPECT_EQ(d1, valuation_date + 2);

    d1 = cal3_empty->add_business_days(valuation_date, -2);
    EXPECT_EQ(d1, valuation_date - 2);

    // Serialization not available in this build
    // ::datetime::calendar::write_to_json("calendar.json", cal_sat_sun);
    // auto cal_json = ::datetime::calendar::read_from_json("calendar.json");
    // EXPECT_TRUE(cal_json.get() != nullptr);
    // ::datetime::calendar::write_to_binary("calendar.bin", cal_sat_sun);
    // auto cal_binary = ::datetime::calendar::read_from_binary("calendar.bin");
    // EXPECT_TRUE(cal_binary.get() != nullptr);

    END_LOG_TO_FILE_NAME(Calendar);
    END_TEST();
}
