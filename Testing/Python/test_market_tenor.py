# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Market labels retain their type when passed through the Python binding."""

from datetime import date

import pytest

from .conftest import kdt


def test_contract_and_named_month() -> None:
    contract = kdt.MarketTenor("dec27")
    assert contract == kdt.MarketTenor("Z27")
    assert contract.year() == 2027
    assert contract.month() == 12
    assert kdt.MarketTenor("BOCT").month_boundary(2027) == date(2027, 10, 1)
    assert kdt.MarketTenor("EOCT").month_boundary(2027) == date(2027, 10, 31)
    for label in ("OCT", "BOCT27", "EOCT27"):
        with pytest.raises(ValueError):
            kdt.MarketTenor(label)


def test_spot_next() -> None:
    cal = kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY)
    friday = date(2027, 1, 8)
    spot = kdt.MarketTenor("SPOT").spot_date(friday, cal, 2)
    sn = kdt.MarketTenor("S/N")
    assert sn.settlement_start(friday, cal, 2) == spot == date(2027, 1, 12)
    assert sn.settlement_end(friday, cal, 2) == date(2027, 1, 13)


def test_policy_meeting_dates() -> None:
    decisions = kdt.CalendarDates(
        [date(2027, 2, 4), date(2027, 3, 18), date(2027, 4, 29)]
    )
    assert decisions.relative_date(date(2027, 2, 4), 1) == date(2027, 3, 18)
    assert decisions.nth_event(date(2027, 3, 1), -1) == date(2027, 2, 4)
    assert kdt.MarketTenor("2ECB").meeting_date(date(2027, 1, 1), 2, decisions) == date(
        2027, 3, 18
    )
    with pytest.raises(ValueError):
        kdt.CalendarDates([date(2027, 3, 18), date(2027, 2, 4)])
    with pytest.raises(IndexError):
        decisions.nth_event(date(2027, 1, 1), 4)
