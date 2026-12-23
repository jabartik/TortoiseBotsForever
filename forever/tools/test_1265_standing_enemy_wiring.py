#!/usr/bin/env python3
"""#1265: the rescue read says which units only stand (no fight, no victim, not moving, no walked path or wander of their
own or of the formation leader), so the fight-back clear check can leave a far one out."""

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
FACTS = ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp"


def body(text, head):
    start = text.find(head)
    if start < 0:
        return ""
    end = text.find("\n}\n", start)
    return text[start:end]


def main():
    bad = []
    text = FACTS.read_text(encoding="utf-8")
    read = body(text, "void ReadRescueFacts(Ctx& c, float x, float y, float z")
    if "reach.standing = StandsStill(creature);" not in read:
        bad.append("the rescue read does not say which units only stand")
    if "reach.formation = FormationOf(c, creature);" not in read:
        bad.append("the rescue read does not say which formation a unit walks in")
    stands = body(text, "bool StandsStill(Creature* creature)\n{")
    for need in ("IsInCombat()", "GetVictim()", "IsInEvadeMode()", "isMoving()", "RANDOM_MOTION_TYPE",
                 "WalksWaypointPath(creature)", "WalksWaypointPath(leader)", "leader->isMoving()",
                 "creature->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE",
                 "leader->GetMotionMaster()->GetCurrentMovementGeneratorType() == IDLE_MOTION_TYPE",
                 "o.leaderRead = leader != nullptr", "return fx::StandsOnly(o);"):
        if need not in stands:
            bad.append("StandsStill does not read " + need)

    for line in bad:
        print("FAIL: " + line)
    print("PASS" if not bad else "FAIL: %d" % len(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
