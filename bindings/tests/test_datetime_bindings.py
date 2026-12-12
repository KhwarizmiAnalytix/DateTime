# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Run against the installed khwarizmi-datetime wheel: ``pytest bindings/tests``."""

from __future__ import annotations

import datetime as dt
import subprocess
import sys

import pytest

kdt = pytest.importorskip("khwarizmi.datetime")

REGISTER_AND_EXIT = """
import khwarizmi.datetime as d
class Always(d.Calendar):
    def add_business_days(self, x, n): return x
    def is_business_day(self, x): return True
    def next_business_day(self, x): return x
    def previous_business_day(self, x): return x
    def number_of_business_days(self, a, b): return 0
    def is_weekend(self, x): return False
    def has_weekends(self): return False
    def has_holidays(self): return False
d.CalendarRegistry.register_calendar("PY", Always())
"""


def test_year_fraction() -> None:
    act360 = kdt.DayCountFraction(kdt.DayCountFractionType.ACT_360)
    assert act360.fraction(dt.date(2026, 1, 15), dt.date(2026, 7, 15)) == 181 / 360


def test_registered_calendar() -> None:
    holiday = dt.date(2026, 12, 25)
    kdt.CalendarRegistry.register_calendar(
        "TEST", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [holiday]))
    rule = kdt.BusinessDayConvention.from_string("FOLLOWING,TEST")
    assert rule.adjust(holiday) == dt.date(2026, 12, 28)
    kdt.CalendarRegistry.unregister_calendar("TEST")
    assert not kdt.CalendarRegistry.is_registered("TEST")


def test_datetime_is_refused() -> None:
    with pytest.raises(TypeError):
        kdt.CalendarSingle().is_business_day(dt.datetime(2026, 1, 15, 15, 30))


def test_exit_with_a_python_calendar_registered() -> None:
    proc = subprocess.run([sys.executable, "-c", REGISTER_AND_EXIT], capture_output=True,
                          text=True, check=False)
    assert proc.returncode == 0, proc.stderr
