// Unit test for the two-pin quest-triviality helper (forever/src/host/TbCore0143Compat.h).
//
// ForeverCore 0.1.43 has Player::IsQuestTrivial; the 0.1.41.2 / live headers do not. The helper must call the core
// member on a type with it and the call site's fallback on a type without it. Fake types stand in for both pins, so
// this compiles without any core headers.
//
// Built and run by tools/verify_all.sh and vm-policy-test.
#include "forever/src/host/TbCore0143Compat.h"

#include <cstdio>

namespace
{
struct FakeQuest
{
};

struct WithMember
{
    mutable int calls = 0;
    bool trivial = true;
    bool IsQuestTrivial(FakeQuest const*) const
    {
        ++calls;
        return trivial;
    }
};

struct WithoutMember
{
};
} // namespace

int main()
{
    static_assert(tbhost::core0143::detail::HasIsQuestTrivial<WithMember, FakeQuest>::value,
        "a type with the member must be detected");
    static_assert(!tbhost::core0143::detail::HasIsQuestTrivial<WithoutMember, FakeQuest>::value,
        "a type without the member must not be detected");

    FakeQuest quest;
    WithMember with;
    int fallbackCalls = 0;
    auto fallback = [&](auto const*, auto const*)
    {
        ++fallbackCalls;
        return false;
    };

    if (!tbhost::core0143::IsQuestTrivial(&with, &quest, fallback) || with.calls != 1 || fallbackCalls != 0)
    {
        std::fprintf(stderr, "expected the core member's true answer, calls=%d fallback=%d\n", with.calls, fallbackCalls);
        return 1;
    }
    with.trivial = false;
    if (tbhost::core0143::IsQuestTrivial(&with, &quest, fallback) || with.calls != 2 || fallbackCalls != 0)
    {
        std::fprintf(stderr, "expected the core member's false answer, calls=%d fallback=%d\n", with.calls, fallbackCalls);
        return 1;
    }

    WithoutMember without;
    auto fallbackTrue = [&](auto const*, auto const*)
    {
        ++fallbackCalls;
        return true;
    };
    if (!tbhost::core0143::IsQuestTrivial(&without, &quest, fallbackTrue) || fallbackCalls != 1)
    {
        std::fprintf(stderr, "a type without the member must use the fallback, fallback=%d\n", fallbackCalls);
        return 1;
    }

    int const callsBeforeNulls = fallbackCalls;
    if (tbhost::core0143::IsQuestTrivial<WithMember>(nullptr, &quest, fallback) || with.calls != 2)
    {
        std::fprintf(stderr, "a missing bot must not call the member\n");
        return 1;
    }
    if (tbhost::core0143::IsQuestTrivial(&with, static_cast<FakeQuest const*>(nullptr), fallback) || with.calls != 2)
    {
        std::fprintf(stderr, "a missing quest must not call the member\n");
        return 1;
    }
    if (fallbackCalls != callsBeforeNulls)
    {
        std::fprintf(stderr, "a missing bot or quest must not call the fallback\n");
        return 1;
    }

    // Quests.LowLevelHideDiff = -1 disables the non-classic low-level hide rule. ForeverCore's
    // Player::IsQuestTrivial adds the unsigned config to the quest level, so -1 wraps and returns
    // true for every non-classic quest at or below the bot's level (Player.cpp:16174). Classic
    // quests use the grey-line rule and keep the core answer.
    if (tbhost::core0143::ApplyLowLevelHideDiff(true, false, -1))
    {
        std::fprintf(stderr, "LowLevelHideDiff=-1 must not mark a non-classic quest trivial\n");
        return 1;
    }
    if (!tbhost::core0143::ApplyLowLevelHideDiff(true, true, -1))
    {
        std::fprintf(stderr, "a classic quest keeps the core grey-line answer with LowLevelHideDiff=-1\n");
        return 1;
    }
    if (tbhost::core0143::ApplyLowLevelHideDiff(false, true, -1))
    {
        std::fprintf(stderr, "a classic quest keeps the core false answer with LowLevelHideDiff=-1\n");
        return 1;
    }
    if (!tbhost::core0143::ApplyLowLevelHideDiff(true, false, 4) || !tbhost::core0143::ApplyLowLevelHideDiff(true, true, 4))
    {
        std::fprintf(stderr, "a non-negative LowLevelHideDiff keeps the core answer\n");
        return 1;
    }

    std::puts("PASS: quest-triviality compat helper");
    return 0;
}
