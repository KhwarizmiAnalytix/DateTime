#pragma once

#include <algorithm>
#include <vector>

#include "UtilModule.h"
#include "common/pointer.h"
#include "common/wrapping_hints.h"
#include "date/datetime.h"
#include "date/datetime_enums.h"
#include "date/month_day_year.h"
#include "date/tenor.h"
#include "util/exception.h"
#include "util/logging.h"

namespace quarisma
{
class UTIL_EXPORT future_convention
{
    future_convention_type convention_type_;
    std::string            date_expression_code_;

public:
    future_convention(business_day_convention_type roll_conv, datetime ref_info_date);

    datetime expiry(
        datetime         ref_date,
        int              period_months,
        future_date_type date_type = future_date_type::FDT_EXPIRY) const;

    datetime expiry(
        datetime ref_date, const std::string& period_label, future_date_type date_type) const;

    static std::string holiday_code(future_convention_type conv);

private:
    datetime future_date_for_month_year(future_date_type date_type, int y, int m) const;
};
}  // namespace quarisma
