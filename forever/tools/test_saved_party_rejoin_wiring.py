#!/usr/bin/env python3
"""Wiring pins: a bot that is already a member of the player's saved party needs no free place on `.bot add`, and
`.bot remove` / `.bot uninvite` work on an offline bot member of the player's own party. The pure rule is tested in
forever/tools/test_saved_party_rejoin.cpp."""
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
HDR = (ROOT / "forever/src/TbBotMgr.h").read_text()
CMD = (ROOT / "forever/src/host/player/TbPlayerCmd.cpp").read_text()
PURE = (ROOT / "forever/src/host/player/TbSavedPartyPure.h").read_text()
DOCS = (ROOT / "docs/play/commands/roster-and-hiring.md").read_text()


def body(source, begin, end):
    return source[source.index(begin):source.index(end, source.index(begin))]


class SavedPartyRejoinWiring(unittest.TestCase):
    def test_login_counts_the_bots_own_saved_place(self):
        self.assertIn('#include "host/player/TbSavedPartyPure.h"', MGR)
        self.assertIn("static bool GroupHolds(Group const* group, ObjectGuid characterGuid);", HDR)
        self.assertIn("bool InOtherGroup(ObjectGuid characterGuid, Group const* exceptGroup) const;", HDR)
        login = body(MGR, "std::string BotMgr::Login(", "bool BotMgr::Logout(")
        self.assertIn("player::MembersCountingOwnPlace(group->GetMembersCount(),", login)
        self.assertIn("GroupHolds(group, characterGuid)", login)
        self.assertIn("InOtherGroup(characterGuid, group)", login)
        self.assertLess(login.index("MembersCountingOwnPlace("), login.index("raidgroups::PlanJoin("))

    def test_login_never_pulls_a_bot_out_of_another_players_saved_party(self):
        login = body(MGR, "std::string BotMgr::Login(", "bool BotMgr::Logout(")
        guard = "if (InOtherGroup(characterGuid, group))"
        self.assertIn(guard, login)
        self.assertIn("it must leave that party before it can join yours", login)
        self.assertLess(login.index(guard), login.index("BeginLogin(characterGuid)"))

    def test_login_counts_each_saved_member_once_during_a_reconnect(self):
        login = body(MGR, "std::string BotMgr::Login(", "bool BotMgr::Logout(")
        self.assertIn("player::OnWayAddsMember(other.wantParty, other.master == master, GroupHolds(group, guid))",
                      login)
        self.assertLess(login.index("MembersCountingOwnPlace("), login.index("OnWayAddsMember("))
        self.assertLess(login.index("OnWayAddsMember("), login.index("raidgroups::PlanJoin("))
        self.assertIn("inline bool OnWayAddsMember(bool wantParty, bool sameMaster, bool groupHoldsPlace)", PURE)
        self.assertIn("return wantParty && sameMaster && !groupHoldsPlace;", PURE)

    def test_join_party_counts_the_bots_own_saved_place_too(self):
        join = body(MGR, "std::string BotMgr::JoinParty(", "void BotMgr::BindMaster(")
        self.assertIn("player::MembersCountingOwnPlace(group->GetMembersCount(),", join)
        self.assertIn("GroupHolds(group, bot->GetGUID())", join)
        self.assertIn("if (saved.inAnotherGroup)", join)
        self.assertLess(join.index("MembersCountingOwnPlace("), join.index("raidgroups::PlanJoin("))

    def test_remove_works_on_an_offline_member_of_the_players_own_party(self):
        self.assertIn('#include "host/player/TbSavedPartyPure.h"', CMD)
        helper = body(CMD, "bool HandleOfflinePartyMember(", "bool HandleAdd(")
        self.assertIn("MayManageOfflineMember(caller.gm,", helper)
        self.assertIn("IsOfflinePartyMember(facts)", helper)
        self.assertIn("group->RemoveMember(entry->Guid, GROUP_REMOVEMETHOD_DEFAULT)", helper)
        self.assertIn('Say(player, "TortoiseBots: " + std::string(verb) + " " + '
                      'std::string(entry->Name) + ": ok left your party");', helper)
        self.assertIn("BotMgr::Instance().GroupHolds(group, entry->Guid)", helper)
        self.assertIn("BotMgr::Instance().InOtherGroup(entry->Guid, group)", helper)
        self.assertLess(helper.index("IsOfflinePartyMember("), helper.index("group->RemoveMember("))
        remove = body(CMD, "bool HandleRemove(", "bool HandleOrderVerb(")
        self.assertIn('HandleOfflinePartyMember(player, caller, scope, "remove", name)', remove)
        dispatch = body(CMD, "bool Dispatch(Player* player", "bool OnCommand(")
        self.assertIn('if (verb == "logout" || verb == "remove")', dispatch)
        self.assertIn("return HandleRemove(player, caller, scope, AfterFirstWord(rest));", dispatch)

    def test_uninvite_works_on_an_offline_member_of_the_players_own_party(self):
        uninvite = body(CMD, "bool HandleUninvite(", "std::string SummonUsage(")
        self.assertIn('HandleOfflinePartyMember(player, caller, scope, "uninvite", name)', uninvite)
        self.assertLess(uninvite.index("ResolveBot(name, bot, code)"),
                        uninvite.index('HandleOfflinePartyMember(player, caller, scope, "uninvite", name)'))

    def test_docs_follow_the_code(self):
        self.assertIn("own saved place", DOCS)
        self.assertIn("offline member of your party", DOCS)
        self.assertIn("saved party of another player's group", DOCS)


if __name__ == "__main__":
    unittest.main()
