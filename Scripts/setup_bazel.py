#!/usr/bin/env python3
"""Build, test, package, and collect coverage for DateTime with Bazel."""

import sys

from helpers.bazel import dispatch
from helpers.datetime_bazel import commands, main, parser

__all__ = ["commands", "main", "parser"]


if __name__ == "__main__":
    sys.exit(dispatch(sys.argv[1:]))
