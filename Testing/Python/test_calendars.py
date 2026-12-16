# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Calendars against a day-by-day Python implementation, and the registry."""

from __future__ import annotations

import calendar as pycalendar
import datetime as dt
import random
from collections.abc import Callable, Iterable
from enum import Enum
from typing import Any

import pytest

from .conftest import kdt

ONE = dt.timedelta(1)
DAY_NAMES = [d.upper() for d in pycalendar.day_name]


class Simple:
    """The documented rules, written the slow way."""

    def __init__(self, weekend: set[int], holidays: set[dt.date]) -> None:
        self.weekend, self.holidays = weekend, holidays

    def is_business_day(self, d: dt.date) -> bool:
        return d.weekday() not in self.weekend and d not in self.holidays

    def step(self, d: dt.date, direction: int) -> dt.date:
        while not self.is_business_day(d):
            d += ONE * direction
        return d

    def add(self, d: dt.date, n: int) -> dt.date:
        for _ in range(abs(n)):
            d = self.step(d + (ONE if n > 0 else -ONE), 1 if n > 0 else -1)
        return d

    def count(self, a: dt.date, b: dt.date) -> int:
        if b < a:
            return -self.count(b, a)
        return sum(self.is_business_day(a + ONE * i) for i in range((b - a).days))


def weekend_days(weekend: Enum) -> set[int]:
    return (
        set()
        if weekend.name == "NONE"
        else {DAY_NAMES.index(n) for n in weekend.name.split("_")}
    )


def check(actual: Any, expected: Simple, rng: random.Random, n: int = 60) -> None:
    for _ in range(n):
        d = dt.date(2023, 12, 1) + ONE * rng.randrange(500)
        other = d + ONE * rng.randrange(-90, 90)
        shift = rng.randrange(-45, 45)
        assert actual.is_business_day(d) is expected.is_business_day(d), d
        assert actual.next_business_day(d) == expected.step(d, 1), d
        assert actual.previous_business_day(d) == expected.step(d, -1), d
        assert actual.add_business_days(d, shift) == expected.add(d, shift), (d, shift)
        assert actual.number_of_business_days(d, other) == expected.count(d, other), (
            d,
            other,
        )


def some_holidays(rng: random.Random) -> set[dt.date]:
    runs = {
        dt.date(2023, 11, 1) + ONE * (s + i)
        for s in rng.sample(range(600), 6)
        for i in range(rng.randrange(1, 12))
    }
    return runs | {dt.date(2023, 11, 1) + ONE * i for i in rng.sample(range(600), 25)}


@pytest.mark.parametrize("weekend", list(kdt.Weekend), ids=lambda w: w.name)
def test_single(weekend: Enum) -> None:
    rng = random.Random(weekend.name)
    days = weekend_days(weekend)
    holidays = some_holidays(rng)
    cal = kdt.CalendarSingle(weekend, list(holidays))
    check(cal, Simple(days, holidays), rng)
    check(kdt.CalendarSingle(weekend), Simple(days, set()), rng)
    monday = dt.date(2024, 1, 1)
    assert [cal.is_weekend(monday + ONE * i) for i in range(7)] == [
        i in days for i in range(7)
    ]
    assert cal.has_weekends() is bool(days) and cal.has_holidays()
    assert not kdt.CalendarSingle(weekend).has_holidays()


@pytest.mark.parametrize(
    ("cls", "business"), [(kdt.CalendarSequence, all), (kdt.CalendarUnion, any)]
)
def test_combined(cls: type, business: Callable[[Iterable[bool]], bool]) -> None:
    """A business day in every calendar of a sequence, in any calendar of a union."""
    rng = random.Random(cls.__name__)
    parts = [
        (kdt.Weekend.SATURDAY_SUNDAY, some_holidays(rng)),
        (kdt.Weekend.FRIDAY_SATURDAY, some_holidays(rng)),
        (kdt.Weekend.SUNDAY, set()),
    ]
    simple = [Simple(weekend_days(w), h) for w, h in parts]

    class Combined(Simple):
        def is_business_day(self, d: dt.date) -> bool:
            return business(part.is_business_day(d) for part in simple)

    expected = Combined(set(), set())
    singles = [kdt.CalendarSingle(w, list(h)) for w, h in parts]
    combined = cls(singles)
    check(combined, expected, rng)
    assert combined.calendars() == singles
    assert combined.has_holidays() and combined.has_weekends() is (business is all)
    sunday = dt.date(2024, 1, 7)  # no weekend day of the second calendar
    assert combined.is_weekend(sunday) is (business is all)


def test_calendar_generator() -> None:
    rules = kdt.CalendarGenerator("fixed 01-01 following\neaster -2\nlast mon 5")
    dates = rules.generate(2023, 2023)
    assert dates == [dt.date(2023, 1, 2), dt.date(2023, 4, 7), dt.date(2023, 5, 29)]
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, dates)
    assert cal.next_business_day(dt.date(2023, 1, 1)) == dt.date(2023, 1, 3)
    with pytest.raises(ValueError, match="line 2"):
        kdt.CalendarGenerator("easter\nfixed 02-30")


def test_unsorted_and_repeated_holidays() -> None:
    d = dt.date(2026, 5, 1)
    cal = kdt.CalendarSingle(kdt.Weekend.NONE, [d + ONE, d, d, d + ONE])
    assert cal.number_of_business_days(d, d + 3 * ONE) == 1
    assert cal.next_business_day(d) == d + 2 * ONE


def test_years() -> None:
    for year in (1900, 2000, 2023, 2024):
        leap = pycalendar.isleap(year)
        assert kdt.CalendarSingle.is_leap_year(year) is leap
        assert kdt.CalendarSingle().number_of_business_days_in_year(year) == 365 + leap
    assert (
        kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY).number_of_business_days_in_year(
            2026
        )
        == 261
    )


def test_registry(register: Callable[[str, object], object]) -> None:
    registry = kdt.CalendarRegistry
    saturday, sunday = dt.date(2026, 1, 3), dt.date(2026, 1, 4)
    a = register("A", kdt.CalendarSingle(kdt.Weekend.SATURDAY))
    b = register("B", kdt.CalendarSingle(kdt.Weekend.SUNDAY))
    assert registry.from_string("A") is a and registry.is_registered("A")
    both, either = registry.from_string("A + B"), registry.from_string("A~B")
    assert isinstance(both, kdt.CalendarSequence) and both.calendars() == [a, b]
    assert isinstance(either, kdt.CalendarUnion) and either.calendars() == [a, b]
    assert not both.is_business_day(saturday) and not both.is_business_day(sunday)
    assert either.is_business_day(saturday) and either.is_business_day(sunday)
    # '+' binds tighter than '~'.
    nested = registry.from_string("A+B~B")
    assert isinstance(nested, kdt.CalendarUnion) and nested.is_business_day(saturday)
    # A later registration replaces the earlier one, but not where it is in use.
    c = register("A", kdt.CalendarSingle())
    assert registry.from_string("A") is c and both.calendars() == [a, b]
    registry.unregister_calendar("A")
    registry.unregister_calendar("A")  # nothing to remove is not an error
    assert not registry.is_registered("A")
    assert register("Zürich 日本", a) and registry.from_string("Zürich 日本") is a


@pytest.mark.parametrize(
    "call",
    [
        lambda: kdt.CalendarSequence([]),
        lambda: kdt.CalendarUnion([]),
        lambda: kdt.CalendarSequence([None]),
        lambda: kdt.CalendarUnion([None]),
        lambda: kdt.CalendarRegistry.register_calendar("", kdt.CalendarSingle()),
        lambda: kdt.CalendarRegistry.register_calendar("A,B", kdt.CalendarSingle()),
        lambda: kdt.CalendarRegistry.register_calendar("A+B", kdt.CalendarSingle()),
        lambda: kdt.CalendarRegistry.register_calendar("A~B", kdt.CalendarSingle()),
        lambda: kdt.CalendarRegistry.register_calendar("A", None),
        lambda: kdt.CalendarRegistry.from_string("NOT_REGISTERED"),
        lambda: kdt.CalendarRegistry.from_string(""),
        lambda: kdt.CalendarRegistry.from_string("A+"),
        lambda: kdt.CalendarSingle().number_of_business_days(None, dt.date(2026, 1, 1)),
    ],
)
def test_invalid_arguments(call: Callable[[], object]) -> None:
    # Bad values are a ValueError (see test_bad_arguments_are_value_errors). A None
    # where an
    # object is required is a TypeError, raised before C++ is called.
    expected_errors: tuple[type[Exception], ...] = (ValueError, TypeError)
    with pytest.raises(expected_errors):
        call()
    assert not kdt.CalendarRegistry.is_registered("A")
