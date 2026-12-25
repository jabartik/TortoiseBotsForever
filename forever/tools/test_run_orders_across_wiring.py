#!/usr/bin/env python3
"""#direct-gather: how the server fills `acrossPlain` for a follower of a run's plain direct step. The rule itself is
run by forever/tools/test_run_orders.cpp (od::DirectFollowerAcross); these pins keep the host calling it that way."""

import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]


def squash(path):
    return " ".join((ROOT / path).read_text(encoding="utf-8").split())


def main():
    bad = []
    orders = squash("forever/src/host/run/TbRunOrders.cpp")
    policy = squash("runtime/DungeonRunPolicy.h")

    # Only a run's running order, in no raid, for the row's own order, on a row the policy's gather takes too.
    for need in (
        "if (ctx.fromRun && ctx.runRec && ctx.runRec->run.plan && ctx.runRec->run.state == DungeonRun::State::Running)",
        "if (!raidRun) {",
        "if (rowOrder && DungeonRun::DirectAcrossRow(run.plan, row)) {",
    ):
        if need not in orders:
            bad.append("the server's row condition lost: " + need)

    # Never for a landed follower or one already across by the drop chain rule (the block), never a path read for a joined one, and the value is the pure rule's.
    wiring = (
        "if (!f.landed && !f.across) {",
        "if (plainAcross) { bool const joined = od::DirectFollowerJoined(f);",
        "if (!joined) path = ReadDirectLandingPath(bot, lead->GetMap(), p.x, p.y, p.z);",
        "f.acrossPlain = od::DirectFollowerAcross(f, bot->FindMap() == lead->GetMap(), bot->IsFalling(), "
        "bx, by, bz, p.x, p.y, ground, acrossFromX, acrossFromY, path.reaches, path.lengthYd);",
    )
    at = 0
    for need in wiring:
        found = orders.find(need, at)
        if found < 0:
            bad.append("the server's across wiring lost or out of order: " + need)
        else:
            at = found + len(need)
    if orders.count("acrossPlain =") != 1:
        bad.append("acrossPlain is set in more than one place")

    # The run policy's gather asks the same row predicate and the same rule, and a joined member is not across there.
    for need in (
        "if (row == static_cast<std::size_t>(-1) || !DirectAcrossRow(r.plan, row))",
        "if (f.raid.on || !r.plan || !DirectAcrossRow(r.plan, row))",
        "bool const joined = f.directJoinRead && m.withLead;",
        "return RemoteCommander::DirectAcrossFollower(true, true, m.airborne, joined,",
    ):
        if need not in policy:
            bad.append("the policy's side of the rule lost: " + need)

    for line in bad:
        print("FAIL " + line)
    print("direct across wiring: " + ("FAIL" if bad else "PASS"))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
