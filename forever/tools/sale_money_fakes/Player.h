#pragma once

#include <cstdint>

// The Player surface forever/src/host/TbSaleMoney.h needs: the core's 64-bit balance.
class Player
{
public:
    std::uint64_t money = 0;

    std::uint64_t GetMoney() const { return money; }
    void SetMoney(std::uint64_t value) { money = value; }
};
