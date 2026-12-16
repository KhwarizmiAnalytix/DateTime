# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Create LLVM LCOV and HTML reports from a coverage-enabled DateTime test run."""

import argparse
import shutil
import subprocess
from pathlib import Path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--build-dir", type=Path, default=Path(__file__).resolve().parents[1] / "build"
    )
    args = parser.parse_args()
    build = args.build_dir.resolve()
    profiles = sorted((build / "coverage").glob("*.profraw"))
    if not profiles:
        parser.error(
            "No LLVM profiles found; configure with --coverage=ON and run test first"
        )
    tools: dict[str, str] = {}
    for tool in ["llvm-profdata", "llvm-cov"]:
        executable = shutil.which(tool)
        if executable is None:
            parser.error(
                tool + " is required; use the version matching your Clang compiler"
            )
            return
        tools[tool] = executable
    report = build / "coverage_report"
    report.mkdir(exist_ok=True)
    merged = report / "datetime.profdata"
    subprocess.run(
        [
            tools["llvm-profdata"],
            "merge",
            "-sparse",
            *map(str, profiles),
            "-o",
            str(merged),
        ],
        check=True,
    )
    binaries = list(build.rglob("DateTimeCxxTests"))
    if not binaries:
        parser.error("DateTimeCxxTests executable not found")
    libraries = list(build.glob("**/libDateTime.so")) + list(
        build.glob("**/libDateTime.dylib")
    )
    options = [
        str(binaries[0]),
        "-instr-profile=" + str(merged),
        "-ignore-filename-regex=(/Testing/|/ThirdParty/|/_deps/|/usr/|/opt/)",
    ]
    if libraries:
        options += ["-object", str(libraries[0])]
    with (report / "datetime.lcov").open("w") as output:
        subprocess.run(
            [tools["llvm-cov"], "export", *options, "-format=lcov"],
            stdout=output,
            check=True,
        )
    subprocess.run(
        [
            tools["llvm-cov"],
            "show",
            *options,
            "-format=html",
            "-output-dir=" + str(report / "html"),
        ],
        check=True,
    )
    print("Coverage:", report)


if __name__ == "__main__":
    main()
