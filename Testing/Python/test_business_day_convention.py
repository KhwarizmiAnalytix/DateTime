# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every business day convention, through the Python binding.

Scripts see one convention class, ``BusinessDayConvention``: its constructor reads the
text of ``from_string`` ("FOLLOWING,GBLO"), with the calendar registered under a name,
and it offers ``adjust`` and ``roll``. Each expected date comes from ``datetime`` here,
never from the library, and every day of two years is adjusted by every convention.
"""

from __future__ import annotations

import datetime as dt
from collections.abc import Callable
from typing import Any

import pytest

from .conftest import kdt

D = dt.date
ONE = dt.timedelta(1)
Convention = kdt.BusinessDayConvention

HOLIDAYS = [
    D(2026, 2, 13),
    D(2026, 5, 15),  # a Friday, the 15th
    D(2026, 5, 25),
    D(2026, 8, 31),  # a Monday, the last day of its month
    D(2026, 12, 25),
    D(2026, 12, 28),
    D(2027, 1, 1),
    D(2027, 3, 26),
    D(2027, 6, 30),  # the last day of its month
]
DAYS = [D(2026, 1, 1) + dt.timedelta(n) for n in range(730)]


# ---------------------------------------------------------------------------
# What the library must agree with: plain date arithmetic
# ---------------------------------------------------------------------------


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
    """Strata NEAREST: Sunday and Monday move forward, every other weekday backward."""
    if is_business_day(d):
        return d
    return following(d) if d.weekday() in (0, 6) else preceding(d)


def nearest_preceding(d: dt.date) -> dt.date:
    """The closest business day; the earlier one when two are equally close."""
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


def first_business_day(d: dt.date) -> dt.date:
    return following(month_start(d))


def last_business_day(d: dt.date) -> dt.date:
    return preceding(month_end(d))


def weekdays_of(d: dt.date, weekday: int) -> list[dt.date]:
    first = month_start(d)
    first += ONE * ((weekday - first.weekday()) % 7)
    return [
        first + 7 * n * ONE for n in range(5) if (first + 7 * n * ONE).month == d.month
    ]


def imm(d: dt.date) -> dt.date:
    return weekdays_of(d, 2)[2]  # third Wednesday


def imm_nzd(d: dt.date) -> dt.date:
    """The first Wednesday strictly after the 9th."""
    return next(w for w in weekdays_of(d, 2) if w.day > 9)


def sfe(d: dt.date) -> dt.date:
    return weekdays_of(d, 4)[1]  # second Friday


def imm_aud(d: dt.date) -> dt.date:
    """The business day strictly before the second Friday."""
    return step(sfe(d), -1)


def imm_cds(d: dt.date) -> dt.date:
    """The first 20 March, June, September or December on or after the date."""
    for year in (d.year, d.year + 1):
        for month in (3, 6, 9, 12):
            if D(year, month, 20) >= d:
                return D(year, month, 20)
    raise AssertionError(d)


def tbill(d: dt.date) -> dt.date:
    """The Monday of the ISO week, or the Tuesday when that Monday is a holiday."""
    monday = d - ONE * d.weekday()
    return monday if is_business_day(monday) else monday + ONE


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
    "LAST_BUSINESS_DAY": last_business_day,
    "FIRST_BUSINESS_DAY": first_business_day,
    "IMM": imm,
    "IMM_CDS": imm_cds,
    "IMMAUD": imm_aud,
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
#: The text of each convention; {c} is the name of its calendar. IMMCAD and IMMAUD take
#: no calendar name: they read the registry, under the names GBLO, CATO, CAMO and AUSY.
TEXT = {
    "UNADJUSTED": "NONE",
    "FOLLOWING": "FOLLOWING,{c}",
    "PRECEDING": "PRECEDING,{c}",
    "MODIFIED_FOLLOWING": "MODFOLLOWING,{c}",
    "MODIFIED_PRECEDING": "MODPRECEDING,{c}",
    "NEAREST_FOLLOWING": "NEAREST_FOLLOWING,{c}",
    "NEAREST_PRECEDING": "NEAREST_PRECEDING,{c}",
    "LAST_DAY": "EOM",
    "FIRST_DAY": "FIRST_DAY",
    "LAST_BUSINESS_DAY": "LAST_BUSINESS_DAY,{c}",
    "FIRST_BUSINESS_DAY": "FIRST_BUSINESS_DAY,{c}",
    "MODIFIED_FOLLOWING_BI_MONTHLY": "MODIFIED_FOLLOWING_BI_MONTHLY,{c}",
    "SFE": "SFE",
    "TBILL": "TBILL,{c}",
    "IMM": "IMM",
    "IMM_CDS": "IMM_CDS",
    "IMMNZD": "IMMNZD",
    "FRN": "FRN,{c}",
    "IMMAUD": "IMMAUD",
}
CALENDAR = "BDC_TEST"


def make(name: str) -> Any:
    return Convention(TEXT[name].format(c=CALENDAR))


@pytest.fixture
def holidays(register: Callable[[str, object], object]) -> Any:
    calendar = kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, HOLIDAYS)
    register(CALENDAR, calendar)
    register("AUSY", calendar)  # read by IMMAUD
    return calendar


def test_the_reference_calendar_matches_the_library(holidays: Any) -> None:
    assert all(holidays.is_business_day(d) == is_business_day(d) for d in DAYS)


def test_the_text_names_every_convention() -> None:
    assert set(TEXT) == set(REFERENCE)


# ---------------------------------------------------------------------------
# Construction: the text of from_string
# ---------------------------------------------------------------------------


def test_only_the_convention_class_is_bound() -> None:
    assert not hasattr(kdt, "BusinessDayConventionFromConvention")
    assert not hasattr(kdt, "BusinessDayConventionType")
    for name in ("adjust", "roll", "to_string", "from_string"):
        assert hasattr(Convention, name), name
    for name in ("next", "previous", "advance", "convention", "requires_calendar"):
        assert not hasattr(Convention, name), name


def test_the_constructor_reads_the_text(holidays: object) -> None:
    c = Convention(f"FOLLOWING,{CALENDAR}")
    assert isinstance(c, Convention)
    assert c.to_string() == f"FOLLOWING,{CALENDAR}"
    assert c.adjust(D(2026, 8, 31)) == D(2026, 9, 1)
    same = Convention.from_string(f"FOLLOWING,{CALENDAR}")
    assert all(same.adjust(d) == c.adjust(d) for d in DAYS)


def test_there_is_no_other_constructor() -> None:
    with pytest.raises(TypeError):
        Convention()


@pytest.mark.parametrize("name", sorted(NEEDS_CALENDAR))
def test_a_missing_calendar_is_refused(name: str) -> None:
    with pytest.raises(ValueError):
        Convention(TEXT[name].split(",")[0])


@pytest.mark.parametrize("text", ["EOM,X", "IMM,X", "NONE,X", "(15),X"])
def test_a_calendar_where_none_is_needed_is_refused(
    text: str, register: Callable[[str, object], object]
) -> None:
    register("X", kdt.Calendar.from_holidays(kdt.Weekend.NONE))
    with pytest.raises(ValueError):
        Convention(text)


@pytest.mark.parametrize(
    "text", ["", "NOT_A_CONVENTION,X", "FOLLOWING,NOT_REGISTERED", "FOLLOWING,"]
)
def test_bad_text_is_refused(
    text: str, register: Callable[[str, object], object]
) -> None:
    register("X", kdt.Calendar.from_holidays(kdt.Weekend.NONE))
    with pytest.raises(ValueError):
        Convention(text)


def test_a_calendar_object_is_not_text(holidays: object) -> None:
    with pytest.raises(TypeError):
        Convention(holidays)


def test_combined_calendars_work(register: Callable[[str, object], object]) -> None:
    register(
        "H1", kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 8, 31)])
    )
    register(
        "H2", kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 9, 1)])
    )
    assert Convention("FOLLOWING,H1").adjust(D(2026, 8, 31)) == D(2026, 9, 1)
    assert Convention("FOLLOWING,H1+H2").adjust(D(2026, 8, 31)) == D(2026, 9, 2)
    assert Convention("FOLLOWING,H1~H2").adjust(D(2026, 8, 31)) == D(2026, 8, 31)


# ---------------------------------------------------------------------------
# What each convention does, on every day of two years
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("name", list(REFERENCE))
def test_adjust(name: str, holidays: object) -> None:
    c = make(name)
    expected = REFERENCE[name]
    wrong = [(d, c.adjust(d), expected(d)) for d in DAYS if c.adjust(d) != expected(d)]
    assert not wrong, wrong[:3]


def two_weekdays_before(d: dt.date) -> dt.date:
    """Two London business days back; London is a plain weekend when it is not
    registered."""
    for _ in range(2):
        d -= ONE
        while d.weekday() > 4:
            d -= ONE
    return d


def test_imm_cad_without_registered_centres() -> None:
    """Two London business days before the third Wednesday, then Toronto and
    Montreal."""
    c = Convention("IMMCAD")
    wrong = [d for d in DAYS if c.adjust(d) != two_weekdays_before(imm(d))]
    assert not wrong, wrong[:3]


def test_the_cases_that_the_rules_exist_for(holidays: object) -> None:
    holiday, saturday = D(2026, 8, 31), D(2026, 8, 29)
    assert make("FOLLOWING").adjust(saturday) == D(2026, 9, 1)
    assert make("MODIFIED_FOLLOWING").adjust(saturday) == D(2026, 8, 28)
    assert make("FRN").adjust(holiday) == D(2026, 8, 28)
    assert make("PRECEDING").adjust(holiday) == D(2026, 8, 28)
    assert make("MODIFIED_PRECEDING").adjust(D(2026, 8, 1)) == D(2026, 8, 3)
    assert make("NEAREST_PRECEDING").adjust(holiday) == D(2026, 9, 1)
    assert make("LAST_BUSINESS_DAY").adjust(D(2026, 8, 3)) == D(2026, 8, 28)
    assert make("FIRST_BUSINESS_DAY").adjust(D(2026, 8, 20)) == D(2026, 8, 3)
    assert make("SFE").adjust(D(2026, 8, 3)) == D(2026, 8, 14)
    # Monday 25 May is a holiday: the bill is on Tuesday
    assert make("TBILL").adjust(D(2026, 5, 27)) == D(2026, 5, 26)
    assert make("TBILL").adjust(D(2026, 5, 22)) == D(2026, 5, 18)
    assert make("TBILL").adjust(D(2026, 5, 6)) == D(2026, 5, 4)
    # 15 May is a holiday: Monday 18 May would leave the first half of the month
    assert make("MODIFIED_FOLLOWING_BI_MONTHLY").adjust(D(2026, 5, 15)) == D(
        2026, 5, 14
    )
    assert make("IMMNZD").adjust(D(2026, 9, 1)) == D(2026, 9, 16)


def test_adjust_of_nothing() -> None:
    assert Convention("EOM").adjust(None) is None


# ---------------------------------------------------------------------------
# Tenors: roll
# ---------------------------------------------------------------------------


def add_months(d: dt.date, months: int) -> dt.date:
    year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
    return D(year, month + 1, min(d.day, month_end(D(year, month + 1, 1)).day))


@pytest.mark.parametrize(
    "name", ["FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "NEAREST_FOLLOWING"]
)
def test_roll_by_months_and_years(name: str, holidays: object) -> None:
    c = make(name)
    adjust = REFERENCE[name]
    for d in DAYS[::7]:
        for text, months in (
            ("1M", 1),
            ("3M", 3),
            ("-2M", -2),
            ("1Y", 12),
            ("-1Y", -12),
        ):
            assert c.roll(d, text) == adjust(add_months(d, months)), (d, text)


def test_roll_by_days_weeks_and_business_days(holidays: object) -> None:
    c = make("FOLLOWING")
    for d in DAYS[::5]:
        assert c.roll(d, "0D") == following(d)
        assert c.roll(d, "9D") == d + 9 * ONE  # days are not adjusted
        assert c.roll(d, "2W") == following(d + 14 * ONE)
        e = d
        for _ in range(3):
            e = step(e, 1)
        assert c.roll(d, "3B") == e, d
        e = d
        for _ in range(3):
            e = step(e, -1)
        assert c.roll(d, "-3B") == e, d


def test_roll_by_a_market_tenor(holidays: object) -> None:
    c = make("FOLLOWING")
    assert c.roll(D(2027, 1, 19), kdt.MarketTenor("1IM")) == D(2027, 2, 17)
    assert c.roll(D(2027, 1, 1), kdt.MarketTenor("0IM")) == D(2027, 1, 20)
    assert c.roll(D(2026, 1, 15), kdt.MarketTenor("3M")) == c.roll(D(2026, 1, 15), "3M")
    imm_rule = Convention("IMM_CDS")
    assert imm_rule.roll(D(2027, 1, 1), kdt.MarketTenor("1IM")) == imm_rule.roll(
        D(2027, 1, 1), "1M"
    )


def test_roll_of_a_bad_tenor(holidays: object) -> None:
    c = make("FOLLOWING")
    for text in ("3Q", "M", "1.5M", "x", "1M "):
        with pytest.raises(ValueError):
            c.roll(D(2026, 1, 1), text)


def test_frn_keeps_the_last_business_day(holidays: object) -> None:
    """ISDA 2000 4.11: from a last business day of a month, every later date is one
    too."""
    frn = make("FRN")
    mf = make("MODIFIED_FOLLOWING")
    start = D(2026, 4, 30)  # the last business day of April
    assert frn.roll(start, "1M") == last_business_day(D(2026, 5, 1))
    assert frn.roll(start, "1M") == D(2026, 5, 29)
    assert mf.roll(start, "1M") == D(2026, 5, 29)  # 30 May is a Saturday: preceding
    june = D(2026, 5, 29)
    assert frn.roll(june, "1M") == D(2026, 6, 30)
    assert mf.roll(june, "1M") == D(2026, 6, 29)
    assert frn.roll(start, "4M") == D(2026, 8, 28)
    assert frn.roll(start, "-1M") == D(2026, 3, 31)
    # The month rule is for M and Y only.
    assert frn.roll(start, "5D") == start + 5 * ONE


# ---------------------------------------------------------------------------
# The calendar is read when the convention is built
# ---------------------------------------------------------------------------


def test_the_convention_keeps_its_calendar(
    register: Callable[[str, object], object],
) -> None:
    register(
        "KEPT",
        kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 8, 31)]),
    )
    c = Convention("FOLLOWING,KEPT")
    kdt.Calendar.unregister_calendar("KEPT")
    assert c.adjust(D(2026, 8, 31)) == D(2026, 9, 1)


def test_a_script_calendar_decides(register: Callable[[str, object], object]) -> None:
    # Built with type(): the binding's classes have no type stubs to subclass.
    def is_business_day(self: object, d: dt.date) -> bool:
        return d.weekday() == 2

    def has_weekends(self: object) -> bool:
        return True

    def has_holidays(self: object) -> bool:
        return True

    def is_weekend(self: object, d: dt.date) -> bool:
        return d.weekday() != 2

    def add_business_days(self: object, d: dt.date, n: int) -> dt.date:
        raise NotImplementedError

    def next_business_day(self: object, d: dt.date) -> dt.date:
        d += ONE
        while d.weekday() != 2:
            d += ONE
        return d

    def previous_business_day(self: object, d: dt.date) -> dt.date:
        d -= ONE
        while d.weekday() != 2:
            d -= ONE
        return d

    def number_of_business_days(self: object, a: dt.date, b: dt.date) -> int:
        raise NotImplementedError

    wednesdays = type(
        "Wednesdays",
        (kdt.Calendar,),
        {
            "is_business_day": is_business_day,
            "has_weekends": has_weekends,
            "has_holidays": has_holidays,
            "is_weekend": is_weekend,
            "add_business_days": add_business_days,
            "next_business_day": next_business_day,
            "previous_business_day": previous_business_day,
            "number_of_business_days": number_of_business_days,
        },
    )
    register("WEDNESDAYS", wednesdays())
    assert Convention("FOLLOWING,WEDNESDAYS").adjust(D(2026, 8, 31)) == D(2026, 9, 2)
    assert Convention("PRECEDING,WEDNESDAYS").adjust(D(2026, 8, 31)) == D(2026, 8, 26)


# ---------------------------------------------------------------------------
# Python objects
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("name", list(TEXT))
def test_text_of_a_convention(name: str, holidays: object) -> None:
    text = TEXT[name].format(c=CALENDAR)
    c = Convention(text)
    assert c.to_string() == text
    assert str(c) == text
    again = Convention(c.to_string())
    assert all(again.adjust(d) == c.adjust(d) for d in DAYS[::11])
