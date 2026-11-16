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
#include <vector>

#include "TestingDataSerializer.h"
#include "common/currency_mapping_config.h"
#include "common/id/currency_rfr_mapping_id.h"
#include "util/logger.h"
#include "quarismaTest.h"

using namespace quarisma;

/**
 * @brief Test the currency-to-rate mapping functionality
 *
 * Tests the creation and serialization of currency-to-rate mappings
 * and verifies that the mappings are correct.
 */
QUARISMATEST(TestingUtil, CurrencyRateMapping)
{
    QUARISMA_LOG(INFO, "Testing currency-to-rate mappings...");

    // =========================================================================
    // Test Risk-Free Rate (RFR) Mapping
    // =========================================================================
    QUARISMA_LOG(INFO, "Testing currency-to-RFR mapping...");

    // Get the currency-to-RFR mapping
    ptr_const<currency_mapping_config> rfr_mapping = TestingDataSerializer::currencyRFRMapping();

    // Verify that the mapping was created successfully
    EXPECT_TRUE(rfr_mapping != nullptr);

    // Test major currencies - Risk-Free Rates (RFRs)
    EXPECT_EQ(rfr_mapping->value("USD"), "SOFR");
    EXPECT_EQ(rfr_mapping->value("EUR"), "ESTR");
    EXPECT_EQ(rfr_mapping->value("GBP"), "SONIA");
    EXPECT_EQ(rfr_mapping->value("JPY"), "TONA");
    EXPECT_EQ(rfr_mapping->value("CHF"), "SARON");
    EXPECT_EQ(rfr_mapping->value("AUD"), "AONIA");
    EXPECT_EQ(rfr_mapping->value("CAD"), "CORRA");

    // Test European currencies - Risk-Free Rates (RFRs)
    EXPECT_EQ(rfr_mapping->value("SEK"), "SWESTR");
    EXPECT_EQ(rfr_mapping->value("NOK"), "NOWA");
    EXPECT_EQ(rfr_mapping->value("DKK"), "DESTR");

    // Test Asian currencies - Risk-Free Rates (RFRs)
    EXPECT_EQ(rfr_mapping->value("SGD"), "SORA");
    EXPECT_EQ(rfr_mapping->value("HKD"), "HONIA");
    EXPECT_EQ(rfr_mapping->value("CNY"), "DR007");
    EXPECT_EQ(rfr_mapping->value("KRW"), "KONA");
    EXPECT_EQ(rfr_mapping->value("INR"), "INROIS");
    EXPECT_EQ(rfr_mapping->value("IDR"), "INDONIA");

    // Test other currencies - Risk-Free Rates (RFRs)
    EXPECT_EQ(rfr_mapping->value("NZD"), "NZIONA");
    EXPECT_EQ(rfr_mapping->value("BRL"), "BRONIA");
    EXPECT_EQ(rfr_mapping->value("RUB"), "RUONIA");
    EXPECT_EQ(rfr_mapping->value("MXN"), "FONDEO");
    EXPECT_EQ(rfr_mapping->value("ZAR"), "ZARONIA");
    EXPECT_EQ(rfr_mapping->value("TRY"), "TLREF");
    EXPECT_EQ(rfr_mapping->value("SAR"), "SAIBOR.RFR");

    // Test serialization by creating the mapping again
    ptr_const<currency_mapping_config> rfr_mapping2 = TestingDataSerializer::currencyRFRMapping();

    // Verify that the second mapping was created successfully
    EXPECT_TRUE(rfr_mapping2 != nullptr);

    // Verify that both mappings have the same values
    EXPECT_EQ(rfr_mapping->value("USD"), rfr_mapping2->value("USD"));
    EXPECT_EQ(rfr_mapping->value("EUR"), rfr_mapping2->value("EUR"));
    EXPECT_EQ(rfr_mapping->value("GBP"), rfr_mapping2->value("GBP"));

    QUARISMA_LOG(INFO, "Currency-to-RFR mapping test completed successfully");

    // =========================================================================
    // Test Interbank Offered Rate (IBOR) Mapping
    // =========================================================================
    QUARISMA_LOG(INFO, "Testing currency-to-IBOR mapping...");

    // Get the currency-to-IBOR mapping
    ptr_const<currency_mapping_config> ibor_mapping = TestingDataSerializer::currencyIBORMapping();

    // Verify that the mapping was created successfully
    EXPECT_TRUE(ibor_mapping != nullptr);

    // Test major currencies - Interbank Offered Rates (IBORs)
    EXPECT_EQ(ibor_mapping->value("USD"), "LIBOR.DISCARD");  // Being phased out
    EXPECT_EQ(ibor_mapping->value("EUR"), "EURIBOR");        // Still active
    EXPECT_EQ(ibor_mapping->value("GBP"), "LIBOR.DISCARD");  // Being phased out
    EXPECT_EQ(ibor_mapping->value("JPY"), "LIBOR.DISCARD");  // Being phased out
    EXPECT_EQ(ibor_mapping->value("CHF"), "LIBOR.DISCARD");  // Being phased out
    EXPECT_EQ(ibor_mapping->value("AUD"), "BBSW");           // Still active
    EXPECT_EQ(ibor_mapping->value("CAD"), "CDOR");           // Still active

    // Test European currencies - Interbank Offered Rates (IBORs)
    EXPECT_EQ(ibor_mapping->value("SEK"), "STIBOR");
    EXPECT_EQ(ibor_mapping->value("NOK"), "NIBOR");
    EXPECT_EQ(ibor_mapping->value("DKK"), "CIBOR");

    // Test Asian currencies - Interbank Offered Rates (IBORs)
    EXPECT_EQ(ibor_mapping->value("SGD"), "SOR.DISCARD");  // Being phased out
    EXPECT_EQ(ibor_mapping->value("HKD"), "HIBOR");        // Still active
    EXPECT_EQ(ibor_mapping->value("CNY"), "LPR");          // Still active
    EXPECT_EQ(ibor_mapping->value("KRW"), "KORIBOR");      // Still active
    EXPECT_EQ(ibor_mapping->value("INR"), "MIBOR");        // Still active
    EXPECT_EQ(ibor_mapping->value("IDR"), "JIBOR");        // Still active

    // Test other currencies - Interbank Offered Rates (IBORs)
    EXPECT_EQ(ibor_mapping->value("NZD"), "BKBM");
    EXPECT_EQ(ibor_mapping->value("BRL"), "CDI");
    EXPECT_EQ(ibor_mapping->value("RUB"), "MOSPRIME");
    EXPECT_EQ(ibor_mapping->value("MXN"), "TIIE");
    EXPECT_EQ(ibor_mapping->value("ZAR"), "JIBAR");
    EXPECT_EQ(ibor_mapping->value("TRY"), "TRLIBOR");
    EXPECT_EQ(ibor_mapping->value("SAR"), "SAIBOR");

    // Test serialization by creating the mapping again
    ptr_const<currency_mapping_config> ibor_mapping2 = TestingDataSerializer::currencyIBORMapping();

    // Verify that the second mapping was created successfully
    EXPECT_TRUE(ibor_mapping2 != nullptr);

    // Verify that both mappings have the same values
    EXPECT_EQ(ibor_mapping->value("USD"), ibor_mapping2->value("USD"));
    EXPECT_EQ(ibor_mapping->value("EUR"), ibor_mapping2->value("EUR"));
    EXPECT_EQ(ibor_mapping->value("GBP"), ibor_mapping2->value("GBP"));

    QUARISMA_LOG(INFO, "Currency-to-IBOR mapping test completed successfully");

    END_TEST();
}
