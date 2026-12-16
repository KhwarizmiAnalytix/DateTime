// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "business_day_convention/business_day_convention.h"
#include "calendar/calendar_single.h"
#include "date.h"
#include "fpml/conventions.h"

#include <gtest/gtest.h>

#include <map>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace
{
namespace dt = datetime;
using bdc    = dt::business_day_convention_enum;
using dcf    = dt::day_count_fraction_enum;

TEST(FpmlConventions, BusinessDayConventionRoundTrips)
{
    const std::vector<std::pair<std::string, bdc>> codes = {{"NONE", bdc::UNADJUSTED},
        {"FOLLOWING", bdc::FOLLOWING},
        {"PRECEDING", bdc::PRECEDING},
        {"MODFOLLOWING", bdc::MODIFIED_FOLLOWING},
        {"MODPRECEDING", bdc::MODIFIED_PRECEDING},
        {"NEAREST", bdc::NEAREST_FOLLOWING},
        {"FRN", bdc::FRN}};
    for (const auto& [code, value] : codes)
    {
        EXPECT_EQ(dt::fpml::business_day_convention_from_fpml(code), value) << code;
        EXPECT_EQ(dt::fpml::to_fpml(value), code) << code;
    }
}

TEST(FpmlConventions, BusinessDayConventionRejectsNonFpml)
{
    for (const auto* code : {"NotApplicable", "MODIFIED_FOLLOWING", "modfollowing", "IMM", ""})
    {
        EXPECT_THROW((void)dt::fpml::business_day_convention_from_fpml(code), std::invalid_argument)
            << code;
    }
    for (const auto value : {bdc::NEAREST_PRECEDING,
             bdc::LAST_DAY,
             bdc::IMM,
             bdc::SFE,
             bdc::MODIFIED_FOLLOWING_BI_MONTHLY,
             bdc::INVALID})
    {
        EXPECT_THROW((void)dt::fpml::to_fpml(value), std::invalid_argument);
    }
}

TEST(FpmlConventions, DayCountFractionRoundTrips)
{
    const std::vector<std::pair<std::string, dcf>> codes = {{"1/1", dcf::B_1_1},
        {"30/360", dcf::B_30_360},
        {"30E/360", dcf::B_30E_360},
        {"30E/360.ISDA", dcf::B_30E_360_ISDA},
        {"ACT/360", dcf::ACT_360},
        {"ACT/365.FIXED", dcf::ACT_365},
        {"ACT/365L", dcf::ACT_365L},
        {"ACT/ACT.AFB", dcf::ACT_ACT_AFB},
        {"ACT/ACT.ICMA", dcf::ACT_ACT_ICMA},
        {"ACT/ACT.ISDA", dcf::ACT_ACT},
        {"BUS/252", dcf::BUS_252}};
    for (const auto& [code, value] : codes)
    {
        EXPECT_EQ(dt::fpml::day_count_fraction_from_fpml(code), value) << code;
        EXPECT_EQ(dt::fpml::to_fpml(value), code) << code;
    }
}

TEST(FpmlConventions, DayCountFractionAliasesAreOneWay)
{
    EXPECT_EQ(dt::fpml::day_count_fraction_from_fpml("ACT/ACT.ISMA"), dcf::ACT_ACT_ICMA);
    EXPECT_EQ(dt::fpml::to_fpml(dcf::ISMA), "30E/360");
    EXPECT_EQ(dt::fpml::day_count_fraction_from_fpml("30E/360"), dcf::B_30E_360);
}

TEST(FpmlConventions, DayCountFractionRejectsNonFpml)
{
    for (const auto* code : {"ACT/365F", "Actual360", "30E+/360", "ACT/365A", "act/360", ""})
    {
        EXPECT_THROW((void)dt::fpml::day_count_fraction_from_fpml(code), std::invalid_argument)
            << code;
    }
    for (const auto value : {dcf::FIXED_360,
             dcf::B_30_360_1,
             dcf::B_30G_360,
             dcf::ACT_365_A,
             dcf::B_30U_360,
             dcf::NL_365,
             dcf::INVALID})
    {
        EXPECT_THROW((void)dt::fpml::to_fpml(value), std::invalid_argument);
    }
}

dt::date day(const char* text)
{
    return dt::date::from_string(text);
}

// 1999-12-14 is a Tuesday: a GBLO holiday on the 14th and a USNY holiday on
// the 15th tell one center from several.
std::map<std::string, dt::ptr_const<dt::calendar>> centers()
{
    const auto make = [](const std::vector<dt::date>& holidays)
    {
        return dt::util::make_ptr_const<dt::calendar_single>(
            dt::weekend_enum::SATURDAY_SUNDAY, holidays);
    };
    return {{"GBLO", make({day("1999-12-14")})},
        {"JPTO", make({})},
        {"USNY", make({day("1999-12-15")})}};
}

TEST(FpmlConventions, ReadsTheFullDateAdjustmentsSection)
{
    const auto section = dt::fpml::read_business_day_adjustments(R"(
        <dateAdjustments>
          <businessDayConvention>MODFOLLOWING</businessDayConvention>
          <businessCenters id="primaryBusinessCenters">
            <businessCenter>GBLO</businessCenter>
            <businessCenter>JPTO</businessCenter>
            <businessCenter>USNY</businessCenter>
          </businessCenters>
        </dateAdjustments>)");
    EXPECT_EQ(section.business_day_convention_, "MODFOLLOWING");
    EXPECT_EQ(section.business_centers_, (std::vector<std::string>{"GBLO", "JPTO", "USNY"}));
    EXPECT_TRUE(section.business_centers_reference_.empty());

    const auto bdc = dt::fpml::to_business_day_convention(section, centers());
    EXPECT_EQ(bdc->adjust(day("1999-12-14")), day("1999-12-16"));
    EXPECT_EQ(bdc->adjust(day("1999-12-13")), day("1999-12-13"));
}

TEST(FpmlConventions, OneCenterUsesOnlyItsCalendar)
{
    const auto bdc = dt::fpml::to_business_day_convention({"FOLLOWING", {"GBLO"}, {}}, centers());
    EXPECT_EQ(bdc->adjust(day("1999-12-14")), day("1999-12-15"));
}

TEST(FpmlConventions, NoneNeedsNoCenters)
{
    const auto section = dt::fpml::read_business_day_adjustments(
        "<dateAdjustments xmlns=\"http://www.fpml.org/FpML-5/confirmation\">"
        "<businessDayConvention>NONE</businessDayConvention></dateAdjustments>");
    const auto bdc = dt::fpml::to_business_day_convention(section, {});
    EXPECT_EQ(bdc->adjust(day("1999-12-18")), day("1999-12-18"));
}

TEST(FpmlConventions, ReferencesMustBeResolvedBeforeConversion)
{
    auto section = dt::fpml::read_business_day_adjustments(
        "<dateAdjustments><businessDayConvention>MODFOLLOWING</businessDayConvention>"
        "<businessCentersReference href=\"primaryBusinessCenters\"/></dateAdjustments>");
    EXPECT_EQ(section.business_centers_reference_, "primaryBusinessCenters");
    EXPECT_THROW(
        (void)dt::fpml::to_business_day_convention(section, centers()), std::invalid_argument);

    section.business_centers_ = {"GBLO", "USNY"};
    section.business_centers_reference_.clear();
    EXPECT_EQ(dt::fpml::to_business_day_convention(section, centers())->adjust(day("1999-12-14")),
        day("1999-12-16"));
}

TEST(FpmlConventions, RejectsInvalidSections)
{
    const char* invalid[] = {
        "<dateAdjustments/>",
        "<dateAdjustments><businessDayConvention/></dateAdjustments>",
        "<dateAdjustments><businessDayConvention>NONE</businessDayConvention>"
        "<businessDayConvention>NONE</businessDayConvention></dateAdjustments>",
        "<dateAdjustments><businessDayConvention>FOLLOWING</businessDayConvention>"
        "<businessCenters/></dateAdjustments>",
        "<dateAdjustments><businessDayConvention>FOLLOWING</businessDayConvention>"
        "<businessCenters><businessCenter>GBLO</businessCenter></businessCenters>"
        "<businessCentersReference href=\"x\"/></dateAdjustments>",
        "<dateAdjustments><businessDayConvention>FOLLOWING</businessDayConvention>"
        "<rollConvention>IMM</rollConvention></dateAdjustments>",
        "<dateAdjustments xmlns=\"urn:other\">"
        "<businessDayConvention>NONE</businessDayConvention></dateAdjustments>",
        "<dateAdjustments><businessDayConvention>NONE</businessDayConvention>",
        "<!DOCTYPE d [<!ENTITY e "
        "\"NONE\">]><d><businessDayConvention>&e;</businessDayConvention></d>",
    };
    for (const auto* xml : invalid)
    {
        EXPECT_THROW((void)dt::fpml::read_business_day_adjustments(xml), std::invalid_argument)
            << xml;
    }
}

TEST(FpmlConventions, ConversionRejectsMissingCalendarsAndCodes)
{
    const auto days = centers();
    for (const dt::fpml::business_day_adjustments& section :
        {dt::fpml::business_day_adjustments{"FOLLOWING", {}, {}},
            dt::fpml::business_day_adjustments{"FOLLOWING", {"EUTA"}, {}},
            dt::fpml::business_day_adjustments{"NotApplicable", {}, {}},
            dt::fpml::business_day_adjustments{"MODIFIED_FOLLOWING", {"GBLO"}, {}},
            dt::fpml::business_day_adjustments{"", {"GBLO"}, {}}})
    {
        EXPECT_THROW(
            (void)dt::fpml::to_business_day_convention(section, days), std::invalid_argument)
            << section.business_day_convention_;
    }
}

// <fixingDates> of ird-ex06-xccy-swap.xml: two GBLO business days before.
TEST(FpmlConventions, ConvertsFixingDates)
{
    const auto section = dt::fpml::read_date_offset(R"(
        <fixingDates>
          <periodMultiplier>-2</periodMultiplier>
          <period>D</period>
          <dayType>Business</dayType>
          <businessDayConvention>NONE</businessDayConvention>
          <businessCenters>
            <businessCenter>GBLO</businessCenter>
          </businessCenters>
          <dateRelativeTo href="resetDates" />
        </fixingDates>)");
    EXPECT_EQ(section.period_multiplier_, -2);
    EXPECT_EQ(section.period_, "D");
    EXPECT_EQ(section.day_type_, "Business");
    EXPECT_EQ(section.adjustments_.business_day_convention_, "NONE");
    EXPECT_EQ(section.adjustments_.business_centers_, std::vector<std::string>{"GBLO"});
    EXPECT_EQ(section.date_relative_to_, "resetDates");
    EXPECT_FALSE(section.relative_date_adjustments_);

    // Thursday 16th, back over Wednesday 15th and the GBLO holiday on the 14th.
    const auto bdc = dt::fpml::to_business_day_convention(section, centers());
    EXPECT_EQ(bdc->adjust(day("1999-12-16")), day("1999-12-13"));
}

// <resetDatesAdjustments> of ird-ex06-xccy-swap.xml, centers by reference.
TEST(FpmlConventions, ConvertsResetDatesAdjustments)
{
    auto section = dt::fpml::read_business_day_adjustments(R"(
        <resetDatesAdjustments>
          <businessDayConvention>MODFOLLOWING</businessDayConvention>
          <businessCentersReference href="primaryBusinessCenters" />
        </resetDatesAdjustments>)");
    EXPECT_EQ(section.business_centers_reference_, "primaryBusinessCenters");
    section.business_centers_ = {"GBLO", "JPTO", "USNY"};
    section.business_centers_reference_.clear();
    EXPECT_EQ(dt::fpml::to_business_day_convention(section, centers())->adjust(day("1999-12-14")),
        day("1999-12-16"));
}

// <terminationDate> of ird-ex06-xccy-swap.xml.
TEST(FpmlConventions, ConvertsAdjustableDates)
{
    const auto section = dt::fpml::read_adjustable_date(R"(
        <terminationDate>
          <unadjustedDate>1999-12-14</unadjustedDate>
          <dateAdjustments>
            <businessDayConvention>MODFOLLOWING</businessDayConvention>
            <businessCenters id="primaryBusinessCenters">
              <businessCenter>GBLO</businessCenter>
              <businessCenter>JPTO</businessCenter>
              <businessCenter>USNY</businessCenter>
            </businessCenters>
          </dateAdjustments>
        </terminationDate>)");
    EXPECT_EQ(section.unadjusted_date_, day("1999-12-14"));
    EXPECT_EQ(section.date_adjustments_.business_day_convention_, "MODFOLLOWING");
    EXPECT_EQ(dt::fpml::to_adjusted_date(section, centers()), day("1999-12-16"));

    const auto referenced =
        dt::fpml::read_adjustable_date("<effectiveDate><unadjustedDate>1999-12-14</unadjustedDate>"
                                       "<dateAdjustmentsReference href=\"adj\"/>"
                                       "<adjustedDate>1999-12-16</adjustedDate></effectiveDate>");
    EXPECT_EQ(referenced.date_adjustments_reference_, "adj");
    EXPECT_THROW((void)dt::fpml::to_adjusted_date(referenced, centers()), std::invalid_argument);
}

// Shift, then businessDayConvention, then relativeDateAdjustments.
TEST(FpmlConventions, AppliesRelativeDateAdjustmentsLast)
{
    const auto section = dt::fpml::read_date_offset(R"(
        <cashSettlementPaymentDate>
          <periodMultiplier>1</periodMultiplier>
          <period>D</period>
          <dayType>Calendar</dayType>
          <businessDayConvention>FOLLOWING</businessDayConvention>
          <businessCenters><businessCenter>USNY</businessCenter></businessCenters>
          <dateRelativeTo href="valuationDate"/>
          <relativeDateAdjustments>
            <businessDayConvention>PRECEDING</businessDayConvention>
            <businessCenters><businessCenter>GBLO</businessCenter></businessCenters>
          </relativeDateAdjustments>
        </cashSettlementPaymentDate>)");
    ASSERT_TRUE(section.relative_date_adjustments_);
    // Monday 13th + 1 day = 14th, a USNY business day; then back off GBLO's 14th.
    EXPECT_EQ(dt::fpml::to_business_day_convention(section, centers())->adjust(day("1999-12-13")),
        day("1999-12-13"));
}

TEST(FpmlConventions, PlainOffsetsCountOnSuppliedCenters)
{
    auto section =
        dt::fpml::read_date_offset("<paymentDaysOffset><periodMultiplier>2</periodMultiplier>"
                                   "<period>D</period><dayType>Business</dayType>"
                                   "</paymentDaysOffset>");
    EXPECT_TRUE(section.adjustments_.business_day_convention_.empty());
    EXPECT_THROW(
        (void)dt::fpml::to_business_day_convention(section, centers()), std::invalid_argument);
    section.adjustments_.business_centers_ = {"GBLO", "USNY"};
    // Monday 13th: the 14th and 15th are holidays, so the 16th and 17th count.
    EXPECT_EQ(dt::fpml::to_business_day_convention(section, centers())->adjust(day("1999-12-13")),
        day("1999-12-17"));

    const auto months = dt::fpml::read_date_offset(
        "<x><periodMultiplier>1</periodMultiplier><period>M</period></x>");
    EXPECT_EQ(dt::fpml::to_business_day_convention(months, {})->adjust(day("1999-01-31")),
        day("1999-02-28"));
}

TEST(FpmlConventions, RejectsInvalidOffsetsAndDates)
{
    const char* offsets[] = {
        // FpML shared-4: business-day offsets take NONE.
        "<x><periodMultiplier>-2</periodMultiplier><period>D</period><dayType>Business</dayType>"
        "<businessDayConvention>MODFOLLOWING</businessDayConvention>"
        "<businessCenters><businessCenter>GBLO</businessCenter></businessCenters></x>",
        // FpML shared-15: dayType exactly for a nonzero D offset.
        "<x><periodMultiplier>2</periodMultiplier><period>D</period></x>",
        "<x><periodMultiplier>1</periodMultiplier><period>M</period>"
        "<dayType>Calendar</dayType></x>",
        "<x><periodMultiplier>2</periodMultiplier><period>D</period><dayType>Weekday</dayType></x>",
        "<x><periodMultiplier>1</periodMultiplier><period>T</period></x>",
        "<x><period>D</period></x>",
        "<x><periodMultiplier>1.5</periodMultiplier><period>D</period></x>",
        // RelativeDates fields change which dates, not how one moves.
        "<x><periodMultiplier>0</periodMultiplier><period>D</period>"
        "<periodSkip>2</periodSkip></x>",
        "<x><periodMultiplier>-200000</periodMultiplier><period>D</period>"
        "<dayType>Business</dayType></x>",
    };
    for (const auto* xml : offsets)
    {
        EXPECT_THROW(
            {
                const auto section = dt::fpml::read_date_offset(xml);
                (void)dt::fpml::to_business_day_convention(section, centers());
            },
            std::invalid_argument)
            << xml;
    }
    const char* dates[] = {
        "<x><unadjustedDate>1999-12-14</unadjustedDate></x>",
        "<x><dateAdjustments><businessDayConvention>NONE</businessDayConvention>"
        "</dateAdjustments></x>",
        "<x><unadjustedDate>1999-12-14Z</unadjustedDate><dateAdjustments>"
        "<businessDayConvention>NONE</businessDayConvention></dateAdjustments></x>",
        "<x><unadjustedDate>1999-12-14</unadjustedDate><dateAdjustments>"
        "<businessDayConvention>NONE</businessDayConvention></dateAdjustments>"
        "<dateAdjustmentsReference href=\"a\"/></x>",
    };
    for (const auto* xml : dates)
    {
        EXPECT_THROW((void)dt::fpml::read_adjustable_date(xml), std::invalid_argument) << xml;
    }
}
}  // namespace
