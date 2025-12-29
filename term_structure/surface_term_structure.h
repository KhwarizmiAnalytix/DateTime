#pragma once

#include <cstddef>
#include <vector>

#include "UtilModule.h"
#include "common/serialization_macros.h"
#include "date/datetime.h"
#include "terminals/matrix.h"

namespace quarisma
{
class surface_term_structure final
{
public:
    UTIL_API surface_term_structure(
        std::vector<datetime> x, std::vector<datetime> y, matrix<double> z);

    UTIL_API double at(const datetime& t1, const datetime& t2) const;

private:
    void validate();

    UTIL_API void initialize();

    UTIL_API surface_term_structure();

    QUARISMA_SERIALIZATION_EXPORT(UTIL_API, surface_term_structure, x, y, z);

    static size_t offset(const datetime& t, const std::vector<datetime>& x);

    std::vector<datetime> x_{};
    std::vector<datetime> y_{};
    matrix<double>        z_;
};
}  // namespace quarisma
