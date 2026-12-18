# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Every business day convention named by an enum, through the Python binding.

``BusinessDayConventionType`` lists the conventions and ``BusinessDayConventionFromConvention``
applies one to a calendar. Text names them as well, but only with a calendar registered under a
name; the enum takes the calendar object itself. Each expected date comes from ``datetime`` here,
never from the library, and every day of two years is adjusted by every convention.
"""

from __future__ import annotations

import datetime as dt
from collections.abc import Callable

import pytest

from .conftest import kdt

D = dt.date
ONE = dt.timedelta(1)
Type = kdt.BusinessDayConventionType
Convention = kdt.BusinessDayConventionFromConvention
parse = kdt.BusinessDayConvention.from_string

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
    return [first + 7 * n * ONE for n in range(5) if (first + 7 * n * ONE).month == d.month]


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
#: The conventions that text names, with the text. IMMCAD and IMMAUD are left out: text takes
#: their calendars from the registry, under the names GBLO, CATO, CAMO and AUSY.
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
}
CALENDAR = "BDC_TEST"


@pytest.fixture
def holidays(register: Callable[[str, object], object]) -> object:
    calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, HOLIDAYS)
    register(CALENDAR, calendar)
    return calendar


def test_the_reference_calendar_matches_the_library(holidays: object) -> None:
    assert all(holidays.is_business_day(d) == is_business_day(d) for d in DAYS)  # type: ignore[attr-defined]


# ---------------------------------------------------------------------------
# The enum
# ---------------------------------------------------------------------------


def test_the_enum_lists_every_convention() -> None:
    assert {m.name for m in Type} == {*REFERENCE, "IMMCAD", "INVALID"}
    assert [(m.name, m.value) for m in Type if m.name != "INVALID"] == [
        ("UNADJUSTED", 0),
        ("FOLLOWING", 1),
        ("PRECEDING", 2),
        ("MODIFIED_FOLLOWING", 3),
        ("MODIFIED_PRECEDING", 4),
        ("NEAREST_FOLLOWING", 5),
        ("NEAREST_PRECEDING", 6),
        ("LAST_DAY", 7),
        ("FIRST_DAY", 8),
        ("LAST_BUSINESS_DAY", 9),
        ("FIRST_BUSINESS_DAY", 10),
        ("IMM", 11),
        ("IMMCAD", 12),
        ("IMM_CDS", 13),
        ("IMMAUD", 14),
        ("IMMNZD", 15),
        ("FRN", 16),
        ("SFE", 17),
        ("TBILL", 18),
        ("MODIFIED_FOLLOWING_BI_MONTHLY", 19),
    ]
    assert Type.INVALID.value == -1
    assert Type.MODIFIED_FOLLOWING_BI_MONTHLY.value == 19


@pytest.mark.parametrize("name", [n for n in REFERENCE])
def test_which_conventions_need_a_calendar(name: str) -> None:
    assert Convention.requires_calendar(Type[name]) == (name in NEEDS_CALENDAR)


def test_imm_cad_needs_no_calendar() -> None:
    assert not Convention.requires_calendar(Type.IMMCAD)


# ---------------------------------------------------------------------------
# Construction
# ---------------------------------------------------------------------------


def test_default_is_unadjusted() -> None:
    c = Convention()
    assert c.convention() == Type.UNADJUSTED
    assert c.adjust(D(2026, 8, 31)) == D(2026, 8, 31)
    assert c.adjust(D(2026, 8, 30)) == D(2026, 8, 30)


def test_it_is_a_business_day_convention(holidays: object) -> None:
    c = Convention(Type.FOLLOWING, holidays)
    assert isinstance(c, kdt.BusinessDayConvention)
    assert c.convention() == Type.FOLLOWING


@pytest.mark.parametrize("name", sorted(NEEDS_CALENDAR))
def test_a_missing_calendar_is_refused(name: str) -> None:
    with pytest.raises(ValueError):
        Convention(Type[name])
    with pytest.raises(ValueError):
        Convention(Type[name], None)


def test_invalid_is_refused(holidays: object) -> None:
    with pytest.raises(ValueError):
        Convention(Type.INVALID)
    with pytest.raises(ValueError):
        Convention(Type.INVALID, holidays)


def test_a_calendar_object_is_not_a_name(holidays: object) -> None:
    with pytest.raises(TypeError):
        Convention(Type.FOLLOWING, "X")  # type: ignore[arg-type]
    with pytest.raises(TypeError):
        Convention("FOLLOWING", holidays)  # type: ignore[arg-type]


def test_any_kind_of_calendar_works() -> None:
    union = kdt.CalendarUnion([kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 8, 31)])])
    assert Convention(Type.FOLLOWING, union).adjust(D(2026, 8, 31)) == D(2026, 9, 1)


# ---------------------------------------------------------------------------
# What each convention does, on every day of two years
# ---------------------------------------------------------------------------


@pytest.mark.parametrize("name", list(REFERENCE))
def test_adjust(name: str, holidays: object) -> None:
    c = Convention(Type[name], holidays)
    assert c.convention() == Type[name]
    expected = REFERENCE[name]
    wrong = [(d, c.adjust(d), expected(d)) for d in DAYS if c.adjust(d) != expected(d)]
    assert not wrong, wrong[:3]


def test_a_calendar_that_is_not_needed_is_ignored(holidays: object) -> None:
    for name in ("UNADJUSTED", "LAST_DAY", "FIRST_DAY", "IMM", "IMM_CDS", "IMMNZD", "SFE"):
        with_calendar = Convention(Type[name], holidays)
        without = Convention(Type[name])
        assert all(with_calendar.adjust(d) == without.adjust(d) for d in DAYS), name


def two_weekdays_before(d: dt.date) -> dt.date:
    """Two London business days back; London is a plain weekend when it is not registered."""
    for _ in range(2):
        d -= ONE
        while d.weekday() > 4:
            d -= ONE
    return d


def test_imm_cad_without_registered_centres() -> None:
    """Two London business days before the third Wednesday, then Toronto and Montreal."""
    c = Convention(Type.IMMCAD)
    wrong = [d for d in DAYS if c.adjust(d) != two_weekdays_before(imm(d))]
    assert not wrong, wrong[:3]


def test_imm_cad_with_a_currency_calendar(holidays: object) -> None:
    c = Convention(Type.IMMCAD, holidays)
    wrong = [d for d in DAYS if c.adjust(d) != preceding(two_weekdays_before(imm(d)))]
    assert not wrong, wrong[:3]


def test_the_cases_that_the_rules_exist_for(holidays: object) -> None:
    holiday, saturday = D(2026, 8, 31), D(2026, 8, 29)
    follow = Convention(Type.FOLLOWING, holidays)
    assert follow.adjust(saturday) == D(2026, 9, 1)
    assert Convention(Type.MODIFIED_FOLLOWING, holidays).adjust(saturday) == D(2026, 8, 28)
    assert Convention(Type.FRN, holidays).adjust(holiday) == D(2026, 8, 28)
    assert Convention(Type.PRECEDING, holidays).adjust(holiday) == D(2026, 8, 28)
    assert Convention(Type.MODIFIED_PRECEDING, holidays).adjust(D(2026, 8, 1)) == D(2026, 8, 3)
    assert Convention(Type.NEAREST_PRECEDING, holidays).adjust(holiday) == D(2026, 9, 1)
    assert Convention(Type.LAST_BUSINESS_DAY, holidays).adjust(D(2026, 8, 3)) == D(2026, 8, 28)
    assert Convention(Type.FIRST_BUSINESS_DAY, holidays).adjust(D(2026, 8, 20)) == D(2026, 8, 3)
    assert Convention(Type.SFE, holidays).adjust(D(2026, 8, 3)) == D(2026, 8, 14)
    # Monday 25 May is a holiday: the bill is on Tuesday
    assert Convention(Type.TBILL, holidays).adjust(D(2026, 5, 27)) == D(2026, 5, 26)
    assert Convention(Type.TBILL, holidays).adjust(D(2026, 5, 22)) == D(2026, 5, 18)
    assert Convention(Type.TBILL, holidays).adjust(D(2026, 5, 6)) == D(2026, 5, 4)
    # 15 May is a holiday: Monday 18 May would leave the first half of the month
    assert Convention(Type.MODIFIED_FOLLOWING_BI_MONTHLY, holidays).adjust(D(2026, 5, 15)) == D(2026, 5, 14)
    assert Convention(Type.IMMNZD, holidays).adjust(D(2026, 9, 1)) == D(2026, 9, 16)


@pytest.mark.parametrize("name", [n for n in TEXT])
def test_text_and_enum_agree(name: str, holidays: object) -> None:
    from_text = parse(TEXT[name].format(c=CALENDAR))
    from_enum = Convention(Type[name], holidays)
    assert all(from_text.adjust(d) == from_enum.adjust(d) for d in DAYS)


def test_adjust_of_nothing() -> None:
    assert Convention(Type.LAST_DAY).adjust(None) is None


# ---------------------------------------------------------------------------
# Tenors: roll, next, previous, advance
# ---------------------------------------------------------------------------


def add_months(d: dt.date, months: int) -> dt.date:
    year, month = divmod(d.year * 12 + d.month - 1 + months, 12)
    return D(year, month + 1, min(d.day, month_end(D(year, month + 1, 1)).day))


@pytest.mark.parametrize("name", ["FOLLOWING", "PRECEDING", "MODIFIED_FOLLOWING", "NEAREST_FOLLOWING"])
def test_roll_by_months_and_years(name: str, holidays: object) -> None:
    c = Convention(Type[name], holidays)
    adjust = REFERENCE[name]
    for d in DAYS[::7]:
        for text, months in (("1M", 1), ("3M", 3), ("-2M", -2), ("1Y", 12), ("-1Y", -12)):
            assert c.roll(d, text) == adjust(add_months(d, months)), (d, text)


def test_roll_by_days_weeks_and_business_days(holidays: object) -> None:
    c = Convention(Type.FOLLOWING, holidays)
    for d in DAYS[::5]:
        assert c.roll(d, "0D") == following(d)
        assert c.roll(d, "9D") == d + 9 * ONE  # days are not adjusted
        assert c.roll(d, "2W") == following(d + 14 * ONE)
        n = 0
        e = d
        for _ in range(3):
            e = step(e, 1)
        assert c.roll(d, "3B") == e, d
        e = d
        for _ in range(3):
            e = step(e, -1)
        assert c.roll(d, "-3B") == e, d


def test_roll_by_a_market_tenor(holidays: object) -> None:
    c = Convention(Type.FOLLOWING, holidays)
    assert c.roll(D(2027, 1, 19), kdt.MarketTenor("1IM")) == D(2027, 2, 17)
    assert c.roll(D(2027, 1, 1), kdt.MarketTenor("0IM")) == D(2027, 1, 20)
    assert c.roll(D(2026, 1, 15), kdt.MarketTenor("3M")) == c.roll(D(2026, 1, 15), "3M")
    imm_rule = Convention(Type.IMM_CDS)
    assert imm_rule.roll(D(2027, 1, 1), kdt.MarketTenor("1IM")) == imm_rule.roll(D(2027, 1, 1), "1M")


def test_roll_of_a_bad_tenor(holidays: object) -> None:
    c = Convention(Type.FOLLOWING, holidays)
    for text in ("3Q", "M", "1.5M", "x", "1M "):
        with pytest.raises(ValueError):
            c.roll(D(2026, 1, 1), text)


def test_frn_keeps_the_last_business_day(holidays: object) -> None:
    """ISDA 2000 4.11: from a last business day of a month, every later date is one too."""
    frn = Convention(Type.FRN, holidays)
    mf = Convention(Type.MODIFIED_FOLLOWING, holidays)
    start = D(2026, 4, 30)  # the last business day of April
    assert frn.roll(start, "1M") == last_business_day(D(2026, 5, 1))
    assert frn.roll(start, "1M") == D(2026, 5, 29)
    assert mf.roll(start, "1M") == D(2026, 5, 29)  # 30 May is a Saturday: preceding
    june = D(2026, 5, 29)
    assert frn.roll(june, "1M") == D(2026, 6, 30)
    assert mf.roll(june, "1M") == D(2026, 6, 29)
    assert frn.roll(start, "4M") == D(2026, 8, 28)
    assert frn.roll(start, "-1M") == D(2026, 3, 31)
    assert frn.roll(start, "5D") == start + 5 * ONE  # the month rule is for M and Y only


def test_next_previous_and_advance(holidays: object) -> None:
    frn = Convention(Type.FRN, holidays)
    start = D(2026, 4, 30)
    assert frn.next(start, "1M") == D(2026, 5, 29)
    assert frn.next(D(2026, 5, 29), "1M") == D(2026, 6, 30)
    assert frn.next(D(2026, 6, 30), "3M") == D(2026, 9, 30)
    assert frn.previous(D(2026, 6, 30), "1M") == D(2026, 5, 29)
    assert frn.previous(D(2026, 5, 29), "1M") == D(2026, 4, 30)
    assert frn.advance(start, "1M") == frn.next(start, "1M")
    assert frn.advance(D(2026, 6, 30), "-1M") == frn.previous(D(2026, 6, 30), "1M")
    # the roll walks the same chain
    d = start
    chain = []
    for _ in range(6):
        d = frn.next(d, "1M")
        chain.append(d)
    assert chain == [last_business_day(D(2026, m, 1)) for m in range(5, 11)]
    assert all(b > a for a, b in zip([start, *chain], chain))


def test_next_moves_strictly_forward_for_month_pinned_rules(holidays: object) -> None:
    sfe_rule = Convention(Type.SFE, holidays)
    d = D(2026, 8, 14)  # the second Friday
    assert sfe_rule.next(d, "1W") == D(2026, 9, 11)
    assert sfe_rule.next(d, "1M") == D(2026, 9, 11)
    assert sfe_rule.previous(d, "1M") == D(2026, 7, 10)


@pytest.mark.parametrize("step_text", ["0D", "0M", "-1M", "3B", "-3B"])
def test_next_refuses_a_step_that_is_not_a_frequency(step_text: str, holidays: object) -> None:
    frn = Convention(Type.FRN, holidays)
    with pytest.raises(ValueError):
        frn.next(D(2026, 4, 30), step_text)
    if step_text not in ("-1M", "-3B", "3B"):
        with pytest.raises(ValueError):
            frn.previous(D(2026, 4, 30), step_text)


def test_advance_by_nothing_is_refused(holidays: object) -> None:
    with pytest.raises(ValueError):
        Convention(Type.FRN, holidays).advance(D(2026, 4, 30), "0M")


def test_imm_cds_only_moves_forward(holidays: object) -> None:
    c = Convention(Type.IMM_CDS, holidays)
    assert c.next(D(2026, 3, 20), "3M") == D(2026, 6, 20)
    with pytest.raises(ValueError):
        c.previous(D(2026, 6, 20), "1M")


# ---------------------------------------------------------------------------
# The calendar is read when the convention is built
# ---------------------------------------------------------------------------


def test_the_convention_keeps_its_calendar(register: Callable[[str, object], object]) -> None:
    calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 8, 31)])
    c = Convention(Type.FOLLOWING, calendar)
    del calendar
    assert c.adjust(D(2026, 8, 31)) == D(2026, 9, 1)


def test_a_script_calendar_decides(register: Callable[[str, object], object]) -> None:
    class Wednesdays(kdt.Calendar):  # type: ignore[misc]
        def is_business_day(self, d: dt.date) -> bool:
            return d.weekday() == 2

        def has_weekends(self) -> bool:
            return True

        def has_holidays(self) -> bool:
            return True

        def is_weekend(self, d: dt.date) -> bool:
            return d.weekday() != 2

        def add_business_days(self, d: dt.date, n: int) -> dt.date:
            raise NotImplementedError

        def next_business_day(self, d: dt.date) -> dt.date:
            d += ONE
            while d.weekday() != 2:
                d += ONE
            return d

        def previous_business_day(self, d: dt.date) -> dt.date:
            d -= ONE
            while d.weekday() != 2:
                d -= ONE
            return d

        def number_of_business_days(self, a: dt.date, b: dt.date) -> int:
            raise NotImplementedError

    c = Convention(Type.FOLLOWING, Wednesdays())
    assert c.adjust(D(2026, 8, 31)) == D(2026, 9, 2)
    assert Convention(Type.PRECEDING, Wednesdays()).adjust(D(2026, 8, 31)) == D(2026, 8, 26)


# ---------------------------------------------------------------------------
# Python objects
# ---------------------------------------------------------------------------


def test_text_of_a_convention(holidays: object) -> None:
    c = Convention(Type.MODIFIED_FOLLOWING, holidays)
    text = c.to_string()
    assert isinstance(text, str)


def test_a_subclass_overrides_adjust(holidays: object) -> None:
    class NextMonthEnd(Convention):  # type: ignore[misc]
        def adjust(self, d: dt.date) -> dt.date:
            return month_end(d + 31 * ONE)

    c = NextMonthEnd(Type.UNADJUSTED)
    assert c.adjust(D(2026, 1, 15)) == D(2026, 2, 28)
