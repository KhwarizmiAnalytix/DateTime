# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""
What Python adds: conversions, Python subclasses, lifetimes, threads, errors, exit.
"""

from __future__ import annotations

import concurrent.futures
import copy as copy_module
import datetime as dt
import enum
import gc
import json
import pickle
import re
import weakref
from collections.abc import Callable
from pathlib import Path
from typing import Any, TYPE_CHECKING

import pytest

from .conftest import kdt, REPO, run_python

# pytest.importorskip loads the native module dynamically. Describe the
# inherited operations used by the Python subclasses in this test.
if TYPE_CHECKING:

    class Calendar:
        def number_of_business_days_in_year(self, year: int) -> int:
            raise NotImplementedError

        def has_weekends(self) -> bool:
            raise NotImplementedError

        def has_holidays(self) -> bool:
            raise NotImplementedError

    class BusinessDayConvention:
        def __init__(self, calendar: object = None) -> None:
            raise NotImplementedError

        def adjust(self, base_date: dt.date) -> dt.date:
            raise NotImplementedError

        def roll(self, base_date: dt.date, tenor: str) -> dt.date:
            raise NotImplementedError

else:
    Calendar = kdt.Calendar
    BusinessDayConvention = kdt.BusinessDayConvention

D = dt.date
ONE = dt.timedelta(1)


class Weekdays(Calendar):
    """A complete calendar written in Python."""

    def is_weekend(self, date: dt.date) -> bool:
        return date.weekday() >= 5

    def is_business_day(self, date: dt.date) -> bool:
        return not self.is_weekend(date)

    def next_business_day(self, date: dt.date) -> dt.date:
        while not self.is_business_day(date):
            date += ONE
        return date

    def previous_business_day(self, date: dt.date) -> dt.date:
        while not self.is_business_day(date):
            date -= ONE
        return date

    def add_business_days(
        self, from_: dt.date, number_of_business_days: int
    ) -> dt.date:
        step = ONE if number_of_business_days > 0 else -ONE
        for _ in range(abs(number_of_business_days)):
            from_ += step
            while not self.is_business_day(from_):
                from_ += step
        return from_

    def number_of_business_days(self, from_date: dt.date, to_date: dt.date) -> int:
        return sum(
            self.is_business_day(from_date + ONE * i)
            for i in range((to_date - from_date).days)
        )

    def has_weekends(self) -> bool:
        return True

    def has_holidays(self) -> bool:
        return False


# ------------------------------------------------------------------ the API itself
def test_everything_in_the_model_is_there() -> None:
    assert kdt.__file__ is not None
    # Next to the module in a wheel, higher up in a build tree.
    path = next(
        p / "api.json" for p in Path(kdt.__file__).parents if (p / "api.json").is_file()
    )
    model = json.loads(path.read_text(encoding="utf-8"))
    assert model["version"] == "1.0.0"
    assert (
        len(model["classes"]) + len(model["enums"]) == len(kdt.__all__) + 2
    )  # date, tenor
    assert set(kdt.__all__) == {
        "BusinessDayConvention",
        "BusinessDayConventionFromConvention",
        "BusinessDayConventionType",
        "Calendar",
        "CalendarDates",
        "CalendarGenerator",
        "CalendarRegistry",
        "CalendarSequence",
        "CalendarSingle",
        "CalendarUnion",
        "DayCountContext",
        "DayCountFraction",
        "DayCountFractionType",
        "MarketTenor",
        "MarketTenorKind",
        "TenorUnit",
        "Weekend",
    }
    for name in kdt.__all__:
        assert hasattr(kdt, name)
        members = [
            m for k, m in vars(getattr(kdt, name)).items() if not k.startswith("_")
        ]
        assert members
    assert "half-open interval" in kdt.Calendar.number_of_business_days.__doc__


def test_calendar_dates_relative_lookup() -> None:
    dates = [D(2027, 2, 4), D(2027, 3, 18), D(2027, 4, 29)]
    events = kdt.CalendarDates([dates[0], *dates])
    for offset, reference in enumerate(dates):
        for position, day in enumerate(dates):
            assert events.relative_date(reference, position - offset) == day
        for index in (-1 - offset, len(dates) - offset):
            with pytest.raises(IndexError, match="out of range"):
                events.relative_date(reference, index)


@pytest.mark.parametrize("index", [-1, 0, 1])
def test_calendar_dates_requires_listed_reference(index: int) -> None:
    day = D(2027, 3, 18)
    events = kdt.CalendarDates([day - ONE, day + ONE])
    with pytest.raises(ValueError, match="not in the calendar"):
        events.relative_date(day, index)


def test_calendar_dates_rejects_unsorted_input() -> None:
    day = D(2027, 3, 18)
    with pytest.raises(ValueError, match="sorted.*index 3"):
        kdt.CalendarDates([day, day, day + ONE, day])


def test_calendar_dates_empty_invalid_and_excel_serials() -> None:
    events = kdt.CalendarDates([46381.0, 46382.0])
    assert events.relative_date(46381.0, 1) == D(2026, 12, 26)
    with pytest.raises(ValueError, match="not in the calendar"):
        kdt.CalendarDates([]).relative_date(46381.0, 0)
    with pytest.raises(ValueError, match="Invalid reference date"):
        events.relative_date(None, 0)
    with pytest.raises(ValueError, match="Invalid event date"):
        kdt.CalendarDates([None])


@pytest.mark.parametrize(
    ("name", "header", "cpp"),
    [
        (
            "DayCountFractionType",
            "day_count_fraction/day_count_fraction_enum.h",
            "day_count_fraction_enum",
        ),
        ("Weekend", "calendar/calendar_single.h", "weekend_enum"),
        ("TenorUnit", "tenor/tenor.h", "tenor_unit_enum"),
    ],
)
def test_enums_match_the_headers(name: str, header: str, cpp: str) -> None:
    text = (REPO / "include" / header).read_text(encoding="utf-8")
    match = re.search(
        rf"enum class [^;{{]*\b{cpp} : int\s*\{{(.*?)\}};", text, re.DOTALL
    )
    assert match is not None, cpp
    body = re.sub(
        r"//[^\n]*|/\*.*?\*/",
        "",
        match.group(1),
        flags=re.DOTALL,
    )
    expected = {n: int(v) for n, v in re.findall(r"(\w+)\s*=\s*(-?\d+)", body)}
    python = getattr(kdt, name)
    assert {m.name: m.value for m in python} == expected and issubclass(
        python, enum.Enum
    )
    assert all(pickle.loads(pickle.dumps(m)) is m for m in python)


# ------------------------------------------------------------------ conversions
def test_dates() -> None:
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 12, 25)])

    class MyDate(dt.date):
        pass

    assert cal.next_business_day(MyDate(2026, 12, 25)) == D(2026, 12, 28)
    assert type(cal.next_business_day(D(2026, 12, 24))) is dt.date
    for bad in (
        True,
        dt.datetime(2026, 1, 15),
        dt.datetime(2026, 1, 15, 15, 30, tzinfo=dt.timezone.utc),
        dt.time(1),
    ):
        with pytest.raises(TypeError):
            cal.is_business_day(bad)
    # The whole range of datetime.date, and dates before 1970.
    plain = kdt.CalendarSingle()
    for d in (D.min, D(1582, 10, 15), D(1969, 12, 31), D(1970, 1, 1), D.max):
        assert plain.next_business_day(d) == d
    assert plain.number_of_business_days(D.min, D.max) == (D.max - D.min).days


@pytest.mark.parametrize(
    ("value", "expected"),
    [
        ("2026-12-25", D(2026, 12, 25)),
        ("2026-12-25T12:30:00", D(2026, 12, 25)),
        ("25Dec2026", D(2026, 12, 25)),
        ("Dec2026", D(2026, 12, 1)),
        (46381.5, D(2026, 12, 25)),
        (59.25, D(1900, 2, 28)),
    ],
)
def test_date_arguments(value: str | float, expected: D) -> None:
    assert kdt.CalendarSingle().next_business_day(value) == expected


@pytest.mark.parametrize(
    "value",
    ["2026-02-29", "2026-02-01junk", "2026-01-1x", "1Jan2026X", "46381", "3M", ""],
)
def test_bad_date_text(value: str) -> None:
    with pytest.raises(ValueError):
        kdt.CalendarSingle().next_business_day(value)


def test_mixed_date_inputs_and_tenor_strings() -> None:
    dates = kdt.CalendarDates(["2026-12-24", 46381.5, D(2026, 12, 26)])
    assert dates.relative_date("25Dec2026", 1) == D(2026, 12, 26)
    assert dates.relative_date(46381.25, -1) == D(2026, 12, 24)
    ctx = kdt.DayCountContext()
    ctx.reference_periods = [("2026-12-24", 46381.5)]
    assert ctx.reference_periods == [(D(2026, 12, 24), D(2026, 12, 25))]
    imm = kdt.BusinessDayConvention("IMM")
    assert imm.roll("2026-12-25", "3M") == D(2027, 3, 17)
    assert imm.roll(46381.5, "3m") == D(2027, 3, 17)
    with pytest.raises(TypeError):
        imm.roll("2026-12-25", 3)
    with pytest.raises(ValueError):
        imm.roll("2026-12-25", "3Q")


def test_excel_dates(register: Callable[[str, object], object]) -> None:
    """A number is the date that Excel shows for it."""
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [46381.0])  # 2026-12-25
    christmas = D(2026, 12, 25)
    assert not cal.is_business_day(christmas) and not cal.is_business_day(46381)
    assert cal.next_business_day(46381.0) == D(2026, 12, 28)  # dates come back as dates
    act360 = kdt.DayCountFraction("ACT/360")
    assert act360.fraction(46037, 46218.0) == act360.fraction(
        D(2026, 1, 15), D(2026, 7, 15)
    )
    register("X", cal)
    assert kdt.BusinessDayConvention("FOLLOWING,X").roll(46381, "0D") == D(2026, 12, 28)
    context = kdt.DayCountContext()
    context.maturity_date = 46381
    context.reference_periods = [(46037, 46218)]
    assert context.maturity_date == christmas
    assert context.reference_periods == [(D(2026, 1, 15), D(2026, 7, 15))]
    plain = kdt.CalendarSingle()
    for number, d in (
        (1, D(1900, 1, 1)),
        (59, D(1900, 2, 28)),
        (61, D(1900, 3, 1)),
        (25569, D(1970, 1, 1)),
        (2958465, D.max),
    ):
        assert plain.next_business_day(number) == d
    for bad in (
        0,
        60,
        -5,
        60.25,
        20261225,
        2958466,
        float("nan"),
        float("inf"),
        10**400,
    ):
        expected_errors: tuple[type[Exception], ...] = (ValueError, OverflowError)
        with pytest.raises(expected_errors):
            plain.next_business_day(bad)


def test_no_date_is_none() -> None:
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)
    assert cal.next_business_day(None) is cal.previous_business_day(None) is None
    assert cal.add_business_days(None, 3) is None
    assert kdt.BusinessDayConvention.from_string("EOM").adjust(None) is None


def test_holidays_from_any_collection() -> None:
    d = D(2026, 1, 1)
    for holidays in ([d], (d,), {d}, {d: 1}.keys(), (x for x in [d])):
        assert not kdt.CalendarSingle(kdt.Weekend.NONE, holidays).is_business_day(d)
    assert not kdt.CalendarSingle(kdt.Weekend.NONE, ["2026-01-01"]).is_business_day(d)


def test_other_arguments() -> None:
    cal = kdt.CalendarSingle()
    assert cal.add_business_days(from_=D(2026, 1, 1), number_of_business_days=1) == D(
        2026, 1, 2
    )
    for bad in (1.5, "1", None, 2**31):
        with pytest.raises(TypeError):
            cal.add_business_days(D(2026, 1, 1), bad)
    with pytest.raises(TypeError):
        kdt.CalendarSingle(3)  # not a Weekend
    with pytest.raises(TypeError):
        kdt.CalendarRegistry()


def test_day_count_without_a_date() -> None:
    # In its own process: ACT_ACT_YEAR used to loop forever here.
    proc = run_python(
        """
for t in kdt.DayCountFractionType:
    if t.name not in ('INVALID', 'ACT_ACT_ICMA'):
        start = dt.date(2026, 1, 1)
        for dates in ((None, start), (start, None), (None, None)):
            for args in (dates, (*dates, kdt.DayCountContext())):
                try: kdt.DayCountFraction(t, kdt.CalendarSingle()).fraction(*args)
                except ValueError: continue
                raise SystemExit(f'{t} accepts {args}')
""",
        timeout=15,
    )
    assert proc.returncode == 0, proc.stderr


# ------------------------------------------------------------------ built from text
def test_day_count_from_its_name() -> None:
    cal = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)
    T = kdt.DayCountFractionType
    for name, type_ in (
        ("ACT/360", T.ACT_360),
        ("ACT/365.FIXED", T.ACT_365),
        ("ACT/ACT.ISDA", T.ACT_ACT),
        ("ACT/ACT.ICMA", T.ACT_ACT_ICMA),
        ("30/360", T.B_30_360),
        ("30E/360.ISDA", T.B_30E_360_ISDA),
        ("Actual360", T.ACT_360),
        ("Act/Act Year", T.ACT_ACT_YEAR),
    ):
        for rule in (
            kdt.DayCountFraction(name),
            kdt.DayCountFraction.from_string(name),
        ):
            assert type(rule) is kdt.DayCountFraction and rule.type is type_
    assert (
        kdt.DayCountFraction("BUS/252", cal).fraction(D(2026, 1, 5), D(2026, 1, 12))
        == 5 / 252
    )
    assert kdt.DayCountFraction("BUS/252", holiday_list=cal).type is T.BUS_252
    for bad in ("", "act/360", "NOPE", "INVALID"):
        with pytest.raises(ValueError, match="day"):
            kdt.DayCountFraction(bad)


def test_convention_from_text(register: Callable[[str, object], object]) -> None:
    register("X", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY))
    saturday = D(2026, 1, 31)
    for text in (
        "FOLLOWING,X",
        "MODFOLLOWING,X",
        "IMM",
        "(15) & (LAST_FRIDAY)",
        "2B,X",
    ):
        convention = kdt.BusinessDayConvention(text)
        assert type(convention) is kdt.BusinessDayConvention
        assert convention.adjust(saturday) == kdt.BusinessDayConvention.from_string(
            text
        ).adjust(saturday)
    assert kdt.BusinessDayConvention("FOLLOWING,X").roll(saturday, "1B") == D(
        2026, 2, 2
    )
    with pytest.raises(ValueError, match="unregistered calendar 'NOPE'"):
        kdt.BusinessDayConvention("FOLLOWING,NOPE")


# ------------------------------------------------------------------ Python subclasses
def test_python_calendar_used_by_cpp(register: Callable[[str, object], object]) -> None:
    mine = Weekdays()
    register("MINE", mine)
    same = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)
    sequence = kdt.CalendarSequence([mine, kdt.CalendarSingle()])
    following = kdt.BusinessDayConvention.from_string("FOLLOWING,MINE")
    bus252 = kdt.DayCountFraction(kdt.DayCountFractionType.BUS_252, mine)
    for i in range(30):
        d = D(2026, 1, 1) + ONE * i
        assert sequence.is_business_day(d) is same.is_business_day(d)
        assert following.adjust(d) == same.next_business_day(d)
        assert following.roll(d, "3B") == same.add_business_days(d, 3)
        assert (
            bus252.fraction(d, d + 40 * ONE)
            == same.number_of_business_days(d, d + 40 * ONE) / 252
        )
    assert mine.number_of_business_days_in_year(2026) == 261  # inherited C++ code
    assert kdt.CalendarRegistry.from_string("MINE") is mine


def test_python_convention() -> None:
    class DayAfter(BusinessDayConvention):
        def adjust(self, base_date: dt.date) -> dt.date:
            return base_date + ONE

    convention = DayAfter(kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY))
    assert convention.roll(D(2026, 1, 30), "1M") == D(
        2026, 3, 1
    )  # 28 February, then adjust()
    assert convention.roll(D(2026, 1, 30), "1B") == D(2026, 2, 2)  # its calendar


def test_errors_from_python_code() -> None:
    class Broken(Weekdays):
        def is_business_day(self, date: dt.date) -> bool:
            raise KeyError("boom")

        def next_business_day(self, date: dt.date) -> Any:
            # Deliberately violate the callback contract at the native boundary.
            return "not a date"

    with pytest.raises(KeyError, match="boom"):
        kdt.CalendarSequence([Broken()]).is_business_day(D(2026, 1, 1))
    with pytest.raises(ValueError, match="not a date"):
        kdt.CalendarSequence([Broken()]).next_business_day(D(2026, 1, 1))

    class Unfinished(BusinessDayConvention):
        pass

    with pytest.raises(RuntimeError, match="pure virtual"):
        Unfinished().adjust(D(2026, 1, 1))

    class NoInit(Weekdays):
        def __init__(self) -> None:
            pass

    with pytest.raises(TypeError, match="__init__"):
        NoInit()


@pytest.mark.parametrize("combine", [kdt.CalendarSequence, kdt.CalendarUnion])
def test_errors_from_has_weekends_and_has_holidays(combine: type) -> None:
    # C++ used to declare both noexcept, so any error ended the process.
    class Broken(Calendar):
        def has_weekends(self) -> bool:
            raise KeyError("boom")

        def is_weekend(
            self, date: dt.date
        ) -> bool:  # what CalendarUnion.has_weekends() asks
            raise KeyError("boom")

        has_holidays = has_weekends

    class Unfinished(Calendar):
        pass

    for method in ("has_weekends", "has_holidays"):
        with pytest.raises(KeyError, match="boom"):
            getattr(combine([Broken()]), method)()
        with pytest.raises(RuntimeError, match="pure virtual"):
            getattr(combine([Unfinished()]), method)()


# ------------------------------------------------------------------ lifetimes,
# threads, exit
def test_cpp_keeps_a_python_calendar_alive() -> None:
    calendar = Weekdays()
    alive = weakref.ref(calendar)
    sequence = kdt.CalendarSequence([calendar])
    del calendar
    gc.collect()
    assert not sequence.is_business_day(D(2026, 1, 3))
    assert type(sequence.calendars()[0]) is Weekdays
    del sequence
    gc.collect()
    assert alive() is None


def test_objects_made_from_temporaries(
    register: Callable[[str, object], object],
) -> None:
    register("TEMP", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY))
    convention = kdt.BusinessDayConvention.from_string("FOLLOWING,TEMP")
    kdt.CalendarRegistry.unregister_calendar("TEMP")
    gc.collect()
    assert convention.adjust(D(2026, 1, 3)) == D(2026, 1, 5)


def test_threads(register: Callable[[str, object], object]) -> None:
    register("MINE", Weekdays())
    act = kdt.DayCountFraction(kdt.DayCountFractionType.ACT_ACT)

    def work(n: int) -> int:
        name = f"T{n}"
        for i in range(300):
            kdt.CalendarRegistry.register_calendar(name, kdt.CalendarSingle())
            rule = kdt.BusinessDayConvention.from_string(f"FOLLOWING,MINE+{name}")
            assert rule.adjust(D(2026, 1, 3)) == D(2026, 1, 5)
            assert act.fraction(D(2025, 1, 1), D(2026, 1, 1)) == 1.0
            kdt.CalendarRegistry.unregister_calendar(name)
        return n

    with concurrent.futures.ThreadPoolExecutor(8) as pool:
        assert list(pool.map(work, range(8))) == list(range(8))


@pytest.mark.parametrize(
    "setup",
    [
        "kdt.CalendarRegistry.register_calendar('C', kdt.CalendarSingle())",
        "class C(kdt.Calendar): "
        "pass\nkdt.CalendarRegistry.register_calendar('PY', C())",
        "class C(kdt.Calendar): pass\nkeep = kdt.CalendarSequence([C()])",
    ],
)
def test_clean_exit(setup: str) -> None:
    proc = run_python(setup)
    assert (proc.returncode, proc.stderr) == (0, "")


# ------------------------------------------------------------------ former faults
# Each of these was a known fault (see docs/python-bindings-plan.md) and is fixed.
def test_registry_does_not_grow() -> None:
    before = len(kdt._REGISTERED)
    for _ in range(10):
        kdt.CalendarRegistry.register_calendar("GROW", kdt.CalendarSingle())
        kdt.CalendarRegistry.unregister_calendar("GROW")
    assert len(kdt._REGISTERED) == before


def test_abstract_classes() -> None:
    for abstract in (kdt.Calendar, kdt.BusinessDayConvention):
        with pytest.raises(TypeError, match="abstract"):
            abstract()

    # A subclass may be built: the script implements the virtual methods.
    class Weekdays(Calendar):
        pass

    assert isinstance(Weekdays(), kdt.Calendar)


def test_is_business_day_without_a_date() -> None:
    with pytest.raises(ValueError):
        kdt.CalendarSingle().is_business_day(None)


def test_bad_arguments_are_value_errors() -> None:
    with pytest.raises(ValueError):
        kdt.CalendarRegistry.from_string("NOT_REGISTERED")


def test_result_outside_the_range_of_date() -> None:
    with pytest.raises(OverflowError, match="10000-01-0"):
        kdt.CalendarSingle().add_business_days(D.max, 1)


def test_append_to_reference_periods() -> None:
    context = kdt.DayCountContext()
    context.reference_periods.append((D(2026, 1, 1), D(2026, 7, 1)))
    assert context.reference_periods == [(D(2026, 1, 1), D(2026, 7, 1))]

    periods = context.reference_periods
    periods.extend([(D(2026, 7, 1), D(2027, 1, 1))])
    periods[0] = (D(2025, 12, 1), D(2026, 7, 1))
    assert len(context.reference_periods) == 2
    assert periods == context.reference_periods
    assert context.reference_periods[0] == (D(2025, 12, 1), D(2026, 7, 1))
    context.reference_periods.clear()
    assert context.reference_periods == []

    # A change the setter rejects is not kept.
    context.reference_periods.append((D(2026, 1, 1), D(2026, 7, 1)))
    expected_errors: tuple[type[Exception], ...] = (ValueError, TypeError)
    with pytest.raises(expected_errors):
        context.reference_periods.append("not a period")
    assert context.reference_periods == [(D(2026, 1, 1), D(2026, 7, 1))]
    copy = pickle.loads(pickle.dumps(context.reference_periods))
    assert copy == context.reference_periods and type(copy) is list


def roundtrip(value: object) -> Any:
    return pickle.loads(pickle.dumps(value))


def test_pickle_calendar_single() -> None:
    holidays = [D(2026, 12, 25), D(2027, 1, 1)]
    calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, holidays)
    for copy in (roundtrip(calendar), copy_module.deepcopy(calendar)):
        assert copy is not calendar
        assert copy.weekend_type == kdt.Weekend.SATURDAY_SUNDAY
        assert copy.dates == holidays
        for day in (D(2026, 12, 24), D(2026, 12, 25), D(2026, 12, 26), D(2027, 1, 1)):
            assert copy.is_business_day(day) == calendar.is_business_day(day)


def test_pickle_day_count_fraction() -> None:
    T = kdt.DayCountFractionType
    assert roundtrip(kdt.DayCountFraction()) == kdt.DayCountFraction()
    assert roundtrip(kdt.DayCountFraction(T.ACT_360)).type is T.ACT_360

    # BUS/252 carries its calendar, so the copy counts the same business days.
    calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 12, 25)])
    rule = kdt.DayCountFraction(T.BUS_252, calendar)
    copy = roundtrip(rule)
    assert copy.fraction(D(2026, 12, 1), D(2027, 1, 4)) == rule.fraction(
        D(2026, 12, 1), D(2027, 1, 4)
    )
    # The calendar is compared by content, so the copy equals the original and hashes
    # alike.
    assert copy == rule and hash(copy) == hash(rule)
    assert copy.holiday_list is not calendar
    other = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 12, 24)])
    assert kdt.DayCountFraction(T.BUS_252, other) != rule
    assert kdt.DayCountFraction(T.BUS_252, kdt.CalendarSequence([calendar])) != rule


def test_pickle_day_count_context() -> None:
    context = kdt.DayCountContext()
    context.coupons_per_year = 2.0
    context.maturity_date = D(2031, 6, 30)
    context.reference_periods = [(D(2026, 1, 1), D(2026, 7, 1))]
    copy = roundtrip(context)
    assert copy.coupons_per_year == 2.0
    assert copy.maturity_date == D(2031, 6, 30)
    assert copy.coupon_end_date is None
    assert copy.reference_periods == [(D(2026, 1, 1), D(2026, 7, 1))]


def test_pickle_convention_from_text() -> None:
    convention = kdt.BusinessDayConvention.from_string("EOM")
    copy = roundtrip(convention)
    assert copy.adjust(D(2026, 2, 10)) == convention.adjust(D(2026, 2, 10))

    # Calendars are named in the text, so the reader needs them registered.
    kdt.CalendarRegistry.register_calendar(
        "PICKLED", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY)
    )
    try:
        text = "MODFOLLOWING,PICKLED"
        copy = roundtrip(kdt.BusinessDayConvention(text))
        assert copy.adjust(D(2026, 8, 1)) == D(2026, 8, 3)
    finally:
        kdt.CalendarRegistry.unregister_calendar("PICKLED")


class Identity(BusinessDayConvention):
    """A convention written in Python: it has no text."""

    def __init__(self) -> None:
        super().__init__()
        self.tag = "none"

    def adjust(self, base_date: dt.date) -> dt.date:
        return base_date


class NeedsAnArgument(BusinessDayConvention):
    def __init__(self, days: int) -> None:
        super().__init__()
        self.days = days

    def adjust(self, base_date: dt.date) -> dt.date:
        return base_date + ONE * self.days


def test_pickle_script_subclass() -> None:
    # A class written in Python is rebuilt by calling it, then restoring its attributes.
    mine = Identity()
    mine.tag = "kept"
    for copy in (roundtrip(mine), copy_module.deepcopy(mine)):
        assert type(copy) is Identity and copy is not mine
        assert copy.tag == "kept"
        assert copy.adjust(D(2026, 2, 10)) == D(2026, 2, 10)

    # Calendars written in Python too, alone and inside a combination.
    for calendar in (Weekdays(), kdt.CalendarSequence([Weekdays()])):
        copy = roundtrip(calendar)
        assert copy is not calendar and type(copy) is type(calendar)
        assert not copy.is_business_day(D(2026, 1, 3))
    assert (
        type(roundtrip(kdt.CalendarSequence([Weekdays()])).calendars()[0]) is Weekdays
    )


def test_pickle_without_a_way_back_says_so() -> None:
    # Its class cannot be called without arguments, so it is refused when pickled,
    # not when read.
    with pytest.raises(pickle.PicklingError, match="without arguments"):
        pickle.dumps(NeedsAnArgument(2))

    # A local class is not importable, which pickle reports itself.
    class Local(BusinessDayConvention):
        def adjust(self, base_date: dt.date) -> dt.date:
            return base_date

    expected_errors: tuple[type[Exception], ...] = (
        pickle.PicklingError,
        AttributeError,
    )
    with pytest.raises(expected_errors, match="local"):
        pickle.dumps(Local())


def test_pickle_combined_calendars() -> None:
    holiday = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, [D(2026, 12, 25)])
    plain = kdt.CalendarSingle(kdt.Weekend.SUNDAY)
    for combine in (kdt.CalendarSequence, kdt.CalendarUnion):
        original = combine([holiday, plain])
        for copy in (roundtrip(original), copy_module.deepcopy(original)):
            assert type(copy) is combine and copy is not original
            assert [c.weekend_type for c in copy.calendars()] == [
                kdt.Weekend.SATURDAY_SUNDAY,
                kdt.Weekend.SUNDAY,
            ]
            for day in (
                D(2026, 12, 24),
                D(2026, 12, 25),
                D(2026, 12, 26),
                D(2026, 12, 27),
            ):
                assert copy.is_business_day(day) == original.is_business_day(day)

    # Nested, and as the calendar of a BUS/252 rule.
    nested = kdt.CalendarUnion([kdt.CalendarSequence([holiday, plain]), plain])
    copy = roundtrip(nested)
    assert type(copy.calendars()[0]) is kdt.CalendarSequence
    rule = kdt.DayCountFraction(kdt.DayCountFractionType.BUS_252, nested)
    assert roundtrip(rule) == rule


def test_read_only_lists_refuse_changes() -> None:
    holidays = [D(2026, 12, 25), D(2027, 1, 1)]
    calendar = kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY, holidays)
    # The list is a copy of what C++ holds and there is no setter: a change would be
    # kept
    # nowhere, so it is refused rather than silently lost.
    changes: tuple[Callable[[], object], ...] = (
        lambda: calendar.dates.append(D(2027, 5, 1)),
        lambda: calendar.dates.extend([D(2027, 5, 1)]),
        lambda: calendar.dates.insert(0, D(2027, 5, 1)),
        lambda: calendar.dates.remove(D(2026, 12, 25)),
        lambda: calendar.dates.pop(),
        lambda: calendar.dates.clear(),
        lambda: calendar.dates.sort(),
        lambda: calendar.dates.reverse(),
        lambda: calendar.dates.__setitem__(0, D(2027, 5, 1)),
        lambda: calendar.dates.__delitem__(0),
    )
    for change in changes:
        with pytest.raises(TypeError, match="CalendarSingle.dates is read-only"):
            change()
    with pytest.raises(AttributeError):
        calendar.dates = holidays
    assert calendar.dates == holidays
    # Reading is unaffected: it is still a list, and copies are ordinary lists.
    assert isinstance(calendar.dates, list)
    assert sorted(calendar.dates, reverse=True) == holidays[::-1]
    assert type(roundtrip(calendar.dates)) is list
    assert type(copy_module.copy(calendar.dates)) is list


def test_equal_rules_are_equal() -> None:
    T = kdt.DayCountFractionType
    assert kdt.DayCountFraction() == kdt.DayCountFraction()
    assert kdt.DayCountFraction(T.ACT_360) == kdt.DayCountFraction("ACT/360")
    assert kdt.DayCountFraction(T.ACT_360) != kdt.DayCountFraction(T.ACT_365)
    assert len({kdt.DayCountFraction("ACT/360"), kdt.DayCountFraction(T.ACT_360)}) == 1


def test_repr() -> None:
    rule = kdt.DayCountFraction(kdt.DayCountFractionType.ACT_360)
    assert repr(rule) == "<DayCountFraction ACT/360>"
    assert str(rule) == "ACT/360"
