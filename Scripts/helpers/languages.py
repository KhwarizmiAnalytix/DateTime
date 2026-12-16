# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Language selection shared by setup, its dry run, and Bazel generation."""

import argparse
from typing import Collection, Sequence

LANGUAGES = ("cxx", "python", "java", "csharp", "excel")


def add_languages(parser: argparse.ArgumentParser, *, bazel: bool = False) -> None:
    group = parser.add_argument_group("Languages (combine flags to select several)")
    suffix = "binding sources" if bazel else "binding and its tests"
    for name in LANGUAGES:
        group.add_argument(
            "--" + name,
            dest="languages",
            action="append_const",
            const=name,
            default=[],
            help={
                "cxx": "Select native C++ without enabling bindings",
                "csharp": "Reserved for C# (not implemented by XsigmaBind)",
            }.get(name, f"Select the {name} {suffix}"),
        )


def selected_bindings(languages: Sequence[str]) -> list[str]:
    if "csharp" in languages:
        raise ValueError(
            "--csharp requires a C# backend, not yet available in XsigmaBind"
        )
    return [name for name in LANGUAGES if name != "cxx" and name in languages]


def configure_languages(
    args: argparse.Namespace, actions: Collection[str]
) -> list[str]:
    """Resolve language flags before converting named options to cache entries."""
    if not args.languages:
        return []
    bindings = selected_bindings(args.languages)
    if bindings and args.bindings == "OFF":
        raise ValueError("a binding language conflicts with --bindings=OFF")
    if "test" in actions:
        if args.testing == "OFF":
            raise ValueError("language tests conflict with --testing=OFF")
        args.testing = "ON"
    args.bindings = "ON" if bindings else "OFF"
    cxx = "ON" if "cxx" in args.languages else "OFF"
    flags = [f"-DDATETIME_ENABLE_CXX_TESTS={cxx}"]
    if bindings:
        flags.append("-DDATETIME_BINDINGS_LANGUAGES=" + ";".join(bindings))
    return flags


def build_targets(languages: Sequence[str], actions: Collection[str]) -> list[str]:
    """Filter a build of an already configured, possibly multi-language tree."""
    if not languages or "config" in actions:
        return []
    targets = []
    if "cxx" in languages:
        targets.append("DateTimeCxxTests" if "test" in actions else "DateTime")
    for name in selected_bindings(languages):
        if name == "java" and "test" in actions:
            targets.append("DateTime_java_tests")
        else:
            targets.append("DateTime_" + name)
    return targets


def test_labels(languages: Sequence[str]) -> list[str]:
    if not languages:
        return []
    # Native tests already carry the Unit label, including in older build trees.
    labels = ["Unit"] if "cxx" in languages else []
    labels.extend(selected_bindings(languages))
    pattern = labels[0] if len(labels) == 1 else "(" + "|".join(labels) + ")"
    return ["-L", "^" + pattern + "$"]
