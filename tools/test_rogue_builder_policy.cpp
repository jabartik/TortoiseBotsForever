// The rogue's combo point builder, cell by cell: with a weapon in the main hand exactly one builder fires, the dagger
// builders (Mutilate, Backstab) or the plain Sinister Strike, never both and never neither.
// g++ -std=c++20 -I. -Iruntime tools/test_rogue_builder_policy.cpp && ./a.out
#include "../runtime/policy/class/RogueBuilderPolicy.h"

#include <cstdio>
#include <initializer_list>

int main()
{
    enum Weapon { Dagger, Sword, Fist, None };
    enum Spec { Assassination, Combat, Subtlety };
    char const* const weapon[] = {"dagger", "sword", "fist", "none"};
    int red = 0;
    for (int spec : {Assassination, Combat, Subtlety})
        for (int main : {Dagger, Sword, Fist, None})
            for (int off : {Dagger, Sword, None})
                for (bool behind : {false, true})
                    for (bool known : {false, true})
                    {
                        if (main == None)
                            continue; // no weapon: no builder can be cast
                        bool const mainDagger = main == Dagger, offDagger = off == Dagger;
                        int builders = 0;
                        if (spec == Combat)
                            builders = 1; // its one Sinister Strike row reads no weapon kind
                        else
                        {
                            // Subtlety's Hemorrhage rows lie over the same plain row, so the row must be there for him too
                            // exactly when no dagger builder is.
                            bool const dagger = ai::RogueMutilateCastable(known, mainDagger, offDagger) ||
                                ai::RogueBackstabCastable(mainDagger, behind);
                            builders = (dagger ? 1 : 0) +
                                (ai::RoguePlainBuilderNeeded(known, mainDagger, offDagger, behind) ? 1 : 0);
                        }
                        if (builders != 1)
                        {
                            std::printf("RED spec %d main %s off %s behind %d mutilate %d: %d builders\n", spec,
                                weapon[main], weapon[off], int(behind), int(known), builders);
                            ++red;
                        }
                    }
    std::printf("%d red cells\n", red);
    return red ? 1 : 0;
}
