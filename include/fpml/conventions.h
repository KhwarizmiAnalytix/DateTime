// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_FPML_CONVENTIONS_H
#define DATETIME_FPML_CONVENTIONS_H

#include "business_day_convention/business_day_convention_enum.h"
#include "common/datetime_export.h"
#include "common/datetime_macros.h"
#include "date.h"
#include "day_count_fraction/day_count_fraction_enum.h"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace datetime
{
class business_day_convention;
class calendar;
}  // namespace datetime

/// Conversions between FpML codes and DateTime conventions, in both directions.
///
/// Only exact FpML codes are accepted: no case folding, no Strata or GS Quant
/// aliases. Use `business_day_convention::from_string` or the day count
/// `from_string` for those. A convention with no FpML code throws
/// std::invalid_argument rather than being written as a near equivalent.
namespace datetime::fpml
{
/// FpML BusinessDayConventionEnum -> business_day_convention_enum.
/// `NotApplicable` throws: it means the adjustment is defined elsewhere.
DATETIME_NODISCARD DATETIME_FPML_API business_day_convention_enum business_day_convention_from_fpml(
    std::string_view code);

/// business_day_convention_enum -> FpML BusinessDayConventionEnum.
DATETIME_NODISCARD DATETIME_FPML_API std::string_view to_fpml(
    business_day_convention_enum convention);

/// FpML day-count-fraction coding scheme -> day_count_fraction_enum.
/// `ACT/ACT.ISMA` (the scheme's older name) reads as ACT_ACT_ICMA.
DATETIME_NODISCARD DATETIME_FPML_API day_count_fraction_enum day_count_fraction_from_fpml(
    std::string_view code);

/// day_count_fraction_enum -> FpML day-count-fraction code.
/// ACT_ACT_ICMA writes `ACT/ACT.ICMA`; ISMA (legacy 30E/360) writes `30E/360`.
DATETIME_NODISCARD DATETIME_FPML_API std::string_view to_fpml(day_count_fraction_enum fraction);

/// An FpML BusinessDayAdjustments section, such as <dateAdjustments>,
/// <calculationPeriodDatesAdjustments> or <paymentDatesAdjustments>.
struct business_day_adjustments
{
    /// FpML BusinessDayConventionEnum code, for example "MODFOLLOWING".
    std::string business_day_convention_;
    /// FpML business center codes, for example "GBLO". A date is a business
    /// day only when it is one in every center.
    std::vector<std::string> business_centers_;
    /// href of <businessCentersReference>, when the centers are defined
    /// elsewhere in the document. Resolve it into business_centers_ before
    /// conversion; at most one of the two may be set.
    std::string business_centers_reference_;
};

/// Reads one BusinessDayAdjustments element given as standalone XML, for example
/// `<dateAdjustments><businessDayConvention>MODFOLLOWING</businessDayConvention>
/// <businessCenters><businessCenter>GBLO</businessCenter></businessCenters>
/// </dateAdjustments>`. The element name is not checked. Elements must be in
/// the FpML 5 confirmation namespace or in no namespace. Unknown, repeated or
/// empty fields throw std::invalid_argument.
DATETIME_NODISCARD DATETIME_FPML_API business_day_adjustments read_business_day_adjustments(
    std::string_view xml);

/// Converts a BusinessDayAdjustments section into the business day convention it
/// describes, using @p calendars to map each business center code to its holiday
/// calendar. Several centers combine as a calendar_sequence.
///
/// Throws std::invalid_argument when the convention code is not FpML, a center
/// has no calendar, an adjusting convention has no centers, or
/// business_centers_reference_ is still unresolved.
DATETIME_NODISCARD DATETIME_FPML_API ptr_const<business_day_convention> to_business_day_convention(
    const business_day_adjustments&                   adjustments,
    const std::map<std::string, ptr_const<calendar>>& calendars);

/// An FpML Offset section and the types built on it: DateOffset, RelativeDateOffset,
/// AdjustedRelativeDateOffset and FxFixingDate. Examples are <fixingDates>,
/// <initialFixingDate>, <paymentDaysOffset> and <varyingNotionalFixingDates>.
struct date_offset
{
    /// periodMultiplier; negative moves back.
    int period_multiplier_ = 0;
    /// period: D, W, M or Y.
    std::string period_;
    /// dayType: Business or Calendar, present exactly for a nonzero D offset.
    std::string day_type_;
    /// The businessDayConvention and businessCenters of the offset. A plain
    /// Offset such as <paymentDaysOffset> has no convention. Fill
    /// business_centers_ from its sibling adjustments when it counts business days.
    business_day_adjustments adjustments_;
    /// relativeDateAdjustments of an AdjustedRelativeDateOffset, applied last.
    std::optional<business_day_adjustments> relative_date_adjustments_;
    /// href of dateRelativeTo, the date the offset starts from. Conversion does
    /// not use it: the result applies to whatever date it is given.
    std::string date_relative_to_;
};

/// An FpML AdjustableDate section, for example <effectiveDate> or <terminationDate>.
struct adjustable_date
{
    date                     unadjusted_date_;
    business_day_adjustments date_adjustments_;
    /// href of dateAdjustmentsReference, when the adjustments are defined
    /// elsewhere in the document. Resolve it into date_adjustments_ before
    /// conversion; at most one of the two may be set.
    std::string date_adjustments_reference_;
};

/// Reads one Offset-based section given as standalone XML, with the same
/// namespace and strictness rules as read_business_day_adjustments.
/// RelativeDates fields (periodSkip, scheduleBounds) are rejected. adjustedDate
/// is a cached result and is ignored.
DATETIME_NODISCARD DATETIME_FPML_API date_offset read_date_offset(std::string_view xml);

/// Reads one AdjustableDate section given as standalone XML. adjustedDate is a
/// cached result and is ignored.
DATETIME_NODISCARD DATETIME_FPML_API adjustable_date read_adjustable_date(std::string_view xml);

/// Converts an Offset-based section into one business day convention. It applies
/// the shift first, then businessDayConvention on the businessCenters, then
/// relativeDateAdjustments. Business-day shifts count on the business centers
/// and need businessDayConvention NONE or none at all. Throws
/// std::invalid_argument when FpML forbids the section or a calendar is missing.
DATETIME_NODISCARD DATETIME_FPML_API ptr_const<business_day_convention> to_business_day_convention(
    const date_offset& offset, const std::map<std::string, ptr_const<calendar>>& calendars);

/// The business day convention of an AdjustableDate: its dateAdjustments.
DATETIME_NODISCARD DATETIME_FPML_API ptr_const<business_day_convention> to_business_day_convention(
    const adjustable_date& value, const std::map<std::string, ptr_const<calendar>>& calendars);

/// The AdjustableDate's unadjustedDate after its dateAdjustments.
DATETIME_NODISCARD DATETIME_FPML_API date to_adjusted_date(
    const adjustable_date& value, const std::map<std::string, ptr_const<calendar>>& calendars);
}  // namespace datetime::fpml

#endif  // DATETIME_FPML_CONVENTIONS_H
