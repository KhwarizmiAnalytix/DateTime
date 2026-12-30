# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Calendars against a day-by-day Python implementation, and the registry.

Scripts see one calendar class: Calendar.from_holidays makes a single calendar, and
Calendar.from_string (or Calendar(text)) combines registered ones.
"""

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


EVERY_DAY = kdt.Calendar.from_holidays(kdt.Weekend.NONE)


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
    cal = kdt.Calendar.from_holidays(weekend, list(holidays))
    check(cal, Simple(days, holidays), rng)
    check(kdt.Calendar.from_holidays(weekend), Simple(days, set()), rng)
    monday = dt.date(2024, 1, 1)
    assert [cal.is_weekend(monday + ONE * i) for i in range(7)] == [
        i in days for i in range(7)
    ]
    assert cal.has_weekends() is bool(days) and cal.has_holidays()
    assert not kdt.Calendar.from_holidays(weekend).has_holidays()


@pytest.mark.parametrize(("operator", "business"), [("+", all), ("~", any)])
def test_combined(
    operator: str,
    business: Callable[[Iterable[bool]], bool],
    register: Callable[[str, object], object],
) -> None:
    """A business day in every calendar of a sequence (+), in any calendar of a union
    (~)."""
    rng = random.Random(operator)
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
    for i, (w, h) in enumerate(parts):
        register(f"P{i}", kdt.Calendar.from_holidays(w, list(h)))
    combined = kdt.Calendar.from_string(operator.join(f"P{i}" for i in range(3)))
    check(combined, expected, rng)
    assert combined.has_holidays() and combined.has_weekends() is (business is all)
    sunday = dt.date(2024, 1, 7)  # no weekend day of the second calendar
    assert combined.is_weekend(sunday) is (business is all)


def test_unsorted_and_repeated_holidays() -> None:
    d = dt.date(2026, 5, 1)
    cal = kdt.Calendar.from_holidays(kdt.Weekend.NONE, [d + ONE, d, d, d + ONE])
    assert cal.number_of_business_days(d, d + 3 * ONE) == 1
    assert cal.next_business_day(d) == d + 2 * ONE


def test_years() -> None:
    every_day = kdt.Calendar.from_holidays(kdt.Weekend.NONE)
    for year in (1900, 2000, 2023, 2024):
        leap = pycalendar.isleap(year)
        assert every_day.number_of_business_days_in_year(year) == 365 + leap
    weekdays = kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY)
    assert weekdays.number_of_business_days_in_year(2026) == 261


def test_registry(register: Callable[[str, object], object]) -> None:
    calendar = kdt.Calendar
    saturday, sunday = dt.date(2026, 1, 3), dt.date(2026, 1, 4)
    a = register("A", calendar.from_holidays(kdt.Weekend.SATURDAY))
    register("B", calendar.from_holidays(kdt.Weekend.SUNDAY))
    assert calendar.from_string("A") is a and calendar.is_registered("A")
    # The constructor reads the same text.
    assert calendar("A") is not None and not calendar("A").is_business_day(saturday)
    both, either = calendar.from_string("A + B"), calendar("A~B")
    assert not both.is_business_day(saturday) and not both.is_business_day(sunday)
    assert either.is_business_day(saturday) and either.is_business_day(sunday)
    # '+' binds tighter than '~'.
    assert calendar.from_string("A+B~B").is_business_day(saturday)
    # A later registration replaces the earlier one, but not where it is in use.
    c = register("A", calendar.from_holidays(kdt.Weekend.NONE))
    assert calendar.from_string("A") is c and not both.is_business_day(saturday)
    calendar.unregister_calendar("A")
    calendar.unregister_calendar("A")  # nothing to remove is not an error
    assert not calendar.is_registered("A")
    assert register("Zürich 日本", a) and calendar.from_string("Zürich 日本") is a


def test_only_the_calendar_class_is_bound() -> None:
    for hidden in (
        "CalendarSingle",
        "CalendarSequence",
        "CalendarUnion",
        "CalendarRegistry",
        "CalendarGenerator",
    ):
        assert not hasattr(kdt, hidden), hidden


def test_calendar_is_abstract() -> None:
    with pytest.raises(TypeError, match="abstract"):
        kdt.Calendar()


@pytest.mark.parametrize(
    "call",
    [
        lambda: kdt.Calendar.register_calendar("", EVERY_DAY),
        lambda: kdt.Calendar.register_calendar("A,B", EVERY_DAY),
        lambda: kdt.Calendar.register_calendar("A+B", EVERY_DAY),
        lambda: kdt.Calendar.register_calendar("A~B", EVERY_DAY),
        lambda: kdt.Calendar.register_calendar("A", None),
        lambda: kdt.Calendar.from_string("NOT_REGISTERED"),
        lambda: kdt.Calendar.from_string(""),
        lambda: kdt.Calendar.from_string("A+"),
        lambda: kdt.Calendar("NOT_REGISTERED"),
        lambda: EVERY_DAY.number_of_business_days(None, dt.date(2026, 1, 1)),
    ],
)
def test_invalid_arguments(call: Callable[[], object]) -> None:
    # Bad values are a ValueError (see test_bad_arguments_are_value_errors). A None
    # where an
    # object is required is a TypeError, raised before C++ is called.
    expected_errors: tuple[type[Exception], ...] = (ValueError, TypeError)
    with pytest.raises(expected_errors):
        call()
    assert not kdt.Calendar.is_registered("A")


def test_coverage_and_registering_together() -> None:
    days = [dt.date(2027, 1, 1)]
    plain = kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY, days)
    bounded = kdt.Calendar.with_coverage(
        plain, dt.date(2027, 1, 1), dt.date(2027, 12, 31)
    )
    assert not bounded.is_business_day(dt.date(2027, 1, 1))
    with pytest.raises(ValueError):
        bounded.is_business_day(dt.date(2028, 1, 3))
    kdt.Calendar.register_calendars(["TOGETHER_A", "TOGETHER_B"], [plain, bounded])
    assert kdt.Calendar.from_string("TOGETHER_B") is bounded
    for name in ("TOGETHER_A", "TOGETHER_B"):
        kdt.Calendar.unregister_calendar(name)
