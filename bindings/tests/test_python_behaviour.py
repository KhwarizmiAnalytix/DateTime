# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""What Python adds: conversions, Python subclasses, lifetimes, threads, errors, exit."""

from __future__ import annotations

import concurrent.futures
import datetime as dt
import enum
import gc
import json
import pickle
import re
import weakref
from pathlib import Path

import pytest
from conftest import kdt, REPO, run_python

D = dt.date
ONE = dt.timedelta(1)


class Weekdays(kdt.Calendar):
    """A complete calendar written in Python."""

    def is_weekend(self, date):  # type: ignore[no-untyped-def]
        return date.weekday() >= 5

    def is_business_day(self, date):  # type: ignore[no-untyped-def]
        return not self.is_weekend(date)

    def next_business_day(self, date):  # type: ignore[no-untyped-def]
        while not self.is_business_day(date):
            date += ONE
        return date

    def previous_business_day(self, date):  # type: ignore[no-untyped-def]
        while not self.is_business_day(date):
            date -= ONE
        return date

    def add_business_days(self, from_, number_of_business_days):  # type: ignore[no-untyped-def]
        step = ONE if number_of_business_days > 0 else -ONE
        for _ in range(abs(number_of_business_days)):
            from_ += step
            while not self.is_business_day(from_):
                from_ += step
        return from_

    def number_of_business_days(self, from_date, to_date):  # type: ignore[no-untyped-def]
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
        "Calendar",
        "CalendarDates",
        "CalendarRegistry",
        "CalendarSequence",
        "CalendarSingle",
        "CalendarUnion",
        "DayCountContext",
        "DayCountFraction",
        "DayCountFractionType",
        "Frequency",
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
        ("Frequency", "tenor.h", "frequency_enum"),
        ("TenorUnit", "tenor.h", "tenor_unit_enum"),
    ],
)
def test_enums_match_the_headers(name: str, header: str, cpp: str) -> None:
    text = (REPO / "include" / header).read_text(encoding="utf-8")
    body = re.sub(
        r"//[^\n]*|/\*.*?\*/",
        "",
        re.search(  # type: ignore[union-attr]
            rf"enum class [^;{{]*\b{cpp} : int\s*\{{(.*?)\}};", text, re.DOTALL
        ).group(1),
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
    ):  # noqa: UP017 - Python 3.10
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
    with pytest.raises(RuntimeError):
        imm.roll("2026-12-25", "3Q")


def test_excel_dates(register) -> None:  # type: ignore[no-untyped-def]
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
        with pytest.raises((ValueError, OverflowError)):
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
        for dates in ((None, dt.date(2026, 1, 1)), (dt.date(2026, 1, 1), None), (None, None)):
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


def test_convention_from_text(register) -> None:  # type: ignore[no-untyped-def]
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
def test_python_calendar_used_by_cpp(register) -> None:  # type: ignore[no-untyped-def]
    mine = register("MINE", Weekdays())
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
    class DayAfter(kdt.BusinessDayConvention):
        def adjust(self, base_date):  # type: ignore[no-untyped-def]
            return base_date + ONE

    convention = DayAfter(kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY))
    assert convention.roll(D(2026, 1, 30), "1M") == D(
        2026, 3, 1
    )  # 28 February, then adjust()
    assert convention.roll(D(2026, 1, 30), "1B") == D(2026, 2, 2)  # its calendar


def test_errors_from_python_code() -> None:
    class Broken(Weekdays):
        def is_business_day(self, date):  # type: ignore[no-untyped-def]
            raise KeyError("boom")

        def next_business_day(self, date):  # type: ignore[no-untyped-def]
            return "not a date"

    with pytest.raises(KeyError, match="boom"):
        kdt.CalendarSequence([Broken()]).is_business_day(D(2026, 1, 1))
    with pytest.raises(ValueError, match="not a date"):
        kdt.CalendarSequence([Broken()]).next_business_day(D(2026, 1, 1))
    with pytest.raises(RuntimeError, match="pure virtual"):
        kdt.BusinessDayConvention().adjust(D(2026, 1, 1))

    class NoInit(Weekdays):
        def __init__(self) -> None:
            pass

    with pytest.raises(TypeError, match="__init__"):
        NoInit()


@pytest.mark.parametrize("combine", [kdt.CalendarSequence, kdt.CalendarUnion])
def test_errors_from_has_weekends_and_has_holidays(combine) -> None:  # type: ignore[no-untyped-def]
    # C++ used to declare both noexcept, so any error ended the process.
    class Broken(kdt.Calendar):
        def has_weekends(self) -> bool:
            raise KeyError("boom")

        def is_weekend(
            self, date: dt.date
        ) -> bool:  # what CalendarUnion.has_weekends() asks
            raise KeyError("boom")

        has_holidays = has_weekends

    class Unfinished(kdt.Calendar):
        pass

    for method in ("has_weekends", "has_holidays"):
        with pytest.raises(KeyError, match="boom"):
            getattr(combine([Broken()]), method)()
        with pytest.raises(RuntimeError, match="pure virtual"):
            getattr(combine([Unfinished()]), method)()


# ------------------------------------------------------------------ lifetimes, threads, exit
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


def test_objects_made_from_temporaries(register) -> None:  # type: ignore[no-untyped-def]
    register("TEMP", kdt.CalendarSingle(kdt.Weekend.SATURDAY_SUNDAY))
    convention = kdt.BusinessDayConvention.from_string("FOLLOWING,TEMP")
    kdt.CalendarRegistry.unregister_calendar("TEMP")
    gc.collect()
    assert convention.adjust(D(2026, 1, 3)) == D(2026, 1, 5)


def test_threads(register) -> None:  # type: ignore[no-untyped-def]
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
        "class C(kdt.Calendar): pass\nkdt.CalendarRegistry.register_calendar('PY', C())",
        "class C(kdt.Calendar): pass\nkeep = kdt.CalendarSequence([C()])",
    ],
)
def test_clean_exit(setup: str) -> None:
    proc = run_python(setup)
    assert (proc.returncode, proc.stderr) == (0, "")


# ------------------------------------------------------------------ known faults
# Each test says what should happen. When one is fixed its test starts to pass, which fails
# the suite (strict) until the marker is removed.
def known_fault(reason: str):  # type: ignore[no-untyped-def]
    return pytest.mark.xfail(reason=reason, strict=True)


@known_fault(
    "XsigmaBind's registry wrapper never forgets a registration (74 bytes each)"
)
def test_registry_does_not_grow() -> None:
    before = len(kdt._REGISTERED)
    for _ in range(10):
        kdt.CalendarRegistry.register_calendar("GROW", kdt.CalendarSingle())
        kdt.CalendarRegistry.unregister_calendar("GROW")
    assert len(kdt._REGISTERED) == before


@known_fault("the abstract classes can be instantiated")
def test_abstract_classes() -> None:
    with pytest.raises(TypeError):
        kdt.Calendar()


@known_fault("a None date counts as a business day")
def test_is_business_day_without_a_date() -> None:
    with pytest.raises(ValueError):
        kdt.CalendarSingle().is_business_day(None)


@known_fault("arguments checked with DATETIME_CHECK raise RuntimeError")
def test_bad_arguments_are_value_errors() -> None:
    with pytest.raises(ValueError):
        kdt.CalendarRegistry.from_string("NOT_REGISTERED")


@known_fault("a result after 9999 raises a TypeError about the return type")
def test_result_outside_the_range_of_date() -> None:
    with pytest.raises((OverflowError, ValueError)):
        kdt.CalendarSingle().add_business_days(D.max, 1)


@known_fault("the list is a copy, so append() changes nothing")
def test_append_to_reference_periods() -> None:
    context = kdt.DayCountContext()
    context.reference_periods.append((D(2026, 1, 1), D(2026, 7, 1)))
    assert context.reference_periods == [(D(2026, 1, 1), D(2026, 7, 1))]


@known_fault("no pickle support, so no multiprocessing, copy or Spark/Dask")
@pytest.mark.parametrize(
    "make",
    [
        lambda: kdt.CalendarSingle(),
        lambda: kdt.DayCountFraction(),
        lambda: kdt.DayCountContext(),
        lambda: kdt.BusinessDayConvention.from_string("EOM"),
    ],
)
def test_pickle(make) -> None:  # type: ignore[no-untyped-def]
    pickle.loads(pickle.dumps(make()))


@known_fault("equality is identity")
def test_equal_rules_are_equal() -> None:
    assert kdt.DayCountFraction() == kdt.DayCountFraction()


@known_fault("the default repr says nothing about the object")
def test_repr() -> None:
    assert "ACT_360" in repr(kdt.DayCountFraction(kdt.DayCountFractionType.ACT_360))
