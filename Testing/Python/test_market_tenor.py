# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Market labels retain their type when passed through the Python binding."""

from datetime import date

import pytest

from .conftest import kdt


def test_contract_and_named_month() -> None:
    contract = kdt.MarketTenor("dec27")
    assert contract == kdt.MarketTenor("Z27")
    assert contract.kind() == kdt.MarketTenorKind.FUTURE
    assert contract.year() == 2027
    assert contract.month() == 12
    assert kdt.MarketTenor("BOCT").month_boundary(2027) == date(2027, 10, 1)
    assert kdt.MarketTenor("EOCT").month_boundary(2027) == date(2027, 10, 31)
    for label in ("OCT", "BOCT27", "EOCT27"):
        with pytest.raises(ValueError):
            kdt.MarketTenor(label)


def test_meeting_date() -> None:
    days = [date(2027, 2, 4), date(2027, 3, 18)]
    decisions = kdt.CalendarDates(days)
    assert kdt.MarketTenor("1ECB").meeting_date(days[0], 2, decisions) == days[1]


def test_spot_next() -> None:
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)
    friday = date(2027, 1, 8)
    spot = kdt.MarketTenor("SPOT").spot_date(friday, cal, 2)
    sn = kdt.MarketTenor("S/N")
    assert sn.settlement_start(friday, cal, 2) == spot == date(2027, 1, 12)
    assert sn.settlement_end(friday, cal, 2) == date(2027, 1, 13)
