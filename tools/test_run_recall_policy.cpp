// #1265: whether a recalled member walks back before its next cast (RunRecallPolicy.h).
#include "../ai/playerbot/policy/combat/RunRecallPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

int main()
{
    ai::RunRecallFacts f;
    f.keyOn = true;
    f.recalled = true;
    f.hasAttacker = true;
    // No distance of its own: the run ends the recall when the member is back (Dire Maul North: a mage 4.4 yd off walks).
    CHECK(ai::RunRecallWalksFirst(f));

    auto without = [&](auto change) { ai::RunRecallFacts g = f; change(g); return ai::RunRecallWalksFirst(g); };
    CHECK(!without([](ai::RunRecallFacts& g) { g.keyOn = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.recalled = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.hasAttacker = false; }));
    CHECK(!without([](ai::RunRecallFacts& g) { g.casting = true; }));
    // A recalled member finishes at most the cast it was running, then walks: the next chained cast does not hold it.
    {
        ai::RunRecallFacts g = f;
        g.casting = true;
        CHECK(!ai::RunRecallWalksFirst(g));
        g.castElapsed = true;
        CHECK(ai::RunRecallWalksFirst(g));
        g.recalled = false;
        CHECK(!ai::RunRecallWalksFirst(g));
        g = f;
        g.castElapsed = true;
        CHECK(ai::RunRecallWalksFirst(g));
        g.keyOn = false;
        CHECK(!ai::RunRecallWalksFirst(g));
    }
    // A healer's heal or resurrect chain is never cut while somebody is under 60 %: even after the running cast finished
    // (castElapsed) or with no cast at all, the recall walk waits; once nobody is under 60 % it waits at most the running cast.
    {
        ai::RunRecallFacts g = f;
        g.healer = true;
        g.healNeeded = true;
        CHECK(!ai::RunRecallWalksFirst(g));
        g.casting = true;
        g.castElapsed = true;
        CHECK(!ai::RunRecallWalksFirst(g));
        g.healNeeded = false;
        CHECK(ai::RunRecallWalksFirst(g)); // nobody under 60 %: the finished cast no longer holds it
        g.castElapsed = false;
        CHECK(!ai::RunRecallWalksFirst(g)); // still waits for the running cast, at most that one
        g.casting = false;
        g.healer = false;
        g.healNeeded = true; // healNeeded is a healer's rule only
        CHECK(ai::RunRecallWalksFirst(g));
    }

    // The lead tank's walk back (TortoiseBots.Run.StandHoldWalkFirst). Members: the tank, the healers, then damage dealers.
    auto party = [](int size, int tanks, int healers) {
        std::vector<ai::StandWalkMember> m(size);
        for (int i = 0; i < size; ++i)
        {
            m[i].alive = true;
            m[i].healer = i >= tanks && i < tanks + healers;
            m[i].attacked = i < tanks; // a mob on every tank's back
        }
        return m;
    };
    for (auto const& shape : { std::vector<int>{5, 1, 1}, std::vector<int>{40, 4, 10} })
    {
        std::vector<ai::StandWalkMember> const calm = party(shape[0], shape[1], shape[2]);
        // Scholomance r3 step 223: 10 s of walk orders, the tank attacked, every healer untouched: the walk goes first.
        for (int second = 0; second < 10; ++second)
        {
            ai::StandHoldWalkFacts w;
            w.keyOn = true;
            w.walking = true;
            w.healerInDanger = ai::StandWalkHealerInDanger(calm, 25.0f);
            CHECK(ai::StandHoldWalksFirst(w));
        }
        auto m = calm;
        m.back().attacked = true; // a damage dealer attacked does not stop the walk
        m.back().healthPct = 5.0f;
        CHECK(!ai::StandWalkHealerInDanger(m, 25.0f));
        int const lastHealer = shape[1] + shape[2] - 1;
        m = calm;
        m[lastHealer].attacked = true;
        CHECK(ai::StandWalkHealerInDanger(m, 25.0f));
        m = calm;
        m[lastHealer].healthPct = 24.0f;
        CHECK(ai::StandWalkHealerInDanger(m, 25.0f));
        m[lastHealer].alive = false; // nobody left to save there
        CHECK(!ai::StandWalkHealerInDanger(m, 25.0f));
    }
    auto lead = [](bool keyOn, bool walking, bool casting, bool danger) {
        ai::StandHoldWalkFacts w;
        w.keyOn = keyOn;
        w.walking = walking;
        w.casting = casting;
        w.healerInDanger = danger;
        return ai::StandHoldWalksFirst(w);
    };
    CHECK(!lead(false, true, false, false));
    CHECK(!lead(true, false, false, false));
    CHECK(!lead(true, true, true, false));
    CHECK(!lead(true, true, false, true));
    return 0;
}
