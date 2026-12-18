# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""The `bindings` action of setup_bazel.py: generate bindings with XsigmaBind.

Bazel has no rules that compile the bindings. This asks Bazel for the include
directories and defines it compiles the library with, and runs XsigmaBind with
them: api.json, then the C++ and Python sources of the module. To compile and
import the module, use `Scripts/setup.py config.build.bindings`.
"""

import importlib.util
import json
import subprocess
import sys
from pathlib import Path
from typing import Any, Optional, TYPE_CHECKING

if TYPE_CHECKING:
    from .bazel import BazelBuild

from .languages import selected_bindings

INCLUDE_FLAGS = ("/external:I", "-isystem", "-iquote", "-I", "/I")
DEFINE_FLAGS = ("-D", "/D")
CONFIG = Path("bindings") / "xsigma-bind.toml"


def require_xsigma_bind() -> None:
    if importlib.util.find_spec("xsigma_bind") is None:
        raise RuntimeError(
            f"bindings needs XsigmaBind in {sys.executable}: "
            'pip install -e "<XSigmaBind>[build]"'
        )


def compile_flags(graph: dict[str, Any]) -> tuple[list[str], list[str]]:
    """Include directories and defines of this repository's compile actions."""
    labels = {target["id"]: target["label"] for target in graph.get("targets", [])}
    includes: dict[str, None] = {}
    defines: dict[str, None] = {}
    for action in graph.get("actions", []):
        if not labels.get(action.get("targetId"), "").startswith("//"):
            continue
        pending: Optional[dict[str, None]] = (
            None  # set that takes the next argument: `-I dir`
        )
        for argument in action.get("arguments", []):
            if pending is not None:
                pending[argument] = None
                pending = None
                continue
            for flags, found in ((INCLUDE_FLAGS, includes), (DEFINE_FLAGS, defines)):
                flag = next((f for f in flags if argument.startswith(f)), None)
                if flag:
                    if argument == flag:
                        pending = found
                    else:
                        found[argument[len(flag) :]] = None
                    break
    return list(includes), list(defines)


def load_config(repository: Path) -> dict[str, Any]:
    if sys.version_info >= (3, 11):
        import tomllib
    else:
        import tomli as tomllib
    with (repository / CONFIG).open("rb") as stream:
        return tomllib.load(stream)


def xsigma_bind(*arguments: object) -> None:
    command = [sys.executable, "-m", "xsigma_bind", *map(str, arguments)]
    print("Running:", subprocess.list2cmdline(command), flush=True)
    subprocess.run(command, check=True)


def generate(build: "BazelBuild") -> None:
    """Generate the bindings of the library that `build` (a BazelBuild) builds."""
    config = load_config(build.root)
    name = config["library"]["target"]
    languages = (
        selected_bindings(build.options.languages, bazel=True) or config["languages"]
    )
    graph = json.loads(
        build.run(
            "aquery",
            [
                "--output=jsonproto",
                # Else MSVC's flags are in a response file that aquery omits.
                "--features=-compiler_param_file",
                f'mnemonic("CppCompile", deps(//:{name}))',
            ],
            targets=False,
            capture=True,
        ).stdout
    )
    includes, defines = compile_flags(graph)
    if not includes:
        raise RuntimeError("Bazel reported no include directories for //:" + name)
    output_base = Path(build.info("output_base"))
    execution_root = Path(build.info("execution_root"))

    def resolve(path: str) -> Path:
        parts = Path(path).parts
        if parts[:1] == ("external",):
            return output_base / path
        if parts[:1] == ("bazel-out",):
            return execution_root / path
        return build.root / path  # an absolute path stays as it is

    # The repositories with bindings: this one, and the dependencies on the
    # include path.
    repositories = {config["python"]["package"]: (build.root, config)}
    for include in includes:
        parts = Path(include).parts
        if parts[:1] != ("external",) or len(parts) < 2:
            continue
        repository = output_base / "external" / parts[1]
        if (repository / CONFIG).is_file():
            dependency = load_config(repository)
            repositories.setdefault(
                dependency["python"]["package"], (repository, dependency)
            )

    output = Path(build.options.bindings_dir or build.root / "build-bazel-bindings")
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    flags = output / "flags.rsp"
    flags.write_text(
        "".join(f"-I{resolve(path).as_posix()}\n" for path in includes)
        + "".join(f"-D{define}\n" for define in defines),
        encoding="utf-8",
    )
    models: dict[str, Path] = {}

    def model(package: str) -> Path:
        """api.json of `package`, after those of the packages it imports."""
        if package in models:
            return models[package]
        if package not in repositories:
            raise RuntimeError(
                f"{package}: no {CONFIG.as_posix()} on Bazel's include path"
            )
        repository, settings = repositories[package]
        library = settings["library"]
        imports = []
        for dependency in settings.get("dependencies", {}):
            imports += ["--import", model(dependency)]
        api: Path = output / library["target"] / "api.json"
        api.parent.mkdir(parents=True, exist_ok=True)
        include_dirs = []
        for directory in library["include"]:
            include_dirs += ["--include-dir", repository / directory]
        xsigma_bind(
            "parse",
            f"--module={library['target']}",
            f"--prefix={library['prefix']}",
            f"--namespace={library['namespace']}",
            f"--package={package}",
            f"--excel-prefix={settings.get('excel', {}).get('prefix', '')}",
            f"--version={library['version']}",
            *include_dirs,
            f"--flags-file={flags}",
            f"--std=c++{build.settings['standard']}",
            *imports,
            f"--languages={','.join(languages)}",
            f"--out={api}",
        )
        models[package] = api
        return api

    package = config["python"]["package"]
    api = model(package)
    # The same directory names as the CMake build. Java calls into the C ABI.
    directories = {"python": "py", "capi": "c", "java": "j", "excel": "xl"}
    if "java" in languages and "capi" not in languages:
        languages = [*languages, "capi"]
    extensions = build.root / "bindings" / "extensions"
    for language in languages:
        arguments = ["generate", "--model", api, "--lang", language]
        arguments += ["--out", api.parent / directories[language]]
        for package_name in config.get("dependencies", {}):
            arguments += ["--import", models[package_name]]
        if extensions.is_dir():
            arguments += ["--extensions", extensions]
        xsigma_bind(*arguments)
    print("Bindings generated:", api.parent)
