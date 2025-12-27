#include "date/datetime.h"

#include <string>

#include "common/constants.h"
#include "date/datetime_helper.h"
#include "date/year_month_day.h"

namespace xsigma
{
//-----------------------------------------------------------------------------
std::string datetime::to_string() const
{
    return year_month_day(*this).to_string();
}
}  // namespace xsigma
