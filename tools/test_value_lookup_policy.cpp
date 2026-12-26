// The by-name value lookup's key and type tag (#1307): the composite key is
// exactly the old "name::param" string (stack buffer or heap fallback), and a
// reference type and its value type get different tags so GetValue<T> can only
// skip the cast for the exact Value<T> subobject that registered it.
// Build and run:
//   g++ -std=c++17 -Wall -Wextra -I. -Iruntime tools/test_value_lookup_policy.cpp -o /tmp/test_value_lookup_policy
#include <cstdio>
#include <string>

#include "../ai/playerbot/strategy/ValueLookup.h"

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); return 1; } } while (0)

static std::string OldKey(std::string const& name, std::string const& param)
{
    return name + "::" + param;
}

int main()
{
    // Plain, empty and long key parts: always the same string the old concatenation built.
    std::string const names[] = {
        "travel target", "should get mail", "manual time", "", "a name with a long qualifier that fits the stack buffer",
        std::string(300, 'n'), std::string(127, 'x')
    };
    std::string const params[] = {
        "active", "trainer class", "", "a long parameter that still fits in the stack buffer with the name",
        std::string(300, 'p'), std::string(128, 'y')
    };
    for (std::string const& name : names)
        for (std::string const& param : params)
        {
            ai::JoinedValueName const joined(name, param);
            CHECK(std::string(joined.View()) == OldKey(name, param));
            CHECK(std::string(joined) == OldKey(name, param));
        }

    // Int parameters format like the old ostringstream: decimal, negative sign.
    for (int v : { 0, 1, -1, 42, -2147483647, 2147483647 })
    {
        ai::JoinedValueName const joined("manual int", v);
        CHECK(std::string(joined.View()) == "manual int::" + std::to_string(v));
    }

    // A key that needs the heap fallback has exactly the concatenation and is not cut at the buffer size.
    std::string const longName(200, 'a');
    std::string const longParam(100, 'b');
    ai::JoinedValueName const longKey(longName, longParam);
    CHECK(longKey.View().size() == longName.size() + 2 + longParam.size());
    CHECK(std::string(longKey.View()) == OldKey(longName, longParam));

    // One tag per exact template type; a reference type never matches its value type.
    CHECK(ai::ValueTypeTag<int>() == ai::ValueTypeTag<int>());
    CHECK(ai::ValueTypeTag<int>() != ai::ValueTypeTag<int&>());
    CHECK(ai::ValueTypeTag<int>() != ai::ValueTypeTag<long>());
    CHECK(ai::ValueTypeTag<std::string>() != ai::ValueTypeTag<std::string&>());
    CHECK(ai::ValueTypeTag<bool>() != ai::ValueTypeTag<int>());

    std::printf("test_value_lookup_policy: %d checks passed\n", checks);
    return 0;
}
