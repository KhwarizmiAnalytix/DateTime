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

#include <vector>

#include "UtilModule.h"  // IWYU pragma: keep
#include "date/datetime.h"
#include "interpolator/interpolator_factory.h"

namespace quarisma
{
#ifndef __QUARISMA_WRAP__
template <typename Container, typename T, typename S>
class interpolator;

template <typename Container, typename T, typename S>
class interpolator_cubic_spline;

template <typename Container, typename T, typename S>
class interpolator_flat;

template <typename Container, typename T, typename S>
class interpolator_cubic_hermite;

template <typename Container, typename T, typename S>
class interpolator_geometric;

template <typename Container, typename T, typename S>
class interpolator_geometric_average;

template <typename Container, typename T, typename S>
class interpolator_linear;

template <typename Container, typename T, typename S>
class interpolator_linear_exponential;

template <typename Container, typename T, typename S, typename... Interpolators>
class interpolator_composite;

// Type aliases with _double suffix
using interpolator_double = interpolator<std::vector<double>, datetime, double>;

using interpolator_cubic_spline_double =
    interpolator_cubic_spline<std::vector<double>, datetime, double>;

using interpolator_flat_double = interpolator_flat<std::vector<double>, datetime, double>;

using interpolator_cubic_hermite_double =
    interpolator_cubic_hermite<std::vector<double>, datetime, double>;

using interpolator_geometric_double = interpolator_geometric<std::vector<double>, datetime, double>;

using interpolator_geometric_average_double =
    interpolator_geometric_average<std::vector<double>, datetime, double>;

using interpolator_linear_double = interpolator_linear<std::vector<double>, datetime, double>;

using interpolator_average_double = interpolator_average<std::vector<double>, datetime, double>;

using interpolator_linear_exponential_double =
    interpolator_linear_exponential<std::vector<double>, datetime, double>;

using interpolator_dual_double = interpolator_composite<
    std::vector<double>,
    datetime,
    double,
    interpolator_double,
    interpolator_double>;

using interpolator_triple_double = interpolator_composite<
    std::vector<double>,
    datetime,
    double,
    interpolator_double,
    interpolator_double,
    interpolator_double>;
#else
class UTIL_API interpolator_double
{
    QUARISMA_DELETE_CLASS(interpolator_double);

public:
    double interpolate(const datetime& x) const;

    const std::vector<datetime>& x() const noexcept;

    const std::vector<double>& y() const noexcept;

    const std::vector<datetime>& dates() const noexcept;

    const std::vector<double>& rates() const noexcept;
};
#endif
}  // namespace quarisma
