/*
    SPDX-FileCopyrightText: 2026 Star Studio contributors
    SPDX-License-Identifier: AGPL-3.0-or-later
*/

#pragma once

#include <numeric>

// Qt 6 currently asks for std::saturate_cast in C++26 mode. libstdc++ 16
// exposes the same operation as std::saturating_cast, so provide the spelling
// Qt expects without changing the project language level.
#if defined(__GLIBCXX__) && defined(_GLIBCXX_RELEASE) && _GLIBCXX_RELEASE <= 16 && \
    defined(__cpp_lib_saturation_arithmetic) && __cplusplus > 202302L
namespace std
{
template <class To, class From>
constexpr To saturate_cast(From value) noexcept(noexcept(std::saturating_cast<To>(value)))
requires requires { std::saturating_cast<To>(value); }
{
    return std::saturating_cast<To>(value);
}
}
#endif
