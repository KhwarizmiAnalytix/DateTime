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

namespace quarisma
{
/**
 * @enum index_enum
 * @brief Enum class representing different types of financial indices.
 */
enum class index_enum : int
{
    /**
     * @brief Interbank Offered Rate.
     * Common interest rate benchmark for loans and derivatives.
     */
    IBOR,

    /**
     * @brief IBOR Fallback.
     * Index used as a replacement when standard IBOR is unavailable.
     */
    IBORFB,

    /**
     * @brief Risk-Free Rate.
     * Interest rate swap linked to an Risk-Free Rate.
     */
    RFR,

    /**
     * @brief Composite Index.
     * Combination of several financial indices or indicators.
     */
    COMPINDEX,

    /**
     * @brief Foreign Exchange (Forex).
     * Market for trading currencies.
     */
    FX,

    /**
     * @brief Constant Maturity Swap.
     * Interest rate swap where the floating leg resets periodically.
     */
    CMS,

    /**
     * @brief Combination of OIS and CMS swaps.
     * Complex financial product involving both swap types.
     */
    OISCMS,

    /**
     * @brief CMS Fallback.
     * Index used as a fallback when the standard CMS is unavailable.
     */
    CMSFB,

    /**
     * @brief Inflation Index.
     * Tracks the rate of inflation in an economy.
     */
    INFLATION,

    /**
     * @brief Equity Index.
     * Represents stock market indices or equities.
     */
    EQ,

    /**
     * @brief Market Total Return Adjusted.
     * Measures total return, including dividends and price changes.
     */
    MKTTA,

    /**
     * @brief Dynamic Index.
     * Index that adjusts based on certain criteria or models.
     */
    DYNA,

    /**
     * @brief Dynamic Adjusted Index.
     * Similar to DYNA but with additional adjustments applied.
     */
    DYNAAD,

    /**
     * @brief Futures Index.
     * Tracks indices or prices related to futures contracts.
     */
    FUT,

    /**
     * @brief Credit Index.
     * Tracks credit markets or credit derivatives.
     */
    CREDIT,

    /**
     * @brief Undefined Index.
     * Placeholder for indices that do not fit predefined categories.
     */
    UNDEF,

    /**
     * @brief Constant Maturity Treasury Index.
     * Based on U.S. Treasury securities' yields.
     */
    CMT,

    /**
     * @brief Municipal Bonds Index.
     * Tracks the performance of bonds issued by local governments.
     */
    MUNI,

    /**
     * @brief Municipal Bond Yield Index.
     * Tracks the yields of municipal bonds.
     */
    MUNIBONDYIELD,

    /**
     * @brief Commodities Index.
     * Tracks prices of commodities such as oil, gold, etc.
     */
    CMD,

    /**
     * @brief Bond Index.
     * Tracks bond prices or yields.
     */
    BOND,

    /**
     * @brief Dollar Value of 01.
     * Measures change in bond price for a 1 basis point change in yield.
     */
    DV01,

    /**
     * @brief Swaption Index.
     * Tracks prices or implied volatility of swaptions.
     */
    SWAPTION,

    /**
     * @brief Zero-Coupon Bond Index.
     * Tracks prices or yields of zero-coupon bonds.
     */
    ZEROCOUPON,

    /**
     * @brief Tenor-Normalized Adjusted Price Index.
     * Normalizes prices across different tenors.
     */
    TNAP,

    /**
     * @brief Adjusted Futures Index.
     * Futures prices adjusted for certain factors.
     */
    FUTADJUST,

    /**
     * @brief Overnight Indexed Swap with FX Adjustment.
     * OIS index adjusted for currency exchange rates.
     */
    OISFXADJUST,

    /**
     * @brief LIBOR with FX Adjustment.
     * LIBOR index adjusted for currency exchange rates.
     */
    LIBORFXADJUST,

    /**
     * @brief Coupon Bond Index.
     * Tracks bonds that pay periodic interest (coupons).
     */
    COUPONBOND,

    /**
     * @brief Economic Data Index.
     * Tracks key economic indicators like GDP, inflation, etc.
     */
    ECONDATA,

    /**
     * @brief Bond Broker Price Index.
     * Tracks bond prices as quoted by brokers.
     */
    BONDBROKERPRICE,
};

}  // namespace quarisma