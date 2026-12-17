// SPDX-FileCopyrightText: Copyright (c) 2025-2026 XSigma
// SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 OR LicenseRef-Commercial

#ifndef DATETIME_TENOR_FUTURES_CONTRACT_H
#define DATETIME_TENOR_FUTURES_CONTRACT_H

#include "common/datetime_export.h"

namespace datetime
{
/// A futures contract identified by its delivery (expiry) month and year.
///
/// This is the `FUTURE` alternative of `market_tenor`. It is produced when a tenor
/// string is a futures month code (`H27`, `Z27`) or a three-letter month with a
/// two-digit year (`DEC27`, `OCT27`). Two-digit years map to 2000-2099, so `F00` is
/// January 2000 and `Z99` is December 2099.
///
/// Month codes follow the CME convention: F=Jan, G=Feb, H=Mar, J=Apr, K=May, M=Jun,
/// N=Jul, Q=Aug, U=Sep, V=Oct, X=Nov, Z=Dec (so `V27` equals `OCT27`).
///
/// The type is an immutable value: it stores only year and month, performs no
/// calendar or expiry-date calculation, and is cheap to copy and compare.
struct futures_contract
{
    /// Constructs a contract for the given year and month.
    /// @param year  Four-digit contract year, in [2000, 2099].
    /// @param month Contract month, 1 (January) to 12 (December).
    /// @throws std::invalid_argument if either value is out of range.
    DATETIME_API futures_contract(int year, int month);

    /// Four-digit contract year (2000-2099).
    int year() const noexcept { return year_; }

    /// Contract month, 1 (January) to 12 (December).
    int month() const noexcept { return month_; }

    /// Contracts are equal when both year and month match.
    bool operator==(const futures_contract&) const = default;

private:
    int year_;
    int month_;
};
}  // namespace datetime

#endif  // DATETIME_TENOR_FUTURES_CONTRACT_H
