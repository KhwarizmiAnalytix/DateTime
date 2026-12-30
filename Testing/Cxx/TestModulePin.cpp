// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#include <gtest/gtest.h>

// Built by CMake on Linux and macOS, where the test can unload a module.
#ifdef DATETIME_PIN_PROBE
#include <dlfcn.h>

TEST(ModulePin, APinnedModuleStaysLoadedAfterItIsClosed)
{
    ASSERT_EQ(dlopen(DATETIME_PIN_PROBE, RTLD_NOW | RTLD_NOLOAD), nullptr);
    void* module = dlopen(DATETIME_PIN_PROBE, RTLD_NOW | RTLD_LOCAL);
    ASSERT_NE(module, nullptr) << dlerror();
    auto* pin = reinterpret_cast<void (*)()>(dlsym(module, "datetime_pin_probe"));
    ASSERT_NE(pin, nullptr);
    pin();
    ASSERT_EQ(dlclose(module), 0);
    EXPECT_NE(dlopen(DATETIME_PIN_PROBE, RTLD_NOW | RTLD_NOLOAD), nullptr);
}
#endif
