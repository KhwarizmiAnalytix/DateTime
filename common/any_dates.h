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

#pragma once

#include <map>
#include <set>
#include <stdexcept>
#include <type_traits>
#include <utility>  // for std::pair

#include "common/id/any_id.h"
#include "date/datetime.h"
#include "date/tenor.h"
#include "util/flat_hash.h"
#include "util/hash_util.h"

namespace std
{
template <>
struct hash<std::pair<quarisma::datetime, quarisma::tenor>>
{
    std::size_t operator()(const std::pair<quarisma::datetime, quarisma::tenor>& rhs) const noexcept
    {
        return quarisma::hash_pair(rhs);
    }
};
}  // namespace std

namespace quarisma
{
// Unified representation for all datetime-related data using separate collections
class UTIL_VISIBILITY any_dates
{
public:
    QUARISMA_FORCE_INLINE static size_t hash(const datetime& date)
    {
        return std::hash<datetime>()(date);
    };
    QUARISMA_FORCE_INLINE static size_t hash(const datetime& from, const datetime& to)
    {
        return datetime::pair_hash::hash<datetime, datetime>(std::make_pair(from, to));
    };
    QUARISMA_FORCE_INLINE static size_t hash(const datetime& date, const tenor& lag)
    {
        return datetime::pair_hash::hash<datetime, tenor>(std::make_pair(date, lag));
    };
    QUARISMA_FORCE_INLINE static size_t hash(const std::pair<datetime, datetime>& pair)
    {
        return datetime::pair_hash::hash<datetime, datetime>(pair);
    };
    QUARISMA_FORCE_INLINE static size_t hash(const std::pair<datetime, tenor>& pair)
    {
        return datetime::pair_hash::hash<datetime, tenor>(pair);
    };

    any_dates() = default;

    ~any_dates() = default;

    // Direct insertion methods - single date
    void insert(const any_id& key, const datetime& date) { date_collections_[key].insert(date); }

    // Direct insertion methods - insert range of dates
    template <typename Iterator>
    void insert(const any_id& key, Iterator begin, Iterator end)
    {
        date_collections_[key].insert(begin, end);
    }

    // Direct insertion methods - single date pair
    void insert(const any_id& key, const datetime& start_date, const datetime& end_date)
    {
        date_pair_collections_[key].insert(std::make_pair(start_date, end_date));
    }

    // Direct insertion methods - single date-tenor pair
    void insert(const any_id& key, const datetime& date, const tenor& t)
    {
        date_tenor_collections_[key].insert(std::make_pair(date, t));
    }

    // Direct insertion methods - multiple dates with same tenor
    void insert(const any_id& key, const quarisma_set<datetime>& dates, const tenor& t)
    {
        for (const auto& date : dates)
        {
            date_tenor_collections_[key].insert(std::make_pair(date, t));
        }
    }

    // Overload to handle vector of dates with same tenor
    void insert(const any_id& key, const std::vector<datetime>& dates, const tenor& t)
    {
        for (const auto& date : dates)
        {
            date_tenor_collections_[key].insert(std::make_pair(date, t));
        }
    }

    // Bulk insert methods still available for when collections already exist
    void insert(const any_id& key, const quarisma_set<datetime>& dates)
    {
        auto& collection = date_collections_[key];
        collection.insert(dates.begin(), dates.end());
    }

    void insert(const any_id& key, const quarisma_set<std::pair<datetime, datetime>>& date_pairs)
    {
        auto& collection = date_pair_collections_[key];
        collection.insert(date_pairs.begin(), date_pairs.end());
    }

    void insert(const any_id& key, const quarisma_set<std::pair<datetime, tenor>>& date_tenors)
    {
        auto& collection = date_tenor_collections_[key];
        collection.insert(date_tenors.begin(), date_tenors.end());
    }

    // Check if a key exists in any collection
    bool contains(const any_id& key) const
    {
        return date_collections_.find(key) != date_collections_.end() ||
               date_pair_collections_.find(key) != date_pair_collections_.end() ||
               date_tenor_collections_.find(key) != date_tenor_collections_.end();
    }

    // Check if a key exists in a specific collection
    bool contains_dates(const any_id& key) const
    {
        return date_collections_.find(key) != date_collections_.end();
    }

    bool contains_date_pairs(const any_id& key) const
    {
        return date_pair_collections_.find(key) != date_pair_collections_.end();
    }

    bool contains_date_tenors(const any_id& key) const
    {
        return date_tenor_collections_.find(key) != date_tenor_collections_.end();
    }

    // Check if a key exists in a specific collection
    const quarisma_map<any_id, quarisma_set<datetime>>& dates() const { return date_collections_; }

    const quarisma_map<any_id, quarisma_set<std::pair<datetime, datetime>>>& date_pairs() const
    {
        return date_pair_collections_;
    }

    const quarisma_map<any_id, quarisma_set<std::pair<datetime, tenor>>>& date_tenor_pairs() const
    {
        return date_tenor_collections_;
    }

    // Get dates with a specific tenor
    quarisma_set<datetime> dates_with_tenor(const any_id& key, const tenor& t) const
    {
        quarisma_set<datetime> result;

        auto it = date_tenor_collections_.find(key);

        if (it != date_tenor_collections_.end())
        {
            for (const auto& [date, tenor_val] : it->second)
            {
                if (tenor_val == t)
                {
                    result.insert(date);
                }
            }
        }

        return result;
    }

    // Access methods for different types
    const quarisma_set<datetime>& dates(const any_id& key) const
    {
        auto it = date_collections_.find(key);
        if (it != date_collections_.end())
        {
            return it->second;
        }
        throw std::out_of_range("Key not found in date collections");
    }

    const quarisma_set<std::pair<datetime, datetime>>& date_pairs(const any_id& key) const
    {
        auto it = date_pair_collections_.find(key);
        if (it != date_pair_collections_.end())
        {
            return it->second;
        }
        throw std::out_of_range("Key not found in date pair collections");
    }

    const quarisma_set<std::pair<datetime, tenor>>& date_tenor_pairs(const any_id& key) const
    {
        auto it = date_tenor_collections_.find(key);
        if (it != date_tenor_collections_.end())
        {
            return it->second;
        }
        throw std::out_of_range("Key not found in date tenor collections");
    }

    // Get all tenors for a specific key
    quarisma_set<tenor> tenors(const any_id& key) const
    {
        quarisma_set<tenor> result;

        auto it = date_tenor_collections_.find(key);

        if (it != date_tenor_collections_.end())
        {
            for (const auto& [date, tenor_val] : it->second)
            {
                result.insert(tenor_val);
            }
        }

        return result;
    }

    // Clear all data
    void clear()
    {
        date_collections_.clear();
        date_pair_collections_.clear();
        date_tenor_collections_.clear();
    }

    size_t size(const any_id& key) const
    {
        auto it1 = date_collections_.find(key);
        if (it1 != date_collections_.end())
        {
            return it1->second.size();
        }
        auto it2 = date_pair_collections_.find(key);
        if (it2 != date_pair_collections_.end())
        {
            return it2->second.size();
        }
        auto it3 = date_tenor_collections_.find(key);
        if (it3 != date_tenor_collections_.end())
        {
            return it3->second.size();
        }
        throw std::out_of_range("Key not found in date tenor collections");
    }

    // Get total number of entries
    size_t size() const
    {
        return date_collections_.size() + date_pair_collections_.size() +
               date_tenor_collections_.size();
    }

    // Get number of entries of each type
    size_t date_collections_size() const { return date_collections_.size(); }
    size_t date_pair_collections_size() const { return date_pair_collections_.size(); }
    size_t date_tenor_collections_size() const { return date_tenor_collections_.size(); }

private:
    UTIL_API void initialize();

    QUARISMA_SERIALIZATION_EXPORT(
        UTIL_API, any_dates, date_collections_, date_pair_collections_, date_tenor_collections_);

    quarisma_map<any_id, quarisma_set<datetime>>                      date_collections_;
    quarisma_map<any_id, quarisma_set<std::pair<datetime, datetime>>> date_pair_collections_;
    quarisma_map<any_id, quarisma_set<std::pair<datetime, tenor>>>    date_tenor_collections_;
};

}  // namespace quarisma