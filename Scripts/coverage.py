#!/usr/bin/env python3
"""Create the coverage report for a coverage-enabled DateTime test run.

This calls coverage-tool exactly as `setup.py ... coverage` does, so a
standalone run (or a `--dry-run` plan) produces the same report: HTML with
one page per source directory, plus JSON and LCOV summaries, under
<build-dir>/coverage_report.
"""

import argparse
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--build-dir", type=Path, default=ROOT / "build")
    args = parser.parse_args(argv)
    try:
        from coverage_tool import get_coverage
    except ImportError:
        parser.error("coverage-tool is required: pip install coverage-tool")
    build = args.build_dir.resolve()
    if not build.is_dir():
        parser.error(f"build directory not found: {build}")
    result: int = get_coverage(
        compiler="auto",
        build_folder=build,
        source_folder=ROOT,
        output_folder=build / "coverage_report",
        summary=True,
        project_root=ROOT,
    )
    return result


if __name__ == "__main__":
    sys.exit(main())
