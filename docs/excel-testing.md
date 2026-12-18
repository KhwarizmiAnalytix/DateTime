# DateTime Excel test results

On 18 December 2026, all four CTest targets passed in the full Excel run.
The test used the static 64-bit Release build in `build_ninja_static_excel`.
The runner loaded `xsigma_bind/excel/datetime.xll` from that build in separate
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
Examples include rolling 31 January 2027 by `3M` to 30 April, resolving
`1ECB` against a supplied meeting schedule and rejecting `3Q` with `#VALUE!`.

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
