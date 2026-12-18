// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_MARKET_TENOR_H
#define DATETIME_TENOR_MARKET_TENOR_H

#include "tenor/futures_contract.h"
#include "tenor/imm_tenor.h"
#include "tenor/named_month.h"
#include "tenor/policy_meeting.h"
#include "tenor/settlement_tenor.h"
#include "tenor/tenor.h"
#include <cstddef>
#include <optional>
#include <type_traits>
#include <variant>

namespace datetime
{
// XsigmaBind needs module-level enums to preserve the existing binding names.
#ifndef __XSIGMA_WRAP__
class DATETIME_VISIBILITY DATETIME_EXPOSE market_tenor
{
public:
#endif
    enum class DATETIME_EXPOSE market_tenor_kind : int
    {
        DURATION,
        SETTLEMENT,
        IMM,
        FUTURE,
        NAMED_MONTH,
        POLICY_MEETING
    };

#ifndef __XSIGMA_WRAP__
    // Already inside the owning class in the native API.
#else
class DATETIME_VISIBILITY DATETIME_EXPOSE market_tenor
{
public:
#endif

    DATETIME_API explicit market_tenor(std::string_view text);
    static market_tenor from_string(std::string_view text) { return market_tenor(text); }
    DATETIME_API std::string to_string() const;
    market_tenor_kind        kind() const noexcept
    {
        return static_cast<market_tenor_kind>(value_.index());
    }
    /// Return a copy so that accessing a temporary parsed label is safe.
    template <class T> DATETIME_HIDE T get() const
    {
        const auto* value = std::get_if<T>(&value_);
        DATETIME_CHECK_VALUE(value != nullptr, "Unexpected market tenor kind");
        return *value;
    }
    DATETIME_API date settlement_start(const date& trade, const calendar& cal, int spot_lag) const;
    DATETIME_API date settlement_end(const date& trade, const calendar& cal, int spot_lag) const;
    DATETIME_API date spot_date(const date& trade, const calendar& cal, int spot_lag) const;
    DATETIME_API int  year() const;
    DATETIME_API int  month() const;
    /// Resolve a named month such as BOCT in the supplied year.
    DATETIME_API date month_boundary(int floating_year) const;
    DATETIME_API date meeting_date(
        const date& reference, int schedule_bank, const calendar_dates& decisions) const;
    DATETIME_HIDE std::optional<tenor> as_duration() const
    {
        if (const auto* duration = std::get_if<tenor>(&value_))
        {
            return *duration;
        }
        return std::nullopt;
    }
    bool operator==(const market_tenor&) const = default;
    /// Hash of the kind and stored fields; equal values hash equally.
    DATETIME_HIDE DATETIME_API std::size_t hash() const noexcept;

private:
    // kind() is the variant index: the static_asserts below keep the two in step.
    using value_type = std::
        variant<tenor, settlement_tenor, imm_tenor, futures_contract, named_month, policy_meeting>;
    template <market_tenor_kind K, class T>
    static constexpr bool holds_at =
        std::is_same_v<std::variant_alternative_t<static_cast<std::size_t>(K), value_type>, T>;
    static_assert(std::variant_size_v<value_type> ==
                  static_cast<std::size_t>(market_tenor_kind::POLICY_MEETING) + 1);
    static_assert(holds_at<market_tenor_kind::DURATION, tenor>);
    static_assert(holds_at<market_tenor_kind::SETTLEMENT, settlement_tenor>);
    static_assert(holds_at<market_tenor_kind::IMM, imm_tenor>);
    static_assert(holds_at<market_tenor_kind::FUTURE, futures_contract>);
    static_assert(holds_at<market_tenor_kind::NAMED_MONTH, named_month>);
    static_assert(holds_at<market_tenor_kind::POLICY_MEETING, policy_meeting>);

    static value_type parse(std::string_view text);
    value_type        value_;
};

#ifndef __XSIGMA_WRAP__
using market_tenor_kind = market_tenor::market_tenor_kind;
#endif
}  // namespace datetime

template <> struct std::hash<datetime::market_tenor>
{
    std::size_t operator()(const datetime::market_tenor& value) const noexcept
    {
        return value.hash();
    }
};
#endif
