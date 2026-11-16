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

#include "common/interpolator_datetime.h"

#include "interpolator/interpolator.h"
#include "interpolator/interpolator_composit.h"
#include "interpolator/interpolator_cubic_hermite.h"
#include "interpolator/interpolator_cubic_spline.h"
#include "interpolator/interpolator_flat.h"
#include "interpolator/interpolator_geometric.h"
#include "interpolator/interpolator_geometric_average.h"
#include "interpolator/interpolator_linear.h"
#include "interpolator/interpolator_linear_exponential.h"
#include "serialization.h"

namespace quarisma
{
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_cubic_spline_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_flat_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_cubic_hermite_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_geometric_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_geometric_average_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_linear_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_linear_exponential_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_dual_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_triple_double);
QUARISMA_REGISTER_DERIVED_SERIALIZATION(interpolator_average_double);
}  // namespace quarisma