"""Wiring pins for the shaman totem changes and the 1225 fix round.

M1 (first round): only fire totems wait beside idle hostile creatures, neutral
ones never count, and air/water/earth totems are free to stand there.
M2: a player's order (.bot totem drop, saved slot orders, addon orders) sets
playerOrder and passes the wake guard and the mana floor.
M3: drop uses the action rows' own census and choice function.
M4: a tank or melee shaman keeps Strength of Earth for himself.
M5: an enhancement shaman beside casters keeps his own Windfury.
H1 (1225): the player-order decision is made once when an event is queued,
stored as a bool on it, copied with it, and never read from the raw owner at pop.
M1 (1225): drop refuses at once only for lasting reasons; moving or the 4 s
stagger is queued and retried, and every refusal text names the real reason.

Run: python3 -m unittest tools/test_shaman_totem_orders_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SHAMAN = ROOT / "ai/playerbot/strategy/shaman"
ACTIONS = (SHAMAN / "ShamanActions.h").read_text()
SUBGROUP = (SHAMAN / "ShamanTotemSubgroup.h").read_text()
ENGINE_H = (ROOT / "ai/playerbot/strategy/Engine.h").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()
EVENT_H = (ROOT / "ai/playerbot/strategy/Event.h").read_text()
SPELL_ACTIONS = (ROOT / "ai/playerbot/strategy/actions/GenericSpellActions.cpp").read_text()
ADDON = (ROOT / "forever/src/host/TbAddonTotem.cpp").read_text()
POLICY = (SHAMAN / "ShamanTotemCommandPolicy.h").read_text()


def class_body(text, name):
    start = text.index("class " + name)
    end = text.index("\n    };", start)
    return text[start:end]


def function_body(text, signature):
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_brace:i + 1]
    raise AssertionError("unbalanced body for " + signature)


class ShamanTotemFixWiring(unittest.TestCase):
    def test_m1_fire_only_guard_spares_neutral(self):
        body = class_body(ACTIONS, "CastTotemAction")
        self.assertIn("TotemNeedsWakeGuard(name, ordered)", body)
        self.assertIn("TotemNameIsAir(name)", body)
        self.assertNotIn("IsAirTotem(name) || IsFireTotem(name)", body)
        self.assertNotIn("static bool IsFireTotem", ACTIONS)
        self.assertNotIn("static bool IsAirTotem", ACTIONS)
        call = body[body.index("UninvolvedEnemyNear("):]
        call = call[:call.index(";")]
        self.assertRegex(call, r"kTotemWakeGuardRangeYd,\s*nullptr,\s*true\)")

    def test_m2_player_order_passes_guards_and_drop_reports_refusal(self):
        tagged = ENGINE[ENGINE.index("PlayerOrderedEvent"):]
        self.assertIn("ai::IsPlayerOrder(", tagged)
        self.assertIn("bool PlayerOrderedEvent(", ENGINE)
        # CanExecuteAction takes the player-order flag the drop checks.
        self.assertIn("bool playerOrder = false", ENGINE_H)
        can = ENGINE[ENGINE.index("bool Engine::CanExecuteAction"):]
        self.assertIn("action->SetPlayerOrder(playerOrder)", can[:can.index("\n}\n")])
        # Saved slot orders run the chosen totem as a player order.
        ordered = class_body(ACTIONS, "CastOrderedTotemAction")
        self.assertIn('Event order("totem order"', ordered)
        self.assertIn("ai->GetMaster()", ordered)
        totem_body = class_body(ACTIONS, "CastTotemAction")
        self.assertIn("TotemOrderPassesGuards(playerOrder, name, stored)", totem_body)
        searing = class_body(ACTIONS, "CastSearingTotemAction")
        self.assertIn("TotemOrderedByPlayer() || HasManaForBuff()", searing)
        # Player-ordered buffs pass the upkeep mana floor in the shared gate.
        self.assertIn("if (!playerOrder && !HasManaForBuff())", SPELL_ACTIONS)
        # drop counts only slots with a lasting pass.
        self.assertIn("ai::TotemDropQueuesSlot(", ADDON)

    def test_m3_drop_uses_shared_census_and_choice(self):
        self.assertIn('#include "playerbot/strategy/shaman/ShamanTotemSubgroup.h"', ADDON)
        self.assertNotIn("TotemDropCensus", ADDON)
        self.assertNotIn("TotemWantForBot", ADDON)
        self.assertIn("ai::ShamanTotemChoiceForSlot(ai, bot, slot)", ADDON)
        self.assertIn("inline std::string ShamanTotemChoiceForSlot(", SUBGROUP)
        self.assertIn("TotemAutoChoiceForSlot(", SUBGROUP)
        wants = SUBGROUP[SUBGROUP.index("inline bool ShamanTotemSlotWants("):]
        self.assertIn("ShamanTotemChoiceForSlot(ai, bot, slot) == totem", wants)

    def test_m4_m5_melee_or_tank_shaman_counts_himself(self):
        read = SUBGROUP[SUBGROUP.index("inline TotemSubgroupCensus ReadTotemSubgroup"):]
        read = read[:read.index("\n    }")]
        self.assertIn("ai->IsMelee(bot)", read)
        self.assertIn("ai->IsTank(bot)", read)
        self.assertIn("AddShamanSelfToCensus(", read)
        # Resto/elemental are not melee or tank: the flag stays false for them.
        self.assertIn("TotemNameIsFire", (SHAMAN / "ShamanTotemGroupPolicy.h").read_text())

    def test_h1_player_order_is_decided_at_queue_not_at_pop(self):
        # The queue entry's event carries the decision as a bool, and every
        # copy (queue copy, loan, fallback, retry) keeps it with the event.
        self.assertIn("bool playerOrder", EVENT_H)
        self.assertIn("bool playerOrderDecided", EVENT_H)
        self.assertIn("void SetPlayerOrder(bool", EVENT_H)
        copy = EVENT_H[:EVENT_H.index("Event& operator=")]
        self.assertIn("playerOrder(other.playerOrder)", copy)
        self.assertIn("playerOrderDecided(other.playerOrderDecided)", copy)
        assign = EVENT_H[EVENT_H.index("Event& operator="):]
        assign = assign[:assign.index("Event() {}")]
        self.assertIn("playerOrder = other.playerOrder;", assign)
        self.assertIn("playerOrderDecided = other.playerOrderDecided;", assign)
        # DoNextAction reads the stored bool, never the raw owner: an owner who
        # logged out before the pop is not dereferenced and the order still counts.
        run = function_body(ENGINE, "bool Engine::DoNextAction(")
        self.assertNotIn("PlayerOrderedEvent", run)
        self.assertNotIn("getOwner", run)
        self.assertIn("action->SetPlayerOrder(event.IsPlayerOrder())", run)
        # The decision is made once, where the action is queued, while the owner
        # is still valid; a re-push (retry, prerequisite, continuer) copies it.
        decide = function_body(ENGINE, "bool PlayerOrderedEvent(")
        self.assertIn("event.HasPlayerOrder()", decide)
        self.assertIn("event.SetPlayerOrder(ordered)", decide)
        self.assertLess(decide.index("event.HasPlayerOrder()"), decide.index("event.getOwner()"))
        push = function_body(ENGINE, "bool Engine::MultiplyAndPush(NextAction** actions")
        self.assertIn("Event event(sourceEvent)", push)
        self.assertIn("PlayerOrderedEvent(ai, event)", push)
        self.assertLess(push.index("PlayerOrderedEvent(ai, event)"), push.index("new ActionBasket"))
        queue = function_body(ENGINE, "bool Engine::QueueAction(")
        self.assertIn("Event event(sourceEvent)", queue)
        self.assertIn("PlayerOrderedEvent(ai, event)", queue)
        self.assertLess(queue.index("PlayerOrderedEvent(ai, event)"), queue.index("queue.Push"))

    def test_m1_drop_refuses_only_lasting_reasons(self):
        # Passing waits (moving, the 4 s stagger) belong to the queued action's
        # 60 s retry; the command must not ask isUseful at once and drop them.
        self.assertNotIn("TotemCanBeQueued", ADDON)
        self.assertNotIn("CanExecuteAction", ADDON)
        self.assertNotIn("isMoving", ADDON)
        self.assertNotIn("last totem cast time", ADDON)
        self.assertNotIn("No totems to drop (slots full, none configured, or not trained)", ADDON)
        # Refusals come from the pure lasting-reason rule, with real text.
        self.assertIn("ai::TotemDropRefuseReason(", ADDON)
        self.assertIn("ai::TotemDropRefusalText(", ADDON)
        self.assertIn("ai::TotemDropQueuesSlot(", ADDON)
        self.assertIn("HasTotemItem", ADDON)
        self.assertIn("ai::TotemGroupCovered(", ADDON)
        self.assertIn("bot->IsAlive()", ADDON)
        # Pure rules: drop queues when only lasting facts are known good.
        facts = POLICY[POLICY.index("struct TotemDropSlotFacts"):]
        self.assertIn("bool hasTotemItem = false;", facts)
        self.assertIn("bool blockedByOrder = false;", facts)
        self.assertIn("bool covered = false;", facts)
        self.assertNotIn("moving", facts)
        self.assertIn("inline bool TotemDropQueuesSlot(TotemDropSlotFacts const& facts)", POLICY)
        self.assertIn("return TotemDropRefuseReason(facts) == TotemDropRefusal::None;", POLICY)
        for reason in ("NoChoice", "NotTrained", "NoTotemItem", "Standing",
                       "BlockedByOrder", "Covered", "Dead", "WrongClass"):
            self.assertIn(reason, POLICY)
        self.assertIn('"unknown-spell"', POLICY)
        self.assertIn('"no-item"', POLICY)
        self.assertIn('"dead"', POLICY)
        self.assertIn('"no-shaman"', POLICY)
        self.assertIn('"slot-held"', POLICY)
        self.assertIn('"no-mana"', POLICY)
        self.assertIn("has not trained ", POLICY)
        self.assertIn("has no usable totem item for ", POLICY)
        self.assertIn("HasOtherSlotTotemUp", ADDON)
        self.assertIn("HasTotemMana", ADDON)
        self.assertIn("JoinDropRefusals", ADDON)
        self.assertLess(ADDON.index("if (bot->IsInCombat())\n                ai->OnCombatStarted();"),
                        ADDON.index("ShamanTotemChoiceForSlot(ai, bot, slot)"))

    def test_lows_shared_aura_and_magma_wake_guard(self):
        totem_body = class_body(ACTIONS, "CastTotemAction")
        has_aura = totem_body[totem_body.index("bool HasTotemAura("):]
        self.assertIn("TotemAuraOnMember(ai, member, totemSpell)", has_aura[:has_aura.index("\n        }")])
        magma = class_body(ACTIONS, "CastMagmaTotemAction")
        self.assertIn("TotemNeedsWakeGuard(", magma)
        self.assertIn("UninvolvedEnemyNear(", magma)


if __name__ == "__main__":
    unittest.main()
