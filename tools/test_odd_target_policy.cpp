#include "../ai/playerbot/policy/combat/OddTargetPolicy.h"

#include <cstdio>
#include <cstdlib>

static int checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)

int main()
{
    using namespace ai;

    // Rule (a): attacks nobody of the party and loses no health for 15 s while a party bot in range attacks it.
    OddTargetFacts a;
    a.alive = true;
    a.botAttackedInRange = true;
    a.msWithoutHealthLoss = kOddTargetNoHealthLossMs;
    CHECK(OddTargetNoProgress(a));
    CHECK(OddTargetDrops(a));
    a.msWithoutHealthLoss = kOddTargetNoHealthLossMs - 1;
    CHECK(!OddTargetNoProgress(a));
    CHECK(!OddTargetDrops(a));
    a.msWithoutHealthLoss = kOddTargetNoHealthLossMs;

    a.attackedParty = true;           CHECK(!OddTargetDrops(a)); a.attackedParty = false;
    a.botAttackedInRange = false;     CHECK(!OddTargetDrops(a)); a.botAttackedInRange = true;
    a.alive = false;                  CHECK(!OddTargetDrops(a)); a.alive = true;

    // Every exemption leaves the unit alone.
    a.bossImmunePhase = true;         CHECK(OddTargetExempt(a) && !OddTargetDrops(a)); a.bossImmunePhase = false;
    a.totem = true;                   CHECK(OddTargetExempt(a) && !OddTargetDrops(a)); a.totem = false;
    a.playerOrdered = true;           CHECK(OddTargetExempt(a) && !OddTargetDrops(a)); a.playerOrdered = false;
    a.runNamed = true;                CHECK(OddTargetExempt(a) && !OddTargetDrops(a)); a.runNamed = false;
    a.trainingDummy = true;           CHECK(OddTargetExempt(a) && !OddTargetDrops(a)); a.trainingDummy = false;
    CHECK(OddTargetDrops(a));

    // Rule (b): friendly or neutral quest giver, or the core's cannot-die unit, is never picked on the bot's own.
    ProtectedTargetFacts p;
    p.friendlyOrNeutral = true;
    p.questGiver = true;
    CHECK(ProtectedTargetKind(p));
    CHECK(ProtectedTargetNeverPicked(p));
    p.playerOrdered = true;
    CHECK(ProtectedTargetKind(p));
    CHECK(!ProtectedTargetNeverPicked(p));
    p.playerOrdered = false;

    p.friendlyOrNeutral = false;      // hostile quest giver is a normal target
    CHECK(!ProtectedTargetKind(p) && !ProtectedTargetNeverPicked(p));
    p.friendlyOrNeutral = true;
    p.questGiver = false;             // friendly non-quest-giver is not protected
    CHECK(!ProtectedTargetKind(p));
    p.questGiver = true;

    ProtectedTargetFacts undying;
    undying.cannotDie = true;
    CHECK(ProtectedTargetKind(undying) && ProtectedTargetNeverPicked(undying));
    undying.playerOrdered = true;
    CHECK(!ProtectedTargetNeverPicked(undying));

    // Rule (c): an area threat spell is held while a protected unit stands in the blast.
    CHECK(ProtectedAreaBlocks(true, false));
    CHECK(!ProtectedAreaBlocks(true, true));
    CHECK(!ProtectedAreaBlocks(false, false));

    // Stateful watch: a unit attacked every 2 s that never loses health drops at 15 s and stays ignored for 60 s.
    OddTargetWatch w;
    std::uint64_t const key = 42;
    OddTargetFacts base;
    base.alive = true;
    for (std::uint32_t t = 0; t <= 14000; t += 2000)
    {
        w.NoteBotAttack(key, t + 1);
        w.ObserveHealth(key, 500, t + 1);
        CHECK(!w.Blocked(key, t + 1, base));
    }
    w.NoteBotAttack(key, 15001);
    w.ObserveHealth(key, 500, 15001);
    CHECK(w.Blocked(key, 15001, base, true));
    CHECK(w.ObservedImmortal(key));   // dropped at 1 %: the unit is held at its floor
    // The 60 s ignore survives without further attacks, then a fresh attack and 15 more seconds drop again.
    CHECK(w.Blocked(key, 15001 + kOddTargetIgnoreMs - 1, base));
    CHECK(!w.Blocked(key, 15001 + kOddTargetIgnoreMs + 1, base));
    for (std::uint32_t t = 80000; t <= 94000; t += 2000)
    {
        w.NoteBotAttack(key, t - 80000 + 15001 + kOddTargetIgnoreMs + 2);
        CHECK(!w.Blocked(key, t - 80000 + 15001 + kOddTargetIgnoreMs + 2, base));
    }
    // Health loss resets the clock and ends the floor observation.
    w.ObserveHealth(key, 499, 200000);
    CHECK(!w.ObservedImmortal(key));
    CHECK(!w.Blocked(key, 200000, base));

    // Emptied health clock: an attack at t and a health drop at t+10000 needs 15 s from the drop.
    w.Clear();
    w.NoteBotAttack(key, 300000);
    w.ObserveHealth(key, 500, 300000);
    w.NoteBotAttack(key, 302000);
    w.ObserveHealth(key, 499, 302000);
    for (std::uint32_t t = 304000; t < 317000; t += 2000)
    {
        w.NoteBotAttack(key, t);
        CHECK(!w.Blocked(key, t, base));
    }
    w.NoteBotAttack(key, 317000);
    CHECK(w.Blocked(key, 317000, base));

    // Exemptions clear a recorded drop and let the unit be picked again.
    w.Clear();
    for (std::uint32_t t = 1000; t <= 15000; t += 1000)
    {
        w.NoteBotAttack(key, t);
        w.ObserveHealth(key, 500, t);
        CHECK(!w.Blocked(key, t, base));
    }
    w.NoteBotAttack(key, 16000);
    w.ObserveHealth(key, 500, 16000);
    CHECK(w.Blocked(key, 16000, base));
    OddTargetFacts player = base;
    player.playerOrdered = true;
    CHECK(!w.Blocked(key, 17000, player));
    CHECK(!w.Blocked(key, 18000, player));

    // An attack on the party clears the ignore too (defend the party), and a unit that loses health is not dropped.
    w.Clear();
    for (std::uint32_t t = 1000; t <= 15000; t += 1000)
    {
        w.NoteBotAttack(key, t);
        w.ObserveHealth(key, 500, t);
    }
    w.NoteBotAttack(key, 16000);
    w.ObserveHealth(key, 500, 16000);
    CHECK(w.Blocked(key, 16000, base));
    w.NotePartyAttack(key, 17000);
    CHECK(!w.Blocked(key, 17000, base));

    w.Clear();
    for (std::uint32_t t = 1000; t <= 15000; t += 1000)
    {
        w.NoteBotAttack(key, t);
        w.ObserveHealth(key, 500, t);
    }
    w.NoteBotAttack(key, 16000);
    w.ObserveHealth(key, 450, 16000);
    CHECK(!w.Blocked(key, 16000, base));

    // Different keys are apart.
    w.Clear();
    for (std::uint32_t t = 1000; t <= 15000; t += 1000)
    {
        w.NoteBotAttack(key, t);
        w.ObserveHealth(key, 500, t);
    }
    w.NoteBotAttack(key, 16000);
    w.ObserveHealth(key, 500, 16000);
    CHECK(w.Blocked(key, 16000, base));
    CHECK(!w.Blocked(key + 1, 16000, base));

    std::printf("PASS: %d odd-target checks\n", checks);
    return 0;
}
