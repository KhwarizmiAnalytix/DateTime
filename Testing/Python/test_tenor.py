# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every use of a tenor through the Python binding.

A tenor is a value in the bindings: a string for a duration, a ``MarketTenor`` for every kind
of label. A tenor is added to a date in one place only, ``BusinessDayConvention.roll``. The
expected dates come from ``datetime`` and ``calendar`` here, never from the library.
"""

from __future__ import annotations

import calendar as pycalendar
import datetime as dt
import re
from collections.abc import Callable, Iterator

import pytest

from .conftest import kdt

D = dt.date
Kind = kdt.MarketTenorKind
parse = kdt.BusinessDayConvention.from_string
Register = Callable[[str, object], object]

HOLIDAYS = [D(2026, 12, 25), D(2026, 12, 28), D(2027, 1, 1), D(2027, 3, 26)]
CALENDAR = "TENOR_TEST"


# ---------------------------------------------------------------------------
# What the library must agree with: plain date arithmetic
# ---------------------------------------------------------------------------


def month_end(year: int, month: int) -> int:
    return pycalendar.monthrange(year, month)[1]


def add_months(d: dt.date, months: int) -> dt.date:
    year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
    return D(year, month + 1, min(d.day, month_end(year, month + 1)))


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


def mod_preceding(d: dt.date) -> dt.date:
    result = preceding(d)
    return result if result.month == d.month else following(d)


def is_last_business_day(d: dt.date) -> bool:
    return is_business_day(d) and step(d, 1).month != d.month


def last_business_day(year: int, month: int) -> dt.date:
    return preceding(D(year, month, month_end(year, month)))


def business_days(d: dt.date, count: int) -> dt.date:
    for _ in range(abs(count)):
        d = step(d, 1 if count > 0 else -1)
    return d


ADJUST: dict[str, Callable[[dt.date], dt.date]] = {
    "NONE": lambda d: d,
    f"FOLLOWING,{CALENDAR}": following,
    f"PRECEDING,{CALENDAR}": preceding,
    f"MODFOLLOWING,{CALENDAR}": mod_following,
    f"MODPRECEDING,{CALENDAR}": mod_preceding,
    f"FRN,{CALENDAR}": mod_following,
}


def expected_roll(convention: str, d: dt.date, label: str) -> dt.date:
    """The ``business_day_convention::roll`` rules, written out."""
    count, unit = int(label[:-1]), label[-1].upper()
    adjust = ADJUST[convention]
    if count == 0:
        return adjust(d)
    if unit == "D":
        return d + dt.timedelta(count)
    if unit == "B":
        return business_days(d, count)
    if unit == "W":
        return adjust(d + dt.timedelta(7 * count))
    months = count * (12 if unit == "Y" else 1)
    if convention.startswith("FRN") and months > 0 and is_last_business_day(d):
        target = add_months(d, months)
        return last_business_day(target.year, target.month)
    return adjust(add_months(d, months))


@pytest.fixture(autouse=True)
def calendar(register: Register) -> Iterator[None]:
    register(CALENDAR, kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, HOLIDAYS))
    yield


# ---------------------------------------------------------------------------
# Labels: every kind, its text, its equality
# ---------------------------------------------------------------------------

LABELS = [
    # duration: any count, any of D B W M Y, either case, an optional sign
    ("3M", Kind.DURATION, "3m"),
    ("3m", Kind.DURATION, "3m"),
    ("+3M", Kind.DURATION, "3m"),
    ("-3M", Kind.DURATION, "-3m"),
    ("0D", Kind.DURATION, "0d"),
    ("1D", Kind.DURATION, "1d"),
    ("30d", Kind.DURATION, "30d"),
    ("5B", Kind.DURATION, "5b"),
    ("-2b", Kind.DURATION, "-2b"),
    ("2W", Kind.DURATION, "2w"),
    ("1Y", Kind.DURATION, "1y"),
    ("12M", Kind.DURATION, "12m"),
    ("120Y", Kind.DURATION, "120y"),
    ("007D", Kind.DURATION, "7d"),
    # settlement: ON, TN, SN and SPOT, with the slash forms, in any case
    ("ON", Kind.SETTLEMENT, "ON"),
    ("on", Kind.SETTLEMENT, "ON"),
    ("O/N", Kind.SETTLEMENT, "ON"),
    ("TN", Kind.SETTLEMENT, "TN"),
    ("T/N", Kind.SETTLEMENT, "TN"),
    ("SN", Kind.SETTLEMENT, "SN"),
    ("s/n", Kind.SETTLEMENT, "SN"),
    ("SPOT", Kind.SETTLEMENT, "SPOT"),
    ("Spot", Kind.SETTLEMENT, "SPOT"),
    # IMM offsets: a signed count of IMM months
    ("0IM", Kind.IMM, "0IM"),
    ("1IM", Kind.IMM, "1IM"),
    ("+2im", Kind.IMM, "2IM"),
    ("-1IM", Kind.IMM, "-1IM"),
    ("12IM", Kind.IMM, "12IM"),
    # futures contracts: month code and two digits, or month name and two digits
    ("F26", Kind.FUTURE, "F26"),
    ("Z27", Kind.FUTURE, "Z27"),
    ("z27", Kind.FUTURE, "Z27"),
    ("DEC27", Kind.FUTURE, "Z27"),
    ("jan26", Kind.FUTURE, "F26"),
    ("H00", Kind.FUTURE, "H00"),
    ("Z99", Kind.FUTURE, "Z99"),
    # named months: the first or the last day of a month, with no year
    ("BJAN", Kind.NAMED_MONTH, "BJAN"),
    ("EJAN", Kind.NAMED_MONTH, "EJAN"),
    ("bfeb", Kind.NAMED_MONTH, "BFEB"),
    ("EDEC", Kind.NAMED_MONTH, "EDEC"),
    # policy meetings: the n-th meeting of a central bank
    ("1ECB", Kind.POLICY_MEETING, "1ECB"),
    ("3boe", Kind.POLICY_MEETING, "3BOE"),
    ("-1FOMC", Kind.POLICY_MEETING, "-1FOMC"),
    ("2RIKS", Kind.POLICY_MEETING, "2RIKS"),
    ("1CB[3]", Kind.POLICY_MEETING, "1BOE"),
]


@pytest.mark.parametrize(("text", "kind", "canonical"), LABELS)
def test_label(text: str, kind: object, canonical: str) -> None:
    label = kdt.MarketTenor(text)
    assert label.kind() == kind
    assert label.to_string() == canonical
    # the canonical text is a label that means the same
    again = kdt.MarketTenor(canonical)
    assert again == label
    assert again.to_string() == canonical
    assert kdt.MarketTenor.from_string(text) == label


@pytest.mark.parametrize("code", "FGHJKMNQUVXZ")
def test_every_futures_month_code(code: str) -> None:
    months = "JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC".split()
    month = "FGHJKMNQUVXZ".index(code) + 1
    for year in (2000, 2026, 2099):
        label = kdt.MarketTenor(f"{code}{year % 100:02d}")
        assert label.kind() == Kind.FUTURE
        assert (label.year(), label.month()) == (year, month)
        assert label == kdt.MarketTenor(f"{months[month - 1]}{year % 100:02d}")


@pytest.mark.parametrize("month", range(1, 13))
def test_named_months_resolve_in_any_year(month: int) -> None:
    names = "JAN FEB MAR APR MAY JUN JUL AUG SEP OCT NOV DEC".split()
    for year in (1, 1900, 2000, 2024, 2025, 2100, 9999):
        first = kdt.MarketTenor(f"B{names[month - 1]}").month_boundary(year)
        last = kdt.MarketTenor(f"E{names[month - 1]}").month_boundary(year)
        assert first == D(year, month, 1)
        assert last == D(year, month, month_end(year, month))


def test_equality_and_hash() -> None:
    same = [("DEC27", "Z27"), ("3M", "+3m"), ("S/N", "SN"), ("2IM", "+2im")]
    for a, b in same:
        assert kdt.MarketTenor(a) == kdt.MarketTenor(b)
        assert hash(kdt.MarketTenor(a)) == hash(kdt.MarketTenor(b))
    # one label per kind and the neighbours that must not compare equal
    different = ["3M", "6M", "3Y", "3B", "3D", "3W", "ON", "TN", "SN", "SPOT", "3IM"]
    different += ["Z27", "Z28", "H27", "BJAN", "EJAN", "BFEB", "1ECB", "2ECB", "1BOE"]
    different += ["-3M", "-3IM", "-1ECB"]
    labels = [kdt.MarketTenor(text) for text in different]
    for i, a in enumerate(labels):
        for j, b in enumerate(labels):
            assert (a == b) == (i == j), (different[i], different[j])
    assert len({hash(a) for a in labels}) == len(labels)
    assert len(set(labels)) == len(labels)
    assert kdt.MarketTenor("3M") != "3M"


def test_a_duration_and_its_equal_in_another_unit_differ() -> None:
    # 12M and 1Y are the same length but not the same label
    assert kdt.MarketTenor("12M") != kdt.MarketTenor("1Y")
    assert kdt.MarketTenor("7D") != kdt.MarketTenor("1W")


INVALID = [
    "",
    " ",
    "INVALID",
    "M",
    "D",
    "3",
    "3Q",
    "3 M",
    " 3M",
    "3M ",
    "1.5M",
    "1,5M",
    "--3M",
    "+-3M",
    "-+3M",
    "3MM",
    "M3",
    "x",
    "QUARTERLY",
    "ANNUAL",
    "2147483648D",
    "99999999999M",
    "-2147483649D",
    "2024-01-01",
    "20240101",
    "OCT",
    "BOCT27",
    "EOCT27",
    "BXXX",
    "EJANE",
    "Z7",
    "Z",
    "Z2027",
    "I27",
    "DEC7",
    "DEC2027",
    "0ECB",
    "ECB",
    "1XYZ",
    "1CB[]",
    "1CB[x]",
    "1CB[0]",
    "1CB[11]",
    "1CB[99]",
    "IM",
    "1.5IM",
    "-",
    "+",
    "ON1",
    "SPOTT",
    "S/T",
    "SS/N",
]


@pytest.mark.parametrize("text", INVALID)
def test_text_that_is_no_label(text: str) -> None:
    with pytest.raises(ValueError):
        kdt.MarketTenor(text)


def test_the_error_names_the_text() -> None:
    for text, piece in (("3Q", "'Q'"), ("QUARTERLY", "'QUARTERLY'"), ("BXXX", "'XXX'")):
        with pytest.raises(ValueError, match=re.escape(piece)):
            kdt.MarketTenor(text)


def test_futures_years_stay_in_this_century() -> None:
    with pytest.raises(ValueError):
        kdt.MarketTenor("Z100")
    assert kdt.MarketTenor("Z00").year() == 2000
    assert kdt.MarketTenor("Z99").year() == 2099


def test_the_kinds_and_units_are_enums() -> None:
    assert [k.name for k in Kind] == [
        "DURATION",
        "SETTLEMENT",
        "IMM",
        "FUTURE",
        "NAMED_MONTH",
        "POLICY_MEETING",
    ]
    assert [k.value for k in Kind] == [0, 1, 2, 3, 4, 5]
    assert {u.name: u.value for u in kdt.TenorUnit} == {
        "INVALID": -1,
        "DAY": 0,
        "BUSINESS_DAY": 1,
        "WEEK": 2,
        "MONTH": 3,
        "YEAR": 4,
    }


# ---------------------------------------------------------------------------
# Adding a duration to a date: BusinessDayConvention.roll
# ---------------------------------------------------------------------------

START_DATES = (
    [D(2026, 11, 20) + dt.timedelta(i) for i in range(0, 80)]  # holidays and weekends
    + [
        D(2024, 2, 28),
        D(2024, 2, 29),
        D(2024, 3, 31),
        D(2023, 12, 31),
    ]  # leap day, month ends
    + [D(2026, 1, 31), D(2026, 5, 31), D(2026, 8, 31), D(2026, 11, 30)]
)
DURATIONS = [
    "0D", "1D", "2D", "3D", "10D", "-1D", "-3D", "-10D",
    "0W", "1W", "2W", "-1W", "-2W",
    "0M", "1M", "2M", "3M", "6M", "11M", "12M", "13M", "-1M", "-3M", "-12M",
    "0Y", "1Y", "2Y", "10Y", "-1Y", "-2Y",
    "1B", "2B", "3B", "5B", "-1B", "-2B", "-5B",
]  # fmt: skip


@pytest.mark.parametrize("convention", list(ADJUST))
def test_roll_by_duration_matches_plain_date_arithmetic(convention: str) -> None:
    rule = parse(convention)
    needs_calendar = convention != "NONE"
    for start in START_DATES:
        for label in DURATIONS:
            if label.upper().endswith("B") and not needs_calendar:
                continue
            if convention.startswith("FRN") and label.upper().endswith(("M", "Y")):
                if label.startswith("-") and is_last_business_day(start):
                    continue  # walks backwards through previous(): checked below
            expected = expected_roll(convention, start, label)
            assert rule.roll(start, label) == expected, (convention, start, label)
            # a market tenor that holds the duration gives the same date
            assert rule.roll(start, kdt.MarketTenor(label)) == expected


def test_roll_is_case_and_sign_blind() -> None:
    rule = parse(f"FOLLOWING,{CALENDAR}")
    start = D(2026, 11, 13)
    assert (
        rule.roll(start, "1m")
        == rule.roll(start, "+1M")
        == rule.roll(start, "1M")
        == rule.roll(start, "01M")
    )
    assert rule.roll(start, "1w") == rule.roll(start, "1W") == D(2026, 11, 20)


def test_unadjusted_days_may_land_on_a_holiday_but_other_units_are_adjusted() -> None:
    rule = parse(f"FOLLOWING,{CALENDAR}")
    assert rule.roll(D(2026, 12, 24), "1D") == D(2026, 12, 25)  # not adjusted
    assert rule.roll(D(2026, 12, 24), "1B") == D(2026, 12, 29)  # skips the holidays
    assert rule.roll(D(2026, 12, 18), "1W") == D(2026, 12, 29)  # 25th and 28th closed
    assert rule.roll(D(2026, 11, 25), "1M") == D(2026, 12, 29)
    assert rule.roll(D(2026, 12, 25), "0D") == D(2026, 12, 29)  # a zero tenor adjusts
    assert rule.roll(D(2026, 12, 24), "0D") == D(2026, 12, 24)


def test_month_ends_and_leap_days() -> None:
    rule = parse("NONE")
    for start, label, expected in (
        (D(2026, 1, 31), "1M", D(2026, 2, 28)),
        (D(2024, 1, 31), "1M", D(2024, 2, 29)),
        (D(2026, 3, 31), "-1M", D(2026, 2, 28)),
        (D(2026, 1, 30), "1M", D(2026, 2, 28)),
        (D(2026, 5, 31), "1M", D(2026, 6, 30)),
        (D(2024, 2, 29), "1Y", D(2025, 2, 28)),
        (D(2024, 2, 29), "4Y", D(2028, 2, 29)),
        (D(2024, 2, 29), "-1Y", D(2023, 2, 28)),
        (D(2024, 2, 29), "12M", D(2025, 2, 28)),
        (D(2026, 8, 31), "6M", D(2027, 2, 28)),
        (D(2026, 12, 31), "2M", D(2027, 2, 28)),
        (D(2026, 12, 31), "1M", D(2027, 1, 31)),
        (D(2026, 1, 1), "-1D", D(2025, 12, 31)),
        (D(2026, 12, 31), "1D", D(2027, 1, 1)),
        (D(2026, 3, 1), "-1D", D(2026, 2, 28)),
        (D(2026, 2, 28), "1W", D(2026, 3, 7)),
    ):
        assert rule.roll(start, label) == expected, (start, label)


def test_a_long_tenor_keeps_the_day_of_month() -> None:
    rule = parse("NONE")
    for years in (1, 5, 30, 99, 100, 500):
        assert rule.roll(D(2000, 6, 15), f"{years}Y") == D(2000 + years, 6, 15)
        assert rule.roll(D(2000, 6, 15), f"{12 * years}M") == D(2000 + years, 6, 15)


def test_frn_follows_the_last_business_day_of_the_month() -> None:
    rule = parse(f"FRN,{CALENDAR}")
    # 30 Nov 2026 is the last business day of November
    assert rule.roll(D(2026, 11, 30), "1M") == D(2026, 12, 31)
    assert rule.roll(D(2026, 12, 31), "1M") == D(2027, 1, 29)  # 31 Jan is a Sunday
    assert rule.roll(D(2026, 12, 31), "2M") == D(2027, 2, 26)  # 28 Feb is a Sunday
    assert rule.roll(D(2026, 12, 31), "1Y") == D(2027, 12, 31)
    assert rule.roll(D(2026, 12, 31), "3M") == D(2027, 3, 31)
    # a date that is not the last business day follows the modified following rule
    assert rule.roll(D(2026, 11, 27), "1M") == mod_following(D(2026, 12, 27))
    # with days, weeks and zero the rule is the modified following one
    for label in ("0D", "3D", "1W", "2B"):
        assert rule.roll(D(2026, 11, 30), label) == expected_roll(
            f"MODFOLLOWING,{CALENDAR}", D(2026, 11, 30), label
        )
    # backwards: still a business day
    for start in START_DATES:
        for label in ("-1M", "-3M", "-1Y"):
            assert is_business_day(rule.roll(start, label)), (start, label)


def test_roll_of_an_invalid_date_is_an_invalid_date() -> None:
    rule = parse(f"FOLLOWING,{CALENDAR}")
    for label in ("1D", "1B", "1M", "1Y", "0D"):
        assert rule.roll(None, label) is None
        assert rule.roll(None, kdt.MarketTenor(label)) is None


@pytest.mark.parametrize("text", ["3Q", "M", "1.5M", "1M ", "x", "+-3M", "2147483648D"])
def test_roll_by_text_that_is_not_a_duration(text: str) -> None:
    with pytest.raises(ValueError, match="[Tt]enor"):
        parse("NONE").roll(D(2026, 1, 1), text)


@pytest.mark.parametrize("text", ["", "INVALID"])
def test_roll_by_an_empty_tenor(text: str) -> None:
    with pytest.raises(ValueError, match="invalid tenor"):
        parse("NONE").roll(D(2026, 1, 1), text)


@pytest.mark.parametrize(
    "text", ["ON", "TN", "SN", "SPOT", "Z27", "BJAN", "1ECB", "0IM"]
)
def test_roll_by_text_takes_durations_only(text: str) -> None:
    # the other kinds go through MarketTenor, where the convention rejects or computes them
    with pytest.raises(ValueError):
        parse("NONE").roll(D(2026, 1, 1), text)


def test_business_days_need_a_calendar() -> None:
    for label in ("1B", "-1B", "5B"):
        with pytest.raises(ValueError, match="[Cc]alendar"):
            parse("NONE").roll(D(2026, 1, 5), label)
        with pytest.raises(ValueError, match="[Cc]alendar"):
            parse("NONE").roll(D(2026, 1, 5), kdt.MarketTenor(label))
    parse("NONE").roll(D(2026, 1, 5), "5D")


def test_a_result_outside_the_calendar_is_an_error() -> None:
    rule = parse("NONE")
    for label in ("99999Y", "-99999Y", "1200000M"):
        with pytest.raises(ValueError, match="year range"):
            rule.roll(D(2026, 1, 1), label)
    with pytest.raises(OverflowError, match="10000"):
        rule.roll(D(9999, 12, 31), "1D")
    with pytest.raises(OverflowError):
        rule.roll(D(9999, 12, 31), "1Y")
    assert rule.roll(D(1, 1, 1), "0D") == D(1, 1, 1)
    assert rule.roll(D(9998, 12, 31), "1Y") == D(9999, 12, 31)
    # beyond what Python can hold: an error, never a wrong date
    with pytest.raises((OverflowError, TypeError, ValueError)):
        rule.roll(D(2026, 1, 1), "2147483647D")


def test_the_convention_that_ignores_the_tenor_unit() -> None:
    # the month-end rule is applied to the date after the tenor is added
    rule = parse("EOM")
    assert rule.roll(D(2026, 1, 15), "1M") == D(2026, 2, 28)
    assert rule.roll(D(2026, 1, 15), "2W") == D(2026, 1, 31)
    assert rule.roll(D(2026, 1, 15), "1D") == D(2026, 1, 16)  # days: no adjustment
    assert rule.roll(D(2026, 1, 15), "0D") == D(2026, 1, 31)


# ---------------------------------------------------------------------------
# IMM offsets
# ---------------------------------------------------------------------------


def third_wednesday(year: int, month: int) -> dt.date:
    first = D(year, month, 1)
    return first + dt.timedelta((2 - first.weekday()) % 7 + 14)


@pytest.mark.parametrize(
    "convention", ["NONE", "FOLLOWING", "MODFOLLOWING", "PRECEDING"]
)
def test_imm_offsets_land_on_the_third_wednesday(convention: str) -> None:
    # a convention without IMM rules adjusts the third Wednesday of the month
    text = convention if convention == "NONE" else f"{convention},{CALENDAR}"
    rule = parse(text)
    for start in START_DATES[:40]:
        for n in (-14, -5, -1, 0, 1, 2, 5, 14):
            target = add_months(start, n)
            expected = ADJUST[text](third_wednesday(target.year, target.month))
            assert rule.roll(start, kdt.MarketTenor(f"{n}IM")) == expected, (start, n)


def test_imm_offset_holiday_is_adjusted() -> None:
    wednesday = third_wednesday(2027, 3)
    assert wednesday == D(2027, 3, 17)
    rule = parse(f"FOLLOWING,{CALENDAR}")
    assert rule.roll(D(2027, 2, 1), kdt.MarketTenor("1IM")) == wednesday
    # the day before a holiday third Wednesday: use a calendar that closes it
    kdt.CalendarRegistry.register_calendar(
        "TENOR_IMM", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [wednesday])
    )
    try:
        assert parse("FOLLOWING,TENOR_IMM").roll(
            D(2027, 2, 1), kdt.MarketTenor("1IM")
        ) == D(2027, 3, 18)
        assert parse("PRECEDING,TENOR_IMM").roll(
            D(2027, 2, 1), kdt.MarketTenor("1IM")
        ) == D(2027, 3, 16)
    finally:
        kdt.CalendarRegistry.unregister_calendar("TENOR_IMM")


@pytest.mark.parametrize("name", ["IMM", "IMMAUD", "IMMCAD", "IMMNZD", "IMM_CDS"])
def test_an_explicit_imm_convention_applies_its_rule_to_the_month_offset(
    name: str,
) -> None:
    # nIM with an IMM convention is the convention applied to d + n months
    convention = parse(name)
    for start in (D(2026, 1, 1), D(2026, 1, 31), D(2026, 12, 20), D(2024, 2, 29)):
        for n in (-13, -3, -1, 0, 1, 2, 12, 25):
            assert convention.roll(start, kdt.MarketTenor(f"{n}IM")) == convention.roll(
                start, f"{n}M"
            ), (name, start, n)


def test_a_zero_imm_offset_is_this_months_third_wednesday() -> None:
    rule = parse("NONE")
    assert rule.roll(D(2027, 1, 1), kdt.MarketTenor("0IM")) == D(2027, 1, 20)
    assert rule.roll(D(2027, 1, 31), kdt.MarketTenor("0IM")) == D(2027, 1, 20)


def test_an_imm_offset_from_an_invalid_date_is_an_error() -> None:
    # unlike a duration, an IMM offset cannot be computed from no date
    with pytest.raises(ValueError):
        parse("NONE").roll(None, kdt.MarketTenor("1IM"))


@pytest.mark.parametrize(
    "text", ["ON", "TN", "SN", "SPOT", "Z27", "BJAN", "EDEC", "1ECB", "-2BOE"]
)
def test_roll_rejects_the_labels_that_need_other_inputs(text: str) -> None:
    for convention in ("NONE", f"FOLLOWING,{CALENDAR}", "IMM"):
        with pytest.raises(ValueError, match="only durations and IMM"):
            parse(convention).roll(D(2026, 1, 5), kdt.MarketTenor(text))


# ---------------------------------------------------------------------------
# Settlement labels
# ---------------------------------------------------------------------------


@pytest.fixture
def weekdays() -> object:
    return kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)


def weekday_step(d: dt.date, direction: int = 1) -> dt.date:
    d += dt.timedelta(direction)
    while d.weekday() >= 5:
        d += dt.timedelta(direction)
    return d


def weekday_advance(d: dt.date, count: int) -> dt.date:
    for _ in range(count):
        d = weekday_step(d)
    return d


TRADE_DATES = [D(2027, 1, 4) + dt.timedelta(i) for i in range(0, 14)]


@pytest.mark.parametrize("lag", [0, 1, 2, 3, 5])
def test_settlement_intervals(lag: int, weekdays: object) -> None:
    for trade in TRADE_DATES:
        if trade.weekday() >= 5:
            continue  # the trade date is a business day
        on = kdt.MarketTenor("ON")
        assert on.settlement_start(trade, weekdays, lag) == trade
        assert on.settlement_end(trade, weekdays, lag) == weekday_step(trade)
        tn = kdt.MarketTenor("TN")
        assert tn.settlement_start(trade, weekdays, lag) == weekday_step(trade)
        assert tn.settlement_end(trade, weekdays, lag) == weekday_advance(trade, 2)
        sn = kdt.MarketTenor("SN")
        spot = weekday_advance(trade, lag)
        assert sn.settlement_start(trade, weekdays, lag) == spot
        assert sn.settlement_end(trade, weekdays, lag) == weekday_step(spot)
        assert kdt.MarketTenor("SPOT").spot_date(trade, weekdays, lag) == spot


def test_settlement_on_a_calendar_with_holidays() -> None:
    rule_calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, HOLIDAYS)
    thursday = D(2026, 12, 24)
    assert kdt.MarketTenor("SPOT").spot_date(thursday, rule_calendar, 2) == D(
        2026, 12, 30
    )
    assert kdt.MarketTenor("SN").settlement_start(thursday, rule_calendar, 2) == D(
        2026, 12, 30
    )
    assert kdt.MarketTenor("SN").settlement_end(thursday, rule_calendar, 2) == D(
        2026, 12, 31
    )
    assert kdt.MarketTenor("TN").settlement_start(thursday, rule_calendar, 2) == D(
        2026, 12, 29
    )
    assert kdt.MarketTenor("TN").settlement_end(thursday, rule_calendar, 2) == D(
        2026, 12, 30
    )


def test_the_settlement_methods_check_their_inputs(weekdays: object) -> None:
    friday = D(2027, 1, 8)
    for text in ("ON", "TN", "SN"):
        label = kdt.MarketTenor(text)
        with pytest.raises(ValueError):
            label.settlement_start(friday, weekdays, -1)
        with pytest.raises(ValueError):
            label.settlement_end(friday, weekdays, -1)
        with pytest.raises(ValueError):
            label.settlement_start(None, weekdays, 2)
        with pytest.raises(ValueError):
            kdt.MarketTenor("SPOT").settlement_start(friday, weekdays, 2)
    with pytest.raises(ValueError):
        kdt.MarketTenor("SPOT").spot_date(friday, weekdays, -1)
    with pytest.raises(ValueError):
        kdt.MarketTenor("SPOT").spot_date(None, weekdays, 2)
    for text in ("ON", "TN", "SN"):
        with pytest.raises(ValueError):
            kdt.MarketTenor(text).spot_date(friday, weekdays, 2)


def test_only_the_right_kind_has_each_accessor(weekdays: object) -> None:
    friday = D(2027, 1, 8)
    decisions = kdt.CalendarDates([friday])
    others = ["3M", "ON", "SPOT", "0IM", "Z27", "BJAN", "1ECB"]
    for text in others:
        label = kdt.MarketTenor(text)
        if label.kind() != Kind.SETTLEMENT:
            with pytest.raises(ValueError):
                label.settlement_start(friday, weekdays, 2)
            with pytest.raises(ValueError):
                label.settlement_end(friday, weekdays, 2)
            with pytest.raises(ValueError):
                label.spot_date(friday, weekdays, 2)
        if label.kind() != Kind.FUTURE:
            with pytest.raises(ValueError):
                label.year()
            with pytest.raises(ValueError):
                label.month()
        if label.kind() != Kind.NAMED_MONTH:
            with pytest.raises(ValueError):
                label.month_boundary(2027)
        if label.kind() != Kind.POLICY_MEETING:
            with pytest.raises(ValueError):
                label.meeting_date(friday, 1, decisions)


# ---------------------------------------------------------------------------
# Named months and futures contracts
# ---------------------------------------------------------------------------


def test_named_month_years_outside_the_range() -> None:
    label = kdt.MarketTenor("BJAN")
    for year in (0, -1, 32768):
        with pytest.raises(ValueError):
            label.month_boundary(year)
    with pytest.raises(OverflowError):
        label.month_boundary(32767)  # a valid year, but not one Python can hold
    assert kdt.MarketTenor("EFEB").month_boundary(2024) == D(2024, 2, 29)
    assert kdt.MarketTenor("EFEB").month_boundary(2100) == D(2100, 2, 28)
    assert kdt.MarketTenor("EFEB").month_boundary(2000) == D(2000, 2, 29)
    assert kdt.MarketTenor("EFEB").month_boundary(1900) == D(1900, 2, 28)


def test_a_named_month_is_not_a_date_with_a_year() -> None:
    for text in ("BOCT27", "EOCT27", "BOCT2027"):
        with pytest.raises(ValueError):
            kdt.MarketTenor(text)
    # without the B or E it is a futures contract: October 2027
    contract = kdt.MarketTenor("OCT27")
    assert contract.kind() == Kind.FUTURE
    assert (contract.year(), contract.month()) == (2027, 10)


# ---------------------------------------------------------------------------
# Policy meetings
# ---------------------------------------------------------------------------

BANKS = ["FOMC", "ECB", "BOE", "BOJ", "SNB", "BOC", "RBA", "RBNZ", "NOB", "RIKS"]


@pytest.mark.parametrize("bank", BANKS)
def test_every_bank_name_and_its_index(bank: str) -> None:
    index = BANKS.index(bank) + 1
    assert kdt.MarketTenor(f"1{bank}") == kdt.MarketTenor(f"1CB[{index}]")
    assert kdt.MarketTenor(f"1CB[{index}]").to_string() == f"1{bank}"
    assert kdt.MarketTenor(f"2{bank}").kind() == Kind.POLICY_MEETING


def test_meeting_dates() -> None:
    meetings = [D(2027, m, d) for m, d in ((1, 28), (3, 18), (4, 29), (6, 10), (7, 22))]
    decisions = kdt.CalendarDates(meetings)
    ecb = 2
    reference = D(2027, 2, 4)
    assert (
        kdt.MarketTenor("1ECB").meeting_date(reference, ecb, decisions) == meetings[1]
    )
    assert (
        kdt.MarketTenor("2ECB").meeting_date(reference, ecb, decisions) == meetings[2]
    )
    assert (
        kdt.MarketTenor("4ECB").meeting_date(reference, ecb, decisions) == meetings[4]
    )
    # a meeting on the reference date is the next one only when counting backwards
    assert (
        kdt.MarketTenor("1ECB").meeting_date(meetings[1], ecb, decisions) == meetings[2]
    )
    assert (
        kdt.MarketTenor("-1ECB").meeting_date(reference, ecb, decisions) == meetings[0]
    )
    assert (
        kdt.MarketTenor("-1ECB").meeting_date(meetings[1], ecb, decisions)
        == meetings[0]
    )


def test_meeting_dates_check_the_bank_and_the_schedule() -> None:
    meetings = kdt.CalendarDates([D(2027, 3, 18)])
    with pytest.raises(ValueError):
        kdt.MarketTenor("1ECB").meeting_date(
            D(2027, 2, 4), 3, meetings
        )  # a BOE schedule
    # a schedule that runs out is an index error, as everywhere else in the bindings
    with pytest.raises(IndexError, match="outside schedule"):
        kdt.MarketTenor("1ECB").meeting_date(D(2027, 2, 4), 2, kdt.CalendarDates([]))
    with pytest.raises(IndexError, match="outside schedule"):
        kdt.MarketTenor("5ECB").meeting_date(D(2027, 2, 4), 2, meetings)
    with pytest.raises(IndexError, match="outside schedule"):
        kdt.MarketTenor("-5ECB").meeting_date(D(2027, 2, 4), 2, meetings)


# ---------------------------------------------------------------------------
# The only way to add a tenor to a date
# ---------------------------------------------------------------------------


def public(obj: object) -> set[str]:
    return {n for n in dir(obj) if not n.startswith("_")}


def test_roll_is_the_only_method_that_adds_a_tenor_to_a_date() -> None:
    # A tenor is a value: it carries no arithmetic. Nothing but the convention adds one.
    assert public(kdt.MarketTenor) == {
        "from_string",
        "hash",
        "kind",
        "meeting_date",
        "month",
        "month_boundary",
        "settlement_end",
        "settlement_start",
        "spot_date",
        "to_string",
        "year",
    }
    assert public(kdt.BusinessDayConvention) == {
        "adjust",
        "from_string",
        "roll",
        "to_string",
    }
    assert not {"add", "plus", "advance", "next", "__add__", "__radd__", "__sub__"} & (
        public(kdt.MarketTenor) | set(dir(kdt.MarketTenor))
    )
    # a date is Python's own: it takes a timedelta, never a tenor
    with pytest.raises(TypeError):
        D(2026, 1, 1) + kdt.MarketTenor("3M")  # type: ignore[operator]
    with pytest.raises(TypeError):
        D(2026, 1, 1) + "3M"  # type: ignore[operator]
    with pytest.raises(TypeError):
        D(2026, 1, 1) - kdt.MarketTenor("3M")  # type: ignore[operator]
    with pytest.raises(TypeError):
        kdt.MarketTenor("3M") + D(2026, 1, 1)  # type: ignore[operator]


def test_no_other_function_takes_both_a_date_and_a_tenor() -> None:
    """Read the signatures pybind11 prints: which functions have a date and a tenor and return a date."""
    takers: set[str] = set()
    for name in dir(kdt):
        owner = getattr(kdt, name)
        if not isinstance(owner, type):
            continue
        for member in dir(owner):
            if member.startswith("_"):
                continue
            doc = getattr(owner, member).__doc__ or ""
            for signature in re.findall(r"\(.*", doc):
                takes_date = "datetime.date" in signature.split("->")[0]
                takes_tenor = bool(
                    re.search(r"MarketTenor|: str", signature.split("->")[0])
                )
                gives_date = (
                    signature.split("->")[-1].strip().startswith("datetime.date")
                )
                if takes_date and takes_tenor and gives_date and "->" in signature:
                    takers.add(f"{name}.{member}")
    # roll adds a tenor to a date, and so do next, previous and advance of a convention made
    # from an enum (the roll sequence of ISDA 4.11). The four methods of a market tenor do not
    # add it: they find the date a label names (spot, a settlement interval, a meeting) from
    # inputs that a label cannot hold, so they take a date, a calendar or a schedule, and a lag
    # or a bank.
    assert takers == {
        "BusinessDayConvention.roll",
        "BusinessDayConventionFromConvention.advance",
        "BusinessDayConventionFromConvention.next",
        "BusinessDayConventionFromConvention.previous",
        "BusinessDayConventionFromConvention.roll",
        "MarketTenor.meeting_date",
        "MarketTenor.settlement_end",
        "MarketTenor.settlement_start",
        "MarketTenor.spot_date",
    }, takers
    assert not any(n.lower().endswith(("plus", "minus", "add")) for n in dir(kdt)), dir(
        kdt
    )


def test_roll_has_the_two_overloads() -> None:
    doc = kdt.BusinessDayConvention.roll.__doc__ or ""
    assert "MarketTenor" in doc
    assert doc.count("roll(") >= 2


def test_a_convention_written_in_python_can_take_over_roll() -> None:
    class Weekly(kdt.BusinessDayConvention):  # type: ignore[misc, name-defined]
        def adjust(self, base_date: dt.date) -> dt.date:
            return base_date

        def roll(self, base_date: dt.date, tenor: str) -> dt.date:
            return base_date + dt.timedelta(7 * int(tenor[:-1]))

    assert Weekly().roll(D(2026, 1, 1), "2W") == D(2026, 1, 15)
