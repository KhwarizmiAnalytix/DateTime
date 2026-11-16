#include <string>

#include "common/datetime_macros.h"
#include "datetime.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Date, Datetime)
{
    START_LOG_TO_FILE_NAME(Datetime);

    auto data = 40258.25;

    ::datetime::datetime d(data);

    EXPECT_EQ(d.serial(), 40258);
    EXPECT_EQ(d.as_float(), data);
    EXPECT_EQ(d.day_fraction(), 0.25);

    DATETIME_LOGF(INFO, "date : %s", d.to_string().c_str());

    d = data;
    d += 1.5;
    EXPECT_EQ(d.as_float(), data + 1.5);

    ++d;
    EXPECT_EQ(d.as_float(), data + 2.5);

    --d;
    EXPECT_EQ(d.as_float(), data + 1.5);

    double x = static_cast<double>(d);

    ::datetime::datetime rhs(x - 5.);
    ::datetime::datetime lhs(x + 5.);

    EXPECT_TRUE(rhs < lhs);
    EXPECT_TRUE(rhs <= lhs);
    EXPECT_TRUE(lhs == lhs);
    EXPECT_TRUE(lhs > rhs);
    EXPECT_TRUE(lhs >= rhs);
    EXPECT_TRUE(lhs != rhs);

    // Test ::datetime::datetime construction from various types
    {
        ::datetime::datetime d_int(42000);
        ::datetime::datetime d_long(42000L);
        ::datetime::datetime d_size_t(static_cast<size_t>(42000));
        ::datetime::datetime d_float(42000.5f);

        EXPECT_EQ(d_int.serial(), 42000);
        EXPECT_EQ(d_long.serial(), 42000);
        EXPECT_EQ(d_size_t.serial(), 42000);
        EXPECT_NEAR(d_float.as_float(), 42000.5, 1e-6);
    }

    // Test invalid ::datetime::datetime handling
    {
        ::datetime::datetime d_invalid;  // Default constructor creates NaN
        EXPECT_TRUE(d_invalid.invalid());

        ::datetime::datetime d_zero(0.0);
        EXPECT_TRUE(d_zero.invalid());  // Zero is considered invalid

        ::datetime::datetime d_valid(1.0);
        EXPECT_FALSE(d_valid.invalid());
    }

    // Test weekday calculations
    {
        // Test known dates
        ::datetime::datetime jan_1_2000(36526);  // January 1, 2000 was a Saturday
        EXPECT_EQ(jan_1_2000.week_day(), ::datetime::week_day_enum::SATURDAY);

        ::datetime::datetime jan_1_2001(36892);  // January 1, 2001 was a Monday
        EXPECT_EQ(jan_1_2001.week_day(), ::datetime::week_day_enum::MONDAY);
    }

    // Test previous_or_same and next_or_same
    {
        ::datetime::datetime wednesday(44923);  // A known Wednesday

        // Test previous_or_same
        auto prev_monday = wednesday.previous_or_same(::datetime::week_day_enum::MONDAY);
        EXPECT_EQ(prev_monday.week_day(), ::datetime::week_day_enum::MONDAY);
        EXPECT_DOUBLE_EQ(prev_monday.as_float(), wednesday.as_float() - 2.0);

        auto prev_tuesday = wednesday.previous_or_same(::datetime::week_day_enum::TUESDAY);
        EXPECT_EQ(prev_tuesday.week_day(), ::datetime::week_day_enum::TUESDAY);
        EXPECT_DOUBLE_EQ(prev_tuesday.as_float(), wednesday.as_float() - 1.0);

        auto prev_wednesday = wednesday.previous_or_same(::datetime::week_day_enum::WEDNESDAY);
        EXPECT_EQ(prev_wednesday.week_day(), ::datetime::week_day_enum::WEDNESDAY);
        EXPECT_DOUBLE_EQ(prev_wednesday.as_float(), wednesday.as_float());

        auto prev_thursday = wednesday.previous_or_same(::datetime::week_day_enum::THURSDAY);
        EXPECT_EQ(prev_thursday.week_day(), ::datetime::week_day_enum::THURSDAY);

        auto prev_friday = wednesday.previous_or_same(::datetime::week_day_enum::FRIDAY);
        EXPECT_EQ(prev_friday.week_day(), ::datetime::week_day_enum::FRIDAY);

        auto prev_saturday = wednesday.previous_or_same(::datetime::week_day_enum::SATURDAY);
        EXPECT_EQ(prev_saturday.week_day(), ::datetime::week_day_enum::SATURDAY);

        auto prev_sunday = wednesday.previous_or_same(::datetime::week_day_enum::SUNDAY);
        EXPECT_EQ(prev_sunday.week_day(), ::datetime::week_day_enum::SUNDAY);

        EXPECT_TRUE(prev_monday.as_float() <= wednesday.as_float());

        auto same_wednesday = wednesday.previous_or_same(::datetime::week_day_enum::WEDNESDAY);
        EXPECT_EQ(same_wednesday.as_float(), wednesday.as_float());

        // Test next_or_same
        auto next_monday = wednesday.next_or_same(::datetime::week_day_enum::MONDAY);
        EXPECT_EQ(next_monday.week_day(), ::datetime::week_day_enum::MONDAY);

        auto next_tuesday = wednesday.next_or_same(::datetime::week_day_enum::TUESDAY);
        EXPECT_EQ(next_tuesday.week_day(), ::datetime::week_day_enum::TUESDAY);

        auto next_wednesday = wednesday.next_or_same(::datetime::week_day_enum::WEDNESDAY);
        EXPECT_EQ(next_wednesday.week_day(), ::datetime::week_day_enum::WEDNESDAY);

        auto next_thursday = wednesday.next_or_same(::datetime::week_day_enum::THURSDAY);
        EXPECT_EQ(next_thursday.week_day(), ::datetime::week_day_enum::THURSDAY);

        auto next_friday = wednesday.next_or_same(::datetime::week_day_enum::FRIDAY);
        EXPECT_EQ(next_friday.week_day(), ::datetime::week_day_enum::FRIDAY);

        auto next_saturday = wednesday.next_or_same(::datetime::week_day_enum::SATURDAY);
        EXPECT_EQ(next_saturday.week_day(), ::datetime::week_day_enum::SATURDAY);

        auto next_sunday = wednesday.next_or_same(::datetime::week_day_enum::SUNDAY);
        EXPECT_EQ(next_sunday.week_day(), ::datetime::week_day_enum::SUNDAY);

        EXPECT_TRUE(next_friday.as_float() >= wednesday.as_float());

        auto same_wednesday2 = wednesday.next_or_same(::datetime::week_day_enum::WEDNESDAY);
        EXPECT_EQ(same_wednesday2.as_float(), wednesday.as_float());
    }

    // Test day fraction calculations
    {
        ::datetime::datetime midnight(42000.0);
        EXPECT_NEAR(midnight.day_fraction(), 0.0, 1e-10);

        ::datetime::datetime noon(42000.5);
        EXPECT_NEAR(noon.day_fraction(), 0.5, 1e-10);

        ::datetime::datetime six_am(42000.25);
        EXPECT_NEAR(six_am.day_fraction(), 0.25, 1e-10);

        ::datetime::datetime six_pm(42000.75);
        EXPECT_NEAR(six_pm.day_fraction(), 0.75, 1e-10);
    }

    // Test ::datetime::datetime arithmetic and comparison
    {
        ::datetime::datetime base(42000.0);
        ::datetime::datetime later(42001.0);
        ::datetime::datetime earlier(41999.0);

        EXPECT_TRUE(base < later);
        EXPECT_TRUE(base > earlier);
        EXPECT_TRUE(base == base);
        EXPECT_TRUE(base != later);
        EXPECT_TRUE(base <= base);
        EXPECT_TRUE(base >= base);
        EXPECT_TRUE(later >= base);
        EXPECT_TRUE(earlier <= base);
    }

    // Test boundary conditions
    {
        // Test very large dates
        ::datetime::datetime large_date(100000.0);
        EXPECT_FALSE(large_date.invalid());
        EXPECT_EQ(large_date.serial(), 100000);

        // Test very small positive dates
        ::datetime::datetime small_date(1.0);
        EXPECT_FALSE(small_date.invalid());
        EXPECT_EQ(small_date.serial(), 1);

        // Test fractional dates
        ::datetime::datetime fractional(42000.123456);
        EXPECT_NEAR(fractional.as_float(), 42000.123456, 1e-10);
        EXPECT_EQ(fractional.serial(), 42000);
        EXPECT_NEAR(fractional.day_fraction(), 0.123456, 1e-10);
    }

    END_LOG_TO_FILE_NAME(Datetime);
    END_TEST();
}
