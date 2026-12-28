# Building DateTime binding packages

DateTime's CMake setup command generates and builds bindings in a build tree.
To distribute the Python binding as a wheel, run the wheel build from the
DateTime checkout; the generated packaging project is in `bindings/`.

## Prerequisites

Install XBind, its build dependencies and pytest in the Python environment
used for DateTime's setup script and wheel build. Only the test step needs
pytest.

```sh
python3 -m pip install -e "../XBind[build]" pytest
python3 -m xbind cmake-dir
```

The second command should print XBind's CMake package directory. If CMake uses a
different Python interpreter, set `Python3_EXECUTABLE` to the interpreter where
XBind is installed.

## Build and test the Python binding

Select Python explicitly so the CMake build does not generate other languages:

```sh
python3 Scripts/setup.py config.build.test.bindings --python
```

Add analysis options as needed, for example:

```sh
python3 Scripts/setup.py config.build.test.clangtidy.cppcheck.coverage.bindings --python
```

These commands configure and compile the binding, then run its tests. They do
not create the wheel.

## Build the wheel

From the DateTime repository root:

```sh
python3 -m pip wheel --no-build-isolation --no-deps ./bindings -w dist
```

The wheel is written to `dist/`. The generated
[`bindings/pyproject.toml`](../bindings/pyproject.toml) selects the
`DateTime_python` CMake target and the Python install component. The resulting
package imports as `khwarizmi.datetime`. With the current XBind generator,
the wheel includes the API model (`api.json`), Python type declarations
(`__init__.pyi`) and the `py.typed` marker beside the compiled extension.
See [generating a reference from an installed wheel](documentation-overview.md#check-an-installed-wheel)
to verify the exact package you plan to distribute.

`--no-build-isolation` means XBind and the packaging build requirements must
already be installed in the active Python environment. For a clean release
build, use a fresh environment, install the prerequisites above, then build
the wheel.
