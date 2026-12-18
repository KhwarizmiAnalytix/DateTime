# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every business day convention named by an enum, through the DateTime Excel add-in.

    python check_bdc_excel.py <datetime.xll> <folder with DateTime.dll and Logging.dll>

DT.BUSINESS_DAY_CONVENTION_FROM_CONVENTION.NEW takes the name of the convention in any case and
a calendar object. Text names the conventions as well, but only with a calendar registered under a
name; the object takes the calendar itself. Every expected date comes from `datetime`, never from
the library, and every day of two years is adjusted by every convention. `python Scripts/setup.py config.build.bindings.test` runs this as the test
DateTime.bindings.excel.check_bdc_excel.
"""

import datetime as dt
import importlib
import os
import sys
from collections.abc import Callable
from pathlib import Path
from typing import Any

mock_root = Path(__file__).resolve().parents[3] / "XSigmaBind"
sys.path.insert(
    0,
    os.environ.get("XSIGMA_BIND_MOCK_EXCEL_DIR")
    or str(mock_root / "Testing" / "Python" / "e2e"),
)
add_directory = getattr(os, "add_dll_directory", None)
if add_directory is None:
    raise SystemExit("Excel add-in checks require Windows")
dll_directory = add_directory(str(Path(sys.argv[2]).resolve()))
mock_excel = importlib.import_module("mock_excel")

xl = mock_excel.Excel(sys.argv[1])
call = xl.call
n = 0
row = 0

D = dt.date
ONE = dt.timedelta(1)
NEW = "DT.BUSINESS_DAY_CONVENTION_FROM_CONVENTION"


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
    "IMMCAD": lambda d: preceding(two_weekdays_before(imm(d))),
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
# The conventions that text names, with the text. IMMCAD and IMMAUD are left out: text takes their
# calendars from the registry, under the names GBLO, CATO, CAMO and AUSY.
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
    "IMMNZD": "IMMNZD",
    "FRN": f"FRN,{CALENDAR}",
}

closed = call(
    "DT.CALENDAR_SINGLE.NEW",
    "SATURDAY_SUNDAY",
    [[serial(d)] for d in HOLIDAYS],
    cell=cell(),
)
call("DT.CALENDAR_REGISTRY.REGISTER_CALENDAR", CALENDAR, closed, cell=cell())


def convention(name: str, calendar: Any = closed) -> Any:
    return call(f"{NEW}.NEW", name, calendar, cell=cell())


def adjust(handle: Any, d: dt.date) -> Any:
    return call(f"{NEW}.ADJUST", handle, serial(d))


# ---- which functions there are ----

functions = sorted(
    name.rsplit(".", 1)[-1] for name in xl.functions if name.startswith(NEW + ".")
)
ok(
    functions
    == sorted(
        "NEW ADJUST ROLL NEXT PREVIOUS ADVANCE CONVENTION REQUIRES_CALENDAR".split()
    ),
    f"the functions of the class: {functions}",
)

# ---- which conventions need a calendar ----

for name in REFERENCE:
    needs = call(f"{NEW}.REQUIRES_CALENDAR", name)
    ok(needs is (name in NEEDS_CALENDAR), f"{name} needs a calendar: {needs}")
    ok(
        call(f"{NEW}.REQUIRES_CALENDAR", name.lower()) is needs,
        f"{name} in lower case",
    )
ok(
    is_error(call(f"{NEW}.REQUIRES_CALENDAR", "BOGUS")),
    "an unknown name is an error",
)

# ---- construction ----

plain = call(f"{NEW}.NEW", cell=cell())
ok(isinstance(plain, str) and plain.startswith("business_day_convention_from_convention:"), plain)
ok(call(f"{NEW}.CONVENTION", plain) == "UNADJUSTED", "the default is unadjusted")
ok(adjust(plain, D(2026, 8, 31)) == serial(D(2026, 8, 31)), "unadjusted leaves a holiday")
ok(
    call(f"{NEW}.CONVENTION", convention("modified_following")) == "MODIFIED_FOLLOWING",
    "the name reads back, in any case",
)
for name in sorted(NEEDS_CALENDAR):
    bad = call(f"{NEW}.NEW", name, cell=cell())
    ok(is_error(bad) and "alendar" in call("DT.LASTERROR"), f"{name} without a calendar is an error")
for bad_name in ("BOGUS", "", "FOLLOWING,X"):
    bad = call(f"{NEW}.NEW", bad_name, closed, cell=cell())
    ok(is_error(bad), f"'{bad_name}' is not a convention name")
ok(is_error(call(f"{NEW}.NEW", "INVALID", closed, cell=cell())), "INVALID is an error")

# ---- what each convention does, on every day of two years ----

for name, expected in REFERENCE.items():
    handle = convention(name)
    ok(call(f"{NEW}.CONVENTION", handle) == name, f"{name} reads back")
    wrong = [
        (d, date_of(adjust(handle, d)), expected(d))
        for d in DAYS
        if adjust(handle, d) != serial(expected(d))
    ]
    ok(not wrong, f"{name} adjusts every day: {wrong[:2]}")

for name in ("UNADJUSTED", "LAST_DAY", "FIRST_DAY", "IMM", "IMM_CDS", "IMMNZD", "SFE"):
    without = call(f"{NEW}.NEW", name, cell=cell())
    with_calendar = convention(name)
    ok(
        all(adjust(with_calendar, d) == adjust(without, d) for d in DAYS[::3]),
        f"{name} ignores a calendar it does not need",
    )
imm_cad = call(f"{NEW}.NEW", "IMMCAD", cell=cell())
ok(
    all(adjust(imm_cad, d) == serial(two_weekdays_before(imm(d))) for d in DAYS[::3]),
    "IMMCAD without a calendar: two weekdays before the third Wednesday",
)

for name, text in TEXT.items():
    from_text = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", text, cell=cell())
    from_enum = convention(name)
    ok(
        all(
            call("DT.BUSINESS_DAY_CONVENTION.ADJUST", from_text, serial(d))
            == adjust(from_enum, d)
            for d in DAYS[::2]
        ),
        f"text '{text}' and the enum {name} agree",
    )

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

# ---- the base class functions work on these objects ----

follow = convention("FOLLOWING")
ok(
    call("DT.BUSINESS_DAY_CONVENTION.ADJUST", follow, serial(D(2026, 8, 31)))
    == serial(D(2026, 9, 1)),
    "DT.BUSINESS_DAY_CONVENTION.ADJUST takes it",
)
ok(
    isinstance(call("DT.BUSINESS_DAY_CONVENTION.TO_STRING", follow), str),
    "DT.BUSINESS_DAY_CONVENTION.TO_STRING takes it",
)
market = call("DT.MARKET_TENOR.FROM_STRING", "1IM", cell=cell())
ok(
    call(
        "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
        follow,
        serial(D(2027, 1, 19)),
        market,
    )
    == serial(D(2027, 2, 17)),
    "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR takes it",
)
ok(
    call(
        "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
        follow,
        serial(D(2027, 1, 19)),
        "1IM",
    )
    == serial(D(2027, 2, 17)),
    "a market tenor is read from its text",
)
ok(
    call("DT.BUSINESS_DAY_CONVENTION.ROLL", follow, serial(D(2026, 1, 15)), "3M")
    == call(f"{NEW}.ROLL", follow, serial(D(2026, 1, 15)), "3M"),
    "the two ROLL functions agree",
)

# A convention is read from its text as well: the text that BUSINESS_DAY_CONVENTION.FROM_STRING reads.
for name, text in TEXT.items():
    ok(
        all(
            call("DT.BUSINESS_DAY_CONVENTION.ADJUST", text, serial(d))
            == adjust(convention(name), d)
            for d in DAYS[::11]
        ),
        f"the text '{text}' stands for the convention {name}",
    )
ok(
    is_error(call("DT.BUSINESS_DAY_CONVENTION.ADJUST", "FOLLOWING,NOT_REGISTERED", 46000)),
    "text that is not a convention is an error",
)

# ---- tenors: roll, next, previous, advance ----

for name in ("FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "NEAREST_FOLLOWING"):
    handle = convention(name)
    wrong = 0
    for d in DAYS[::7]:
        for text, months in (("1M", 1), ("3M", 3), ("-2M", -2), ("1Y", 12), ("-1Y", -12)):
            year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
            last = month_end(D(year, month + 1, 1)).day
            target = D(year, month + 1, min(d.day, last))
            wrong += call(f"{NEW}.ROLL", handle, serial(d), text) != serial(REFERENCE[name](target))
    ok(wrong == 0, f"{name} rolls by months and years")

for d in DAYS[::5]:
    ok(call(f"{NEW}.ROLL", follow, serial(d), "0D") == serial(following(d)), f"0D from {d}")
    ok(call(f"{NEW}.ROLL", follow, serial(d), "9D") == serial(d + 9 * ONE), f"9D from {d}")
    ok(call(f"{NEW}.ROLL", follow, serial(d), "2W") == serial(following(d + 14 * ONE)), f"2W from {d}")
    forward = back = d
    for _ in range(3):
        forward, back = step(forward, 1), step(back, -1)
    ok(call(f"{NEW}.ROLL", follow, serial(d), "3B") == serial(forward), f"3B from {d}")
    ok(call(f"{NEW}.ROLL", follow, serial(d), "-3B") == serial(back), f"-3B from {d}")
for text in ("3Q", "M", "1.5M", "x", "1M "):
    ok(is_error(call(f"{NEW}.ROLL", follow, serial(D(2026, 1, 1)), text)), f"roll by '{text}'")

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


def chain(function: str, handle: Any, d: dt.date, text: str) -> Any:
    return call(f"{NEW}.{function}", handle, serial(d), text)


ok(chain("NEXT", frn, start, "1M") == serial(D(2026, 5, 29)), "next")
ok(chain("NEXT", frn, D(2026, 5, 29), "1M") == serial(D(2026, 6, 30)), "next again")
ok(chain("NEXT", frn, D(2026, 6, 30), "3M") == serial(D(2026, 9, 30)), "next 3M")
ok(chain("PREVIOUS", frn, D(2026, 6, 30), "1M") == serial(D(2026, 5, 29)), "previous")
ok(chain("PREVIOUS", frn, D(2026, 5, 29), "1M") == serial(D(2026, 4, 30)), "previous again")
ok(chain("ADVANCE", frn, start, "1M") == chain("NEXT", frn, start, "1M"), "advance forward")
ok(
    chain("ADVANCE", frn, D(2026, 6, 30), "-1M") == chain("PREVIOUS", frn, D(2026, 6, 30), "1M"),
    "advance back",
)
day = start
for month in range(5, 11):
    day = date_of(chain("NEXT", frn, day, "1M"))
    last = preceding(month_end(D(2026, month, 1)))
    ok(day == last, f"the chain ends month {month} on its last business day")

sfe_rule = convention("SFE")
ok(chain("NEXT", sfe_rule, D(2026, 8, 14), "1W") == serial(D(2026, 9, 11)), "SFE next by a week")
ok(chain("NEXT", sfe_rule, D(2026, 8, 14), "1M") == serial(D(2026, 9, 11)), "SFE next by a month")
ok(chain("PREVIOUS", sfe_rule, D(2026, 8, 14), "1M") == serial(D(2026, 7, 10)), "SFE previous")

for text in ("0D", "0M", "-1M", "3B", "-3B"):
    ok(is_error(chain("NEXT", frn, start, text)), f"next {text} is an error")
for text in ("0D", "0M"):
    ok(is_error(chain("PREVIOUS", frn, start, text)), f"previous {text} is an error")
ok(is_error(chain("ADVANCE", frn, start, "0M")), "advance by nothing is an error")
cds = convention("IMM_CDS")
ok(chain("NEXT", cds, D(2026, 3, 20), "3M") == serial(D(2026, 6, 20)), "IMM_CDS next")
ok(is_error(chain("PREVIOUS", cds, D(2026, 6, 20), "1M")), "IMM_CDS only moves forward")

call("DT.CALENDAR_REGISTRY.UNREGISTER_CALENDAR", CALENDAR)
print(f"ALL {n} BUSINESS DAY CONVENTION EXCEL CHECKS PASSED")
