# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Import a local shared Profiler only for builds with --config=profile."""

def _profiler_impl(ctx):
    prefix = ctx.getenv("PROFILER_PREFIX")
    if not prefix:
        fail("Pass --repo_env=PROFILER_PREFIX=/absolute/installation/prefix with --config=profile")
    root = ctx.path(prefix)
    ctx.symlink(root.get_child("include"), "include")
    # All modules link the same installed runtime. Separate cc_import targets
    # would register multiple copies of the same session library in one binary.
    if ctx.os.name.startswith("windows"):
        flags = [str(root.get_child("lib/Profiler.lib"))]
    else:
        lib = str(root.get_child("lib"))
        flags = ["-L" + lib, "-lProfiler", "-Wl,-rpath," + lib]
    ctx.file("BUILD.bazel", """
load("@rules_cc//cc:defs.bzl", "cc_library")
cc_library(
    name = "Profiler",
    hdrs = glob(["include/**"]),
    includes = ["include"],
    defines = ["PROFILER_SHARED_DEFINE"],
    linkopts = %s,
    visibility = ["//visibility:public"],
)
""" % repr(flags))

local_profiler = repository_rule(implementation = _profiler_impl, local = True)
