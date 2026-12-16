# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Verify a relocated CMake installation or Bazel package with a real consumer."""

import argparse
import os
import shutil
import subprocess
import tarfile
import tempfile
from pathlib import Path
from typing import Any, Sequence

ROOT = Path(__file__).resolve().parents[2]


def run(command: Sequence[object], **kwargs: Any) -> None:
    print("Running:", subprocess.list2cmdline(list(map(str, command))), flush=True)
    subprocess.run(list(map(str, command)), check=True, **kwargs)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    inputs = parser.add_mutually_exclusive_group(required=True)
    inputs.add_argument("--build-dir", type=Path)
    inputs.add_argument("--package", type=Path)
    parser.add_argument(
        "--config", help="Configuration; defaults to the build's CMAKE_BUILD_TYPE"
    )
    args = parser.parse_args()
    configuration = args.config or "Release"
    if args.build_dir and not args.config:
        for line in (args.build_dir / "CMakeCache.txt").read_text().splitlines():
            if line.startswith("CMAKE_BUILD_TYPE:STRING=") and line.split("=", 1)[1]:
                configuration = line.split("=", 1)[1]
    with tempfile.TemporaryDirectory(prefix="datetime-consumer-") as directory:
        work = Path(directory)
        original = work / "installation-original"
        if args.build_dir:
            run(
                [
                    "cmake",
                    "--install",
                    args.build_dir.resolve(),
                    "--config",
                    configuration,
                    "--prefix",
                    original,
                ]
            )
        else:
            original.mkdir()
            with tarfile.open(args.package) as archive:
                archive.extractall(original, filter="data")
        prefix = work / "installation-relocated"
        original.rename(prefix)
        consumer = work / "consumer"
        shutil.copytree(ROOT / "Examples/FindPackageExample", consumer)
        build = work / "consumer-build"
        run(
            [
                "cmake",
                "-S",
                consumer,
                "-B",
                build,
                "-DCMAKE_BUILD_TYPE=" + configuration,
                "-DCMAKE_PREFIX_PATH=" + str(prefix),
            ]
        )
        run(["cmake", "--build", build, "--config", configuration])
        environment = dict(os.environ)
        environment["PATH"] = (
            str(prefix / "bin") + os.pathsep + environment.get("PATH", "")
        )
        run(
            [
                "ctest",
                "--test-dir",
                build,
                "-C",
                configuration,
                "--output-on-failure",
                "--no-tests=error",
            ],
            env=environment,
        )


if __name__ == "__main__":
    main()
