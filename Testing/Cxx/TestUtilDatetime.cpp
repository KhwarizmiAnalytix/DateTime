#include <string>

#include "common/datetime_macros.h"
#include "date.h"
#include "datetimeTest.h"

using namespace datetime;

DATETIMETEST(Util, Datetime)
{
    START_LOG_TO_FILE(Datetime);

    ::datetime::date d(2010, 3, 21);

    EXPECT_EQ(year_of(d.ymd()), 2010);
    EXPECT_EQ(month_of(d.ymd()), 3);
    EXPECT_EQ(day_of(d.ymd()), 21);

    DATETIME_LOGF(INFO, "date : %s", d.to_string().c_str());

    d = ::datetime::date(2010, 3, 21);
    d += 1;
    EXPECT_EQ(day_of(d.ymd()), 22);

    ++d;
    EXPECT_EQ(day_of(d.ymd()), 23);

    --d;
    EXPECT_EQ(day_of(d.ymd()), 22);

    ::datetime::date rhs(2010, 3, 17);
    ::datetime::date lhs(2010, 3, 27);

    EXPECT_TRUE(rhs < lhs);
    EXPECT_TRUE(rhs <= lhs);
    EXPECT_TRUE(lhs == lhs);
    EXPECT_TRUE(lhs > rhs);
    EXPECT_TRUE(lhs >= rhs);
    EXPECT_TRUE(lhs != rhs);

    END_LOG_TO_FILE(Datetime);
    END_TEST();
}
