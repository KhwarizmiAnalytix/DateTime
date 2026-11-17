#!/usr/bin/env python3
"""Run DateTime's Logging-style lintrunner configuration."""

import argparse
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--init", action="store_true", help="Initialize selected linter tools")
    parser.add_argument("--all-files", action="store_true")
    parser.add_argument("--take", help="Comma-separated linter codes")
    parser.add_argument("--apply-patches", action="store_true")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("paths", nargs="*")
    args = parser.parse_args(argv)
    binary = shutil.which("lintrunner")
    if not binary and not args.dry_run:
        parser.error(
            "lintrunner is missing; install requirements-lint.txt in a virtual environment"
        )
    command = [binary or "lintrunner"]
    if args.take:
        command += ["--take", args.take]
    if args.init:
        command.append("init")
    else:
        if args.all_files:
            command.append("--all-files")
        if args.apply_patches:
            command.append("--apply-patches")
        command += args.paths
    print("Running:", subprocess.list2cmdline(command), flush=True)
    if args.dry_run:
        return 0
    return subprocess.run(command, cwd=ROOT, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
