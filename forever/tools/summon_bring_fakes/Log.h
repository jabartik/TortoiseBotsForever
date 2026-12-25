#pragma once
#include <string>

struct LogFake
{
    template <class... Args>
    void outString(char const* format, Args... args) const
    {
        (void)format;
        ((void)args, ...);
    }
    template <class... Args>
    void outError(char const* format, Args... args) const
    {
        (void)format;
        ((void)args, ...);
    }
};

inline LogFake sLog;
