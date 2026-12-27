// The log surface the pool uses: ForeverCore's Log.h writes through the log singleton; the pool test only needs the calls to
// compile and record what the pool reports while it works.
#pragma once

#include "StringFormat.h"

#include <string>
#include <type_traits>
#include <vector>

inline std::string fakeLastLog;
inline std::vector<std::string> fakeInfoLogs;
inline std::vector<std::string> fakeErrorLogs;
inline int fakeErrorCount = 0;

template <class... Args>
inline void TC_LOG_ERROR(char const* /*filter*/, char const* format, Args const&... args)
{
    ++fakeErrorCount;
    fakeErrorLogs.push_back(Trinity::StringFormat(format, args...));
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
