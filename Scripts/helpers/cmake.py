# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Configure, build, test, and install DateTime using Logging's dotted-action CLI."""

import argparse
import os
import sys
from pathlib import Path
from typing import Iterator, Optional

from .architecture import add_bits, build_directory, cmake_flags
from .datetime_cli import (
    boolean,
    build_type,
    check_cache,
    lint_command,
    normalize,
    preserve_build,
    ROOT,
    run_commands,
)
from .languages import add_languages, build_targets, configure_languages, test_labels
from .options import BOOLEAN_OPTIONS


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    result.add_argument(
        "action",
        nargs="?",
        default="config.build.test",
        help=(
            "Dot-separated actions and feature tokens, "
            "e.g. config.build.test.clangtidy.iwyu.lto"
        ),
    )
    result.add_argument("--source-dir", type=Path, default=ROOT)
    add_bits(result)
    add_languages(result)
    result.add_argument("--build-dir", type=Path)
    result.add_argument(
        "--build-type",
        type=build_type,
        choices=["Debug", "Release", "RelWithDebInfo", "MinSizeRel"],
        default=None,
    )
    result.add_argument("--generator")
    result.add_argument(
        "--compiler", choices=["default", "clang", "clang-cl", "gcc", "msvc"]
    )
    result.add_argument("--cxx-standard", choices=[17, 20, 23], type=int)
    for name in BOOLEAN_OPTIONS:
        result.add_argument("--" + name, type=boolean)
    result.add_argument(
        "--cache-backend",
        choices=["none", "auto", "ccache", "sccache", "buildcache"],
        help="Compiler cache backend: none, auto, ccache, sccache, buildcache",
    )
    result.add_argument("--lto-mode", choices=["off", "thin", "full", "ipo", "auto"])
    result.add_argument("--sanitizer-types", default="address,undefined")
    result.add_argument("--install-prefix", type=Path)
    result.add_argument("--prefix-path")
    result.add_argument(
        "--jobs", "--parallel", type=int, default=min(os.cpu_count() or 2, 8)
    )
    result.add_argument("--test-filter", help="CTest test-name regular expression")
    result.add_argument("--test-label", help="CTest label regular expression")
    result.add_argument("--target", help="Optional build target")
    result.add_argument(
        "-D", dest="definitions", action="append", default=[], metavar="NAME=VALUE"
    )
    result.add_argument("--dry-run", action="store_true")
    return result


def commands(args: argparse.Namespace) -> Iterator[list[str]]:
    """Yield CMake and test commands in the requested execution order."""
    args.build_dir = args.build_dir or build_directory(ROOT, args.bits, "build")
    language_flags = configure_languages(args, args.action.lower().split("."))
    args, actions, features = normalize(args, "cmake")
    if args.bits:
        if args.generator == "default":
            args.generator = "Ninja"
        if args.compiler == "default":
            args.compiler = "clang-cl"
    build = str(args.build_dir.resolve())

    if not actions and features == {"coverage"}:
        yield [sys.executable, str(ROOT / "Scripts/coverage.py"), "--build-dir", build]

    for action in actions:
        if action in {"lint", "lint-init"}:
            yield lint_command(action == "lint-init")
        elif action == "cleanbuild":
            yield [
                sys.executable,
                str(ROOT / "Scripts/setup.py"),
                "cleanbuild",
                "--build-dir",
                build,
                "--source-dir",
                str(args.source_dir.resolve()),
            ]
        elif action == "config":
            command = [
                "cmake",
                "-S",
                str(args.source_dir.resolve()),
                "-B",
                build,
                "-DCMAKE_BUILD_TYPE=" + args.build_type,
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                "-DDATETIME_CXX_STANDARD=" + str(args.cxx_standard),
                "-DBUILD_SHARED_LIBS=" + args.shared,
                "-DDATETIME_SANITIZER_TYPE=" + args.sanitizer_types,
            ]
            for name in BOOLEAN_OPTIONS:
                if name == "shared":
                    continue
                command.append(
                    "-DDATETIME_ENABLE_" + name.upper() + "=" + getattr(args, name)
                )
            cache_backend = args.cache_backend
            command.append("-DDATETIME_CACHE_BACKEND=" + cache_backend)
            command.append(
                "-DDATETIME_LTO_MODE="
                + (args.lto_mode or ("auto" if args.lto == "ON" else "off"))
            )
            if args.generator != "default":
                command += ["-G", args.generator]
            command += cmake_flags(args.bits, args.generator, args.compiler)
            if args.compiler == "clang-cl":
                if args.generator.startswith("Visual Studio"):
                    command += ["-T", "ClangCL"]
                else:
                    command += [
                        "-DCMAKE_C_COMPILER=clang-cl",
                        "-DCMAKE_CXX_COMPILER=clang-cl",
                    ]
            if args.compiler in {"clang", "gcc"}:
                command.append(
                    "-DCMAKE_CXX_COMPILER="
                    + ("clang++" if args.compiler == "clang" else "g++")
                )
            if args.compiler == "msvc":
                command.append("-DCMAKE_CXX_COMPILER=cl")
            if args.install_prefix:
                command.append(
                    "-DCMAKE_INSTALL_PREFIX=" + str(args.install_prefix.resolve())
                )
            if args.prefix_path:
                command.append("-DCMAKE_PREFIX_PATH=" + args.prefix_path)
            command += language_flags
            command += ["-D" + value for value in args.definitions]
            yield command

        elif action in {"build", "clean"}:
            command = [
                "cmake",
                "--build",
                build,
                "--config",
                args.build_type,
                "--parallel",
                str(args.jobs),
            ]
            if action == "clean" or args.target:
                command += ["--target", "clean" if action == "clean" else args.target]
            elif targets := build_targets(args.languages, actions):
                command += ["--target", *targets]
            yield command
            if action == "build" and "cppcheck" in features:
                yield _cppcheck_command(args.source_dir, args.build_dir)

        elif action == "test":
            command = [
                "ctest",
                "--test-dir",
                build,
                "-C",
                args.build_type,
                "--output-on-failure",
                "--no-tests=error",
            ]
            if args.test_filter:
                command += ["-R", args.test_filter]
            if args.test_label:
                command += ["-L", args.test_label]
            command += test_labels(args.languages)
            yield command
            if "coverage" in features or args.coverage == "ON":
                yield [
                    sys.executable,
                    str(ROOT / "Scripts/coverage.py"),
                    "--build-dir",
                    build,
                ]

        elif action == "install":
            command = ["cmake", "--install", build, "--config", args.build_type]
            if args.install_prefix:
                command += ["--prefix", str(args.install_prefix.resolve())]
            yield command


def _cppcheck_command(source_dir: Path, build_dir: Path) -> list[str]:
    return [
        "cppcheck",
        "--enable=warning,performance,portability",
        "--error-exitcode=1",
        "--check-level=exhaustive",
        "--suppress=missingIncludeSystem",
        "--project=" + str(build_dir.resolve() / "compile_commands.json"),
        "-i" + str(source_dir.resolve() / "Testing"),
        "-i" + str(build_dir.resolve() / "_deps"),
    ]


def main(argv: Optional[list[str]] = None) -> int:
    cli = parser()
    args = cli.parse_args(argv)
    try:
        planned = list(commands(args))
    except ValueError as error:
        return cli.error(str(error))
    try:
        _, actions, _ = normalize(args, "cmake")
        if not args.dry_run:
            if "cleanbuild" in actions:
                if actions[0] != "cleanbuild":
                    raise ValueError("cleanbuild must precede config/build/test")
                preserve_build(args.build_dir, args.source_dir)
            if "config" in actions:
                check_cache(args.source_dir, args.build_dir)
        # cleanbuild was handled in-process so planning and dry runs stay side-effect
        # free.
        planned = [
            command
            for command in planned
            if not (
                len(command) > 2
                and command[1] == str(ROOT / "Scripts/setup.py")
                and command[2] == "cleanbuild"
            )
        ]
        run_commands(planned, args.dry_run)
    except ValueError as error:
        return cli.error(str(error))
    return 0
