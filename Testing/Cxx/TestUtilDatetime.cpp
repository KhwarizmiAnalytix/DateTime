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

    END_LOG_TO_FILE(Datetime);
    END_TEST();
}
