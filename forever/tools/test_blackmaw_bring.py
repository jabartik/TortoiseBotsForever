"""Core adapter boundaries. The executable fixtures exercise policy and dispatch."""
from pathlib import Path
import unittest

RUN = Path(__file__).resolve().parents[1] / 'src/host/run'


class BlackmawBring(unittest.TestCase):
    def test_initial_roster_and_spirit_proof(self):
        host = (RUN / 'TbRunFacts.cpp').read_text()
        party = host.split('void ReadParty(', 1)[1]
        self.assertLess(party.index('f.checkpointRoster.push_back(GuidKeyCompat(guid))'),
                        party.index('if (!e.present)'))
        proof = host.split('bool BlackmawSpiritDone() override', 1)[1].split('bool InstanceData(', 1)[0]
        self.assertIn('_c.map->GetId() != 2974', proof)
        self.assertIn('_c.map->GetInstanceId() != _c.rec->instanceId', proof)
        self.assertIn('script->GetBossState(6) == DONE', proof)

    def test_authority_before_dispatch(self):
        host = (RUN / 'TbRunTasks.cpp').read_text()
        bring, portal = host.split('static OrderAnswer BringToCave(', 1)[1].split('OrderAnswer UsePortal(', 1)
        dispatch = bring.index('BringPortalParty(')
        for check in ('!rec.commander.IsEmpty()', 'r.state != DungeonRun::State::Running', '!r.caveBringPending',
                      'r.portalRow != r.step', '!DungeonRun::CaveBringGate(r, gate)', 'map->GetId() != route->map',
                      'instance->GetOwningGroup() != lead->GetGroup()', 'script->GetBossState(route->bossState) != DONE',
                      'map->GetInstanceId() != rec.instanceId', '!RitualOwns(rec, bot, lead)',
                      '!rec.bound.count(bot->GetGUID())', 'GetHeightCompat(map,', 'h3::PreflightOrder('):
            with self.subTest(check=check):
                self.assertIn(check, bring[:dispatch])
        self.assertIn('WorldLocation const landing(route->map, route->x, route->y, route->z, 4.0f)', bring)
        routes = (RUN.parents[2].parent / 'runtime/DungeonRunApi.h').read_text()
        self.assertIn('{2974, 3479.572f, 2961.972f, 136.644f, 60, 3508, 3030, -60.687f, 8, 247207, 5, false}', routes)
        call = portal.index('return BringToCave(')
        for guard in ('rec.leader != lead->GetGUID()', 'kPlanFlagLandingOnly', 'kPlanFlagPartyBring',
                      'gather || !rec.run.portalPlayers.empty()', 'bots.size() != lead->GetGroup()->GetMembersCount()'):
            self.assertIn(guard, portal[:call])
        self.assertLess(call, portal.index('FindNearestGameObject('))

    # Lower Blackrock Spire past Omokk (#1265): the guarded route's own checks, and Blackmaw's row left as it was.
    def test_guarded_route_reads_the_landing_first(self):
        host = (RUN / 'TbRunTasks.cpp').read_text()
        bring = host.split('static OrderAnswer BringToCave(', 1)[1].split('OrderAnswer UsePortal(', 1)[0]
        self.assertLess(bring.index('LandingHostile(bots, map, gate)'), bring.index('BringPortalParty('))
        read = host.split('static std::string LandingHostile(', 1)[1].split('static OrderAnswer BringToCave(', 1)[0]
        for part in ('LoadGridsInRange(gate.x, gate.y', 'ReadRunnerPacks(', 'pack.reachYd + 5.0f', 'gate.entries', 'bot->FindMap() != map'):
            self.assertIn(part, read)
        self.assertIn('false, false, route->guarded)', bring)
        # The second order skips the start-point check only for a member just beside the landing.
        self.assertIn('bot->GetExactDist(route->x, route->y, route->z) <= DungeonRun::kBringRetryYd', bring)
        self.assertIn('!DungeonRun::AtBringSource(*route,', bring)
        self.assertIn('UnsummonPetTemporaryIfAny', bring)
        routes = (RUN.parents[2].parent / 'runtime/DungeonRunApi.h').read_text()
        self.assertIn('{229, -20, -352, 31.85f, 8, 57, -530, -5.88f, 8, 0, 0, true}', routes)

    def test_landing_read_takes_every_members_waking_range(self):
        # A follower can be woken farther out than the lead bot (lower level, larger reach): each member's own read.
        host = (RUN / 'TbRunTasks.cpp').read_text()
        read = host.split('static std::string LandingHostile(', 1)[1].split('static OrderAnswer BringToCave(', 1)[0]
        self.assertIn('for (Player* bot : bots)', read)
        self.assertIn('ReadRunnerPacks(bot,', read)
        self.assertIn('LandingHostile(bots, map, gate)', host)


if __name__ == '__main__':
    unittest.main()
