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
    EXPECT_EQ(d.as_float(), 40258.0);  // time of day is not represented

    DATETIME_LOGF(INFO, "date : %s", d.to_string().c_str());

    d = ::datetime::datetime(40258);
    d += 1;
    EXPECT_EQ(d.serial(), 40259);

    ++d;
    EXPECT_EQ(d.serial(), 40260);

    --d;
    EXPECT_EQ(d.serial(), 40259);

    double x = d.as_float();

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
        EXPECT_EQ(d_float.serial(), 42000);  // fraction truncated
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
        EXPECT_EQ(jan_1_2000.weekday(), std::chrono::Saturday);

        ::datetime::datetime jan_1_2001(36892);  // January 1, 2001 was a Monday
        EXPECT_EQ(jan_1_2001.weekday(), std::chrono::Monday);
    }

    // Test previous_or_same and next_or_same
    {
        ::datetime::datetime wednesday(44923);  // A known Wednesday

        // Test previous_or_same
        auto prev_monday = wednesday.previous_or_same(std::chrono::Monday);
        EXPECT_EQ(prev_monday.weekday(), std::chrono::Monday);
        EXPECT_DOUBLE_EQ(prev_monday.as_float(), wednesday.as_float() - 2.0);

        auto prev_tuesday = wednesday.previous_or_same(std::chrono::Tuesday);
        EXPECT_EQ(prev_tuesday.weekday(), std::chrono::Tuesday);
        EXPECT_DOUBLE_EQ(prev_tuesday.as_float(), wednesday.as_float() - 1.0);

        auto prev_wednesday = wednesday.previous_or_same(std::chrono::Wednesday);
        EXPECT_EQ(prev_wednesday.weekday(), std::chrono::Wednesday);
        EXPECT_DOUBLE_EQ(prev_wednesday.as_float(), wednesday.as_float());

        auto prev_thursday = wednesday.previous_or_same(std::chrono::Thursday);
        EXPECT_EQ(prev_thursday.weekday(), std::chrono::Thursday);

        auto prev_friday = wednesday.previous_or_same(std::chrono::Friday);
        EXPECT_EQ(prev_friday.weekday(), std::chrono::Friday);

        auto prev_saturday = wednesday.previous_or_same(std::chrono::Saturday);
        EXPECT_EQ(prev_saturday.weekday(), std::chrono::Saturday);

        auto prev_sunday = wednesday.previous_or_same(std::chrono::Sunday);
        EXPECT_EQ(prev_sunday.weekday(), std::chrono::Sunday);

        EXPECT_TRUE(prev_monday.as_float() <= wednesday.as_float());

        auto same_wednesday = wednesday.previous_or_same(std::chrono::Wednesday);
        EXPECT_EQ(same_wednesday.as_float(), wednesday.as_float());

        // Test next_or_same
        auto next_monday = wednesday.next_or_same(std::chrono::Monday);
        EXPECT_EQ(next_monday.weekday(), std::chrono::Monday);

        auto next_tuesday = wednesday.next_or_same(std::chrono::Tuesday);
        EXPECT_EQ(next_tuesday.weekday(), std::chrono::Tuesday);

        auto next_wednesday = wednesday.next_or_same(std::chrono::Wednesday);
        EXPECT_EQ(next_wednesday.weekday(), std::chrono::Wednesday);

        auto next_thursday = wednesday.next_or_same(std::chrono::Thursday);
        EXPECT_EQ(next_thursday.weekday(), std::chrono::Thursday);

        auto next_friday = wednesday.next_or_same(std::chrono::Friday);
        EXPECT_EQ(next_friday.weekday(), std::chrono::Friday);

        auto next_saturday = wednesday.next_or_same(std::chrono::Saturday);
        EXPECT_EQ(next_saturday.weekday(), std::chrono::Saturday);

        auto next_sunday = wednesday.next_or_same(std::chrono::Sunday);
        EXPECT_EQ(next_sunday.weekday(), std::chrono::Sunday);

        EXPECT_TRUE(next_friday.as_float() >= wednesday.as_float());

        auto same_wednesday2 = wednesday.next_or_same(std::chrono::Wednesday);
        EXPECT_EQ(same_wednesday2.as_float(), wednesday.as_float());
    }

    // Time of day is not represented: fractional serials truncate to the day
    {
        EXPECT_EQ(::datetime::datetime(42000.0), ::datetime::datetime(42000));
        EXPECT_EQ(::datetime::datetime(42000.25), ::datetime::datetime(42000));
        EXPECT_EQ(::datetime::datetime(42000.5), ::datetime::datetime(42000));
        EXPECT_EQ(::datetime::datetime(42000.75), ::datetime::datetime(42000));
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
        EXPECT_EQ(fractional.as_float(), 42000.0);
        EXPECT_EQ(fractional.serial(), 42000);
    }

    END_LOG_TO_FILE_NAME(Datetime);
    END_TEST();
}
