# DateTime engineering guidance

DateTime is a standalone C++20/23 library (dates are `std::chrono` based). Public headers live in `include/`,
implementations in `src/`, and unit tests in `Testing/Cxx/`. Preserve the
`datetime` namespace and public API names. Use `DATETIME_API` for exported
functions and the repository's formatter configuration for C++.

## Markdown deliverables

- For every analysis request and every non-coding question, write the answer
  to a Markdown (`.md`) file. This includes comparisons, reviews, explanations,
  recommendations and analysis requested alongside coding work.
- Use `docs/<descriptive-topic>.md` unless the user specifies another location.
  Update the existing document for follow-up questions on the same topic.
- Before finishing, verify that the file contains the substantive answer and
  link it in the final response. A chat-only answer does not fulfill this rule.

## C++ enum rule

- Every project-owned C++ enum must explicitly use `int` as its underlying type:
  `enum class example : int { FIRST_VALUE, SECOND_VALUE };`.
- Enumerator names must use `UPPER_SNAKE_CASE`, including public, internal,
  nested, local, test and generated enums. Keep enum type names in the existing
  `snake_case` style and preserve numeric values when renaming enumerators.
- Apply the same names in implementations, examples, documentation and fixture
  generators. Regenerate generated fixtures after changing their generator.
- This repository rule overrides the shared guidance suggesting lowercase enum
  values. Clang-tidy checks enum naming; do not replace `int` with a smaller type
  to satisfy an enum-size optimization suggestion.

## C++ data-member rule

- Every project-owned class or struct data member must end with `_`, including
  public, protected, private, static, constant and `constexpr` data members.
  Examples: `effective_date_`, `holidays_`, `PASSED_`.
- Update declarations and all uses together, including examples, tests,
  documentation and generated C++ fixture consumers. Preserve field order,
  values and behavior when renaming.
- Member functions, type aliases and enumerators follow their own naming rules;
  the trailing underscore applies to data members. Clang-tidy enforces it.

## Schedule names: dates and roll conventions

These rules apply only to schedules and their conventions: `include/schedule/`, `src/schedule/` and
code that uses those types. Everything else keeps its names, such as `business_day_convention::from_string()`,
`compose()`, `to_business_day_convention()`, `is_date()`, `format_date()` and `days_between_dates()`.

- A member, function, parameter or local variable has a name ending in `date` or `dates` only when it
  is a date or a set of dates. A rule, flag, count or context does not: `combine_equal_adjusted_periods_`,
  not `combine_equal_adjusted_dates_`.
- Every variable, member, parameter or function that holds or returns a `business_day_convention`
  has a name ending in `roll_convention` (`roll_convention_` for a member), whether the rule rolls,
  adjusts or offsets: `fixing_roll_convention_`, not `fixing_dates_`, `fixing_days_offset_` or
  `fixing_dates_adjustments_`.
- Comments name the FpML element a member comes from, since the member name no longer spells it.
- New and changed code follows both rules. The renames of older names are listed in Instruments'
  `docs/schedule-convention-alignment-plan.md`.

## Build and verification

Read the relevant shared AI-Engineering rules and skills before changing build,
package, or test behavior. They are guidance; verify commands against this
repository's actual scripts and CMake/Bazel definitions.

- Run `python3 Scripts/setup.py --help`, then use `config.build.test` for CMake.
- Run `python3 Scripts/setup_bazel.py --help`, then use `build.test` for Bazel.
- Check CMake and Bazel independently after changing source/test registration.
- Verify install changes with `Testing/CMake/verify_integration.py`.
- Keep dependency versions pinned in `MODULE.bazel` and `Cmake/DateTimeDependencies.cmake`.
- Preserve per-file license notices and unrelated changes.
- Report commands actually executed, failures, and missing toolchains.

`Testing/Cxx` compiles `Testing/Integration/TestHolidayGeneratorsMarket.cpp`
and `Testing/Integration/TestSchedule.cpp` with the standalone suite. Those
two files use DateTime calendars and schedules only. `Testing/LegacyPython/`
still needs the parent-project Python bindings. Do not claim the legacy
Python tests passed without those dependencies.

## Test layout

- `Testing/` is the single folder for all tests: no `tests/`, `test/` or `bindings/tests/`
  anywhere else.
- One subfolder per kind of test: `Testing/Cxx` (C++), `Testing/Python`, `Testing/Java`,
  `Testing/CSharp`, `Testing/Excel`. Support folders stay beside them (`Reference`, `Scripts`, `CMake`, `Integration`).
- New tests go into the matching subfolder. Tests found elsewhere are moved there, together
  with every path that names them (CMake, Bazel, pytest, lint, CI, scripts and docs).
- Binding tests follow the conventions of XBind's `xbind_add_binding_tests()`, so that
  `python Scripts/setup.py config.build.bindings.test` runs them under ctest with the C++
  tests: `Testing/Python/test_*.py` (pytest), `Testing/Java/<Name>Check.java` (a `main` that
  throws on a failure), `Testing/CSharp/<Name>Check.cs` (a `Main` that throws on a failure), `Testing/Excel/check_*.py` (the mock Excel host; arguments: the add-in
  and the folder of its DLLs) and `Testing/Excel/spreadsheets/*.xlsx` (the installed Excel).
  `ctest -L bindings` runs them only.
- XBench is the only comparison with Strata: cases of the suite `datetime.xbench`
  (`Testing/Cxx/RegressionDateTime.cpp`, `Testing/Python/regression_datetime.py`), never
  expected values in a unit test or in the inputs (`Testing/Reference/xbench/inputs/`).
  `Testing/Reference/xbench/<language>/<case>.json` holds Strata's value: never
  replace it with a result of DateTime; accept only speeds, which are in the `_cpu_` files beside it.
