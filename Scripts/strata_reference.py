# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""
Generate or verify offline C++ correctness fixtures using the real Strata JVM library.
"""

from __future__ import annotations

import argparse
import difflib
import os
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
FIXTURES = ROOT / "Testing" / "Reference" / "strata" / "fixtures"
FILES = (
    "day_counts.inc",
    "business_days.inc",
    "calendars.inc",
    "schedules.inc",
    "fx_schedules.inc",
)


def main() -> int:
    """Generate Strata reference fixtures or compare them with the checked-in files."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--check", action="store_true", help="Regenerate and fail on fixture drift"
    )
    parser.add_argument(
        "--offline", action="store_true", help="Use only cached Maven dependencies"
    )
    parser.add_argument(
        "--maven", default="mvn", help="Maven executable (default: mvn on PATH)"
    )
    parser.add_argument(
        "--java-home", type=Path, help="JDK 17+ home; otherwise use JAVA_HOME/PATH"
    )
    parser.add_argument(
        "--build-dir",
        type=Path,
        default=ROOT / "build-strata",
        help="Maven cache and build directory",
    )
    parser.add_argument(
        "--output-dir", type=Path, default=FIXTURES, help="Generated fixture directory"
    )
    args = parser.parse_args()
    maven = shutil.which(args.maven)
    if maven is None:
        return parser.error(f"Maven not found: {args.maven}. Supply --maven.")
    env = os.environ.copy()
    if args.java_home:
        env["JAVA_HOME"] = str(args.java_home.resolve())
        env["PATH"] = (
            str(args.java_home.resolve() / "bin") + os.pathsep + env.get("PATH", "")
        )
    build_dir = args.build_dir.resolve()
    build_dir.mkdir(parents=True, exist_ok=True)
    output_dir = args.output_dir.resolve()
    # Only replace checked-in files after the independent JVM process has succeeded.
    with tempfile.TemporaryDirectory(prefix="strata-reference-") as temporary:
        generated = Path(temporary)
        command = [
            maven,
            "--batch-mode",
            "--no-transfer-progress",
            "-q",
            "-f",
            str(ROOT / "Testing" / "Reference" / "strata" / "pom.xml"),
            f"-Dmaven.repo.local={build_dir / 'repository'}",
            f"-Dreference.build.directory={build_dir / 'target'}",
            f"-Dreference.output.directory={generated}",
            "compile",
            "exec:java",
        ]
        if args.offline:
            command.insert(1, "--offline")
        try:
            subprocess.run(command, env=env, check=True)
        except subprocess.CalledProcessError as error:
            return error.returncode
        drift = False
        for name in FILES:
            source = generated / name
            destination = output_dir / name
            if args.check:
                previous = destination.read_bytes() if destination.exists() else b""
                current = source.read_bytes()
                if previous != current:
                    drift = True
                    print(
                        "".join(
                            difflib.unified_diff(
                                previous.decode("utf-8", errors="replace").splitlines(
                                    keepends=True
                                ),
                                current.decode("utf-8").splitlines(keepends=True),
                                fromfile=str(destination),
                                tofile=f"regenerated/{name}",
                            )
                        )
                    )
            else:
                output_dir.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, destination)
        if args.check:
            print(
                "Reference fixtures differ"
                if drift
                else "Reference fixtures are reproducible"
            )
        else:
            print(f"Wrote Strata reference fixtures to {output_dir}")
        return int(drift)


if __name__ == "__main__":
    raise SystemExit(main())
