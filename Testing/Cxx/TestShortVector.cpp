// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "common/short_vector.h"
#include "schedule/rate_schedule.h"

#include <gtest/gtest.h>

#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using datetime::util::short_vector;

namespace
{
using words = short_vector<std::string>;

void expect_holds(const words& actual, const std::vector<std::string>& expected)
{
    ASSERT_EQ(actual.size(), expected.size());
    EXPECT_EQ(actual.empty(), expected.empty());
    EXPECT_EQ(std::vector<std::string>(actual.begin(), actual.end()), expected);
    const std::span<const std::string> view(actual);
    EXPECT_EQ(view.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i)
    {
        EXPECT_EQ(actual[i], expected[i]);
        EXPECT_EQ(actual.at(i), expected[i]);
    }
    EXPECT_THROW((void)actual.at(expected.size()), std::out_of_range);
    if (!expected.empty())
    {
        EXPECT_EQ(actual.front(), expected.front());
        EXPECT_EQ(actual.back(), expected.back());
    }
}
}  // namespace

TEST(ShortVector, GrowsFromNoneThroughOneToMany)
{
    // Longer than a string's own buffer, so a wrong move or copy shows.
    const std::string        text(40, 'x');
    std::vector<std::string> expected;
    words                    values;
    expect_holds(values, expected);
    for (const char* end : {"a", "b", "c", "d"})
    {
        EXPECT_EQ(values.push_back(text + end), text + end);
        expected.push_back(text + end);
        expect_holds(values, expected);
    }
    values.clear();
    expect_holds(values, {});
    values.push_back(text);
    expect_holds(values, {text});
}

TEST(ShortVector, StoresOneElementInItself)
{
    words       one{"a"};
    const auto* self = reinterpret_cast<const char*>(&one);
    const auto* at   = reinterpret_cast<const char*>(one.data());
    EXPECT_GE(at, self);
    EXPECT_LT(at, self + sizeof(one));
}

TEST(ShortVector, CopiesMovesAndCompares)
{
    for (const auto& values : {words{}, words{"a"}, words{"a", "b"}, words{"a", "b", "c"}})
    {
        const std::vector<std::string> expected(values.begin(), values.end());
        words                          copy = values;
        EXPECT_EQ(copy, values);
        copy.push_back("z");
        EXPECT_NE(copy, values);
        expect_holds(values, expected);
        // Assignment replaces the elements, whichever way each side stores them.
        for (auto target : {words{}, words{"p"}, words{"p", "q"}})
        {
            target = values;
            expect_holds(target, expected);
            words source = values;
            target       = std::move(source);
            expect_holds(target, expected);
            // A moved-from sequence is empty and can be filled again.
            expect_holds(source, {});  // NOLINT(bugprone-use-after-move)
            source.push_back("r");
            expect_holds(source, {"r"});
            const words built = std::move(target);
            expect_holds(built, expected);
            expect_holds(target, {});  // NOLINT(bugprone-use-after-move)
        }
        words        self  = values;
        const words& alias = self;
        self               = alias;
        expect_holds(self, expected);
        if (!expected.empty())
        {
            self.clear();
            expect_holds(self, {});
        }
    }
    EXPECT_NE(words{"a"}, words{"b"});
}

TEST(ShortVector, AddsACopyOfItsOwnElement)
{
    const std::string text(40, 'x');
    words             values{text};
    values.push_back(values.front());
    values.push_back(values.back());
    expect_holds(values, {text, text, text});
}

TEST(ShortVector, HoldsMoveOnlyElements)
{
    short_vector<std::unique_ptr<int>> values;
    values.push_back(std::make_unique<int>(1));
    values.push_back(std::make_unique<int>(2));
    const auto moved = std::move(values);
    ASSERT_EQ(moved.size(), 2U);
    EXPECT_EQ(*moved[0] + *moved[1], 3);
}

TEST(RateSchedule, SharesItsRowsAndComparesTheirValues)
{
    using datetime::rate_period;
    using datetime::rate_schedule;
    const rate_period   row{.fixing_date_ = datetime::date(2024, 4, 26)};
    const rate_schedule none;
    rate_schedule       one(row);
    const rate_schedule listed(std::vector<rate_period>{row});
    const rate_schedule two({row, row});
    EXPECT_TRUE(none.periods().empty());
    EXPECT_EQ(none, rate_schedule(std::vector<rate_period>{}));
    ASSERT_EQ(one.periods().size(), 1U);
    EXPECT_EQ(one.periods().front(), row);
    EXPECT_EQ(one, listed);
    EXPECT_NE(one, two);
    EXPECT_NE(one, none);
    const auto copy = one;
    EXPECT_EQ(copy.periods().data(), one.periods().data());
    const auto moved = std::move(one);
    EXPECT_EQ(moved.periods().data(), copy.periods().data());
    EXPECT_TRUE(one.periods().empty());  // NOLINT(bugprone-use-after-move) stays usable
}
