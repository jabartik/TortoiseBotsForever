
#include "playerbot/playerbot.h"
#include "PartyMemberToResurrect.h"
#include "Corpse.h"

#include <algorithm>
#include <map>
#include <vector>

#include "playerbot/GroupMembers.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/death/PartyRaisePolicy.h"
using namespace ai;

class IsTargetOfResurrectSpell : public SpellEntryPredicate
{
public:
    virtual bool Check(SpellInfo const* spell) override
    {
        for (size_t i = 0, n = std::min<size_t>(3, spell->GetEffects().size()); i < n; ++i)
        {
            uint32 eff = spell->GetEffects()[i].Effect;
            if (eff == SPELL_EFFECT_RESURRECT ||
                eff == SPELL_EFFECT_RESURRECT_NEW ||
                eff == SPELL_EFFECT_SELF_RESURRECT)
                return true;
        }
        return false;
    }

};

class FindDeadPlayer : public FindPlayerPredicate, public PlayerbotAIAware
{
public:
    FindDeadPlayer(PlayerbotAI* ai, PartyMemberValue* value) : PlayerbotAIAware(ai), value(value) {}

    virtual bool Check(Unit* unit) override
    {
        Player* player = dynamic_cast<Player*>(unit);

        if (player)
        {
			if (player->HasPlayerFlag(static_cast<PlayerFlags>(PLAYER_FLAGS_GHOST)) && player->InBattleground())
				return false;
		}

        // Leave range handling to the resurrection action's reach prerequisite.
        // Filtering here made a corpse disappear before the mature movement
        // action could close to spell range.
        return player && !player->IsResurrectRequested() &&
            sServerFacade.getDeathState(player) == CORPSE &&
            !value->IsTargetOfSpellCast(player, predicate);
    }

private:
    PartyMemberValue* value;
    IsTargetOfResurrectSpell predicate;
};

Unit* PartyMemberToResurrect::Calculate()
{
    // R1: in a party led by a real player (five-man dungeon, or outdoors) an out-of-combat
    // healer goes to a dead member beyond the 60 yd spell sight: the player first, then the
    // nearest, skipping a body whose way was refused.
    bool const inDungeon = ai->InPlayerLedDungeon();
    bool const outdoors = ai->InPlayerLedOutdoors();
    if ((inDungeon || outdoors) && !bot->IsInCombat() && bot->GetGroup())
    {
        IsTargetOfResurrectSpell predicate;
        Player* const master = GetMaster();
        std::vector<TortoiseBots::partyraise::RaiseCandidate> candidates;
        std::map<uint64, Player*> byKey;
        ObjectGuid const walkingTo = inDungeon ? ai->PartyRaiseWalkGoal() : ObjectGuid{};
        Player* walkingBody = nullptr;
        Player* releasedLeader = nullptr;
        float releasedBodyYd = 0.0f;
        bool livingMemberFighting = false;
        struct DeadMember { std::uint32_t unreadMs; float yd; Player* member; };
        std::vector<DeadMember> dead;
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
        {
            if (!member || member == bot || !member->IsInWorld())
                continue;
            Corpse* const released = inDungeon ? ai->ReleasedDungeonLeaderCorpse(member) : nullptr;
            if (!released && member->FindMap() != bot->FindMap())
                continue;
            ai->NotePartyRaiseMemberState(member);
            if (member->IsAlive())
            {
                if (member->IsInCombat())
                    livingMemberFighting = true;
                continue;
            }
            if (!released && (member->HasPlayerFlag(PLAYER_FLAGS_GHOST) || member->IsResurrectRequested() ||
                sServerFacade.getDeathState(member) != CORPSE || !member->IsVisible()))
                continue;
            if ((released && ai->PartyRaiseUnreachable(member)) ||
                IsTargetOfSpellCast(member, predicate, released ? released->GetGUID() : ObjectGuid{}))
                continue;
            if (member->GetGUID() == walkingTo)
                walkingBody = member;
            if (released)
            {
                releasedLeader = member;
                releasedBodyYd = bot->GetDistance(released);
                continue;
            }
            dead.push_back({ ai->PartyRaiseUnreadMs(member), bot->GetDistance(member), member });
        }
        if (releasedLeader && (!livingMemberFighting || releasedBodyYd <= sPlayerbotAIConfig.sightDistance) &&
            !ai->PartyRaiseBlocked(releasedLeader))
        {
            if (!walkingTo.IsEmpty() && walkingBody != releasedLeader)
                ai->ClearPartyRaiseWalkGoal();
            return releasedLeader;
        }
        if (!walkingTo.IsEmpty())
        {
            if (walkingBody && walkingBody != releasedLeader && !livingMemberFighting && !ai->PartyRaiseBlocked(walkingBody))
                return walkingBody;
            ai->ClearPartyRaiseWalkGoal();
        }
        // A tick has a few path searches, so the refused bodies take turns: the one read longest ago first, then the
        // nearest. Which body is raised is still the pick's choice below.
        std::stable_sort(dead.begin(), dead.end(), [](DeadMember const& a, DeadMember const& b)
            { return a.unreadMs != b.unreadMs ? a.unreadMs > b.unreadMs : a.yd < b.yd; });
        for (DeadMember const& body : dead)
        {
            Player* const member = body.member;
            uint64 const key = uint64(member->GetGUID().GetCounter());
            TortoiseBots::partyraise::RaiseCandidate c;
            c.bodyKey = key;
            c.isPlayer = member == master;
            c.distanceYd = body.yd;
            c.deadUnreleased = true;
            c.skipped = ai->PartyRaiseBlocked(member);
            c.sameInstanceCopy = true;
            candidates.push_back(c);
            byKey[key] = member;
        }
        TortoiseBots::partyraise::RaiseFacts facts;
        facts.scope = inDungeon ? TortoiseBots::partyraise::RaiseScope::Dungeon
                                : TortoiseBots::partyraise::RaiseScope::Outdoors;
        facts.botInCombat = false;
        facts.livingMemberFighting = livingMemberFighting;
        facts.sightYd = sPlayerbotAIConfig.sightDistance;
        facts.outdoorYd = sPlayerbotAIConfig.reactDistance;
        uint64 const pick = TortoiseBots::partyraise::PickRaiseTarget(facts, candidates);
        if (pick)
        {
            auto itr = byKey.find(pick);
            if (itr != byKey.end())
                return itr->second;
        }
        return nullptr;
    }

	FindDeadPlayer finder(ai, this);
    return FindPartyMember(finder);
}
