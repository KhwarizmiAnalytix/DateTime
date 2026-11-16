#!/usr/bin/env python3
"""Build and test DateTime with Bazel; compatible with Logging's action syntax."""

import argparse
import os
from pathlib import Path
import shlex
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]


def parser():
    result = argparse.ArgumentParser(description=__doc__)
    result.add_argument("action", nargs="?", default="config.build.test")
    result.add_argument("--target", default="//...")
    result.add_argument("--batch", action="store_true")
    result.add_argument("--output-root", type=Path)
    result.add_argument("--compilation-mode", choices=["dbg", "fastbuild", "opt"], default="dbg")
    result.add_argument("--cxx-standard", type=int, choices=[17, 20, 23], default=20)
    result.add_argument("--compiler", choices=["default", "clang", "gcc", "msvc"], default="default")
    result.add_argument("--linkage", choices=["static", "shared"], default="static")
    result.add_argument("--sanitizer", choices=["address", "undefined"])
    result.add_argument("--jobs", type=int, default=min(os.cpu_count() or 2, 8))
    result.add_argument("--install-prefix", type=Path)
    result.add_argument("--dry-run", action="store_true")
    return result


def commands(args, executable="bazel"):
    actions = args.action.split(".")
    if set(actions) - {"config", "build", "test", "coverage", "install", "clean"}:
        raise ValueError("Unknown Bazel action")
    if args.jobs < 1:
        raise ValueError("--jobs must be positive")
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
    options = ["--compilation_mode=" + args.compilation_mode, "--jobs=" + str(args.jobs), "--define=datetime_cxx_standard=" + str(args.cxx_standard), "--cxxopt=" + standard, "--host_cxxopt=" + standard, "--define=build_shared_libs=" + str(args.linkage == "shared").lower()]
    if args.sanitizer:
        options += ["--config=" + ("asan" if args.sanitizer == "address" else "ubsan")]
    for action in actions:
        if action == "config":
            # Bzlmod project: resolve module deps instead of legacy WORKSPACE sync
            yield startup + ["mod", "deps", "--lockfile_mode=update"]
        elif action == "clean":
            yield startup + ["clean"]
        elif action == "install":
            yield startup + ["run", "//:install"] + options + ["--", "--destdir=" + str(args.install_prefix.resolve())]
        else:
            yield startup + [action, args.target] + options


def main(argv=None):
    cli = parser()
    args = cli.parse_args(argv)
    executable = shutil.which("bazelisk") or shutil.which("bazel")
    if not executable and not args.dry_run:
        cli.error("Bazel or Bazelisk is required")
    try:
        planned = list(commands(args, executable or "bazel"))
    except ValueError as error:
        cli.error(str(error))
    environment = dict(os.environ)
    if args.compiler != "default":
        environment["CC"] = {"clang": "clang", "gcc": "gcc", "msvc": "cl"}[args.compiler]
        environment["CXX"] = {"clang": "clang++", "gcc": "g++", "msvc": "cl"}[args.compiler]
    for command in planned:
        print("Running:", shlex.join(command), flush=True)
        if not args.dry_run:
            subprocess.run(command, cwd=ROOT, env=environment, check=True)
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (subprocess.CalledProcessError, FileNotFoundError) as error:
        print(error, file=sys.stderr)
        sys.exit(getattr(error, "returncode", 1))
