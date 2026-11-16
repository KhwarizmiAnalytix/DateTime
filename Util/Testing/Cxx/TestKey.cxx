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

#include <string>
#include <utility>

#include "common/key.h"
#include "common/macros.h"
#include "quarismaTest.h"

using namespace quarisma;

QUARISMATEST(Util, Key)
{
    START_LOG_TO_FILE_NAME(Key);

    std::string str = "m";

    quarisma::key k1(str);
    quarisma::key k2(std::move(str));

    EXPECT_EQ(k1, k2);

    EXPECT_EQ(k1.hash(), k2.hash());

    EXPECT_EQ(k1.to_string(), k2.to_string());

    EXPECT_TRUE(k1 == k2);

    quarisma::key k3;
    k3 = "l";

    EXPECT_TRUE(k3 != k2);

    quarisma::key::hash(k1, 12);

    END_LOG_TO_FILE_NAME(Key);
    END_TEST();
}
