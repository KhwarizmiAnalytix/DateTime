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

#include "business_day_convention.h"
#include "common/datetime_export.h"
#include "common/datetime_macros.h"

#include <string_view>

namespace datetime
{
class calendar;

/**
 * @brief Constructs a business_day_convention from a string description.
 *
 * Parses @p str and returns a heap-allocated convention ready to use.
 * All names are case-insensitive.
 *
 * **FpML bare names** (BusinessDayConventionEnum) — maps to
 * business_day_convention_from_convention.  A @p holidays calendar is
 * required for every convention except NONE / NOTAPPLICABLE.
 *
 * | FpML string      | Convention              |
 * |------------------|-------------------------|
 * | `NONE`           | UNADJUSTED              |
 * | `NOTAPPLICABLE`  | UNADJUSTED              |
 * | `FOLLOWING`      | FOLLOWING               |
 * | `PRECEDING`      | PRECEDING               |
 * | `MODFOLLOWING`   | MODIFIED_FOLLOWING      |
 * | `MODPRECEDING`   | MODIFIED_PRECEDING      |
 * | `FRN`            | MODIFIED_FOLLOWING      |
 * | `EOM`            | LAST_DAY                |
 *
 * Project-specific extensions (also accepted):
 * `UNADJUSTED`, `MODIFIED_FOLLOWING`, `MODIFIED_PRECEDING`,
 * `LAST_DAY`, `FIRST_DAY`, `LAST_BUSINESS_DAY`, `FIRST_BUSINESS_DAY`,
 * `KOREAN`, `ISRAELI`, `FX_FORWARD`.
 *
 * **Parameterised form** — `TYPE(arg, ...)` (also case-insensitive):
 * | String                       | Type                                          |
 * |------------------------------|-----------------------------------------------|
 * | `ROLL_DAY(d)`                | business_day_convention_roll_day(d, false)                       |
 * | `ROLL_DAY(d,true)`           | business_day_convention_roll_day(d, true)                        |
 * | `NTH_WEEKDAY(n,WD)`          | business_day_convention_roll_nth_weekday                         |
 * | `WEEKDAY(WD)`                | business_day_convention_roll_weekday (mode::same)                |
 * | `BWEEKDAY(d,WD)`             | business_day_convention_roll_weekday (mode::before, anchor d)    |
 * | `AWEEKDAY(d,WD)`             | business_day_convention_roll_weekday (mode::after,  anchor d)    |
 * | `LWEEKDAY(WD)`               | business_day_convention_roll_weekday (mode::last)                |
 *
 * `WD` is any of `SUNDAY`–`SATURDAY` (case-insensitive; `SUN`–`SAT` also work).
 *
 * @param str      String describing the convention (see above).
 * @param holidays Calendar used for most bare-name conventions.
 *                 May be null for NONE / NOTAPPLICABLE and all parameterised forms.
 * @return A `ptr_const<business_day_convention>` owning the new object.
 * @throws std::invalid_argument if @p str cannot be parsed or a required
 *         argument is missing/invalid.
 */
DATETIME_NODISCARD DATETIME_API ptr_const<business_day_convention>
make_business_day_convention(std::string_view            str,
                             const ptr_const<calendar>&  holidays = nullptr);

}  // namespace datetime
