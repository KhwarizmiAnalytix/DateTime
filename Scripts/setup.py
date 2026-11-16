#!/usr/bin/env python3
"""Configure, build, test, and install DateTime using Logging's dotted-action CLI."""

import argparse
import os
from pathlib import Path
import shlex
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
ACTIONS = {"config", "build", "test", "install", "clean", "coverage"}


def parser():
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument("action", nargs="?", default="config.build.test")
    result.add_argument("--source-dir", type=Path, default=ROOT)
    result.add_argument("--build-dir", type=Path, default=ROOT / "build")
    result.add_argument("--build-type", choices=["Debug", "Release", "RelWithDebInfo", "MinSizeRel"], default="Debug")
    result.add_argument("--generator", default="default")
    result.add_argument("--compiler", choices=["default", "clang", "gcc", "msvc"], default="default")
    result.add_argument("--cxx-standard", choices=[17, 20, 23], type=int, default=20)
    for name, default in [("testing", "ON"), ("examples", "OFF"), ("shared", "ON"), ("cache", "ON"), ("sanitizer", "OFF"), ("coverage", "OFF"), ("clangtidy", "OFF"), ("lto", "OFF")]:
        result.add_argument("--" + name, choices=["ON", "OFF"], default=default)
    result.add_argument("--sanitizer-types", default="address,undefined")
    result.add_argument("--install-prefix", type=Path)
    result.add_argument("--prefix-path")
    result.add_argument("--jobs", type=int, default=min(os.cpu_count() or 2, 8))
    result.add_argument("--test-filter", help="CTest test-name regular expression")
    result.add_argument("--target", help="Optional build target")
    result.add_argument("-D", dest="definitions", action="append", default=[], metavar="NAME=VALUE")
    result.add_argument("--dry-run", action="store_true")
    return result


def commands(args):
    actions = args.action.split(".")
    unknown = set(actions) - ACTIONS
    if unknown:
        raise ValueError("Unknown actions: " + ", ".join(sorted(unknown)))
    if args.jobs < 1:
        raise ValueError("--jobs must be positive")
    build = str(args.build_dir.resolve())
    for action in actions:
        if action == "config":
            command = ["cmake", "-S", str(args.source_dir.resolve()), "-B", build, "-DCMAKE_BUILD_TYPE=" + args.build_type, "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON", "-DDATETIME_CXX_STANDARD=" + str(args.cxx_standard), "-DBUILD_SHARED_LIBS=" + args.shared, "-DDATETIME_SANITIZER_TYPE=" + args.sanitizer_types]
            for name in ["testing", "examples", "cache", "sanitizer", "coverage", "clangtidy", "lto"]:
                command.append("-DDATETIME_ENABLE_" + name.upper() + "=" + getattr(args, name))
            if args.generator != "default":
                command += ["-G", args.generator]
            if args.compiler in {"clang", "gcc"}:
                command.append("-DCMAKE_CXX_COMPILER=" + ("clang++" if args.compiler == "clang" else "g++"))
            if args.compiler == "msvc":
                command.append("-DCMAKE_CXX_COMPILER=cl")
            if args.install_prefix:
                command.append("-DCMAKE_INSTALL_PREFIX=" + str(args.install_prefix.resolve()))
            if args.prefix_path:
                command.append("-DCMAKE_PREFIX_PATH=" + args.prefix_path)
            command += ["-D" + value for value in args.definitions]
        elif action in {"build", "clean"}:
            command = ["cmake", "--build", build, "--config", args.build_type, "--parallel", str(args.jobs)]
            if action == "clean" or args.target:
                command += ["--target", "clean" if action == "clean" else args.target]
        elif action == "test":
            command = ["ctest", "--test-dir", build, "-C", args.build_type, "--output-on-failure", "--no-tests=error"]
            if args.test_filter:
                command += ["-R", args.test_filter]
        elif action == "install":
            command = ["cmake", "--install", build, "--config", args.build_type]
            if args.install_prefix:
                command += ["--prefix", str(args.install_prefix.resolve())]
        else:
            command = [sys.executable, str(ROOT / "Scripts/coverage.py"), "--build-dir", build]
        yield command


def main(argv=None):
    cli = parser()
    args = cli.parse_args(argv)
    try:
        planned = list(commands(args))
    except ValueError as error:
        cli.error(str(error))
    for command in planned:
        print("Running:", shlex.join(command), flush=True)
        if not args.dry_run:
            subprocess.run(command, check=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (subprocess.CalledProcessError, FileNotFoundError) as error:
        print(error, file=sys.stderr)
        sys.exit(getattr(error, "returncode", 1))
