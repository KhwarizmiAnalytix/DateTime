# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Calls the built DateTime Excel add-in through XBind's mock Excel host.

    python check_dt_excel.py <datetime.xll> <folder with DateTime.dll and Logging.dll>

For example, after `python Scripts/setup.py
config.build.bindings.release.ninja.clang-cl`:
    python check_dt_excel.py <build>/xbind/excel/datetime.xll <build>/bin
The mock host is Testing/Python/e2e/mock_excel.py of the XBind checkout: the
folder named by XBIND_MOCK_EXCEL_DIR (ctest sets it), else that of the
checkout next to this repository.
`python Scripts/setup.py config.build.bindings.test` runs this as the test
DateTime.bindings.excel.check_dt_excel.
"""

import datetime as dt
import importlib
import os
import sys
from pathlib import Path

mock_root = Path(__file__).resolve().parents[3] / "XBind"
sys.path.insert(
    0,
    os.environ.get("XBIND_MOCK_EXCEL_DIR")
    or str(mock_root / "Testing" / "Python" / "e2e"),
)
# Windows looks for the add-in's libraries in the folder given; elsewhere the
# add-in finds them through its RPATH. Keep the handle: closing it removes the folder.
add_directory = getattr(os, "add_dll_directory", None)
dll_directory = (
    add_directory(str(Path(sys.argv[2]).resolve())) if add_directory else None
)
mock_excel = importlib.import_module("mock_excel")

xl = mock_excel.Excel(sys.argv[1])
call = xl.call
n = 0


def ok(cond: object, what: str) -> None:
    global n
    n += 1
    assert cond, what
    print("ok  ", what)


def day(y: int, m: int, d: int) -> int:
    return (dt.date(y, m, d) - dt.date(1899, 12, 30)).days


def is_error(v: object) -> bool:
    return isinstance(v, mock_excel.CellError)


xmas, newyear = day(2026, 12, 25), day(2027, 1, 1)
cal = call(
    "DT.CALENDAR.FROM_HOLIDAYS", "SATURDAY_SUNDAY", [[xmas], [newyear]], cell=(1, 1)
)
ok(
    isinstance(cal, str) and cal.startswith("Calendar[custom] "),
    f"calendar handle {cal}",
)
ok(
    not [
        f
        for f in xl.functions
        if f.startswith("DT.CALENDAR_") and not f.startswith("DT.CALENDAR_DATES.")
    ],
    "Calendar is the only calendar class; CalendarDates holds event dates",
)
ok(
    call("DT.CALENDAR.IS_BUSINESS_DAY", cal, xmas) is False,
    "Christmas is not a business day",
)
ok(
    call("DT.CALENDAR.IS_BUSINESS_DAY", cal, day(2026, 12, 24)) is True,
    "Dec 24 is a business day",
)
ok(
    call("DT.CALENDAR.IS_WEEKEND", cal, day(2026, 12, 26)) is True,
    "Saturday is a weekend",
)
ok(
    call("DT.CALENDAR.NEXT_BUSINESS_DAY", cal, xmas) == day(2026, 12, 28),
    "next business day after Christmas",
)
ok(
    call("DT.CALENDAR.ADD_BUSINESS_DAYS", cal, day(2026, 12, 24), 1)
    == day(2026, 12, 28),
    "add 1 business day",
)

# Against a day-by-day count done here
holidays = {dt.date(2026, 12, 25), dt.date(2027, 1, 1)}
wrong = windows = 0
for start in range(0, 400, 7):
    for length in (1, 5, 30, 100, 251, 363):
        a = dt.date(2026, 1, 1) + dt.timedelta(start)
        b = a + dt.timedelta(length)
        expected = sum(
            1
            for i in range(length)
            if (a + dt.timedelta(i)).weekday() < 5
            and (a + dt.timedelta(i)) not in holidays
        )
        got = call(
            "DT.CALENDAR.NUMBER_OF_BUSINESS_DAYS",
            cal,
            day(a.year, a.month, a.day),
            day(b.year, b.month, b.day),
        )
        windows += 1
        wrong += got != expected
ok(wrong == 0, f"business-day counts match a day-by-day count in {windows} windows")

# Combined calendars: FROM_STRING joins registered names with + (sequence) and ~ (union)
sunday = call("DT.CALENDAR.FROM_HOLIDAYS", "SUNDAY", cell=(1, 2))
call("DT.CALENDAR.REGISTER_CALENDAR", "XLCAL", cal, cell=(1, 7))
call("DT.CALENDAR.REGISTER_CALENDAR", "XLSUN", sunday, cell=(1, 8))
seq = call("DT.CALENDAR.FROM_STRING", "XLCAL+XLSUN", cell=(1, 3))
uni = call("DT.CALENDAR.FROM_STRING", "XLCAL~XLSUN", cell=(1, 4))
sat = day(2026, 12, 26)
ok(call("DT.CALENDAR.IS_BUSINESS_DAY", seq, sat) is False, "sequence: Saturday closed")
ok(call("DT.CALENDAR.IS_BUSINESS_DAY", uni, sat) is True, "union: Saturday open")
ok(
    call("DT.CALENDAR.IS_BUSINESS_DAY", "XLCAL+XLSUN", sat) is False,
    "registered names stand for a calendar in any cell",
)
call("DT.CALENDAR.UNREGISTER_CALENDAR", "XLCAL")
call("DT.CALENDAR.UNREGISTER_CALENDAR", "XLSUN")

# Day counts, BUS/252 equality by content
act = call("DT.DAY_COUNT_FRACTION.NEW", "ACT/360", cell=(2, 1))
ok("DT.YEARFRAC" in xl.functions, "Excel exposes fraction() as DT.YEARFRAC")
ok(
    "DT.DAY_COUNT_FRACTION.FRACTION" not in xl.functions,
    "Excel has one name for fraction()",
)
yf = call("DT.YEARFRAC", act, day(2026, 1, 1), day(2026, 7, 1))
ok(abs(yf - 181 / 360) < 1e-12, f"ACT/360 YEARFRAC {yf}")
ok(
    call("DT.YEARFRAC", act, day(2026, 1, 1), day(2026, 7, 1), None) == yf,
    "blank context matches omitted context",
)
# The text of a day count stands for the day count wherever an object is expected
ok(
    call("DT.YEARFRAC", "ACT/360", day(2026, 1, 1), day(2026, 7, 1)) == yf,
    "the text ACT/360 is a day count",
)
bad = call("DT.YEARFRAC", "NOPE/999", day(2026, 1, 1), day(2026, 7, 1))
ok(
    is_error(bad) and "NOPE/999" in call("DT.LASTERROR"),
    "a text that is no day count names itself: " + call("DT.LASTERROR").splitlines()[0],
)
bad = call("DT.YEARFRAC", "day_count_fraction:gone-1", day(2026, 1, 1), day(2026, 7, 1))
ok(
    is_error(bad) and "no object called" in call("DT.LASTERROR"),
    "text with a colon is an object name, not a day count",
)
cal2 = call(
    "DT.CALENDAR.FROM_HOLIDAYS", "SATURDAY_SUNDAY", [[xmas], [newyear]], cell=(1, 5)
)
other = call("DT.CALENDAR.FROM_HOLIDAYS", "SATURDAY_SUNDAY", cell=(1, 6))
call("DT.CALENDAR.REGISTER_CALENDAR", "XLDCF1", cal, cell=(1, 9))
call("DT.CALENDAR.REGISTER_CALENDAR", "XLDCF2", cal2, cell=(1, 10))
call("DT.CALENDAR.REGISTER_CALENDAR", "XLDCF3", other, cell=(1, 11))
bus1 = call("DT.DAY_COUNT_FRACTION.NEW", "BUS/252,XLDCF1", cell=(2, 2))
bus2 = call("DT.DAY_COUNT_FRACTION.NEW", "BUS/252,XLDCF2", cell=(2, 3))
bus3 = call("DT.DAY_COUNT_FRACTION.NEW", "BUS/252,XLDCF3", cell=(2, 4))
ok(
    call("DT.DAY_COUNT_FRACTION.TO_STRING", bus1) == "BUS/252,XLDCF1",
    "the text gives the day count and its calendar",
)
ok("DT.DAY_COUNT_FRACTION.TYPE" not in xl.functions, "the type stays in C++")
ok(
    call("DT.DAY_COUNT_FRACTION.EQUAL_TO", bus1, bus2) is True,
    "BUS/252 with a content-equal calendar object is equal",
)
ok(
    call("DT.DAY_COUNT_FRACTION.HASH", bus1)
    == call("DT.DAY_COUNT_FRACTION.HASH", bus2),
    "and has the same hash",
)
ok(
    call("DT.DAY_COUNT_FRACTION.EQUAL_TO", bus1, bus3) is False,
    "different holidays: not equal",
)
ok(
    call("DT.DAY_COUNT_FRACTION.EQUAL_TO", bus1, act) is False,
    "BUS/252 differs from ACT/360",
)
for name in ("XLDCF1", "XLDCF2", "XLDCF3"):
    call("DT.CALENDAR.UNREGISTER_CALENDAR", name)

# Market labels
for row, (label, canonical) in enumerate(
    [("DEC27", "Z27"), ("BOCT", "BOCT"), ("eoct", "EOCT"), ("1ECB", "1ECB")],
    start=30,
):
    value = call("DT.MARKET_TENOR.FROM_STRING", label, cell=(row, 1))
    ok(call("DT.MARKET_TENOR.TO_STRING", value) == canonical, label)


# Registry and text conventions
call("DT.CALENDAR.REGISTER_CALENDAR", "XLCHK", cal, cell=(3, 1))
ok(call("DT.CALENDAR.IS_REGISTERED", "XLCHK") is True, "calendar registered")
conv = call("DT.BUSINESS_DAY_CONVENTION.NEW", "MODFOLLOWING,XLCHK", cell=(3, 2))
ok(
    call("DT.BUSINESS_DAY_CONVENTION.ADJUST", conv, xmas) == day(2026, 12, 28),
    "MODFOLLOWING,XLCHK moves Christmas to Monday",
)
ok(
    call("DT.BUSINESS_DAY_CONVENTION.TO_STRING", conv) == "MODFOLLOWING,XLCHK",
    "convention text round-trips",
)
call("DT.CALENDAR.UNREGISTER_CALENDAR", "XLCHK")
ok(
    call("DT.CALENDAR.IS_REGISTERED", "XLCHK") is False,
    "calendar unregistered",
)

# Errors become #VALUE! with DT.LASTERROR
bad = call("DT.DAY_COUNT_FRACTION.FROM_STRING", "NOPE/999", cell=(4, 1))
ok(is_error(bad), f"unknown day count gives an error cell ({bad})")
ok("NOPE/999" in call("DT.LASTERROR"), "DT.LASTERROR names it: " + call("DT.LASTERROR"))
bad = call("DT.DAY_COUNT_FRACTION.NEW", "BUS/252", cell=(4, 2))
ok(
    is_error(bad) and "calendar" in call("DT.LASTERROR"),
    "BUS/252 without a calendar: " + call("DT.LASTERROR"),
)
print(f"ALL {n} EXCEL CHECKS PASSED")
