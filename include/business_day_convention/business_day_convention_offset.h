// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_OFFSET_H
#define DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_OFFSET_H

#include "business_day_convention/business_day_convention.h"
#include "tenor/tenor.h"

namespace datetime
{

/// Moves a date by a tenor: BUSINESS_DAY on the holiday calendar; D, W, M or Y by plain date
/// arithmetic, which does not read the calendar. The amount may be negative; zero is a no-op.
/// It does not move the result to a business day; compose it with an adjustment for that:
/// business_day_convention_sequence::compose(offset, adjustment).
/// String forms, business days only: "NB,CAL", "NBD,CAL", or "ND,CAL" (e.g. "2B,USNY",
/// "2BD,USNY", "2D,USNY"). "2D,USNY" is two business days, unlike tenor("2D").
class DATETIME_VISIBILITY business_day_convention_offset final : public business_day_convention
{
public:
    /// @throws std::invalid_argument for an empty tenor, or a BUSINESS_DAY tenor without a
    /// calendar.
    DATETIME_API explicit business_day_convention_offset(
        tenor amount, ptr_const<calendar> holidays = nullptr);
    DATETIME_API ~business_day_convention_offset() override;

    DATETIME_API date adjust(const date& base_date) const override;

    const tenor& amount() const noexcept { return amount_; }

private:
    void validate() const;
    void initialize() { validate(); }

    tenor amount_;
};

}  // namespace datetime
#endif  // DATETIME_BUSINESS_DAY_CONVENTION_BUSINESS_DAY_CONVENTION_OFFSET_H
