// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "calendar/calendar_single.h"
#include "fixture_path.h"
#include "fpml/document.h"
#include "schedule/schedule.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <future>
#include <optional>
#include <regex>
#include <sstream>

namespace
{
namespace dt = datetime;

dt::schedule make_schedule(const dt::fpml::swap_leg& leg)
{
    const auto part = [](const auto& rules) { return rules ? &*rules : nullptr; };
    return dt::schedule(leg.calculation_period_convention_,
        leg.schedule_dates_,
        leg.day_count_fraction_.get(),
        part(leg.payment_convention_),
        part(leg.reset_convention_),
        part(leg.fx_reset_convention_),
        part(leg.principal_exchange_convention_),
        leg.initial_notional_known_,
        false,
        false,
        leg.compounding_,
        std::nullopt,
        leg.max_periods_);
}

std::string fixture()
{
    const auto    path = dt::test_support::fpml_fixture_directory();
    std::ifstream input(path / "ird-ex30-fpml-5-13.xml");
    if (!input)
    {
        throw std::runtime_error("Cannot read official 5.13 fixture");
    }
    std::ostringstream output;
    output << input.rdbuf();
    return output.str();
}
std::string replace_all(std::string input, std::string_view before, std::string_view after)
{
    std::size_t position = 0;
    while ((position = input.find(before, position)) != std::string::npos)
    {
        input.replace(position, before.size(), after);
        position += after.size();
    }
    return input;
}
std::string corrected_fixture()
{
    // Published example violates ird-57 (3M with NONE roll). Its dates are on the
    // second: correcting only that roll retains the documented schedule.
    auto xml = replace_all(
        fixture(), "<rollConvention>NONE</rollConvention>", "<rollConvention>2</rollConvention>");
    // Generate from parameters; do not silently discard nonmatching cashflows.
    std::size_t first;
    while ((first = xml.find("<cashflows>")) != std::string::npos)
    {
        const auto last = xml.find("</cashflows>", first);
        if (last == std::string::npos)
        {
            throw std::runtime_error("Malformed fixture cashflows");
        }
        xml.erase(first, last + std::string_view("</cashflows>").size() - first);
    }
    return xml;
}
dt::fpml::read_options options()
{
    dt::fpml::read_options result;
    auto days = dt::util::make_ptr_const<dt::calendar_single>(dt::weekend_enum::SATURDAY_SUNDAY);
    result.calendars_ = {{"GBLO", days}, {"USNY", days}};
    return result;
}
bool has_rule(const dt::fpml::validation_report& report, std::string_view id)
{
    return std::any_of(report.diagnostics_.begin(),
        report.diagnostics_.end(),
        [&](const auto& d) { return d.rule_id_ == id; });
}

TEST(FpmlDocument, OfficialExampleIsSchemaValidButViolatesBusinessRule57)
{
    const dt::fpml::document input(fixture(), options());
    const auto               report = input.validate();
    EXPECT_TRUE(report.schema_valid_);
    EXPECT_TRUE(has_rule(report, "ird-57"));
    EXPECT_FALSE(report.fully_valid());
    EXPECT_THROW((void)input.read_swap_legs(), std::invalid_argument);
}

TEST(FpmlDocument, ReadsResolvedRelativeDateSchedulesWithExplicitCalendars)
{
    const dt::fpml::document input(corrected_fixture(), options());
    const auto               report = input.validate();
    for (const auto& d : report.diagnostics_)
    {
        ADD_FAILURE() << d.rule_id_ << ": " << d.message_;
    }
    ASSERT_TRUE(report.schema_valid_);
    ASSERT_TRUE(report.diagnostics_.empty());
    EXPECT_FALSE(report.fully_valid());
    EXPECT_FALSE(report.business_rules_complete_);
    EXPECT_FALSE(report.coding_schemes_complete_);
    const auto legs = input.read_swap_legs();
    ASSERT_EQ(legs.size(), 2);
    const auto fixed    = make_schedule(legs[0]);
    const auto floating = make_schedule(legs[1]);
    EXPECT_EQ(fixed.periods().size(), 4);
    EXPECT_EQ(floating.periods().size(), 8);
    EXPECT_EQ(floating.payments().size(), 4);
    EXPECT_EQ(fixed.unadjusted_dates().front(), dt::date(2005, 8, 2));
    EXPECT_EQ(floating.unadjusted_dates().back(), dt::date(2007, 8, 2));
    std::size_t reset_count = 0;
    for (const auto& p : floating.periods())
    {
        reset_count += p.reset_periods_.size();
    }
    EXPECT_EQ(reset_count, 24);
}

TEST(FpmlDocument, AcceptsPrefixedNamespacesAndRejectsWrongViewOrVersion)
{
    auto xml = corrected_fixture();
    // Prefix every element name without touching attributes, comments or text.
    std::string prefixed;
    for (std::size_t i = 0; i < xml.size(); ++i)
    {
        prefixed += xml[i];
        if (xml[i] == '<' && i + 1 < xml.size())
        {
            if (xml[i + 1] == '/')
            {
                prefixed += '/';
                ++i;
            }
            if (i + 1 < xml.size() && std::isalpha(static_cast<unsigned char>(xml[i + 1])))
            {
                prefixed += "f:";
            }
        }
    }
    prefixed = replace_all(prefixed, "xmlns=", "xmlns:f=");
    const dt::fpml::document input(prefixed, options());
    EXPECT_TRUE(input.validate().schema_valid_);
    EXPECT_EQ(input.read_swap_legs().size(), 2);
    EXPECT_THROW(
        (void)dt::fpml::document(replace_all(xml, "fpmlVersion=\"5-13\"", "fpmlVersion=\"5-12\"")),
        std::invalid_argument);
    EXPECT_THROW(
        (void)dt::fpml::document(replace_all(xml, "FpML-5/confirmation", "FpML-5/reporting")),
        std::invalid_argument);
}

TEST(FpmlDocument, RejectsMalformedXmlDtdAndResourceLimitViolations)
{
    EXPECT_THROW((void)dt::fpml::document("<broken>"), std::invalid_argument);
    auto       xml = corrected_fixture();
    const auto end = xml.find("?>") + 2;
    xml.insert(end, "<!DOCTYPE dataDocument [<!ENTITY external SYSTEM 'file:///etc/passwd'>]>");
    EXPECT_THROW((void)dt::fpml::document(xml), std::invalid_argument);
    auto limited           = options();
    limited.max_xml_bytes_ = 10;
    EXPECT_THROW((void)dt::fpml::document(corrected_fixture(), limited), std::invalid_argument);
    limited            = options();
    limited.max_nodes_ = 10;
    EXPECT_THROW((void)dt::fpml::document(corrected_fixture(), limited), std::invalid_argument);
}

TEST(FpmlDocument, DoesNotTrustInputSchemaLocationAndDetectsXsdFailure)
{
    auto xml = corrected_fixture();
    xml      = replace_all(xml,
        "http://www.fpml.org/FpML-5/confirmation ../../fpml-main-5-13.xsd",
        "http://www.fpml.org/FpML-5/confirmation https://invalid.example/evil.xsd");
    EXPECT_TRUE(dt::fpml::document(xml).validate().schema_valid_);
    xml = replace_all(
        xml, "<rollConvention>2</rollConvention>", "<rollConvention>INVALID</rollConvention>");
    const dt::fpml::document invalid(xml);
    const auto               report = invalid.validate();
    EXPECT_FALSE(report.schema_valid_);
    EXPECT_TRUE(has_rule(report, "xsd"));
    EXPECT_THROW((void)invalid.read_swap_legs(), std::invalid_argument);
}

TEST(FpmlDocument, RejectsMissingCalendarsAndWrongReferenceTypes)
{
    const dt::fpml::document no_calendar(corrected_fixture());
    EXPECT_THROW((void)no_calendar.read_swap_legs(), std::invalid_argument);
    auto xml = corrected_fixture();
    // Target an existing date ID rather than a calculation-period-dates object.
    const auto ref = xml.find("<calculationPeriodDatesReference href=\"");
    ASSERT_NE(ref, std::string::npos);
    const auto begin = xml.find('"', ref) + 1, end = xml.find('"', begin);
    const auto trade = xml.find("<tradeDate id=\"");
    ASSERT_NE(trade, std::string::npos);
    const auto id_begin = xml.find('"', trade) + 1, id_end = xml.find('"', id_begin);
    xml.replace(begin, end - begin, xml.substr(id_begin, id_end - id_begin));
    const auto report = dt::fpml::document(xml).validate();
    EXPECT_TRUE(report.schema_valid_);
    EXPECT_TRUE(has_rule(report, "ref-8"));
}

TEST(FpmlDocument, ConcurrentValidationUsesIndependentContexts)
{
    const dt::fpml::document       input(corrected_fixture(), options());
    std::vector<std::future<bool>> tasks;
    tasks.reserve(6);
    for (int i = 0; i < 6; ++i)
    {
        tasks.push_back(std::async(std::launch::async,
            [&]
            {
                const auto report = input.validate();
                return report.schema_valid_ && report.diagnostics_.empty() &&
                       input.read_swap_legs().size() == 2;
            }));
    }
    for (auto& task : tasks)
    {
        EXPECT_TRUE(task.get());
    }
}

TEST(FpmlDocument, OfficialNegativeCorpusReportsTheNamedActiveRule)
{
    const auto directory = dt::test_support::fpml_fixture_directory() / "validation";
    auto       config    = options();
    const auto days      = config.calendars_.at("GBLO");
    for (const auto* code :
        {"FRPA", "JPTO", "AUSY", "CATO", "CAMO", "EUTA", "DEFR", "CHZU", "DKCO", "HKHK"})
    {
        config.calendars_[code] = days;
    }
    std::size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(directory))
    {
        if (entry.path().extension() != ".xml")
        {
            continue;
        }
        const auto filename = entry.path().filename().string();
        SCOPED_TRACE(filename);
        const auto    first    = filename.find('-') + 1;
        const auto    last     = filename.find('-', filename.find('-', first) + 1);
        const auto    expected = filename.substr(first, last - first);
        std::ifstream file(entry.path());
        ASSERT_TRUE(file);
        std::ostringstream xml;
        xml << file.rdbuf();
        const auto report = dt::fpml::document(xml.str(), config).validate();
        ASSERT_TRUE(report.schema_valid_);
        EXPECT_TRUE(has_rule(report, expected)) << expected;
        EXPECT_FALSE(report.fully_valid());
        ++count;
    }
    EXPECT_EQ(count, 144);
}

TEST(FpmlDocument, CodingSchemeValidationDistinguishesUnknownInvalidAndCheckedValues)
{
    const auto xml    = corrected_fixture();
    auto       config = options();
    auto       report = dt::fpml::document(xml, config).validate();
    EXPECT_FALSE(report.coding_schemes_complete_);
    EXPECT_FALSE(report.incomplete_checks_.empty());
    config.coding_scheme_validator_ = [](std::string_view, std::string_view) -> std::optional<bool>
    {
        return true;  // Test registry, not an assertion about an authoritative code list.
    };
    report = dt::fpml::document(xml, config).validate();
    EXPECT_TRUE(report.coding_schemes_complete_);
    EXPECT_FALSE(report.business_rules_complete_);
    EXPECT_FALSE(report.fully_valid());
    config.coding_scheme_validator_ = [](std::string_view, std::string_view) -> std::optional<bool>
    { return false; };
    const dt::fpml::document invalid(xml, config);
    report = invalid.validate();
    EXPECT_TRUE(report.coding_schemes_complete_);
    EXPECT_TRUE(has_rule(report, "invalid-code"));
    EXPECT_THROW((void)invalid.read_swap_legs(), std::invalid_argument);
}
}  // namespace

TEST(FpmlDocument, Bus252UsesTheCalculationPeriodBusinessCenters)
{
    const auto xml  = std::regex_replace(corrected_fixture(),
        std::regex("<dayCountFraction>[^<]*</dayCountFraction>"),
        "<dayCountFraction>BUS/252</dayCountFraction>");
    const auto opts = options();
    const auto legs = dt::fpml::document(xml, opts).read_swap_legs();
    ASSERT_EQ(legs.size(), 2);
    const auto calendar = opts.calendars_.at("GBLO");
    for (const auto& leg : legs)
    {
        const auto value = make_schedule(leg);
        for (const auto& period : value.periods())
        {
            const int days = calendar->number_of_business_days(
                period.adjusted_start_date_, period.adjusted_end_date_);
            EXPECT_GT(days, 0);
            EXPECT_DOUBLE_EQ(period.year_fraction_, days / 252.0);
        }
    }
}

TEST(FpmlDocument, ReadsDailyAndWeeklyResetsWithACutOffOnTheResetCenters)
{
    // USNY is closed on 31 January and 1 February 2006, GBLO is not.
    auto opts               = options();
    opts.calendars_["USNY"] = dt::util::make_ptr_const<dt::calendar_single>(
        dt::weekend_enum::SATURDAY_SUNDAY, std::vector<dt::date>{{2006, 1, 31}, {2006, 2, 1}});
    // The last accrual of the first payment, 2 November 2005 to 2 February 2006.
    const auto resets = [&](const std::string& frequency)
    {
        const auto               xml = std::regex_replace(corrected_fixture(),
            std::regex("</fixingDates>\\s*<resetFrequency>[^]*?</resetFrequency>"),
            "</fixingDates><rateCutOffDaysOffset><periodMultiplier>-2</periodMultiplier>"
                          "<period>D</period><dayType>Business</dayType></rateCutOffDaysOffset>"
                          "<resetFrequency><periodMultiplier>1</periodMultiplier>" +
                frequency + "</resetFrequency>");
        const dt::fpml::document input(xml, opts);
        EXPECT_TRUE(input.validate().schema_valid_);
        const auto legs = input.read_swap_legs();
        return make_schedule(legs.at(1)).periods().at(1).reset_periods_;
    };
    const auto weekly = [&](const std::string& roll)
    {
        return resets(
            "<period>W</period><weeklyRollConvention>" + roll + "</weeklyRollConvention>");
    };

    // The cut-off is 31 January: 1 February repeats its fixing.
    const auto daily = resets("<period>D</period>");
    ASSERT_EQ(daily.size(), 66);
    EXPECT_EQ(daily[65].reset_date_, dt::date(2006, 2, 1));
    EXPECT_EQ(daily[65].fixing_date_, dt::date(2006, 1, 27));
    EXPECT_EQ(daily[64].fixing_date_, dt::date(2006, 1, 27));

    // On Wednesdays, 1 February repeats the fixing of 25 January.
    const auto wednesdays = weekly("WED");
    EXPECT_EQ(wednesdays.back().reset_date_, dt::date(2006, 2, 1));
    EXPECT_EQ(wednesdays.back().fixing_date_, dt::date(2006, 1, 23));

    // Counted on USNY, the cut-off would be 27 January and would drop the last auction.
    const auto auctions = weekly("TBILL");
    EXPECT_EQ(auctions.back().reset_date_, dt::date(2006, 1, 30));
    EXPECT_EQ(auctions.back().fixing_date_, dt::date(2006, 1, 26));
}
