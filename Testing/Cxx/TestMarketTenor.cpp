// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention.h"
#include "business_day_convention/business_day_convention_from_convention.h"
#include "calendar/calendar_dates.h"
#include "calendar/calendar_single.h"
#include "tenor/market_tenor.h"
#include <gtest/gtest.h>
#include <type_traits>
#include <unordered_set>
#include <utility>

using namespace datetime;

static_assert(std::is_same_v<tenor::tenor_unit_enum, tenor_unit_enum>);
static_assert(std::is_same_v<market_tenor::market_tenor_kind_enum, market_tenor_kind_enum>);
static_assert(std::is_same_v<settlement_tenor::settlement_code_enum, settlement_code_enum>);
static_assert(std::is_same_v<named_month::month_qualifier_enum, month_qualifier_enum>);

TEST(MarketTenor, ImmOffsets)
{
    EXPECT_EQ(market_tenor("+1IM").to_string(), "1IM");
    EXPECT_EQ(market_tenor("-0im").to_string(), "0IM");
    EXPECT_EQ(
        business_day_convention::from_string("IMM")->roll(date(2027, 1, 31), market_tenor("1IM")),
        date(2027, 2, 17));
    EXPECT_EQ(business_day_convention::from_string("IMMCDS")->roll(
                  date(2027, 1, 31), market_tenor("2IM")),
        date(2027, 6, 20));
    for (const int n : {-14, -2, -1, 0, 1, 2, 12})
    {
        for (const date d : {date(2027, 1, 19), date(2027, 1, 31), date(2024, 2, 29)})
        {
            const auto im = std::to_string(n) + "IM";
            const auto m  = std::to_string(n) + "M";
            EXPECT_EQ(d + market_tenor(im).get<imm_tenor>().months(), d + tenor(m))
                << d.to_string() << ' ' << im;
            EXPECT_EQ(d - market_tenor(im).get<imm_tenor>().months(), d - tenor(m))
                << d.to_string() << ' ' << im;
        }
    }
    EXPECT_EQ(date(2027, 1, 31) + market_tenor("1IM").get<imm_tenor>().months(), date(2027, 2, 28));
    EXPECT_EQ(date(2027, 1, 20) + market_tenor("0IM").get<imm_tenor>().months(), date(2027, 1, 20));
    EXPECT_THROW((void)(date(32767, 12, 31) + market_tenor("1IM").get<imm_tenor>().months()),
        std::invalid_argument);
    EXPECT_THROW((void)(date(2027, 1, 1) + market_tenor("2147483647IM").get<imm_tenor>().months()),
        std::invalid_argument);
    EXPECT_THROW((void)(date(-32767, 1, 1) + market_tenor("-1IM").get<imm_tenor>().months()),
        std::invalid_argument);
    EXPECT_THROW((void)(date(2027, 1, 1) + market_tenor("-2147483648IM").get<imm_tenor>().months()),
        std::invalid_argument);
    EXPECT_THROW(
        (void)(-market_tenor("-2147483648IM").get<imm_tenor>().months()), std::invalid_argument);
}

TEST(MarketTenor, RejectMalformedMarketLabels)
{
    for (const auto* text : {"IM",
             "+-1IM",
             "--1IM",
             "-2147483649IM",
             "1.5IM",
             "2147483648IM",
             "1IMM",
             "H7",
             "H2027",
             "H-1",
             "A27",
             "H2X",
             "S/P",
             "ON ",
             "SPOT1"})
    {
        EXPECT_THROW((void)market_tenor::from_string(text), std::invalid_argument) << text;
    }
    for (const auto* text : {"",
             "INVALID",
             "OCT",
             "DEC",
             "BOCT2",
             "EOCT2027",
             "BEOCT27",
             "BOCT+2",
             "0ECB",
             "1CB[11]",
             "1ABC",
             "2147483648ECB"})
    {
        EXPECT_THROW((void)market_tenor::from_string(text), std::invalid_argument) << text;
    }
}

TEST(MarketTenor, ContractAliases)
{
    constexpr std::string_view codes = "FGHJKMNQUVXZ";
    constexpr std::string_view names = "JANFEBMARAPRMAYJUNJULAUGSEPOCTNOVDEC";
    for (std::size_t i = 0; i < 12; ++i)
    {
        const market_tenor a(std::string(1, codes[i]) + "27");
        const market_tenor b(std::string(names.substr(i * 3, 3)) + "27");
        EXPECT_EQ(a, b);
        EXPECT_EQ(a.get<futures_contract>(), futures_contract(2027, static_cast<int>(i) + 1));
        EXPECT_EQ(std::hash<market_tenor>{}(a), std::hash<market_tenor>{}(b));
        EXPECT_FALSE(a.as_duration());
    }
    EXPECT_EQ(market_tenor("dec27").year(), 2027);
    EXPECT_EQ(market_tenor("dec27").month(), 12);
    EXPECT_EQ(market_tenor("dec27").to_string(), "Z27");
    EXPECT_EQ(market_tenor("F00").get<futures_contract>().year(), 2000);
    EXPECT_EQ(market_tenor("Z99").get<futures_contract>().year(), 2099);
    EXPECT_NE(market_tenor("M27"), market_tenor("27M"));
    EXPECT_EQ(market_tenor("27M").as_duration(), tenor("27M"));
    EXPECT_THROW((void)futures_contract(2027, 13), std::invalid_argument);
}

TEST(MarketTenor, NamedMonths)
{
    static_assert(static_cast<int>(month_qualifier_enum::BEGINNING) == 1);
    for (const auto* label : {"BOCT", "EOCT"})
    {
        EXPECT_EQ(market_tenor(label).to_string(), label);
    }
    EXPECT_EQ(market_tenor("bmay").get<named_month>().boundary(2027), date(2027, 5, 1));
    EXPECT_EQ(market_tenor("efeb").get<named_month>().boundary(2028), date(2028, 2, 29));
    EXPECT_THROW((void)market_tenor("BOCT").month_boundary(0), std::invalid_argument);
    EXPECT_THROW((void)market_tenor("EOCT").month_boundary(32768), std::invalid_argument);
    for (const auto* label : {"BOCT27", "EOCT27", "efeb28"})
    {
        EXPECT_THROW((void)market_tenor::from_string(label), std::invalid_argument) << label;
    }
}

TEST(MarketTenor, PolicyDecisions)
{
    const calendar_dates dates({date(2027, 2, 4), date(2027, 3, 18), date(2027, 4, 29)});
    const auto           next = market_tenor("1ECB").get<policy_meeting>();
    EXPECT_EQ(market_tenor("2ECB").meeting_date(date(2027, 1, 1), 2, dates), date(2027, 3, 18));
    EXPECT_THROW((void)dates.nth_event(date(2027, 2, 4), -1), std::out_of_range);
    EXPECT_THROW((void)dates.nth_event(date(2027, 2, 4), 0), std::invalid_argument);
    EXPECT_EQ(market_tenor("3ecb"), market_tenor("3CB[2]"));
    EXPECT_EQ(next.resolve(date(2027, 2, 4), 2, dates), date(2027, 3, 18));
    EXPECT_EQ(next.resolve(date(2027, 1, 1), 2, dates), date(2027, 2, 4));
    EXPECT_EQ(policy_meeting({2, -1}).resolve(date(2027, 3, 18), 2, dates), date(2027, 2, 4));
    EXPECT_THROW((void)next.resolve(date(2027, 4, 29), 2, dates), std::out_of_range);
    EXPECT_THROW((void)next.resolve(date(2027, 1, 1), 1, dates), std::invalid_argument);
}

TEST(MarketTenor, Settlement)
{
    const calendar_single cal(weekend_enum::SATURDAY_SUNDAY);
    const date            friday(2027, 1, 8);
    for (const auto* key : {"ON", "TN", "SN"})
    {
        const market_tenor value(key);
        EXPECT_EQ(value, market_tenor(std::string(1, key[0]) + "/N"));
        const auto interval = value.get<settlement_tenor>().interval(friday, cal, 2);
        const int  start    = key[0] == 'O' ? 8 : key[0] == 'T' ? 11 : 12;
        EXPECT_EQ(interval.start_date_, date(2027, 1, start));
        EXPECT_EQ(interval.end_date_, date(2027, 1, start == 8 ? 11 : start + 1));
    }
    const calendar_single holiday(weekend_enum::SATURDAY_SUNDAY, {date(2027, 1, 11)});
    const market_tenor    sn("s/n");
    EXPECT_EQ(sn.settlement_start(friday, holiday, 2), date(2027, 1, 13));
    EXPECT_EQ(sn.settlement_end(friday, holiday, 2), date(2027, 1, 14));
    EXPECT_THROW((void)sn.spot_date(friday, holiday, 2), std::invalid_argument);
    EXPECT_THROW((void)sn.year(), std::invalid_argument);
    const auto spot = market_tenor("Spot").get<settlement_tenor>();
    EXPECT_EQ(spot.spot_date(friday, cal, 1), date(2027, 1, 11));
    EXPECT_THROW((void)spot.interval(friday, cal, 2), std::invalid_argument);
}

TEST(MarketTenor, ImmOffsetsRequireAnImmConvention)
{
    const date d(2027, 1, 31);
    for (const auto* name : {"NONE", "EOM", "(15)", "IMM&NONE"})
    {
        const auto rule = business_day_convention::from_string(name);
        for (const auto* offset : {"-1IM", "0IM", "1IM"})
        {
            EXPECT_THROW((void)rule->roll(d, market_tenor(offset)), std::invalid_argument)
                << name << ' ' << offset;
        }
    }
    const auto imm = business_day_convention::from_string("IMM");
    EXPECT_THROW((void)imm->roll(date(), market_tenor("1IM")), std::invalid_argument);
    EXPECT_EQ(market_tenor("2im").get<imm_tenor>(), imm_tenor{2});
}

TEST(MarketTenor, ImmOffsetsUnderImmRulesUseTheRuleItself)
{
    for (const auto* name : {"IMM", "IMMCDS", "IMMAUD", "IMMCAD", "IMMNZD"})
    {
        const auto rule = business_day_convention::from_string(name);
        for (const date d : {date(2027, 1, 1), date(2027, 1, 20), date(2027, 1, 31)})
        {
            for (const int n : {-2, -1, 0, 1, 2})
            {
                EXPECT_EQ(rule->roll(d, market_tenor(std::to_string(n) + "IM")),
                    rule->roll(d, tenor(n, tenor_unit_enum::MONTH)))
                    << name << ' ' << d.to_string() << ' ' << n;
            }
        }
    }
}

TEST(MarketTenor, RollDelegatesDurationsAndRejectsOtherKinds)
{
    const date                              d(2027, 1, 29);
    business_day_convention_from_convention rule(business_day_convention_enum::FOLLOWING,
        util::make_ptr_const<calendar_single>(weekend_enum::SATURDAY_SUNDAY));
    for (const auto* label : {"0D", "1D", "2B", "-1W", "1M", "-1Y"})
    {
        EXPECT_EQ(rule.roll(d, market_tenor(label)), rule.roll(d, tenor(label))) << label;
    }
    for (const auto* label : {"ON", "SPOT", "Z27", "BOCT", "1ECB"})
    {
        EXPECT_THROW((void)rule.roll(d, market_tenor(label)), std::invalid_argument) << label;
    }
}

TEST(MarketTenor, RoundTripsEveryKind)
{
    for (const auto* label : {"3m", "ON", "TN", "SN", "SPOT", "1IM", "Z27", "BOCT", "2ECB"})
    {
        EXPECT_EQ(market_tenor(label).to_string(), label);
    }
    EXPECT_EQ(market_tenor("o/n").to_string(), "ON");
    EXPECT_EQ(market_tenor("1CB[2]").to_string(), "1ECB");
    EXPECT_EQ(market_tenor("BOCT").month_boundary(2027), date(2027, 10, 1));
    EXPECT_EQ(market_tenor("EOCT").month_boundary(2027), date(2027, 10, 31));
    EXPECT_EQ(market_tenor("boct").get<named_month>(), market_tenor("BOCT").get<named_month>());
    EXPECT_EQ(market_tenor("Z27").kind(), market_tenor_kind_enum::FUTURE);
}

TEST(MarketTenor, HashesFieldsOfEveryKind)
{
    const std::pair<const char*, const char*> same[] = {{"3m", "3M"},
        {"o/n", "ON"},
        {"+1IM", "1im"},
        {"Z27", "DEC27"},
        {"boct", "BOCT"},
        {"eoct", "EOCT"},
        {"3ecb", "3CB[2]"}};
    std::unordered_set<market_tenor>          set;
    for (const auto& [a, b] : same)
    {
        EXPECT_EQ(market_tenor(a), market_tenor(b)) << a;
        EXPECT_EQ(
            std::hash<market_tenor>{}(market_tenor(a)), std::hash<market_tenor>{}(market_tenor(b)))
            << a;
        set.insert(market_tenor(a));
    }
    EXPECT_EQ(set.size(), std::size(same));
    for (const auto& [a, b] : same)
    {
        EXPECT_EQ(set.count(market_tenor(b)), 1U) << b;
    }
}

TEST(MarketTenor, DurationFastPathLeavesOtherKindsAlone)
{
    EXPECT_EQ(market_tenor("-3m").as_duration(), tenor(-3, tenor_unit_enum::MONTH));
    EXPECT_EQ(market_tenor("+10D").as_duration(), tenor(10, tenor_unit_enum::DAY));
    EXPECT_EQ(market_tenor("1b").as_duration(), tenor(1, tenor_unit_enum::BUSINESS_DAY));
    EXPECT_EQ(market_tenor("3IM").kind(), market_tenor_kind_enum::IMM);
    EXPECT_EQ(market_tenor("2ECB").kind(), market_tenor_kind_enum::POLICY_MEETING);
    EXPECT_EQ(market_tenor("M27").kind(), market_tenor_kind_enum::FUTURE);
    EXPECT_THROW((void)market_tenor("QUARTERLY"), std::invalid_argument);
    for (const auto* text : {"+-3M", "--3M", "3", "M", "3X", "2147483648M"})
    {
        EXPECT_THROW((void)market_tenor(text), std::invalid_argument) << text;
    }
}
