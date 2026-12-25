# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Day counts that Strata has no results for, coupon schedules, and errors."""

from __future__ import annotations

import datetime as dt
import enum
import itertools
import random
from typing import Any

import pytest

from .conftest import (
    cpp_enum,
    day_count,
    DAY_COUNT_TEXT,
    day_count_text,
    input_rows,
    kdt,
)

#: day_count_fraction_enum is not bound: its names come from the C++ header.
T = enum.Enum(
    "T",
    cpp_enum("day_count_fraction/day_count_fraction_enum.h", "day_count_fraction_enum"),
)
D = dt.date
NOT_IN_STRATA = {"ACT_29", "ACT_3656", "B_1_2", "B_1_4", "ACT_ACT_ICMA", "INVALID"}


WEEKDAYS = kdt.Calendar.from_holidays(kdt.Weekend.SATURDAY_SUNDAY)
kdt.Calendar.register_calendar("DCF_WEEKDAYS", WEEKDAYS)


def rule(type_: Any) -> Any:
    return day_count(type_.name, "DCF_WEEKDAYS")


def random_periods(n: int = 300) -> list[tuple[dt.date, dt.date]]:
    rng = random.Random(29)
    starts = [D(1999, 1, 1) + dt.timedelta(rng.randrange(4000)) for _ in range(n)]
    return [(s, s + dt.timedelta(rng.randrange(1, 1200))) for s in starts]


def test_every_day_count_is_tested() -> None:
    strata = {r[0] for r in input_rows("day_counts.inc", "INPUT_DAY_COUNT")}
    assert strata | NOT_IN_STRATA == {t.name for t in T}


@pytest.mark.parametrize(
    "type_", [t for t in T if t.name != "INVALID"], ids=lambda t: t.name
)
def test_the_constructor_reads_the_text_of_every_day_count(type_: Any) -> None:
    """The binding constructor is from_string: the text gives the day count, and
    to_string gives the text back."""
    text = day_count_text(type_.name, "DCF_WEEKDAYS")
    r = kdt.DayCountFraction(text)
    assert r.to_string() == str(r) == text
    assert kdt.DayCountFraction.from_string(text) == r


def test_the_text_names_every_day_count() -> None:
    assert set(DAY_COUNT_TEXT) == {t.name for t in T} - {"INVALID"}


def test_fixed_ratios() -> None:
    for start, end in random_periods(50):
        for a, b in ((start, end), (end, start)):
            # Same rule as 1/1: the fixed ratio, negated for a reversed period.
            sign = 1.0 if a <= b else -1.0
            assert rule(T.B_1_2).fraction(a, b) == 0.5 * sign
            assert rule(T.B_1_4).fraction(a, b) == 0.25 * sign
            assert rule(T.ACT_3656).fraction(a, b) == pytest.approx(
                (b - a).days / 365.6
            )


def test_actual_29() -> None:
    """
    Over 366 when 29 February of the start year, else of the end year, is in the
    period.
    """

    def expected(start: dt.date, end: dt.date) -> float:
        leap = next(
            (
                y
                for y in (start.year, end.year)
                if y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)
            ),
            None,
        )
        in_period = leap is not None and start <= D(leap, 2, 29) <= end
        return (end - start).days / (366 if in_period else 365)

    for start, end in [
        *random_periods(),
        (D(2024, 2, 29), D(2024, 3, 1)),
        (D(2023, 2, 28), D(2024, 2, 29)),
    ]:
        assert rule(T.ACT_29).fraction(start, end) == pytest.approx(
            expected(start, end)
        ), (start, end)


@pytest.mark.parametrize(
    "type_",
    [
        t
        for t in T
        if t.name not in ("INVALID", "ACT_ACT_ICMA", "B_1_1", "B_1_2", "B_1_4")
    ],
    ids=lambda t: t.name,
)
def test_reversed_period_is_the_negative(type_: object) -> None:
    r = rule(type_)
    assert r.to_string() == day_count_text(type_.name, "DCF_WEEKDAYS")
    for start, end in random_periods(100):
        assert r.fraction(end, start) == -r.fraction(start, end)
        assert r.fraction(start, start) == 0.0


def coupons(*dates: dt.date, per_year: float) -> Any:
    context = kdt.DayCountContext()
    context.reference_periods = list(itertools.pairwise(dates))
    context.coupons_per_year = per_year
    return context


def test_icma() -> None:
    icma = day_count("ACT_ACT_ICMA")
    half_years = coupons(D(2025, 7, 15), D(2026, 1, 15), D(2026, 7, 15), per_year=2)
    assert icma.fraction(D(2026, 1, 15), D(2026, 7, 15), half_years) == 0.5
    assert icma.fraction(D(2025, 7, 15), D(2026, 7, 15), half_years) == 1.0
    # ISDA "EMU and market conventions" memorandum (1998), short first calculation
    # period.
    memo = coupons(D(1998, 7, 1), D(1999, 7, 1), D(2000, 7, 1), per_year=1)
    assert icma.fraction(D(1999, 2, 1), D(1999, 7, 1), memo) == 150 / 365
    assert icma.fraction(D(1999, 7, 1), D(2000, 7, 1), memo) == 1.0
    # Across a coupon date: each part over its own period.
    assert icma.fraction(D(2025, 12, 15), D(2026, 2, 15), half_years) == pytest.approx(
        31 / (184 * 2) + 31 / (181 * 2)
    )
    assert icma.fraction(D(2026, 7, 15), D(2026, 1, 15), half_years) == -0.5


def test_optional_fraction_context() -> None:
    start, end = D(2026, 1, 1), D(2026, 7, 1)
    act = day_count("ACT_360")
    assert act.fraction(start, end) == 181 / 360
    assert act.fraction(end, start) == -181 / 360
    icma = day_count("ACT_ACT_ICMA")
    assert icma.fraction(start, end, context=coupons(start, end, per_year=2)) == 0.5


def test_context_of_other_day_counts() -> None:
    start, end = D(2024, 1, 31), D(2024, 2, 29)
    context = kdt.DayCountContext()
    isda = day_count("B_30E_360_ISDA")
    assert isda.fraction(start, end, context) == isda.fraction(start, end) == 30 / 360
    context.maturity_date = end  # the last day of February stays as it is at maturity
    assert isda.fraction(start, end, context) == 29 / 360
    context = kdt.DayCountContext()
    context.coupons_per_year = 1
    context.coupon_end_date = D(2025, 1, 31)
    assert day_count("ACT_365L").fraction(start, end, context) == 29 / 366
    assert (context.maturity_date, context.coupon_end_date) == (None, D(2025, 1, 31))


def test_invalid_contexts() -> None:
    icma = day_count("ACT_ACT_ICMA")
    a, b, c = D(2026, 1, 1), D(2026, 7, 1), D(2027, 1, 1)
    with pytest.raises(ValueError, match="requires coupon schedule context"):
        icma.fraction(a, b)
    for context in (
        kdt.DayCountContext(),
        coupons(a, b, per_year=0),
        coupons(a, b, per_year=-2),
        coupons(a, b, per_year=float("nan")),
        coupons(b, c, per_year=2),
    ):
        with pytest.raises(ValueError):
            icma.fraction(a, b, context)
    gap = coupons(a, b, per_year=2)
    gap.reference_periods = [(a, D(2026, 3, 1)), (D(2026, 4, 1), b)]
    with pytest.raises(ValueError, match="contiguous"):
        icma.fraction(a, b, gap)


def test_invalid_rules() -> None:
    for text in ("INVALID", "NOPE", "act/360", ""):
        with pytest.raises(ValueError):
            kdt.DayCountFraction(text)
    with pytest.raises(ValueError, match="calendar must be provided"):
        kdt.DayCountFraction("BUS/252")
    with pytest.raises(ValueError, match="Only BUS/252 takes a calendar"):
        kdt.DayCountFraction("ACT/360,DCF_WEEKDAYS")
    with pytest.raises(ValueError):
        kdt.DayCountFraction("BUS/252,DCF_NOT_REGISTERED")


def test_only_the_text_constructs() -> None:
    """The constructor from a day_count_fraction_enum is not bound, nor is the enum:
    from_string replaces them."""
    with pytest.raises(TypeError):
        kdt.DayCountFraction()
    with pytest.raises(TypeError):
        kdt.DayCountFraction(T.ACT_360.value)
    assert not hasattr(kdt, "DayCountFractionType")
    assert not hasattr(kdt.DayCountFraction, "type")
