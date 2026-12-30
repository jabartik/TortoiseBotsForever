#!/usr/bin/env python3
"""#1265: a queued run order's late failure names the order's own number, and the glue opens the number window after each
tick before it sends the tick's order, so the policy can drop the answer of an earlier step's order."""

import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
RUN = ROOT / "forever" / "src" / "host" / "run"


def read(name):
    return (RUN / name).read_text(encoding="utf-8")


def main():
    bad = []
    run = read("TbRun.cpp")
    orders = read("TbRunOrders.cpp")
    header = read("TbRunOrders.h")

    if not re.search(r"struct LateFailure\s*\{[^}]*\buint32 orderNo\b", header):
        bad.append("LateFailure carries no order number")
    if "LateFailure{ it->order, failure, it->slots.empty() ? 0u : it->slots.front().seq }" not in orders:
        bad.append("TakeLateFailures does not hand back the order's first queued sequence")
    if "DungeonRun::OrderRefused(run, failure.order, failure.text, &facts, failure.orderNo);" not in run:
        bad.append("the late failure's number does not reach OrderRefused")

    run = run[run.index("void TickRun(RunRec& rec, uint32 nowMs)"):]
    tick = run.find("DungeonRun::Tick(run, facts, dt);")
    window = run.find("DungeonRun::NoteOrderWindow(run, h3::LatestOrderSeq() + 1);")
    leg = run.find("TakeTooFarLeg(rec, lead, facts, order")
    send = run.rfind("OrderAnswer const answer = Issue(rec, order, nowMs")
    if window < 0:
        bad.append("the tick opens no order window")
    elif not 0 <= tick < window < send < leg:
        bad.append("the order window is not opened between the policy's tick and the tick's orders")
    after = run.find("DecisionCaptureService::Instance().AfterTick(captureKey, run, order);")
    if not 0 <= tick < after < window:
        bad.append("the order window is opened before the capture has taken the tick's result: a replay would not reproduce it")

    for line in bad:
        print("FAIL: " + line)
    print("PASS" if not bad else "FAIL: %d" % len(bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
