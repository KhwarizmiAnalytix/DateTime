/*
 * Datetime: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Datetime and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@datetime.co.uk
 * Website: https://www.datetime.co.uk
 */

#include "business_day_convention/business_day_convention_roll_nth_weekday.h"

#include "datetime.h"

namespace datetime
{

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::~business_day_convention_roll_nth_weekday() = default;

//-----------------------------------------------------------------------------
business_day_convention_roll_nth_weekday::business_day_convention_roll_nth_weekday(
    int n, std::chrono::weekday weekday)
    : business_day_convention_weekday(weekday), n_(n)
{
    validate_rule();
}

//-----------------------------------------------------------------------------
datetime business_day_convention_roll_nth_weekday::adjust(const datetime& base_date) const
{
    DATETIME_CHECK_DEBUG(n_ >= 1 && n_ <= 5, "n must be between 1 and 5 (inclusive), got: ", n_);
    DATETIME_CHECK_DEBUG(
        weekday_.ok(), "Weekday must be valid for nth weekday adjustment");

    const auto ymd = base_date.ymd();
    const auto nth = ymd.year() / ymd.month() /
                     weekday_[static_cast<unsigned>(n_)];

    DATETIME_CHECK(
        nth.ok(),
        "The ",
        n_,
        "th ",
        static_cast<int>(weekday_.iso_encoding()),
        " does not exist in month ",
        month_of(ymd),
        " of year ",
        year_of(ymd));

    return std::chrono::sys_days{nth};
}

//-----------------------------------------------------------------------------
void business_day_convention_roll_nth_weekday::validate_rule() const
{
    // Call parent validation for weekday
    business_day_convention_weekday::validate();

    DATETIME_CHECK(n_ >= 1 && n_ <= 7, "n must be between 1 and 7 (inclusive) - got: ", n_);
}

//-----------------------------------------------------------------------------
DATETIME_SERIALIZATION_METHODES(business_day_convention_roll_nth_weekday);
DATETIME_REGISTER_DERIVED_SERIALIZATION(business_day_convention_roll_nth_weekday);

}  // namespace datetime
