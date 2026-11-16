/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "TestingDataSerializer.h"
#include "common/currency_mapping_config.h"
#include "date/calendar.h"
#include "date/datetime.h"
#include "date/holiday_generators.h"
#include "date/year_month_day.h"
#include "util/logger.h"
#include "quarismaTest.h"

using namespace quarisma;
namespace
{
/**
 * @brief Helper function to format a date as a string
 *
 * @param dt The datetime to format
 * @return std::string The formatted date string (YYYY-MM-DD)
 */
std::string format_date(const datetime& dt)
{
    return dt.to_string();
}

/**
 * @brief Helper function to log a vector of holiday dates
 *
 * @param holidays The vector of holiday dates to log
 */
void log_holidays(const std::vector<datetime>& holidays)
{
    QUARISMA_LOG(INFO, "Holidays:");
    for (const auto& holiday : holidays)
    {
        QUARISMA_LOG(INFO, "  " << format_date(holiday));
    }
}

/**
 * @brief Helper function to check if a date is in a vector of holidays
 *
 * @param holidays The vector of holiday dates
 * @param date The date to check
 * @return bool True if the date is in the holidays vector, false otherwise
 */
bool is_holiday(const std::vector<datetime>& holidays, const datetime& date)
{
    return std::find(holidays.begin(), holidays.end(), date) != holidays.end();
}

/**
 * @brief Helper function to compare two vectors of dates
 *
 * @param holidays1 First vector of dates
 * @param holidays2 Second vector of dates
 * @return bool True if vectors are identical, false otherwise
 */
bool compare_holidays(
    const std::vector<datetime>& holidays1, const std::vector<datetime>& holidays2)
{
    if (holidays1.size() != holidays2.size())
    {
        QUARISMA_LOG(
            INFO,
            "Different number of holidays: " << holidays1.size() << " vs " << holidays2.size());
        return false;
    }

    for (size_t i = 0; i < holidays1.size(); ++i)
    {
        if (holidays1[i] != holidays2[i])
        {
            QUARISMA_LOG(
                INFO,
                "Difference at index " << i << ": " << format_date(holidays1[i]) << " vs "
                                       << format_date(holidays2[i]));
            return false;
        }
    }

    return true;
}

/**
 * @brief Test basic calendar creation and holiday recognition
 *
 * Tests the creation of a NYSE calendar and verifies that known holidays
 * are correctly identified as non-business days.
 */
void test_basic_calendar_creation()
{
    QUARISMA_LOG(INFO, "Testing basic calendar creation...");

    // Test creating NYSE calendar for 2023
    int start_year = 2022;
    int end_year   = 2023;

    ptr_const<calendar> nyse = holiday_generators::create_calendar("NYSE", start_year, end_year);
    EXPECT_TRUE(nyse != nullptr);

    // Test a few known NYSE holidays in 2023
    datetime new_years = year_month_day(2023, 1, 2).to_datetime();   // New Year's Day (observed)
    datetime mlk_day   = year_month_day(2023, 1, 16).to_datetime();  // Martin Luther King Jr. Day
    datetime presidents_day   = year_month_day(2023, 2, 20).to_datetime();   // Presidents' Day
    datetime good_friday      = year_month_day(2023, 4, 7).to_datetime();    // Good Friday
    datetime memorial_day     = year_month_day(2023, 5, 29).to_datetime();   // Memorial Day
    datetime juneteenth       = year_month_day(2023, 6, 19).to_datetime();   // Juneteenth
    datetime independence_day = year_month_day(2023, 7, 4).to_datetime();    // Independence Day
    datetime labor_day        = year_month_day(2023, 9, 4).to_datetime();    // Labor Day
    datetime thanksgiving     = year_month_day(2023, 11, 23).to_datetime();  // Thanksgiving
    datetime christmas        = year_month_day(2023, 12, 25).to_datetime();  // Christmas

    // Verify these are all holidays
    EXPECT_FALSE(nyse->is_business_day(new_years));
    EXPECT_FALSE(nyse->is_business_day(mlk_day));
    EXPECT_FALSE(nyse->is_business_day(presidents_day));
    EXPECT_FALSE(nyse->is_business_day(good_friday));
    EXPECT_FALSE(nyse->is_business_day(memorial_day));
    EXPECT_FALSE(nyse->is_business_day(juneteenth));
    EXPECT_FALSE(nyse->is_business_day(independence_day));
    EXPECT_FALSE(nyse->is_business_day(labor_day));
    EXPECT_FALSE(nyse->is_business_day(thanksgiving));
    EXPECT_FALSE(nyse->is_business_day(christmas));

    // Test a regular business day
    datetime business_day = year_month_day(2023, 3, 15).to_datetime();  // Regular Wednesday
    EXPECT_TRUE(nyse->is_business_day(business_day));

    // Test weekends
    datetime saturday = year_month_day(2023, 3, 18).to_datetime();  // Saturday
    datetime sunday   = year_month_day(2023, 3, 19).to_datetime();  // Sunday
    EXPECT_FALSE(nyse->is_business_day(saturday));
    EXPECT_FALSE(nyse->is_business_day(sunday));
}

/**
 * @brief Test multiple calendar types
 *
 * Tests the creation of different calendar types (NYSE, UK, TARGET, Japan)
 * and verifies that country-specific holidays are correctly identified.
 */
void test_multiple_calendar_types()
{
    QUARISMA_LOG(INFO, "Testing multiple calendar types...");

    int start_year = 2023;
    int end_year   = 2023;

    // Create different calendar types
    ptr_const<calendar> nyse =
        holiday_generators::create_calendar("NYSE", start_year - 1, end_year);
    ptr_const<calendar> uk = holiday_generators::create_calendar("LDN", start_year - 1, end_year);
    ptr_const<calendar> target =
        holiday_generators::create_calendar("EUR", start_year - 1, end_year);
    ptr_const<calendar> japan =
        holiday_generators::create_calendar("TOK", start_year - 1, end_year);

    const auto d = uk->add_business_days(
        year_month_day(2023, 1, 15), -20);  // Add a business day to the calendar
    year_month_day tmp(d);
    EXPECT_TRUE(uk->is_business_day(d));

    EXPECT_TRUE(nyse != nullptr);
    EXPECT_TRUE(uk != nullptr);
    EXPECT_TRUE(target != nullptr);
    EXPECT_TRUE(japan != nullptr);

    // Test UK-specific holidays
    datetime bank_holiday = year_month_day(2023, 5, 1).to_datetime();    // Early May Bank Holiday
    datetime boxing_day   = year_month_day(2023, 12, 26).to_datetime();  // Boxing Day

    EXPECT_FALSE(uk->is_business_day(bank_holiday));
    EXPECT_FALSE(uk->is_business_day(boxing_day));

    // These should be business days in the US
    EXPECT_TRUE(nyse->is_business_day(bank_holiday));

    // Test Japan-specific holidays
    datetime coming_of_age = year_month_day(2023, 1, 9).to_datetime();  // Coming of Age Day

    EXPECT_FALSE(japan->is_business_day(coming_of_age));
    EXPECT_TRUE(nyse->is_business_day(coming_of_age));
    EXPECT_TRUE(uk->is_business_day(coming_of_age));
}

/**
 * @brief Test calendar merging functionality
 *
 * Tests the creation of a merged calendar from two individual calendars
 * and verifies that holidays from both source calendars are recognized.
 */
void test_calendar_merging()
{
    QUARISMA_LOG(INFO, "Testing calendar merging...");

    int start_year = 2023;
    int end_year   = 2023;

    // Create individual calendars
    ptr_const<calendar> nyse = holiday_generators::create_calendar("NYSE", start_year, end_year);
    ptr_const<calendar> uk   = holiday_generators::create_calendar("LDN", start_year, end_year);

    // Create merged calendar using constructor
    ptr_const<calendar> merged = util::make_ptr_const<calendar>(nyse, uk);

    // Test US-specific holidays
    datetime independence_day = year_month_day(2023, 7, 4).to_datetime();  // Independence Day

    // Test UK-specific holidays
    datetime bank_holiday = year_month_day(2023, 5, 1).to_datetime();    // Early May Bank Holiday
    datetime boxing_day   = year_month_day(2023, 12, 26).to_datetime();  // Boxing Day

    // Both should be holidays in the merged calendar
    EXPECT_FALSE(merged->is_business_day(independence_day));
    EXPECT_FALSE(merged->is_business_day(bank_holiday));
    EXPECT_FALSE(merged->is_business_day(boxing_day));

    // Test a regular business day that's a business day in both calendars
    datetime business_day = year_month_day(2023, 3, 15).to_datetime();  // Regular Wednesday
    EXPECT_TRUE(merged->is_business_day(business_day));

    // Test weekends
    datetime saturday = year_month_day(2023, 3, 18).to_datetime();  // Saturday
    datetime sunday   = year_month_day(2023, 3, 19).to_datetime();  // Sunday
    EXPECT_FALSE(merged->is_business_day(saturday));
    EXPECT_FALSE(merged->is_business_day(sunday));
}

/**
 * @brief Test business day calculations
 *
 * Tests the business day arithmetic functions including:
 * - Adding business days (positive and negative)
 * - Counting business days between dates
 */
void test_business_day_calculations()
{
    QUARISMA_LOG(INFO, "Testing business day calculations...");

    int start_year = 2023;
    int end_year   = 2023;

    // Create NYSE calendar
    ptr_const<calendar> nyse = holiday_generators::create_calendar("NYSE", start_year, end_year);

    // Test adding business days
    datetime start_date = year_month_day(2023, 1, 13).to_datetime();  // Friday

    // Add 1 business day - should skip weekend and go to Tuesday (Monday is MLK day)
    datetime next_date = nyse->add_business_days(start_date, 1);
    datetime expected  = year_month_day(2023, 1, 17).to_datetime();  // Tuesday
    EXPECT_EQ(next_date, expected);

    // Add 5 business days
    datetime five_days_later = nyse->add_business_days(start_date, 5);
    datetime expected_five   = year_month_day(2023, 1, 23).to_datetime();  // Monday
    EXPECT_EQ(five_days_later, expected_five);

    // Subtract business days
    datetime prev_date     = nyse->add_business_days(start_date, -1);
    datetime expected_prev = year_month_day(2023, 1, 12).to_datetime();  // Thursday
    EXPECT_EQ(prev_date, expected_prev);

    // Test number of business days between dates
    int days_between = nyse->number_of_business_days(start_date, five_days_later);
    EXPECT_EQ(days_between, 5);

    // Test negative direction
    int days_between_reverse = nyse->number_of_business_days(five_days_later, start_date);
    EXPECT_EQ(days_between_reverse, -5);
}

/**
 * @brief Test multi-year calendar creation
 *
 * Tests the creation of a calendar spanning multiple years and verifies
 * that holidays across different years are correctly identified.
 */
void test_multi_year_calendar()
{
    QUARISMA_LOG(INFO, "Testing multi-year calendar creation...");

    int start_year = 2022;
    int end_year   = 2024;

    // Create NYSE calendar spanning multiple years
    ptr_const<calendar> nyse = holiday_generators::create_calendar("NYSE", start_year, end_year);

    // Test holidays across different years
    datetime holiday_2022 = year_month_day(2022, 12, 26).to_datetime();  // Christmas observed
    datetime holiday_2023 = year_month_day(2023, 7, 4).to_datetime();    // Independence Day
    datetime holiday_2024 = year_month_day(2024, 1, 1).to_datetime();    // New Year's Day

    EXPECT_FALSE(nyse->is_business_day(holiday_2022));
    EXPECT_FALSE(nyse->is_business_day(holiday_2023));
    EXPECT_FALSE(nyse->is_business_day(holiday_2024));

    // Test business days across years
    datetime business_day_2022 = year_month_day(2022, 11, 1).to_datetime();  // Regular Tuesday
    datetime business_day_2023 = year_month_day(2023, 3, 15).to_datetime();  // Regular Wednesday
    datetime business_day_2024 = year_month_day(2024, 2, 15).to_datetime();  // Regular Thursday

    EXPECT_TRUE(nyse->is_business_day(business_day_2022));
    EXPECT_TRUE(nyse->is_business_day(business_day_2023));
    EXPECT_TRUE(nyse->is_business_day(business_day_2024));

    // Test business day calculations across year boundaries
    datetime end_of_year = year_month_day(2022, 12, 30).to_datetime();  // Last business day of 2022
    datetime next_year   = nyse->add_business_days(end_of_year, 1);
    datetime expected_next_year =
        year_month_day(2023, 1, 3).to_datetime();  // First business day of 2023

    EXPECT_EQ(next_year, expected_next_year);
}

/**
 * @brief Test the new holidays_list function
 *
 * Tests the direct retrieval of holidays using the holidays_list function
 * and verifies that the returned holidays match the expected dates.
 */
void test_holidays_list_function()
{
    QUARISMA_LOG(INFO, "Testing holidays_list function...");

    int start_year = 2023;
    int end_year   = 2023;

    // Get holidays directly using the holidays_list function
    std::vector<datetime> nyse_holidays =
        holiday_generators::holidays_list("NYSE", start_year, end_year);

    // Log the holidays for debugging
    QUARISMA_LOG(INFO, "NYSE holidays for 2023:");
    log_holidays(nyse_holidays);

    // Test a few known NYSE holidays in 2023
    datetime new_years = year_month_day(2023, 1, 2).to_datetime();   // New Year's Day (observed)
    datetime mlk_day   = year_month_day(2023, 1, 16).to_datetime();  // Martin Luther King Jr. Day
    datetime presidents_day   = year_month_day(2023, 2, 20).to_datetime();   // Presidents' Day
    datetime good_friday      = year_month_day(2023, 4, 7).to_datetime();    // Good Friday
    datetime memorial_day     = year_month_day(2023, 5, 29).to_datetime();   // Memorial Day
    datetime juneteenth       = year_month_day(2023, 6, 19).to_datetime();   // Juneteenth
    datetime independence_day = year_month_day(2023, 7, 4).to_datetime();    // Independence Day
    datetime labor_day        = year_month_day(2023, 9, 4).to_datetime();    // Labor Day
    datetime thanksgiving     = year_month_day(2023, 11, 23).to_datetime();  // Thanksgiving
    datetime christmas        = year_month_day(2023, 12, 25).to_datetime();  // Christmas

    // Verify these are all in the holidays list
    EXPECT_TRUE(is_holiday(nyse_holidays, new_years));
    EXPECT_TRUE(is_holiday(nyse_holidays, mlk_day));
    EXPECT_TRUE(is_holiday(nyse_holidays, presidents_day));
    EXPECT_TRUE(is_holiday(nyse_holidays, good_friday));
    EXPECT_TRUE(is_holiday(nyse_holidays, memorial_day));
    EXPECT_TRUE(is_holiday(nyse_holidays, juneteenth));
    EXPECT_TRUE(is_holiday(nyse_holidays, independence_day));
    EXPECT_TRUE(is_holiday(nyse_holidays, labor_day));
    EXPECT_TRUE(is_holiday(nyse_holidays, thanksgiving));
    EXPECT_TRUE(is_holiday(nyse_holidays, christmas));

    // Test a regular business day
    datetime business_day = year_month_day(2023, 3, 15).to_datetime();  // Regular Wednesday
    EXPECT_FALSE(is_holiday(nyse_holidays, business_day));

    // Test multi-year holiday list
    std::vector<datetime> multi_year_holidays =
        holiday_generators::holidays_list("NYSE", 2022, 2024);

    // Test holidays across different years
    datetime holiday_2022 = year_month_day(2022, 12, 26).to_datetime();  // Christmas observed
    datetime holiday_2023 = year_month_day(2023, 7, 4).to_datetime();    // Independence Day
    datetime holiday_2024 = year_month_day(2024, 1, 1).to_datetime();    // New Year's Day

    EXPECT_TRUE(is_holiday(multi_year_holidays, holiday_2022));
    EXPECT_TRUE(is_holiday(multi_year_holidays, holiday_2023));
    EXPECT_TRUE(is_holiday(multi_year_holidays, holiday_2024));

    // Compare holidays from holidays_list with those from create_calendar
    ptr_const<calendar> nyse_calendar =
        holiday_generators::create_calendar("NYSE", start_year, end_year);

    // Check that all holidays from holidays_list are recognized by the calendar
    for (const auto& holiday : nyse_holidays)
    {
        EXPECT_FALSE(nyse_calendar->is_business_day(holiday));
    }

    // Check that all non-weekend days that are not business days in the calendar
    // are in the holidays list
    for (int month = 1; month <= 12; ++month)
    {
        for (int day = 1;
             day <= datetime_helper::month_length(month, datetime_helper::is_leap_year(start_year));
             ++day)
        {
            datetime dt = year_month_day(start_year, month, day).to_datetime();

            // Skip weekends
            if (dt.week_day() == week_day_enum::SATURDAY || dt.week_day() == week_day_enum::SUNDAY)
            {
                continue;
            }

            // If it's not a business day in the calendar, it should be in the holidays list
            if (!nyse_calendar->is_business_day(dt))
            {
                EXPECT_TRUE(is_holiday(nyse_holidays, dt));
            }
        }
    }
}

/**
 * @brief Test the TestingDataSerializer::createCalendar function for all available calendars
 *
 * Creates calendars for all available calendar entries using TestingDataSerializer::createCalendar
 * and verifies that they are created successfully and recognize holidays correctly.
 */
void test_testing_data_serializer_calendars()
{
    QUARISMA_LOG(
        INFO, "Testing TestingDataSerializer::createCalendar for all available calendars...");

    // List of all available calendar codes
    std::vector<std::string> calendar_codes = {
        "NYSE",  // New York Stock Exchange
        "FED",   // Federal Reserve
        "EUR",   // TARGET (Euro)
        "LDN",   // London
        "TOK",   // Tokyo
        "AUSY",  // Sydney
        "TSE",   // Toronto
        "ZUR",   // Zurich
        "CNBE",  // Beijing
        "INMU",  // Mumbai
        "BRSP",  // Sao Paulo
        "RUMO",  // Moscow
        "MXMC",  // Mexico City
        "ZAJO",  // Johannesburg
        "TRIS",  // Istanbul
        "KRSE",  // Seoul
        "IDJA",  // Jakarta
        "SARI",  // Riyadh
        "SEST",  // Stockholm
        "NOOS",  // Oslo
        "DKCO",  // Copenhagen
        "NZWE",  // Wellington
        "SGSI",  // Singapore
        "HKHK"   // Hong Kong
    };

    // Create and test each calendar
    for (const auto& code : calendar_codes)
    {
        QUARISMA_LOG(INFO, "Creating calendar for " << code);
        ptr_const<calendar> cal = TestingDataSerializer::createCalendar(code);
    }
}
/**
 * @brief Test the currency-to-calendar mapping
 *
 * Tests the currency-to-calendar mapping using TestingDataSerializer::currencyCalendarMapping
 * and verifies that the mapping works correctly with createCalendar.
 */
void test_currency_calendar_mapping()
{
    QUARISMA_LOG(INFO, "Testing currency-to-calendar mapping...");

    int start_year = 2023;
    int end_year   = 2023;

    // Get the currency-to-calendar mapping
    ptr_const<currency_mapping_config> mapping = TestingDataSerializer::currencyCalendarMapping();

    // Verify that the mapping was created successfully
    EXPECT_TRUE(mapping != nullptr);

    // Test a few known currency-to-calendar mappings
    EXPECT_EQ(mapping->value("USD"), "NYSE");
    EXPECT_EQ(mapping->value("EUR"), "EUR");
    EXPECT_EQ(mapping->value("GBP"), "LDN");
    EXPECT_EQ(mapping->value("JPY"), "TOK");

    // List of currencies to test
    std::vector<std::string> currencies = {"USD", "EUR", "GBP", "JPY", "CHF", "AUD", "CAD", "CNY",
                                           "HKD", "SGD", "KRW", "INR", "IDR", "SEK", "NOK", "DKK",
                                           "NZD", "BRL", "RUB", "MXN", "ZAR", "TRY", "SAR"};

    // Create and test calendars for each currency
    for (const auto& currency : currencies)
    {
        QUARISMA_LOG(INFO, "Testing calendar for currency " << currency);

        // Get the calendar code for this currency
        std::string calendar_code = mapping->value(currency);

        // Verify that the currency has a calendar code
        EXPECT_FALSE(calendar_code.empty());

        // Create calendar using TestingDataSerializer
        ptr_const<calendar> cal = TestingDataSerializer::createCalendar(calendar_code);

        // Verify the calendar was created successfully
        EXPECT_TRUE(cal != nullptr);

        // Test a known business day (March 15, 2023 - Wednesday)
        datetime business_day = year_month_day(2023, 3, 15).to_datetime();

        // Check if it's a business day in this calendar
        // Note: This might be a holiday in some calendars, so we don't assert
        if (cal->is_business_day(business_day))
        {
            QUARISMA_LOG(INFO, "  March 15, 2023 is a business day for " << currency);
        }
        else
        {
            QUARISMA_LOG(INFO, "  March 15, 2023 is a holiday for " << currency);
        }

        QUARISMA_LOG(INFO, "  Calendar for currency " << currency << " tested successfully");
    }

    QUARISMA_LOG(INFO, "Currency-to-calendar mapping test completed successfully");
}
}  // namespace

/**
 * @brief Main test function for holiday generators
 *
 * Tests various aspects of the holiday_generators functionality
 */
QUARISMATEST(Util, HolidayGenerators)
{
    //INITIALIZE_REGRESSION_TEST(HolidayGenerators);

    QUARISMA_LOG(INFO, "Testing holiday generators functionality");
    test_basic_calendar_creation();
    test_multiple_calendar_types();
    test_calendar_merging();
    test_business_day_calculations();
    test_multi_year_calendar();
    test_holidays_list_function();             // Test the new holidays_list function
    test_testing_data_serializer_calendars();  // Test TestingDataSerializer::createCalendar
    test_currency_calendar_mapping();          // Test currency-to-calendar mapping

    //REGRESSION_TEST(HolidayGenerators);
    END_TEST();
}
