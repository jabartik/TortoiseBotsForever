"""Area-spell safety wiring (forever ticket: area spells, uninvolved enemies, the running channel). The pure rules are in
tools/test_area_spell_safety_policy.cpp; this checks that production reads them, and that the cast-start guards and the
running channel's stop read ONE area function (otherwise a mage starts and cancels Blizzard over and over)."""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
AI = ROOT / "ai/playerbot"
GENERIC = (AI / "strategy/actions/GenericSpellActions.cpp").read_text()
CUSTOM = (AI / "strategy/actions/CastCustomSpellAction.cpp").read_text()
ITEMS = (AI / "strategy/actions/UseItemAction.cpp").read_text()
ENEMY_AREA = (AI / "strategy/actions/EnemyAreaSpell.h").read_text()
ENGINE = (AI / "strategy/Engine.cpp").read_text()
CHAT = (AI / "PlayerbotAI.cpp").read_text()
TARGET = (AI / "strategy/values/TargetValue.cpp").read_text()
AOE = (AI / "strategy/values/AoeValues.cpp").read_text()
TRIGGERS = (AI / "strategy/triggers/GenericTriggers.cpp").read_text()
POLICY = (AI / "policy/combat/AreaSpellSafetyPolicy.h").read_text()
KEEP = (AI / "policy/combat/AreaChannelKeepPolicy.h").read_text()
CHARM = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()
# The definition, not the forward declaration above the action veto.
CHARM_AREA_VETO = ("bool BlocksAreaSpell(PlayerbotAI* ai, Player* bot, SpellInfo const* info, Unit* target, bool explicitDst,\n"
                   "    float dstX, float dstY, float dstZ)\n{")
CHANNELS = {
    "mage": (AI / "strategy/mage/MageTriggers.cpp").read_text(),
    "hunter": (AI / "strategy/hunter/HunterTriggers.cpp").read_text(),
    "warlock": (AI / "strategy/warlock/WarlockTriggers.cpp").read_text(),
    "druid": (AI / "strategy/druid/DruidTriggers.cpp").read_text(),
}


def body(text, start, end="\n}\n"):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


class AreaSpellSafetyWiringTest(unittest.TestCase):
    def test_start_guards_and_running_channel_read_one_area_function(self):
        self.assertIn("inline bool GuardedAreaOf(", ENEMY_AREA)
        self.assertIn("GuardedAreaOf(info, atTarget, radius, reach)", body(GENERIC, "bool BreaksCcInArea("))
        self.assertIn("GuardedAreaOf(info, atTarget, radius, reach)", body(GENERIC, "bool UninvolvedEnemyInArea("))
        running = body(TARGET, "bool RunningAreaOf(")
        self.assertIn("ai::GuardedAreaOf(spell->m_spellInfo, atTarget, radius, reach)", running)
        # the running channel's crowd-control scan uses the reach, never the raw data radius (30-35 yd cast range)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertIn("BreakableCcNear(x, y, z, mapId, ai::AreaChannelCcReach(reach))", stop)
        self.assertNotIn("EnemyAreaOf(", stop)

    def test_uninvolved_enemies_veto_only_the_strategy_cast(self):
        useful = body(GENERIC, "bool CastSpellAction::isUseful()")
        self.assertIn("UninvolvedEnemyInArea(ai, bot, sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE), spellTarget)", useful)
        # a player's chat order casts through CastCustomSpellAction and never reaches the veto
        self.assertNotIn("UninvolvedEnemyInArea", CUSTOM)
        self.assertNotIn("isUseful", CUSTOM)
        self.assertIn("inline bool AreaSafetyVetoes(bool playerOrder", POLICY)

    def test_every_area_row_counts_for_the_spell_it_casts(self):
        rows = {
            "mage/ArcaneMageStrategy.cpp": ["ranged medium aoe::flamestrike", "ranged medium aoe::blizzard"],
            "mage/FireMageStrategy.cpp": ["ranged medium aoe::flamestrike"],
            "mage/FrostMageStrategy.cpp": ["ranged light aoe::cone of cold", "ranged medium aoe after opener::flamestrike",
                                           "ranged pack aoe::blizzard", "ranged medium aoe::blizzard"],
            "hunter/HunterStrategy.cpp": ["ranged medium aoe::volley"],
            "warlock/WarlockStrategy.cpp": ["ranged medium aoe::rain of fire"],
            "shaman/ElementalShamanStrategy.cpp": ["ranged light aoe::chain lightning"],
            "druid/BalanceDruidStrategy.cpp": ["ranged medium aoe::hurricane"],
        }
        for path, names in rows.items():
            text = (AI / "strategy" / path).read_text()
            for name in names:
                spell = name.split("::")[1]
                self.assertRegex(text, '"%s",\\s*NextAction::array\\(0, new NextAction\\("%s"' % (name, spell), path)
        self.assertIn('TwoTriggers(ai, "ranged medium aoe::chain lightning"',
                      (AI / "strategy/triggers/TriggerContext.h").read_text())
        self.assertIn('GetTrigger("ranged medium aoe::blizzard")', CHANNELS["mage"])

    def test_tank_and_swing_copy_rules(self):
        veto = body(GENERIC, "bool UninvolvedEnemyInArea(")
        self.assertIn("ai::AreaAroundCaster(atTarget, info->DmgClass == SPELL_DAMAGE_CLASS_MELEE)", veto)
        self.assertIn("ai::UninvolvedVetoApplies(aroundCaster, ai->IsTank(bot))", veto)
        self.assertIn("ai::UninvolvedVetoApplies(true, ai->IsTank(bot))", body(TARGET, "bool CcGuard::UninvolvedEnemyInSwingReach("))
        for path, action in (("rogue/RogueActions.h", "class CastBladeFlurryAction"),
                             ("warrior/WarriorActions.h", "class CastSweepingStrikesAction")):
            text = (AI / "strategy" / path).read_text()
            self.assertIn("UninvolvedEnemyInSwingReach()", body(text, action, "};"), path)
        # Flare does no damage: neither guard judges it.
        self.assertIn("ai::AreaSpellHarmless(spellInfo->Id)", body(ENEMY_AREA, "inline bool GuardedAreaOf(", "\n    }\n"))

    def test_traps_and_fire_totem_blasts_are_judged_by_the_caster(self):
        # The trap and totem cast spells only summon (Fire Nova is a dummy): the area is known so GuardedAreaOf judges it,
        # around the caster; a trap with the wider uninvolved reach, the crowd-control guard with the normal one.
        guarded = body(ENEMY_AREA, "inline bool GuardedAreaOf(", "\n    }\n")
        self.assertIn("atTarget = !ai::AreaStandsByCaster(spellInfo->Id);", guarded)
        veto = body(GENERIC, "bool UninvolvedEnemyInArea(")
        self.assertIn("ai::UninvolvedReach(info->Id, radius, reach)", veto)
        self.assertIn("inline float UninvolvedReach(std::uint32_t spellId", POLICY)
        cc = body(GENERIC, "bool BreaksCcInArea(")
        self.assertNotIn("UninvolvedReach", cc)

    def test_fire_nova_is_judged_at_the_fire_totem(self):
        centre = body(GENERIC, "WorldObject* OwnAreaCentre(")
        self.assertIn("ai::FiresFromFireTotem(info->Id)", centre)
        self.assertIn("bot->m_SummonSlot[SUMMON_SLOT_TOTEM]", centre)
        for guard in ("bool BreaksCcInArea(", "bool UninvolvedEnemyInArea("):
            self.assertIn("atTarget ? static_cast<WorldObject*>(spellTarget) : OwnAreaCentre(bot, info);",
                          body(GENERIC, guard), guard)

    def test_the_charm_veto_judges_fire_nova_at_the_fire_totem(self):
        # A mind-controlled ally beside the totem, the shaman 18 yd away: the blast comes from the totem.
        veto = body(CHARM, CHARM_AREA_VETO)
        self.assertIn("bool const totemBlast = FiresFromFireTotem(info->Id);", veto)
        # The spell is a dummy with no area in its data, so it is named an area, in a bot-led run too.
        self.assertIn("bool const area = totemBlast || scripted ||", veto)
        centre = veto[veto.index("else if (totemBlast)"):veto.index("else if (info->Targets & TARGET_FLAG_DEST_LOCATION)")]
        self.assertIn("OwnAreaCentre(bot, info)", centre)
        self.assertNotIn("selfCentred = true", centre)    # else a bot-led run measures from the shaman again
        # One helper for the charmed ally and the held bystander: no second reading of the totem slot.
        self.assertIn("OwnAreaCentre(bot, info)", body(CHARM, "bool HeldBystanderBlocksSpell("))
        self.assertNotIn("SUMMON_SLOT_TOTEM", CHARM)
        self.assertIn("WorldObject* OwnAreaCentre(Player* bot, SpellInfo const* spellInfo);", ENEMY_AREA)

    def test_the_charm_veto_judges_a_totem_or_trap_at_the_caster(self):
        # Magma Totem and Explosive Trap only summon, so no spell data shows their area. A bot-led group asks by the
        # caster's place; a player-led group keeps GuardedAreaOf, which knows them.
        helper = body(CHARM, "bool StandingAreaReachesCharmed(")
        self.assertIn("CharmedAllyStandingAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, spellId,", helper)
        self.assertIn("bot->GetDistance(member)", helper)
        self.assertIn("member->GetMapId() == bot->GetMapId()", helper)
        veto = body(CHARM, CHARM_AREA_VETO)
        self.assertIn("if (!charmed.playerLed && CharmedAllyStandingAreaYd(info->Id) > 0.0f)", veto)
        ask = veto.index("return StandingAreaReachesCharmed(bot, charmed, keyOn, info->Id);")
        self.assertLess(veto.index("if (charmed.count == 0)"), ask)
        self.assertLess(ask, veto.index("ai::AreaSpellGroundPoint("))

    def test_the_charm_hold_refuses_the_totem_action_itself(self):
        # The action aims at the shaman, so neither the area test nor the aimed test would refuse it, and the shaman would
        # try the refused cast again and again.
        action = body(CHARM, "bool CharmedAllyVeto(")
        read = 'uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());'
        ask = action.index("StandingAreaReachesCharmed(bot, charmed, keyOn, spellId)")
        player_led_end = action.index("bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield;")
        self.assertLess(player_led_end, ask)
        self.assertIn(read, action[player_led_end:ask])
        self.assertLess(ask, action.index("if (!cleave && !area)", player_led_end))

    def test_the_guide_hold_reads_the_area_action_as_before(self):
        # The guide's hold reads IsAreaDamageAction too: the totem and trap are not added there.
        self.assertNotIn("StandingArea", body(CHARM, "bool IsAreaDamageAction("))
        self.assertNotIn("StandingArea", body(CHARM, "bool GuideHoldVeto("))

    def test_the_charm_veto_counts_every_jump_of_a_chain(self):
        # Chain Lightning and a mind-controlled ally two jumps from the target.
        helper = body(ENEMY_AREA, "inline float ChainJumpsReach(", "\n    }\n")
        self.assertIn("if (IsChainSpell(spellInfo))", helper)
        self.assertIn("reach + radius * static_cast<float>(effect.ChainTargets - 2)", helper)
        veto = body(CHARM, CHARM_AREA_VETO)
        self.assertIn("reach = ChainJumpsReach(info, areaRadius, reach);", veto)    # a player leads
        self.assertIn("ChainJumpsReach(info, areaRadius, kCharmedAllyAreaYd) - kCharmedAllyAreaYd;", veto)
        self.assertIn("member->GetDistance(x, y, z) - jumpsYd;", veto)            # a bot leads
        self.assertIn("bot->GetDistance(member) - jumpsYd, selfCentred);", veto)
        bystander = body(CHARM, "bool HeldBystanderBlocksSpell(")
        self.assertIn("ChainJumpsReach(info, radius,", bystander)
        self.assertNotIn("ChainTargets", bystander)

    def test_a_players_order_reaches_the_veto(self):
        # `do blizzard`: PlayerbotAI chat -> DoSpecificAction -> Engine::ExecuteAction -> isUseful
        self.assertIn('DoSpecificAction(filtered.substr(filtered.find(\' \') + 1), Event("do", "", &fromPlayer));',
                      body(CHAT, "void PlayerbotAI::HandleCommand("))
        queued = body(CHAT, "void PlayerbotAI::HandleCommands()")
        self.assertIn("ObjectGuid const ownerGuid = holder.GetOwnerGuid();", queued)
        self.assertIn("ObjectAccessor::FindConnectedPlayer(ownerGuid)", queued)
        self.assertRegex(queued, r"if \(!ownerGuid.IsEmpty\(\) && !owner\)\s+continue;")
        self.assertIn('DoSpecificAction(command.substr(3), Event("do", "", owner));', queued)
        action = body(CHAT, "bool PlayerbotAI::DoSpecificAction(")
        self.assertIn("engine->ExecuteAction(name, event)", action)
        self.assertLess(action.index("Player* requester = event.getOwner();"), action.index("engine->ExecuteAction("))
        event = (AI / "strategy/Event.cpp").read_text()
        construct = body(event, "Event::Event(std::string source, std::string param, Player* owner)")
        self.assertIn("ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty)", construct)
        self.assertIn("ObjectAccessor::FindConnectedPlayer(ownerGuid)", body(event, "Player* Event::getOwner() const"))
        run = body(ENGINE, "ActionResult Engine::ExecuteAction(")
        self.assertIn("bool const ordered = PlayerOrderedEvent(ai, event);", run)
        self.assertIn("ai::IsPlayerOrder(", ENGINE)
        self.assertLess(run.index("check.Mark(action, ordered);"), run.index("action->isUseful()"))
        self.assertIn("check.Unmark();", run)
        self.assertIn("marked->SetPlayerOrder(false);", ENGINE)
        useful = body(GENERIC, "bool CastSpellAction::isUseful()")
        self.assertIn("!playerOrder && ai::AreaSafetyVetoes(playerOrder,", useful)
        for path in ("rogue/RogueActions.h", "warrior/WarriorActions.h"):
            self.assertIn("!playerOrder && CcGuard(ai).UninvolvedEnemyInSwingReach()", (AI / "strategy" / path).read_text())

    def test_a_players_order_skips_the_fight_clock_of_blizzard(self):
        # A player's order can skip the opener wait even while the fight is fresh.
        useful = body((AI / "strategy/mage/MageActions.h").read_text(), "class CastBlizzardAction", "\n\t};")
        self.assertIn("if (!CastSpellAction::isUseful())", useful)
        self.assertIn("if (playerOrder || ai->MageAreaOpenerOver())", useful)

    def test_a_players_channel_outlives_the_target_count_at_its_start(self):
        # An ordered Volley or Blizzard on an idle pack has pulled nothing yet: the count of targets does not stop it.
        run = body(ENGINE, "ActionResult Engine::ExecuteAction(")
        self.assertIn("ai->NoteOrderedChannel(channelBefore)", run, "an ordered channel is not told from the bot's own")
        self.assertIn("ai->NoteOrderedChannel(channelBefore)", CUSTOM)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertIn("ai->OrderedChannelSpared(spell)", stop)
        volley = body(CHANNELS["hunter"], "bool VolleyChannelCheckTrigger::IsActive()")
        self.assertRegex(volley, r"return !ai->OrderedChannelSpared\(spell\) &&[^;]*< 2;")

    def test_blizzard_and_rain_of_fire_count_the_pack_in_the_running_area(self):
        for name, trigger in (("mage", "Blizzard"), ("warlock", "RainOfFire")):
            with self.subTest(spell=trigger):
                check = body(CHANNELS[name], "bool %sChannelCheckTrigger::IsActive()" % trigger)
                self.assertIn("return ccGuard.AreaChannelStop(spell, kAreaChannelKeepEnemies);", check)
                self.assertNotIn("attackers count", check)
                self.assertNotIn("AoeCountValue::CountFor", check)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertIn("FightingInArea(info, x, y, z, mapId, radius, minimum) >= minimum", stop)

    def test_two_enemies_keep_a_cast_from_replacing_the_area_channel(self):
        self.assertRegex(KEEP, r"kAreaChannelKeepEnemies\s*=\s*2;")
        self.assertIn("facts.enemiesInside >= kAreaChannelKeepEnemies", KEEP)

    def test_the_fight_counts_master_and_controlled_units(self):
        fights = body(TARGET, "bool CcGuard::FightsGroup(")
        self.assertIn("ai->GetMaster()", fights)
        self.assertIn("member->m_Controlled", fights)
        self.assertIn("ai::AnyOfPartyUnits(party,", fights)

    def test_players_cones_and_emergencies(self):
        scan = body(TARGET, "bool CcGuard::UninvolvedEnemyNear(")
        self.assertIn("f.playerControlled = unit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;", scan)
        self.assertIn("ai::InCone(", scan)
        self.assertLess(scan.index("ai::SpellHitsUnit("), scan.index("IsValidAttackTarget("))
        self.assertIn("f.combatReach = unit->GetCombatReach();", scan)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        # The stop asks the area's one enemy count, which the own channel's kept casts read too.
        self.assertIn("FightingInArea(info, x, y, z, mapId, radius, minimum)", stop)
        self.assertIn("ai::CountsAsFightingInChannel(", body(TARGET, "uint32 CcGuard::FightingInArea("))
        veto = body(GENERIC, "bool UninvolvedEnemyInArea(")
        self.assertIn("ai::IsEmergencyAreaSpell(info->Id) && HitInMelee(ai, bot)", veto)
        self.assertIn("ConeDegreesOf(info)", veto)
        area = body(ENEMY_AREA, "inline bool EnemyAreaOf(", "\n    }\n")
        self.assertIn("ai::AreaEffectAtDest(enemyArea, targetA)", area)
        self.assertIn("ai::TakeWiderArea(", area)

    def test_the_uninvolved_scan_reads_the_sight_list_and_the_pure_rule(self):
        scan = body(TARGET, "bool CcGuard::UninvolvedEnemyNear(")
        self.assertIn('"possible targets no los"', scan)
        self.assertIn("ai::AnyUninvolvedEnemyInArea(possible", scan)
        for kind in ("critter", "totem", "trigger", "unselectable", "petOrGuardian", "fightsGroup"):
            self.assertIn("f." + kind, scan)
        self.assertIn("IsValidAttackTarget(unit, spell)", scan)

    def test_every_area_channel_check_calls_the_one_stop(self):
        for name, text in CHANNELS.items():
            self.assertIn("ccGuard.AreaChannelStop(spell", text, name)
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertIn("ai::AreaChannelShouldStop(watch, info->Id, now,", stop)
        self.assertIn("look.fightingEnemyInside = FightingInArea(", stop)

    def test_channel_checks_retire_stale_watches_even_for_other_bots(self):
        stop = body(TARGET, "bool CcGuard::AreaChannelStop(")
        self.assertRegex(stop, r"if \(now - lastPruneMs >= ai::kAreaChannelStaleMs\)\s*\{")
        self.assertIn("for (auto it = watches.begin(); it != watches.end();)", stop)
        self.assertRegex(stop, r"if \(now - it->second.lastLookMs > ai::kAreaChannelStaleMs\)\s+it = watches.erase\(it\);")
        self.assertRegex(stop, r"if \(stop\)\s+watches.erase\(key\);\s+else\s+watches\[key\] = watch;")

    def test_the_engine_keeps_the_own_area_channel(self):
        # Both ways an action runs: the queue of a tick and a directly executed action.
        self.assertIn("if (isUseful && action->HoldsForOwnAreaChannel(event.IsPlayerOrder()))", ENGINE)
        self.assertIn("if (isUseful && action->HoldsForOwnAreaChannel(ordered))", ENGINE)
        holds = body(GENERIC, "bool CastSpellAction::HoldsForOwnAreaChannel(")
        self.assertIn("facts.threatDrop = DropsThreat();", holds)
        self.assertIn("guard.RunningAreaEnemies(channel, ai::kAreaChannelKeepEnemies,", holds)
        hunter = (AI / "strategy/hunter/HunterActions.h").read_text()
        disengage = body(hunter, "class CastDisengageAction", "\n    };\n")
        self.assertIn("bool DropsThreat() const override { return true; }", disengage)

    def test_the_area_check_is_held_while_the_bot_cannot_cast(self):
        hold = body(TRIGGERS, "bool AoeTrigger::HoldCheck()")
        self.assertIn("ai::AreaCheckHeld(bot->IsNonMeleeSpellCast(false, false, true), "
                      "ai->SpellGlobalCooldownRemainingMs())", hold)
        self.assertIn("bool HoldCheck() override;", (AI / "strategy/triggers/GenericTriggers.h").read_text())
        self.assertIn("ai::TriggerCheckDue(lastCheckTime, time(0), checkInterval, HoldCheck())",
                      (AI / "strategy/Trigger.h").read_text())

    def test_wander_margin_is_in_the_crowd_control_scan(self):
        scan = body(TARGET, "bool CcGuard::BreakableCcNear(float x")
        self.assertIn("ai::CcWanders(unit->IsPolymorphed(), unit->HasAuraType(SPELL_AURA_MOD_CONFUSE))", scan)
        self.assertIn("ai::CcUnitInAreaReach(", scan)

    def test_immune_units_do_not_count(self):
        self.assertIn("ai::CountsForAreaTargets(immuneToSpell, immuneToSchool)", body(AOE, "bool AoeCountValue::ImmuneToAreaSpell("))
        self.assertIn("ImmuneToAreaSpell(bot, unit, spell)", body(AOE, "std::list<ObjectGuid> AoeCountValue::FindMaxDensity("))
        aoe = body(TRIGGERS, "bool AoeTrigger::IsActive()")
        self.assertIn("FindMaxDensity(bot, range, countSpell)", aoe)
        self.assertIn('AI_VALUE2(uint32, "spell id", qualifier)', aoe)
        self.assertIn("AoeCountValue::CountFor(bot, spell->m_spellInfo)", CHANNELS["hunter"])
        self.assertIn("!AoeCountValue::ImmuneToAreaSpell(bot, unit, info)",
                      body(TARGET, "uint32 CcGuard::FightingInArea("))

    def test_own_mana_and_the_same_area_spell_wait_for_the_channel(self):
        holds = body(GENERIC, "bool CastSpellAction::HoldsForOwnAreaChannel(")
        self.assertIn("channel->getState() == SPELL_STATE_FINISHED", holds)
        self.assertIn('facts.ownMana = target == bot && (spellName == "life tap" || spellName == "evocation" ||',
                      holds)
        self.assertIn('spellName == "innervate" || spellName.rfind("aspect of the ", 0) == 0);', holds)
        self.assertNotIn('spellName == "aspect of the viper"', holds)
        self.assertIn("facts.repeatsArea = info->Id == channel->m_spellInfo->Id;", holds)
        for name in ('"frost nova"', '"blink"', '"ice block"'):
            self.assertNotIn(name, holds)
        item = body(ITEMS, "bool UseAction::HoldsForOwnAreaChannel(")
        self.assertIn('(name != "mana gem" && name != "mana potion" && name != "dark rune")', item)
        for name in ('"healthstone"', '"healing potion"'):
            self.assertNotIn(name, item)
        self.assertIn("facts.lowHealth = bot->GetHealthPct() < float(sPlayerbotAIConfig.lowHealth);", item)
        self.assertIn("if (ordered ||", item)
        self.assertIn("facts.areaChannel = facts.breaksChannel = facts.ownMana = true;", item)
        self.assertIn("if (!guard.RunningAreaEnemies(channel, ai::kAreaChannelKeepEnemies, facts.enemiesInside,",
                      item)
        self.assertIn("facts.ownMana", KEEP)
        self.assertIn("facts.repeatsArea", KEEP)
        self.assertIn("if (!facts.areaChannel || !facts.breaksChannel || "
                      "!(facts.harmful || facts.ownMana || facts.repeatsArea))", KEEP)
        warlock = (AI / "strategy/warlock/WarlockActions.h").read_text()
        self.assertIn("class CastLifeTapAction: public CastSpellAction", warlock)


if __name__ == "__main__":
    unittest.main()
