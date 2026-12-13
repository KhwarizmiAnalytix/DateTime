#!/usr/bin/env python3
# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Expose the pinned clang-format wheel to Logging's clangformat adapter."""

import argparse
import importlib.util
from pathlib import Path


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--dry-run", default="0")
    args = parser.parse_args()
    if args.dry_run.lower() in {"1", "true"}:
        return 0
    if importlib.util.find_spec("clang_format") is None:
        parser.error("Install requirements-lint.txt before running lintrunner init")
    wrapper = Path(".lintbin/clang-format")
    wrapper.parent.mkdir(exist_ok=True)
    wrapper.write_text(
        "#!/usr/bin/env python3\nfrom clang_format import clang_format\n"
        "raise SystemExit(clang_format())\n",
        encoding="utf-8",
    )
    wrapper.chmod(0o755)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
