#include "date/datetime.h"

#include <string>

#include "common/constants.h"
#include "date/datetime_helper.h"
#include "date/month_day_year.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
std::string datetime::to_string() const
{
    return month_day_year(*this).to_string();
}
}  // namespace quarisma
