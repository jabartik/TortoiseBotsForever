"use strict";
// Run by commandersjs_test.go under node: the Bots tab's camp summary parser, the Camp badges and the Camp filter values,
// plus the index.html and app.js wiring of the Camp dropdown (hidden while bot camps are off).
const assert = require("assert");
const fs = require("fs");
const path = require("path");
const vm = require("vm");

const appPath = path.resolve(process.argv[2]);
const src = fs.readFileSync(appPath, "utf8");
const indexHtml = fs.readFileSync(path.join(path.dirname(appPath), "..", "..", "index.html"), "utf8");

function grab(name) {
  const re = new RegExp(`^  function ${name}\\(`, "m");
  const m = re.exec(src);
  assert.ok(m, `${name} not found in app.js`);
  const end = src.indexOf("\n  }\n", m.index);
  assert.ok(end !== -1, `${name} end not found`);
  return src.slice(m.index, end + 4);
}

const ctx = { DASH: "<DASH>" };
vm.createContext(ctx);
vm.runInContext([grab("esc"), grab("fmtDuration"), grab("parseCampSummary"), grab("campBadges"), grab("campNames"), grab("campLineHtml"),
  "this.parseCampSummary = parseCampSummary; this.campBadges = campBadges; this.campNames = campNames; this.campLineHtml = campLineHtml;"].join("\n"), ctx);

const dot = " · ";
const parse = (t) => JSON.parse(JSON.stringify(ctx.parseCampSummary(t)));

// Parser: fire, features with and without tier, either part missing, cut lists, nothing.
assert.deepStrictEqual(parse("Expert fire" + dot + "Toxin Study T2 / Rock Garden T2 / Reagent Bot / Fishing Rack T2"), {
  fire: "Expert fire", more: false,
  features: [{ name: "Toxin Study", tier: 2 }, { name: "Rock Garden", tier: 2 }, { name: "Reagent Bot", tier: 0 }, { name: "Fishing Rack", tier: 2 }],
});
assert.deepStrictEqual(parse("Journeyman fire"), { fire: "Journeyman fire", more: false, features: [] });
assert.deepStrictEqual(parse("Molten Foundry T3 / Reagent Bot"), {
  fire: "", more: false, features: [{ name: "Molten Foundry", tier: 3 }, { name: "Reagent Bot", tier: 0 }] });
assert.deepStrictEqual(parse("Expert fire" + dot + "Toxin Study T2 / Rock Garden T2 ..."), {
  fire: "Expert fire", more: true, features: [{ name: "Toxin Study", tier: 2 }, { name: "Rock Garden", tier: 2 }] });
assert.deepStrictEqual(parse("Expert fire" + dot + "..."), { fire: "Expert fire", more: true, features: [] });
for (const none of ["", "-", "  ", null, undefined]) {
  assert.deepStrictEqual(parse(none), { fire: "", more: false, features: [] }, `nothing for ${JSON.stringify(none)}`);
}
assert.strictEqual(parse("Tent T2x / Stove").features[0].name, "Tent T2x", "T followed by text stays in the name");
assert.strictEqual(parse("Rock Garden T10").features[0].tier, 10);

// Badges: one per fire and feature, the cooldown apart, every text escaped.
const live = { camp: "Expert fire" + dot + "Toxin Study T2 / Reagent Bot", camp_cd_s: 2520 };
const html = ctx.campBadges(live);
assert.strictEqual((html.match(/class="badge badge-warn camp-badge"/g) || []).length, 1, "one fire badge");
assert.strictEqual((html.match(/class="badge badge-info camp-badge"/g) || []).length, 2, "one badge per feature");
assert.ok(html.includes("Toxin Study <span class=\"camp-tier\">T2</span>"), "tier is a suffix of its badge");
assert.ok(html.includes("camp-cd") && html.includes("CD 42m"), "cooldown shown apart: " + html);
assert.ok(!html.includes('badge-warn camp-badge">CD'), "cooldown is not a badge");
assert.strictEqual(ctx.campBadges({ camp: "", camp_cd_s: 0 }), "<DASH>");
assert.strictEqual(ctx.campBadges(null), "<DASH>");
assert.ok(ctx.campBadges({ camp: "", camp_cd_s: 90 }).includes("CD 2m") || ctx.campBadges({ camp: "", camp_cd_s: 90 }).includes("CD 1m"), "cooldown alone");
const evil = ctx.campBadges({ camp: 'Hot fire' + dot + '<img src=x onerror=1> T2 / "quote"', camp_cd_s: 0 });
assert.ok(!evil.includes("<img"), "feature names are escaped");
assert.ok(ctx.campBadges({ camp: "Expert fire" + dot + "A T1 ...", camp_cd_s: 0 }).includes("More upgrades than fit in the line"), "cut list is marked");

// Filter values: names without tier, the fire kind, each once; the profile line says so when there is nothing.
assert.deepStrictEqual(Array.from(ctx.campNames({ live })), ["Toxin Study", "Reagent Bot", "Expert fire"]);
assert.deepStrictEqual(Array.from(ctx.campNames({ live: { camp: "Molten Foundry T2 / Molten Foundry T3" } })), ["Molten Foundry"], "tiers merge");
assert.deepStrictEqual(Array.from(ctx.campNames({ live: null })), []);
assert.ok(ctx.campLineHtml(null).includes("No camp skills"));
assert.ok(ctx.campLineHtml(live).includes("camp-cell"));

// Wiring: the dropdown sits in the Bots toolbar, starts hidden, and renderRoster hides it and resets the filter with camps off.
assert.ok(/<select id="bots-camp"[^>]*style="display: none;"/.test(indexHtml), "Camp dropdown starts hidden");
assert.ok(indexHtml.indexOf('id="bots-prof"') < indexHtml.indexOf('id="bots-camp"'), "Camp dropdown follows the profession filter");
assert.ok(src.includes("if (!campsOn) state.botsCamp = '';"), "filter resets while camps are off");
assert.ok(src.includes("campSel.style.display = campsOn ? '' : 'none';"), "dropdown hidden while camps are off");
assert.ok(/profOk\(r\) && campOk\(r\)/.test(src), "the filter joins the row filters (guild stays combinable)");
assert.ok(src.includes("id=\"profile-camp-line\""), "profile has a Camp line");
console.log("camp_ui_check ok");
