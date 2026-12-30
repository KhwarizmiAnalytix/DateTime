# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Check the copied Logging implementation against DateTime's real options."""

import contextlib
import importlib
import importlib.util
import io
import subprocess
import sys
import unittest
from pathlib import Path
from unittest.mock import Mock, patch

ROOT = Path(__file__).resolve().parents[2]
SCRIPTS = ROOT / "Scripts"
SPEC = importlib.util.spec_from_file_location(
    "datetime_copied_setup", SCRIPTS / "setup.py"
)
if SPEC is None or SPEC.loader is None:
    raise ImportError(str(SCRIPTS / "setup.py"))
setup = importlib.util.module_from_spec(SPEC)
with patch.object(sys, "path", [str(SCRIPTS), *sys.path]):
    SPEC.loader.exec_module(setup)
bazel = importlib.import_module("helpers.bazel")


class CopiedSetupTests(unittest.TestCase):
    def test_flags_use_only_datetime_cmake_options(self) -> None:
        # Only the flag translation is under test: coverage-tool need not be installed.
        with (
            contextlib.redirect_stdout(io.StringIO()),
            patch.object(setup.importlib.util, "find_spec", return_value=Mock()),
        ):
            flags = setup.DateTimeFlags(
                setup.parse_args(
                    [
                        "config.build.test.clangtidy.iwyu.cppcheck.coverage."
                        "ICECC.SCCACHE.lto"
                    ]
                )
            )
            command: list[str] = []
            mode = flags.create_cmake_flags(command, "Release", "Darwin")
        self.assertEqual(mode, "Debug")
        self.assertIn("-DDATETIME_CACHE_BACKEND=sccache", command)
        self.assertIn("-DDATETIME_LTO_MODE=auto", command)
        for name in ("CLANGTIDY", "IWYU", "COVERAGE", "ICECC", "TESTING"):
            self.assertIn("-DDATETIME_ENABLE_" + name + "=ON", command)
        self.assertFalse(
            any(
                "LOGGING" in flag or "BACKEND=LOGURU" in flag or "BENCHMARK" in flag
                for flag in command
            )
        )
        self.assertFalse(flags.is_valgrind())

    def test_named_options_override_dotted_flags(self) -> None:
        with patch.object(
            setup.cli_helper.subprocess, "run", return_value=Mock(returncode=0)
        ) as run:
            result = setup.cli_helper.dispatch(
                [
                    "config.static.cxx17",
                    "--shared=ON",
                    "--cxx-standard=23",
                    "--source-dir=" + str(ROOT),
                    "--build-dir=/tmp/datetime-copy-test-unused",
                ],
                ROOT,
                setup.DateTimeFlags,
                setup.DateTimeConfiguration,
                setup.parse_args,
            )
        self.assertEqual(result, 0)
        command = run.call_args.args[0]
        self.assertIn("-DBUILD_SHARED_LIBS=ON", command)
        self.assertIn("-DDATETIME_CXX_STANDARD=23", command)
        self.assertFalse(any("LOGGING_" in arg for arg in command))

    def test_native_command_exit_status_is_preserved(self) -> None:
        with patch.object(
            setup.cli_helper.subprocess,
            "run",
            side_effect=subprocess.CalledProcessError(7, "ctest"),
        ):
            self.assertEqual(
                setup.cli_helper.dispatch(["ctest", "--test-dir", "build with spaces"]),
                7,
            )

    def test_help_needs_no_optional_python_packages(self) -> None:
        result = subprocess.run(
            [sys.executable, "-S", str(SCRIPTS / "setup.py"), "--help"],
            text=True,
            capture_output=True,
        )
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("DateTime Build Configuration Helper", result.stdout)
        self.assertNotIn("--backend", result.stdout)

    def test_bazel_uses_copied_execution_and_coverage_class(self) -> None:
        with patch.object(bazel.shutil, "which", return_value="bazel"):
            build = bazel.BazelBuild(
                ["build.test.shared.cxx23", "--target=//Testing/Cxx:DateTimeCxxTests"],
                ROOT,
            )
        self.assertIn("--define=datetime_cxx_standard=23", build.flags)
        self.assertIn("--define=build_shared_libs=true", build.flags)
        self.assertTrue(callable(build.coverage))
        self.assertFalse(any("logging_" in flag for flag in build.flags))

    def test_unsupported_logging_backend_is_rejected(self) -> None:
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            bazel.parse_arguments(["build", "--backend=loguru"])


if __name__ == "__main__":
    unittest.main()
