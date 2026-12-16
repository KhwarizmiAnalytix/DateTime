# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Shared setup shortcuts and subprocess boundaries for CMake and Bazel."""

import argparse
import copy
import shlex
import subprocess
from pathlib import Path
from typing import Iterable, Mapping, Optional

from .options import BOOLEAN_OPTIONS

ROOT = Path(__file__).resolve().parents[2]


def boolean(value: str) -> str:
    value = value.lower()
    if value in {"on", "true", "1", "yes"}:
        return "ON"
    if value in {"off", "false", "0", "no"}:
        return "OFF"
    raise argparse.ArgumentTypeError("expected on or off")


def build_type(value: str) -> str:
    return {
        name.lower(): name
        for name in ("Debug", "Release", "RelWithDebInfo", "MinSizeRel")
    }.get(value.lower(), value)


def normalize(
    args: argparse.Namespace, backend: str
) -> tuple[argparse.Namespace, list[str], set[str]]:
    """Named options override dotted shortcuts, as in Logging's setup helpers."""
    args = copy.copy(args)
    actions = []
    features = set()
    defaults = {
        "compiler": "default",
        "cxx_standard": 20,
        "build_type": "Debug",
        "generator": "default",
        "shared": "ON",
        "testing": "ON",
        "examples": "OFF",
        "cache": "ON",
        "cache_backend": "auto",
        "sanitizer": "OFF" if backend == "cmake" else None,
        "coverage": "OFF",
        "clangtidy": "OFF",
        "iwyu": "OFF",
        "icecc": "OFF",
        "lto": "OFF",
        "lto_mode": None,
        "compilation_mode": "dbg",
        "linkage": "static",
    }
    if backend == "cmake":
        defaults.update(BOOLEAN_OPTIONS)
    allowed = {"config", "build", "test", "install", "clean", "lint", "lint-init"}
    if backend == "cmake":
        allowed.add("cleanbuild")
    else:
        allowed.add("coverage")
    for token in args.action.lower().split("."):
        if token == "binding":
            token = "bindings"
        if token in allowed:
            actions.append(token)
        elif token in {"debug", "release", "relwithdebinfo", "minsizerel"}:
            defaults["build_type"] = build_type(token)
            defaults["compilation_mode"] = "dbg" if token == "debug" else "opt"
        elif token in {"clang", "gcc", "msvc", "default"}:
            defaults["compiler"] = token
        elif token in {"cxx17", "cxx20", "cxx23"}:
            defaults["cxx_standard"] = int(token[3:])
        elif token in {"static", "shared"}:
            defaults["shared"] = "ON" if token == "shared" else "OFF"
            defaults["linkage"] = token
        elif token == "ninja" and backend == "cmake":
            defaults["generator"] = "Ninja"
        elif token in {"ccache", "sccache", "buildcache"} and backend == "cmake":
            defaults["cache"] = "ON"
            defaults["cache_backend"] = token
        elif (
            token
            in {
                "clangtidy",
                "iwyu",
                "coverage",
                "icecc",
                "lto",
                "cppcheck",
                "fix",
                "bindings",
            }
            and backend == "cmake"
        ):
            features.add(token)
            if token != "cppcheck":
                defaults[token] = "ON"
        else:
            raise ValueError("Unknown " + backend + " token: " + token)
    for name, default in defaults.items():
        if getattr(args, name, None) is None:
            setattr(args, name, default)
    if not actions and features != {"coverage"}:
        raise ValueError("Specify an action such as config.build.test")
    if args.jobs < 1:
        raise ValueError("--jobs must be positive")
    return args, actions, features


def lint_command(initialize: bool = False) -> list[str]:
    import sys

    return [sys.executable, str(ROOT / "Scripts/lint.py")] + (
        ["--init"] if initialize else []
    )


def run_commands(
    planned: Iterable[list[str]],
    dry_run: bool = False,
    environment: Optional[Mapping[str, str]] = None,
) -> None:
    for command in planned:
        print("Running:", shlex.join(command), flush=True)
        if not dry_run:
            subprocess.run(command, cwd=ROOT, env=environment, check=True)


def check_cache(source: Path, build: Path) -> None:
    """Reject moved caches before invoking CMake; preserve all existing files."""
    cache = build.resolve() / "CMakeCache.txt"
    if not cache.is_file():
        return
    values = {}
    for line in cache.read_text(encoding="utf-8").splitlines():
        if line.startswith(("CMAKE_HOME_DIRECTORY:", "CMAKE_CACHEFILE_DIR:")):
            key, value = line.split("=", 1)
            values[key.split(":", 1)[0]] = Path(value)
    expected = {
        "CMAKE_HOME_DIRECTORY": source.resolve(),
        "CMAKE_CACHEFILE_DIR": build.resolve(),
    }
    if any(key in values and values[key] != value for key, value in expected.items()):
        raise ValueError(
            f"CMake cache in {build.resolve()} belongs to another checkout location. "
            "Use --build-dir with a fresh directory, "
            "or run cleanbuild.config.build.test "
            "to preserve the old build in a timestamped backup and configure again."
        )


def preserve_build(build: Path, source: Path) -> None:
    """Move only a recognized, disjoint CMake build tree; never remove source."""
    from datetime import datetime

    build = build.resolve()
    source = source.resolve()
    if not build.exists():
        return
    if build == source or build in source.parents or (build / ".git").exists():
        raise ValueError("Refusing to move a source directory: " + str(build))
    if not (build / "CMakeCache.txt").is_file():
        raise ValueError(
            "cleanbuild requires a recognized CMake build tree: " + str(build)
        )
    backup_root = build.parent / ".build-backups"
    backup_root.mkdir(exist_ok=True)
    backup = backup_root / (
        build.name + "-" + datetime.now().strftime("%Y%m%d-%H%M%S-%f")
    )
    build.rename(backup)
    print("Preserved previous CMake build:", backup, flush=True)
