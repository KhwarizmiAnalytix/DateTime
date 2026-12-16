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

import pytest

REPO = Path(__file__).resolve().parents[2]


def _use_newest_build() -> None:
    """Without an installed package or PYTHONPATH, use the newest build tree of
    this repo.

    `python Scripts/setup.py config.build.bindings...` leaves the package in
    <build dir>/xsigma_bind/python; this finds it so that `pytest Testing/Python`
    just runs.
    """
    if importlib.util.find_spec("khwarizmi") is not None:
        return
    suffix = sysconfig.get_config_var("EXT_SUFFIX") or ".pyd"
    found = [
        m
        for m in REPO.glob(
            f"build*/xsigma_bind/python/khwarizmi/datetime/_datetime*{suffix}"
        )
    ]
    if found:
        newest = max(found, key=lambda m: m.stat().st_mtime)
        sys.path.insert(0, str(newest.parents[2]))


_use_newest_build()
if os.environ.get("XSIGMA_BIND_TESTING"):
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
    """
    Register calendars for one test only: the registry is shared by the whole process.
    """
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
