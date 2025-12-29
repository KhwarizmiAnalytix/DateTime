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

#include <chrono>
#include <cstddef>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "common/macros.h"
#include "date/datetime.h"
#include "date/tenor.h"
#include "date/year_month_day.h"
#include "util/hash_util.h"
#include "util/logger.h"
#include "quarismaTest.h"

using namespace quarisma;

// Helper function to count bits set in a number
int count_bits_set(std::size_t n)
{
    int count = 0;
    while (n)
    {
        count += n & 1;
        n >>= 1;
    }
    return count;
}

// Helper function to calculate bit difference between two hash values
int bit_difference(std::size_t h1, std::size_t h2)
{
    return count_bits_set(h1 ^ h2);
}

QUARISMATEST(Util, HashDistribution)
{
    START_LOG_TO_FILE_NAME(HashDistribution);

    // Test datetime hash distribution
    {
        QUARISMA_LOG(INFO, "Testing datetime hash distribution");

        // Test 1: Consecutive days
        {
            QUARISMA_LOG(INFO, "Testing hash distribution for consecutive days");

            // Generate a set of dates (1000 consecutive days)
            std::vector<datetime> dates;
            dates.reserve(1000);

            for (int i = 0; i < 1000; ++i)
            {
                dates.push_back(datetime(40000.0 + i));
            }

            // Compute hashes
            std::vector<std::size_t> hashes;
            hashes.reserve(dates.size());

            for (const auto& date : dates)
            {
                hashes.push_back(std::hash<datetime>()(date));
            }

            // Count unique hashes (should be close to dates.size() for a good hash function)
            std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
            double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / dates.size();

            QUARISMA_LOGF(
                INFO,
                "Uniqueness ratio for consecutive days: %f (higher is better, should be close to "
                "1.0)",
                uniqueness_ratio);
            EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness

            // Test avalanche effect (small changes in input should cause large changes in output)
            int total_bit_diff = 0;
            int count          = 0;

            for (size_t i = 0; i < hashes.size() - 1; ++i)
            {
                int diff = bit_difference(hashes[i], hashes[i + 1]);
                total_bit_diff += diff;
                count++;
            }

            double avg_bit_diff = static_cast<double>(total_bit_diff) / count;
            double expected_bit_diff =
                sizeof(std::size_t) * 8 / 2.0;  // On average, half the bits should differ

            QUARISMA_LOGF(
                INFO,
                "Average bit difference for consecutive days: %f (should be close to %f for good "
                "avalanche)",
                avg_bit_diff,
                expected_bit_diff);
            EXPECT_GT(avg_bit_diff, expected_bit_diff * 0.05);  // Should be at least 5% of expected
        }

        // Test 2: Same day of month across different months
        {
            QUARISMA_LOG(
                INFO, "Testing hash distribution for same day of month across different months");

            // Generate a set of dates (15th of each month for 100 months)
            std::vector<datetime> dates;
            dates.reserve(100);

            // Start with a known date (e.g., January 15, 2020)
            year_month_day start_date(2020, 1, 15);
            datetime       base_date = start_date.to_datetime();

            for (int i = 0; i < 100; ++i)
            {
                // Add approximately 30 days for each month
                dates.push_back(datetime(base_date.as_float() + i * 30.0));
            }

            // Compute hashes
            std::vector<std::size_t> hashes;
            hashes.reserve(dates.size());

            for (const auto& date : dates)
            {
                hashes.push_back(std::hash<datetime>()(date));
            }

            // Count unique hashes
            std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
            double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / dates.size();

            QUARISMA_LOGF(
                INFO,
                "Uniqueness ratio for same day of month: %f (higher is better, should be close to "
                "1.0)",
                uniqueness_ratio);
            EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness
        }

        // Test 3: End of month dates
        {
            QUARISMA_LOG(INFO, "Testing hash distribution for end of month dates");

            // Generate a set of end-of-month dates for 100 months
            std::vector<datetime> dates;
            dates.reserve(100);

            // Start with a known date (e.g., January 31, 2020)
            year_month_day start_date(2020, 1, 31);
            datetime       base_date = start_date.to_datetime();

            for (int i = 0; i < 100; ++i)
            {
                // Add approximately 30 days for each month
                dates.push_back(datetime(base_date.as_float() + i * 30.0));
            }

            // Compute hashes
            std::vector<std::size_t> hashes;
            hashes.reserve(dates.size());

            for (const auto& date : dates)
            {
                hashes.push_back(std::hash<datetime>()(date));
            }

            // Count unique hashes
            std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
            double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / dates.size();

            QUARISMA_LOGF(
                INFO,
                "Uniqueness ratio for end of month dates: %f (higher is better, should be close to "
                "1.0)",
                uniqueness_ratio);
            EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness
        }

        // Test 4: Performance comparison
        {
            QUARISMA_LOG(INFO, "Testing performance of datetime hash function");

            // Generate a large set of dates
            std::vector<datetime> dates;
            dates.reserve(10000);

            for (int i = 0; i < 10000; ++i)
            {
                dates.push_back(datetime(40000.0 + i * 0.1));
            }

            // Measure time to compute hashes
            auto start_time = std::chrono::high_resolution_clock::now();

            std::size_t hash_sum = 0;
            for (const auto& date : dates)
            {
                hash_sum += std::hash<datetime>()(date);
            }

            auto end_time = std::chrono::high_resolution_clock::now();
            auto duration =
                std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

            QUARISMA_LOGF(
                INFO,
                "Time to hash 10,000 dates: %lld microseconds (hash_sum: %zu to prevent "
                "optimization)",
                duration.count(),
                hash_sum);
        }
    }

    // Test tenor hash distribution
    {
        QUARISMA_LOG(INFO, "Testing tenor hash distribution");

        // Generate a set of tenors
        std::vector<tenor> tenors;
        tenors.reserve(100);

        for (int i = 1; i <= 10; ++i)
        {
            tenors.push_back(tenor(i, tenor_unit_enum::DAY));
            tenors.push_back(tenor(i, tenor_unit_enum::WEEK));
            tenors.push_back(tenor(i, tenor_unit_enum::MONTH));
            tenors.push_back(tenor(i, tenor_unit_enum::YEAR));
            tenors.push_back(tenor(i, tenor_unit_enum::BUSINESS_DAY));
        }

        // Compute hashes
        std::vector<std::size_t> hashes;
        hashes.reserve(tenors.size());

        for (const auto& t : tenors)
        {
            hashes.push_back(std::hash<tenor>()(t));
        }

        // Count unique hashes
        std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
        double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / tenors.size();

        QUARISMA_LOGF(
            INFO,
            "Uniqueness ratio: %f (higher is better, should be close to 1.0)",
            uniqueness_ratio);
        EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness
    }

    // Test hash_pair function
    {
        QUARISMA_LOG(INFO, "Testing hash_pair function");

        // Generate pairs of values
        std::vector<std::pair<int, int>> pairs;
        pairs.reserve(100);

        for (int i = 0; i < 10; ++i)
        {
            for (int j = 0; j < 10; ++j)
            {
                pairs.push_back(std::make_pair(i, j));
            }
        }

        // Compute hashes
        std::vector<std::size_t> hashes;
        hashes.reserve(pairs.size());

        for (const auto& p : pairs)
        {
            hashes.push_back(hash_pair(p));
        }

        // Count unique hashes
        std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
        double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / pairs.size();

        QUARISMA_LOGF(
            INFO,
            "Uniqueness ratio: %f (higher is better, should be close to 1.0)",
            uniqueness_ratio);
        EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness

        // Test that hash_pair(a,b) != hash_pair(b,a) for a != b
        for (int i = 0; i < 10; ++i)
        {
            for (int j = 0; j < 10; ++j)
            {
                if (i != j)
                {
                    std::size_t h1 = hash_pair(i, j);
                    std::size_t h2 = hash_pair(j, i);
                    EXPECT_NE(h1, h2);
                }
            }
        }
    }

    // Test date-tenor pair hash
    {
        QUARISMA_LOG(INFO, "Testing date-tenor pair hash");

        // Generate date-tenor pairs
        std::vector<std::pair<datetime, tenor>> pairs;
        pairs.reserve(100);

        for (int i = 0; i < 10; ++i)
        {
            datetime dt(40000.0 + i);
            pairs.push_back(std::make_pair(dt, tenor(1, tenor_unit_enum::DAY)));
            pairs.push_back(std::make_pair(dt, tenor(1, tenor_unit_enum::WEEK)));
            pairs.push_back(std::make_pair(dt, tenor(1, tenor_unit_enum::MONTH)));
            pairs.push_back(std::make_pair(dt, tenor(1, tenor_unit_enum::YEAR)));
            pairs.push_back(std::make_pair(dt, tenor(1, tenor_unit_enum::BUSINESS_DAY)));
        }

        // Compute hashes
        std::vector<std::size_t> hashes;
        hashes.reserve(pairs.size());

        for (const auto& p : pairs)
        {
            hashes.push_back(std::hash<std::pair<datetime, tenor>>()(p));
        }

        // Count unique hashes
        std::unordered_set<std::size_t> unique_hashes(hashes.begin(), hashes.end());
        double uniqueness_ratio = static_cast<double>(unique_hashes.size()) / pairs.size();

        QUARISMA_LOGF(
            INFO,
            "Uniqueness ratio: %f (higher is better, should be close to 1.0)",
            uniqueness_ratio);
        EXPECT_GT(uniqueness_ratio, 0.95);  // Expect at least 95% uniqueness
    }

    // Test hash_combine function
    {
        QUARISMA_LOG(INFO, "Testing hash_combine function");

        // Test that hash_combine produces different results for different inputs
        std::unordered_set<std::size_t> hashes;

        for (int i = 0; i < 100; ++i)
        {
            std::size_t seed = 0;
            hash_combine(seed, i);
            hashes.insert(seed);
        }

        EXPECT_EQ(hashes.size(), 100);

        for (int i = 0; i < 10; ++i)
        {
            for (int j = 0; j < 10; ++j)
            {
                if (i != j)
                {
                    std::size_t seed1 = 0;
                    hash_combine(seed1, i);
                    hash_combine(seed1, j);

                    std::size_t seed2 = 0;
                    hash_combine(seed2, j);
                    hash_combine(seed2, i);

                    EXPECT_NE(seed1, seed2);
                }
            }
        }
    }

    // Test specialized hash_values function for size_t
    {
        QUARISMA_LOG(INFO, "Testing specialized hash_values function for size_t");

        // Test with two size_t values
        std::size_t h1 = 12345;
        std::size_t h2 = 67890;

        // Using the specialized version
        std::size_t combined1 = hash_values(h1, h2);

        // Using the general version with std::hash
        std::size_t seed = h1;
        hash_combine(seed, h2);
        std::size_t combined2 = seed;

        // The specialized version should produce the same result as the general version
        EXPECT_EQ(combined1, combined2);

        // Test with three size_t values
        std::size_t h3 = 13579;

        // Using the specialized version
        std::size_t combined3 = hash_values(h1, h2, h3);

        // Using the general version with std::hash
        seed = h1;
        hash_combine(seed, h2);
        hash_combine(seed, h3);
        std::size_t combined4 = seed;

        // The specialized version should produce the same result as the general version
        EXPECT_EQ(combined3, combined4);

        // Test that hash_values is sensitive to order
        EXPECT_NE(hash_values(h1, h2, h3), hash_values(h1, h3, h2));
        EXPECT_NE(hash_values(h1, h2, h3), hash_values(h2, h1, h3));
        EXPECT_NE(hash_values(h1, h2, h3), hash_values(h2, h3, h1));
        EXPECT_NE(hash_values(h1, h2, h3), hash_values(h3, h1, h2));
        EXPECT_NE(hash_values(h1, h2, h3), hash_values(h3, h2, h1));

        // Test performance
        auto start_time = std::chrono::high_resolution_clock::now();

        std::size_t hash_sum = 0;
        for (int i = 0; i < 1000000; ++i)
        {
            hash_sum += hash_values(
                static_cast<std::size_t>(i),
                static_cast<std::size_t>(i + 1),
                static_cast<std::size_t>(i + 2));
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration =
            std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

        QUARISMA_LOGF(
            INFO,
            "Time to compute 1,000,000 specialized hash_values: %lld microseconds (hash_sum: %zu "
            "to prevent optimization)",
            duration.count(),
            hash_sum);

        // Compare with general version
        start_time = std::chrono::high_resolution_clock::now();

        hash_sum = 0;
        for (int i = 0; i < 1000000; ++i)
        {
            std::size_t seed = static_cast<std::size_t>(i);
            hash_combine(seed, static_cast<std::size_t>(i + 1));
            hash_combine(seed, static_cast<std::size_t>(i + 2));
            hash_sum += seed;
        }

        end_time = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

        QUARISMA_LOGF(
            INFO,
            "Time to compute 1,000,000 general hash_values: %lld microseconds (hash_sum: %zu to "
            "prevent optimization)",
            duration.count(),
            hash_sum);
    }

    // Test specialized hash_combine function for size_t
    {
        QUARISMA_LOG(INFO, "Testing specialized hash_combine function for size_t");

        // Test with two size_t values
        std::size_t h1 = 12345;
        std::size_t h2 = 67890;

        // Using the specialized version
        std::size_t seed1 = h1;
        hash_combine(seed1, h2);

        // Using the general version with std::hash
        std::size_t seed2 = h1;
        seed2 ^= h2 + 0x9e3779b9 + (seed2 << 6) + (seed2 >> 2);

        // The specialized version should produce the same result as the general version
        EXPECT_EQ(seed1, seed2);

        // Test performance
        auto start_time = std::chrono::high_resolution_clock::now();

        std::size_t hash_sum = 0;
        for (int i = 0; i < 1000000; ++i)
        {
            std::size_t seed = static_cast<std::size_t>(i);
            hash_combine(seed, static_cast<std::size_t>(i + 1));
            hash_sum += seed;
        }

        auto end_time = std::chrono::high_resolution_clock::now();
        auto duration =
            std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

        QUARISMA_LOGF(
            INFO,
            "Time to compute 1,000,000 specialized hash_combine: %lld microseconds (hash_sum: %zu "
            "to prevent optimization)",
            duration.count(),
            hash_sum);

        // Compare with general version using std::hash
        start_time = std::chrono::high_resolution_clock::now();

        hash_sum = 0;
        for (int i = 0; i < 1000000; ++i)
        {
            std::size_t seed = static_cast<std::size_t>(i);
            seed ^= static_cast<std::size_t>(i + 1) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
            hash_sum += seed;
        }

        end_time = std::chrono::high_resolution_clock::now();
        duration = std::chrono::duration_cast<std::chrono::microseconds>(end_time - start_time);

        QUARISMA_LOGF(
            INFO,
            "Time to compute 1,000,000 general hash_combine with std::hash: %lld microseconds "
            "(hash_sum: %zu to prevent optimization)",
            duration.count(),
            hash_sum);
    }

    END_LOG_TO_FILE_NAME(HashDistribution);
    END_TEST();
}
