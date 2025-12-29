/*
 * Quarisma: High-Performance Quantitative Library
 *
 * SPDX-License-Identifier: GPL-3.0-or-later OR Commercial
 *
 * This file is part of Quarisma and is licensed under a dual-license model:
 *
 *   - Open-source License (GPLv3):
 *       Free for personal, academic, and research use under the terms of
 *       the GNU General Public License v3.0 or later.
 *
 *   - Commercial License:
 *       A commercial license is required for proprietary, closed-source,
 *       or SaaS usage. Contact us to obtain a commercial agreement.
 *
 * Contact: licensing@quarisma.co.uk
 * Website: https://www.quarisma.co.uk
 */

#include <memory>
#include <string>
#include <vector>

#include "common/any_container.h"
#include "common/any_object.h"
#include "common/id/any_id.h"
#include "common/id/valuation_datetime_id.h"
#include "common/valuation_datetime.h"
#include "date/datetime.h"
#include "date/year_month_day.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, AnyContainer)
{
    START_LOG_TO_FILE_NAME(AnyContainer);

    // Test 1: Default constructor
    {
        any_container container;
        EXPECT_EQ(container.size(), 0);
        EXPECT_TRUE(container.keys().empty());
        EXPECT_TRUE(container.objects().empty());
    }

    // Test 2: Constructor with valuation date
    {
        auto          valuation_date = year_month_day(2023, 9, 3).to_datetime();
        any_container container(valuation_date);

        EXPECT_EQ(container.size(), 1);

        auto val_id = any_id(util::make_ptr_const<valuation_datetime_id>());
        EXPECT_TRUE(container.contains(val_id));

        auto keys    = container.keys();
        auto objects = container.objects();
        EXPECT_EQ(keys.size(), 1);
        EXPECT_EQ(objects.size(), 1);
    }

    // Test 3: Constructor with vectors
    {
        auto valuation_date = year_month_day(2023, 9, 3).to_datetime();
        auto val_id =
            util::make_ptr_const<any_id>(any_id(util::make_ptr_const<valuation_datetime_id>()));
        auto val_obj = util::make_ptr_const<any_object>(
            any_object(util::make_ptr_const<valuation_datetime>(valuation_date)));

        std::vector<ptr_const<any_id>>     ids     = {val_id};
        std::vector<ptr_const<any_object>> objects = {val_obj};

        any_container container(ids, objects);

        EXPECT_EQ(container.size(), 1);
        EXPECT_TRUE(container.contains(*val_id));
    }

    // Test 4: Insert and contains operations
    {
        any_container container;
        auto          valuation_date = year_month_day(2023, 9, 3).to_datetime();
        auto          val_id         = any_id(util::make_ptr_const<valuation_datetime_id>());
        auto val_obj = any_object(util::make_ptr_const<valuation_datetime>(valuation_date));

        EXPECT_FALSE(container.contains(val_id));

        container.insert(val_id, val_obj);

        EXPECT_TRUE(container.contains(val_id));
        EXPECT_EQ(container.size(), 1);
    }

    // Test 5: keys() and objects() methods
    {
        any_container container;
        auto          valuation_date1 = year_month_day(2023, 9, 3).to_datetime();
        auto          valuation_date2 = year_month_day(2023, 9, 4).to_datetime();

        auto val_id1  = any_id(util::make_ptr_const<valuation_datetime_id>());
        auto val_obj1 = any_object(util::make_ptr_const<valuation_datetime>(valuation_date1));

        container.insert(val_id1, val_obj1);

        auto keys    = container.keys();
        auto objects = container.objects();

        EXPECT_EQ(keys.size(), 1);
        EXPECT_EQ(objects.size(), 1);
        EXPECT_EQ(keys.size(), objects.size());

        // Verify the keys and objects correspond
        EXPECT_TRUE(container.contains(*keys[0]));
    }

    // Test 6: Reserve functionality
    {
        any_container container;
        container.reserve(100);

        // Should still be empty after reserve
        EXPECT_EQ(container.size(), 0);
        EXPECT_TRUE(container.keys().empty());
        EXPECT_TRUE(container.objects().empty());
    }

    // Test 7: Operator[] access
    {
        any_container container;
        auto          valuation_date = year_month_day(2023, 9, 3).to_datetime();
        auto          val_id         = any_id(util::make_ptr_const<valuation_datetime_id>());
        auto val_obj = any_object(util::make_ptr_const<valuation_datetime>(valuation_date));

        container.insert(val_id, val_obj);

        // Test non-const operator[]
        auto& retrieved_obj = container[val_id];
        EXPECT_EQ(retrieved_obj.index(), val_obj.index());

        // Test const operator[]
        const auto& const_container     = container;
        const auto& const_retrieved_obj = const_container[val_id];
        EXPECT_EQ(const_retrieved_obj.index(), val_obj.index());
    }

    // Test 8: Multiple insertions and key/object consistency
    {
        any_container           container;
        std::vector<any_id>     test_ids;
        std::vector<any_object> test_objects;

        // Insert multiple objects
        for (int i = 0; i < 5; ++i)
        {
            auto valuation_date = year_month_day(2023, 9, 3 + i).to_datetime();
            auto val_id         = any_id(util::make_ptr_const<valuation_datetime_id>());
            auto val_obj = any_object(util::make_ptr_const<valuation_datetime>(valuation_date));

            // Only insert if not already present (valuation_datetime_id might be the same)
            if (!container.contains(val_id))
            {
                container.insert(val_id, val_obj);
                test_ids.push_back(val_id);
                test_objects.push_back(val_obj);
            }
        }

        auto keys    = container.keys();
        auto objects = container.objects();

        EXPECT_EQ(keys.size(), objects.size());
        EXPECT_EQ(container.size(), keys.size());

        // Verify all inserted keys are present
        for (const auto& key : keys)
        {
            EXPECT_TRUE(container.contains(*key));
        }
    }

    END_LOG_TO_FILE_NAME(AnyContainer);
    END_TEST();
}
