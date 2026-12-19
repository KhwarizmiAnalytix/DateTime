# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Regression tests for setup argument handling and subprocess boundaries."""

import importlib.util
import sys
import tempfile
import unittest
from pathlib import Path
from types import ModuleType
from unittest import mock

ROOT = Path(__file__).resolve().parents[2]


def load(name: str) -> ModuleType:
    spec = importlib.util.spec_from_file_location(
        name, ROOT / "Scripts" / (name + ".py")
    )
    if spec is None or spec.loader is None:
        raise ImportError(name)
    module = importlib.util.module_from_spec(spec)
    with mock.patch.object(sys, "path", [str(ROOT / "Scripts"), *sys.path]):
        spec.loader.exec_module(module)
    return module


class SetupTests(unittest.TestCase):
    """Exercise build arguments, cache validation and subprocess failures."""

    @mock.patch.object(sys, "platform", "win32")
    def test_windows_target_width(self) -> None:
        cmake = load("setup")
        bazel = load("setup_bazel")
        from helpers.bazel import BazelBuild

        for bits, arch, cpu, vs in [
            ("32", "x86", "i686", "Win32"),
            ("64", "x64", "x86_64", "x64"),
        ]:
            with self.subTest(bits=bits):
                options = ["--bits", bits]
                args = cmake.parser().parse_args(["config.build", *options])
                config, build = cmake.commands(args)
                self.assertIn(str(ROOT / ("build-" + arch)), build)
                for lang in ("C", "CXX"):
                    self.assertIn(
                        f"-DCMAKE_{lang}_COMPILER_TARGET={cpu}-pc-windows-msvc", config
                    )
                args = cmake.parser().parse_args(
                    ["config", *options, "--generator", "Visual Studio 18 2026"]
                )
                config = next(cmake.commands(args))
                self.assertEqual(config[config.index("-A") + 1], vs)
                self.assertFalse(any("_COMPILER_TARGET=" in arg for arg in config))

                args = bazel.parser().parse_args(["build.test", *options])
                with mock.patch("shutil.which", return_value="bazel"):
                    flags = BazelBuild(["build.test", *options]).flags
                for command in [flags, *bazel.commands(args)]:
                    self.assertIn("--platforms=//bazel:windows_" + arch, command)
                    self.assertEqual(
                        any(s.startswith("--extra_toolchains=") for s in command),
                        bits == "32",
                    )

    def test_reject_wrong_width_cache(self) -> None:
        load("setup")
        from helpers.architecture import check_target

        with tempfile.TemporaryDirectory() as temp:
            build = Path(temp)
            info = build / "CMakeFiles/4.2/CMakeCXXCompiler.cmake"
            info.parent.mkdir(parents=True)
            info.write_text('set(CMAKE_CXX_SIZEOF_DATA_PTR "4")', encoding="utf-8")
            check_target(build, 32, "Visual Studio 18 2026", "msvc")
            with self.assertRaisesRegex(ValueError, "build-dir"):
                check_target(build, 64, "Visual Studio 18 2026", "msvc")

    def test_bits_are_opt_in(self) -> None:
        for name in ("setup", "setup_bazel"):
            module = load(name)
            command = next(module.commands(module.parser().parse_args(["build"])))
            self.assertFalse(
                any(s.startswith("--platforms=") or "build-x" in s for s in command)
            )
            with mock.patch("sys.stderr"), self.assertRaises(SystemExit):
                module.parser().parse_args(["build", "--bits", "16"])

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

    def test_language_selection_matches_dry_run_and_execution(self) -> None:
        module = load("setup")
        for flags, bindings, cxx, label in [
            (["--python"], "python", "OFF", "^python$"),
            (["--java"], "java", "OFF", "^java$"),
            (["--excel"], "excel", "OFF", "^excel$"),
            (["--cxx"], "", "ON", "^Unit$"),
            (
                ["--java", "--cxx", "--python", "--java"],
                "python;java",
                "ON",
                "^(Unit|python|java)$",
            ),
        ]:
            with self.subTest(flags=flags), tempfile.TemporaryDirectory() as build:
                args = ["config.build.bindings.test", "--build-dir", build, *flags]
                planned = list(module.commands(module.parser().parse_args(args)))
                with mock.patch.object(module.cli_helper, "_run") as run:
                    status = module.cli_helper.dispatch(
                        args,
                        ROOT,
                        module.DateTimeFlags,
                        module.DateTimeConfiguration,
                        module.parse_args,
                    )
                self.assertEqual(status, 0)
                for config, _, test in (
                    planned,
                    [c.args[0] for c in run.call_args_list],
                ):
                    self.assertIn("-DDATETIME_ENABLE_CXX_TESTS=" + cxx, config)
                    self.assertIn("-DDATETIME_ENABLE_TESTING=ON", config)
                    self.assertIn(
                        "-DDATETIME_ENABLE_BINDINGS=" + ("ON" if bindings else "OFF"),
                        config,
                    )
                    self.assertEqual(
                        [
                            d
                            for d in config
                            if d.startswith("-DDATETIME_BINDINGS_LANGUAGES=")
                        ],
                        ["-DDATETIME_BINDINGS_LANGUAGES=" + bindings]
                        if bindings
                        else [],
                    )
                    self.assertEqual(test[-2:], ["-L", label])

    def test_existing_build_language_filters_preserve_test_options(self) -> None:
        module = load("setup")
        args = module.parser().parse_args(
            [
                "build.test",
                "--excel",
                "--java",
                "--test-filter=bindings",
                "--test-label=bindings",
            ]
        )
        build, test = module.commands(args)
        self.assertEqual(
            build[-3:], ["--target", "DateTime_java_tests", "DateTime_excel"]
        )
        self.assertEqual(
            test[-6:], ["-R", "bindings", "-L", "bindings", "-L", "^(java|excel)$"]
        )
        unfiltered = list(module.commands(module.parser().parse_args(["test"])))[0]
        self.assertNotIn("-L", unfiltered)

    def test_unsupported_or_inconsistent_language_requests_fail_early(self) -> None:
        module = load("setup")
        for flags in [
            ["--python", "--bindings=OFF"],
            ["--java", "--testing=OFF"],
        ]:
            with self.subTest(flags=flags), self.assertRaises(ValueError):
                list(
                    module.commands(
                        module.parser().parse_args(["config.build.test", *flags])
                    )
                )

    def test_csharp_is_a_cmake_binding_and_not_a_bazel_one(self) -> None:
        module = load("setup")
        configured = module.parser().parse_args(["config.test", "--csharp", "--java"])
        config = list(module.commands(configured))[0]
        self.assertIn("-DDATETIME_BINDINGS_LANGUAGES=java;csharp", config)
        built = module.parser().parse_args(["build.test", "--csharp", "--java"])
        build, test = module.commands(built)
        self.assertEqual(
            build[-3:], ["--target", "DateTime_java_tests", "DateTime_csharp_tests"]
        )
        self.assertEqual(test[-2:], ["-L", "^(java|csharp)$"])
        load("setup_bazel")
        from helpers.bazel import parse_arguments

        with self.assertRaises(SystemExit):
            parse_arguments(["build.bindings", "--csharp"])

    def test_bazel_languages_select_generation_and_keep_native_tests_separate(
        self,
    ) -> None:
        load("setup_bazel")
        from helpers.bazel import parse_arguments
        from helpers.bazel_bindings import generate

        self.assertEqual(
            parse_arguments(["build.bindings.test", "--cxx"])[2], {"build", "test"}
        )
        with mock.patch("sys.stderr"), self.assertRaises(SystemExit):
            parse_arguments(["test", "--python"])
        with tempfile.TemporaryDirectory() as out:
            build = mock.Mock(root=ROOT, settings={"standard": "20"})
            build.options = parse_arguments(
                ["bindings", "--java", "--bindings-dir", out]
            )[0]
            build.run.return_value.stdout = "{}"
            build.info.return_value = out
            with (
                mock.patch(
                    "helpers.bazel_bindings.compile_flags",
                    return_value=(["include"], []),
                ),
                mock.patch("helpers.bazel_bindings.xsigma_bind") as generate_command,
            ):
                generate(build)
            parse, java, capi = generate_command.call_args_list
            self.assertIn("--languages=java", parse.args)
            self.assertIn(f"--config={ROOT / 'bindings' / 'xbind.toml'}", parse.args)
            self.assertEqual([call.args[4] for call in (java, capi)], ["java", "capi"])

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
