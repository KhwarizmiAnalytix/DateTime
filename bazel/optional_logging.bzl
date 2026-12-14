# SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
# SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

"""Use the sibling Logging repository's own Bazel targets without downloading it."""

def _logging_impl(ctx):
    override = ctx.getenv("KHWARIZMI_LOGGING_SOURCE_DIR")
    source = ctx.path(override) if override else ctx.path(Label("//:MODULE.bazel")).dirname.dirname.get_child("Logging")
    enabled = ctx.getenv("KHWARIZMI_ENABLE_LOGGING", "ON").upper() not in ["OFF", "0", "FALSE"]
    for marker in ["BUILD.bazel", "include/logging.h", "ThirdParty/fmt/include/fmt/format.h", "ThirdParty/magic_enum/BUILD.bazel", "ThirdParty/loguru/loguru.cpp"]:
        path = source.get_child(marker)
        ctx.watch(path)
        if not path.exists:
            if override and enabled:
                fail("Incomplete Logging checkout: missing %s" % path)
            enabled = False
            break

    ctx.file("REPO.bazel", "")
    if not enabled:
        ctx.file("BUILD.bazel", "")
    elif ctx.attr.component:
        name = ctx.attr.component
        vendor = source.get_child("ThirdParty").get_child(name)
        for child in vendor.readdir():
            if child.basename not in [".git", "BUILD", "BUILD.bazel", "MODULE.bazel"]:
                ctx.symlink(child, child.basename)
        build = vendor.get_child("BUILD.bazel") if name == "magic_enum" else source.get_child("bazel/%s.BUILD" % name)
        ctx.symlink(build, "BUILD.bazel")
    else:
        for entry in ["BUILD.bazel", "LICENSE", "src", "include", "bazel"]:
            ctx.symlink(source.get_child(entry), entry)
    ctx.file("available.bzl", "HAS_LOGGING = %s\n" % enabled)

optional_logging = repository_rule(
    implementation = _logging_impl,
    attrs = {"component": attr.string()},
    local = True,
)
