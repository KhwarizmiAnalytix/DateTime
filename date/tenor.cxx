#include "date/tenor.h"

#include <algorithm>  // For std::transform
#include <array>
#include <cstdlib>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

#include "common/constants.h"
#include "common/pointer.h"
#include "date/datetime.h"
#include "date/datetime_helper.h"
#include "util/exception.h"

using namespace quarisma::time;

namespace std
{
template <>
struct hash<std::pair<int, quarisma::tenor_unit>>
{
    std::size_t operator()(const std::pair<int, quarisma::tenor_unit>& p) const
    {
        // Combine the hash of both members (int and tenor_unit)
        // XOR is a simple way to combine hashes, though not perfect
        return std::hash<int>()(p.first) ^ std::hash<int>()(static_cast<int>(p.second));
    }
};
}  // namespace std

namespace quarisma
{
static constexpr std::array<char, 5> UNIT_CHARS = {'D', 'B', 'W', 'M', 'Y'};

static const std::unordered_map<frequency_type, std::pair<tenor_unit, int>> FREQUENCY_TO_TENOR = {
    {frequency_type::ANNUAL, {tenor_unit::YEAR, 1}},
    {frequency_type::SEMI_ANNUAL, {tenor_unit::MONTH, 6}},
    {frequency_type::FOURMONTHLY, {tenor_unit::MONTH, 4}},
    {frequency_type::QUARTERLY, {tenor_unit::MONTH, 3}},
    {frequency_type::BIMONTHLY, {tenor_unit::MONTH, 2}},
    {frequency_type::MONTHLY, {tenor_unit::MONTH, 1}},
    {frequency_type::FOURWEEKLY, {tenor_unit::WEEK, 4}},
    {frequency_type::BIWEEKLY, {tenor_unit::WEEK, 2}},
    {frequency_type::WEEKLY, {tenor_unit::WEEK, 1}},
    {frequency_type::DAILY, {tenor_unit::DAY, 1}},
};

static const std::unordered_map<std::pair<int, tenor_unit>, std::string> SPECIAL_CASES = {
    {{2, tenor_unit::MONTH}, "BIMONTHLY"},
    {{2, tenor_unit::WEEK}, "BIWEEKLY"},
    {{3, tenor_unit::MONTH}, "QUARTERLY"},
    {{4, tenor_unit::MONTH}, "FOURMONTHLY"},
    {{4, tenor_unit::WEEK}, "FOURWEEKLY"},
    {{6, tenor_unit::MONTH}, "SEMI_ANNUAL"},
};

static const std::unordered_map<std::string_view, std::pair<tenor_unit, int>> KNOWN_TENORS = {
    {"annual", {tenor_unit::YEAR, 1}},
    {"semi_annual", {tenor_unit::MONTH, 6}},
    {"every_fourth_month", {tenor_unit::MONTH, 4}},
    {"quarterly", {tenor_unit::MONTH, 3}},
    {"bimonthly", {tenor_unit::MONTH, 2}},
    {"monthly", {tenor_unit::MONTH, 1}},
    {"fourweekly", {tenor_unit::WEEK, 4}},
    {"biweekly", {tenor_unit::WEEK, 2}},
    {"weekly", {tenor_unit::WEEK, 1}},
    {"daily", {tenor_unit::DAY, 1}},
    {"1B", {tenor_unit::BUSINESS_DAY, 1}},
    {"1b", {tenor_unit::BUSINESS_DAY, 1}},
    {"2B", {tenor_unit::BUSINESS_DAY, 2}},
    {"2b", {tenor_unit::BUSINESS_DAY, 2}},
    {"ANNUAL", {tenor_unit::YEAR, 1}},
    {"SEMI_ANNUAL", {tenor_unit::MONTH, 6}},
    {"EVERY_FOURTH_MONTH", {tenor_unit::MONTH, 4}},
    {"QUARTERLY", {tenor_unit::MONTH, 3}},
    {"BIMONTHLY", {tenor_unit::MONTH, 2}},
    {"MONTHLY", {tenor_unit::MONTH, 1}},
    {"FOURWEEKLY", {tenor_unit::WEEK, 4}},
    {"BIWEEKLY", {tenor_unit::WEEK, 2}},
    {"WEEKLY", {tenor_unit::WEEK, 1}},
    {"DAILY", {tenor_unit::DAY, 1}},
};

// Implementation of member functions

//-----------------------------------------------------------------------------
tenor::tenor(int n, frequency_type freq) : n_(n)
{
    auto it = FREQUENCY_TO_TENOR.find(freq);
    if (it != FREQUENCY_TO_TENOR.end())
    {
        unit_ = (tenor_unit)it->second.first;
        n_ *= it->second.second;
    }
    else
    {
        unit_ = tenor_unit::INVALID;
        n_    = 0;
    }
}

//-----------------------------------------------------------------------------
tenor::tenor(std::string_view t)
{
    initialize(t);
}

//-----------------------------------------------------------------------------
tenor& tenor::operator=(std::string_view t)
{
    initialize(t);
    return *this;
}

//-----------------------------------------------------------------------------
std::optional<int> tenor::months() const
{
    switch (unit_)
    {
    case tenor_unit::MONTH:
        return n_;
    case tenor_unit::YEAR:
        return n_ * MONTHS_PER_YEAR;
    case tenor_unit::DAY:
    case tenor_unit::WEEK:
    case tenor_unit::BUSINESS_DAY:
    default:
        return std::nullopt;
    }
}

//-----------------------------------------------------------------------------
std::optional<int> tenor::days(bool strict) const
{
    switch (unit_)
    {
    case tenor_unit::DAY:
        return n_;
    case tenor_unit::WEEK:
        return DAYS_PER_WEEK * n_;
    }

    if (strict)
    {
        return std::nullopt;
    }

    switch (unit_)
    {
    case tenor_unit::BUSINESS_DAY:
        return (n_ * 7) / 5;
    case tenor_unit::MONTH:
    {
        auto m = months();
        return m.has_value() ? std::optional<int>(*m * 30) : std::nullopt;
    }
    case tenor_unit::YEAR:
        return n_ * 365;
    }
    return std::nullopt;
}

//-----------------------------------------------------------------------------
std::string tenor::to_string() const
{
    if (unit_ == tenor_unit::INVALID)
    {
        return "INVALID";
    }

    auto it = SPECIAL_CASES.find({n_, unit_});
    if (it != SPECIAL_CASES.end())
    {
        return it->second;
    }

    return std::to_string(n_) + UNIT_CHARS[static_cast<int>(unit_)];
}

//-----------------------------------------------------------------------------
void tenor::initialize(std::string_view t)
{
    if (t.empty())
    {
        unit_ = tenor_unit::INVALID;
        n_    = 0;
        return;
    }

    auto it = KNOWN_TENORS.find(t);
    if (it != KNOWN_TENORS.end())
    {
        unit_ = it->second.first;
        n_    = it->second.second;
        return;
    }

    char unit = t.back();
    t.remove_suffix(1);

    try
    {
        n_ = std::stoi(std::string(t));
    }
    catch (...)
    {
        unit_ = tenor_unit::INVALID;
        n_    = 0;
        return;
    }

    switch (unit)
    {
    case 'd':
    case 'D':
        unit_ = tenor_unit::DAY;
        break;
    case 'b':
    case 'B':
        unit_ = tenor_unit::BUSINESS_DAY;
        break;
    case 'w':
    case 'W':
        unit_ = tenor_unit::WEEK;
        break;
    case 'm':
    case 'M':
        unit_ = tenor_unit::MONTH;
        break;
    case 'y':
    case 'Y':
        unit_ = tenor_unit::YEAR;
        break;
    default:
        unit_ = tenor_unit::INVALID;
        n_    = 0;
    }
}
}  // namespace quarisma
