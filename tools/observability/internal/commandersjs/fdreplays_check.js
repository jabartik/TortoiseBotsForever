"use strict";
// Run by commandersjs_test.go under node: the Fight debugger's decision changes (the events log and the "decisions at this
// moment" block of a replay) and its saved replays (keep, open, delete). The builders live in app.js; this feeds them a made-up fight.
const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");
const appPath = path.resolve(process.argv[2]), dir = path.dirname(appPath);
const src = fs.readFileSync(appPath, "utf8");
const FightEvents = require(path.join(dir, "fightevents.js"));

function grab(name) {
  const re = new RegExp(`^  function ${name}\\(`, "m"), m = re.exec(src);
  assert.ok(m, `${name} not found`);
  const end = src.indexOf("\n  }\n", m.index);
  return src.slice(m.index, end + 4);
}
function grabConst(name) {
  const re = new RegExp(`^  const ${name} = `, "m"), m = re.exec(src);
  assert.ok(m, `${name} not found`);
  const line = src.indexOf(";\n", m.index);
  return src.slice(m.index, line + 2);
}

const ctx = { console, Date };
vm.createContext(ctx);
vm.runInContext([grab("esc"), grabConst("FD_DEC_RESULT"), grab("fdDecisionsAt"), grab("fdDecisionsHtml"), grab("fdEvTime"),
  grab("fdSavedHtml"), grab("fdFightHist")].join("\n"), ctx);
const run = (expr, vars) => { if (vars) Object.assign(ctx, vars); return vm.runInContext(expr, ctx); };
ctx.FightEvents = FightEvents;

const decisions = [
  { t: 0, g: 1, n: "Tank", a: "taunt", r: "O", tg: "Murk Worm" },
  { t: 0, g: 2, n: "Mage", a: "drink", why: "drinking" },
  { t: 4000, g: 1, n: "Tank", a: "sunder armor", r: "F", tg: "Murk Worm", why: "oom" },
  { t: 9000, g: 2, n: "Mage", a: "frostbolt", r: "O", tg: "<b>Whelp</b>" },
];
const fight = { id: "1", commander: "Lead", dur_ms: 20000, bots: [{ guid: 1, name: "Tank", role: "tank" }], decisions };

// ---- the events log: one row per change, filterable, the reason in words
const events = FightEvents.build(fight).events.filter((e) => e.k === "decision");
assert.strictEqual(events.length, 4);
assert.deepStrictEqual([events[2].t, events[2].src, events[2].srcRole, events[2].ab, events[2].tgt], [4000, "Tank", "tank", "sunder armor (failed: oom)", "Murk Worm"]);
assert.strictEqual(events[1].ab, "drink (drinking)");
assert.ok(FightEvents.KINDS.some((k) => k.k === "decision" && k.label === "Decision"));

// ---- the replay: what each bot was doing at the scrubbed moment
assert.strictEqual(run("fdDecisionsAt(d, 5000)", { d: decisions }).map((d) => d.n + ":" + d.a).join(","), "Mage:drink,Tank:sunder armor");
const html = run("fdDecisionsHtml(d, 9500)", { d: decisions });
assert.match(html, /Decisions at 0:09\.5/);
assert.match(html, /Tank<\/td><td>sunder armor \(failed\)<\/td><td>Murk Worm<\/td><td>oom/);
assert.ok(html.includes("&lt;b&gt;Whelp&lt;/b&gt;") && !html.includes("<b>Whelp"), "server text is escaped");
assert.strictEqual(run("fdDecisionsHtml([], 100)"), "");

// ---- saved replays
const saved = { enabled: true, damaged: 1, list: [{ id: "00aa", key: "k1", boss: "<Onyxia>", start: 1800000000, dur_ms: 65000, kept: true, track: true }] };
const panel = run("fdSavedHtml(s, 'k1')", { s: saved });
assert.match(panel, /data-fd-keep[^>]*disabled[^>]*>Kept</);
assert.match(panel, /Kept fights still expire at the age limit\. If there is no room, the save is refused\./);
assert.match(panel, /Saved replays \(1\)/);
assert.match(panel, /data-fd-saved-open="00aa"/);
assert.match(panel, /data-fd-saved-del="00aa"/);
assert.match(panel, /&lt;Onyxia&gt; · .* · 1:05\.0 · kept/);
assert.match(panel, /1 damaged file\(s\) skipped/);
assert.match(run("fdSavedHtml(s, 'other')", { s: saved }), /data-fd-keep(?: title="[^"]*")?>Keep this fight</);
assert.match(run("fdSavedHtml(s, 'live')", { s: saved }), /data-fd-keep(?: title="[^"]*")? disabled/);
assert.strictEqual(run("fdSavedHtml(s, 'k1')", { s: { enabled: false, list: [] } }), "", "saving off: no controls");

// ---- a saved fight of an earlier night replays; without saved positions it stays meters only
const bind = { commander: "Lead" };
assert.strictEqual(run("fdFightHist({ hist: true }, { hist: true }, f, b)", { f: fight, b: bind }), true);
assert.strictEqual(run("fdFightHist({ hist: true }, { saved: { track: true } }, f, b)"), false);
assert.strictEqual(run("fdFightHist(null, { saved: { track: true } }, f, { commander: 'Other' })"), true);

// ---- a read-only history card has no live binding: it is drawn again when its saved list arrives and when a fight is filled in
(async () => {
  const drawn = [], answers = {
    "/api/v1/combat/replays?commander=Lead": { enabled: true, replays: [{ id: "00aa", key: "k1", track: true }] },
    "/api/v1/combat/replays/00aa": { fight, track: { u: [] }, decisions: [] },
  };
  const card = { querySelector: () => null };
  const fd = { saved: null, savedTried: {}, savedSig: "", details: {}, tracks: {}, lastBind: { commander: "Lead", history: true } };
  Object.assign(ctx, {
    cmdFd: { Lead: fd }, cmdFindBind: () => undefined, FD_SAVED_EVERY_MS: 30000, FightReplay: { prep: (t) => t },
    fetch: (url) => Promise.resolve(answers[url]), jsonOrThrow: (r) => r, fdSet: () => {}, encodeURIComponent,
    renderFightDebug: (c, bind) => drawn.push(bind), card,
  });
  const redraw = /^  function fdSavedRender\(/m.test(src) ? [grab("fdSavedRender")] : [];
  vm.runInContext(redraw.concat(grab("fdSavedSync"), grab("fdSavedLoad"), grab("fdSavedOpen")).join("\n"), ctx);
  const settle = () => new Promise((done) => setImmediate(done));
  run("fdSavedLoad(card, 'Lead')");
  await settle();
  assert.deepStrictEqual(drawn, [fd.lastBind], "the list arrived: the card is drawn again from the binding it was last drawn with");
  fd.savedAt = 0;
  run("fdSavedLoad(card, 'Lead')");
  await settle();
  assert.strictEqual(drawn.length, 1, "the same list draws nothing again");
  run("fdSavedOpen(card, 'Lead', '00aa', false)");
  await settle();
  assert.deepStrictEqual(drawn, [fd.lastBind, fd.lastBind], "the positions arrived: drawn again");
  assert.ok(fd.tracks.k1 && fd.sel === undefined, "filled in without picking the fight");

  // ---- a refused keep or delete says why
  ctx.fdSavedLoad = () => {};
  vm.runInContext(grab("fdSavedRefused") + grab("fdSavedChange"), ctx);
  const noteOf = async (status, body) => {
    ctx.fetch = () => Promise.resolve({ ok: status < 300, status, json: () => (body ? Promise.resolve(body) : Promise.reject(new Error("not JSON"))) });
    fd.saved.note = "";
    run("fdSavedChange(card, 'Lead', 'POST', '/x', 'Saved.')");
    await settle();
    await settle();
    return fd.saved.note;
  };
  assert.strictEqual(await noteOf(200, {}), "Saved.");
  assert.match(await noteOf(404, { error: "no finished fight with that key" }), /did not work: no finished fight with that key/);
  assert.match(await noteOf(403), /proxy.*Host/, "a refused origin writes nothing to the log: say what it is");
  assert.match(await noteOf(401, { error: "Unauthorized: GM session required" }), /log in again/i);
  assert.match(await noteOf(500), /HTTP 500.*dashboard log/);
  console.log("fdreplays_check ok");
})().catch((err) => { console.error(err); process.exit(1); });
