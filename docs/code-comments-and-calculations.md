# Code comments and calculation guidance

This guide defines how DateTime source comments and financial-rule
calculations should be documented. The full rule references are separate:

- [Business-day conventions](business-day-conventions.md)
- [Day-count fractions](day-count-fractions.md)

Do not repeat a complete rule table in source comments. Source comments
should explain the code's contract or a non-obvious implementation decision;
the Markdown references should explain the financial semantics and formulas.

## Public API comments

Use Doxygen comments for public headers, especially classes, public methods,
public enumerators, and factory functions.

Every public comment should identify:

- what the symbol computes or returns;
- required inputs and calendars;
- result direction or sign;
- relevant preconditions and exceptions;
- behavior that is easy to misinterpret.

Use comments such as:

```cpp
/**
 * @brief Counts business days in the half-open interval [from, to).
 *
 * @param from Included when it precedes @p to.
 * @param to Excluded when it follows @p from.
 * @return The business-day count, or its negation for a reversed interval.
 */
```

Use `@brief`, `@param`, `@return`, `@throws`, and `@p` consistently.
Generated API documentation should not require reading an implementation file
to understand a public contract.

## Enum comments

Document each enum enumerator with one concise sentence describing the
external rule. Include a requirement or limitation when it is part of the
public behavior.

Good:

```cpp
/** Move to the following business day unless that crosses to the next month;
    in that case move to the preceding business day. */
MODIFIED_FOLLOWING,
```

Avoid comments that only restate the identifier:

```cpp
// Modified following convention.
MODIFIED_FOLLOWING,
```

The project enum rules still apply:

- enum types use `int` as their underlying type;
- enumerator names use `UPPER_SNAKE_CASE`;
- numeric values are preserved when enumerators are renamed.

## Implementation comments

Comment code that would otherwise be unclear from the statements and variable
names. Useful comments explain:

- endpoint inclusivity;
- forward/reverse handling;
- why a fallback or calendar is required;
- leap-year and end-of-month adjustments;
- tie-breaking and modified-month boundaries;
- intentional differences from another convention or implementation.

Prefer local comments to long explanations. Split an implementation into named
steps or helper functions when a comment would become a paragraph.

Do not leave stale comments describing behavior the code does not implement.
When an implementation fixes an ambiguity or differs from a familiar external
convention, state that difference explicitly.

Examples of useful implementation comments:

```cpp
// Process forward periods first, then negate, so asymmetric endpoint rules
// are applied chronologically and consistently.
```

```cpp
// ACT/ACT ISDA splits at 1 January. It is distinct from ACT/ACT ICMA,
// which requires coupon-schedule information that this API does not accept.
```

```cpp
// The convention requires a calendar; a null calendar is a construction error.
```

## Business-day convention calculations

Business-day convention comments and tests should identify:

1. the input date;
2. whether the rule requires a calendar;
3. the exact on/after or on/before direction;
4. month, year, weekday, or end-of-month boundaries;
5. which date wins when two rules conflict;
6. how combined calendars and registered calendars are resolved.

Describe the result, not a vague operation:

- bad: `// Adjust the date`;
- good: `// If FOLLOWING enters the next month, restore PRECEDING on the original date`;
- bad: `// IMM`;
- good: `// Return the third Wednesday of the input date's month`.

For sequences, state that conventions are applied in order and each result is
the next convention's input.

For IMM and roll rules, document the exact anchor:

- the third Wednesday;
- the second Friday plus a strict business-day shift;
- the first Wednesday on or after the ninth;
- a fixed month-day clamped to month length;
- the nth weekday or last weekday of a month.

The [business-day convention reference](business-day-conventions.md) must contain
the complete enum and string-factory rule table. A code comment should link or
summarize it only where the local implementation needs context.

## Day-count fraction calculations

Every DCF comment or formula must make these quantities explicit:

- `start_date`;
- `end_date`;
- signed or unsigned actual/calendar day count;
- endpoint inclusion;
- year or month basis;
- denominator;
- special date adjustments;
- reversed-period behavior.

Use a formula in code comments when the calculation is not obvious:

```text
N = 360 * (Y2 - Y1) + 30 * (M2 - M1) + D2 - D1
```

or:

```text
year fraction = actual stub / 365
              + whole calendar years
              + actual stub / 366
```

For reversed periods, state whether the implementation:

- negates a forward period;
- processes the later date as the end date;
- uses date min/max before leap-counting;
- or uses a rule-specific calculation.

For 30/360 comments, distinguish the date transformations first and the final
day formula second:

1. apply US, European, European-plus, or ISDA endpoint adjustments;
2. calculate the 30/360 numerator;
3. divide by the convention's denominator.

For actual/actual comments, distinguish:

- ISDA: split at 1 January;
- AFB: anchor whole years to the original end date;
- ICMA: requires coupon/schedule information and is not inferred from two dates.

The [day-count fraction reference](day-count-fractions.md) must contain the
complete enum, alias, endpoint, denominator, and formula documentation.

## Boundary and sign conventions

Unless a rule explicitly defines otherwise, implementation comments should
call out:

- whether a date is included or excluded;
- whether weekend or holiday membership includes the input date;
- whether a shift counts or skips the input date;
- whether a period is forward or reversed;
- whether month adjustment is calendar-month or business-day-month.

Use interval notation:

- `[start, end]` includes both endpoints;
- `[start, end)` includes start and excludes end;
- `(start, end]` excludes start and includes end.

For direction, state the operation explicitly:

```cpp
// For reversed dates, compute the forward fraction then negate it.
```

Avoid phrases such as “days between” unless the class comment states whether
the interval is open or closed and how reversed dates are handled.

## Tests and comments

When adding or changing a rule, update all relevant surfaces together:

1. public enum/header documentation;
2. implementation comments;
3. the corresponding [business-day](business-day-conventions.md) or
   [day-count](day-count-fractions.md) rule reference;
4. focused unit tests;
5. fixture generators or canonical string tests when aliases are affected.

Tests should name the boundary or rule being verified, not merely the enum:

```cpp
TEST(DayCount, Act360LeapYearUses366ActualDays)
TEST(BDC, ModifiedFollowingFallsBackToPrecedingAcrossMonth)
```

If a test establishes a market interpretation that differs from another
library or an ambiguous specification, document the interpretation in both
the implementation comment and the corresponding Markdown reference.

## Comment review checklist

Before accepting a BDC or DCF change, verify that:

- the public API comment matches the implementation;
- enum comments match the enum reference table;
- strings and canonical names match `from_string` and `to_string`;
- half-open versus closed intervals are explicit;
- leap-day and February end-of-month behavior is explicit;
- reversed and equal-date behavior is explicit;
- calendar requirements are explicit;
- the implementation does not claim a coupon-schedule rule it cannot calculate;
- the Markdown reference and code comment do not contradict each other;
- comments explain decisions, not obvious syntax.
