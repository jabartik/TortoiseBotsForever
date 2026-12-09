#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace ai
{

// ForeverCore's quest_template holds all expansions (0..11) plus Forever's custom
// re-IDs (91xxx / 99xxx) and Forever's live-imported quests (Expansion -2). Bots may
// work Expansion 0, Expansion -2 and those custom bands, and need both a spawned giver
// and a spawned ender.
inline bool IsForeverCustomQuestId(std::uint32_t questId)
{
    return (questId >= 91000u && questId < 92000u) || (questId >= 99000u && questId < 100000u);
}

namespace detail
{

inline char LowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? char(c - 'A' + 'a') : c;
}

inline bool IsAsciiLetter(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

// Case-insensitive substring test over ASCII; non-ASCII bytes compare literally.
inline bool ContainsAsciiCaseInsensitive(std::string_view haystack, std::string_view needle)
{
    if (needle.empty())
        return true;
    if (needle.size() > haystack.size())
        return false;
    for (std::size_t start = 0; start + needle.size() <= haystack.size(); ++start)
    {
        std::size_t i = 0;
        while (i < needle.size() && LowerAscii(haystack[start + i]) == LowerAscii(needle[i]))
            ++i;
        if (i == needle.size())
            return true;
    }
    return false;
}

// Case-insensitive whole-word test over ASCII: a match must start and end at the string edge or at a letter boundary.
inline bool ContainsAsciiWholeWordCaseInsensitive(std::string_view haystack, std::string_view word)
{
    if (word.empty() || word.size() > haystack.size())
        return false;
    for (std::size_t start = 0; start + word.size() <= haystack.size(); ++start)
    {
        std::size_t i = 0;
        while (i < word.size() && LowerAscii(haystack[start + i]) == LowerAscii(word[i]))
            ++i;
        if (i != word.size())
            continue;
        bool const startsAtBoundary = start == 0 || !IsAsciiLetter(haystack[start - 1]);
        bool const endsAtBoundary = start + word.size() == haystack.size() || !IsAsciiLetter(haystack[start + word.size()]);
        if (startsAtBoundary && endsAtBoundary)
            return true;
    }
    return false;
}

} // namespace detail

// Explicit ids of Expansion -2 rows whose title does not look like junk but that bots must still refuse.
// Empty in this change; the lead adds ids when a row slips through the title rule.
inline constexpr std::array<std::uint32_t, 0> kDeniedForeverQuestIds{};

// Expansion -2 junk rows: placeholder, bugged, test, unused and Legacy Reward quests. The title rule is the
// general filter; kDeniedForeverQuestIds catches rows whose title looks normal. Only Expansion -2 is denied:
// vanilla has real quests named "Test of ..." and "The Challenge".
inline bool IsDeniedForeverQuest(std::uint32_t questId, std::string_view title)
{
    static constexpr std::string_view kDenyWords[] = {
        "bugged", "[ph]", "legacy reward", "zzold", "unused", "deprecated", "[dnt]", "nyi" };
    for (std::string_view word : kDenyWords)
        if (detail::ContainsAsciiCaseInsensitive(title, word))
            return true;

    // "test" and "challenge" deny as whole words only: "Test Quest" and "The Challenge" deny, "Testament", "Contest"
    // and the real Hyjal quest "Challenger of the Gods" (93521) do not.
    if (detail::ContainsAsciiWholeWordCaseInsensitive(title, "test"))
        return true;
    if (detail::ContainsAsciiWholeWordCaseInsensitive(title, "challenge"))
        return true;

    return std::find(kDeniedForeverQuestIds.begin(), kDeniedForeverQuestIds.end(), questId) != kDeniedForeverQuestIds.end();
}

// The one quest scope rule: pickup and travel both use it, so a quest and its destination cannot disagree.
inline bool QuestInBotScope(std::uint32_t questId, std::int32_t expansion, std::string_view title)
{
    bool const inScope = expansion == 0 || expansion == -2 || IsForeverCustomQuestId(questId);
    return inScope && !(expansion == -2 && IsDeniedForeverQuest(questId, title));
}

// One travel relation row: a starter (giver) row is a pickup destination and needs the pickup's spawned giver+ender
// eligibility, so a spawned starter with no spawned ender is never offered. A turn-in row keeps the scope rule only:
// an item-started quest has no spawned giver (UseQuestGiverItem accepts it) but still has a reward NPC to walk to.
inline bool QuestRelationRowInTravelScope(bool starter, bool inScope, bool pickupEligible)
{
    return inScope && (!starter || pickupEligible);
}

inline bool IsVanillaOrCustomQuest(std::uint32_t questId, std::int32_t expansion, bool hasSpawnedGiver, bool hasSpawnedEnder, std::string_view title)
{
    if (!hasSpawnedGiver || !hasSpawnedEnder)
        return false;
    return QuestInBotScope(questId, expansion, title);
}

// When two in-scope quests share a title, Forever's custom re-ID wins over the retail copy;
// if both or neither are custom, the lower ID wins.
inline bool PreferQuestByTitle(std::uint32_t candidateId, std::uint32_t existingId)
{
    if (existingId == 0u)
        return true;
    bool const candCustom = IsForeverCustomQuestId(candidateId);
    bool const existCustom = IsForeverCustomQuestId(existingId);
    if (candCustom != existCustom)
        return candCustom;
    return candidateId < existingId;
}

// An objective with no known source must be abandoned after a bounded number of failed ticks
// so the bot never loops on an unresolvable quest forever.
inline bool ShouldDropUnresolvableQuest(std::uint32_t failedTicks, std::uint32_t maxFailedTicks = 10u)
{
    return maxFailedTicks > 0u && failedTicks >= maxFailedTicks;
}

} // namespace ai
