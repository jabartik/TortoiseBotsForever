#pragma once

struct WorldSession
{
    bool bot = true;
    bool IsBot() const { return bot; }
};
