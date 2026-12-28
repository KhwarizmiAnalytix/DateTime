// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_FPML_DOCUMENT_H
#define DATETIME_FPML_DOCUMENT_H

#include "calendar/calendar.h"
#include "common/datetime_export.h"
#include "day_count_fraction/day_count_fraction.h"
#include "schedule/calculation_period_convention.h"
#include "schedule/fx_reset_convention.h"
#include "schedule/payment_convention.h"
#include "schedule/principal_exchange_convention.h"
#include "schedule/reset_convention.h"
#include "schedule/schedule_dates.h"

#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace datetime::fpml
{
enum class validation_layer : int
{
    XML,
    SCHEMA,
    REFERENCES,
    BUSINESS_RULES,
    CODING_SCHEMES,
    SCHEDULE_MAPPING
};

struct diagnostic
{
    validation_layer layer_ = validation_layer::XML;
    std::string      rule_id_;
    std::string      location_;
    std::string      message_;
    long             line_ = 0;
};

/// Completeness and validity are separate. A successful XSD check does not
/// certify business rules or external coding schemes.
struct validation_report
{
    bool                     schema_valid_            = false;
    bool                     business_rules_complete_ = false;
    bool                     coding_schemes_complete_ = false;
    std::vector<std::string> evaluated_rule_ids_;
    std::vector<diagnostic>  diagnostics_;
    std::vector<diagnostic>  incomplete_checks_;

    bool fully_valid() const noexcept
    {
        return schema_valid_ && business_rules_complete_ && coding_schemes_complete_ &&
               diagnostics_.empty() && incomplete_checks_.empty();
    }
};

struct read_options
{
    /// Explicit market holiday calendars; unknown centers are rejected.
    std::map<std::string, ptr_const<calendar>> calendars_;
    std::size_t                                max_xml_bytes_ = std::size_t{16} * 1024 * 1024;
    std::size_t                                max_nodes_     = 250000;
    std::size_t                                max_periods_   = 100000;
    /// Return true/false for a checked code, nullopt when the scheme is unknown.
    /// The caller owns scheme provenance/versioning and concurrent-call safety.
    std::function<std::optional<bool>(std::string_view, std::string_view)> coding_scheme_validator_;
};

/// The resolved terms of one swapStream: what schedule's constructor takes, plus the stream's
/// identity. An absent convention is a part the stream does not have.
struct swap_leg
{
    std::string                                  id_;
    std::string                                  currency_;
    calculation_period_convention                calculation_period_convention_;
    schedule_dates                               schedule_dates_;
    ptr_const<day_count_fraction>                day_count_fraction_;
    std::optional<payment_convention>            payment_convention_;
    std::optional<reset_convention>              reset_convention_;
    std::optional<fx_reset_convention>           fx_reset_convention_;
    std::optional<principal_exchange_convention> principal_exchange_convention_;
    /// The stream states its first notional, so it needs no FX observation.
    bool initial_notional_known_ = false;
    bool compounding_            = false;
    /// read_options::max_periods_, for the schedule built from this leg.
    std::size_t max_periods_ = 100000;
};

/// Immutable, namespace-aware FpML 5.13 Confirmation document. External XML
/// resources and DTDs are prohibited. Schema locations in input are not used.
/// Parsing errors throw invalid_argument; validation failures are diagnostics.
class document
{
public:
    DATETIME_API explicit document(std::string_view xml, read_options options = {});
    DATETIME_API ~document();
    document(const document&)                = default;
    document(document&&) noexcept            = default;
    document& operator=(const document&)     = default;
    document& operator=(document&&) noexcept = default;

    DATETIME_API validation_report validate() const;
    /// Requires valid XSD and implemented business rules. Unsupported date terms
    /// throw instead of silently dropping them. Inspect validate().fully_valid()
    /// separately when complete FpML certification is required.
    DATETIME_API std::vector<swap_leg> read_swap_legs() const;

private:
    struct impl;
    std::shared_ptr<const impl> impl_;
};
}  // namespace datetime::fpml

#endif  // DATETIME_FPML_DOCUMENT_H
