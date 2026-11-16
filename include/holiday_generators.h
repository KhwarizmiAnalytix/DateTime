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

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "common/datetime_export.h"
#include "common/datetime_macros.h"

namespace datetime
{
class calendar;
class datetime;
/**
 * @brief Namespace containing holiday generator utilities
 *
 * This namespace provides functions to create calendar instances with
 * pre-configured holiday schedules for various countries and markets.
 */
class holiday_generators
{
    DATETIME_DELETE_CLASS(holiday_generators);

public:
    /**
 * @brief Returns a list of holidays for a given calendar name and year range
 *
 * @param calendar_name Name of the predefined calendar
 * @param from_year Start year for holiday generation (inclusive)
 * @param to_year End year for holiday generation (inclusive)
 * @return std::vector<datetime> List of holidays for the specified calendar and years
 * @throws std::invalid_argument if calendar_name is not recognized
 */
    DATETIME_API static std::vector<datetime> holidays_list(
        const std::string& calendar_name, const int& from_year, const int& to_year);

    /**
 * @brief Creates a calendar by name for a range of years
 *
 * @param calendar_name Name of the predefined calendar
 * @param from_year Start year for holiday generation (inclusive)
 * @param to_year End year for holiday generation (inclusive)
 * @return calendar The requested calendar with holidays for the specified years
 * @throws std::invalid_argument if calendar_name is not recognized
 */
    DATETIME_API static ptr_const<calendar> create_calendar(
        const std::string& calendar_name, const int& from_year, const int& to_year);

};  // namespace holiday_generators
}  // namespace datetime
