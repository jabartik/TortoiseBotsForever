#pragma once

// Which combo point builder a rogue has with what he holds. Pure; tools/test_rogue_builder_policy.cpp.
namespace ai
{
    // Mutilate wants a dagger in each hand.
    inline bool RogueMutilateCastable(bool known, bool mainDagger, bool offDagger)
    {
        return known && mainDagger && offDagger;
    }

    // Backstab wants a dagger in the main hand and the target's back.
    inline bool RogueBackstabCastable(bool mainDagger, bool behind)
    {
        return mainDagger && behind;
    }

    // Sinister Strike builds for a dagger spec exactly when neither dagger builder can be cast . Knowing Mutilate is not enough: with one
    // dagger and the target facing him it left the rogue no builder at all.
    inline bool RoguePlainBuilderNeeded(bool mutilateKnown, bool mainDagger, bool offDagger, bool behind)
    {
        return !RogueMutilateCastable(mutilateKnown, mainDagger, offDagger) && !RogueBackstabCastable(mainDagger, behind);
    }
}
