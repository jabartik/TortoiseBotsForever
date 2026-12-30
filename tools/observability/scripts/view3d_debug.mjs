// Offline checks of the 3D view's debugging aids (issue #1274): node scripts/view3d_debug.mjs
import assert from "node:assert/strict";
import Debug from "../web/static/view3d/debug.js";
import * as THREE from "../web/static/view3d/three.module.min.js";
import { ctx, mountView } from "./view3d_headless.mjs";

let now = 100;
const view = mountView({ now: () => now, epoch: () => 100000 + now, step: () => 1 / 60 });
const { api } = view;
const boxText = (cls) => {
  const find = (e) => (String(e.className || "").includes(cls) ? e : e.children.map(find).find(Boolean));
  const box = find(view.ids.get("overlay"));
  return box && !box.hidden ? box.textContent : "";
};

const boxes = (e) => (/v3d-(run|marks)-panel/.test(e.className || "") ? [e] : e.children.flatMap(boxes));
assert.deepEqual(boxes(view.ids.get("overlay")).map((b) => b.hidden), [true, true], "no empty boxes before the first answer");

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

// ---- why a bot does not attack: one line, only from what the feed says (#1274 A)
const attackOf = (over, others) => {
  const u = unit({ id: "2", name: "Mage Frost", role: "dps", kind: "party", ...over });
  return Debug.attackLine(u, new Map([u, worm, unit(), ...(others || [])].map((x) => [String(x.id), x])));
};
assert.equal(attackOf({ dead: true, cc: "s" }), "Not attacking: dead");
assert.equal(attackOf({ mc: true }), "Not attacking: charmed or mind controlled");
assert.equal(attackOf({ cc: "f", atk: "m" }), "Not attacking: fleeing");
assert.equal(attackOf({ cast_info: { name: "Frostbolt", target: "90" } }), "Attacking: casting Frostbolt on Murk Worm");
assert.equal(attackOf({ cast_info: { name: "Flash Heal", target: "1" } }), "Not attacking: casting Flash Heal on Tank");
assert.equal(attackOf({ cast: "Blizzard" }), "Casting Blizzard");
assert.equal(attackOf({ atk: "m", target: "90" }), "Attacking: melee on Murk Worm");
assert.equal(attackOf({ atk: "m", target: "1" }), "Attacking: melee");
assert.equal(attackOf({ atk: "r", target: "90" }), "Attacking: shooting at Murk Worm");
assert.equal(attackOf({ atk: "r", target: "1" }), "Attacking: shooting");
assert.equal(attackOf({ atk: "c", target: "90" }), "Not attacking yet: out of melee reach of Murk Worm");
assert.equal(attackOf({ atk: "c", target: "1" }), "Not attacking yet: out of melee reach");
assert.equal(attackOf({ ai_off: "spike (master away)", rest: "d" }), "Not attacking: its AI is not running (spike (master away))");
assert.equal(attackOf({ passive: "co", st: "c" }), "Not attacking: the passive strategy is on");
assert.match(attackOf({ passive: "co", st: "n" }), /not in combat/, "the combat list says nothing out of combat");
assert.equal(attackOf({ rest: "d" }), "Not attacking: drinking");
assert.equal(attackOf({ trace: "ran follow; passed over attack (out-of-range)", why: "oom", action: "frostbolt" }),
  "Why trace: ran follow; passed over attack (out-of-range)");
assert.equal(attackOf({ why: "los", action: "frostbolt", result: "I", target: "90" }), "Last try failed: frostbolt, no line of sight");
assert.equal(attackOf({ why: "nonsense", action: "frostbolt", target: "90", st: "c" }),
  "No attack seen, reason not known (.tb why Mage records it)", "an unknown code is not put into words");
assert.equal(attackOf({ cc: "r", target: "90" }), "Not attacking: rooted");
assert.equal(attackOf({ st: "n" }), "Not attacking: no target, not in combat");
assert.equal(attackOf({ st: "c" }), "Not attacking: no target");
assert.match(attackOf({}), /reason not known/, "an older module says nothing: no guess");
assert.equal(attackOf({ player: true }), "");
assert.equal(Debug.attackLine(worm, new Map()), "");
api.applyAnswer(frame([unit(), { ...bot, cast_info: null, cc: "s" }, worm]));
api.state.popoverUnitId = "2";
now += 1000;
api.applyAnswer(frame([unit(), { ...bot, cast_info: null, cc: "s" }, worm]));
assert.match(boxText("v3d-facts"), /^Not attacking: stunned/, "the reason is the first line");
now += 1000;
api.applyAnswer(frame([unit(), { ...bot, cast_info: null, cc: "", rest: "", target: "90" }, worm]));
now += 1000;
api.applyAnswer(frame([unit(), { ...bot, cast_info: null, cc: "", rest: "", target: "90" }, worm]));
assert.equal(boxText("v3d-facts").match(/\.tb why/g).length, 1, "the .tb why hint is not said twice");
console.log("PASS why a bot does not attack");
assert.deepEqual(view.errors, []);

// ---- marks: deaths, wipes, pauses and stalls, with the time and the reason
const healer = unit({ id: "3", name: "Priest", role: "heal", kind: "party", x: 4 });
const running = api.Core.normalizeRun({ ...run, state: "running", note: "" });
const paused = api.Core.normalizeRun(run);
const kinds = (w) => [...w.marks()].map((m) => m.kind).reverse();
const w = Debug.createWatcher(40);
w.push({ units: [unit(), healer], run: running }, 1000);
w.push({ units: [unit(), { ...healer, dead: true }], run: running }, 2000);
assert.deepEqual(kinds(w), ["death"]);
w.push({ units: [unit(), { ...healer, dead: true }], run: paused,
  events: [{ kind: "death", dst: "3", text: "Priest died (Murk Worm)" }] }, 3000);
assert.deepEqual(kinds(w), ["death", "pause"]);
assert.equal(w.marks()[1].reason, "Priest died (Murk Worm)", "the killer arrives a report later");
assert.equal(w.marks()[0].reason, run.note);
w.push({ units: [unit({ dead: true }), { ...healer, dead: true }], run: paused }, 4000);
assert.deepEqual(kinds(w), ["death", "pause", "death", "wipe"]);
w.push({ units: [unit({ dead: true }), { ...healer, dead: true }], run: paused }, 5000);
assert.equal(w.marks().length, 4, "a dead party is one wipe");

const s = Debug.createWatcher(40);
for (let t = 0; t <= 55000; t += 5000) s.push({ units: [unit(), healer], run: running }, 1000 + t);
assert.equal(s.marks().length, 0);
for (let t = 60000; t <= 90000; t += 5000) s.push({ units: [unit(), healer], run: running }, 1000 + t);
assert.deepEqual(kinds(s), ["stall"], "one stall for one standstill");
assert.equal(s.marks()[0].at, 61000, "listed in the order it was noticed");
assert.ok(s.marks()[0].reason.includes("since " + Debug.clock(1000)), s.marks()[0].reason);
const moving = Debug.createWatcher(40);
for (let t = 0; t <= 120000; t += 5000) moving.push({ units: [unit({ x: t / 1000 }), healer], run: running }, 1000 + t);
for (let t = 0; t <= 120000; t += 20000) moving.push({ units: [unit(), healer], run: running }, 200000 + t);
assert.deepEqual(kinds(moving), ["gap"], "a walking party and a feed with holes are not stalls");

api.setMode("demo");
api.setMode("live");
api.applyAnswer(frame([unit(), healer]));
now += 1000;
api.applyAnswer(frame([unit(), { ...healer, dead: true }]));
assert.match(boxText("v3d-marks-panel"), /Priest died/);
const find = (e, cls) => (String(e.className || "").startsWith(cls) ? e : e.children.map((c) => find(c, cls)).find(Boolean));
find(view.ids.get("overlay"), "v3d-mark is-death").fire("click");
assert.match(boxText("v3d-marks-panel"), /Death: no reason reported/);
// a click on the glyph on the map opens the same reason
find(view.ids.get("overlay"), "v3d-mark is-death").fire("click");
assert.doesNotMatch(boxText("v3d-marks-panel"), /Death:/);
api.tick();
const spot = new THREE.Vector3(4, 2.6, 0);
api.camera.updateMatrixWorld();
spot.project(api.camera);
const canvas = view.ids.get("view");
canvas.setPointerCapture = canvas.releasePointerCapture = () => {};
const at = { button: 0, pointerId: 1, clientX: (spot.x * 0.5 + 0.5) * 1280, clientY: (-spot.y * 0.5 + 0.5) * 720 };
canvas.fire("pointerdown", at);
canvas.fire("pointerup", at);
assert.match(boxText("v3d-marks-panel"), /Death: no reason reported/);
assert.equal(api.state.popoverUnitId, "", "the first click opens the mark");
canvas.fire("pointerdown", at);
canvas.fire("pointerup", at);
assert.equal(api.state.popoverUnitId, "3", "the second one reaches the unit under it");
api.state.popoverUnitId = "";
console.log("PASS marks: death, wipe, pause, stall, reason on click");

// ---- marks that lie on each other open one by one; the death mark stands in for the unit's own skull badge
const mate = { ...healer, id: "4", name: "Druid" };
const tap = () => { canvas.fire("pointerdown", at); canvas.fire("pointerup", at); };
api.setMode("demo");
api.setMode("live");
api.applyAnswer(frame([unit(), healer, mate]));
now += 1000;
api.applyAnswer(frame([unit(), { ...healer, dead: true }, { ...mate, dead: true }]));
for (let i = 0; i < 90; i++) { now += 16; api.tick(); }
assert.equal(api.markers.get("3").skull.visible, false, "the death mark shows the skull, the badge would cover it");
const tapped = [];
for (let i = 0; i < 2; i++) {
  tap();
  tapped.push(boxText("v3d-marks-panel").match(/(Priest|Druid) diedDeath:/)[1]);
  assert.equal(api.state.popoverUnitId, "");
}
const tappedFirst = tapped[0];
assert.deepEqual([...tapped].sort(), ["Druid", "Priest"], "the second click opens the other mark");
tap();
assert.notEqual(api.state.popoverUnitId, "", "after the last mark the unit is reached");
tap();
assert.match(boxText("v3d-marks-panel"), new RegExp(tappedFirst + " diedDeath:"), "and the next click starts over");
api.state.popoverUnitId = "";
console.log("PASS stacked marks: each opens in turn");
assert.deepEqual(view.errors, []);

// ---- aggro leaving the tank, the spell's own target, crowd control
const mob = (target, over) => ({ ...worm, target, ...over });
const sw = Debug.createWatcher(40);
sw.push({ units: [unit(), healer, mob("1")] }, 1000);
sw.push({ units: [unit(), healer, mob("3")] }, 2000);
assert.deepEqual(kinds(sw), ["switch"]);
assert.equal(sw.marks()[0].title, "Murk Worm left Tank");
assert.equal(sw.marks()[0].reason, "Now on Priest");
sw.push({ units: [unit(), healer, mob("1")] }, 3000);
sw.push({ units: [unit(), healer, mob("3")] }, 4000);
assert.equal(sw.marks().length, 1, "one mark while it flickers");
const dps = Debug.createWatcher(40);
dps.push({ units: [unit({ role: "" }), healer, mob("1")] }, 1000);
dps.push({ units: [unit({ role: "" }), healer, mob("3")] }, 2000);
assert.equal(dps.marks().length, 0, "no tank named, no claim");

const caster = { ...healer, target: "90", cast_info: { name: "Heal", left_ms: 900, total_ms: 2000, target: "1" } };
api.state.popoverUnitId = "3";
api.applyAnswer(frame([unit(), caster, mob("1", { cc: "r" })]));
assert.equal(api.spellLine.visible, true, "a heal on somebody other than the target");
assert.equal(api.targetLine.visible, true);
assert.equal(api.ccGroup.children.filter((c) => c.visible).length, 1);
api.applyAnswer(frame([unit(), { ...caster, cast_info: null }, mob("1")]));
assert.equal(api.spellLine.visible, false);
assert.equal(api.ccGroup.children.filter((c) => c.visible).length, 0);
console.log("PASS targets: tank loss, spell target line, crowd control");
assert.deepEqual(view.errors, []);

// ---- mobs that join a fight after it started
const add = (id, name, target) => ({ ...worm, id, name, target });
const late = Debug.createWatcher(40);
late.push({ units: [unit(), healer] }, 1000);
late.push({ units: [unit(), healer, add("90", "Murk Worm", "1")] }, 2000);
late.push({ units: [unit(), healer, add("90", "Murk Worm", "1"), add("91", "Ooze", "1")] }, 4000);
assert.equal(late.marks().length, 0, "mobs of the first five seconds are the pull");
late.push({ units: [unit(), healer, add("90", "Murk Worm", "1"), add("92", "Patrol", "3")] }, 9000);
late.push({ units: [unit(), healer, add("92", "Patrol", "1")] }, 10000);
assert.deepEqual(kinds(late), ["late"]);
assert.equal(late.marks()[0].title, "Patrol joined late");
assert.equal(late.marks()[0].reason, "Went for Priest (may be a summon or the next pull)");
for (let t = 12000; t <= 18000; t += 2000) late.push({ units: [unit(), healer] }, t);
late.push({ units: [unit(), healer, add("93", "Next Pack", "1")] }, 20000);
assert.equal(late.marks().length, 1, "a quiet spell starts a new pull");
const opened = Debug.createWatcher(40);
opened.push({ units: [unit(), healer, add("90", "Murk Worm", "1")] }, 1000);
opened.push({ units: [unit(), healer, add("90", "Murk Worm", "1"), add("91", "Ooze", "1")] }, 2000);
assert.deepEqual(kinds(opened), ["late"], "opened mid-fight: whoever is there is the pull, a newcomer is late");
console.log("PASS late joins");
assert.deepEqual(view.errors, []);

// ---- what the picture lacks
assert.deepEqual([...Debug.missingNotes([unit()], true, false)], []);
assert.deepEqual([...Debug.missingNotes([{ ...worm, z_approx: true }, unit()], false, true)], [
  "No ground loaded for this map: heights and walls are not shown.", "Height guessed for 1 creature.",
  "Some model files are missing: those units are plain figures."]);
api.applyAnswer(frame([unit()]));
assert.equal(boxText("v3d-run-panel"), "", "a map that is still loading is not called empty");
now += 11000;
api.applyAnswer(frame([unit()]));
assert.match(boxText("v3d-run-panel"), /No ground loaded/);
console.log("PASS missing context");
assert.deepEqual(view.errors, []);

// ---- a unit without a model: the note leaves with the unit
const bare = { ...worm, id: "77", display_id: 5 };
const wait = () => new Promise((r) => setTimeout(r, 50));
api.state.assetsGone = false;
api.applyAnswer(frame([unit(), bare]));
await wait();
now += 1000;
api.applyAnswer(frame([unit(), bare]));
assert.match(boxText("v3d-run-panel"), /Some model files are missing/);
api.applyAnswer(frame([unit()]));
now += 1000;
api.applyAnswer(frame([unit()]));
assert.doesNotMatch(boxText("v3d-run-panel"), /Some model files are missing/);
api.state.assetsGone = true;
console.log("PASS missing model note leaves with the unit");

// ---- claims the feed cannot carry
const horde = { ...healer, id: "7", name: "Shaman", kind: "hostile", faction: "horde", class: "shaman", target: "1" };
const roster = Debug.createWatcher(40);
roster.push({ units: [unit(), healer] }, 1000);
roster.push({ units: [unit(), healer, add("90", "Murk Worm", "1")] }, 2000);
roster.push({ units: [unit(), healer, add("90", "Murk Worm", "1"), horde] }, 9000);
assert.equal(roster.marks().length, 0, "a character of the roster is not a mob that joined");
const fighting = Debug.createWatcher(40);
for (let t = 0; t <= 90000; t += 5000) fighting.push({ units: [unit(), healer, mob("1")], run: running }, 1000 + t);
assert.equal(fighting.marks().length, 0, "a fight without fight data is not a stall");
const old = { kind: "death", dst: "3", t: 1, text: "Priest died (Old Boss)" };
const why = Debug.createWatcher(40);
why.push({ units: [unit(), healer], events: [old] }, 1000);
why.push({ units: [unit(), { ...healer, dead: true }], events: [old] }, 2000);
assert.equal(why.marks()[0].reason, "", "an earlier death's killer is not this one's");
why.push({ units: [unit(), { ...healer, dead: true }], events: [old, { ...old, t: 2, text: "Priest died (Ooze)" }] }, 3000);
assert.equal(why.marks()[0].reason, "Priest died (Ooze)");
const early = Debug.createWatcher(40);
early.push({ units: [unit(), healer] }, 1000);
early.push({ units: [unit(), healer], events: [old] }, 2000);
early.push({ units: [unit(), { ...healer, dead: true }], events: [old] }, 3000);
assert.equal(early.marks()[0].reason, old.text, "the event may come a report before the death");
console.log("PASS no false marks or reasons");
assert.deepEqual(view.errors, []);

// ---- review round: one "party" member among other characters, a full list, a hidden tab
const other = { ...horde, id: "8", name: "Rogue", class: "rogue", target: "" };
const lone = Debug.createWatcher(40);
lone.push({ units: [unit({ faction: "horde", class: "warrior" }), other] }, 1000);
lone.push({ units: [unit({ faction: "horde", class: "warrior", dead: true }), other] }, 2000);
assert.deepEqual(kinds(lone), ["death"], "one death among other characters is not a wipe");
const solo = Debug.createWatcher(40);
solo.push({ units: [unit(), mob("1")] }, 1000);
solo.push({ units: [unit({ dead: true }), mob("")] }, 2000);
assert.deepEqual(kinds(solo), ["death", "wipe"], "a party of one that is alone can wipe");

const full = Debug.createWatcher(5);
full.push({ units: [unit(), healer] }, 1000);
full.push({ units: [unit(), { ...healer, dead: true }] }, 2000);
full.push({ units: [unit(), healer] }, 3000);
full.push({ units: [unit(), healer, add("a0", "Add", "1")] }, 4000);
const adds = [add("a0", "Add", "1")];
for (let i = 1; i <= 12; i++) {
  adds.push(add("a" + i, "Add " + i, "1"));
  full.push({ units: [unit(), healer, ...adds] }, 9000 + i * 1000);
}
assert.equal(full.marks().length, 5);
assert.ok(full.marks().some((m) => m.kind === "death"), "late joins never push a death out");
assert.equal(full.marks()[0].title, "Add 12 joined late", "the newest of them are kept");
assert.match(full.marks()[0].reason, /may be a summon or the next pull/);

const gaps = Debug.createWatcher(3);
gaps.push({ units: [unit(), healer] }, 1000);
gaps.push({ units: [unit(), { ...healer, dead: true }] }, 2000);
gaps.push({ units: [unit(), healer] }, 3000);
for (let i = 1; i <= 4; i++) {
  const at = 3000 + i * 12000;
  gaps.push({ units: [unit(), healer] }, at);
  gaps.push({ units: [unit(), healer] }, at + 1000);
}
assert.deepEqual(kinds(gaps), ["death", "gap", "gap"], "reporting gaps never push a death out");
assert.equal(gaps.marks()[1].at, 39000, "the newest two gaps are kept");

const hidden = Debug.createWatcher(40);
hidden.push({ units: [unit(), healer], run: running }, 1000);
hidden.push({ units: [unit(), healer], run: running }, 61000);
hidden.push({ units: [unit(), { ...healer, dead: true }], run: running }, 121000);
assert.deepEqual(kinds(hidden), ["gap", "death"], "one row for a run of slow polls, and the death across it");
assert.equal(hidden.marks()[1].title, "Not watching from " + Debug.clock(1000) + " to " + Debug.clock(121000));
assert.equal(hidden.marks()[0].noticed, true, "a death seen after a hole has the time it was noticed");
hidden.push({ units: [unit(), { ...healer, dead: true }], run: running }, 122000);
hidden.push({ units: [unit(), { ...healer, dead: true }], run: running }, 200000);
assert.equal(hidden.marks().filter((m) => m.kind === "gap").length, 2, "a later hole gets its own row");
const stopped = Debug.createWatcher(40);
stopped.push({ units: [unit()], run: running }, 1000);
stopped.push({ units: [unit()], run: { ...running, state: "stopped" } }, 2000);
assert.equal(stopped.marks()[0].title, "Run stopped at step 155");
// the list says so
api.setMode("demo");
api.setMode("live");
api.applyAnswer(frame([unit(), healer, mate]));
now += 1000;
api.applyAnswer(frame([unit(), { ...healer, dead: true }, mate]));
assert.doesNotMatch(boxText("v3d-marks-panel"), /noticed at/, "a death seen as it happens keeps its time");
now += 60000;
api.applyAnswer(frame([unit(), { ...healer, dead: true }, { ...mate, dead: true }]));
assert.match(boxText("v3d-marks-panel"), /noticed at \d\d:\d\d:\d\d · Druid died/);
console.log("PASS review round");
assert.deepEqual(view.errors, []);

// ---- the expected pack of a running pull step: matched by spawn, never by name (#1274 B)
{
  const expected = [
    { spawn: 501, e: 10, n: "Murk Worm", x: 30, y: 0, z: 0 },
    { spawn: 502, e: 10, n: "Murk Worm", x: 32, y: 0, z: 0 },
    { spawn: 503, e: 11, n: "Whelp", x: 34, y: 0, z: 0 },
  ];
  const pullRun = { plan: "temple", state: "running", step: 156, steps: 400, kind: "pull", phase: "engage", expected };
  const mob = (id, spawn, over) => ({ id, spawn, name: "Murk Worm", kind: "hostile", x: 6, y: 1, z: 0, hp: 50, max_hp: 100, ...over });
  const kept = api.Core.normalizeRun(pullRun);
  assert.equal(kept.expected.length, 3, "the run keeps the expected pack");
  assert.equal(api.Core.normalizeRun(run).expected.length, 0);
  const tank = unit();
  const mage = unit({ id: "3", name: "Mage", role: "dps", kind: "party" });
  const w2 = Debug.createWatcher(40);
  w2.push({ units: [tank, mage, mob("901", 501), mob("955", 999, { target: "1" })], run: kept }, 1000);
  let p = w2.pack();
  assert.deepEqual([p.expected, p.joined, p.dead, p.missing], [3, 0, 0, 3], "a unit with the same name and another spawn is not it");
  assert.deepEqual([...p.rows].map((r) => r.id), ["901", "", ""]);
  w2.push({ units: [tank, mage, mob("901", 501, { target: "1" }), mob("902", 502, { dead: true }), mob("955", 999, { target: "1" })], run: kept }, 2000);
  p = w2.pack();
  assert.deepEqual([p.expected, p.joined, p.dead, p.missing], [3, 1, 1, 1]);
  w2.push({ units: [tank, mage, mob("901", 501, { dead: true })], run: kept }, 3000);
  assert.deepEqual([w2.pack().joined, w2.pack().dead], [0, 2], "a mob that fought and died counts as dead");
  w2.push({ units: [tank, mage, mob("901", 501, { target: "1" }), mob("977", 888, { name: "Stray", target: "3" })], run: kept }, 9000);
  w2.push({ units: [tank, mage, mob("901", 501, { target: "1" }), mob("978", 889, { name: "Roamer", target: "3" })], run: kept }, 10000);
  assert.ok([...w2.pack().late].some((n) => n.includes("Roamer")), "the late adds of this pull stand beside the pack");
  w2.push({ units: [tank, mage], run: api.Core.normalizeRun({ ...pullRun, step: 160, expected: [expected[2]] }) }, 11000);
  p = w2.pack();
  assert.deepEqual([p.expected, p.joined, [...p.late].length], [1, 0, 0], "another step starts afresh");
  w2.push({ units: [tank, mage], run: api.Core.normalizeRun(run) }, 12000);
  assert.equal(w2.pack(), null, "no expected pack, nothing is listed");

  api.applyAnswer(frame([tank, mage, mob("901", 501, { target: "1" }), mob("902", 502)], { run: pullRun }));
  assert.match(boxText("v3d-run-panel"), /Pull: expected 3 · joined 1 · missing 2/);
  assert.match(boxText("v3d-run-panel"), /missing: Murk Worm, Whelp \(not in view\)/);
  assert.equal(api.packGroup.children.length, 3, "one outline per expected spawn");
  const places = api.packGroup.children.map((c) => Math.round(c.position.x));
  assert.deepEqual([...places], [6, 6, 34], "a unit in view is outlined where it is, the others at their spawn");
  const before = api.packGroup.children[0];
  api.tick();
  assert.equal(api.packGroup.children[0], before, "unchanged data is not redrawn");
  const corpses = [mob("901", 501, { dead: true }), mob("902", 502, { dead: true })];
  api.applyAnswer(frame([tank, mage, ...corpses], { run: pullRun }));
  assert.equal(api.packGroup.children.length, 1, "neither corpse is ringed");
  assert.match(boxText("v3d-run-panel"), /dead 2 \(1 not seen joining since this page opened\)/);
  api.applyAnswer(frame([tank, mage], { run: pullRun }));
  assert.equal(api.packGroup.children.length, 1, "no rings return to the dead mobs' spawn places");
  api.applyAnswer(frame([tank, mage], { run }));
  assert.equal(api.packGroup.children.length, 0);
  assert.doesNotMatch(boxText("v3d-run-panel"), /Pull:/);
  assert.deepEqual(view.errors, []);
  console.log("PASS expected pack: by spawn, joined, dead, missing, late adds, outlines");
}

// ---- where a bot walks: the path, its farthest point, "partial" and the stall seconds (#1274 D)
{
  assert.equal(Debug.pathLine({}), "");
  assert.equal(Debug.pathLine({ path: { st: "partial", stall_s: 12, n: 7, p: [[1, 2, 3]] } }),
    "Walking: the path stops short (partial) · no progress for 12 s · 7 move requests");
  assert.equal(Debug.pathLine({ path: { st: "none", n: 1, p: [] } }), "Walking: no path found · 1 move request");
  assert.equal(Debug.pathLine({ path: { st: "reached", n: 3, p: [[1, 2, 3]] } }), "Walking: a full path was found · 3 move requests");
  assert.equal(Debug.pathLine({ path: { n: 0, p: [[1, 2, 3]] } }), "Walking: on a path · 0 move requests");
  assert.equal(Debug.pathLine({ path: { stall_s: 4, n: 3, p: [] } }), "Walking: trying to move · no progress for 4 s · 3 move requests");

  const tank = unit({ path: { st: "reached", n: 3, p: [[0, 0, 0], [5, 0, 0], [9, 0, 0]] } });
  const mage = unit({ id: "3", name: "Mage", role: "dps", kind: "party", x: 4, path: { st: "partial", n: 7, stall_s: 12, p: [[4, 0, 0], [8, 2, 0]] } });
  api.state.popoverUnitId = "";
  api.applyAnswer(frame([tank, mage], { run }));
  const lines = () => api.pathGroup.children.filter((c) => c.isLine).length;
  assert.equal(lines(), 1, "only the bot in trouble is drawn");
  assert.equal(api.pathGroup.children.length, 3, "its path, the farthest point and the words");
  const before = api.pathGroup.children[0];
  api.tick();
  assert.equal(api.pathGroup.children[0], before, "unchanged data is not redrawn");
  api.state.popoverUnitId = String(tank.id);
  api.applyAnswer(frame([tank, mage], { run }));
  assert.equal(lines(), 2, "the selected bot's path too");
  assert.match(boxText("v3d-facts"), /Walking: a full path was found · 3 move requests/);
  api.state.popoverUnitId = String(mage.id);
  const oldMage = { ...mage, path: { ...mage.path, age_s: 10 } };
  const labels = [];
  ctx.fillText = (text) => labels.push(text);
  try {
    api.applyAnswer(frame([tank, oldMage], { run }));
  } finally {
    delete ctx.fillText;
  }
  assert.match(boxText("v3d-facts"), /no progress for 12 s.*no news for 10 seconds/);
  assert.ok(labels.length && labels.every((text) => !text.includes("no news")), "the age stays in the facts, not on the path");
  api.state.popoverUnitId = "";
  // Where it was asked to go: a mark there and a dashed line from the path's end; a refused move has no path at all.
  const short = unit({ id: "3", name: "Mage", x: 4, path: { st: "partial", n: 7, p: [[4, 0, 0], [8, 2, 0]], to: [30, 2, 0] } });
  api.applyAnswer(frame([tank, short], { run }));
  const dashed = () => api.pathGroup.children.filter((c) => c.isLine && c.material.isLineDashedMaterial).length;
  assert.equal(dashed(), 1, "a dashed line to the destination");
  assert.equal(api.pathGroup.children.length, 5, "path, farthest point, dashed line, destination mark, words");
  api.applyAnswer(frame([tank, unit({ id: "3", name: "Mage", x: 4, path: { n: 7, p: [], to: [30, 2, 0] } })], { run }));
  assert.equal(dashed(), 1);
  assert.equal(api.pathGroup.children.length, 3, "dashed line from the bot, destination mark, words");
  assert.equal(Debug.pathLine({ x: 0, y: 0, path: { n: 1, p: [], to: [30, 40, 0] } }), "Walking: move refused · asked to go 50 yd away · 1 move request");
  api.state.popoverUnitId = String(mage.id);
  api.applyAnswer(frame([tank, mage], { run }));
  assert.ok(api.pathGroup.children.length > 0);
  api.applyAnswer(frame([{ ...tank, path: undefined }, { ...mage, path: undefined }], { run }));
  assert.equal(api.pathGroup.children.length, 0, "withdrawn paths and stalls clear while the bots stay in view");
  assert.doesNotMatch(boxText("v3d-facts"), /Walking:/);
  assert.deepEqual(view.errors, []);
  console.log("PASS walking: path, farthest point, partial and stall seconds");
}

// A corpse and fresh combat evidence can arrive in the same report.
{
  const watch = Debug.createWatcher();
  const expected = [{ spawn: 501, n: "Enemy" }];
  const pullRun = { ...running, expected };
  const enemy = { ...worm, spawn: 501, name: "Enemy", dead: true };
  watch.push({ units: [unit()], run: pullRun }, 1000);
  watch.push({ units: [unit(), enemy], run: pullRun,
    events: [{ kind: "damage", src: "1", dst: enemy.id, t: 1500 }] }, 2000);
  assert.equal(watch.pack().deadUnseen, 0);
  assert.match(Debug.packLines(watch.pack()).join(" "), /Enemy joined and died/);

  const timed = Debug.createWatcher();
  timed.push({ units: [unit()], run: pullRun }, 1000);
  timed.push({ units: [unit(), enemy], run: pullRun, events: [
    { kind: "death", dst: enemy.id, t: 2100 },
    { kind: "damage", src: "1", dst: enemy.id, t: 1100 },
  ] }, 3000);
  assert.ok(Debug.packLines(timed.pack()).includes(
    "Enemy joined at " + Debug.clock(1100) + " and died at " + Debug.clock(2100)));
}

// A death event can arrive after the unit has already been raised.
{
  const watch = Debug.createWatcher();
  const death = { kind: "death", dst: healer.id, t: 2000, text: healer.name + " died" };
  watch.push({ units: [unit(), healer] }, 1000);
  watch.push({ units: [unit(), healer], events: [death] }, 13000);
  watch.push({ units: [unit(), healer], events: [death] }, 14000);
  const deaths = watch.marks().filter((m) => m.kind === "death");
  assert.equal(deaths.length, 1);
  assert.equal(deaths[0].at, death.t);

  const delayed = Debug.createWatcher();
  delayed.push({ units: [unit(), healer] }, 1000);
  delayed.push({ units: [unit(), { ...healer, dead: true }] }, 2500);
  delayed.push({ units: [unit(), healer], events: [death] }, 3000);
  assert.equal(delayed.marks().filter((m) => m.kind === "death").length, 1);
}

// The roster timestamp and its age give the time the report was built.
{
  const start = Date.UTC(2026, 0, 1);
  const time = (ms) => ({ at: new Date(start + Math.floor(ms / 1000) * 1000).toISOString(), age_ms: ms % 1000 });
  const death = (ms, text) => ({ kind: "death", dst: healer.id, t: start + ms, text });
  const corpse = { ...healer, dead: true };
  const deaths = (watch) => watch.marks().filter((m) => m.kind === "death");

  for (const skew of [600000, -600000]) {
    const watch = Debug.createWatcher();
    watch.push(frame([unit(), healer], time(1000)), start + 1000 + skew);
    watch.push(frame([unit(), corpse], time(1900)), start + 2000 + skew);
    const mark = deaths(watch)[0];
    assert.equal(mark.at, start + 1900, "the inferred death uses server time with either browser clock");
    const event = death(6900, "Death reported");
    watch.push(frame([unit(), corpse], { ...time(6200), events: [event] }), start + 6800 + skew);
    assert.equal(mark.reason, "", "a death after this report waits for the next one");
    watch.push(frame([unit(), corpse], time(6950)), start + 7200 + skew);
    assert.equal(deaths(watch).length, 1, "the queued event and the inferred death are one mark");
    assert.equal(mark.at, event.t);
    assert.equal(mark.reason, event.text);
  }

  const raised = Debug.createWatcher();
  raised.push(frame([unit(), healer], time(1000)), start + 1000);
  raised.push(frame([unit(), corpse], time(2000)), start + 2000);
  raised.push(frame([unit(), healer], time(3000)), start + 3000);
  const first = death(2500, "First death");
  raised.push(frame([unit(), corpse], { ...time(4000), events: [first] }), start + 4000);
  const second = death(3800, "Second death");
  raised.push(frame([unit(), corpse], { ...time(5000), events: [second] }), start + 5000);
  assert.deepEqual(deaths(raised).map((m) => [m.at, m.reason]), [[second.t, second.text], [first.t, first.text]]);

  raised.push(frame([unit(), healer], time(6000)), start + 6000);
  raised.push(frame([unit(), corpse], time(7000)), start + 7000);
  const third = death(5900, "Third death");
  raised.push(frame([unit(), corpse], { ...time(8000), events: [third] }), start + 8000);
  assert.deepEqual(deaths(raised).map((m) => m.reason), [third.text, second.text, first.text]);

  const early = Debug.createWatcher();
  early.push(frame([unit(), healer], time(1000)), start + 1000);
  early.push(frame([unit(), healer], time(7000)), start + 7000);
  early.push(frame([unit(), corpse], time(8000)), start + 8000);
  const earlyEvent = death(2000, "Earlier event time");
  early.push(frame([unit(), corpse], { ...time(9000), events: [earlyEvent] }), start + 9000);
  assert.deepEqual(deaths(early).map((m) => [m.at, m.reason]), [[earlyEvent.t, earlyEvent.text]]);

  const enemy = { ...worm, spawn: 501, dead: true };
  const run = { ...running, expected: [{ spawn: 501, n: "Enemy" }] };
  const pack = Debug.createWatcher();
  pack.push(frame([unit()], { ...time(1000), run }), start + 601000);
  const hit = { kind: "damage", src: "1", dst: enemy.id, t: start + 2300 };
  const enemyDeath = { kind: "death", dst: enemy.id, t: start + 3100 };
  pack.push(frame([unit(), enemy], { ...time(2100), run, events: [hit, enemyDeath] }), start + 602500);
  assert.equal(pack.pack().deadUnseen, 1, "a hit after the report cannot explain this frame");
  pack.push(frame([unit(), enemy], { ...time(3000), run }), start + 603000);
  assert.equal(pack.pack().sameReport[0].joinedAt, hit.t, "the next report can use the retained hit");
  assert.equal(pack.pack().sameReport[0].diedAt, Infinity);
  pack.push(frame([unit(), enemy], { ...time(4000), run }), start + 604000);
  assert.equal(pack.pack().sameReport[0].diedAt, enemyDeath.t, "the death time appears when its report is due");

  api.setMode("demo");
  api.setMode("live");
  api.applyAnswer(frame([unit(), healer], time(1000)));
  now += 1000;
  api.applyAnswer(frame([unit(), corpse], time(12000)));
  assert.ok(boxText("v3d-marks-panel").includes("noticed at " + Debug.clock(start + 12000)));
  assert.ok(boxText("v3d-marks-panel").includes(
    "Not watching from " + Debug.clock(start + 1000) + " to " + Debug.clock(start + 12000)));

  const legacy = Debug.createWatcher();
  legacy.push(frame([unit(), healer]), start + 1000);
  legacy.push(frame([unit(), corpse]), start + 2000);
  assert.equal(deaths(legacy)[0].at, start + 2000, "an answer without server time still uses arrival time");
  const legacyEvent = death(2500, "Legacy death");
  legacy.push(frame([unit(), corpse], { events: [legacyEvent] }), start + 3000);
  assert.equal(deaths(legacy).length, 2, "old answers retain the original matching window");
}

// The smooth scene interpolates health between reports. The raid must see each actual loss in one step.
{
  const raid = mountView({ now: () => now, epoch: () => 100000 + now, step: () => 1 / 60 });
  const find = (cls, root = raid.ids.get("overlay")) => [
    ...(String(root.className || "").split(" ").includes(cls) ? [root] : []),
    ...root.children.flatMap(e => find(cls, e)),
  ];
  const members = Array.from({ length: 40 }, (_, i) => unit({
    id: String(i + 1), name: "Member" + (i + 1), kind: i ? "party" : "agent", group: 8, subgroup: Math.floor(i / 5),
    role: i < 4 ? "tank" : i < 14 ? "heal" : "dps", class: "druid", power_type: "mana", power: 62, max_power: 100,
  }));
  const add = unit({ id: "55", kind: "hostile", name: "Guard", target: "1" });
  const pet = unit({ id: "56", kind: "pet", owner: "1" });
  const show = (list, away = []) => {
    now += 1000;
    raid.api.applyAnswer(frame([...list, pet, add], { leader: "2", away }));
  };
  assert.equal(raid.ids.get("raidFrames").checked, true, "raid frames are on by default");
  raid.ids.get("raidFrames").checked = false;
  show(members);
  assert.equal(find("v3d-party-card").length, 40, "party cards return when raid frames are off");
  raid.ids.get("raidFrames").checked = true;
  const five = members.slice(0, 5).map((u, i) => ({ ...u, role: ["tank", "heal"][i] || "dps" }));
  show(five);
  assert.equal(find("v3d-party-card").length, 5, "pets do not start a raid");
  show(members.slice(0, 20));
  assert.equal(find("v3d-raid-group").length, 4);
  members[4].dead = true;
  members[5].ghost = true;
  members[0].x = 25;
  members[6].x = 61;
  members[7].x = 60;
  members[8].auras = [{ name: "Curse", debuff: true, dispel: "curse" }];
  members[15].role = "";
  const ally = unit({ id: "57", kind: "party", group: 9 });
  show([...members.slice(0, 39).reverse(), ally], [members[39]]);
  const cells = () => find("v3d-raid-cell", find("v3d-raid-groups")[0]);
  const before = cells();
  assert.equal(before.length, 40);
  assert.equal(find("v3d-raid-group").length, 8);
  assert.equal(find("v3d-raid-cell", find("v3d-raid-tanks")[0]).length, 4);
  assert.match(boxTextOf("v3d-raid-summary"), /38\/40.*4\/4.*8\/10.*62%/);
  function boxTextOf(cls) { return find(cls)[0].textContent; }
  assert.match(boxTextOf("v3d-raid-tanks"), /Guard/);
  assert.match(before[4].textContent, /Dead/);
  assert.match(before[5].textContent, /Ghost/);
  assert.match(before[6].textContent, /Far/);
  assert.doesNotMatch(before[7].textContent, /Far/);
  assert.match(before[8].textContent, /◆/);
  assert.match(before[8].title, /Member9.*druid.*heal.*Health.*mana.*Curse/s);
  assert.match(before[39].textContent, /Out/);
  before[39].fire("click");
  assert.match(raid.api.overlay.selPop.textContent, /Member40/);
  const idle = before[20].children[0].children[1];
  const write = idle.replaceChildren;
  idle.replaceChildren = () => assert.fail("unchanged cell was rewritten");
  add.target = "9";
  members[6].hp = 75;
  members[7].hp = 74;
  show(members);
  assert.ok(cells().every((cell, i) => cell === before[i]), "movement and health preserve each cell");
  idle.replaceChildren = write;
  assert.match(before[8].textContent, /!/);
  assert.doesNotMatch(before[6].className, /is-hit/);
  assert.match(before[7].className, /is-hit/);
  before[8].fire("click");
  assert.equal(raid.api.state.popoverUnitId, "9");
  for (const i of [19, 16, 15]) {
    members[i].dead = true;
    show(members);
  }
  assert.match(boxTextOf("v3d-raid-summary"), /Member16.*Member17.*Member20/);
  members[15].dead = false;
  show(members);
  assert.doesNotMatch(boxTextOf("v3d-raid-summary"), /Member16/);
  find("v3d-raid-fold")[0].fire("click");
  assert.ok(find("v3d-raid-body")[0].hidden);
  show(five);
  assert.equal(find("v3d-party-card").length, 5);
  const fallen = members.slice(0, 20).map(u => ({ ...u, dead: true }));
  const events = [19, 12, 3].map((dst, t) => ({ kind: "death", dst: String(dst), t: t + 1 }));
  raid.api.applyAnswer(frame(fallen, { events }));
  assert.match(boxTextOf("v3d-raid-summary"), /Member3, Member12, Member19/);
  console.log("PASS raid frames, slots, summary, warnings and selection");
}
