#include "datetime.h"

#include <string>

#include "common/constants.h"
#include "datetime_helper.h"
#include "year_month_day.h"

namespace datetime
{
//-----------------------------------------------------------------------------
std::string datetime::to_string() const
{
    return year_month_day(*this).to_string();
}
}  // namespace datetime
