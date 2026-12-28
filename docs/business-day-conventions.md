# Business-day conventions

Business-day conventions convert a date according to financial-market
calendar rules. They are represented by
`datetime::business_day_convention_enum` and can also be selected by
`datetime::business_day_convention::from_string`.

## Calendars

Conventions that inspect or shift across business days require a
`datetime::calendar`. Create and register named calendars so string factory
names can resolve them:

```cpp
namespace dt = datetime;

const auto calendar = dt::util::make_ptr_const<dt::calendar_single>(
    dt::calendar_single(dt::weekend_enum::SATURDAY_SUNDAY));
dt::calendar_registry::register_calendar("GBLO", calendar);
```

One calendar name selects one calendar. A `+`-separated list creates a
combined calendar, where a date is a business day only when it is a business
day in every calendar in the list:

```cpp
auto gblo_usny =
    dt::business_day_convention::from_string("MODFOLLOWING,GBLO+USNY");
```

A `~`-separated list creates a union instead, where a date is a business day
when it is a business day in any calendar (Strata's `GBLO~USNY`). `+` binds
tighter than `~`, so `GBLO+USNY~JPTO` is the union of `GBLO+USNY` and `JPTO`:

```cpp
auto gblo_or_usny =
    dt::business_day_convention::from_string("FOLLOWING,GBLO~USNY");
```

The convention factory enforces that calendar-requiring conventions have a
calendar and that calendar-free conventions do not receive one.

## Convention rules

| Convention | Calendar required | Rule |
| --- | --- | --- |
| `UNADJUSTED` | No | Return the date unchanged. |
| `FOLLOWING` | Yes | Move to the next business day on or after the date. A date that is already a business day is unchanged. |
| `PRECEDING` | Yes | Move to the previous business day on or before the date. A date that is already a business day is unchanged. |
| `MODIFIED_FOLLOWING` | Yes | Apply `FOLLOWING`; if the result is in a different month, apply `PRECEDING` to the original date instead. |
| `MODIFIED_FOLLOWING_BI_MONTHLY` | Yes | Apply `FOLLOWING`; if the result crosses month end or moves an original day 1-15 past day 15, apply `PRECEDING` once to the original date. The fallback may cross a boundary. Business days stay unchanged. Strata `ModifiedFollowingBiMonthly`; no FpML equivalent. |
| `MODIFIED_PRECEDING` | Yes | Apply `PRECEDING`; if the result is in a different month, apply `FOLLOWING` to the original date instead. |
| `NEAREST_FOLLOWING` | Yes | Strata-style nearest rule: business days are unchanged; Sunday or Monday moves following, and other weekdays move preceding. The selected business day is not necessarily the geometrically nearest date. |
| `NEAREST_PRECEDING` | Yes | Leave an existing business day unchanged. Otherwise calculate both adjacent business days and choose the preceding date if the two distances are equal or the preceding date is closer; otherwise choose the following date. |
| `EOM` | Optional | Return the final calendar day of the month (`LAST_DAY`). With a calendar, return the last business day on or before that date (`LAST_BUSINESS_DAY`). |
| `FIRST_DAY` | No | Return the first calendar day of the date's month. |
| `FIRST_BUSINESS_DAY` | Yes | Return the first business day on or after the first calendar day of the date's month. |
| `IMM` | No | Return the third Wednesday of the date's month. |
| `IMMCAD` | Registered calendars | Shift back two London (`GBLO`) business days from the third Wednesday, then return the preceding-or-same date in the Toronto/Montreal combined calendar (`CATO+CAMO`). |
| `IMMCDS` | No | Return the 20th of March, June, September or December on or after the date's calendar day, keeping its time of day. |
| `IMMAUD` | Registered calendars | Return the Sydney (`AUSY`) business day strictly before the second Friday of the date's month. |
| `IMMNZD` | No | Return the first Wednesday strictly after the 9th of the date's month. When the 9th is a Wednesday, return the 16th. |
| `FRN` | Yes | Adjust like `MODIFIED_FOLLOWING`. `roll()`, `next()` and `previous()` with a month or year tenor keep a last-business-day date on the last business day of each later month (ISDA 2000 §4.11). The bare string `FRN,<CALENDAR>` produces it. |
| `SFE` | No | Return the second Friday of the date's month. |
| `TBILL` | Yes (USNY) | Return the Monday of the date's ISO week, or the Tuesday when that Monday is a holiday. |
| `INVALID` | No | Invalid sentinel value; it cannot be constructed or adjusted. |

For `IMMAUD` and `IMMCAD`, `holidays_` holds the currency calendar supplied to
the constructor. When omitted, it defaults to registered `AUSY` for `IMMAUD`
or combined `CATO` and `CAMO` for `IMMCAD`. Only `IMMCAD` needs the additional
`imm_shift_calendar_`, resolved from `GBLO` for its two-business-day shift.
Registered calendars are captured at construction. Unregistered business
centres fall back to a Saturday/Sunday weekend calendar. Bare factory strings
continue using these defaults.

## From Python, Java, C# and Excel

The bindings expose one convention class, `BusinessDayConvention`, made from the text above.
Its constructor reads the text of `from_string`, and the class has `adjust`, `roll` and
`to_string`. The enum `business_day_convention_enum`, the class that applies one of its values
(`business_day_convention_from_convention`) and `next`, `previous` and `advance` stay in C++.

| | Made by | Adjust and roll |
| --- | --- | --- |
| Python | `BusinessDayConvention("FOLLOWING,GBLO")` | `adjust(day)`, `roll(day, "3M")` |
| Java | `new BusinessDayConvention("FOLLOWING,GBLO")` | `adjust`, `roll` |
| C# | `new BusinessDayConvention("FOLLOWING,GBLO")` | `Adjust`, `Roll` |
| Excel | `DT.BUSINESS_DAY_CONVENTION.NEW("FOLLOWING,GBLO")`, or the text itself in any cell | `DT.BUSINESS_DAY_CONVENTION.ADJUST`, `.ROLL`, `.ROLL_MARKET_TENOR` |

[IMM offsets](tenors.md#imm-month-offsets) require an explicit IMM convention.
For example, `BusinessDayConvention("IMM").roll(day, MarketTenor("1IM"))`
returns the third Wednesday of the next month. Passing the same offset to
`FOLLOWING,GBLO` raises an error.

Text names a calendar, so a convention that needs one finds it in the calendar registry.
`Calendar.from_holidays(weekend, holidays)` makes a calendar and `Calendar.register_calendar(name,
calendar)` registers it; a script's own `Calendar` subclass can be registered too. Several
names combine with `+` (a day must be open in every calendar) or `~` (open in any):
`"MODFOLLOWING,GBLO+USNY"`. The convention keeps its calendar after the name is unregistered.
In Excel the text stands for the convention wherever one is expected:
`=DT.BUSINESS_DAY_CONVENTION.ADJUST("FOLLOWING,GBLO", A1)`.

```python
from datetime import date
from khwarizmi.datetime import BusinessDayConvention, Calendar, Weekend

Calendar.register_calendar("WEEK", Calendar.from_holidays(Weekend.SATURDAY_SUNDAY))
BusinessDayConvention("SFE").adjust(date(2026, 5, 22))        # second Friday: 2026-05-08
BusinessDayConvention("TBILL,WEEK").adjust(date(2026, 5, 22))  # Monday of that week: 2026-05-18
Calendar.unregister_calendar("WEEK")
```

Each convention is checked against a separate date calculation, on every day of two years with
nine holidays, in `Testing/Python/test_business_day_convention.py`,
`Testing/Java/BusinessDayConventionJavaCheck.java`,
`Testing/CSharp/BusinessDayConventionCSharpCheck.cs` and
`Testing/Excel/check_bdc_excel.py`.

## Strict FpML conversion

`fpml/conventions.h` (target `DateTime::Fpml`) converts between FpML 5.13
`BusinessDayConventionEnum` codes and `business_day_convention_enum`, in both
directions, accepting exact codes only. The FpML document reader uses it.

| FpML code | Enum |
| --- | --- |
| `NONE` | `UNADJUSTED` |
| `FOLLOWING` | `FOLLOWING` |
| `PRECEDING` | `PRECEDING` |
| `MODFOLLOWING` | `MODIFIED_FOLLOWING` |
| `MODPRECEDING` | `MODIFIED_PRECEDING` |
| `NEAREST` | `NEAREST_FOLLOWING` |
| `FRN` | `FRN` |

`business_day_convention_from_fpml("NotApplicable")` throws, because that code
means the adjustment is defined elsewhere. `to_fpml` throws for every other
enum value. Roll conventions such as `IMM` are FpML `RollConventionEnum` codes,
not business day conventions.

A whole FpML `BusinessDayAdjustments` section (`<dateAdjustments>`,
`<calculationPeriodDatesAdjustments>`, `<paymentDatesAdjustments>`, …) converts
in two steps:

```cpp
auto section = datetime::fpml::read_business_day_adjustments(xml);   // convention + centers
auto bdc     = datetime::fpml::to_business_day_convention(section, calendars);
```

`calendars` maps each business center code (`GBLO`, `USNY`, …) to its holiday
calendar. Several centers combine as a `calendar_sequence`, so a date is a
business day only when it is one in every center. `NONE` needs no centers; any
other convention needs at least one. A `<businessCentersReference>` read from a
standalone section is kept in `business_centers_reference_`. Copy the referenced
codes into `business_centers_` before converting. The document reader resolves
references itself and uses the same conversion.

Every FpML field that carries an adjustment is one of three section types.
Each has a reader for standalone XML and a conversion:

| FpML type | Fields (examples) | Read | Convert |
| --- | --- | --- | --- |
| `BusinessDayAdjustments` | `dateAdjustments`, `calculationPeriodDatesAdjustments`, `paymentDatesAdjustments`, `resetDatesAdjustments`, `relativeDateAdjustments` | `read_business_day_adjustments` | `to_business_day_convention` |
| `Offset`, `DateOffset`, `RelativeDateOffset`, `AdjustedRelativeDateOffset`, `FxFixingDate` | `fixingDates`, `initialFixingDate`, `paymentDaysOffset`, `varyingNotionalFixingDates` | `read_date_offset` | `to_business_day_convention` |
| `AdjustableDate` | `effectiveDate`, `terminationDate`, `firstPeriodStartDate` | `read_adjustable_date` | `to_business_day_convention`, `to_adjusted_date` |

An offset converts to one convention that applies three steps in order: the
shift, then `businessDayConvention` on its business centers, then
`relativeDateAdjustments`. Business-day shifts count on the business centers.
FpML requires them to have `businessDayConvention` `NONE` (shared-4). `dayType`
must be present exactly for a nonzero `D` offset (shared-15). A plain `Offset`
such as `paymentDaysOffset` has no centers of its own. The document reader counts
it on the centers of the sibling `paymentDatesAdjustments`. `periodSkip` and
`scheduleBounds` (`RelativeDates`) are rejected: they choose which dates apply,
which a business day convention cannot express. `AdjustableDates`, which holds
several unadjusted dates, is not read.

## FpML and project string names

The lenient factory below differs from the strict conversion: it folds case,
reads `NOTAPPLICABLE` as `UNADJUSTED`.
Names are case-insensitive for bare factory strings.

| String | Result |
| --- | --- |
| `NONE`, `NOTAPPLICABLE` | `UNADJUSTED` |
| `UNADJUSTED` | `UNADJUSTED` |
| `FOLLOWING` | `FOLLOWING` |
| `PRECEDING` | `PRECEDING` |
| `MODFOLLOWING`, `MODIFIED_FOLLOWING` | `MODIFIED_FOLLOWING` |
| `FRN` | `FRN` (calendar required) |
| `SFE` | `SFE` (no calendar) |
| `TBILL` | `TBILL` (calendar required, normally `USNY`) |
| `MODIFIED_FOLLOWING_BI_MONTHLY`, `ModifiedFollowingBiMonthly` | `MODIFIED_FOLLOWING_BI_MONTHLY` (internal/Strata name, no FpML code) |
| `MODPRECEDING`, `MODIFIED_PRECEDING` | `MODIFIED_PRECEDING` |
| `NEAREST`, `NEAREST_FOLLOWING` | `NEAREST_FOLLOWING` |
| `NEAREST_PRECEDING` | `NEAREST_PRECEDING` |
| `EOM` | Last calendar day of the month (`LAST_DAY`) |
| `EOM,CAL` | Last business day of the month on the named calendar (`LAST_BUSINESS_DAY`) |
| `1` … `30` | Same as `(1)` … `(30)`. Use `EOM` for month-end; `31` is rejected. |
| `MON` … `SUN` | Same or next weekday, as `(NEXT_MON)` … `(NEXT_SUN)` |
| `FIRST_DAY` | `FIRST_DAY` |
| `FIRST_BUSINESS_DAY` | `FIRST_BUSINESS_DAY` |
| `IMM`, `IMMCDS`, `IMMCAD`, `IMMAUD`, `IMMNZD` | Matching IMM enum |

Calendar-adjusting names require a registered calendar:

```cpp
auto following = dt::business_day_convention::from_string("FOLLOWING,GBLO");
auto modified  = dt::business_day_convention::from_string(
    "MODFOLLOWING,GBLO+USNY");
```

Calendar names are case-sensitive. The convention names before the first comma
are case-insensitive. `NONE`, `FIRST_DAY`, parenthesized rolls
and IMM rules reject a calendar suffix.

### End of month

The calendar in `EOM` is optional. For any date in August 2026, `EOM`
returns Monday, August 31. If the registered calendar `CAL` treats that
Monday as a holiday and closes on weekends, `EOM,CAL` returns Friday,
August 28. When the final calendar day is open, both forms return it.

Use a registered name or a combined expression such as `EOM,GBLO+USNY`.
Omit the comma when no calendar applies. An empty suffix (`EOM,`) or an
unknown calendar is an error. The suffix belongs to DateTime's string
syntax. FpML XML keeps `rollConvention` and business centers separate.

With a Saturday/Sunday calendar, `MODIFIED_FOLLOWING_BI_MONTHLY` adjusts
2026-11-14 to 2026-11-13, because Following would cross the 15th. Ordinary
`MODIFIED_FOLLOWING` returns 2026-11-16. Both conventions adjust 2026-10-31 to
2026-10-30. FpML `MODFOLLOWING` continues to select ordinary ModifiedFollowing.

## Roll-by-month-day rules

Parenthesized strings roll to a day or weekday in the base date's month.
Month-day values are clamped to the month length.

| Factory string | Rule |
| --- | --- |
| `(d)` | Replace the day with `d`, clamped to the month's final valid day. |
| `(d,true)` or `(d,1)` | As `(d)`, but February 29 clamps to February 28 in leap years. |
| `(d,false)` or `(d,0)` | As `(d)`, preserving February 29 in a leap year. |
| `(n,WD)` | Return the nth occurrence of weekday `WD` in the month. `n` is 1 through 5, and the nth occurrence must exist. |

Weekday names accept full names or three-letter abbreviations, for example
`MONDAY`/`MON`, `FRIDAY`/`FRI`, and `SATURDAY`/`SAT`.

## Roll-by-weekday rules

| Factory string | Mode | Rule |
| --- | --- | --- |
| `(WD)` | Same ISO week | Return the target weekday in the same ISO week as the base date. |
| `(PREVIOUS_WD)` | Previous | Return the target weekday on or before the base date. |
| `(NEXT_WD)` | Next | Return the target weekday on or after the base date. |
| `(LAST_WD)` | Last in month | Return the last target weekday in the base date's month. |
| `(WD>=d)` | On or after anchor | Starting at day `d` of the base date's month, clamp `d` to the month length, then return the first target weekday on or after it. |
| `(WD>d)` | Strictly after anchor | As `(WD>=d)`, but the weekday must fall strictly after day `d`. |
| `(WD<=d)` | On or before anchor | Starting at day `d` of the base date's month, clamp `d` to the month length, then return the last target weekday on or before it. |
| `(WD<d)` | Strictly before anchor | As `(WD<=d)`, but the weekday must fall strictly before day `d`. |

Examples:

```cpp
dt::business_day_convention::from_string("(15)");
dt::business_day_convention::from_string("(29,true)");
dt::business_day_convention::from_string("(3,FRIDAY)");
dt::business_day_convention::from_string("(LAST_FRIDAY)");
dt::business_day_convention::from_string("(NEXT_FRIDAY)");
dt::business_day_convention::from_string("(MONDAY>=15)");
dt::business_day_convention::from_string("(MONDAY>15)");
dt::business_day_convention::from_string("(FRIDAY<=15)");
dt::business_day_convention::from_string("(FRIDAY<15)");
```

## Business-day shift

Use `NB,CALENDAR` to shift strictly by a fixed number of business days:

```cpp
auto add_two = dt::business_day_convention::from_string("2B,USNY");
auto subtract_two =
    dt::business_day_convention::from_string("-2B,GBLO+USNY");
```

Positive values move forward, negative values move backward, and `0B` returns
the original date. For a nonzero shift, the original date is not counted:
the result is the next or previous business day, repeated `N` times.

## Sequences

Separate conventions with `&` to apply them in order. Every result becomes
the input to the next convention:

```cpp
auto sequence =
    dt::business_day_convention::from_string("(15) & (LAST_FRIDAY)");
```

`roll` on a sequence lets the first convention roll the start date for a week,
month or year tenor, then adjusts the result with each later convention. A
start-dependent first convention keeps its behavior, so `FRN,GBLO&NONE` rolls
like `FRN,GBLO`. A business-day tenor shifts on the one calendar that the
sequence names, with no further adjustment. It throws when no convention has a
calendar or when the conventions name different calendars.

## Tenor rolling

`business_day_convention::roll(date, tenor)` selects the operation by count and unit.
The [roll coverage review](business-day-convention-roll-review.md) covers both
overloads, month-end maturity examples, sequence behavior and known edge cases.

| Tenor | Result |
| --- | --- |
| Zero tenor | Apply `adjust` to the original date. |
| Calendar-day tenor | Add the tenor directly and do not apply a business-day convention. |
| Business-day tenor | Use the convention's calendar to add or subtract business days; the convention `adjust` is not applied. |
| Week, month or year tenor | Add the tenor first, then apply `adjust`. For nonzero months and years, `FRN` also preserves a last-business-day start. |

An invalid or unparsed tenor throws. After that check, a missing date is
returned unchanged by every tenor and by `adjust`. An explicit IMM offset such
as `1IM` still rejects a missing reference.

The supported years are −32767 through 32767. Every build throws
`std::invalid_argument` when a D or W tenor, or a business-day shift of more
than a week, would leave that range, so a large count cannot overflow. Debug
builds also check the start and result of every adjustment and short
business-day shift. Release builds skip those checks for speed, so an input
within days of a limit can give a result outside the range.

## C++ usage

```cpp
const auto convention =
    dt::business_day_convention::from_string("MODFOLLOWING,GBLO");

dt::date adjusted = convention->adjust(dt::date(2024, 8, 31));
```
