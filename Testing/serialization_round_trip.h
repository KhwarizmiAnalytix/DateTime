// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_SERIALIZATION_ROUND_TRIP_H
#define DATETIME_SERIALIZATION_ROUND_TRIP_H

#include <string>  // for string, allocator

#include "common/datetime_export.h"  // for DATETIME_API
#include "common/datetime_macros.h"
// for ptr_const

namespace datetime
{
class DATETIME_API tester_helper
{
    static void pahtfilename(std::string& file_name);

public:
    template <typename T>
    static auto binary_round_trip(
        DATETIME_UNUSED const ptr_mutable<T>& obj, DATETIME_UNUSED std::string file_name = "file.bin")
    {
        pahtfilename(file_name);
        T::write_to_binary(file_name, obj);
        return T::read_from_binary(file_name);
    }

    template <typename T>
    static auto json_round_trip(
        DATETIME_UNUSED const ptr_mutable<T>& obj, DATETIME_UNUSED std::string file_name = "file.json")
    {
        pahtfilename(file_name);
        T::write_to_json(file_name, obj);
        return T::read_from_json(file_name);
    }
};  // namespace tester_helper
}  // namespace datetime
#endif
