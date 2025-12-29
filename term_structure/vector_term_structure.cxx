
#include "term_structure/vector_term_structure.h"

namespace quarisma
{
void vector_term_structure::validate() const
{
    QUARISMA_CHECK_DEBUG(x_.size() == y_.size(), "The term structure should have the same size");
    QUARISMA_CHECK_DEBUG(!x_.empty(), "Term structure cannot be empty");

    const auto size = x_.size();

    if (size > 1)
    {
        for (size_t i = 1; i < size; ++i)
        {
            QUARISMA_CHECK_DEBUG(x_[i] > x_[i - 1], "Dates must be strictly increasing");
        }
    }
}
}  // namespace quarisma
