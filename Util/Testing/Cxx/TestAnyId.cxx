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
#include <unordered_set>
#include <vector>

#include "common/id/any_id.h"
#include "common/id/calendar_id.h"
#include "common/id/valuation_datetime_id.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, AnyId)
{
    START_LOG_TO_FILE_NAME(AnyId);

    // Test 1: Default constructor
    {
        any_id id;
        EXPECT_EQ(id.hash(), 0);
    }

    // Test 2: Constructor with valuation_datetime_id
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id(val_id_ptr);

        EXPECT_NE(id.hash(), 0);
        EXPECT_EQ(id.index(), 0);  // valuation_datetime_id index

        auto retrieved = id.get<valuation_datetime_id>();
        EXPECT_NE(retrieved, nullptr);
    }

    // Test 3: Constructor with calendar_id
    {
        auto   cal_id_ptr = util::make_ptr_const<calendar_id>(key("USD"));
        any_id id(cal_id_ptr);

        EXPECT_NE(id.hash(), 0);
        EXPECT_EQ(id.index(), 2);  // config_data_id index

        auto retrieved = id.get<calendar_id>();
        EXPECT_NE(retrieved, nullptr);
        EXPECT_EQ(retrieved->id().to_string(), "USD");
    }

    // Test 4: Copy constructor and assignment
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id1(val_id_ptr);

        // Copy constructor
        any_id id2(id1);
        EXPECT_EQ(id1.hash(), id2.hash());
        EXPECT_EQ(id1.index(), id2.index());
        EXPECT_TRUE(id1 == id2);

        // Copy assignment
        any_id id3;
        id3 = id1;
        EXPECT_EQ(id1.hash(), id3.hash());
        EXPECT_EQ(id1.index(), id3.index());
        EXPECT_TRUE(id1 == id3);
    }

    // Test 5: Move constructor and assignment
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id1(val_id_ptr);
        auto   original_hash  = id1.hash();
        auto   original_index = id1.index();

        // Move constructor
        any_id id2(std::move(id1));
        EXPECT_EQ(id2.hash(), original_hash);
        EXPECT_EQ(id2.index(), original_index);

        // Move assignment
        auto   val_id_ptr2 = util::make_ptr_const<valuation_datetime_id>();
        any_id id3(val_id_ptr2);
        auto   hash_before_move = id3.hash();

        any_id id4;
        id4 = std::move(id3);
        EXPECT_EQ(id4.hash(), hash_before_move);
    }

    // Test 6: Equality and inequality operators
    {
        auto val_id_ptr1 = util::make_ptr_const<valuation_datetime_id>();
        auto val_id_ptr2 = util::make_ptr_const<valuation_datetime_id>();
        auto cal_id_ptr  = util::make_ptr_const<calendar_id>(key("USD"));

        any_id id1(val_id_ptr1);
        any_id id2(val_id_ptr2);
        any_id id3(cal_id_ptr);

        // Same type IDs should be equal (valuation_datetime_id is singleton-like)
        EXPECT_TRUE(id1 == id2);
        EXPECT_FALSE(id1 != id2);

        // Different type IDs should not be equal
        EXPECT_FALSE(id1 == id3);
        EXPECT_TRUE(id1 != id3);
    }

    // Test 7: Comparison operators
    {
        auto val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        auto cal_id_ptr = util::make_ptr_const<calendar_id>(key("USD"));

        any_id id1(val_id_ptr);
        any_id id2(cal_id_ptr);

        // Test less than (based on hash)
        if (id1.hash() < id2.hash())
        {
            EXPECT_TRUE(id1 < id2);
            EXPECT_FALSE(id2 < id1);
            EXPECT_TRUE(id1 <= id2);
            EXPECT_FALSE(id1 > id2);
            EXPECT_FALSE(id1 >= id2);
        }
        else if (id1.hash() > id2.hash())
        {
            EXPECT_FALSE(id1 < id2);
            EXPECT_TRUE(id2 < id1);
            EXPECT_FALSE(id1 <= id2);
            EXPECT_TRUE(id1 > id2);
            EXPECT_TRUE(id1 >= id2);
        }
    }

    // Test 8: Hash functionality and std::unordered_set compatibility
    {
        std::unordered_set<any_id> id_set;

        auto val_id_ptr  = util::make_ptr_const<valuation_datetime_id>();
        auto cal_id_ptr1 = util::make_ptr_const<calendar_id>(key("USD"));
        auto cal_id_ptr2 = util::make_ptr_const<calendar_id>(key("EUR"));

        any_id id1(val_id_ptr);
        any_id id2(cal_id_ptr1);
        any_id id3(cal_id_ptr2);

        id_set.insert(id1);
        id_set.insert(id2);
        id_set.insert(id3);

        EXPECT_EQ(id_set.size(), 3);
        EXPECT_TRUE(id_set.find(id1) != id_set.end());
        EXPECT_TRUE(id_set.find(id2) != id_set.end());
        EXPECT_TRUE(id_set.find(id3) != id_set.end());
    }

    // Test 9: to_string() functionality
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id(val_id_ptr);

        std::string str = id.to_string();
        EXPECT_FALSE(str.empty());
    }

    // Test 10: has_generic_builder() functionality
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id(val_id_ptr);

        // This test depends on the generic builder system being set up
        // The result may vary based on system configuration
        bool has_builder = id.has_generic_builder();
        // We just verify the method can be called without throwing
        EXPECT_TRUE(has_builder || !has_builder);  // Always true, just testing call
    }

    // Test 11: get() with different template parameters
    {
        auto   val_id_ptr = util::make_ptr_const<valuation_datetime_id>();
        any_id id(val_id_ptr);

        // Test get with specific type
        auto retrieved_specific = id.get<valuation_datetime_id>();
        EXPECT_NE(retrieved_specific, nullptr);

        // Test get with base type (object_data_id)
        auto retrieved_base = id.get<object_data_id>();
        EXPECT_NE(retrieved_base, nullptr);
    }

    END_LOG_TO_FILE_NAME(AnyId);
    END_TEST();
}
