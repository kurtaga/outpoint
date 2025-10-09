#pragma once

#include <cstdint>

namespace core
{
    constexpr uint64_t operator"" _B(unsigned long long value) { return value; }
    constexpr uint64_t operator"" _KB(unsigned long long value) { return value * 1024ULL; }
    constexpr uint64_t operator"" _MB(unsigned long long value) { return value * 1024ULL * 1024ULL; }
    constexpr uint64_t operator"" _GB(unsigned long long value) { return value * 1024ULL * 1024ULL * 1024ULL; }
    uint64_t test = 50_MB;
}