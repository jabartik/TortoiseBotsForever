#pragma once

#include <charconv>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>

// Helpers for the by-name value lookups every AI_VALUE / AI_VALUE2 call runs
// (ticket #1307). A lookup key is built once and only used for the map find:
// the contexts copy it when they create an object, never on a hit.
namespace ai
{
    // The context's composite key "<name>::<param>". Short keys stay in the
    // object's own storage; a longer one falls back to the heap. The view is
    // valid for the lifetime of this object.
    class JoinedValueName
    {
    public:
        JoinedValueName(std::string_view name, std::string_view param)
        {
            Build(name, param);
        }
        JoinedValueName(std::string_view name, std::int32_t param)
        {
            char digits[16];
            auto const result = std::to_chars(digits, digits + sizeof(digits), param);
            Build(name, std::string_view(digits, size_t(result.ptr - digits)));
        }

        std::string_view View() const
        {
            return longName.empty() ? std::string_view(storage, size) : std::string_view(longName);
        }
        operator std::string_view() const { return View(); }

    private:
        void Build(std::string_view name, std::string_view param)
        {
            size_t const total = name.size() + 2 + param.size();
            if (total <= sizeof(storage))
            {
                char* out = storage;
                if (!name.empty())
                {
                    std::memcpy(out, name.data(), name.size());
                    out += name.size();
                }
                *out++ = ':';
                *out++ = ':';
                if (!param.empty())
                {
                    std::memcpy(out, param.data(), param.size());
                    out += param.size();
                }
                size = total;
                return;
            }
            longName.reserve(total);
            longName.append(name);
            longName.append("::");
            longName.append(param);
        }

        char storage[256];
        size_t size = 0;
        std::string longName;
    };

    // One address per template type (a reference type and its value type get
    // different addresses): UntypedValue remembers the address of its Value<T>
    // subobject, so GetValue<T> can skip the cross-cast and still fall back to it
    // for objects that never registered one (the slice's inert stand-ins).
    template <class T>
    inline void const* ValueTypeTag()
    {
        static char const tag = 0;
        return &tag;
    }
}
