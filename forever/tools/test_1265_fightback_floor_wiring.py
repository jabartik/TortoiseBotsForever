#!/usr/bin/env python3
"""#1265: the fight-back return's read says which units of another floor the party cannot reach (the floor filter's helper,
limit and key), so the policy can leave them out."""

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
FACTS = ROOT / "forever" / "src" / "host" / "run" / "TbRunFacts.cpp"


def main():
    text = FACTS.read_text(encoding="utf-8")
    start = text.find("void ReadRescueFacts(Ctx& c, float x, float y, float z")
    read = text[start:text.find("\n}\n", start)] if start >= 0 else ""
    bad = []
    for need in ("DungeonRun::Tuning().bodyPullFloorFilter", "c.rec->run.standFightBackStandStep",
                 "std::fabs(reach.z - z) > DungeonRun::kBodyPullFloorDz",
                 "reach.reachable = BodyPullPackReachable(c.lead, x, y, z, reach.x, reach.y, reach.z)"):
        if need not in read:
            bad.append("the fight-back read does not judge another floor: " + need)
    for line in bad:
        print("FAIL: " + line)
    print("PASS" if not bad else "FAIL: %d" % len(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
