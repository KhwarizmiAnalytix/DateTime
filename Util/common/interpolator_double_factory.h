/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#pragma once

#include "UtilModule.h"
#include "date/datetime.h"
#include "interpolator/interpolator_factory.h"

namespace quarisma
{
class interpolator_double_factory
{
public:
    using interpolator_double = interpolator<std::vector<double>, datetime, double>;

    UTIL_API static ptr_const<interpolator_double> create_composite_interpolator(
        std::vector<datetime>           x,
        std::vector<double>             y,
        std::vector<datetime>           switch_points,
        std::vector<interpolation_enum> interpolation_types);

    UTIL_API static ptr_const<interpolator_double> create_n_interpolator(
        size_t                          n,
        std::vector<datetime>           x,
        std::vector<double>             y,
        std::vector<datetime>           switch_points,
        std::vector<interpolation_enum> interpolation_types);
};
}  // namespace quarisma