# Review of `relative_date_convention`

Questions: what is [relative_date_convention](../include/schedule/relative_date_convention.h) for, can
one convention replace `offset_` and `calendar_`, and why does it hold several conventions?

**Conclusion.** It states a leg's start or end relative to another date. `offset_`, `calendar_` and
`date_adjustments_` are now one convention, `offset_`. `relative_date_adjustments_` stays separate
because `adjusted_date_` is checked before it.

Status: done in the working tree of 27 December 2026. The sections up to "Test" describe the struct
as it was before the merge.

## Purpose

`effective_date_`, `termination_date_` and the entries of `reference_dates_` can each be a date, a
tenor, or a `relative_date_convention`. The last is FpML `relativeEffectiveDate` and
`relativeTerminationDate`, for example "two London business days after the trade date".

| Member | Purpose |
|---|---|
| `reference_` | The date to start from, such as `tradeDate` |
| `offset_` | How far to move: `2` business days, `1M`, `2Y` |
| `calendar_` | The business days that `offset_` counts; used by business-day offsets only |
| `date_adjustments_` | First move to a business day |
| `relative_date_adjustments_` | Second move, usually on other centers |
| `adjusted_date_` | The date FpML expects after the first move; a check only |

## The three steps

One month after 1 August 2024, FOLLOWING on London, then FOLLOWING on New York, run on this tree:

| Step | Date | Why |
|---|---|---|
| `offset_` | Sunday 1 September | One month later |
| `date_adjustments_` | Monday 2 September | Weekend |
| `relative_date_adjustments_` | Tuesday 3 September | Labor Day in New York |

FpML has the two adjustments because its `AdjustedRelativeDateOffset` type adds
`relativeDateAdjustments` to `RelativeDateOffset`.

## Why `calendar_` is separate today

FpML requires the convention `NONE` with a business-day offset. The centers then belong to the
offset, and `date_adjustments_` carries no calendar. The `business_day_convention_shift` of the time
held a number of business days with its calendar, but no public convention held a tenor such as `1M`
or `2Y`.
`offset_rule`, private to `src/fpml/conventions.cpp`, held both.

## Test

`fpml::to_business_day_convention(date_offset)` already composes all the steps into one convention.
It was compared with the separate members: offsets of -3 to 3 in days, weeks, months, years and
business days, NONE, FOLLOWING, MODFOLLOWING and PRECEDING, with and without the second adjustment,
from 400 base dates. 81,600 dates, 0 differences.

## Result

| Before | Now |
|---|---|
| `offset_` (tenor), `calendar_`, `date_adjustments_` | `offset_`, one `business_day_convention`; null does not move |
| `relative_date_adjustments_` | Unchanged |
| `reference_`, `adjusted_date_` | Unchanged |

[business_day_convention_offset](../include/business_day_convention/business_day_convention_offset.h)
is the former private `offset_rule`, made public: a tenor with the calendar that business days need.
It also replaces `business_day_convention_shift`: two business days back is `tenor("-2B")` with its
calendar.
It rejects a business-day tenor without a calendar when it is built. Before, the schedule rejected it.

```cpp
relative_date_convention start;
start.reference_ = "tradeDate";
start.offset_    = business_day_convention_sequence::compose(
    util::make_ptr_const<business_day_convention_offset>(tenor("1M")), following_london);
```

The amount and the calendar can no longer be read back from a composed `offset_`.

## Open

`payment_convention::payment_calendar_offset_` could join `payment_days_offset_` in the same way.
