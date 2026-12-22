# Review of the binding documentation

## Resolution

All five findings are fixed in the shared XBind and DateTime checkouts.
The fixes preserve the Python exception helper shared with the typing stubs.

- The index now groups free functions by qualified C++ name. The Cases
  fixture has separate rows for `cases::price` and `rates::price` across
  all five languages.
- Python free operators bind the first operand as `self` exactly once.
  The parameter table lists only the remaining operands.
- Python, Java and C# now display the standard exception mappings from
  XBind's shared table. Python exception classes use public base names.
- Java, C# and Excel use a constructor that accepts zero arguments.
  When none exists, Java and C# show a type name and Excel shows the
  last-error function. DateTime's examples now use `DayCountContext`.
- The [packaging guide](binding-packages.md#prerequisites) installs pytest
  alongside XBind. The [documentation overview](documentation-overview.md)
  also explains how to generate the Markdown reference.

## Verification on 2026-12-21

| Check | Result |
| --- | --- |
| DateTime reference | The index and all five language pages generated from the build tree matched the pages generated from a freshly built wheel byte for byte. |
| Python package | All nine exported names agreed across the installed module, the stub and the reference. The Python example ran against the wheel, and all 508 DateTime Python tests passed on CPython 3.12 for macOS arm64. |
| Python typing | Strict mypy passed with the full package name. Raw `stubtest` reported only the known pybind11 metaclass, native enum marker and constructor wrapper differences. |
| XBind | All 187 tests passed, including the LLDB check run separately. The 17 focused reference and stub tests passed. Ruff and strict mypy passed. |
| XBind snapshots | The regenerated demo index and five language pages matched the stored Markdown files byte for byte. |
| Other languages | The Java and C# examples compiled against generated DateTime sources during the fix. The Excel formula matched its XLL registration. Installed Excel was not run. |

## Repeat the checks

1. Follow the [packaging guide](binding-packages.md) to build the Python wheel.
2. Use the [documentation overview](documentation-overview.md#check-an-installed-wheel)
   to compare the packaged reference with the build tree. Rebuild the wheel
   after changing the generator or the exposed API.
3. In the XBind checkout, run the focused tests below with
   `XBIND_UPDATE_GOLDEN` unset. They check the stored output without
   regenerating the expected files.

```sh
python -m pytest Testing/Python/test_reference.py Testing/Python/test_stubs.py
```
