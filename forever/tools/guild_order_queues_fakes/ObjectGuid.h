#pragma once
#include <cstdint>

class ObjectGuid
{
public:
    ObjectGuid() = default;
    explicit ObjectGuid(uint64_t low) : _low(low) {}
    uint64_t GetCounter() const { return _low; }
    bool IsEmpty() const { return _low == 0; }
    bool operator==(ObjectGuid const& other) const { return _low == other._low; }
    bool operator!=(ObjectGuid const& other) const { return _low != other._low; }
private:
    uint64_t _low = 0;
};
