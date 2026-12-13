# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Shared by the tests of the installed khwarizmi-datetime package."""

from __future__ import annotations

import datetime as dt
import re
import subprocess
import sys
from collections.abc import Callable, Iterator
from pathlib import Path

import pytest

kdt = pytest.importorskip("khwarizmi.datetime")

REPO = Path(__file__).resolve().parents[2]
STRATA = REPO / "Testing" / "Reference" / "strata" / "fixtures"


def day(packed: str) -> dt.date:
    return dt.date(int(packed[:4]), int(packed[4:6]), int(packed[6:]))


def strata_rows(file: str, macro: str) -> list[list[str]]:
    """Arguments of every ``macro(...)`` line of a file generated from OpenGamma Strata."""
    text = (STRATA / file).read_text(encoding="utf-8")
    return [
        [a.strip() for a in m.split(",")]
        for m in re.findall(rf"^{macro}\((.*)\)", text, re.MULTILINE)
    ]


@pytest.fixture(scope="session")
def strata_calendars() -> dict[str, object]:
    return {
        name: kdt.CalendarSingle(
            getattr(kdt.Weekend, weekend), [day(h) for h in holidays]
        )
        for name, weekend, *holidays in strata_rows("calendars.inc", "STRATA_CALENDAR")
    }


@pytest.fixture
def register() -> Iterator[Callable[[str, object], object]]:
    """Register calendars for one test only: the registry is shared by the whole process."""
    names: list[str] = []

    def add(name: str, calendar: object) -> object:
        kdt.CalendarRegistry.register_calendar(name, calendar)
        names.append(name)
        return calendar

    yield add
    for name in names:
        kdt.CalendarRegistry.unregister_calendar(name)


def run_python(code: str, timeout: float = 60) -> subprocess.CompletedProcess[str]:
    """For code that may hang or end the process."""
    prelude = "import datetime as dt, khwarizmi.datetime as kdt\n"
    return subprocess.run(
        [sys.executable, "-c", prelude + code],
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )
