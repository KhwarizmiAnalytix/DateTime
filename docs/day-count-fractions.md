# Day-count fractions

Day-count fractions calculate the year fraction for a period using
`datetime::day_count_fraction`. Every enum and every supported string form is
listed below.

## Construction

```cpp
#include "day_count_fraction/day_count_fraction.h"

namespace dt = datetime;

dt::day_count_fraction act360(
    dt::day_count_fraction_enum::ACT_360);

dt::day_count_fraction business252(
    dt::day_count_fraction_enum::BUS_252, calendar);

double year_fraction =
    act360.fraction(dt::date(2024, 1, 31), dt::date(2024, 7, 31));
```

The constructor requires a calendar for `BUS_252`.

Two day counts are equal when the convention is the same and, for `BUS_252`, the calendar
is. `calendar_single`, `calendar_sequence` and `calendar_union` compare by content (weekend
rule and holidays, member by member and in order), so a copy of a calendar, such as an
unpickled one, gives an equal day count with the same `hash()`. A calendar written in a
script (a subclass of `calendar`) compares by identity, because its behaviour cannot be read.

`fraction(start, end)` is antisymmetric for the implemented conventions:
reversed dates generally produce the negative of the forward result. Equal
dates produce zero except for the fixed-ratio conventions `B_1_1`, `B_1_2` and
`B_1_4`, which return their ratio (`1`, `1/2`, `1/4`), and `B_30G_360`, whose
day-31 roll can make an equal date on the 31st return `1/360`.

In Python and Java, use `fraction(start, end)` or pass a `DayCountContext`
as the third argument. Excel exposes the same overloads as `DT.YEARFRAC`,
which accepts a blank context.
For ACT/ACT ICMA, supply a context with a positive coupon
frequency and nominal reference periods covering the accrual.

## Enum rules

| Enum | Canonical/accepted name | Rule |
| --- | --- | --- |
| `ACT_360` | `ACT/360` | Actual signed calendar days divided by 360. |
| `ACT_365` | `ACT/365.FIXED` | Actual signed calendar days divided by 365. Leap-day periods can produce a value greater than 1. |
| `ACT_ACT` | `ACT/ACT.ISDA` | Split the period at 1 January. Divide each stub or whole year by the actual length of that year, 365 or 366. Reversed periods negate the forward result. |
| `ACT_ACT_AFB` | `ACT/ACT.AFB` | Count whole years backwards from the original end date, preserving February 29 through intervening non-leap target years. The remaining stub is [start, end) and is divided by 366 when February 29 occurs in that stub, otherwise 365. Reversed periods negate the forward result. |
| `ACT_ACT_YEAR` | `Act/Act Year` | Strata Act/Act Year: count whole years forward while end is strictly after one year from the current anniversary. Each anniversary is calculated from the original start, clamping February 29 to February 28 in non-leap years. Divide remaining actual days by the days from that anniversary to one year later. Reversed periods negate the forward result; equal dates return zero. No FpML or GS Quant code is assigned. |
| `ACT_29` | `Actual29` | Actual signed days divided by 365, or by 366 if February 29 lies in `[start, end]` for the selected leap year (the start year when leap, otherwise the end year). |
| `ACT_365_A` | `ACT/365A` | Actual signed days adjusted by 365/denominator. The denominator is 366 if a February 29 falls in `(start, end]`; otherwise 365. |
| `ACT_365L` | `ACT/365L` | Actual signed days adjusted by 365/denominator. The denominator is 366 if the end date's year is leap, otherwise 365. For reversed periods, the later date of the pair is used as the end-year date. |
| `NL_365` | `NL/365` | Actual signed calendar days excluding February 29 in `(start, end]`, divided by 365. Reversed periods negate the exclusion/sign. |
| `NL_360` | `NL/360` | Actual signed calendar days excluding February 29 in `(start, end]`, divided by 360. |
| `ACT_364` | `ACT/364` | Actual signed calendar days divided by 364. |
| `ACT_3656` | `ACT/365.6` | Actual signed calendar days divided by 365.6. |
| `ACT_365_25` | `ACT/365.25` | Actual signed calendar days divided by 365.25. |
| `ACT_1230D` | `ACT/1230D` | Actual signed calendar days divided by 360. |
| `FIXED_360` | `Fixed360` | Actual signed calendar days divided by 360. |
| `BUS_252` | `BUS/252` | Count business days in the half-open interval `[start, end)` using the supplied calendar, divided by 252. Reversed periods negate the business-day count. |
| `B_30_360` | `30/360` | 30/360 Bond Basis / ISDA US formula, with no February end-of-month rule. |
| `B_30_360_1` | `30/360 US` | 30/360 US Municipal formula. It uses the US denominator and endpoint formula. |
| `B_30U_360` | `30U/360 EOM` | 30U/360 with February end-of-month adjustment. The endpoint's February 29 or final February day is changed according to the US formula's February EOM rule. |
| `B_30U_360_NOEOM` | `30U/360` | 30U/360 without February end-of-month adjustment. This implementation is identical to Bond Basis `B_30_360`. |
| `B_30E_360` | `30E/360` | 30E/360 Eurobond Basis. Both day 31 endpoints become 30. |
| `ISMA` | `ISMA30E/360` | Legacy ISMA basis: 30E/360 Eurobond in the two-date API. `ACT/ACT.ICMA` no longer selects this value. |
| `ACT_ACT_ICMA` | `ACT/ACT.ICMA` | Schedule-dependent ICMA actual/actual. Requires a `day_count_context` with a positive coupon frequency and contiguous nominal periods covering the accrual. The two-date `fraction(start, end)` throws `std::invalid_argument`. |
| `B_30E_360_ISDA` | `30E/360.ISDA` | 30E/360 ISDA. Treat the last day of February as 30 for both endpoints, and treat day 31 as 30. |
| `B_30G_360` | `30E+/360` | 30E+/360. Day 31 at the start becomes 30. Day 31 at the end becomes day 1 of the next month. February endpoints remain unchanged. Equal dates on the 31st therefore return `1/360`, as in the Strata reference, in both `fraction()` overloads. |
| `B_1_1` | `1/1` | Forward or equal dates return `1.0`; reversed dates return `-1.0`, in both overloads. |
| `B_1_2` | `1/2` | Same rule as `1/1`: forward or equal dates return `0.5`; reversed dates return `-0.5`, in both overloads. |
| `B_1_4` | `1/4` | Same rule as `1/1`: forward or equal dates return `0.25`; reversed dates return `-0.25`, in both overloads. |
| `INVALID` | None | Invalid sentinel; constructing or converting it is rejected. |

## 30/360 endpoint rules

For all 30/360 variants, the implementation first handles reversed periods by
negating the forward result. It then calculates:

```text
360 * (Y2 - Y1) + 30 * (M2 - M1) + D2 - D1
```

after applying the endpoint adjustments below.

In the 2006 ISDA Definitions, `30/360` is section 4.16(f), `30E/360` is 4.16(g)
and `30E/360 (ISDA)` is 4.16(h). ISDA defines neither `30U/360 EOM` nor `30E+/360`.
`TestIsdaFpmlReferences.cpp` checks the three against ISDA's own examples.

### US / Bond Basis

Used by `B_30_360`, `B_30_360_1`, and `B_30U_360_NOEOM`:

- If the start day is 31, set it to 30.
- If the end day is 31 and the start day became 30, set the end day to 30.
- No special February rule is used in the no-EOM variants.

### US with February end-of-month

Used by `B_30U_360`:

- If the start date is the final day of February, set its day to 30.
- If the start date was adjusted and the end date is also the final day of
  February, set the end day to 30.
- Then apply the US rule for day 31.

### European / Eurobond

Used by `B_30E_360` and `ISMA`:

- Set a start day or end day of 31 to 30.
- No special February endpoint rule.

### European plus

Used by `B_30G_360`:

- Set a start day of 31 to 30.
- Set an end day of 31 to 1 and advance the end month by one.
- February endpoints are not otherwise adjusted.

### European ISDA

Used by `B_30E_360_ISDA`:

- Set an end or start day of 31 to 30.
- Set the start day to 30 if it is the final day of February.
- Set the end day to 30 if it is the final day of February, unless it is the
  maturity date. The two-date call has no maturity date; schedules pass it in a
  `day_count_context`.

## ACT/ACT rules

### ACT/ACT ISDA

The period is divided at each January 1:

```text
year fraction =
  actual days in first stub / days in its year
  + number of whole intervening calendar years
  + actual days in final stub / days in its year
```

The result uses actual year length 365 or 366. This is distinct from ACT/ACT
ICMA, which needs coupon dates and frequencies.

### ACT/ACT AFB

The implementation:

1. Calculates the difference in calendar years from start to end.
2. Anchors those whole years to the original end date.
3. Moves backward to the largest whole-year count that leaves the start not
   after the anchored date.
4. Divides the remaining stub by 366 when February 29 occurs in
   `[start, stub_end)`, otherwise 365.

Reversed periods are the negated forward fraction.

### ACT/ACT ICMA

`ACT_ACT_ICMA` needs `fraction(start, end, context)`. The context supplies
`coupons_per_year_` and ordered, contiguous `reference_periods_` that cover
the accrual. For each overlapping nominal period the contribution is the
covered actual days divided by that period's length times the coupon
frequency. Schedules build this context from the coupon grid. A two-date
call without context throws.

## Strict FpML conversion

`fpml/conventions.h` (target `DateTime::Fpml`) converts between FpML
day-count-fraction codes and `day_count_fraction_enum`, in both directions,
accepting exact codes only.

| FpML code | Enum |
| --- | --- |
| `1/1` | `B_1_1` |
| `30/360` | `B_30_360` |
| `30E/360` | `B_30E_360` (`ISMA` also writes `30E/360`) |
| `30E/360.ISDA` | `B_30E_360_ISDA` |
| `ACT/360` | `ACT_360` |
| `ACT/365.FIXED` | `ACT_365` |
| `ACT/365L` | `ACT_365L` |
| `ACT/ACT.AFB` | `ACT_ACT_AFB` |
| `ACT/ACT.ICMA` | `ACT_ACT_ICMA` (`ACT/ACT.ISMA` is read as the same) |
| `ACT/ACT.ISDA` | `ACT_ACT` |
| `BUS/252` | `BUS_252` |

`to_fpml` throws for every other enum value. `30E+/360` and `ACT/365A` are
accepted by the lenient parser below but are not FpML codes.

## String parsing

`day_count_fraction::from_string("ACT/360")` builds a day count from its name;
`BUS/252` names its calendar after a comma, as a `calendar_registry` expression:
`"BUS/252,BRBD"` or `"BUS/252,BRBD+USNY"`. No other day count takes a calendar.
`to_string()` gives the same text back. `datetime::from_string` returns the enum
value alone. Both accept FpML canonical names and the
aliases in the table below.

### FpML canonical names

| String | Enum |
| --- | --- |
| `ACT/360` | `ACT_360` |
| `ACT/365.FIXED` | `ACT_365` |
| `ACT/ACT.ISDA` | `ACT_ACT` |
| `ACT/ACT.AFB` | `ACT_ACT_AFB` |
| `ACT/ACT.ICMA` | `ACT_ACT_ICMA` |
| `ACT/ACT.ISMA` | `ACT_ACT_ICMA` |
| `30/360` | `B_30_360` |
| `30E/360` | `B_30E_360` |
| `30E/360.ISDA` | `B_30E_360_ISDA` |
| `30E+/360` | `B_30G_360` |
| `BUS/252` | `BUS_252` |
| `ACT/365A` | `ACT_365_A` |
| `ACT/365L` | `ACT_365L` |
| `1/1` | `B_1_1` |

### GS Quant and camel-case aliases

| String | Enum |
| --- | --- |
| `Actual360`, `Act360` | `ACT_360` |
| `Actual365Fixed`, `Act365f` | `ACT_365` |
| `ActualActual`, `ActualActualISDA`, `ActActISDA` | `ACT_ACT` |
| `ActualActualAFB` | `ACT_ACT_AFB` |
| `ActualActualICMA`, `ActActICMA` | `ACT_ACT_ICMA` |
| `Thirty360` | `B_30_360` |
| `ThirtyE360` | `B_30E_360` |
| `ThirtyE360ISDA` | `B_30E_360_ISDA` |
| `ThirtyEPlus360` | `B_30G_360` |
| `ThirtyU360` | `B_30U_360` |
| `Business252` | `BUS_252` |

### Strata and common aliases

| String | Enum |
| --- | --- |
| `ACT/365F`, `ACT/365`, `ACT/365 (Fixed)`, `Act/365F`, `Act/365 Fixed` | `ACT_365` |
| `ACT/ACT ISDA`, `ACT/ACT`, `Act/Act ISDA`, `Act/Act` | `ACT_ACT` |
| `ACT/ACT ICMA` | `ACT_ACT_ICMA` |
| `ACT/ACT AFB` | `ACT_ACT_AFB` |
| `Act/Act Year` | `ACT_ACT_YEAR` |
| `30/360 ISDA`, `30/360` | `B_30_360` |
| `30E/360 ISDA` | `B_30E_360_ISDA` |
| `30/360 US` | `B_30_360_1` |
| `30U/360` | `B_30U_360_NOEOM` |
| `30U/360 EOM` | `B_30U_360` |
| `NL/365` | `NL_365` |
| `NL/360` | `NL_360` |
| `ACT/364` | `ACT_364` |
| `ACT/365.25` | `ACT_365_25` |
| `ACT/365A` | `ACT_365_A` |
| `ACT/365L` | `ACT_365L` |
| `1/2` | `B_1_2` |
| `1/4` | `B_1_4` |
| `Act/360` | `ACT_360` |

### Project-specific names

| String | Enum |
| --- | --- |
| `Fixed360` | `FIXED_360` |
| `Actual29` | `ACT_29` |
| `ACT/365.6`, `Actual3656` | `ACT_3656` |
| `ACT/1230D` | `ACT_1230D` |
| `ISMA30E/360` | `ISMA` |

String parsing is case-sensitive. Unknown strings and `INVALID` throw
`std::invalid_argument`. `to_string(enum)` returns the canonical or stable
custom name and throws for `INVALID` or an unknown enum value.

## Errors

Input the caller supplied is rejected with `std::invalid_argument` (Python
`ValueError`): invalid dates, an invalid or unsupported convention, a missing
calendar for `BUS_252`, `ACT/ACT.ICMA` without a coupon context, and a
malformed `day_count_context`. `std::runtime_error` is reserved for internal
faults such as an enum value that no switch handles.
