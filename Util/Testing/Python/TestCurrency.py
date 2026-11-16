from quarismamodules.test import Testing
from quarismamodules.Util import currency


class TestCurrency(Testing.quarismaTest):
    def testCurrencyCreation(self):
        """Test creation of currency objects"""
        # Test creating currencies with standard ISO codes
        usd = currency("USD")
        eur = currency("EUR")
        gbp = currency("GBP")
        jpy = currency("JPY")

        # Test currency properties
        self.assertEqual(usd.to_string(), "USD", "USD code should be 'USD'")
        self.assertEqual(eur.to_string(), "EUR", "EUR code should be 'EUR'")
        self.assertEqual(gbp.to_string(), "GBP", "GBP code should be 'GBP'")
        self.assertEqual(jpy.to_string(), "JPY", "JPY code should be 'JPY'")

    def testCurrencyComparison(self):
        """Test currency comparison operations"""
        usd1 = currency("USD")
        usd2 = currency("USD")
        eur = currency("EUR")

        # Test equality
        self.assertEqual(
            usd1.ccy(), usd2.ccy(), "Same currency objects should be equal"
        )
        self.assertNotEqual(
            usd1.ccy(), eur.ccy(), "Different currency objects should not be equal"
        )

        # Test string representation
        # self.assertEqual(str(usd1), "USD", "String representation should be the currency code")
        # self.assertEqual(str(eur), "EUR", "String representation should be the currency code")

    def testCurrencyValidation(self):
        """Test currency validation"""
        # Create currencies and check if they're valid
        usd = currency("USD")
        eur = currency("EUR")
        gbp = currency("GBP")

        # Test valid currencies
        self.assertEqual(usd.ccy(), "USD", "USD should be a valid currency code")
        self.assertEqual(eur.ccy(), "EUR", "EUR should be a valid currency code")
        self.assertEqual(gbp.ccy(), "GBP", "GBP should be a valid currency code")

        # Test invalid currency (should not throw an exception)
        invalid = currency("XYZ")
        self.assertEqual(invalid.ccy(), "XYZ", "Should accept any code")

    # def testCurrencyTrivia(self):
    # """Test currency trivia information"""
    # usd = currency("USD")
    # eur = currency("EUR")
    # gbp = currency("GBP")
    # jpy = currency("JPY")

    # # Test country names
    # self.assertEqual(usd.country(), "UNITED STATES", "USD country should be UNITED STATES")
    # self.assertEqual(eur.country(), "EUROPEAN UNION", "EUR country should be EUROPEAN UNION")
    # self.assertEqual(gbp.country(), "UNITED KINGDOM", "GBP country should be UNITED KINGDOM")
    # self.assertEqual(jpy.country(), "JAPAN", "JPY country should be JAPAN")

    # # Test currency names
    # self.assertEqual(usd.name(), "US Dollar", "USD name should be US Dollar")
    # self.assertEqual(eur.name(), "Euro", "EUR name should be Euro")
    # self.assertEqual(gbp.name(), "Pound Sterling", "GBP name should be Pound Sterling")
    # self.assertEqual(jpy.name(), "Yen", "JPY name should be Yen")


if __name__ == "__main__":
    Testing.main([(TestCurrency, "test")])
