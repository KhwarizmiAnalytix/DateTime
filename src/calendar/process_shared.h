// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_CALENDAR_PROCESS_SHARED_H
#define DATETIME_CALENDAR_PROCESS_SHARED_H

namespace datetime::detail
{
/**
 * @brief A pointer-sized slot shared by every copy of DateTime in this process.
 *
 * A static DateTime is linked into each module that uses it (a Python extension, an Excel
 * add-in, a Java native library), and each module then has its own copy of every static
 * variable. Each copy that asks for the same @p key gets the same slot: memory named after
 * the key and this process, which no other process can open. It starts null and lives until
 * the process ends. Use it with std::atomic_ref.
 *
 * @return nullptr where the system offers no such memory: each copy then keeps its own state.
 */
void** process_shared_slot(const char* key) noexcept;

/// Keeps the module holding this code loaded until the process ends (Windows; elsewhere a
/// module that published state is not unloaded by the hosts in use: Python, Java).
void pin_this_module() noexcept;
}  // namespace datetime::detail

#endif  // DATETIME_CALENDAR_PROCESS_SHARED_H
