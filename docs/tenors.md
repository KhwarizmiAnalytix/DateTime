# Tenors and supported market labels

Use [`datetime::tenor`](../include/tenor/tenor.h) for a duration such as
`3M`. Use [`datetime::market_tenor`](../include/tenor/market_tenor.h) for
a field that can contain any of the six kinds below. Parsing a label does
not read the clock, load holidays or select a settlement convention.

| Kind from `kind()` | C++ value type | Accepted examples | How to use it |
| --- | --- | --- | --- |
| `DURATION` | `tenor` | `1D`, `-2B`, `2W`, `3M`, `5Y` | Add a calendar duration or roll with a convention |
| `SETTLEMENT` | `settlement_tenor` | `ON`, `TN`, `SN`, `SPOT` | Supply trade date, joint calendar and spot lag |
| `IMM` | `imm_tenor` | `0IM`, `+1IM`, `-2IM` | Roll from a reference date with an explicit IMM convention |
| `FUTURE` | `futures_contract` | `H27`, `MAR27`, `DEC27`, `Z27` | Read `year()` and `month()` |
| `NAMED_MONTH` | `named_month` | `BOCT`, `EOCT` | Supply the year with `month_boundary(2027)` |
| `POLICY_MEETING` | `policy_meeting` | `1ECB`, `-1ECB`, `3CB[2]` | Supply a reference date, bank ID and decision calendar |

**October examples.** `OCT` is invalid. `OCT27` identifies the October 2027
futures contract month and formats as `V27`. `BOCT27` and `EOCT27` select
1 and 31 October 2027. `27M` is a duration of 27 months.

For fixed labels, `date::from_string("BOCT27")` calls `date::start_fwd("BOCT27")`.
Both use 2000–2099 and leave weekends and holidays unchanged. For example,
`date::start_fwd("EOCT27")` returns Sunday 31 October 2027.

## Input and output rules

- Supply one complete token without spaces. Letters are case-insensitive.
  A count is a decimal integer in the C++ `int` range with an optional
  leading `+` or `-`. A two-digit year always means 2000–2099.
- `to_string()` emits lowercase duration units and uppercase market labels.
  It removes leading plus signs, redundant count zeros and settlement slashes.
  For example, `+003M` becomes `3m`, `-0im` becomes `0IM`, and `o/n` becomes `ON`.
- In C++, `as_duration()` returns an optional duration. `get<T>()` returns
  a copy of the requested alternative. A mismatched type or an invalid
  label raises `std::invalid_argument`. Call `kind()` before selecting an operation.
- Equal aliases share a C++ hash. Keep the source text separately if an
  export must reproduce the original spelling.

## Durations

Both parsers accept the following units. Use numeric intervals for payment
frequencies, for example `3M` for quarterly and `6M` for semiannual.

| Suffix | Meaning | Date arithmetic |
| --- | --- | --- |
| `D` | Calendar days | Add the signed day count |
| `B` | Business days | Use a holiday calendar such as `cal.add_business_days(base, -2)` |
| `W` | Weeks | Seven calendar days per week |
| `M` | Months | Preserve the day where possible, otherwise use the last day of the target month |
| `Y` | Years | Shift by twelve months per year with the same day rule |

Direct `date + tenor` supports D, W, M and Y. The convention
`roll(base, tenor)` adjusts the base for a zero count, leaves nonzero D
unadjusted, uses its calendar for B and adjusts the result for W, M and Y.
Only the duration parser accepts the empty string or the exact sentinel
`INVALID` as an empty value. `0M` is a valid duration.

`months()` converts M and Y exactly. `days(true)` converts D and W exactly.
Other valid units return an empty optional for those conversions.
`days(false)` estimates B as count × 7 / 5 truncated toward zero, M as
30 days and Y as 365 days. Resolve dates for an actual day count.

Equality checks both unit and count, so `12M` and `1Y` are distinct.
`compare()` compares only counts. Use it for matching units. For chronological
ordering across units, resolve against the same anchor and conventions.

## FX settlement

Use a joint calendar for the currency pair and a nonnegative spot lag in
business days. For a Friday trade on 8 January 2027, T+2 spot and a calendar
that closes only on Saturdays and Sundays, the results are as follows.

| Accepted forms | Start rule | Start | End |
| --- | --- | --- | --- |
| `ON`, `O/N` | Trade date | Fri 8 Jan | Mon 11 Jan |
| `TN`, `T/N` | One business day after trade | Mon 11 Jan | Tue 12 Jan |
| `SN`, `S/N` | Spot date | Tue 12 Jan | Wed 13 Jan |
| `SPOT` | Trade date plus spot lag | Tue 12 Jan | Single date |

Call `settlement_start(trade, cal, lag)` and `settlement_end(trade, cal, lag)`
for the three intervals. Each ends one business day after its start.
Only `SPOT` accepts `spot_date(trade, cal, lag)`.

## IMM month offsets

Use `rule.roll(base, market_tenor("1IM"))`. The signed count shifts calendar
months. `0IM` selects the reference month, even when its IMM date has passed.
The explicit conventions `IMM`, `IMMAUD`, `IMMCAD`, `IMMNZD` and `IMMCDS`
apply their own rules to the shifted date. Any other convention throws
`std::invalid_argument` for an IMM offset, including `0IM`.
The market-tenor overload still delegates ordinary durations to the tenor overload.

From 31 January 2027 with the `IMM` convention, `0IM` gives 20 January and
`1IM` gives 17 February. Adding an unadjusted `1M` gives 28 February. Use
`get<imm_tenor>().months()` when only the underlying month shift is needed.

## Futures and named months

Every month supports both futures spellings and both boundary prefixes.
The examples use 2027. Replace `27` with any two digits from `00` to `99`.

| Month | Futures input | Canonical futures code | First day via `date` | Last day via `date` |
| --- | --- | --- | --- | --- |
| JAN | `JAN27` | `F27` | `BJAN27` | `EJAN27` |
| FEB | `FEB27` | `G27` | `BFEB27` | `EFEB27` |
| MAR | `MAR27` | `H27` | `BMAR27` | `EMAR27` |
| APR | `APR27` | `J27` | `BAPR27` | `EAPR27` |
| MAY | `MAY27` | `K27` | `BMAY27` | `EMAY27` |
| JUN | `JUN27` | `M27` | `BJUN27` | `EJUN27` |
| JUL | `JUL27` | `N27` | `BJUL27` | `EJUL27` |
| AUG | `AUG27` | `Q27` | `BAUG27` | `EAUG27` |
| SEP | `SEP27` | `U27` | `BSEP27` | `ESEP27` |
| OCT | `OCT27` | `V27` | `BOCT27` | `EOCT27` |
| NOV | `NOV27` | `X27` | `BNOV27` | `ENOV27` |
| DEC | `DEC27` | `Z27` | `BDEC27` | `EDEC27` |

- Futures use one letter or a three-letter month followed by exactly two
  year digits. `M27` means June 2027. A product rule is required to obtain
  an expiry or delivery date from a contract month.
- A named month contains only a boundary prefix and a month. For example,
  `market_tenor("BOCT").month_boundary(2027)` gives 1 October 2027.
  The market tenor parser rejects labels with a boundary prefix and a year.
  Pass those directly to `date::start_fwd` or `date::from_string` only.
- `BEGINNING = 1` always means calendar day 1. `END` selects the last calendar
  day, including 29 February in leap years. Apply holiday adjustments
  separately. For example, `BMAY27` gives Saturday 1 May 2027.

## Central bank decisions

Use a nonzero signed count followed by a bank code or `CB[id]`. The two
input columns below select the same next meeting. Output uses the named code.

| ID | Named input | Numeric input | Institution |
| ---: | --- | --- | --- |
| 1 | `1FOMC` | `1CB[1]` | US Federal Open Market Committee |
| 2 | `1ECB` | `1CB[2]` | European Central Bank |
| 3 | `1BOE` | `1CB[3]` | Bank of England |
| 4 | `1BOJ` | `1CB[4]` | Bank of Japan |
| 5 | `1SNB` | `1CB[5]` | Swiss National Bank |
| 6 | `1BOC` | `1CB[6]` | Bank of Canada |
| 7 | `1RBA` | `1CB[7]` | Reserve Bank of Australia |
| 8 | `1RBNZ` | `1CB[8]` | Reserve Bank of New Zealand |
| 9 | `1NOB` | `1CB[9]` | Norges Bank |
| 10 | `1RIKS` | `1CB[10]` | Sveriges Riksbank |

Positive counts start strictly after the reference day. Negative counts
start strictly before it. A decision on the reference day is skipped in
both directions. Supply sorted dates for the matching bank. An ID mismatch
is invalid and a count beyond the supplied schedule raises `std::out_of_range`
in C++. See [central bank calendars](central-bank-tenors.md) for schedule
construction. These are DateTime identifiers. Vendor mappings require
separate confirmation.

## Examples

### C++

```cpp
#include "business_day_convention/business_day_convention.h"
#include "tenor/market_tenor.h"
#include <cassert>

int main()
{
    using namespace datetime;
    const date base(2027, 1, 31);
    const auto rule = business_day_convention::from_string("IMM");
    assert(base + tenor("1M") == date(2027, 2, 28));
    assert(rule->roll(base, market_tenor("1IM")) == date(2027, 2, 17));

    const market_tenor contract("DEC27");
    assert(contract.kind() == market_tenor::market_tenor_kind::FUTURE);
    assert(contract.year() == 2027 && contract.month() == 12);
    assert(contract == market_tenor("Z27"));
    assert(market_tenor("EOCT").month_boundary(2027) == date(2027, 10, 31));
}
```

### Python

```python
from datetime import date
from khwarizmi.datetime import Calendar, MarketTenor, Weekend

cal = Calendar.from_holidays(Weekend.SATURDAY_SUNDAY)
trade = date(2027, 1, 8)
sn = MarketTenor("S/N")
assert sn.settlement_start(trade, cal, 2) == date(2027, 1, 12)
assert sn.settlement_end(trade, cal, 2) == date(2027, 1, 13)
```

`meeting_date` takes a `calendar_dates` schedule, which stays in C++, so the bindings do not
expose it.

### Excel

A market tenor is the text of a cell, of any kind: `3M`, `1ECB`, `Z27`, `BJAN`, `ON`, `2IM`.
Every function that takes a market tenor, or is called on one, accepts that text as it is.

| Cell | Formula | Result |
| --- | --- | --- |
| A1 | `=DT.MARKET_TENOR.TO_STRING("DEC27")` | `Z27` |
| A2 | `=DT.MARKET_TENOR.YEAR("DEC27")` | `2027` |
| A3 | `=DT.MARKET_TENOR.MONTH("DEC27")` | `12` |
| A4 | `=DT.MARKET_TENOR.TO_STRING("1CB[1]")` | `1FOMC` |
| A5 | `=DT.BUSINESS_DAY_CONVENTION.ROLL_MARKET_TENOR("IMM","2027-01-31","1IM")` | 17 February 2027 |

`DT.MARKET_TENOR.FROM_STRING` makes the object once, for many cells to share. A cell that holds
its handle, such as `market_tenor:k3x9q0-7`, is accepted in the same places, and a text with a
colon is always read as a handle. The text is parsed each time the formula calculates, and
bad text names the unit it did not understand: `=DT.MARKET_TENOR.TO_STRING("3Q")` fails with an
error that names `Q`.

The kind of a label (`market_tenor::kind()`) and the tenor units stay in C++: no binding exposes
`market_tenor_kind` or `tenor_unit_enum`. The text, and the functions that answer for it (`YEAR`
and `MONTH` for a futures contract, `MONTH_BOUNDARY` for a named month, `SETTLEMENT_START`,
`SETTLEMENT_END` and `SPOT_DATE` for a settlement label), take their place.

## Common input errors

| Rejected | Use instead |
| --- | --- |
| `QUARTERLY`, `3 M`, `3M ` | `3M` |
| `1.5Y` | `18M` |
| `1M-2B` | Apply the two operations in the required order |
| `IM`, `1IMM` | `0IM` for this month or `1IM` for next month |
| `H7`, `H2027` | `H27` or `MAR27` |
| `OCT`, `BOCT2027` | `BOCT` or `EOCT` with a supplied year, or `date::start_fwd("BOCT27")` for a fixed start |
| `ECB1`, `0ECB` | `1ECB` for the next decision or `-1ECB` for the previous one |

For executable cases, see the [duration tests](../Testing/Cxx/TestTenor.cpp)
and [market tenor tests](../Testing/Cxx/TestMarketTenor.cpp).
