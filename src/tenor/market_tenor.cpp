// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "tenor/market_tenor.h"
#include "policy_banks.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <limits>

namespace datetime
{
namespace
{
using namespace std::string_view_literals;
constexpr std::array months      = {"JAN"sv,
         "FEB"sv,
         "MAR"sv,
         "APR"sv,
         "MAY"sv,
         "JUN"sv,
         "JUL"sv,
         "AUG"sv,
         "SEP"sv,
         "OCT"sv,
         "NOV"sv,
         "DEC"sv};
constexpr auto       codes       = "FGHJKMNQUVXZ"sv;
constexpr std::array settlements = {"ON"sv, "TN"sv, "SN"sv, "SPOT"sv};
using tenor_detail::banks;

int number(std::string_view text)
{
    if (text.starts_with('+'))
    {
        text.remove_prefix(1);
        DATETIME_CHECK_VALUE(!text.starts_with('-'), "Invalid market tenor sign");
    }
    int         value    = 0;
    const char* first    = text.data();
    const char* end      = first + text.size();
    const auto [ptr, ec] = std::from_chars(first, end, value);
    DATETIME_CHECK_VALUE(ec == std::errc{} && ptr == end, "Invalid market tenor number '{}'", text);
    return value;
}

/// A signed integer followed by one duration unit, such as "3M", "-2y" or "+10D". These are
/// the most common labels and cannot be any other kind, so they skip the other checks.
bool is_plain_duration(std::string_view text)
{
    if (!text.empty() && (text.front() == '+' || text.front() == '-'))
    {
        text.remove_prefix(1);
    }
    if (text.size() < 2 ||
        text.substr(0, text.size() - 1).find_first_not_of("0123456789") != std::string_view::npos)
    {
        return false;
    }
    switch (text.back())
    {
    case 'D':
    case 'd':
    case 'B':
    case 'b':
    case 'W':
    case 'w':
    case 'M':
    case 'm':
    case 'Y':
    case 'y':
        return true;
    default:
        return false;
    }
}

int month_number(std::string_view name)
{
    const auto pos = std::find(months.begin(), months.end(), name);
    DATETIME_CHECK_VALUE(pos != months.end(), "Invalid market month '{}'", name);
    return static_cast<int>(pos - months.begin()) + 1;
}
}  // namespace

market_tenor::market_tenor(std::string_view text) : value_(parse(text)) {}

market_tenor::value_type market_tenor::parse(std::string_view text)
{
    if (is_plain_duration(text))
    {
        return tenor::from_string(text);
    }
    std::string upper(text);
    std::transform(upper.begin(),
        upper.end(),
        upper.begin(),
        [](char c) { return c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c; });
    std::string_view token(upper);
    for (std::size_t i = 0; i < settlements.size(); ++i)
    {
        if (token == settlements[i] ||
            (i < 3 && token.size() == 3 && token.front() == settlements[i].front() &&
                token.substr(1) == "/N"))
        {
            return settlement_tenor{static_cast<settlement_code>(i)};
        }
    }
    if (token.ends_with("IM"))
    {
        return imm_tenor{number(token.substr(0, token.size() - 2))};
    }

    const auto suffix = token.find_first_not_of("+-0123456789");
    if (suffix != std::string_view::npos && suffix > 0)
    {
        const auto name    = token.substr(suffix);
        const auto bank    = std::find(banks.begin(), banks.end(), name);
        const bool indexed = name.starts_with("CB[") && name.ends_with(']');
        if (indexed || bank != banks.end())
        {
            DATETIME_CHECK_VALUE(
                !indexed || name.substr(3, name.size() - 4).find_first_not_of("0123456789") ==
                                std::string_view::npos,
                "Invalid bank identifier");
            const auto id    = indexed ? number(name.substr(3, name.size() - 4))
                                       : static_cast<int>(bank - banks.begin()) + 1;
            const auto count = number(token.substr(0, suffix));
            DATETIME_CHECK_VALUE(id >= 1 && id <= static_cast<int>(banks.size()) && count != 0,
                "Invalid meeting '{}'",
                text);
            return policy_meeting{id, count};
        }
    }

    if ((token.size() == 4 || token.size() == 6) && (token.front() == 'B' || token.front() == 'E'))
    {
        const auto                       m = month_number(token.substr(1, 3));
        std::optional<std::chrono::year> year;
        if (token.size() == 6)
        {
            DATETIME_CHECK_VALUE(
                token.substr(4).find_first_not_of("0123456789") == std::string_view::npos,
                "Invalid named month '{}'",
                text);
            year = std::chrono::year(2000 + number(token.substr(4)));
        }
        return named_month{std::chrono::month(static_cast<unsigned>(m)),
            token.front() == 'B' ? month_qualifier::BEGINNING : month_qualifier::END,
            year};
    }
    if ((token.size() == 3 || token.size() == 5) && token.front() >= 'A' && token.front() <= 'Z' &&
        token.substr(token.size() - 2).find_first_not_of("0123456789") == std::string_view::npos)
    {
        const auto code = codes.find(token.front());
        DATETIME_CHECK_VALUE(token.size() == 5 || code != std::string_view::npos,
            "Invalid futures month '{}'",
            text);
        const int month =
            token.size() == 3 ? static_cast<int>(code) + 1 : month_number(token.substr(0, 3));
        return futures_contract(2000 + number(token.substr(token.size() - 2)), month);
    }
    const auto duration = tenor::from_string(text);
    DATETIME_CHECK_VALUE(!duration.empty(), "Empty market tenor");
    return duration;
}

date market_tenor::settlement_start(const date& trade, const calendar& cal, int spot_lag) const
{
    return get<settlement_tenor>().interval(trade, cal, spot_lag).start_date_;
}

date market_tenor::settlement_end(const date& trade, const calendar& cal, int spot_lag) const
{
    return get<settlement_tenor>().interval(trade, cal, spot_lag).end_date_;
}

date market_tenor::spot_date(const date& trade, const calendar& cal, int spot_lag) const
{
    return get<settlement_tenor>().spot_date(trade, cal, spot_lag);
}

int market_tenor::year() const
{
    return get<futures_contract>().year();
}

int market_tenor::month() const
{
    return get<futures_contract>().month();
}

date market_tenor::month_boundary(int floating_year) const
{
    return get<named_month>().boundary(floating_year);
}

date market_tenor::meeting_date(
    const date& reference, int schedule_bank, const calendar_dates& decisions) const
{
    return get<policy_meeting>().resolve(reference, schedule_bank, decisions);
}

std::size_t market_tenor::hash() const noexcept
{
    std::size_t seed = value_.index();
    switch (kind())
    {
    case market_tenor_kind::DURATION:
        hash_combine(seed, *std::get_if<tenor>(&value_));
        break;
    case market_tenor_kind::SETTLEMENT:
        hash_combine(seed, static_cast<int>(std::get_if<settlement_tenor>(&value_)->code_));
        break;
    case market_tenor_kind::IMM:
        hash_combine(seed, std::get_if<imm_tenor>(&value_)->months_);
        break;
    case market_tenor_kind::FUTURE:
    {
        const auto* f = std::get_if<futures_contract>(&value_);
        hash_combine(seed, f->year() * 12 + f->month());
        break;
    }
    case market_tenor_kind::NAMED_MONTH:
    {
        const auto* m = std::get_if<named_month>(&value_);
        hash_combine(seed, static_cast<unsigned>(m->month_));
        hash_combine(seed, static_cast<int>(m->qualifier_));
        // No valid std::chrono::year is INT_MIN, so a floating label cannot collide.
        hash_combine(
            seed, m->year_ ? static_cast<int>(*m->year_) : std::numeric_limits<int>::min());
        break;
    }
    case market_tenor_kind::POLICY_MEETING:
    {
        const auto* p = std::get_if<policy_meeting>(&value_);
        hash_combine(seed, p->bank_);
        hash_combine(seed, p->count_);
        break;
    }
    }
    return seed;
}

std::string market_tenor::to_string() const
{
    switch (kind())
    {
    case market_tenor_kind::DURATION:
        return get<tenor>().to_string();
    case market_tenor_kind::SETTLEMENT:
        return std::string(settlements[static_cast<std::size_t>(get<settlement_tenor>().code_)]);
    case market_tenor_kind::IMM:
        return std::to_string(get<imm_tenor>().months_) + "IM";
    case market_tenor_kind::FUTURE:
    {
        const auto f = get<futures_contract>();
        return std::string(1, codes[static_cast<std::size_t>(f.month() - 1)]) +
               std::to_string(f.year()).substr(2);
    }
    case market_tenor_kind::NAMED_MONTH:
    {
        const auto  m   = get<named_month>();
        std::string out = m.qualifier_ == month_qualifier::BEGINNING ? "B" : "E";
        out += months[static_cast<unsigned>(m.month_) - 1];
        if (m.year_)
        {
            out += std::to_string(static_cast<int>(*m.year_)).substr(2);
        }
        return out;
    }
    case market_tenor_kind::POLICY_MEETING:
    {
        const auto p = get<policy_meeting>();
        return std::to_string(p.count_) + std::string(banks[static_cast<std::size_t>(p.bank_ - 1)]);
    }
    }
    DATETIME_THROW_LOGIC("Unknown market tenor kind");
}
}  // namespace datetime
