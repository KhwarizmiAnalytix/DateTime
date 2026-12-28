# Header leftover review

Reviewed on 28 December 2026 after an empty `private:` / `public:` pair was
found in `include/business_day_convention/business_day_convention_roll_nth_weekday.h`.
The scan covered current `include/`, `src/` and `Testing/` C++ files, plus the
original import at `85799a1`.

## Verdict

The empty access labels were a leftover from the original weekday-roll
headers. Sibling classes opened a private section for the serialization
default constructor, then reopened `public:` for `adjust()`. In the nth-weekday
header that private constructor was missing, so the two labels sat next to
each other and did nothing: `adjust()` stayed public.

The same header also kept a duplicate serialization comment that no longer
documented the constructor. A disabled holiday-generator test file kept two
Doxygen blocks whose functions are gone.

No other current file has consecutive access labels or an unattached Doxygen
block.

## Findings

### Empty `private:` then `public:`

`business_day_convention_roll_nth_weekday.h` contained:

```cpp
    DATETIME_API business_day_convention_roll_nth_weekday(int n, std::chrono::weekday weekday);

private:
public:
    DATETIME_API date adjust(const date& base_date) const override;
```

This pair has been present since the initial import. The original
`roll_after_week_day` and `roll_before_week_day` headers used the same
`private:` / `public:` sandwich, but they actually declared the serialization
constructor in the private section. Those classes were later merged into
`business_day_convention_roll_weekday`, which now keeps one private section.

The empty labels did not change the public API. They did hide the intended
structure and made `adjust()` look as if it had been moved out of `public:`.

Fix: remove the empty labels so `adjust()` stays in the opening `public:`
section, matching `business_day_convention_roll_day.h`.

### Duplicate serialization comment

The same header declared the private default constructor under
`// Default constructor for serialization`, then left a second Doxygen block
`@brief Default constructor for serialization support.` with no declaration
under it. `business_day_convention_roll_day.h` and
`business_day_convention_weekday.h` attach that Doxygen comment to the
constructor.

Fix: keep one Doxygen comment on the constructor.

### Orphaned test comments

`Testing/Cxx/TestHolidayGenerators.cpp` is compiled, but the whole file is
inside `#if 0`. Two Doxygen blocks documented
`TestingDataSerializer::createCalendar` and a currency-to-calendar mapping.
Neither function exists in this repository, and neither comment was followed
by a test.

Fix: remove the two unattached comments.

## Scope checked

- Consecutive `public:` / `private:` / `protected:` labels with no declaration
  between them
- Doxygen blocks followed by another Doxygen block, an access label, or a
  closing brace
- Serialization default-constructor comments on the business-day convention
  headers
- Original import headers for the same empty-label pattern

The original `roll_after_week_day` and `roll_before_week_day` files are gone.
Their merged replacement does not repeat the empty-label defect.

Disabled serialization tests in `Testing/Cxx/TestDayAdjustment.cpp` still
mention the old class names. Those comments sit above `#if 0` test bodies, so
they were left unchanged.

## Disposition

Applied in this checkout:

- `include/business_day_convention/business_day_convention_roll_nth_weekday.h`
- `Testing/Cxx/TestHolidayGenerators.cpp`
