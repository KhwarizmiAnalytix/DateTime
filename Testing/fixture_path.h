// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TESTING_FIXTURE_PATH_H
#define DATETIME_TESTING_FIXTURE_PATH_H

#include <filesystem>

namespace datetime::test_support
{
// Directory holding the FpML fixtures (it contains `validation/`).
//
// CMake builds bake the source path in (DATETIME_FPML_FIXTURE_DIR). Bazel
// builds resolve it through the runfiles library: Windows Bazel does not
// create a runfiles symlink tree by default, so a path relative to the
// working directory does not exist there. A plain run from the repository
// root falls back to the relative path.
std::filesystem::path fpml_fixture_directory();
}  // namespace datetime::test_support

#endif
