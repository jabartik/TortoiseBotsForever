"use strict";
// Run by the Go test under node: the World map's pure parts — the drawing-plane transform, the per-continent roster
// filtering, the projection through a continent's UiMap frame, and the grid bounds without world.json.
const assert = require("assert");
const W = require(process.argv[2]);

// A world point is (x north, y west); the drawing plane runs x east (x = -world y) and y south (y = -world x).
assert.deepStrictEqual(W.planeOf(100, 200), { x: -200, y: -100 }, "the plane flips both axes");

// Only the two open-world continents are drawn; instances, battlegrounds and other maps are counted apart.
const bots = [
  { guid: 1, map: 0, x: 100, y: 200 },
  { guid: 2, map: 1, x: -300, y: 400, player: true },
  { guid: 3, map: 34, x: 0, y: 0 },
  { guid: 4, map: 489, x: 1, y: 2 },
  { guid: 5, x: 1, y: 2 },
];
const split = W.botsOnContinents(bots);
assert.deepStrictEqual(split.shown.map((b) => b.guid), [1, 2], "maps 0 and 1 are on the world map");
assert.deepStrictEqual(split.off.map((b) => b.guid), [3, 4, 5], "an instance and a row with no map are not drawn");
assert.deepStrictEqual(W.botsOnContinents(null), { shown: [], off: [] }, "no roster is empty, not an error");

// The frames the extractor writes, as app.js reads them: [minX, minY, maxX, maxY, u0, v0, u1, v1].
const WIDTH = 1002, HEIGHT = 668;
const ek = { map: 0, name: "Eastern Kingdoms", frame: [-16000, -7466.7, 6933.3, 8000, 0.5505, 0.0994, 0.8966, 0.8691] };
const kal = { map: 1, name: "Kalimdor", frame: [-12800, -9600, 12266.7, 6933.3, 0.0399, 0.0855, 0.4083, 0.9234] };
const world = { w: WIDTH, h: HEIGHT, continents: [ek, kal] };

// The same point app.js's frame test uses: plane (-700, 8700) is world (x -8700, y 700).
const at = W.projectBot({ map: 0, x: -8700, y: 700 }, world);
assert.ok(at && Math.abs(at.x - 715.3) < 1 && Math.abs(at.y - 416.9) < 1,
  "a Stormwind point lands in the southern half of the EK box, got " + (at && at.x.toFixed(1)) + "," + (at && at.y.toFixed(1)));
assert.ok(at.x > 0 && at.x < WIDTH && at.y > 0 && at.y < HEIGHT, "the projection stays on the parchment");

// Each continent's box holds its own bots, and the two boxes do not overlap across.
const ekBox = { x0: ek.frame[4] * WIDTH, y0: ek.frame[5] * HEIGHT, x1: ek.frame[6] * WIDTH, y1: ek.frame[7] * HEIGHT };
const kalBox = { x0: kal.frame[4] * WIDTH, y0: kal.frame[5] * HEIGHT, x1: kal.frame[6] * WIDTH, y1: kal.frame[7] * HEIGHT };
const onKal = W.projectBot({ map: 1, x: 0, y: 0 }, world);
assert.ok(onKal.x > kalBox.x0 && onKal.x < kalBox.x1 && onKal.y > kalBox.y0 && onKal.y < kalBox.y1, "a Kalimdor point sits in Kalimdor's box");
assert.ok(kalBox.x1 < ekBox.x0, "the two continents' boxes do not overlap across");

// A map with no frame has no place on the parchment; without world.json the plane's yards are the units.
assert.strictEqual(W.projectBot({ map: 33, x: 10, y: 20 }, world), null, "a map without a frame is not projected");
assert.deepStrictEqual(W.projectBot({ map: 0, x: 100, y: 200 }, null), { x: -200, y: -100 }, "grid mode uses the plane's yards");
assert.strictEqual(W.projectBot({ map: 0, x: "nope", y: 1 }, world), null, "a row without numbers is skipped");
assert.strictEqual(W.canLocate({ guid: 1, map: null, x: 0, y: 0 }), false, "a missing map is not Eastern Kingdoms");
assert.strictEqual(W.canLocate({ guid: 1, map: 0, x: null, y: 0 }), false, "a missing position cannot be located");
assert.strictEqual(W.canLocate(bots[1]), true, "a player's live position can be located");

const named = [
  { guid: 1, name: "Élise", surname: "Stoneforge", player: true },
  { guid: 2, name: "Elise", surname: "Lightfall" },
  { guid: 3, name: "Stoneforge" },
];
assert.deepStrictEqual(W.filterCharacters(named, "  elise STONE ", "all").map(row => row.guid), [1]);
assert.deepStrictEqual(W.filterCharacters(named, "Élise", "bot").map(row => row.guid), [2]);
assert.deepStrictEqual(W.filterCharacters(named, "", "player").map(row => row.guid), [1]);

// The grid's bounds are the union of the two continents' zone boxes, in plane yards.
const zones = [
  { map: 0, xN: 100, xS: -100, y0: -200, y1: 200 },   // plane x -200..200, y -100..100
  { map: 1, xN: 400, xS: 0, y0: -500, y1: 100 },      // plane x -100..500, y -400..0
  { map: 34, xN: 9000, xS: 8000, y0: 8000, y1: 9000 }, // not a continent
  { map: 0, xN: 5, xS: 10, y0: 0, y1: 10 },            // an inverted box is skipped
];
assert.deepStrictEqual(W.planeBounds(zones), { x: -200, y: -400, w: 700, h: 500 }, "the union of both continents, instances left out");
assert.strictEqual(W.planeBounds([]), null, "no zones, no grid");
assert.strictEqual(W.planeBounds(null), null, "no data, no grid");

// Class colours are the roster's own palette, with an unknown fallback.
assert.strictEqual(W.classColor("Mage"), "#69ccf0");
assert.strictEqual(W.classColor(""), "#8b949e");

// A zoom step keeps the point under the cursor under it, and stops at the whole world and 60x.
const unit = { x: 0, y: 0, w: WIDTH, h: HEIGHT };
let view = { x: 0, y: 0, w: WIDTH, h: HEIGHT };
for (const point of [at, onKal]) {
  const focused = W.centeredView(view, unit, point);
  assert.strictEqual(focused.w, WIDTH / 6);
  assert.ok(Math.abs(focused.x + focused.w / 2 - point.x) < 0.01);
  assert.ok(Math.abs(focused.y + focused.h / 2 - point.y) < 0.01);
}
const closer = { x: 0, y: 0, w: WIDTH / 10, h: HEIGHT / 10 };
assert.strictEqual(W.centeredView(closer, unit, at).w, closer.w, "selecting a character preserves a closer zoom");
for (let i = 0; i < 8; i++) {
  const px = 760, py = 240;
  const s0 = Math.min(WIDTH / view.w, HEIGHT / view.h), ox0 = (WIDTH - view.w * s0) / 2;
  const before = view.x + (px - ox0) / s0;
  view = W.zoomView(view, unit, 1.5, px, py, WIDTH, HEIGHT);
  const s1 = Math.min(WIDTH / view.w, HEIGHT / view.h), ox1 = (WIDTH - view.w * s1) / 2;
  const after = view.x + (px - ox1) / s1;
  assert.ok(Math.abs(after - before) < 0.01, "the cursor point stays under the cursor, step " + i + ": " + after + " vs " + before);
}
assert.ok(view.w >= WIDTH / 60 - 0.01, "the closest view is 60x, got " + (WIDTH / view.w));
const whole = W.zoomView({ x: 10, y: 10, w: WIDTH, h: HEIGHT }, unit, 0.5, 0, 0, WIDTH, HEIGHT);
assert.strictEqual(whole.w, WIDTH, "zooming out past the world stops at the world");
assert.strictEqual(whole.h, HEIGHT);
const offCentre = W.zoomView({ x: 0, y: 0, w: WIDTH, h: HEIGHT }, unit, 2, 750, 250, WIDTH, HEIGHT);
assert.ok(Math.abs(offCentre.x - 375) < 0.01 && Math.abs(offCentre.y - 125) < 0.01, "a zoom at (750,250) anchors there, got " + offCentre.x + "," + offCentre.y);

console.log("ok");
