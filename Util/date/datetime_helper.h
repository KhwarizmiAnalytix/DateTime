#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <vector>

#include "UtilModule.h"
#include "c17/span.h"
#include "common/constants.h"
#include "common/macros.h"
#include "date/datetime_enums.h"
#include "util/exception.h"

namespace quarisma
{
class datetime;
class tenor;

class datetime_helper
{
    static inline constexpr std::array<int, 7> forward_weekend_days  = {5, 4, 3, 2, 1, 0, -1};
    static inline constexpr std::array<int, 7> backward_weekend_days = {-1, -2, -3, -4, -5, -6, -7};
    static constexpr std::array<int, time::MONTHS_PER_YEAR> DAYS_IN_MONTH = {
        31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    static inline constexpr std::array<int, 5> monday_days    = {0, 1, 2, 3, 4};
    static inline constexpr std::array<int, 5> tuesday_days   = {0, 1, 2, 3, 6};
    static inline constexpr std::array<int, 5> wednesday_days = {0, 1, 2, 5, 6};
    static inline constexpr std::array<int, 5> thursday_days  = {0, 1, 4, 5, 6};
    static inline constexpr std::array<int, 5> friday_days    = {0, 3, 4, 5, 6};
    static inline constexpr std::array<int, 5> saturday_days  = {-1, 2, 3, 4, 5};
    static inline constexpr std::array<int, 5> sunday_days    = {-2, 1, 2, 3, 4};

public:
    QUARISMA_NODISCARD UTIL_API static quarisma::datetime add_tenor(
        const quarisma::datetime& d, const quarisma::tenor& t, int multiplier = 1);

    QUARISMA_NODISCARD static inline constexpr int next_weekend_days(
        quarisma::week_day_type day, bool forward_search) noexcept
    {
        int index = static_cast<int>(day) - 1;  // Assuming week_day_type is 1-based
        return forward_search ? forward_weekend_days[index] : backward_weekend_days[index];
    }

    QUARISMA_NODISCARD static inline constexpr bool is_leap_year(long year) noexcept
    {
        return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    }

    QUARISMA_NODISCARD static inline constexpr int month_length(int month, bool leap_year) noexcept
    {
        if (month < 1 || month > time::MONTHS_PER_YEAR)
            return 0;
        return (month == 2 && leap_year) ? 29 : DAYS_IN_MONTH[month - 1];
    }

    QUARISMA_NODISCARD UTIL_API static bool is_date(const std::string& str);

    QUARISMA_NODISCARD static constexpr std::array<int, 5> next_business_days(
        quarisma::week_day_type day) noexcept
    {
        switch (day)
        {
        case quarisma::week_day_type::MONDAY:
            return monday_days;
        case quarisma::week_day_type::TUESDAY:
            return tuesday_days;
        case quarisma::week_day_type::WEDNESDAY:
            return wednesday_days;
        case quarisma::week_day_type::THURSDAY:
            return thursday_days;
        case quarisma::week_day_type::FRIDAY:
            return friday_days;
        case quarisma::week_day_type::SATURDAY:
            return saturday_days;
        default:  // SUNDAY
            return sunday_days;
        }
    }

    QUARISMA_NODISCARD static inline constexpr bool is_same_day(const int& d, int roll_day) noexcept
    {
        return julian_date_to_day(d) == roll_day;
    }

    UTIL_API static datetime nearst_imm_dates(
        const datetime&       start_date,
        int                   months_in_period = 3,
        quarisma::week_day_type day_of_week      = quarisma::week_day_type::WEDNESDAY,
        int                   n                = 3,
        bool                  is_week          = true);

    UTIL_API static datetime next_imm_date(
        const datetime&       start_date,
        int                   months_in_period = 3,
        quarisma::week_day_type day_of_week      = quarisma::week_day_type::WEDNESDAY,
        int                   n                = 3,
        bool                  is_week          = true);

    QUARISMA_NODISCARD UTIL_API static datetime credit_imm_date(
        const datetime& d, int months_in_period = 3, int day_of_month = 20) noexcept;

#ifndef __QUARISMA_WRAP__

    UTIL_API static void merge_dates(
        const std::vector<datetime>& array1,
        const std::vector<datetime>& array2,
        std::vector<datetime>&       ret);

    UTIL_API static void index_subset_dates(
        const std::vector<datetime>& subset_dates,
        const std::vector<datetime>& dates,
        std::vector<size_t>&         indices);

    UTIL_API static void interpolate_from_subset_dates(
        const std::vector<datetime>& dates,
        const std::vector<datetime>& subset_dates,
        std::vector<size_t>&         indices);

    UTIL_API static size_t find_index(
        const datetime& t, quarisma::span<const datetime> model_dates, bool right) noexcept;

    //left=true: t is in [model_dates[k-1], model_dates[k][ then return k-1
    //left=false: t is in ]model_dates[k-1], model_dates[k]] then return k
    UTIL_API static size_t date_offset(
        const datetime& t, const std::vector<datetime>& model_dates, bool left = true);

#endif

private:
    friend class datetime;
    friend class month_day_year;

    QUARISMA_DELETE_CLASS(datetime_helper);

    static constexpr int EXCEL_DAYS_OFFSET  = 2447094;
    static constexpr int DAYS_OFFSET        = 2415019 + 68569;
    static constexpr int DAYS_PER_400_YEARS = 146097;
    static constexpr int DAYS_PER_4_YEARS   = 1461;
    static constexpr int DAYS_PER_80_MONTHS = 2447;

    QUARISMA_NODISCARD static constexpr int julian_date_to_day(int date) noexcept
    {
        int       l = date + DAYS_OFFSET;
        const int n = (4 * l) / DAYS_PER_400_YEARS;
        l -= (DAYS_PER_400_YEARS * n + 3) / 4;
        const int i = (4000 * (l + 1)) / DAYS_PER_4_YEARS / 1000;
        l           = l - (DAYS_PER_4_YEARS * i) / 4 + 31;
        const int j = (80 * l) / DAYS_PER_80_MONTHS;

        return l - (DAYS_PER_80_MONTHS * j) / 80;
    }

    static constexpr void julian_date_to_dmy(
        int serial_date, int& n_day, int& n_month, int& n_year) noexcept
    {
        int       l = serial_date + DAYS_OFFSET;
        const int n = (4 * l) / DAYS_PER_400_YEARS;
        l -= (DAYS_PER_400_YEARS * n + 3) / 4;
        const int i = (4000 * (l + 1)) / DAYS_PER_4_YEARS / 1000;
        l           = l - (DAYS_PER_4_YEARS * i) / 4 + 31;
        const int j = (80 * l) / DAYS_PER_80_MONTHS;

        n_day   = l - (DAYS_PER_80_MONTHS * j) / 80;
        l       = j / 11;
        n_month = j + 2 - time::MONTHS_PER_YEAR * l;
        n_year  = 100 * (n - 49) + i + l;

        QUARISMA_CHECK_DEBUG(n_day > 0 && n_day < 32, "wrong day", n_day);
        QUARISMA_CHECK_DEBUG(n_month > 0 && n_month < 13, "wrong month", n_month);
    }

    QUARISMA_NODISCARD static inline constexpr int julian_date(int d, int m, int y) noexcept
    {
        QUARISMA_CHECK_DEBUG(d > 0 && d < 32, "wrong day", d);
        QUARISMA_CHECK_DEBUG(m > 0 && m < 13, "wrong month", m);
        if (m <= 2)
        {
            --y;
            m += 12;
        }
        return ((1461 * (y + 4800)) >> 2) + ((367 * (m - 2)) / 12) -
               ((3 * ((y + 4900) / 100)) >> 2) + d - EXCEL_DAYS_OFFSET;
    }
};
}  // namespace quarisma
