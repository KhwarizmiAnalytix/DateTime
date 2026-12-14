# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Regression tests for setup argument handling and subprocess boundaries."""

import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]


def load(name):
    spec = importlib.util.spec_from_file_location(
        name, ROOT / "Scripts" / (name + ".py")
    )
    module = importlib.util.module_from_spec(spec)
    with mock.patch.object(sys, "path", [str(ROOT / "Scripts"), *sys.path]):
        spec.loader.exec_module(module)
    return module


class SetupTests(unittest.TestCase):
    def test_cmake_preserves_paths_with_spaces_and_literal_definitions(self) -> None:
        module = load("setup")
        args = module.parser().parse_args(
            [
                "config.build.test",
                "--build-dir=build with spaces",
                "-DVALUE=literal;$HOME",
            ]
        )
        commands = list(module.commands(args))
        self.assertIn(str(Path("build with spaces").resolve()), commands[0])
        self.assertIn("-DVALUE=literal;$HOME", commands[0])
        self.assertEqual(commands[1][0:2], ["cmake", "--build"])
        self.assertEqual(commands[2][0], "ctest")

    def test_feature_tokens_set_flags_and_scope_cppcheck(self) -> None:
        module = load("setup")
        args = module.parser().parse_args(
            ["config.build.test.clangtidy.iwyu.cppcheck.coverage.ICECC.SCCACHE.lto"]
        )
        commands = list(module.commands(args))
        for feature in ("CLANGTIDY", "IWYU", "COVERAGE", "ICECC", "LTO"):
            self.assertIn("-DDATETIME_ENABLE_" + feature + "=ON", commands[0])
        self.assertIn("-DDATETIME_CACHE_BACKEND=sccache", commands[0])
        self.assertEqual(commands[2][0], "cppcheck")
        self.assertIn(
            "--project=" + str(args.build_dir.resolve() / "compile_commands.json"),
            commands[2],
        )
        self.assertEqual(commands[3][0], "ctest")
        self.assertEqual(commands[4][1], str(ROOT / "Scripts/coverage.py"))

    def test_action_order_and_standalone_coverage_are_preserved(self) -> None:
        module = load("setup")
        commands = list(
            module.commands(module.parser().parse_args(["clean.config.build"]))
        )
        self.assertEqual(commands[0][-2:], ["--target", "clean"])
        self.assertIn("-S", commands[1])
        coverage = list(module.commands(module.parser().parse_args(["coverage"])))
        self.assertEqual(coverage[0][1], str(ROOT / "Scripts/coverage.py"))

    def test_invalid_action_is_rejected_before_any_command(self) -> None:
        module = load("setup")
        with self.assertRaises(ValueError):
            list(module.commands(module.parser().parse_args(["build.unknown"])))

    def test_bazel_startup_flags_precede_command(self) -> None:
        module = load("setup_bazel")
        args = module.parser().parse_args(
            [
                "build.test",
                "--batch",
                "--output-root=output with spaces",
                "--linkage=shared",
                "--cxx-standard=17",
            ]
        )
        commands = list(module.commands(args))
        self.assertEqual(commands[0][1], "--batch")
        self.assertTrue(commands[0][2].startswith("--output_user_root="))
        self.assertEqual(commands[0][3], "build")
        self.assertIn("--define=build_shared_libs=true", commands[1])
        self.assertIn("--define=datetime_cxx_standard=17", commands[1])

    def test_named_options_override_logging_style_shortcuts(self) -> None:
        module = load("setup")
        args = module.parser().parse_args(
            [
                "config.release.ninja.gcc.static.cxx17.sccache",
                "--compiler=clang",
                "--build-type=Debug",
                "--shared=ON",
                "--cache-backend=none",
                "--cxx-standard=23",
            ]
        )
        command = list(module.commands(args))[0]
        for definition in [
            "-DCMAKE_BUILD_TYPE=Debug",
            "-DCMAKE_CXX_COMPILER=clang++",
            "-DBUILD_SHARED_LIBS=ON",
            "-DDATETIME_CACHE_BACKEND=none",
            "-DDATETIME_CXX_STANDARD=23",
        ]:
            self.assertIn(definition, command)
        self.assertEqual(command[command.index("-G") + 1], "Ninja")

    def test_bazel_multiple_targets_and_strict_lockfile(self) -> None:
        module = load("setup_bazel")
        args = module.parser().parse_args(
            [
                "build.test.release.clang.shared.cxx23",
                "--target=//:DateTime",
                "--target=//Testing/Cxx:DateTimeCxxTests",
                "--test-output=all",
            ]
        )
        commands = list(module.commands(args))
        self.assertIn("--lockfile_mode=error", commands[0])
        self.assertIn("--compilation_mode=opt", commands[0])
        self.assertIn("--repo_env=CXX=clang++", commands[0])
        self.assertEqual(
            commands[0][-2:], ["//:DateTime", "//Testing/Cxx:DateTimeCxxTests"]
        )
        self.assertIn("--test_output=all", commands[1])

    def test_relocated_cache_is_rejected_without_touching_files(self) -> None:
        load("setup")
        from helpers.datetime_cli import check_cache, preserve_build

        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "source"
            build = source / "build"
            build.mkdir(parents=True)
            cache = build / "CMakeCache.txt"
            original = "CMAKE_HOME_DIRECTORY:INTERNAL=/old/source\n"
            cache.write_text(original)
            with self.assertRaisesRegex(ValueError, "another checkout"):
                check_cache(source, build)
            self.assertEqual(cache.read_text(), original)
            preserve_build(build, source)
            backups = list((source / ".build-backups").glob("build-*"))
            self.assertEqual(len(backups), 1)
            self.assertEqual((backups[0] / "CMakeCache.txt").read_text(), original)
            with self.assertRaises(ValueError):
                preserve_build(source, source)

    def test_dry_run_never_moves_a_relocated_build(self) -> None:
        module = load("setup")
        with mock.patch("helpers.cmake.preserve_build") as preserve:
            module.main(["cleanbuild.config", "--dry-run"])
        preserve.assert_not_called()

    def test_binding_and_bindings_select_the_same_action(self) -> None:
        module = load("setup")
        self.assertIn("bindings", module.parse_args(["config.build.binding"]))
        command = list(
            module.commands(module.parser().parse_args(["config.build.binding"]))
        )[0]
        self.assertIn("-DDATETIME_ENABLE_BINDINGS=ON", command)

        load("setup_bazel")
        from helpers.bazel import parse_arguments

        for token in ("binding", "bindings"):
            self.assertEqual(parse_arguments([token])[2], {"bindings"})

    def test_binding_flags_come_from_this_repository_only(self) -> None:
        load("setup_bazel")
        from helpers.bazel_bindings import compile_flags

        graph = {
            "targets": [
                {"id": 1, "label": "//:library"},
                {"id": 2, "label": "@@other+//:library"},
            ],
            "actions": [
                {
                    "targetId": 1,
                    "arguments": ["cl", "/Iinclude", "/external:I", "dep", "/DA=1"],
                },
                {"targetId": 1, "arguments": ["cc", "-isystem", "system", "-DB"]},
                {"targetId": 2, "arguments": ["cc", "-Iprivate", "-DPRIVATE"]},
            ],
        }
        self.assertEqual(
            compile_flags(graph), (["include", "dep", "system"], ["A=1", "B"])
        )

    def test_lint_is_available_from_both_build_helpers(self) -> None:
        for backend in ["setup", "setup_bazel"]:
            module = load(backend)
            command = list(module.commands(module.parser().parse_args(["lint"])))[0]
            self.assertEqual(command[1], str(ROOT / "Scripts/lint.py"))

    def test_every_boolean_cmake_option_has_a_definition(self) -> None:
        module = load("setup")
        from helpers.options import BOOLEAN_OPTIONS

        options = ["--" + name + "=OFF" for name in BOOLEAN_OPTIONS]
        command = list(
            module.commands(module.parser().parse_args(["config", *options]))
        )[0]
        for name in BOOLEAN_OPTIONS:
            key = (
                "BUILD_SHARED_LIBS"
                if name == "shared"
                else "DATETIME_ENABLE_" + name.upper()
            )
            self.assertIn("-D" + key + "=OFF", command)

    def test_bazel_install_requires_explicit_destination(self) -> None:
        module = load("setup_bazel")
        args = module.parser().parse_args(["install"])
        with self.assertRaises(ValueError):
            list(module.commands(args))


if __name__ == "__main__":
    unittest.main()
