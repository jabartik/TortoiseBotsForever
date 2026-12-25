// The log surface the pool uses: ForeverCore's Log.h writes through the log singleton; the pool test only needs the calls to
// compile, and the lines the pool writes while it works. Only the info lines' format strings are kept, for a test that
// asks whether the operator was told something.
#pragma once

#include <string>
#include <type_traits>
#include <vector>

inline std::string fakeLastLog;
inline std::vector<std::string> fakeInfoLogs;

template <class... Args>
inline void TC_LOG_ERROR(char const* /*filter*/, char const* /*format*/, Args const&...)
{
}

template <class... Args>
inline void TC_LOG_INFO(char const* /*filter*/, char const* format, Args const&...)
{
    fakeInfoLogs.emplace_back(format);
}

// The text arguments of the warnings, for a test that asks which names the operator was told.
inline std::vector<std::string> fakeWarnText;

template <class T>
inline void FakeWarnArg(T const& arg)
{
    if constexpr (std::is_convertible_v<T, std::string>)
        fakeWarnText.emplace_back(arg);
}

template <class... Args>
inline void TC_LOG_WARN(char const* /*filter*/, char const* /*format*/, Args const&... args)
{
    (FakeWarnArg(args), ...);
}
