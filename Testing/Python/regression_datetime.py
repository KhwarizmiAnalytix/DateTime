# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""The day_count and business_day cases of RegressionDateTime.cpp, in Python.

xbench runs this script and compares its values and its speed with
the files of Testing/Reference/xbench/python.
"""

from __future__ import annotations

import datetime as dt
import importlib
from collections.abc import Callable, Iterable
from typing import Any

# ctest supplies both: linters cannot find them, so there is no plain `import`.
xbench = importlib.import_module("xbench")
shared = importlib.import_module("conftest")
day, day_count, kdt = shared.day, shared.day_count, shared.kdt
input_rows = shared.input_rows


def fractions(rows: list[tuple[Any, dt.date, dt.date]]) -> Callable[[], list[float]]:
    return lambda: [rule.fraction(start, end) for rule, start, end in rows]


def adjusted(rows: list[tuple[Any, dt.date]]) -> Callable[[], Iterable[int]]:
    def run() -> Iterable[int]:
        dates = [rule.adjust(given) for rule, given in rows]
        # The dates become numbers when they are written, outside the timing.
        return (d.year * 10000 + d.month * 100 + d.day for d in dates)

    return run


def main() -> None:
    for name, weekend, *holidays in input_rows("calendars.inc", "INPUT_CALENDAR"):
        calendar = kdt.Calendar.from_holidays(
            getattr(kdt.Weekend, weekend), [day(h) for h in holidays]
        )
        kdt.Calendar.register_calendar(name, calendar)

    bench = xbench.Runner("datetime")
    rules: dict[tuple[str, str], Any] = {}

    periods: dict[str, list[tuple[Any, dt.date, dt.date]]] = {}
    for name, calendar, start, end in input_rows("day_counts.inc", "INPUT_DAY_COUNT"):
        if (name, calendar) not in rules:
            rules[name, calendar] = day_count(name, calendar)
        rule = rules[name, calendar]
        periods.setdefault(name, []).append((rule, day(start), day(end)))
    for name, period_rows in periods.items():
        bench.run(f"day_count/{name}", fractions(period_rows))

    dates: dict[str, list[tuple[Any, dt.date]]] = {}
    for name, calendar, given in input_rows("business_days.inc", "INPUT_BUSINESS_DAY"):
        if (name, calendar) not in rules:
            text = name if name == "UNADJUSTED" else f"{name},{calendar}"
            rules[name, calendar] = kdt.BusinessDayConvention.from_string(text)
        dates.setdefault(name, []).append((rules[name, calendar], day(given)))
    for name, date_rows in dates.items():
        bench.run(f"business_day/{name}", adjusted(date_rows))

    bench.write()


if __name__ == "__main__":
    main()
