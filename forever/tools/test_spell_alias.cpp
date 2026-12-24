#include "host/TbSpellAliasPure.h"

#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using TbSpellHelpers::ClassicSpellAlias;
    CHECK(ClassicSpellAlias("bane of agony") == "curse of agony");   // what a player types on Forever
    CHECK(ClassicSpellAlias("Bane of Doom") == "curse of doom");
    CHECK(ClassicSpellAlias("curse of agony") == "curse of agony");  // the Classic name stays
    CHECK(ClassicSpellAlias("Bane of Havoc") == "Bane of Havoc");    // a Bane that was never renamed
    CHECK(ClassicSpellAlias("") == "");
    std::printf("PASS: %d spell-alias checks\n", checks);
    return 0;
}
