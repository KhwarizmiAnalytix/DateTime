# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every form of business_day_convention::from_string, and rolling by a tenor."""

from __future__ import annotations

import calendar as pycalendar
import datetime as dt
from collections.abc import Callable

import pytest

from .conftest import kdt

D = dt.date
ONE = dt.timedelta(1)
WED, FRI = 2, 4
parse = kdt.BusinessDayConvention.from_string
MONTHS = [D(y, m, d) for y in (2023, 2024) for m in range(1, 13) for d in (1, 14, 28)]


def month_days(d: dt.date, weekday: int) -> list[dt.date]:
    n = pycalendar.monthrange(d.year, d.month)[1]
    return [
        x for x in (d.replace(day=i) for i in range(1, n + 1)) if x.weekday() == weekday
    ]


def last_day(d: dt.date) -> dt.date:
    return d.replace(day=pycalendar.monthrange(d.year, d.month)[1])


def clamp(d: dt.date, day: int) -> dt.date:
    return d.replace(day=min(day, last_day(d).day))


def first(d: dt.date, weekday: int, direction: int = 1) -> dt.date:
    while d.weekday() != weekday:
        d += ONE * direction
    return d


RULES: dict[str, Callable[[dt.date], dt.date]] = {
    "NONE": lambda d: d,
    "NotApplicable": lambda d: d,
    "UNADJUSTED": lambda d: d,
    "EOM": last_day,
    "FIRST_DAY": lambda d: d.replace(day=1),
    "IMM": lambda d: month_days(d, WED)[2],
    "IMMNZD": lambda d: first(d.replace(day=10), WED),  # strictly after the 9th
    "IMMCDS": lambda d: min(
        x
        for x in (D(y, m, 20) for y in (d.year, d.year + 1) for m in (3, 6, 9, 12))
        if x >= d
    ),
    "(15)": lambda d: d.replace(day=15),
    "(31)": lambda d: clamp(d, 31),
    "(29,true)": lambda d: clamp(d, 28 if d.month == 2 else 29),
    "(29,false)": lambda d: clamp(d, 29),
    "(3,FRIDAY)": lambda d: month_days(d, FRI)[2],
    "(1,fri)": lambda d: month_days(d, FRI)[0],
    "(FRIDAY)": lambda d: d + ONE * (FRI - d.weekday()),
    "(LAST_FRIDAY)": lambda d: month_days(d, FRI)[-1],
    "(NEXT_FRIDAY)": lambda d: first(d, FRI),
    "(PREVIOUS_FRIDAY)": lambda d: first(d, FRI, -1),
    "(MONDAY>=15)": lambda d: first(d.replace(day=15), 0),
    "(MONDAY>15)": lambda d: first(d.replace(day=16), 0),
    "(FRIDAY<=15)": lambda d: first(d.replace(day=15), FRI, -1),
    "(FRIDAY<15)": lambda d: first(d.replace(day=14), FRI, -1),
    "(15) & (LAST_FRIDAY)": lambda d: month_days(d, FRI)[-1],
    "(LAST_FRIDAY)&(1)": lambda d: d.replace(day=1),
}


@pytest.mark.parametrize("text", RULES)
def test_rules_without_a_calendar(text: str) -> None:
    convention = parse(text)
    for d in MONTHS:
        assert convention.adjust(d) == RULES[text](d), d


def test_immnzd_when_the_ninth_is_a_wednesday() -> None:
    """The 16th, as in FpML. (docs/business-day-conventions.md says the 9th.)"""
    assert parse("IMMNZD").adjust(D(2026, 9, 1)) == D(2026, 9, 16)


def test_rules_with_a_calendar(register: Callable[[str, object], object]) -> None:
    holiday = D(2026, 8, 31)  # a Monday, the last day of its month
    register("X", kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, [holiday]))
    for text, given, expected in (
        ("following,X", holiday, D(2026, 9, 1)),
        ("PRECEDING,X", holiday, D(2026, 8, 28)),
        ("MODFOLLOWING,X", holiday, D(2026, 8, 28)),
        ("FRN,X", holiday, D(2026, 8, 28)),
        ("MODPRECEDING,X", D(2026, 8, 1), D(2026, 8, 3)),
        ("NEAREST_PRECEDING,X", holiday, D(2026, 9, 1)),
        ("NEAREST_PRECEDING,X", D(2026, 8, 8), D(2026, 8, 7)),
        ("ModifiedFollowingBiMonthly,X", D(2026, 8, 15), D(2026, 8, 14)),
        ("EOM,X", D(2026, 8, 3), D(2026, 8, 28)),
        ("FIRST_BUSINESS_DAY,X", D(2026, 8, 20), D(2026, 8, 3)),
        ("2B,X", D(2026, 8, 28), D(2026, 9, 2)),
        ("-2B,X", D(2026, 9, 1), D(2026, 8, 27)),
        ("0B,X", holiday, holiday),
        ("FOLLOWING,X & (15)", holiday, D(2026, 9, 15)),
    ):
        assert parse(text).adjust(given) == expected, text


def test_imm_rules_with_registered_centres(
    register: Callable[[str, object], object],
) -> None:
    """IMMAUD and IMMCAD read AUSY, GBLO, CATO and CAMO, or use a plain weekend."""
    assert parse("IMMAUD").adjust(D(2026, 12, 1)) == D(2026, 12, 10)
    assert parse("IMMCAD").adjust(D(2026, 12, 1)) == D(2026, 12, 14)
    for name in ("AUSY", "GBLO", "CATO", "CAMO"):
        register(
            name,
            kdt.Calendar.from_holidays(
                kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 12, 10), D(2026, 12, 14)]
            ),
        )
    assert parse("IMMAUD").adjust(D(2026, 12, 1)) == D(2026, 12, 9)
    assert parse("IMMCAD").adjust(D(2026, 12, 1)) == D(2026, 12, 11)


@pytest.mark.parametrize("name", ["IMM", "IMMAUD", "IMMCAD", "IMMNZD", "IMMCDS"])
def test_imm_month_offset_uses_selected_convention(name: str) -> None:
    rule = parse(name)
    for day in (1, 20, 31):
        reference = D(2027, 1, day)
        for n in (-2, -1, 0, 1, 2):
            assert rule.roll(reference, kdt.MarketTenor(f"{n}IM")) == rule.roll(
                reference, f"{n}M"
            )


def test_roll(register: Callable[[str, object], object]) -> None:
    register("X", kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY))
    following = parse("FOLLOWING,X")
    saturday, friday = D(2026, 1, 31), D(2026, 1, 30)
    for d, tenor, expected in (
        (saturday, "0D", D(2026, 2, 2)),
        (friday, "1D", saturday),  # days: not adjusted
        (friday, "1B", D(2026, 2, 2)),
        (friday, "-2B", D(2026, 1, 28)),
        (friday, "2w", D(2026, 2, 13)),
        (friday, "1M", D(2026, 3, 2)),  # 28 Feb: Saturday
        (friday, "-1M", D(2025, 12, 30)),
        (D(2024, 2, 29), "1Y", D(2025, 2, 28)),
        (D(2024, 2, 29), "12M", D(2025, 2, 28)),
        (None, "1M", None),
    ):
        assert following.roll(d, tenor) == expected, (d, tenor)


def test_roll_imm_offsets() -> None:
    imm = parse("IMM")
    for d, tenor, expected in (
        (D(2027, 1, 1), "0IM", D(2027, 1, 20)),
        (D(2027, 1, 20), "0IM", D(2027, 1, 20)),
        (D(2027, 1, 31), "0im", D(2027, 1, 20)),
        (D(2027, 1, 19), "1IM", D(2027, 2, 17)),
        (D(2027, 1, 20), "1IM", D(2027, 2, 17)),
        (D(2027, 1, 20), "2im", D(2027, 3, 17)),
        (D(2027, 1, 20), "+2IM", D(2027, 3, 17)),
        (D(2027, 1, 20), "-2IM", D(2026, 11, 18)),
        (D(2027, 1, 21), "-1im", D(2026, 12, 16)),
    ):
        assert imm.roll(d, kdt.MarketTenor(tenor)) == expected, (d, tenor)


@pytest.mark.parametrize(
    "text",
    [
        "",
        "&",
        "BOGUS",
        "FOLLOWING",
        "FOLLOWING,",
        "FOLLOWING,NOPE",
        "IMM,NOPE",
        "NONE,NOPE",
        "(0)",
        "(32)",
        "(FOODAY)",
        "(6,FRIDAY)",
        "IMM &",
        "B,NOPE",
    ],
)
def test_text_that_is_not_a_convention(text: str) -> None:
    with pytest.raises(ValueError):
        parse(text).adjust(D(2026, 1, 1))


@pytest.mark.parametrize(
    "tenor", ["3Q", "M", "1.5M", "99999999999M", "1M ", "x", "+-3M"]
)
def test_text_that_is_not_a_tenor(tenor: str) -> None:
    with pytest.raises(ValueError, match="[Tt]enor"):
        parse("NONE").roll(D(2026, 1, 1), tenor)


def test_month_without_a_fifth_friday() -> None:
    assert parse("(5,FRIDAY)").adjust(D(2026, 1, 1)) == D(2026, 1, 30)
    with pytest.raises(ValueError, match="does not exist"):
        parse("(5,FRIDAY)").adjust(D(2026, 2, 1))
