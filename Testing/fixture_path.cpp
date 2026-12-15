// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include "fixture_path.h"

#include <memory>
#include <string>

#ifdef DATETIME_BAZEL_RUNFILES
#include "rules_cc/cc/runfiles/runfiles.h"
#endif

namespace datetime::test_support
{
std::filesystem::path fpml_fixture_directory()
{
#ifdef DATETIME_FPML_FIXTURE_DIR
    return std::filesystem::path(DATETIME_FPML_FIXTURE_DIR);
#else
#ifdef DATETIME_BAZEL_RUNFILES
    using rules_cc::cc::runfiles::Runfiles;
    std::string                     help_error;
    const std::unique_ptr<Runfiles> runfiles(Runfiles::CreateForTest(&help_error));
    if (runfiles != nullptr)
    {
        // The manifest maps each declared file to its real location, so the
        // parent directory of one known fixture is a directory that exists.
        const auto file =
            runfiles->Rlocation("_main/Testing/Reference/fpml/ird-ex30-fpml-5-13.xml");
        if (!file.empty())
        {
            return std::filesystem::path(file).parent_path();
        }
    }
#endif
    return std::filesystem::path("Testing/Reference/fpml");
#endif
}
}  // namespace datetime::test_support
