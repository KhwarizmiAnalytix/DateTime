# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every use of a tenor through the DateTime Excel add-in, called by XBind's mock Excel
host.

    python check_tenor_excel.py <datetime.xll> \
        <folder with DateTime.dll and Logging.dll>

A tenor is the text in a cell, whatever its kind: "3M", "ON", "2IM", "Z27", "BJAN",
"1ECB". Every function that takes a market tenor reads that text, as its argument or as
the object it is called on, so no cell has to make the tenor first; the object that
DT.MARKET_TENOR.FROM_STRING makes is accepted in the same places. A tenor is added to a
date in DT.BUSINESS_DAY_CONVENTION.ROLL and ROLL_MARKET_TENOR (and in NEXT, PREVIOUS and
ADVANCE of a convention made from an enum). The expected dates come from `datetime` and
`calendar`, never from the library. `python Scripts/setup.py config.build.bindings.test`
runs this as the test DateTime.bindings.excel.check_tenor_excel.
"""

import calendar as pycalendar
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


D = dt.date


def label(text: str) -> str:
    """A tenor as it is written in a cell: its text, of any kind."""
    return text


def handle(text: str) -> Any:
    """The object that DT.MARKET_TENOR.FROM_STRING makes; it works where the text
    does."""
    return call("DT.MARKET_TENOR.FROM_STRING", text, cell=cell())


# ---- the expected values: plain date arithmetic ----

HOLIDAYS = [D(2026, 12, 25), D(2026, 12, 28), D(2027, 1, 1), D(2027, 3, 26)]
CALENDAR = "XLTENOR"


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
    result = following(d)
    return result if result.month == d.month else preceding(d)


def add_months(d: dt.date, months: int) -> dt.date:
    year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
    return D(year, month + 1, min(d.day, pycalendar.monthrange(year, month + 1)[1]))


ADJUST: dict[str, Callable[[dt.date], dt.date]] = {
    "NONE": lambda x: x,
    f"FOLLOWING,{CALENDAR}": following,
    f"MODFOLLOWING,{CALENDAR}": mod_following,
}


def expected_roll(convention: str, d: dt.date, text: str) -> dt.date:
    count, unit = int(text[:-1]), text[-1].upper()
    adjust = ADJUST[convention]
    if count == 0:
        return adjust(d)
    if unit == "D":
        return d + dt.timedelta(count)
    if unit == "B":
        for _ in range(abs(count)):
            d = step(d, 1 if count > 0 else -1)
        return d
    if unit == "W":
        return adjust(d + dt.timedelta(7 * count))
    return adjust(add_months(d, count * (12 if unit == "Y" else 1)))


def third_wednesday(year: int, month: int) -> dt.date:
    first = D(year, month, 1)
    return first + dt.timedelta((2 - first.weekday()) % 7 + 14)


weekends = call("DT.CALENDAR.FROM_HOLIDAYS", "SATURDAY_SUNDAY", cell=cell())
closed = call(
    "DT.CALENDAR.FROM_HOLIDAYS",
    "SATURDAY_SUNDAY",
    [[serial(d)] for d in HOLIDAYS],
    cell=cell(),
)
call("DT.CALENDAR.REGISTER_CALENDAR", CALENDAR, closed, cell=cell())

# ---- labels ----

LABELS = [
    ("3M", "DURATION", "3m"),
    ("+3m", "DURATION", "3m"),
    ("-3M", "DURATION", "-3m"),
    ("0D", "DURATION", "0d"),
    ("5B", "DURATION", "5b"),
    ("2W", "DURATION", "2w"),
    ("1Y", "DURATION", "1y"),
    ("ON", "SETTLEMENT", "ON"),
    ("o/n", "SETTLEMENT", "ON"),
    ("T/N", "SETTLEMENT", "TN"),
    ("s/n", "SETTLEMENT", "SN"),
    ("Spot", "SETTLEMENT", "SPOT"),
    ("0IM", "IMM", "0IM"),
    ("+2im", "IMM", "2IM"),
    ("-1IM", "IMM", "-1IM"),
    ("F26", "FUTURE", "F26"),
    ("DEC27", "FUTURE", "Z27"),
    ("jan26", "FUTURE", "F26"),
    ("OCT27", "FUTURE", "V27"),
    ("BJAN", "NAMED_MONTH", "BJAN"),
    ("eoct", "NAMED_MONTH", "EOCT"),
    ("1ECB", "POLICY_MEETING", "1ECB"),
    ("3boe", "POLICY_MEETING", "3BOE"),
    ("-1FOMC", "POLICY_MEETING", "-1FOMC"),
    ("1CB[3]", "POLICY_MEETING", "1BOE"),
]


def answers(form: object) -> set[str]:
    """The kinds whose own functions read the label: market_tenor_kind_enum is not bound,
    so there is no DT.MARKET_TENOR.KIND. A duration, an IMM offset and a policy
    meeting have none of them."""
    day = serial(D(2027, 1, 8))
    found = set()
    if not is_error(
        call("DT.MARKET_TENOR.SETTLEMENT_START", form, day, weekends, 2)
    ) or not is_error(call("DT.MARKET_TENOR.SPOT_DATE", form, day, weekends, 2)):
        found.add("SETTLEMENT")
    if not is_error(call("DT.MARKET_TENOR.YEAR", form)):
        found.add("FUTURE")
    if not is_error(call("DT.MARKET_TENOR.MONTH_BOUNDARY", form, 2027)):
        found.add("NAMED_MONTH")
    return found


for text, kind, canonical in LABELS:
    made = handle(text)
    ok(
        isinstance(made, str) and made.startswith("MarketTenor["),
        f"{text}: {made}",
    )
    # the text itself, and the object that it makes, are read the same way
    for form, how in ((text, "text"), (made, "object")):
        ok(
            answers(form) == {kind} & {"SETTLEMENT", "FUTURE", "NAMED_MONTH"},
            f"{text} ({how}) is {kind}",
        )
        ok(
            call("DT.MARKET_TENOR.TO_STRING", form) == canonical,
            f"{text} ({how}) prints as {canonical}",
        )
        ok(
            call("DT.MARKET_TENOR.EQUAL_TO", form, canonical) is True,
            f"{canonical} equals {text} ({how})",
        )
        ok(
            call("DT.MARKET_TENOR.EQUAL_TO", canonical, form) is True,
            f"{text} ({how}) equals {canonical}",
        )
        ok(
            call("DT.MARKET_TENOR.HASH", form)
            == call("DT.MARKET_TENOR.HASH", canonical),
            f"{canonical} hashes as {text} ({how})",
        )

for text in [
    "",
    "INVALID",
    "M",
    "3",
    "3Q",
    "1.5M",
    "--3M",
    "3MM",
    "x",
    "QUARTERLY",
    "2147483648D",
] + [
    "2024-01-01",
    "OCT",
    "BOCT27",
    "BXXX",
    "Z7",
    "Z2027",
    "0ECB",
    "1XYZ",
    "1CB[99]",
    "ON1",
]:
    bad = handle(text)
    ok(is_error(bad), f"'{text}' is not a label ({bad})")
    ok(call("DT.LASTERROR") != "", f"DT.LASTERROR says why '{text}' fails")
    # Read as the object a method is called on.
    bad = call("DT.MARKET_TENOR.TO_STRING", label(text))
    ok(is_error(bad), f"'{text}' is not a tenor to read ({bad})")
    ok(call("DT.LASTERROR") != "", f"DT.LASTERROR says why '{text}' is not read")
    bad = call("DT.MARKET_TENOR.EQUAL_TO", "3M", label(text))  # and as an argument
    ok(is_error(bad), f"'{text}' is not a tenor to compare ({bad})")
call("DT.MARKET_TENOR.TO_STRING", "3Q")
ok("'Q'" in call("DT.LASTERROR"), "the error names the unit")
call("DT.MARKET_TENOR.EQUAL_TO", "3M", "3Q")
ok("'Q'" in call("DT.LASTERROR"), "the error names the unit of an argument")

texts = [
    "3M",
    "6M",
    "3Y",
    "3B",
    "ON",
    "TN",
    "SN",
    "SPOT",
    "3IM",
    "Z27",
    "Z28",
    "BJAN",
    "EJAN",
    "1ECB",
    "2ECB",
]
forms = [label(text) for text in texts]
objects = [handle(text) for text in texts]
for i, a in enumerate(forms):
    for j, b in enumerate(forms):
        same = call("DT.MARKET_TENOR.EQUAL_TO", a, b)
        ok(same is (i == j), f"{texts[i]} against {texts[j]}")
        mixed = call("DT.MARKET_TENOR.EQUAL_TO", a, objects[j])
        ok(mixed is (i == j), f"{texts[i]} against the object of {texts[j]}")
# (Excel numbers are doubles, so a 64-bit hash loses its low bits here: equal labels
# hash equally, but different hashes are not compared.)
ok(
    call("DT.MARKET_TENOR.EQUAL_TO", label("12M"), label("1Y")) is False,
    "12M is not 1Y",
)

for code, month in zip("FGHJKMNQUVXZ", range(1, 13), strict=True):
    for year in (2000, 2026, 2099):
        h = label(f"{code}{year % 100:02d}")
        ok(
            call("DT.MARKET_TENOR.YEAR", h) == year
            and call("DT.MARKET_TENOR.MONTH", h) == month,
            f"futures {code}{year % 100:02d}",
        )

# ---- roll: the one place a tenor is added to a date ----

CONVENTIONS = ["NONE", f"FOLLOWING,{CALENDAR}", f"MODFOLLOWING,{CALENDAR}"]
DURATIONS = [
    "0D", "1D", "3D", "-1D", "0W", "1W", "-2W", "0M", "1M", "3M", "12M", "-1M", "-12M",
    "0Y", "1Y", "-1Y", "1B", "2B", "5B", "-1B", "-3B",
]  # fmt: skip
STARTS = [D(2026, 11, 20) + dt.timedelta(i) for i in range(0, 80, 3)] + [
    D(2024, 2, 29),
    D(2023, 12, 31),
    D(2026, 1, 31),
    D(2026, 8, 31),
]
for text in CONVENTIONS:
    rule = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", text, cell=cell())
    for start in STARTS:
        for duration in DURATIONS:
            if duration.endswith("B") and text == "NONE":
                continue
            expected = expected_roll(text, start, duration)
            got = call("DT.BUSINESS_DAY_CONVENTION.ROLL", rule, serial(start), duration)
            ok(
                got == serial(expected),
                f"{text}: {start} + {duration} = {expected}, got {got}",
            )
            via_label = call(
                "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
                rule,
                serial(start),
                label(duration),
            )
            ok(via_label == got, f"{text}: {start} + market tenor {duration}")

none = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", "NONE", cell=cell())
for start, duration, expected in (
    (D(2026, 1, 31), "1M", D(2026, 2, 28)),
    (D(2024, 1, 31), "1M", D(2024, 2, 29)),
    (D(2024, 2, 29), "1Y", D(2025, 2, 28)),
    (D(2024, 2, 29), "4Y", D(2028, 2, 29)),
    (D(2026, 12, 31), "1D", D(2027, 1, 1)),
    (D(2000, 6, 15), "99Y", D(2099, 6, 15)),
):
    ok(
        call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(start), duration)
        == serial(expected),
        f"{start} + {duration}",
    )
ok(
    call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 31)), "1m")
    == call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 31)), "+01M"),
    "case and sign do not matter",
)
ok(
    call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, None, "1M") == "#N/A",
    "an empty date cell stays empty (#N/A)",
)

frn = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", f"FRN,{CALENDAR}", cell=cell())
for start, duration, expected in (
    (D(2026, 11, 30), "1M", D(2026, 12, 31)),
    (D(2026, 12, 31), "1M", D(2027, 1, 29)),
    (D(2026, 12, 31), "2M", D(2027, 2, 26)),
    (D(2026, 12, 31), "1Y", D(2027, 12, 31)),
):
    ok(
        call("DT.BUSINESS_DAY_CONVENTION.ROLL", frn, serial(start), duration)
        == serial(expected),
        f"FRN {start} + {duration}",
    )

for text in ("3Q", "M", "1.5M", "1M ", "x", "+-3M", "2147483648D", "", "INVALID"):
    bad = call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 1)), text)
    ok(is_error(bad), f"roll by '{text}' is an error ({bad})")
for text in ("ON", "TN", "SN", "SPOT", "Z27", "BJAN", "1ECB", "0IM"):
    bad = call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 1)), text)
    ok(is_error(bad), f"roll by the label text {text} is an error")
for duration in ("1B", "-1B"):
    bad = call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 5)), duration)
    ok(
        is_error(bad) and "alendar" in call("DT.LASTERROR"),
        f"{duration} needs a calendar",
    )
for duration in ("99999Y", "-99999Y"):
    bad = call("DT.BUSINESS_DAY_CONVENTION.ROLL", none, serial(D(2026, 1, 1)), duration)
    ok(
        is_error(bad) and "year range" in call("DT.LASTERROR"),
        f"{duration} is out of range",
    )
for text in ("ON", "TN", "SN", "SPOT", "Z27", "BJAN", "EDEC", "1ECB", "-2BOE"):
    for convention in ("NONE", f"FOLLOWING,{CALENDAR}", "IMM"):
        rule = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", convention, cell=cell())
        bad = call(
            "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
            rule,
            serial(D(2026, 1, 5)),
            label(text),
        )
        ok(
            is_error(bad) and "only durations and IMM" in call("DT.LASTERROR"),
            f"{convention} rejects {text}",
        )

# ---- IMM offsets ----

for text in CONVENTIONS:
    rule = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", text, cell=cell())
    for offset in ("-1IM", "0IM", "1IM"):
        bad = call(
            "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
            rule,
            serial(D(2027, 2, 1)),
            label(offset),
        )
        ok(
            is_error(bad) and "requires an IMM convention" in call("DT.LASTERROR"),
            f"{text} rejects {offset}",
        )
for start in STARTS[:12]:
    for months in (-14, -1, 0, 1, 2, 14):
        target = add_months(start, months)
        expected = third_wednesday(target.year, target.month)
        got = call(
            "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
            "IMM",
            serial(start),
            label(f"{months}IM"),
        )
        ok(got == serial(expected), f"IMM: {start} + {months}IM")
for name in ("IMM", "IMMAUD", "IMMCAD", "IMMNZD", "IMMCDS"):
    rule = call("DT.BUSINESS_DAY_CONVENTION.FROM_STRING", name, cell=cell())
    for start in (D(2026, 1, 1), D(2026, 1, 31), D(2024, 2, 29)):
        for months in (-13, -1, 0, 1, 12, 25):
            ok(
                call(
                    "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
                    rule,
                    serial(start),
                    label(f"{months}IM"),
                )
                == call(
                    "DT.BUSINESS_DAY_CONVENTION.ROLL", rule, serial(start), f"{months}M"
                ),
                f"{name}: {start} + {months}IM is {months}M",
            )

# ---- settlement, named months, meetings ----


def weekday_step(d: dt.date) -> dt.date:
    d += dt.timedelta(1)
    while d.weekday() >= 5:
        d += dt.timedelta(1)
    return d


def weekday_advance(d: dt.date, count: int) -> dt.date:
    for _ in range(count):
        d = weekday_step(d)
    return d


for lag in (0, 1, 2, 3, 5):
    for i in range(14):
        trade = D(2027, 1, 4) + dt.timedelta(i)
        if trade.weekday() >= 5:
            continue
        t = serial(trade)
        spot = weekday_advance(trade, lag)
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_START", label("ON"), t, weekends, lag)
            == t,
            f"ON {trade}",
        )
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_END", label("ON"), t, weekends, lag)
            == serial(weekday_step(trade)),
            f"ON end {trade}",
        )
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_START", label("TN"), t, weekends, lag)
            == serial(weekday_step(trade)),
            f"TN {trade}",
        )
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_END", label("TN"), t, weekends, lag)
            == serial(weekday_advance(trade, 2)),
            f"TN end {trade}",
        )
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_START", label("SN"), t, weekends, lag)
            == serial(spot),
            f"SN {trade} lag {lag}",
        )
        ok(
            call("DT.MARKET_TENOR.SETTLEMENT_END", label("SN"), t, weekends, lag)
            == serial(weekday_step(spot)),
            f"SN end {trade} lag {lag}",
        )
        ok(
            call("DT.MARKET_TENOR.SPOT_DATE", label("SPOT"), t, weekends, lag)
            == serial(spot),
            f"SPOT {trade} lag {lag}",
        )
thursday = serial(D(2026, 12, 24))
ok(
    call("DT.MARKET_TENOR.SPOT_DATE", label("SPOT"), thursday, closed, 2)
    == serial(D(2026, 12, 30)),
    "spot over the holidays",
)
ok(
    call("DT.MARKET_TENOR.SETTLEMENT_START", label("TN"), thursday, closed, 2)
    == serial(D(2026, 12, 29)),
    "TN over the holidays",
)

friday = serial(D(2027, 1, 8))
for text in ("ON", "TN", "SN"):
    ok(
        is_error(
            call("DT.MARKET_TENOR.SETTLEMENT_START", label(text), friday, weekends, -1)
        ),
        f"{text} with a negative lag",
    )
    ok(
        is_error(
            call("DT.MARKET_TENOR.SETTLEMENT_START", label(text), None, weekends, 2)
        ),
        f"{text} with no date",
    )
    ok(
        is_error(call("DT.MARKET_TENOR.SPOT_DATE", label(text), friday, weekends, 2)),
        f"{text} is not spot",
    )
ok(
    is_error(
        call("DT.MARKET_TENOR.SETTLEMENT_START", label("SPOT"), friday, weekends, 2)
    ),
    "SPOT has no interval",
)
ok(
    is_error(call("DT.MARKET_TENOR.SPOT_DATE", label("SPOT"), friday, weekends, -1)),
    "spot with a negative lag",
)
for text, kind in (
    ("3M", "DURATION"),
    ("ON", "SETTLEMENT"),
    ("0IM", "IMM"),
    ("Z27", "FUTURE"),
    ("BJAN", "NAMED_MONTH"),
    ("1ECB", "POLICY_MEETING"),
):
    h = label(text)
    if kind != "SETTLEMENT":
        ok(
            is_error(call("DT.MARKET_TENOR.SETTLEMENT_START", h, friday, weekends, 2)),
            f"{text} settlement start",
        )
    if kind != "FUTURE":
        ok(is_error(call("DT.MARKET_TENOR.YEAR", h)), f"{text} year")
        ok(is_error(call("DT.MARKET_TENOR.MONTH", h)), f"{text} month")
    if kind != "NAMED_MONTH":
        ok(
            is_error(call("DT.MARKET_TENOR.MONTH_BOUNDARY", h, 2027)),
            f"{text} month boundary",
        )

NAMES = "JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC".split()
for month in range(1, 13):
    for year in (2000, 2024, 2025, 2100):  # Excel serials start in 1900
        last = pycalendar.monthrange(year, month)[1]
        ok(
            call("DT.MARKET_TENOR.MONTH_BOUNDARY", label(f"B{NAMES[month - 1]}"), year)
            == serial(D(year, month, 1)),
            f"B{NAMES[month - 1]} {year}",
        )
        ok(
            call("DT.MARKET_TENOR.MONTH_BOUNDARY", label(f"E{NAMES[month - 1]}"), year)
            == serial(D(year, month, last)),
            f"E{NAMES[month - 1]} {year}",
        )
for year in (0, -1, 32768):
    ok(
        is_error(call("DT.MARKET_TENOR.MONTH_BOUNDARY", label("BJAN"), year)),
        f"year {year}",
    )

BANKS = ["FOMC", "ECB", "BOE", "BOJ", "SNB", "BOC", "RBA", "RBNZ", "NOB", "RIKS"]
for index, bank in enumerate(BANKS, start=1):
    ok(
        call("DT.MARKET_TENOR.EQUAL_TO", label(f"1{bank}"), label(f"1CB[{index}]"))
        is True,
        f"{bank} by index",
    )
    ok(
        call("DT.MARKET_TENOR.TO_STRING", label(f"1CB[{index}]")) == f"1{bank}",
        f"{bank} prints by name",
    )

decisions = call(
    "DT.CALENDAR_DATES.NEW",
    [[serial(d)] for d in (D(2027, 2, 4), D(2027, 3, 18), D(2027, 4, 29))],
    cell=cell(),
)
for text, reference, expected in (
    ("2ECB", D(2027, 1, 1), D(2027, 3, 18)),
    ("-1ECB", D(2027, 3, 18), D(2027, 2, 4)),
):
    got = call(
        "DT.MARKET_TENOR.MEETING_DATE", label(text), serial(reference), 2, decisions
    )
    ok(got == serial(expected), f"{text} from {reference}: {got}")
ok(
    is_error(
        call(
            "DT.MARKET_TENOR.MEETING_DATE",
            label("1ECB"),
            serial(D(2027, 1, 1)),
            3,
            decisions,
        )
    ),
    "another bank's meetings",
)

# ---- the only way to add a tenor to a date ----

takers = {
    name
    for name, entry in xl.functions.items()
    if name.startswith("DT.")
    and any(
        a in entry["arguments"]
        for a in ("d", "trade", "reference", "base_date", "date")
    )
    and any(a in entry["arguments"] for a in ("t", "market_tenor", "frequency", "step"))
}
# ROLL and ROLL_MARKET_TENOR add a tenor. The functions of a market tenor find the date
# a label names (spot, a settlement interval, a policy meeting) from inputs a label
# cannot hold; they do not add it.
ok(
    takers
    == {
        "DT.BUSINESS_DAY_CONVENTION.ROLL",
        "DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR",
        "DT.MARKET_TENOR.MEETING_DATE",
        "DT.MARKET_TENOR.SETTLEMENT_END",
        "DT.MARKET_TENOR.SETTLEMENT_START",
        "DT.MARKET_TENOR.SPOT_DATE",
    },
    f"functions taking a date and a tenor: {sorted(takers)}",
)
for name in xl.functions:
    short = name.rsplit(".", 1)[-1]
    ok(
        short
        not in {"ADD", "PLUS", "MINUS", "ADVANCE", "NEXT", "PREVIOUS", "SUBTRACT"},
        f"{name} is not tenor arithmetic",
    )
tenor_functions = sorted(
    name.rsplit(".", 1)[-1]
    for name in xl.functions
    if name.startswith("DT.MARKET_TENOR.")
)
ok(
    tenor_functions
    == sorted(
        "NEW FROM_STRING TO_STRING SETTLEMENT_START SETTLEMENT_END SPOT_DATE "
        "YEAR MONTH MONTH_BOUNDARY MEETING_DATE EQUAL_TO HASH".split()
    ),
    f"the market tenor functions: {tenor_functions}",
)

call("DT.CALENDAR.UNREGISTER_CALENDAR", CALENDAR)
print(f"ALL {n} TENOR EXCEL CHECKS PASSED")
