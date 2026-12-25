#pragma once
#include "Define.h"
#include <string>

struct ObjectGuid
{
    std::uint64_t counter = 0;
    ObjectGuid() = default;
    ObjectGuid(std::uint64_t value) : counter(value) {}
    std::uint64_t GetCounter() const { return counter; }
    bool IsEmpty() const { return counter == 0; }
    std::string ToString() const { return std::to_string(counter); }
    bool operator==(ObjectGuid const& o) const { return counter == o.counter; }
    bool operator!=(ObjectGuid const& o) const { return counter != o.counter; }
    bool operator<(ObjectGuid const& o) const { return counter < o.counter; }
};
