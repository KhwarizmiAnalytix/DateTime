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

#include "day_count_fraction/day_count_fraction_enum.h"

#include <algorithm>
#include <iterator>
#include <stdexcept>
#include <string>

namespace datetime
{

// String → enum.
// FpML 5.x DayCountFraction enumeration uses slash notation (ACT/360,
// ACT/365.FIXED, ACT/ACT.ISDA, …).  Aliases cover GS Quant camelCase
// (Actual360, ActualActualISDA, …), Strata shorthand (ACT/365F, …) and
// common freehand abbreviations.
day_count_fraction_enum from_string(std::string_view str)
{
    // clang-format off
    struct entry { std::string_view name_; day_count_fraction_enum value_; };
    static constexpr entry table[] = {
        // ── FpML 5.x canonical (DayCountFraction enumeration) ──────────────
        { "ACT/360",            day_count_fraction_enum::ACT_360    },
        { "ACT/365.FIXED",      day_count_fraction_enum::ACT_365    },
        { "ACT/ACT.ISDA",       day_count_fraction_enum::ACT_ACT    },
        { "ACT/ACT.AFB",        day_count_fraction_enum::ACT_ACT_AFB },
        { "ACT/ACT.ICMA",       day_count_fraction_enum::ACT_ACT_ICMA       },
        { "ACT/ACT.ISMA",       day_count_fraction_enum::ACT_ACT_ICMA       },
        { "30/360",             day_count_fraction_enum::B_30_360   },
        { "30E/360",            day_count_fraction_enum::B_30E_360      },
        { "30E/360.ISDA",       day_count_fraction_enum::B_30E_360_ISDA },
        { "30E+/360",           day_count_fraction_enum::B_30G_360  },
        { "BUS/252",            day_count_fraction_enum::BUS_252    },
        { "ACT/365A",           day_count_fraction_enum::ACT_365_A  },
        // ACT/365L (FpML §4.16(i)): denominator 366 when end-date's year is a leap year.
        { "ACT/365L",           day_count_fraction_enum::ACT_365L   },
        { "1/1",                day_count_fraction_enum::B_1_1      },

        // ── GS Quant camelCase (DayCountFraction.*) ─────────────────────────
        { "Actual360",          day_count_fraction_enum::ACT_360    },
        { "Act360",             day_count_fraction_enum::ACT_360    },
        { "Actual365Fixed",     day_count_fraction_enum::ACT_365    },
        { "Act365f",            day_count_fraction_enum::ACT_365    },
        { "ActualActual",       day_count_fraction_enum::ACT_ACT    },
        { "ActualActualISDA",   day_count_fraction_enum::ACT_ACT    },
        { "ActActISDA",         day_count_fraction_enum::ACT_ACT    },
        { "ActualActualAFB",    day_count_fraction_enum::ACT_ACT_AFB },
        { "ActualActualICMA",   day_count_fraction_enum::ACT_ACT_ICMA       },
        { "ActActICMA",         day_count_fraction_enum::ACT_ACT_ICMA       },
        { "Thirty360",          day_count_fraction_enum::B_30_360   },
        { "ThirtyE360",         day_count_fraction_enum::B_30E_360  },
        { "ThirtyE360ISDA",     day_count_fraction_enum::B_30E_360_ISDA },
        { "ThirtyEPlus360",     day_count_fraction_enum::B_30G_360  },
        { "ThirtyU360",         day_count_fraction_enum::B_30U_360  },  // GS Quant: EOM variant
        { "Business252",        day_count_fraction_enum::BUS_252    },

        // ── Strata shorthand / common aliases ───────────────────────────────
        { "ACT/365F",           day_count_fraction_enum::ACT_365    },
        { "ACT/365",            day_count_fraction_enum::ACT_365    },
        { "ACT/ACT ISDA",       day_count_fraction_enum::ACT_ACT    },
        { "ACT/ACT",            day_count_fraction_enum::ACT_ACT    },
        { "ACT/ACT ICMA",       day_count_fraction_enum::ACT_ACT_ICMA       },
        { "ACT/ACT AFB",        day_count_fraction_enum::ACT_ACT_AFB },
        { "30/360 ISDA",        day_count_fraction_enum::B_30_360       },
        { "30E/360 ISDA",       day_count_fraction_enum::B_30E_360_ISDA },
        { "30/360 US",          day_count_fraction_enum::B_30_360_1 },
        { "30U/360",            day_count_fraction_enum::B_30U_360_NOEOM },  // no EOM
        { "30U/360 EOM",        day_count_fraction_enum::B_30U_360  },        // EOM variant
        { "NL/365",             day_count_fraction_enum::NL_365     },
        { "NL/360",             day_count_fraction_enum::NL_360     },
        { "ACT/364",            day_count_fraction_enum::ACT_364    },
        { "ACT/365.25",         day_count_fraction_enum::ACT_365_25 },
        { "1/2",                day_count_fraction_enum::B_1_2      },
        { "1/4",                day_count_fraction_enum::B_1_4      },

        // ── Strata mixed-case aliases ────────────────────────────────────────
        { "Act/360",            day_count_fraction_enum::ACT_360    },
        { "Act/365F",           day_count_fraction_enum::ACT_365    },
        { "Act/365 Fixed",      day_count_fraction_enum::ACT_365    },
        { "ACT/365 (Fixed)",    day_count_fraction_enum::ACT_365    },
        { "Act/Act ISDA",       day_count_fraction_enum::ACT_ACT    },
        { "Act/Act",            day_count_fraction_enum::ACT_ACT    },
        { "Act/Act Year",       day_count_fraction_enum::ACT_ACT_YEAR },

        { "ISMA30E/360",         day_count_fraction_enum::ISMA       },

        // ── Non-FpML fractions — stable custom names ─────────────────────────
        { "Fixed360",           day_count_fraction_enum::FIXED_360  },
        { "Actual29",           day_count_fraction_enum::ACT_29     },
        { "ACT/365.6",          day_count_fraction_enum::ACT_3656   },
        { "Actual3656",         day_count_fraction_enum::ACT_3656   },
        { "ACT/1230D",          day_count_fraction_enum::ACT_1230D  },
    };
    // clang-format on

    const auto found = std::find_if(
        std::begin(table), std::end(table), [str](const auto& e) { return e.name_ == str; });
    if (found != std::end(table))
    {
        return found->value_;
    }

    throw std::invalid_argument(
        "day_count_fraction_enum::from_string: unknown day count fraction '" + std::string(str) +
        "'");
}

std::string_view to_string(day_count_fraction_enum e)
{
    // clang-format off
    switch (e)
    {
    // FpML canonical names
    case day_count_fraction_enum::ACT_360:    return "ACT/360";
    case day_count_fraction_enum::ACT_365:    return "ACT/365.FIXED";
    case day_count_fraction_enum::ACT_ACT:    return "ACT/ACT.ISDA";
    case day_count_fraction_enum::ACT_ACT_AFB: return "ACT/ACT.AFB";
    case day_count_fraction_enum::ISMA:       return "ISMA30E/360";
    case day_count_fraction_enum::ACT_ACT_ICMA: return "ACT/ACT.ICMA";
    case day_count_fraction_enum::B_30_360:   return "30/360";
    case day_count_fraction_enum::B_30E_360:      return "30E/360";
    case day_count_fraction_enum::B_30E_360_ISDA: return "30E/360.ISDA";
    case day_count_fraction_enum::B_30G_360:  return "30E+/360";
    case day_count_fraction_enum::BUS_252:    return "BUS/252";
    case day_count_fraction_enum::ACT_365_A:  return "ACT/365A";
    case day_count_fraction_enum::B_1_1:      return "1/1";
    // Strata-sourced (no FpML equivalent)
    case day_count_fraction_enum::ACT_ACT_YEAR:   return "Act/Act Year";
    case day_count_fraction_enum::ACT_365L:        return "ACT/365L";
    case day_count_fraction_enum::B_30U_360:       return "30U/360 EOM";
    case day_count_fraction_enum::B_30U_360_NOEOM: return "30U/360";
    case day_count_fraction_enum::B_30_360_1: return "30/360 US";
    case day_count_fraction_enum::NL_365:     return "NL/365";
    case day_count_fraction_enum::NL_360:     return "NL/360";
    case day_count_fraction_enum::ACT_364:    return "ACT/364";
    case day_count_fraction_enum::ACT_365_25: return "ACT/365.25";
    case day_count_fraction_enum::B_1_2:      return "1/2";
    case day_count_fraction_enum::B_1_4:      return "1/4";
    // Non-FpML: stable custom names
    case day_count_fraction_enum::FIXED_360:  return "Fixed360";
    case day_count_fraction_enum::ACT_29:     return "Actual29";
    case day_count_fraction_enum::ACT_3656:   return "ACT/365.6";
    case day_count_fraction_enum::ACT_1230D:  return "ACT/1230D";
    case day_count_fraction_enum::INVALID:
        throw std::invalid_argument("day_count_fraction_enum::to_string: INVALID");
    }
    // clang-format on
    throw std::invalid_argument("day_count_fraction_enum::to_string: unrecognised value " +
                                std::to_string(static_cast<int>(e)));
}

}  // namespace datetime
