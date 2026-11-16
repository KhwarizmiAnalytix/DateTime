#pragma once

#include <cstddef>
#include <vector>

#include "common/serialization_macros.h"
#include "date/datetime.h"
#include "date/datetime_helper.h"
#include "util/exception.h"

namespace quarisma
{
enum class term_structure_type
{
    LEFT,
    RIGHT
};

class vector_term_structure final
{
public:
    vector_term_structure(
        const std::vector<datetime>& x,
        const std::vector<double>&   y,
        term_structure_type          type = term_structure_type::LEFT)
        : x_(x), y_(y), type_(type)
    {
        initialize();
    };

    QUARISMA_NODISCARD inline double at(const datetime& t) const { return y_[offset(t)]; }

#ifndef __QUARISMA_WRAP__
    QUARISMA_NODISCARD inline double& at(const datetime& t) { return y_[offset(t)]; }
    QUARISMA_NODISCARD inline double  at(size_t i) const { return at(x_[i]); }

    QUARISMA_NODISCARD inline const std::vector<double>& ordinates() const noexcept { return y_; }
    QUARISMA_NODISCARD inline std::vector<double>&       ordinates() noexcept { return y_; }
    QUARISMA_NODISCARD inline const auto&                coordinates() const noexcept { return x_; }

    QUARISMA_NODISCARD inline size_t size() const noexcept { return x_.size(); }

    QUARISMA_NODISCARD inline bool empty() const noexcept { return x_.empty(); }

    QUARISMA_NODISCARD inline datetime front_date() const noexcept { return x_.front(); }

    QUARISMA_NODISCARD inline datetime back_date() const noexcept { return x_.back(); }

    QUARISMA_NODISCARD inline bool contains(const datetime& t) const noexcept
    {
        return t >= x_.front() && t <= x_.back();
    }

    QUARISMA_NODISCARD inline size_t next_date(const datetime& t) const noexcept
    {
        return datetime_helper::find_index(t, x_, true);
    }

    QUARISMA_NODISCARD inline size_t previous_date(const datetime& t) const noexcept
    {
        return datetime_helper::find_index(t, x_, false);
    }
#endif
private:
    void initialize() const { validate(); };

    UTIL_API void validate() const;

    vector_term_structure() = default;

    QUARISMA_SERIALIZATION_TEMPLATE(vector_term_structure, x, y, type);

    QUARISMA_NODISCARD size_t offset(const datetime& t) const noexcept
    {
        return datetime_helper::find_index(t, x_, quarisma::term_structure_type::RIGHT == type_);
    }

    std::vector<datetime> x_{};
    std::vector<double>   y_{};
    term_structure_type   type_;
};

}  // namespace quarisma
