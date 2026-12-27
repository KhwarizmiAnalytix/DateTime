# Review of `reset_convention`

Question: why do several members of
[reset_convention](../include/schedule/reset_convention.h) seem to describe the same reset adjustment?

**Conclusion.** `reset_dates_adjustments_` is the only reset adjustment. The other rules act at a
different step. The names hide that, and three pairs do overlap.

**Status.** Recommendations 1 and 2 are done: `reset_roll_convention_` replaced `reset_calendar_`,
`weekly_roll_day_` and `weekly_tbill_`, and `rate_cut_off_days_offset_` is a convention.
Recommendations 3 and 4 are open. The sections below describe the struct before that change.

Scope: the working tree of 27 December 2026, `src/schedule/schedule_extensions.cpp`,
`src/fpml/reader.cpp`, and the Instruments resolver. No source was changed for this review.

## The three steps

```
accrual start or end  --reset_dates_adjustments_-->  reset date  --fixing_dates_-->  fixing date
```

The two rules give different dates. One accrual starting on Sunday 31 August 2025, Saturday/Sunday
calendar, MODIFIED_FOLLOWING adjustment and a two-business-day fixing offset, run against this tree:

| Reset adjustment | Fixing offset | Reset date | Fixing date |
|---|---|---|---|
| none | none | 31 Aug | 31 Aug |
| yes | none | 29 Aug | 29 Aug |
| none | -2 | 31 Aug | 28 Aug |
| yes | -2 | 29 Aug | 27 Aug |

## Every member

| Member | Question it answers | Set by the FpML reader | Set by Instruments |
|---|---|---|---|
| `reset_relative_to_` | Accrual start or end? | yes | yes |
| `reset_dates_adjustments_` | How does the reset date move to a business day? | yes | yes |
| `reset_calendar_` | Which business days count for daily resets, TBILL and the cut-off? | yes | no |
| `fixing_dates_` | How far is the fixing from the reset date? | yes | yes |
| `initial_fixing_dates_` | The same rule, for the first fixing only | yes | yes |
| `initial_fixing_date_` | The first fixing, as a date | yes | no |
| `reset_frequency_` | How often? | yes | yes |
| `term_` | One reset for the whole leg? | yes | no |
| `per_calculation_period_` | Restart the resets in each accrual? | no | yes, always |
| `weekly_roll_day_`, `weekly_tbill_` | Which weekday for weekly resets? | yes | no |
| `explicit_reset_dates_` | Reset dates given directly | no, tests only | no |
| `rate_cut_off_days_offset_` | From when is the last fixing repeated? | yes | no |

## Overlaps

1. **`initial_fixing_date_` and `initial_fixing_dates_`** differ by one letter and state the same
   fixing, as a date or as a rule. Setting both is rejected.
2. **`weekly_roll_day_` and `weekly_tbill_`** are both FpML `weeklyRollConvention`. Setting both is
   rejected.
3. **`reset_calendar_` and the calendar inside `reset_dates_adjustments_`.** The reader fills both
   from `resetDatesAdjustments`. They are not fully redundant: a convention does not expose its
   calendar, a null adjustment has none, and TBILL needs USNY.

`reset_frequency_` and `term_` come from one FpML element too, but give three cases: every `n`
months, once per accrual (both unset), and once per leg (`term_`).

## Observation on TBILL

For TBILL resets the reader replaced `reset_calendar_` with USNY, so the rate cut-off counted its
business days on USNY as well. FpML takes the cut-off's business centers from
`resetDatesAdjustments`
([ResetDates](https://www.fpml.org/spec/fpml-5-6-1-wd-1/html/pretrade/schemaDocumentation/schemas/fpml-ird-5-6_xsd/complexTypes/ResetDates.html)).
Fixed with the change; `TestFpmlDocument.cpp` covers it.

## Can one business-day convention replace the calendar, frequency and weekly members?

Yes for `reset_calendar_`, `weekly_roll_day_` and `weekly_tbill_`. No for `reset_frequency_`: a
`business_day_convention` says which day to land on, not how often. The accruals already use this
split, `calculation_period_frequency_` with `roll_convention_`.

| Resets | `reset_frequency_` | `reset_roll_convention_` |
|---|---|---|
| Weekly on a weekday | `1W` | `(NEXT_MON)` |
| Weekly TBILL | `1W` | TBILL on USNY |
| Daily | `1D` | PRECEDING on the reset calendar |
| Monthly, or one per accrual | `1M`, or none | none |

The rate cut-off also reads `reset_calendar_`, and a weekday rule has no calendar. So
`rate_cut_off_days_offset_` must carry its own, as a `business_day_convention_offset` such as two
business days back, like the fixing offset. That also settles the TBILL observation above: the
reader can then use the centers of `resetDatesAdjustments` for the cut-off.

Check: the dates of one rule (roll on or before the start, step, roll again) were passed as
`explicit_reset_dates_` and compared with the schedules generated today. One-year legs, 200 start
dates, steps of 1 to 3, in advance and in arrears (daily: in advance only), synthetic holidays.

| Resets | Schedules | Reset periods | Differences |
|---|---|---|---|
| Weekday, all seven days | 8,400 | 297,402 | 0 |
| TBILL | 1,200 | 42,498 | 0 |
| Daily | 600 | 94,042 | 0 |
| Cut-off dates, 1 to 5 days | - | 4,500 | 0 |

A weekday outside 1 to 7 used to be rejected. The schedule now rejects a weekly rule that does not
name one day per week, such as NONE, EOM or IMM.

After the change, the original and the new library were compared on 1,783,138 reset periods (all
weekdays, TBILL and daily, steps of 1, 2, 3 and 40, cut-offs of 0 to 3 days), rejected inputs
included. All dates are equal.

## Recommendations

1. Replace `reset_calendar_`, `weekly_roll_day_` and `weekly_tbill_` with one
   `reset_roll_convention_`; keep `reset_frequency_`.
2. Make `rate_cut_off_days_offset_` a convention that carries its calendar.
3. Name the two offset rules for what they are, as `fx_reset_convention` already does:
   `fixing_dates_` to `fixing_days_offset_`, `initial_fixing_dates_` to `initial_fixing_days_offset_`.
4. Move the trade dates `initial_fixing_date_` and `explicit_reset_dates_` to `schedule_parameters`.
