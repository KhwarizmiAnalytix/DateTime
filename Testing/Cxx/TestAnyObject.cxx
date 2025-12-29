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

#include "common/any_object.h"
#include "common/valuation_datetime.h"
#include "date/datetime.h"
#include "date/year_month_day.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, AnyObject)
{
    START_LOG_TO_FILE_NAME(AnyObject);

    // Test 1: Default constructor
    {
        any_object obj;
        EXPECT_EQ(obj.index(), 0);  // Should default to first variant type
    }

    // Test 2: Constructor with life_cycle_data (valuation_datetime)
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(std::move(val_datetime_ptr));
        EXPECT_EQ(obj.index(), 0);  // valuation_datetime index

        auto retrieved = obj.get<valuation_datetime>();
        EXPECT_NE(retrieved, nullptr);
    }

    // Test 3: Constructor with const reference
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(val_datetime_ptr);
        EXPECT_EQ(obj.index(), 0);

        auto retrieved = obj.get<valuation_datetime>();
        EXPECT_NE(retrieved, nullptr);
    }

    // Test 4: get() method with correct type
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(val_datetime_ptr);

        auto retrieved = obj.get<valuation_datetime>();
        EXPECT_NE(retrieved, nullptr);

        // Verify the data is correct
        EXPECT_EQ(retrieved->valuation_date(), valuation_date);
    }

    // Test 5: get() method with base type
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(val_datetime_ptr);

        // Get as base type
        auto retrieved_base = obj.get<market_data>();
        EXPECT_NE(retrieved_base, nullptr);

        // Should be able to cast back to derived type
        auto retrieved_derived =
            std::dynamic_pointer_cast<const valuation_datetime>(retrieved_base);
        EXPECT_NE(retrieved_derived, nullptr);
        EXPECT_EQ(retrieved_derived->valuation_date(), valuation_date);
    }

    // Test 6: get() method with object_data base
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(val_datetime_ptr);

        // Get as object_data (most base type)
        auto retrieved = obj.get();
        EXPECT_NE(retrieved, nullptr);
    }

    // Test 7: index() method consistency
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj1(val_datetime_ptr);
        any_object obj2(val_datetime_ptr);

        EXPECT_EQ(obj1.index(), obj2.index());
        EXPECT_EQ(obj1.index(), 0);  // market_data index
    }

    // Test 8: Copy and move semantics
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj1(val_datetime_ptr);

        // Copy constructor
        any_object obj2(obj1);
        EXPECT_EQ(obj1.index(), obj2.index());

        auto retrieved1 = obj1.get<valuation_datetime>();
        auto retrieved2 = obj2.get<valuation_datetime>();
        EXPECT_NE(retrieved1, nullptr);
        EXPECT_NE(retrieved2, nullptr);
        EXPECT_EQ(retrieved1->valuation_date(), retrieved2->valuation_date());

        // Move constructor
        any_object obj3(std::move(obj1));
        EXPECT_EQ(obj2.index(), obj3.index());

        auto retrieved3 = obj3.get<valuation_datetime>();
        EXPECT_NE(retrieved3, nullptr);
        EXPECT_EQ(retrieved2->valuation_date(), retrieved3->valuation_date());
    }

    // Test 9: Assignment operators
    {
        auto valuation_date1 = year_month_day(2023, 9, 3).to_datetime();
        auto valuation_date2 = year_month_day(2023, 9, 4).to_datetime();

        auto val_datetime_ptr1 = util::make_ptr_const<valuation_datetime>(valuation_date1);
        auto val_datetime_ptr2 = util::make_ptr_const<valuation_datetime>(valuation_date2);

        any_object obj1(val_datetime_ptr1);
        any_object obj2(val_datetime_ptr2);

        // Copy assignment
        obj1 = obj2;
        EXPECT_EQ(obj1.index(), obj2.index());

        auto retrieved1 = obj1.get<valuation_datetime>();
        auto retrieved2 = obj2.get<valuation_datetime>();
        EXPECT_EQ(retrieved1->valuation_date(), retrieved2->valuation_date());
        EXPECT_EQ(retrieved1->valuation_date(), valuation_date2);

        // Move assignment
        auto       val_datetime_ptr3 = util::make_ptr_const<valuation_datetime>(valuation_date1);
        any_object obj3(val_datetime_ptr3);

        obj1                      = std::move(obj3);
        auto retrieved_after_move = obj1.get<valuation_datetime>();
        EXPECT_EQ(retrieved_after_move->valuation_date(), valuation_date1);
    }

    // Test 10: Error handling for incorrect type retrieval
    {
        auto valuation_date   = year_month_day(2023, 9, 3).to_datetime();
        auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);

        any_object obj(val_datetime_ptr);

        // This should work - correct type
        auto correct_retrieval = obj.get<valuation_datetime>();
        EXPECT_NE(correct_retrieval, nullptr);

        // Note: Testing incorrect type retrieval would require a different type
        // that's not compatible, but we need to be careful about what types are available
        // in the test environment. The get() method uses dynamic_cast which will
        // return nullptr for incompatible types.
    }

    // Test 11: Multiple object types consistency
    {
        std::vector<any_object> objects;

        // Create multiple objects of the same type
        for (int i = 0; i < 5; ++i)
        {
            auto valuation_date   = year_month_day(2023, 9, 3 + i).to_datetime();
            auto val_datetime_ptr = util::make_ptr_const<valuation_datetime>(valuation_date);
            objects.emplace_back(val_datetime_ptr);
        }

        // All should have the same index
        for (size_t i = 1; i < objects.size(); ++i)
        {
            EXPECT_EQ(objects[0].index(), objects[i].index());
        }

        // All should be retrievable as the correct type
        for (const auto& obj : objects)
        {
            auto retrieved = obj.get<valuation_datetime>();
            EXPECT_NE(retrieved, nullptr);
        }
    }

    END_LOG_TO_FILE_NAME(AnyObject);
    END_TEST();
}
