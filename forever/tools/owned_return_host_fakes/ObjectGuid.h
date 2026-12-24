#pragma once
#include "Define.h"
#include <cstdint>
struct ObjectGuid
{
    std::uint64_t low = 0;
    bool operator==(ObjectGuid const& o) const { return low == o.low; }
    bool operator!=(ObjectGuid const& o) const { return low != o.low; }
    bool operator<(ObjectGuid const& o) const { return low < o.low; }
};
