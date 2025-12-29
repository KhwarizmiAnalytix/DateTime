#include "term_structure/surface_term_structure.h"

#include <utility>

#include "date/datetime_helper.h"
#include "util/exception.h"

namespace quarisma
{
//-----------------------------------------------------------------------------
surface_term_structure::surface_term_structure() = default;

//-----------------------------------------------------------------------------
surface_term_structure::surface_term_structure(
    std::vector<datetime> x, std::vector<datetime> y, matrix<double> z)
    : x_(std::move(x)), y_(std::move(y)), z_(std::move(z))
{
    initialize();
};

//-----------------------------------------------------------------------------
double surface_term_structure::at(const datetime& t1, const datetime& t2) const
{
    return z_[offset(t1, x_)][offset(t2, y_)];
}

//-----------------------------------------------------------------------------
void surface_term_structure::initialize()
{
    validate();
};

//-----------------------------------------------------------------------------
void surface_term_structure::validate()  // NOLINT
{
    QUARISMA_CHECK_DEBUG(!x_.empty() && !y_.empty(), "cordinate x_ and y_ are empty");
    QUARISMA_CHECK_DEBUG(
        x_.size() == z_.rows() && y_.size() == z_.columns(),
        "cordinate size x ",
        x_.size(),
        " must be equal to matrix rows ",
        z_.rows(),
        "cordinate size y",
        y_.size(),
        " must be equal to matrix columns ",
        z_.columns());
};

//-----------------------------------------------------------------------------
size_t surface_term_structure::offset(const datetime& t, const std::vector<datetime>& x)
{
    return datetime_helper::find_index(t, x, false);
}

//-----------------------------------------------------------------------------
QUARISMA_SERIALIZATION_METHODES(surface_term_structure);
}  // namespace quarisma
