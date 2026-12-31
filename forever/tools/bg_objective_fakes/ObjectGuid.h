#pragma once

#include <cstdint>

class ObjectGuid
{
public:
    ObjectGuid() = default;
    explicit ObjectGuid(uint32_t counter) : _counter(counter) {}

    uint32_t GetCounter() const { return _counter; }
    bool IsEmpty() const { return _counter == 0; }
    bool operator==(ObjectGuid const& other) const { return _counter == other._counter; }

private:
    uint32_t _counter = 0;
};
