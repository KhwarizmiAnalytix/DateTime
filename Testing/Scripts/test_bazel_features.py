# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Bazel feature parsing, compiler launchers and compilation database boundaries."""

import contextlib
import io
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from types import SimpleNamespace
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]
with mock.patch.object(sys, "path", [str(ROOT / "Scripts"), *sys.path]):
    from helpers import bazel, bazel_features


class BazelFeatureTests(unittest.TestCase):
    """Check Bazel tool selection, compiler launchers and coverage reports."""

    def test_full_dotted_command_preserves_all_requested_features(self) -> None:
        options, settings, actions = bazel.parse_arguments(
            ["build.test.clangtidy.iwyu.cppcheck.coverage.ICECC.SCCACHE.lto.config"]
        )
        self.assertEqual(actions, {"config", "build", "test", "coverage"})
        self.assertEqual(settings["features"], bazel.FEATURES)
        self.assertEqual(options.lockfile_mode, "error")

    def test_database_excludes_dependencies_tests_and_instrumentation(self) -> None:
        actions = []
        for source in (
            "src/schedule/schedule.cpp",
            "external/xml/xml.cpp",
            "Testing/Cxx/Test.cpp",
        ):
            actions.append(
                {
                    "mnemonic": "CppCompile",
                    "arguments": [
                        "cc_wrapper",
                        "-std=c++20",
                        "-Iinclude",
                        "-DVALUE=literal;$HOME",
                        "-fprofile-instr-generate",
                        "-fcoverage-mapping",
                        "-flto=thin",
                        "-MD",
                        "-MF",
                        "output.d",
                        "-c",
                        source,
                        "-o",
                        "output.o",
                    ],
                }
            )
        root = Path("/execution root")
        entries = bazel_features.compilation_database(
            {"actions": actions}, root, "/bin/clang++"
        )
        self.assertEqual(len(entries), 1)
        self.assertEqual(entries[0]["file"], str(root / "src/schedule/schedule.cpp"))
        self.assertEqual(
            entries[0]["arguments"],
            [
                "/bin/clang++",
                "-std=c++20",
                "-Iinclude",
                "-DVALUE=literal;$HOME",
                "src/schedule/schedule.cpp",
            ],
        )
        with self.assertRaisesRegex(RuntimeError, "no first-party"):
            bazel_features.compilation_database(
                {"actions": actions[1:]}, root, "/bin/clang++"
            )

    @unittest.skipIf(os.name == "nt", "POSIX compiler symlink")
    def test_compiler_lookup_preserves_cxx_driver_symlink(self) -> None:
        with tempfile.TemporaryDirectory() as directory:
            driver = Path(directory) / "clang++"
            target = Path(directory) / "clang"
            target.touch()
            driver.symlink_to(target)
            with mock.patch.object(shutil, "which", return_value=str(driver)):
                self.assertEqual(bazel_features.required_tool("clang++"), str(driver))

    def test_system_include_paths_come_from_the_compiler_search_list(self) -> None:
        paths = bazel_features.system_include_arguments(
            'compiler diagnostics\n#include "..." search starts here:\n local\n'
            "#include <...> search starts here:\n /sdk/include/c++/v1\n"
            " /SDK With Spaces/Frameworks (framework directory)\nEnd of search list.\n"
        )
        self.assertEqual(
            paths,
            [
                "-isystem",
                "/sdk/include/c++/v1",
                "-iframework",
                "/SDK With Spaces/Frameworks",
            ],
        )
        with self.assertRaisesRegex(RuntimeError, "system include paths"):
            bazel_features.system_include_arguments("compiler failed")

    def test_iwyu_dependency_headers_take_precedence_over_sdk_headers(self) -> None:
        compiler = shutil.which("clang++") or shutil.which("g++")
        if compiler is None:
            raise unittest.SkipTest("A C++ compiler is required for header search")
        with tempfile.TemporaryDirectory(prefix="bazel includes ") as directory:
            root = Path(directory)
            sdk = root / "SDK With Spaces"
            dependency = root / "pinned dependency"
            for include, version in ((sdk, 1), (dependency, 2)):
                header = include / "libxml" / "parser.h"
                header.parent.mkdir(parents=True)
                header.write_text(f"#define XML_PARSER_VERSION {version}\n")
            (root / "src").mkdir()
            (root / "src" / "base.cpp").write_text("static_assert(true);\n")
            (root / "src" / "document.cpp").write_text(
                "#include <libxml/parser.h>\nstatic_assert(XML_PARSER_VERSION == 2);\n"
            )
            actions = []
            for source, includes in (
                ("src/base.cpp", [sdk]),
                ("src/document.cpp", [dependency, sdk]),
            ):
                arguments = [compiler, "-std=c++20", "-fsyntax-only", "-c", source]
                for include in includes:
                    arguments += ["-isystem", str(include)]
                actions.append({"mnemonic": "CppCompile", "arguments": arguments})
            build = mock.Mock(
                spec=bazel.BazelBuild,
                root=root,
                settings={"features": {"iwyu"}},
                targets=["//..."],
                options=SimpleNamespace(analysis_dir=root / "analysis", jobs=1),
                info=mock.Mock(return_value=str(root)),
                run=mock.Mock(
                    return_value=SimpleNamespace(
                        stdout=json.dumps({"actions": actions})
                    )
                ),
            )
            features = bazel_features.BazelFeatures(build)
            features.directory.mkdir()
            features.compiler = compiler
            # Use the compiler's real header lookup to exercise the IWYU command.
            features.tools = {"iwyu": compiler}
            with contextlib.redirect_stdout(io.StringIO()):
                features.analyze()

    @unittest.skipIf(os.name == "nt", "POSIX compiler launcher")
    def test_launcher_preserves_arguments_and_bypasses_dependencies_and_linking(
        self,
    ) -> None:
        with tempfile.TemporaryDirectory(prefix="bazel features ") as directory:
            root = Path(directory)
            log = root / "commands.log"
            compiler = (
                "#!" + sys.executable + "\nfrom pathlib import Path\n"
                "with Path(" + repr(str(log)) + ").open('a') as output:\n"
                "    output.write('compiler\\n')\n"
            )
            launcher = (
                "#!" + sys.executable + "\nimport os,sys\nfrom pathlib import Path\n"
                "with Path(" + repr(str(log)) + ").open('a') as output:\n"
                "    output.write('launcher\\n')\n"
                "os.execv(sys.argv[1], sys.argv[1:])\n"
            )
            for name in ("clang", "clang++", "icecc", "sccache"):
                path = root / name
                path.write_text(launcher if name in {"icecc", "sccache"} else compiler)
                path.chmod(0o755)
            build = mock.Mock(
                spec=bazel.BazelBuild,
                root=root,
                flags=[],
                settings={"compiler": "clang", "features": {"icecc", "sccache", "lto"}},
                actions={"build", "coverage"},
                options=SimpleNamespace(
                    analysis_dir=root / "analysis", sanitizer=None, jobs=1
                ),
            )
            with (
                mock.patch.object(
                    bazel_features,
                    "required_tool",
                    side_effect=lambda *names: str(root / names[0]),
                ),
                mock.patch.dict(os.environ, {"ICECC": "disable"}),
                contextlib.redirect_stdout(io.StringIO()) as messages,
            ):
                features = bazel_features.BazelFeatures(build)
                features.configure()
            self.assertIn("ICECC takes precedence", messages.getvalue())
            self.assertIn("LTO skipped", messages.getvalue())
            self.assertIn("--action_env=ICECC=disable", build.flags)
            self.assertFalse(
                any(flag.startswith("--copt=-flto") for flag in build.flags)
            )
            cc = next(
                flag.split("=", 2)[2]
                for flag in build.flags
                if flag.startswith("--repo_env=CC=")
            )
            cxx = next(
                flag.split("=", 2)[2]
                for flag in build.flags
                if flag.startswith("--repo_env=CXX=")
            )
            self.assertEqual(Path(cc).name, "clang")
            self.assertEqual(Path(cxx).name, "clang++")
            self.assertNotEqual(cc, cxx)
            subprocess.run(
                [cxx, "-c", "src/file with spaces.cpp", "-DVALUE=literal;$HOME"],
                check=True,
            )
            subprocess.run([cxx, "-c", "external/other.cpp"], check=True)
            subprocess.run([cxx, "object.o", "-o", "binary"], check=True)
            self.assertEqual(
                log.read_text().splitlines(),
                ["launcher", "compiler", "compiler", "compiler"],
            )

    def test_missing_tools_fail_before_running_a_build(self) -> None:
        with mock.patch.object(shutil, "which", return_value=None):
            with self.assertRaisesRegex(RuntimeError, "Required tool not found"):
                bazel_features.required_tool("clang-tidy")

    def test_genhtml_resolves_workspace_relative_sources_from_repository_root(
        self,
    ) -> None:
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            output = root / "bazel-out"
            coverage_dir = output / "_coverage"
            coverage_dir.mkdir(parents=True)
            build = mock.Mock(
                spec=bazel.BazelBuild,
                root=root,
                settings={"compiler": "clang", "test_output": "errors"},
                flags=[],
                info=mock.Mock(return_value=str(output)),
                llvm_tool=mock.Mock(return_value="/usr/bin/llvm-profdata"),
            )

            def run(action: str, _extra: list[str]) -> None:
                self.assertEqual(action, "coverage")
                (coverage_dir / "_coverage_report.dat").write_text(
                    "SF:Testing/Cxx/Test.cpp\nDA:1,1\nend_of_record\n"
                )

            build.run = mock.Mock(side_effect=run)
            with (
                mock.patch.object(shutil, "which", return_value="/usr/bin/genhtml"),
                mock.patch.object(subprocess, "run") as subprocess_run,
            ):
                bazel.BazelBuild.coverage(build)

            self.assertEqual(subprocess_run.call_args.kwargs["cwd"], root)


if __name__ == "__main__":
    unittest.main()
