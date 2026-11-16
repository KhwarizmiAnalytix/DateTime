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

#include <cmath>

namespace quarisma
{
enum class option_output_enum : int
{
    INVALID = -1,
    PV      = 0,
    DV01    = 1,
    PAR     = 2,
};

//------------------------------------------------------------------------------
enum class option_enum : int
{
    INVALID = -1,
    CALL    = 0,
    PUT     = 1,
    PRICES  = 2,
};

//------------------------------------------------------------------------------
enum class repo_extrapolation_enum : int
{
    INVALID     = -1,
    NO_SPREAD   = 0,
    FLAT_SPREAD = 1
};

//------------------------------------------------------------------------------
enum class mid_volatility_source_enum : int
{
    INVALID    = -1,
    VOLATILITY = 0,
    PREMIUM    = 1
};

//------------------------------------------------------------------------------
/**
 * @brief Enumeration class defining different types of option exercise styles
 */
enum class option_exercice_enum : int
{
    /**
     * European options can only be exercised at expiration.
     */
    EUROPEAN = 0,

    /**
     * American options can be exercised at any time up to expiration.
     */
    AMERICAN = 1
};

//------------------------------------------------------------------------------
enum class implied_volatility_enum : int
{
    INVALID    = -1,
    NORMAL     = 0,
    LOG_NORMAL = 1,
    PARAMETRIC = 2
};

//------------------------------------------------------------------------------
enum class delta_quote_enum : int
{
    INVALID           = -1,
    DOMESTIC_FOREING  = 0,
    FOREING_FOREING   = 1,
    DOMESTIC_DOMESTIC = 2,
    FOREING_DOMESTIC  = 3
};

//------------------------------------------------------------------------------
enum class delta_convention_enum : int
{
    INVALID = -1,
    SPOT    = 0,
    FORWARD = 1
};

//------------------------------------------------------------------------------
enum class delta_atm_convention_enum : int
{
    INVALID             = -1,
    SPOT                = 0,
    FORWARD             = 1,
    ZERO_DELTA_STRADDLE = 2
};

//------------------------------------------------------------------------------
enum class currency_convention_enum : int
{
    INVALID  = -1,
    DOMESTIC = 0,
    FOREIGN  = 1
};

//------------------------------------------------------------------------------
inline delta_quote_enum delta_quote_from_currency_convention(
    currency_convention_enum booking, currency_convention_enum facing)
{
    if (booking == currency_convention_enum::DOMESTIC)
    {
        if (facing == currency_convention_enum::DOMESTIC)
        {
            return delta_quote_enum::DOMESTIC_DOMESTIC;
        }

        return delta_quote_enum::DOMESTIC_FOREING;
    }
    if (facing == currency_convention_enum::DOMESTIC)
    {
        return delta_quote_enum::FOREING_DOMESTIC;
    }

    return delta_quote_enum::FOREING_FOREING;
};

//------------------------------------------------------------------------------
enum class strangle_convention_enum : int
{
    INVALID     = -1,
    THEORETICAL = 0,
    MARKET      = 1
};

//------------------------------------------------------------------------------
/**
 * @brief Enumeration class defining different types of repository calibration methods
 */
enum class repo_calibration_enum : int
{
    INVALID = -1,
    /**
     * Fits the repo curve and uses it for both implied volatility and anchor strike calculations.
     * This is the default calibration method (value = 0).
     */
    IMPLIED_FORWARD = 0,

    /**
     * Uses input forward rates directly without fitting a repo curve.
     * No repository curve fitting is performed (value = 1).
     */
    INPUT_FORWARD = 1,

    /**
     * Fits the repo curve and uses the resulting forward curve for implied volatility calculations.
     * The original forward rates are maintained for anchor strike calculations (value = 2).
     */
    INPUT_FORWARD_ANCHORING = 2,

    /**
     * Fits the repo curve using averaged rates and applies the resulting forward curve
     * for both implied volatility and anchor strike calculations (value = 3).
     */
    FORWARD_WITH_AVERAGED_REPO = 3,

    /**
     * Uses the forward curve with a transformed repo curve for both implied volatility
     * and anchor strike calculations (value = 4).
     */
    FORWARD_WITH_TRANSFORMED_REPO = 4
};
}  // namespace quarisma
