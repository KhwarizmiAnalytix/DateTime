# DateTime Excel test results

## CI coverage as of 20 December 2026

The [Excel CI job](../.github/workflows/ci.yml#L132) builds x64 and x86
add-ins and runs CTest. A passing job does not guarantee that Microsoft Excel
opened a workbook. The workflow uses `windows-2022` and does not install
Excel. GitHub's [runner image inventory](https://github.com/actions/runner-images/blob/main/images/windows/Windows2022-Readme.md)
does not list desktop Excel. The three `DateTime.bindings.excel.check_*`
tests use the mock host.

XBind registers `DateTime.bindings.excel_app` only for a static 64-bit Windows
build with the workbooks, CMake 3.24 or later, PowerShell, the spreadsheet
runner, and a registered Excel application. `XBIND_TEST_EXCEL_APP` defaults
to `ON`. The runner loads the XLL, opens temporary copies of the workbooks,
recalculates them and checks each result on the `Tests` sheet.

The four workbooks in commit `3ac0d55` contain 271 checks according to
`Tests!D1` and the result formulas in column E. There are 157 convention,
62 tenor, 15 calendar and 37 day count checks. The historical results
below cover a different count. Recent Actions logs were unavailable for
this review.

To require desktop Excel coverage, use a Windows runner with Excel installed
and run the following command after the x64 static build. It fails if CTest
cannot find the workbook test.

```powershell
ctest --test-dir build -R '^DateTime\.bindings\.excel_app$' --no-tests=error -V
```

## Desktop Excel run on 18 December 2026

On 18 December 2026, all four CTest targets passed in the full Excel run.
The test used the static 64-bit Release build in `build_ninja_static_excel`.
The runner loaded `xbind/excel/datetime.xll` from that build in separate
Excel instances and recalculated temporary copies of the workbooks. The
installed add-in was unchanged.

| Workbook | Checks passed in desktop Excel |
| --- | ---: |
| [Business day conventions](../Testing/Excel/spreadsheets/business_day_convention.xlsx) | 172 / 172 |
| [Tenors](../Testing/Excel/spreadsheets/tenor.xlsx) | 64 / 64 |
| [Calendars](../Testing/Excel/spreadsheets/calendars.xlsx) | 17 / 17 |
| [Day count fractions](../Testing/Excel/spreadsheets/day_count_fraction.xlsx) | 37 / 37 |
| **Total** | **290 / 290** |

The convention workbook covers all 20 valid enum values, including IMMCAD
and IMMAUD. The workbooks test cell references as well as literal arguments.
Examples include rolling 31 January 2027 by `3M` to 30 April, reading
`1ECB` as a policy-meeting label and rejecting `3Q` with `#VALUE!`.
`MEETING_DATE` takes the meeting dates that `DT.CALENDAR_DATES.NEW` makes.

## Reproduce the checks

From the DateTime repository with the static Excel build available, run

```powershell
python Testing/Excel/make_spreadsheets.py
ctest --test-dir build_ninja_static_excel -L excel -V
ruff check Testing/Excel
```

Regeneration produced byte-identical workbooks on a second run. Ruff passed.
The mock Excel host passed 930 convention checks, 5,436 tenor checks and 30
general checks in the full run.

## Intermittent Python failure

Two earlier mock convention runs failed during UTF-16 encoding. Ten consecutive
reruns then passed. To investigate, each diagnostic run used a separate
Python 3.12.10 process restricted to one logical processor.

| Diagnostic | Processor 8 | Processor 16 |
| --- | ---: | ---: |
| Mock convention test | 6 of 6 failed | 0 of 6 failed |
| Python-only string conversion loop | 4 of 6 failed | 0 of 6 failed |

The control repeatedly encoded a string as UTF-16LE, converted pairs of bytes
to integers and compared them with the original character codes. It loaded
neither Excel nor the add-in. Failures included unexpected interpreter errors
and process crashes. This points to local execution instability. The underlying
cause remains unconfirmed. No processor settings or test exclusions were saved.
