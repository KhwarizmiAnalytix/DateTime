#pragma once
#include <array>
#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "UtilModule.h"
#include "common/constants.h"
#include "common/macros.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/datetime_helper.h"

namespace quarisma
{
class month_day_year
{
private:
    static constexpr int MILLIS_PER_MINUTE = 60000;
    static constexpr int MILLIS_PER_HOUR   = 3600000;
    static constexpr int MILLIS_PER_DAY    = 86400000;

public:
    month_day_year() = default;

    constexpr month_day_year(const datetime& d) noexcept : year(0), month(0), day(0)
    {
        datetime_helper::julian_date_to_dmy(static_cast<int>(d.serial()), day, month, year);
        QUARISMA_CHECK_DEBUG(day > 0 && day < 32, "wrong day", day);
        QUARISMA_CHECK_DEBUG(month > 0 && month < 13, "wrong month", month);
    }

    constexpr month_day_year(int y, int m, int d) noexcept : year(y), month(m), day(d) {}

    UTIL_API month_day_year(std::string_view str);

    UTIL_API void normalize() noexcept;

    QUARISMA_NODISCARD constexpr datetime to_datetime() const noexcept
    {
        auto d = static_cast<double>(datetime_helper::julian_date(day, month, year));

        return datetime(d);
    }

    QUARISMA_NODISCARD constexpr week_day_type week_day() const noexcept
    {
        int y = year;
        int m = month;

        // Adjust year and month for January and February
        if (m < 3)
        {
            y -= 1;
        }
        //https://en.wikipedia.org/wiki/Zeller%27s_congruence
        constexpr std::array<int, time::MONTHS_PER_YEAR> ZELLER_MONTH_VALUES = {
            0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};

        int dow = (y + y / 4 - y / 100 + y / 400 + ZELLER_MONTH_VALUES[m - 1] + day) % 7;

        return static_cast<quarisma::week_day_type>((dow == 0) ? 7 : dow);
    }

    QUARISMA_NODISCARD constexpr inline int month_length(
        bool ignore_leap_years = false) const noexcept
    {
        return datetime_helper::month_length(
            month, !ignore_leap_years && datetime_helper::is_leap_year(year));
    }

    QUARISMA_NODISCARD constexpr inline bool is_end_of_month(
        bool ignore_leap_years = false) const noexcept
    {
        return (day == month_length(ignore_leap_years));
    }

    QUARISMA_NODISCARD constexpr month_day_year end_of_month(
        bool ignore_leap_years = false) const noexcept
    {
        return month_day_year(year, month, month_length(ignore_leap_years));
    };

    QUARISMA_NODISCARD constexpr inline month_day_year first_day_of_month() const noexcept
    {
        return month_day_year(year, month, 1);
    };

    UTIL_API month_day_year nth_week_day_of_month(int n, quarisma::week_day_type day_of_week) const;

    UTIL_API month_day_year
    on_or_before_weekday(int month_day, quarisma::week_day_type day_of_week) const;

    UTIL_API month_day_year
    on_or_after_weekday(int month_day, quarisma::week_day_type day_of_week) const;

    UTIL_API month_day_year last_week_day_of_month(quarisma::week_day_type day_of_week) const;

    QUARISMA_NODISCARD UTIL_API int whole_months_between(const month_day_year& to) const noexcept;

    QUARISMA_NODISCARD UTIL_API std::string to_string(iso_type format = iso_type::ISO8601_DATE) const;

    QUARISMA_NODISCARD UTIL_API std::string to_string(std::string_view format) const;

public:
    int month = 0;
    int day   = 0;
    int year  = 0;
};
}  // namespace quarisma
