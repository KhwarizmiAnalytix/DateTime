# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every business day convention, through the DateTime Excel add-in.

    python check_bdc_excel.py <datetime.xll> <folder with DateTime.dll and Logging.dll>

Excel sees one convention class: DT.BUSINESS_DAY_CONVENTION.NEW reads the text of
from_string ("FOLLOWING,GBLO"), with the calendar registered under a name, and the class
offers ADJUST and ROLL. Every expected date comes from `datetime`, never from the
library, and every day of two years is adjusted by every convention. `python
Scripts/setup.py config.build.bindings.test` runs this as the test
DateTime.bindings.excel.check_bdc_excel.
"""

import datetime as dt
import importlib
import os
import sys
from collections.abc import Callable
from pathlib import Path
from typing import Any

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
row = 0

D = dt.date
ONE = dt.timedelta(1)
NEW = "DT.BUSINESS_DAY_CONVENTION"


def ok(cond: object, what: str) -> None:
    global n
    n += 1
    assert cond, what


def cell() -> tuple[int, int]:
    """A new cell for each object: an object belongs to the cell that made it."""
    global row
    row += 1
    return (row, 1)


def serial(d: dt.date) -> int:
    return (d - dt.date(1899, 12, 30)).days


def date_of(value: object) -> dt.date:
    assert isinstance(value, float) and value == int(value), value
    return dt.date(1899, 12, 30) + dt.timedelta(int(value))


def is_error(v: object) -> bool:
    return isinstance(v, mock_excel.CellError)


# ---- the expected values: plain date arithmetic ----

HOLIDAYS = [
    D(2026, 2, 13),
    D(2026, 5, 15),
    D(2026, 5, 25),
    D(2026, 8, 31),
    D(2026, 12, 25),
    D(2026, 12, 28),
    D(2027, 1, 1),
    D(2027, 3, 26),
    D(2027, 6, 30),
]
DAYS = [D(2026, 1, 1) + dt.timedelta(k) for k in range(730)]
CALENDAR = "XLBDC"


def is_business_day(d: dt.date) -> bool:
    return d.weekday() < 5 and d not in HOLIDAYS


def step(d: dt.date, direction: int) -> dt.date:
    d += dt.timedelta(direction)
    while not is_business_day(d):
        d += dt.timedelta(direction)
    return d


def following(d: dt.date) -> dt.date:
    return d if is_business_day(d) else step(d, 1)


def preceding(d: dt.date) -> dt.date:
    return d if is_business_day(d) else step(d, -1)


def mod_following(d: dt.date) -> dt.date:
    r = following(d)
    return r if r.month == d.month else preceding(d)


def mod_preceding(d: dt.date) -> dt.date:
    r = preceding(d)
    return r if r.month == d.month else following(d)


def bi_monthly(d: dt.date) -> dt.date:
    r = following(d)
    if r.month != d.month or (d.day <= 15 < r.day):
        return preceding(d)
    return r


def nearest_following(d: dt.date) -> dt.date:
    if is_business_day(d):
        return d
    return following(d) if d.weekday() in (0, 6) else preceding(d)


def nearest_preceding(d: dt.date) -> dt.date:
    if is_business_day(d):
        return d
    k = 1
    while True:
        for candidate in (d - k * ONE, d + k * ONE):
            if is_business_day(candidate):
                return candidate
        k += 1


def month_start(d: dt.date) -> dt.date:
    return d.replace(day=1)


def month_end(d: dt.date) -> dt.date:
    return (d.replace(day=28) + 4 * ONE).replace(day=1) - ONE


def weekdays_of(d: dt.date, weekday: int) -> list[dt.date]:
    first = month_start(d)
    first += ONE * ((weekday - first.weekday()) % 7)
    return [
        first + 7 * k * ONE for k in range(5) if (first + 7 * k * ONE).month == d.month
    ]


def imm(d: dt.date) -> dt.date:
    return weekdays_of(d, 2)[2]


def sfe(d: dt.date) -> dt.date:
    return weekdays_of(d, 4)[1]


def imm_nzd(d: dt.date) -> dt.date:
    return next(w for w in weekdays_of(d, 2) if w.day > 9)


def imm_cds(d: dt.date) -> dt.date:
    for year in (d.year, d.year + 1):
        for month in (3, 6, 9, 12):
            if D(year, month, 20) >= d:
                return D(year, month, 20)
    raise AssertionError(d)


def tbill(d: dt.date) -> dt.date:
    monday = d - ONE * d.weekday()
    return monday if is_business_day(monday) else monday + ONE


def two_weekdays_before(d: dt.date) -> dt.date:
    for _ in range(2):
        d -= ONE
        while d.weekday() > 4:
            d -= ONE
    return d


REFERENCE: dict[str, Callable[[dt.date], dt.date]] = {
    "UNADJUSTED": lambda d: d,
    "FOLLOWING": following,
    "PRECEDING": preceding,
    "MODIFIED_FOLLOWING": mod_following,
    "MODIFIED_PRECEDING": mod_preceding,
    "NEAREST_FOLLOWING": nearest_following,
    "NEAREST_PRECEDING": nearest_preceding,
    "LAST_DAY": month_end,
    "FIRST_DAY": month_start,
    "LAST_BUSINESS_DAY": lambda d: preceding(month_end(d)),
    "FIRST_BUSINESS_DAY": lambda d: following(month_start(d)),
    "IMM": imm,
    # GBLO, CATO and CAMO are not registered: London is a plain weekend
    "IMMCAD": lambda d: two_weekdays_before(imm(d)),
    "IMM_CDS": imm_cds,
    "IMMAUD": lambda d: step(sfe(d), -1),
    "IMMNZD": imm_nzd,
    "FRN": mod_following,
    "SFE": sfe,
    "TBILL": tbill,
    "MODIFIED_FOLLOWING_BI_MONTHLY": bi_monthly,
}
NEEDS_CALENDAR = {
    "FOLLOWING",
    "PRECEDING",
    "MODIFIED_FOLLOWING",
    "MODIFIED_PRECEDING",
    "NEAREST_FOLLOWING",
    "NEAREST_PRECEDING",
    "LAST_BUSINESS_DAY",
    "FIRST_BUSINESS_DAY",
    "FRN",
    "TBILL",
    "MODIFIED_FOLLOWING_BI_MONTHLY",
}
# The text of each convention. IMMCAD reads GBLO, CATO and CAMO from the registry, and
# none of them is registered here; IMMAUD reads AUSY, which is registered below.
TEXT = {
    "UNADJUSTED": "NONE",
    "FOLLOWING": f"FOLLOWING,{CALENDAR}",
    "PRECEDING": f"PRECEDING,{CALENDAR}",
    "MODIFIED_FOLLOWING": f"MODFOLLOWING,{CALENDAR}",
    "MODIFIED_PRECEDING": f"MODPRECEDING,{CALENDAR}",
    "NEAREST_FOLLOWING": f"NEAREST_FOLLOWING,{CALENDAR}",
    "NEAREST_PRECEDING": f"NEAREST_PRECEDING,{CALENDAR}",
    "LAST_DAY": "EOM",
    "FIRST_DAY": "FIRST_DAY",
    "LAST_BUSINESS_DAY": f"LAST_BUSINESS_DAY,{CALENDAR}",
    "FIRST_BUSINESS_DAY": f"FIRST_BUSINESS_DAY,{CALENDAR}",
    "MODIFIED_FOLLOWING_BI_MONTHLY": f"MODIFIED_FOLLOWING_BI_MONTHLY,{CALENDAR}",
    "SFE": "SFE",
    "TBILL": f"TBILL,{CALENDAR}",
    "IMM": "IMM",
    "IMM_CDS": "IMM_CDS",
    "IMMCAD": "IMMCAD",
    "IMMAUD": "IMMAUD",
    "IMMNZD": "IMMNZD",
    "FRN": f"FRN,{CALENDAR}",
}

closed = call(
    "DT.CALENDAR.FROM_HOLIDAYS",
    "SATURDAY_SUNDAY",
    [[serial(d)] for d in HOLIDAYS],
    cell=cell(),
)
call("DT.CALENDAR.REGISTER_CALENDAR", CALENDAR, closed, cell=cell())
call("DT.CALENDAR.REGISTER_CALENDAR", "AUSY", closed, cell=cell())  # read by IMMAUD


def convention(name: str) -> Any:
    return call(f"{NEW}.NEW", TEXT[name], cell=cell())


def adjust(handle: Any, d: dt.date) -> Any:
    return call(f"{NEW}.ADJUST", handle, serial(d))


# ---- which functions there are ----

functions = sorted(
    name.rsplit(".", 1)[-1] for name in xl.functions if name.startswith(NEW + ".")
)
ok(
    functions
    == sorted("NEW FROM_STRING ADJUST ROLL ROLL_MARKET_TENOR TO_STRING".split()),
    f"the functions of the class: {functions}",
)
ok(
    not [name for name in xl.functions if name.startswith(NEW + "_")],
    "no other convention class",
)
ok(set(TEXT) == set(REFERENCE), "the text names every convention")

# ---- construction: the text of from_string ----

follow = call(f"{NEW}.NEW", f"FOLLOWING,{CALENDAR}", cell=cell())
ok(
    isinstance(follow, str) and follow.startswith("business_day_convention:"),
    follow,
)
ok(call(f"{NEW}.TO_STRING", follow) == f"FOLLOWING,{CALENDAR}", "the text reads back")
ok(adjust(follow, D(2026, 8, 31)) == serial(D(2026, 9, 1)), "NEW reads the text")
same = call(f"{NEW}.FROM_STRING", f"FOLLOWING,{CALENDAR}", cell=cell())
ok(
    all(adjust(same, d) == adjust(follow, d) for d in DAYS[::3]),
    "FROM_STRING agrees with NEW",
)
for name in sorted(NEEDS_CALENDAR):
    bare = TEXT[name].split(",")[0]
    ok(
        is_error(call(f"{NEW}.NEW", bare, cell=cell())),
        f"{bare} without a calendar is an error",
    )
for bad_text in (f"EOM,{CALENDAR}", "BOGUS", "", "FOLLOWING,NOT_REGISTERED"):
    ok(is_error(call(f"{NEW}.NEW", bad_text, cell=cell())), f"'{bad_text}' is an error")

# ---- what each convention does, on every day of two years ----

for name in TEXT:
    handle = convention(name)
    expected = REFERENCE[name]
    wrong = [
        (d, date_of(adjust(handle, d)), expected(d))
        for d in DAYS
        if adjust(handle, d) != serial(expected(d))
    ]
    ok(not wrong, f"{name} adjusts every day: {wrong[:2]}")

# The cases that the rules exist for
for name, given, wanted in (
    ("SFE", D(2026, 8, 3), D(2026, 8, 14)),
    ("TBILL", D(2026, 5, 27), D(2026, 5, 26)),  # Monday 25 May is a holiday
    ("TBILL", D(2026, 5, 22), D(2026, 5, 18)),
    ("MODIFIED_FOLLOWING_BI_MONTHLY", D(2026, 5, 15), D(2026, 5, 14)),
    ("IMMNZD", D(2026, 9, 1), D(2026, 9, 16)),  # the ninth is a Wednesday
    ("NEAREST_PRECEDING", D(2026, 8, 31), D(2026, 9, 1)),
    ("FRN", D(2026, 8, 31), D(2026, 8, 28)),
):
    got = date_of(adjust(convention(name), given))
    ok(got == wanted, f"{name} {given} is {wanted} (got {got})")

# A convention is read from its text in any cell that takes one.
for name, text in TEXT.items():
    ok(
        all(adjust(text, d) == adjust(convention(name), d) for d in DAYS[::11]),
        f"the text '{text}' stands for the convention {name}",
    )
ok(
    is_error(adjust("FOLLOWING,NOT_REGISTERED", D(2026, 1, 1))),
    "text that is not a convention is an error",
)

# ---- tenors: roll ----

market = call("DT.MARKET_TENOR.FROM_STRING", "1IM", cell=cell())
ok(
    call(f"{NEW}.ROLL_MARKET_TENOR", follow, serial(D(2027, 1, 19)), market)
    == serial(D(2027, 2, 17)),
    "ROLL_MARKET_TENOR takes a market tenor",
)
ok(
    call(f"{NEW}.ROLL_MARKET_TENOR", follow, serial(D(2027, 1, 19)), "1IM")
    == serial(D(2027, 2, 17)),
    "a market tenor is read from its text",
)

for name in ("FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "NEAREST_FOLLOWING"):
    handle = convention(name)
    misses = 0
    for d in DAYS[::7]:
        for text, months in (
            ("1M", 1),
            ("3M", 3),
            ("-2M", -2),
            ("1Y", 12),
            ("-1Y", -12),
        ):
            year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
            last = month_end(D(year, month + 1, 1)).day
            target = D(year, month + 1, min(d.day, last))
            misses += call(f"{NEW}.ROLL", handle, serial(d), text) != serial(
                REFERENCE[name](target)
            )
    ok(misses == 0, f"{name} rolls by months and years")

for d in DAYS[::5]:
    ok(
        call(f"{NEW}.ROLL", follow, serial(d), "0D") == serial(following(d)),
        f"0D from {d}",
    )
    ok(
        call(f"{NEW}.ROLL", follow, serial(d), "9D") == serial(d + 9 * ONE),
        f"9D from {d}",
    )
    ok(
        call(f"{NEW}.ROLL", follow, serial(d), "2W") == serial(following(d + 14 * ONE)),
        f"2W from {d}",
    )
    forward = back = d
    for _ in range(3):
        forward, back = step(forward, 1), step(back, -1)
    ok(call(f"{NEW}.ROLL", follow, serial(d), "3B") == serial(forward), f"3B from {d}")
    ok(call(f"{NEW}.ROLL", follow, serial(d), "-3B") == serial(back), f"-3B from {d}")
for text in ("3Q", "M", "1.5M", "x", "1M "):
    ok(
        is_error(call(f"{NEW}.ROLL", follow, serial(D(2026, 1, 1)), text)),
        f"roll by '{text}'",
    )

frn, mf = convention("FRN"), convention("MODIFIED_FOLLOWING")
start = D(2026, 4, 30)


def roll(handle: Any, d: dt.date, text: str) -> dt.date:
    return date_of(call(f"{NEW}.ROLL", handle, serial(d), text))


ok(roll(frn, start, "1M") == D(2026, 5, 29), "FRN 1M")
ok(roll(mf, start, "1M") == D(2026, 5, 29), "modified following 1M")
ok(roll(frn, D(2026, 5, 29), "1M") == D(2026, 6, 30), "FRN keeps the last business day")
ok(roll(mf, D(2026, 5, 29), "1M") == D(2026, 6, 29), "modified following does not")
ok(roll(frn, start, "4M") == D(2026, 8, 28), "FRN 4M")
ok(roll(frn, start, "-1M") == D(2026, 3, 31), "FRN -1M")
ok(roll(frn, start, "5D") == start + 5 * ONE, "the month rule is for M and Y only")

call("DT.CALENDAR.UNREGISTER_CALENDAR", CALENDAR)
call("DT.CALENDAR.UNREGISTER_CALENDAR", "AUSY")
print(f"ALL {n} BUSINESS DAY CONVENTION EXCEL CHECKS PASSED")
