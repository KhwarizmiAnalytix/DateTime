# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Build and test DateTime with Bazel; compatible with Logging's action syntax."""

import argparse
import os
import shutil
from pathlib import Path
from typing import Iterator, Optional

from .architecture import add_bits, bazel_flags
from .datetime_cli import lint_command, normalize, run_commands


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    result.add_argument("action", nargs="?", default="config.build.test")
    result.add_argument(
        "--target", action="append", help="Repeat for multiple Bazel targets"
    )
    add_bits(result)
    result.add_argument("--batch", action="store_true")
    result.add_argument("--output-root", type=Path)
    result.add_argument(
        "--compilation-mode", choices=["dbg", "fastbuild", "opt"], default=None
    )
    result.add_argument("--cxx-standard", type=int, choices=[17, 20, 23], default=None)
    result.add_argument(
        "--compiler", choices=["default", "clang", "gcc", "msvc"], default=None
    )
    result.add_argument("--linkage", choices=["static", "shared"], default=None)
    result.add_argument("--sanitizer", choices=["address", "undefined"])
    result.add_argument(
        "--jobs", "--parallel", type=int, default=min(os.cpu_count() or 2, 8)
    )
    result.add_argument(
        "--test-output",
        choices=["errors", "all", "summary", "streamed"],
        default="errors",
    )
    result.add_argument(
        "--lockfile-mode", choices=["error", "update", "off"], default="error"
    )
    result.add_argument("--install-prefix", type=Path)
    result.add_argument("--dry-run", action="store_true")
    return result


def commands(
    args: argparse.Namespace, executable: str = "bazel"
) -> Iterator[list[str]]:
    args, actions, _ = normalize(args, "bazel")
    if "install" in actions and not args.install_prefix:
        raise ValueError("install requires --install-prefix")
    startup = [executable]
    if args.batch:
        startup += ["--batch"]
    if args.output_root:
        startup += ["--output_user_root=" + str(args.output_root.resolve())]
    standard = ("/std:c++" if os.name == "nt" else "-std=c++") + str(args.cxx_standard)
    if os.name == "nt" and args.cxx_standard == 23:
        standard = "/std:c++latest"
    options = [
        *bazel_flags(args.bits),
        "--lockfile_mode=" + args.lockfile_mode,
        "--compilation_mode=" + args.compilation_mode,
        "--jobs=" + str(args.jobs),
        "--define=datetime_cxx_standard=" + str(args.cxx_standard),
        "--cxxopt=" + standard,
        "--host_cxxopt=" + standard,
        "--define=build_shared_libs=" + str(args.linkage == "shared").lower(),
    ]
    if args.output_root:
        options += [
            "--symlink_prefix=" + str(args.output_root.resolve() / "links") + "/"
        ]
    if args.compiler != "default":
        compiler = {
            "clang": ("clang", "clang++"),
            "gcc": ("gcc", "g++"),
            "msvc": ("cl", "cl"),
        }[args.compiler]
        options += ["--repo_env=CC=" + compiler[0], "--repo_env=CXX=" + compiler[1]]
    if args.sanitizer:
        options += ["--config=" + ("asan" if args.sanitizer == "address" else "ubsan")]
    for action in actions:
        if action in {"lint", "lint-init"}:
            yield lint_command(action == "lint-init")
        elif action == "config":
            # Bzlmod project: resolve module deps instead of legacy WORKSPACE sync
            yield startup + ["mod", "deps", "--lockfile_mode=" + args.lockfile_mode]
        elif action == "clean":
            yield startup + ["clean"]
        elif action == "install":
            yield (
                startup
                + ["run", "//:install"]
                + options
                + ["--", "--destdir=" + str(args.install_prefix.resolve())]
            )
        else:
            extra = (
                ["--test_output=" + args.test_output]
                if action in {"test", "coverage"}
                else []
            )
            yield startup + [action] + options + extra + (args.target or ["//..."])


def main(argv: Optional[list[str]] = None) -> int:
    cli = parser()
    args = cli.parse_args(argv)
    executable = shutil.which("bazelisk") or shutil.which("bazel")
    try:
        args, actions, _ = normalize(args, "bazel")
    except ValueError as error:
        return cli.error(str(error))
    if (
        not executable
        and not args.dry_run
        and any(a not in {"lint", "lint-init"} for a in actions)
    ):
        cli.error("Bazel or Bazelisk is required")
    try:
        planned = list(commands(args, executable or "bazel"))
    except ValueError as error:
        return cli.error(str(error))
    args, _, _ = normalize(args, "bazel")
    environment = dict(os.environ)
    if args.compiler != "default":
        environment["CC"] = {"clang": "clang", "gcc": "gcc", "msvc": "cl"}[
            args.compiler
        ]
        environment["CXX"] = {"clang": "clang++", "gcc": "g++", "msvc": "cl"}[
            args.compiler
        ]
    run_commands(planned, args.dry_run, environment)
    return 0
