# VS26 bindings build report

## Command

```powershell
Set-Location C:\dev\Lego\DateTime
python Scripts\setup.py config.build.bindings.test.vs26
```

## Result

The Visual Studio 18 2026 build and test run completed with 270 of 271 tests passing.

- Build configuration: Release
- Build directory: `C:\dev\Lego\DateTime\build_vs26_bindings`
- Generator: Visual Studio 18 2026
- Binding languages configured: Python, Java, and Excel
- Test suite: 271 tests
- Passed: 270
- Failed: 1

The single failure was `DateTime.bindings.excel.check_dt_excel`. The test reached the
BUS/252 calendar section and received `#VALUE!`; the failing path reported
`Unregistered calendar: XLDCF3` from `calendar_registry.cpp`.

This was the second run of the same command. The first run found and the second run
reproduced the same failure. The remaining 264 unit tests and 6 other binding tests
passed.
