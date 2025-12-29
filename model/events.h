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

#include <limits>
#include <vector>

#include "UtilModule.h"
#include "common/macros.h"
#include "common/pointer.h"
#include "common/serialization_macros.h"
#include "date/datetime.h"
#include "util/flat_hash.h"

namespace quarisma
{

class UTIL_VISIBILITY events
{
public:
    using const_iterator = typename std::vector<datetime>::const_iterator;

    events(std::vector<datetime> dates, std::vector<double> weights)
        : event_dates_(std::move(dates)), event_weights_(std::move(weights))
    {
        initialize();
    }

    events()  = default;
    ~events() = default;

    const std::vector<double>&   event_weights() const noexcept { return event_weights_; }
    const std::vector<datetime>& event_dates() const noexcept { return event_dates_; }

    // Member functions
    QUARISMA_FORCE_INLINE void add_event(const datetime& date, double weight)
    {
        event_dates_.push_back(date);
        event_weights_.push_back(weight);
    }

    QUARISMA_FORCE_INLINE void clear()
    {
        event_dates_.clear();
        event_weights_.clear();
    }

    QUARISMA_FORCE_INLINE size_t size() const noexcept { return event_dates_.size(); }

    QUARISMA_FORCE_INLINE bool empty() const noexcept { return event_dates_.empty(); }

    // Get event at specific index
    QUARISMA_FORCE_INLINE std::pair<datetime, double> get_event(size_t index) const
    {
        if (index >= event_dates_.size())
        {
            throw std::out_of_range("Index out of range");
        }
        return {event_dates_[index], event_weights_[index]};
    }

    // Remove event at specific index
    QUARISMA_FORCE_INLINE void remove_event(size_t index)
    {
        if (index >= event_dates_.size())
        {
            throw std::out_of_range("Index out of range");
        }
        event_dates_.erase(event_dates_.begin() + index);
        event_weights_.erase(event_weights_.begin() + index);
    }

    // Sort events by date
    UTIL_API void sort_by_date();

    // Get range of events between two dates
    events get_range(const datetime& start, const datetime& end) const
    {
        events result;
        for (size_t i = 0; i < event_dates_.size(); ++i)
        {
            if (event_dates_[i] >= start && event_dates_[i] <= end)
            {
                result.add_event(event_dates_[i], event_weights_[i]);
            }
        }
        return result;
    }

#ifndef __QUARISMA_WRAP__

    const_iterator begin() const { return event_dates_.begin(); }
    const_iterator end() const { return event_dates_.end(); }

#endif  // !1

    // Capacity management
    void reserve(size_t capacity)
    {
        event_dates_.reserve(capacity);
        event_weights_.reserve(capacity);
    }

    void shrink_to_fit()
    {
        event_dates_.shrink_to_fit();
        event_weights_.shrink_to_fit();
    }

private:
    void          validate() const;
    UTIL_API void initialize();
    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, events, event_dates_, event_weights_)

    std::vector<datetime> event_dates_;
    std::vector<double>   event_weights_;
};

}  // namespace quarisma