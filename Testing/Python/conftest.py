# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Shared by the tests of the installed khwarizmi-datetime package."""

from __future__ import annotations

import datetime as dt
import importlib.util
import os
import re
import subprocess
import sys
import sysconfig
from collections.abc import Callable, Iterator
from pathlib import Path
from typing import Any

import pytest

REPO = Path(__file__).resolve().parents[2]


def _use_newest_build() -> None:
    """Without an installed package or PYTHONPATH, use the newest build tree of
    this repo.

    `python Scripts/setup.py config.build.bindings...` leaves the package in
    <build dir>/xbind/python; this finds it so that `pytest Testing/Python`
    just runs.
    """
    if importlib.util.find_spec("khwarizmi") is not None:
        return
    suffix = sysconfig.get_config_var("EXT_SUFFIX") or ".pyd"
    found = [
        m
        for m in REPO.glob(f"build*/xbind/python/khwarizmi/datetime/_datetime*{suffix}")
    ]
    if found:
        newest = max(found, key=lambda m: m.stat().st_mtime)
        sys.path.insert(0, str(newest.parents[2]))


_use_newest_build()
if os.environ.get("XBIND_TESTING"):
    # Set by ctest: a module that does not import is a failure there, not a skip.
    kdt = importlib.import_module("khwarizmi.datetime")
else:
    kdt = pytest.importorskip("khwarizmi.datetime")
STRATA = REPO / "Testing" / "Reference" / "strata" / "fixtures"


def day(packed: str) -> dt.date:
    return dt.date(int(packed[:4]), int(packed[4:6]), int(packed[6:]))


def strata_rows(file: str, macro: str) -> list[list[str]]:
    """
    Arguments of every ``macro(...)`` line of a file generated from OpenGamma Strata.
    """
    text = (STRATA / file).read_text(encoding="utf-8")
    return [
        [a.strip() for a in m.split(",")]
        for m in re.findall(rf"^{macro}\((.*)\)", text, re.MULTILINE)
    ]


def cpp_enum(header: str, cpp: str) -> dict[str, int]:
    """The names and values of ``enum class <cpp> : int`` in ``include/<header>``.

    Only Weekend is bound. The day count types, the tenor units and the market tenor
    kinds stay in C++, so the tests read them from the header.
    """
    text = (REPO / "include" / header).read_text(encoding="utf-8")
    match = re.search(
        rf"enum class [^;{{]*\b{cpp} : int\s*\{{(.*?)\}};", text, re.DOTALL
    )
    assert match is not None, cpp
    body = re.sub(r"//[^\n]*|/\*.*?\*/", "", match.group(1), flags=re.DOTALL)
    values: dict[str, int] = {}
    following = 0
    for item in filter(None, (i.strip() for i in body.split(","))):
        name, _, value = (part.strip() for part in item.partition("="))
        values[name] = int(value) if value else following
        following = values[name] + 1
    return values


#: The text of each day count, by its name in day_count_fraction_enum: what
#: DayCountFraction.to_string() gives, and the constructor reads back. BUS/252 also
#: names its calendar after a comma: "BUS/252,BRBD".
DAY_COUNT_TEXT = {
    "ACT_365": "ACT/365.FIXED",
    "ACT_360": "ACT/360",
    "ACT_ACT": "ACT/ACT.ISDA",
    "B_30_360": "30/360",
    "B_30E_360": "30E/360",
    "FIXED_360": "Fixed360",
    "B_30_360_1": "30/360 US",
    "ACT_29": "Actual29",
    "ACT_3656": "ACT/365.6",
    "BUS_252": "BUS/252",
    "ACT_365_25": "ACT/365.25",
    "ACT_365_A": "ACT/365A",
    "NL_365": "NL/365",
    "ACT_364": "ACT/364",
    "ISMA": "ISMA30E/360",
    "B_30G_360": "30E+/360",
    "ACT_1230D": "ACT/1230D",
    "B_30U_360": "30U/360 EOM",
    "B_1_1": "1/1",
    "B_1_2": "1/2",
    "B_1_4": "1/4",
    "ACT_ACT_AFB": "ACT/ACT.AFB",
    "B_30E_360_ISDA": "30E/360.ISDA",
    "ACT_365L": "ACT/365L",
    "B_30U_360_NOEOM": "30U/360",
    "NL_360": "NL/360",
    "ACT_ACT_ICMA": "ACT/ACT.ICMA",
    "ACT_ACT_YEAR": "Act/Act Year",
}


def day_count_text(name: str, calendar: str | None = None) -> str:
    """The text of the day count named by its day_count_fraction_enum name; BUS/252
    names the registered @p calendar."""
    text = DAY_COUNT_TEXT[name]
    return f"{text},{calendar}" if name == "BUS_252" and calendar else text


def day_count(name: str, calendar: str | None = None) -> Any:
    """The day count named by its day_count_fraction_enum name, built from its text."""
    return kdt.DayCountFraction(day_count_text(name, calendar))


@pytest.fixture(scope="session")
def strata_calendars() -> dict[str, object]:
    return {
        name: kdt.Calendar.from_holidays(
            getattr(kdt.Weekend, weekend), [day(h) for h in holidays]
        )
        for name, weekend, *holidays in strata_rows("calendars.inc", "STRATA_CALENDAR")
    }


@pytest.fixture
def register() -> Iterator[Callable[[str, object], object]]:
    """
    Register calendars for one test only: the registry is shared by the whole process.
    """
    names: list[str] = []

    def add(name: str, calendar: object) -> object:
        kdt.Calendar.register_calendar(name, calendar)
        names.append(name)
        return calendar

    yield add
    for name in names:
        kdt.Calendar.unregister_calendar(name)


def run_python(code: str, timeout: float = 60) -> subprocess.CompletedProcess[str]:
    """For code that may hang or end the process."""
    prelude = "import datetime as dt, khwarizmi.datetime as kdt\n"
    # The child imports the same package as this process, wherever it was found.
    assert kdt.__file__ is not None
    root = str(Path(kdt.__file__).resolve().parents[2])
    path = os.pathsep.join(filter(None, [root, os.environ.get("PYTHONPATH")]))
    return subprocess.run(
        [sys.executable, "-c", prelude + code],
        env={**os.environ, "PYTHONPATH": path},
        capture_output=True,
        text=True,
        timeout=timeout,
        check=False,
    )
