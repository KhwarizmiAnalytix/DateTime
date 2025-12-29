#include <algorithm>
#include <cctype>
#include <string>

#include "common/macros.h"
#include "date/tenor.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, Tenor)
{
    START_LOG_TO_FILE(Tenor);
    {
        auto t = quarisma::tenor();
        EXPECT_EQ(t.n(), 0);
    }
    {
        std::string str("1d");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = quarisma::tenor(quarisma::frequency_type::DAILY);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("1w");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = quarisma::tenor(quarisma::frequency_type::WEEKLY);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("2w");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = quarisma::tenor(quarisma::frequency_type::BIWEEKLY);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "BIWEEKLY");
    }
    {
        std::string str("2m");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        auto t1 = quarisma::tenor(1, quarisma::frequency_type::BIMONTHLY);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), "BIMONTHLY");
    }
    {
        std::string str("5d");
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        int n = 5;

        auto t1 = quarisma::tenor(n, quarisma::tenor_unit::DAY);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8w");
        int         n = 8;

        auto t1 = quarisma::tenor(n, quarisma::tenor_unit::WEEK);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = quarisma::tenor(n, quarisma::tenor_unit::MONTH);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        std::string str("8m");
        int         n = 8;

        auto t1 = quarisma::tenor(n, quarisma::tenor_unit::MONTH);
        auto t2 = quarisma::tenor(str);

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), str);
    }
    {
        quarisma::tenor t2;
        std::string   str("15y");
        int           n = 15;

        auto t1 = quarisma::tenor(n, quarisma::tenor_unit::YEAR);
        t2      = str;

        EXPECT_EQ(t1.n(), t2.n());
        EXPECT_EQ(t1.n(), t2.n());
        std::transform(str.begin(), str.end(), str.begin(), ::toupper);

        EXPECT_EQ(t1.to_string(), str);
    }

    END_LOG_TO_FILE(Tenor);
    END_TEST();
}
