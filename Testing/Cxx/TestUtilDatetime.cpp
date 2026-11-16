#include <string>

#include "common/datetime_macros.h"
#include "datetime.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Util, Datetime)
{
    START_LOG_TO_FILE(Datetime);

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

    END_LOG_TO_FILE(Datetime);
    END_TEST();
}
