#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

#include "common/macros.h"
#include "date/datetime.h"
#include "date/datetime_helper.h"
#include "date/month_day_year.h"
#include "date/tenor.h"
#include "util/logger.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, DatetimeHelper)
{
    START_LOG_TO_FILE(DatetimeHelper);

    auto d = quarisma::month_day_year(2021, 12, 8);

    int year  = d.year;
    int month = d.month;
    int day   = d.day;

    EXPECT_EQ(year, 2021);
    EXPECT_EQ(month, 12);
    EXPECT_EQ(day, 8);

    std::string str = d.to_string(quarisma::iso_type::ISO8601_DATE);
    QUARISMA_LOGF(
        INFO,
        "date (ISO8601_DATE) %s, %f",
        str.c_str(),
        quarisma::month_day_year(str).to_datetime().as_float());

    quarisma::datetime date(d.to_datetime());

    auto date2 = quarisma::datetime_helper::add_tenor(date, quarisma::tenor("5d"));
    auto d2    = quarisma::month_day_year(date2);
    EXPECT_EQ(d2.day, 13);

    date2 = quarisma::datetime_helper::add_tenor(date, quarisma::tenor("1M"));
    d2    = quarisma::month_day_year(date2);
    EXPECT_EQ(d2.day, 8);
    EXPECT_EQ(d2.month, 1);
    EXPECT_EQ(d2.year, 2022);

    date2 = quarisma::datetime_helper::add_tenor(date, quarisma::tenor("12M"));
    d2    = quarisma::month_day_year(date2);
    EXPECT_EQ(d2.day, 8);
    EXPECT_EQ(d2.month, 12);
    EXPECT_EQ(d2.year, 2022);

    date2 = quarisma::datetime_helper::add_tenor(date, quarisma::tenor("1Y"));
    d2    = quarisma::month_day_year(date2);
    EXPECT_EQ(d2.day, 8);
    EXPECT_EQ(d2.month, 12);
    EXPECT_EQ(d2.year, 2022);

    double d3;

    EXPECT_TRUE(quarisma::datetime_helper::is_date("2021-12-08T16:56:43"));
    EXPECT_TRUE(quarisma::datetime_helper::is_date("2021-12-08"));

    EXPECT_FALSE(quarisma::datetime_helper::is_date("16:56:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("202-112-08T16:56:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-1-208T16:56:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-12-0-T16:56:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-12-08T:1656:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-12-08T165:6:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-12-08T16:564:3"));

    EXPECT_FALSE(quarisma::datetime_helper::is_date("202-112-08"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-1-208"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-12-0-"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2020112-08"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("2021-11208"));

    EXPECT_FALSE(quarisma::datetime_helper::is_date(":1656:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("165:6:43"));
    EXPECT_FALSE(quarisma::datetime_helper::is_date("16:564:3"));

    EXPECT_FALSE(quarisma::datetime_helper::is_date("16:56:4"));

    d3 = quarisma::month_day_year("2021-12-08T16:56:43").to_datetime().as_float();
    EXPECT_EQ(d.to_datetime().as_float(), d3);

    d3 = quarisma::month_day_year("2021-12-08T16:56:43.000").to_datetime().as_float();
    EXPECT_EQ(d.to_datetime().as_float(), d3);

    ASSERT_ANY_THROW(quarisma::month_day_year("2021-1-208"));
    ASSERT_ANY_THROW(quarisma::month_day_year("2021-12-0-"));
    ASSERT_ANY_THROW(quarisma::month_day_year("202-112-08"));
    ASSERT_ANY_THROW(quarisma::month_day_year("2021-1-208"));
    ASSERT_ANY_THROW(quarisma::month_day_year("2021-12-0-"));
    ASSERT_ANY_THROW(quarisma::month_day_year("2021-120-8"));

    std::vector<datetime> subset_dates = {
        quarisma::datetime(4258),
        quarisma::datetime(5824),
    };
    std::vector<datetime> dates = {
        quarisma::datetime(4212),
        quarisma::datetime(4258),
        quarisma::datetime(5814),
        quarisma::datetime(5824),
        quarisma::datetime(6258)};

    std::vector<size_t> indexs;

    quarisma::datetime_helper::index_subset_dates(subset_dates, dates, indexs);
    EXPECT_EQ(indexs[0], 1);
    EXPECT_EQ(indexs[1], 3);

    std::vector<datetime> subset_dates2 = {
        quarisma::datetime(4212), quarisma::datetime(5814), quarisma::datetime(6258)};

    std::vector<datetime> ret;
    quarisma::datetime_helper::merge_dates(subset_dates2, subset_dates, ret);
    EXPECT_EQ(ret, dates);

    std::vector<size_t> indexs2;
    quarisma::datetime_helper::interpolate_from_subset_dates(dates, subset_dates, indexs2);

    for (size_t i = 0; i < dates.size(); ++i)
        EXPECT_EQ(quarisma::datetime_helper::date_offset(dates[i], dates), i);

    auto date_ = month_day_year(2024, 01, 05).to_datetime();
    auto tmp   = month_day_year(
        datetime_helper::nearst_imm_dates(date_, 3, quarisma::week_day_type::FRIDAY, 2));

    END_LOG_TO_FILE(DatetimeHelper);

    END_TEST();
}
