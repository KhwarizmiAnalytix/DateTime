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

#include "common/interpolator_double_factory.h"

#include "interpolator/interpolator_composit.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
namespace
{
// Template specializations for different interpolator types
template <size_t N>
struct interpolator_creator
{
    static ptr_const<interpolator_double_factory::interpolator_double> create(
        std::vector<datetime>           x,
        std::vector<double>             y,
        std::vector<datetime>           switch_points,
        std::vector<interpolation_enum> interpolation_types)
    {
        std::array<datetime, N - 1>       switch_array;
        std::array<interpolation_enum, N> interp_array;

        // Copy switch points and interpolation types to arrays
        for (size_t i = 0; i < N - 1; ++i)
        {
            switch_array[i] = switch_points[i];
        }
        for (size_t i = 0; i < N; ++i)
        {
            interp_array[i] = interpolation_types[i];
        }

        return util::make_ptr_const<
            compose_interpolators<std::vector<double>, datetime, double, N>>(
            std::move(x), std::move(y), std::move(switch_array), std::move(interp_array));
    }
};

// Specialization for dual interpolator (N=2)
template <>
struct interpolator_creator<2>
{
    static ptr_const<interpolator_double_factory::interpolator_double> create(
        std::vector<datetime>           x,
        std::vector<double>             y,
        std::vector<datetime>           switch_points,
        std::vector<interpolation_enum> interpolation_types)
    {
        std::array<datetime, 1>           switch_array{switch_points[0]};
        std::array<interpolation_enum, 2> interp_array{
            interpolation_types[0], interpolation_types[1]};

        return util::make_ptr_const<
            quarisma::interpolator_dual<std::vector<double>, datetime, double>>(
            std::move(x), std::move(y), std::move(switch_array), std::move(interp_array));
    }
};

// Specialization for triple interpolator (N=3)
template <>
struct interpolator_creator<3>
{
    static ptr_const<interpolator_double_factory::interpolator_double> create(
        std::vector<datetime>           x,
        std::vector<double>             y,
        std::vector<datetime>           switch_points,
        std::vector<interpolation_enum> interpolation_types)
    {
        std::array<datetime, 2>           switch_array{switch_points[0], switch_points[1]};
        std::array<interpolation_enum, 3> interp_array{
            interpolation_types[0], interpolation_types[1], interpolation_types[2]};

        return util::make_ptr_const<interpolator_triple<std::vector<double>, datetime, double>>(
            std::move(x), std::move(y), std::move(switch_array), std::move(interp_array));
    }
};
}  // namespace

//-----------------------------------------------------------------------------
ptr_const<interpolator_double_factory::interpolator_double>
interpolator_double_factory::create_n_interpolator(
    size_t                          n,
    std::vector<datetime>           x,
    std::vector<double>             y,
    std::vector<datetime>           switch_points,
    std::vector<interpolation_enum> interpolation_types)
{
    switch (n)
    {
    case 0:
        return interpolator_factory<std::vector<double>, datetime, double>::create_ptr(
            interpolation_enum::PIECEWISE_CONSTANT_LEFT, std::move(x), std::move(y));
    case 1:
        return interpolator_factory<std::vector<double>, datetime, double>::create_ptr(
            interpolation_types[0], std::move(x), std::move(y));
    case 2:
        return interpolator_creator<2>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 3:
        return interpolator_creator<3>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 4:
        return interpolator_creator<4>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 5:
        return interpolator_creator<5>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 6:
        return interpolator_creator<6>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 7:
        return interpolator_creator<7>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 8:
        return interpolator_creator<8>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 9:
        return interpolator_creator<9>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 10:
        return interpolator_creator<10>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 11:
        return interpolator_creator<11>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    case 12:
        return interpolator_creator<12>::create(
            std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
    default:
        QUARISMA_THROW(
            "Unsupported number of interpolation types: ",
            n,
            ". Currently supports 0-12 interpolation types.");
    }
}

//-----------------------------------------------------------------------------
ptr_const<interpolator_double_factory::interpolator_double>
interpolator_double_factory::create_composite_interpolator(
    std::vector<datetime>           x,
    std::vector<double>             y,
    std::vector<datetime>           switch_points,
    std::vector<interpolation_enum> interpolation_types)
{
    QUARISMA_CHECK(
        interpolation_types.size() == switch_points.size() + 1,
        "Number of interpolation types (",
        interpolation_types.size(),
        ") must be one more than number of switch points (",
        switch_points.size(),
        ").");

    const auto n = x.size() < 2 ? 0 : interpolation_types.size();

    return create_n_interpolator(
        n, std::move(x), std::move(y), std::move(switch_points), std::move(interpolation_types));
}
}  // namespace quarisma