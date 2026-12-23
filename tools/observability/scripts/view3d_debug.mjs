// Offline checks of the 3D view's debugging aids (issue #1274): node scripts/view3d_debug.mjs
import assert from "node:assert/strict";
import Debug from "../web/static/view3d/debug.js";
import { mountView } from "./view3d_headless.mjs";

let now = 100;
const view = mountView({ now: () => now, epoch: () => 100000 + now, step: () => 1 / 60 });
const { api } = view;
const boxText = (cls) => {
  const find = (e) => (String(e.className || "").includes(cls) ? e : e.children.map(find).find(Boolean));
  const box = find(view.ids.get("overlay"));
  return box && !box.hidden ? box.textContent : "";
};

// ---- the run box: why the run waits and what comes next
const run = {
  plan: "temple", state: "paused", step: 155, steps: 4357, leg: "entrance", kind: "move", phase: "pull",
  note: "waiting for the healer's mana", label: "up the stairs",
  plan_steps: [
    { i: 154, k: "move" }, { i: 155, k: "move", c: "up the stairs" }, { i: 156, k: "pull", n: "Murk Worm" },
    { i: 157, k: "move", sk: true }, { i: 158, k: "boss", n: "Jade" }, { i: 159, k: "loot", c: "chest" }, { i: 160, k: "move" },
  ],
};
const lines = Debug.runLines(api.Core.normalizeRun(run));
assert.equal(lines.where, "entrance · step 155/4357 · move · pull");
assert.equal(lines.reason, run.note);
assert.deepEqual([...lines.next], ["156 · pull · Murk Worm", "158 · boss · Jade", "159 · loot · chest"]);
assert.equal(Debug.runLines(null), null);

const unit = (over) => ({ id: "1", name: "Tank", role: "tank", kind: "agent", x: 0, y: 0, z: 0, hp: 100, max_hp: 100, ...over });
const frame = (units, over) => ({ mode: "live", state: "live", map: 109, units, ...over });
api.applyAnswer(frame([unit()], { run }));
assert.match(boxText("v3d-run-panel"), /paused.*waiting for the healer's mana.*next 156 · pull · Murk Worm/s);
api.applyAnswer(frame([unit()]));
assert.equal(boxText("v3d-run-panel"), "", "no run, no box");
console.log("PASS run box: state, reason and next steps");

// ---- the selected unit: what it does, on whom, and the decisions before
const bot = unit({ id: "2", name: "Mage Frost", role: "dps", kind: "party", action: "frostbolt", result: "F", target: "90",
  cc: "r", rest: "d", moving: true, cast_info: { name: "Frostbolt", left_ms: 1200, total_ms: 2500, target: "90" } });
const worm = { id: "90", name: "Murk Worm", kind: "hostile", x: 5, y: 0, z: 0, hp: 50, max_hp: 100 };
const facts = Debug.unitFacts(bot, new Map([["90", worm]])).map((f) => [...f].join(": "));
assert.deepEqual([...facts], ["Doing: frostbolt (failed)", "Target: Murk Worm", "Casting: Frostbolt → Murk Worm · 1.2s",
  "Control: rooted", "Resting: drinking", "Movement: moving"]);
const log = Debug.createDecisionLog(2);
log.push([bot, worm], 1000);
log.push([bot, worm], 2000);
assert.equal(log.get("2").length, 1, "an unchanged decision is one row");
log.push([{ ...bot, action: "blink" }, worm], 3000);
log.push([{ ...bot, action: "drink" }, worm], 4000);
assert.deepEqual([...log.get("2")].map((r) => r.at), [4000, 3000], "newest first, capped");
assert.equal(log.get("90").length, 0, "only the party is remembered");
api.applyAnswer(frame([unit(), bot, worm]));
api.state.popoverUnitId = "2";
now += 1000;
api.applyAnswer(frame([unit(), bot, worm]));
assert.match(boxText("v3d-facts"), /Doing: frostbolt \(failed\).*Recent.*frostbolt \(failed\) · Frostbolt → Murk Worm.*\.tb why Mage/s);
console.log("PASS selected unit: facts and recent decisions");
assert.deepEqual(view.errors, []);
