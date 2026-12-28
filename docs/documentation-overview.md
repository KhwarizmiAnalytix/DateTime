# How DateTime documentation works

DateTime documentation is maintained in two places: Markdown guides for
people, and API comments that can flow into generated language bindings.

## Markdown guides

The root [README](../README.md) is the landing page. It introduces the
library, gives quick-start and build instructions, and links to the detailed
topic guides in `docs/`. Those guides are hand-maintained Markdown: for
example, [business-day conventions](business-day-conventions.md),
[tenors](tenors.md), and [day-count fractions](day-count-fractions.md).
GitHub renders the README and Markdown files when viewed; there is no separate
documentation-site build configured in this repository.

Update the topic guide when a public rule, input form, or usage example changes.
Keep the README as the short overview and link to the detailed guide instead of
duplicating large reference tables.

## Public C++ API comments

Public headers use Doxygen-style comments to describe the API contract:
behavior, parameters, return values, preconditions, and exceptions. The
[comment and calculation guide](code-comments-and-calculations.md) describes
the expected style. These comments are source documentation; this repository
does not currently run Doxygen to publish a standalone C++ reference.

## Documentation in generated bindings

When bindings are enabled, DateTime calls XBind through
[`Cmake/DateTimeBindings.cmake`](../Cmake/DateTimeBindings.cmake), using the
selection and annotations in [`bindings/xbind.toml`](../bindings/xbind.toml).
XBind reads the public API comments into its API model and emits supported
descriptions into generated binding code:

- Python runtime docstrings and type stubs
- Java Javadoc comments in generated Java source
- C# XML comments in generated C# source
- Brief comments in generated C headers
- Excel function and parameter help

The setup command
`python3 Scripts/setup.py config.build.test.bindings --python` builds and tests
the Python binding. With the current XBind checkout, the generated Python
package includes `__init__.pyi` and `py.typed` for type checkers. See
[building binding packages](binding-packages.md) for wheel creation.

## Generate a Markdown reference

With an XBind installation that provides `xbind docs`, run the following
command after building the binding. Replace `build` with the build directory
reported by the setup script.

```sh
python3 -m xbind docs --model build/xbind/api.json --languages python --out build/docs
```

Open `build/docs/index.md` for the C++ name index and `build/docs/python.md`
for the Python API. Omit `--languages python` to generate all five built-in
language pages. The language list controls the pages written by this command.
It does not change which bindings CMake builds.

## Check an installed wheel

In an environment with the wheel and XBind installed, use the model shipped
inside `khwarizmi.datetime` to generate the reference for that wheel.

```sh
model=$(python3 - <<'PY'
from pathlib import Path
import khwarizmi.datetime as dt

print(Path(dt.__file__).with_name("api.json"))
PY
)
python3 -m xbind docs --model "$model" --languages python --out build/wheel-docs
```

Compare `build/wheel-docs/python.md` with the build's `python.md`. Use the
same XBind revision for both runs. If the pages differ, check which wheel
and build directory you selected before publishing.

For an optional type check, run `python3 -m mypy --strict -p khwarizmi.datetime`
with mypy installed. Using the full package name keeps the binding distinct
from Python's standard `datetime` module.

## Validation and publishing

The CMake build and tests validate code and binding behavior. The CI workflow
does not have a documentation-generation or Markdown-site job. Review the
changed Markdown links and examples when editing the guides; there is no
configured site output to publish.
