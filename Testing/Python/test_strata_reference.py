# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Results of OpenGamma Strata, the same files the C++ tests use, through Python."""

from __future__ import annotations

import sys
from collections.abc import Callable

import pytest

from .conftest import day, day_count, kdt, strata_rows

DAY_COUNTS = strata_rows("day_counts.inc", "STRATA_DCF")
BUSINESS_DAYS = strata_rows("business_days.inc", "STRATA_BDC")


def test_all_rows_are_read() -> None:
    assert (len(DAY_COUNTS), len(BUSINESS_DAYS)) == (3900, 10780)


@pytest.mark.parametrize("convention", sorted({r[0] for r in DAY_COUNTS}))
def test_day_count(
    convention: str,
    strata_calendars: dict[str, object],
    register: Callable[[str, object], object],
) -> None:
    for name, calendar in strata_calendars.items():
        register(name, calendar)
    for name, calendar, start, end, expected in DAY_COUNTS:
        if name == convention:
            rule = day_count(name, calendar)
            tolerance = 32 * sys.float_info.epsilon * max(1.0, abs(float(expected)))
            assert rule.fraction(day(start), day(end)) == pytest.approx(
                float(expected), rel=0, abs=tolerance
            ), (calendar, start, end)


@pytest.mark.parametrize("convention", sorted({r[0] for r in BUSINESS_DAYS}))
def test_business_day_convention(
    convention: str,
    strata_calendars: dict[str, object],
    register: Callable[[str, object], object],
) -> None:
    rules = {}
    for name, calendar in strata_calendars.items():
        register(name, calendar)
        text = convention if convention == "UNADJUSTED" else f"{convention},{name}"
        rules[name] = kdt.BusinessDayConvention.from_string(text)
    for name, calendar, given, expected in BUSINESS_DAYS:
        if name == convention:
            assert rules[calendar].adjust(day(given)) == day(expected), (
                calendar,
                given,
            )
