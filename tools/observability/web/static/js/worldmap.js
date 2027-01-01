"use strict";
// Ported from TortoiseBots/forever-agent (AGPL-3.0), PR #362 by ydem: the world frame, zone layer and Terrain|Atlas
// switch of internal/dashboard/static/app.js (drawWorldArt, drawZones, zoneAtPanel, handoff, the style buttons), with
// internal/dashboard/static/mapdraw.js alongside for the decisions.
//
// The World map tab: one pan/zoom SVG of both continents in the drawing plane (x = -world y, y = -world x). With the
// map art folder it draws the client's parchment in Atlas style or each continent's terrain crop in Terrain style,
// the per-map art layers that fit the zoom, zone names and the zone under the cursor, and the live roster on the two
// continents. Without the folder it draws the same zones and bots on a plain grid, or explains how to make one.
//
// The pure parts (planeOf, projectBot, botsOnContinents, planeBounds) export for the node check; every DOM call
// lives behind init/paint so requiring this file under node touches nothing.
(function (root) {
  const hasModule = typeof module !== "undefined" && module.exports;
  const MD = hasModule ? require("./mapdraw.js") : root.MapDraw;

  const STYLE_KEY = "tortoisebots.worldmap.style";
  const ART_ASK_AGAIN_MS = 30000;
  const MIN_ZOOM = 60; // the closest view is the whole world / 60 across
  const FOCUS_ZOOM = 6;
  const RESULT_LIMIT = 40;
  const EMPTY_ROSTER = [];
  const CLASS_COLORS = {
    warrior: "#c79c6e", paladin: "#f58cba", hunter: "#abd473", rogue: "#fff569",
    priest: "#ffffff", shaman: "#0070de", mage: "#69ccf0", warlock: "#9482c9",
    druid: "#ff7d0a", unknown: "#8b949e"
  };
  const CONTINENTS = { 0: "Eastern Kingdoms", 1: "Kalimdor" };

  // ---- pure geometry -----------------------------------------------------

  // planeOf: a world point to the drawing plane's yards (x runs east, y south).
  function planeOf(x, y) {
    return { x: -Number(y), y: -Number(x) };
  }

  // botsOnContinents splits the roster into the bots the tab draws (maps 0 and 1) and everything else (instances,
  // battlegrounds and other maps are not on this map).
  function botsOnContinents(bots) {
    const shown = [], off = [];
    for (const b of bots || []) {
      if (!b) continue;
      if (+b.map === 0 || +b.map === 1) shown.push(b); else off.push(b);
    }
    return { shown: shown, off: off };
  }

  // projectBot places a roster row in the view's units: the continent's parchment pixels when world.json is there,
  // else the drawing plane's yards. null for a row with no position or a continent with no frame.
  function projectBot(b, world) {
    if (!b || b.x == null || b.y == null || !Number.isFinite(+b.x) || !Number.isFinite(+b.y)) return null;
    const p = planeOf(b.x, b.y);
    const fr = world ? MD.frameOf(world, b.map) : null;
    if (!fr) return world ? null : p;
    const q = MD.planeToFrame(fr, p.x, p.y, +world.w || 1002, +world.h || 668);
    return { x: q.u, y: q.v };
  }

  function canLocate(row) {
    return !!row && row.guid != null && row.map != null && (+row.map === 0 || +row.map === 1) && !!projectBot(row, null);
  }

  function characterName(row) {
    return [row.name, row.surname].filter(Boolean).join(" ");
  }

  function searchText(text) {
    return text.toLowerCase().normalize("NFD").replace(/\p{M}/gu, "");
  }

  function filterCharacters(rows, query, kind) {
    const words = searchText(query).trim().split(/\s+/).filter(Boolean);
    return rows.filter(row => {
      if (kind !== "all" && (kind === "player") !== Boolean(row.player)) return false;
      if (!words.length) return true;
      const name = searchText(characterName(row));
      return words.every(word => name.includes(word));
    });
  }

  function centeredView(view, unit, point) {
    const w = Math.min(view.w, unit.w / FOCUS_ZOOM);
    const h = view.h * w / view.w;
    return { x: point.x - w / 2, y: point.y - h / 2, w: w, h: h };
  }

  // planeBounds is the union of the two continents' zone boxes in plane yards, for the grid mode without world.json.
  function planeBounds(zones) {
    let x0 = Infinity, y0 = Infinity, x1 = -Infinity, y1 = -Infinity;
    for (const z of zones || []) {
      if (!z || (+z.map !== 0 && +z.map !== 1)) continue;
      const nx = +z.xN, sx = +z.xS, e = +z.y0, w = +z.y1;
      if (![nx, sx, e, w].every(Number.isFinite) || !(nx > sx) || !(w > e)) continue;
      x0 = Math.min(x0, -w); x1 = Math.max(x1, -e);
      y0 = Math.min(y0, -nx); y1 = Math.max(y1, -sx);
    }
    if (!(x1 > x0) || !(y1 > y0)) return null;
    return { x: x0, y: y0, w: x1 - x0, h: y1 - y0 };
  }

  function classColor(cls) {
    const key = String(cls || "").toLowerCase().trim();
    return CLASS_COLORS[key] || CLASS_COLORS.unknown;
  }

  function styleSave(style) {
    try { localStorage.setItem(STYLE_KEY, style); } catch (e) { /* a browser with no storage keeps the session value */ }
  }
  function styleLoad() {
    try { return MD.styleOf(localStorage.getItem(STYLE_KEY)); } catch (e) { return MD.DEFAULT_STYLE; }
  }

  // ---- page state --------------------------------------------------------

  const state = {
    dom: null, opts: null, shown: false,
    world: null, zones: null, shapes: null, asked: { world: 0, zones: 0, shapes: 0 },
    arts: new Map(), artAsked: new Set(), artPending: new Set(), artMiss: new Map(),
    style: MD.DEFAULT_STYLE,
    unit: null, unitKey: "", view: null, hover: null,
    selected: null, pendingFocus: null, rosterView: null, resultsKey: null, resultsRows: null, resultsSelection: null,
    drag: null, raf: 0
  };

  function getJSON(url) {
    return fetch(url, { cache: "no-store", credentials: "same-origin" })
      .then((r) => (r.ok ? r.json() : null))
      .catch(() => null);
  }

  function schedule() {
    if (state.raf) return;
    state.raf = requestAnimationFrame(() => { state.raf = 0; if (state.shown) paint(); });
  }

  // ---- data --------------------------------------------------------------

  function ensureData() {
    const now = Date.now();
    if (!state.world && now - state.asked.world >= ART_ASK_AGAIN_MS) {
      state.asked.world = now;
      getJSON("/api/v1/mapdata/world").then((d) => {
        if (d && Array.isArray(d.continents) && d.continents.length) { state.world = d; ensureArts(); schedule(); }
      });
    }
    if (!state.zones && now - state.asked.zones >= ART_ASK_AGAIN_MS) {
      state.asked.zones = now;
      getJSON("/api/v1/mapdata/zones").then((d) => {
        if (d && Array.isArray(d.zones)) { state.zones = d.zones; schedule(); }
      });
    }
    if (!state.shapes && now - state.asked.shapes >= ART_ASK_AGAIN_MS) {
      state.asked.shapes = now;
      getJSON("/api/v1/mapdata/zone-shapes").then((d) => {
        if (d && d.maps) { state.shapes = d; schedule(); }
      });
    }
    ensureArts();
  }

  // ensureArts asks for each continent's manifest. A 404 (no art for that map) is kept as a miss and looked at
  // again after ART_ASK_AGAIN_MS, so a dashboard that gains the folder needs no reload.
  function ensureArts() {
    if (!state.world) return;
    const now = Date.now();
    for (const c of state.world.continents || []) {
      const id = +c.map;
      if (!Number.isFinite(id)) continue;
      const have = state.arts.get(id);
      if (state.artPending.has(id) || (state.artAsked.has(id) && (have || now - (state.artMiss.get(id) || 0) <= ART_ASK_AGAIN_MS))) continue;
      state.artAsked.add(id);
      state.artPending.add(id);
      getJSON("/api/v1/mapart/" + encodeURIComponent(id)).then((d) => {
        state.artPending.delete(id);
        if (d && Array.isArray(d.layers)) {
          state.arts.set(id, d);
          state.artMiss.delete(id);
        } else {
          state.arts.delete(id);
          state.artMiss.set(id, Date.now());
        }
        schedule();
      });
    }
  }

  // ---- the view ----------------------------------------------------------

  function clamp(n, lo, hi) { return Math.min(hi, Math.max(lo, n)); }

  // metrics is the SVG's panel mapping: preserveAspectRatio="xMidYMid meet" scales the viewBox uniformly and
  // centres it, so every point goes through one scale and one offset per axis.
  function metrics() {
    const svg = state.dom && state.dom.svg, v = state.view;
    const pw = (svg && svg.clientWidth) || 1, ph = (svg && svg.clientHeight) || 1;
    if (!v) return { pw: pw, ph: ph, s: 1, ox: 0, oy: 0 };
    const s = Math.min(pw / v.w, ph / v.h) || 1;
    return { pw: pw, ph: ph, s: s, ox: (pw - v.w * s) / 2, oy: (ph - v.h * s) / 2 };
  }

  function toPanel(u, v) {
    const m = metrics(), view = state.view;
    return { x: (u - view.x) * m.s + m.ox, y: (v - view.y) * m.s + m.oy };
  }

  function toView(px, py) {
    const m = metrics(), view = state.view;
    return { x: view.x + (px - m.ox) / m.s, y: view.y + (py - m.oy) / m.s };
  }

  function pxPerUnit() { return 1 / metrics().s; }

  function viewFor(unit) {
    return { x: unit.x || 0, y: unit.y || 0, w: unit.w, h: unit.h };
  }

  function clampView() {
    const v = state.view, u = state.unit;
    if (!v || !u) return;
    if (v.w > u.w) v.x = u.x + (u.w - v.w) / 2;
    else v.x = clamp(v.x, u.x, u.x + u.w - v.w);
    if (v.h > u.h) v.y = u.y + (u.h - v.h) / 2;
    else v.y = clamp(v.y, u.y, u.y + u.h - v.h);
  }

  function fitView() {
    if (!state.unit) return;
    state.view = viewFor(state.unit);
  }

  // zoomView is one zoom step around a panel point: the view shrinks by factor (clamped to the world and MIN_ZOOM)
  // and the point under (px, py) stays under it. Kept pure so the node check can hold the anchor.
  function zoomView(view, unit, factor, px, py, pw, ph) {
    const s = Math.min(pw / view.w, ph / view.h) || 1;
    const ox = (pw - view.w * s) / 2, oy = (ph - view.h * s) / 2;
    const atX = view.x + (px - ox) / s, atY = view.y + (py - oy) / s;
    const w = clamp(view.w / factor, unit.w / MIN_ZOOM, unit.w);
    const k = w / view.w;
    return { x: atX - k * (px - ox) / s, y: atY - k * (py - oy) / s, w: w, h: view.h * k };
  }

  function zoomAt(factor, px, py) {
    const v = state.view, u = state.unit, dom = state.dom;
    if (!v || !u || !dom) return;
    const next = zoomView(v, u, factor, px, py, dom.svg.clientWidth || 1, dom.svg.clientHeight || 1);
    v.x = next.x; v.y = next.y; v.w = next.w; v.h = next.h;
    state.hover = null;
    if (dom.tip) dom.tip.hidden = true;
    clampView();
    paint();
  }

  // ---- drawing -----------------------------------------------------------

  function el(tag, attrs, text) {
    const n = document.createElementNS("http://www.w3.org/2000/svg", tag);
    for (const k in attrs || {}) if (attrs[k] !== undefined && attrs[k] !== null) n.setAttribute(k, attrs[k]);
    if (text !== undefined) n.textContent = text;
    return n;
  }


  function mapImage(href, x, y, w, h) {
    return el("image", { href: href, x: x, y: y, width: w, height: h, preserveAspectRatio: "none" });
  }

  // terrainRect is a continent's terrain crop on the parchment, through its own UiMap frame.
  function terrainRect(c, W, H) {
    const pl = Array.isArray(c.plane) && c.plane.length === 4 ? c.plane : null;
    let q0, q1;
    if (pl) {
      q0 = MD.planeToFrame(c, pl[0], pl[1], W, H);
      q1 = MD.planeToFrame(c, pl[0] + pl[2], pl[1] + pl[3], W, H);
    } else {
      const b = MD.frameBox(c, W, H);
      q0 = { u: b.x0, v: b.y0 }; q1 = { u: b.x1, v: b.y1 };
    }
    return { x: Math.min(q0.u, q1.u), y: Math.min(q0.v, q1.v), w: Math.abs(q1.u - q0.u), h: Math.abs(q1.v - q0.v) };
  }

  function drawBackground(frag) {
    const world = state.world, v = state.view, u = state.unit;
    if (!world) {
      // The plain grid: a line every 1000 yards of the drawing plane, in the view's own units.
      const step = 1000;
      const g = el("g", { class: "wm-grid" });
      const x0 = Math.floor(v.x / step) * step, x1 = v.x + v.w;
      const y0 = Math.floor(v.y / step) * step, y1 = v.y + v.h;
      for (let x = x0; x <= x1; x += step) g.appendChild(el("line", { x1: x, y1: v.y, x2: x, y2: y1 }));
      for (let y = y0; y <= y1; y += step) g.appendChild(el("line", { x1: v.x, y1: y, x2: x1, y2: y }));
      frag.appendChild(g);
      return;
    }
    const W = u.w, H = u.h;
    const first = (world.continents || [])[0];
    if (state.style === "atlas" && world.atlas && first) {
      frag.appendChild(mapImage("/mapart/" + encodeURIComponent(+first.map) + "/" + encodeURIComponent(world.atlas), 0, 0, W, H));
      return;
    }
    for (const c of world.continents || []) {
      if (!c.terrain) continue;
      const r = terrainRect(c, W, H);
      frag.appendChild(mapImage("/mapart/" + encodeURIComponent(+c.map) + "/" + encodeURIComponent(c.terrain), r.x, r.y, r.w, r.h));
    }
  }

  // drawLayers draws each continent's manifest layers: the tiles that touch the visible slice of that continent, at
  // the zoom's yards per pixel, through the continent's frame.
  function drawLayers(frag) {
    const world = state.world, u = state.unit, v = state.view;
    if (!world) return;
    const W = u.w, H = u.h, s = metrics().s;
    for (const c of world.continents || []) {
      const art = state.arts.get(+c.map);
      const fr = MD.frameOf(world, +c.map);
      if (!art || !fr || !Array.isArray(art.layers)) continue;
      const a = MD.frameToPlane(fr, v.x, v.y, W, H), b = MD.frameToPlane(fr, v.x + v.w, v.y + v.h, W, H);
      const box = [Math.min(a.x, b.x), Math.min(a.y, b.y), Math.abs(b.x - a.x), Math.abs(b.y - a.y)];
      const ypp = MD.worldYdPerPx(fr, W) / s;
      for (const hit of MD.tilesIn(art.layers, state.style, ypp, box)) {
        const t = hit.tile, p0 = MD.planeToFrame(fr, t.x, t.y, W, H), p1 = MD.planeToFrame(fr, t.x + t.w, t.y + t.h, W, H);
        frag.appendChild(mapImage(t.url, Math.min(p0.u, p1.u), Math.min(p0.v, p1.v), Math.abs(p1.u - p0.u), Math.abs(p1.v - p0.v)));
      }
    }
  }

  function projFor(mapId) {
    const world = state.world;
    const fr = world ? MD.frameOf(world, mapId) : null;
    if (!fr) return (x, y) => ({ x: -y, y: -x });
    const W = state.unit.w, H = state.unit.h;
    return (x, y) => { const p = MD.planeToFrame(fr, -y, -x, W, H); return { x: p.u, y: p.v }; };
  }

  function zoneOnContinent(z) { return state.world ? !!MD.frameOf(state.world, z.map) : (+z.map === 0 || +z.map === 1); }

  function zoneBox(z) {
    const p = projFor(z.map);
    const q0 = p(z.xN, z.y0), q1 = p(z.xS, z.y1);
    const a = toPanel(q0.x, q0.y), b = toPanel(q1.x, q1.y);
    return { x0: Math.min(a.x, b.x), x1: Math.max(a.x, b.x), y0: Math.min(a.y, b.y), y1: Math.max(a.y, b.y) };
  }

  const measure = (() => {
    let ctx = null;
    return (t) => {
      if (!ctx) {
        const c = document.createElement("canvas").getContext("2d");
        if (!c) return String(t).length * 7;
        c.font = "600 11px Segoe UI, sans-serif";
        ctx = c;
      }
      return ctx.measureText(String(t)).width;
    };
  })();

  function drawZones(frag) {
    const dom = state.dom;
    if (!dom || !state.zones || !state.zones.length) return;
    const m = metrics();
    const list = state.zones.filter(zoneOnContinent);
    const labels = MD.zoneLabels(list, zoneBox, m.pw, m.ph, measure);
    const g = el("g", { class: "wm-zone-labels" });
    const k = pxPerUnit();
    for (const L of labels) {
      const at = toView(L.x, L.y);
      const t = el("g", { class: "wm-zlabel", transform: "translate(" + at.x.toFixed(2) + " " + at.y.toFixed(2) + ") scale(" + k.toFixed(6) + ")" });
      const w = L.w + 12;
      t.appendChild(el("rect", { x: (-w / 2).toFixed(1), y: -9, width: w.toFixed(1), height: 18, rx: 3 }));
      t.appendChild(el("text", { x: 0, y: 4 }, L.zone.name));
      g.appendChild(t);
    }
    frag.appendChild(g);
    // The hovered zone's own rings, never a rectangle.
    if (state.hover && state.shapes) {
      const S = state.shapes.maps[String(state.hover.map | 0)];
      const sh = S && S.zones && S.zones[String(state.hover.id)];
      if (sh && Array.isArray(sh.rings) && sh.rings.length) {
        frag.appendChild(el("path", { class: "wm-zonehl", d: MD.ringsPath(sh.rings, projFor(state.hover.map)) }));
      }
    }
  }

  function insideView(p) {
    const v = state.view;
    return p && p.x >= v.x && p.x <= v.x + v.w && p.y >= v.y && p.y <= v.y + v.h;
  }

  function centerCharacter(row) {
    const point = projectBot(row, state.world);
    if (!point || !state.view) return;
    state.view = centeredView(state.view, state.unit, point);
    state.selected = String(row.guid);
    state.hover = null;
    if (state.dom.tip) state.dom.tip.hidden = true;
    clampView();
  }

  function renderResults(rows, total, off) {
    if (rows === state.resultsRows && state.selected === state.resultsSelection) return;
    state.resultsRows = rows;
    state.resultsSelection = state.selected;
    const { count, note, results } = state.dom;
    const players = rows.filter(row => row.player).length;
    const bots = rows.length - players;
    count.textContent = `${players} ${players === 1 ? "player" : "players"} · ${bots} ${bots === 1 ? "bot" : "bots"}`;
    const notes = [];
    if (!rows.length) notes.push(total ? "No characters match these filters." : "No live characters on the world map.");
    if (rows.length > RESULT_LIMIT) notes.push(`Showing ${RESULT_LIMIT} of ${rows.length} characters. Search to narrow the list.`);
    if (off) notes.push(`${off} in instances or other maps.`);
    note.textContent = notes.join(" ");
    const entries = rows.map(row => ({
      guid: String(row.guid), label: `${characterName(row) || "Unknown"} · ${row.player ? "Player" : "Bot"}`
    })).sort((a, b) => a.label.localeCompare(b.label));
    const visible = entries.slice(0, RESULT_LIMIT);
    const key = JSON.stringify([state.selected, visible]);
    if (key === state.resultsKey) return;
    state.resultsKey = key;
    const focused = document.activeElement?.dataset.worldGuid;
    let focusAgain;
    const items = visible.map(({ guid, label }) => {
      const item = document.createElement("li");
      const button = document.createElement("button");
      button.type = "button";
      button.className = "btn";
      button.dataset.worldGuid = guid;
      button.textContent = label;
      button.setAttribute("aria-pressed", String(guid === state.selected));
      item.appendChild(button);
      if (guid === focused) focusAgain = button;
      return item;
    });
    const scrolled = results.scrollTop;
    results.replaceChildren(...items);
    results.hidden = !items.length;
    results.scrollTop = scrolled;
    if (focusAgain) focusAgain.focus({ preventScroll: true });
  }

  function drawBots(frag, rows) {
    const r = 5.5 * pxPerUnit();
    const g = el("g", { class: "wm-bots" });
    for (const b of rows) {
      const p = projectBot(b, state.world);
      if (!p || !insideView(p)) continue;
      if (String(b.guid) === state.selected) g.appendChild(el("circle", { cx: p.x, cy: p.y, r: r * 1.65, class: "wm-selected" }));
      const color = (state.opts && state.opts.classColor ? state.opts.classColor(b.class) : classColor(b.class));
      const n = b.player
        ? el("circle", { cx: p.x, cy: p.y, r: r, fill: "none", stroke: color, "stroke-width": r * 0.55 })
        : el("circle", { cx: p.x, cy: p.y, r: r, fill: color, stroke: "#05070f", "stroke-width": r * 0.22 });
      n.setAttribute("class", "wm-bot" + (b.player ? " wm-player" : "") + (b.state === "dead" ? " wm-dead" : ""));
      const title = el("title");
      title.textContent = (characterName(b) || "Unknown") + (b.player ? " (player" : " (bot") + ", L" + (b.level || "?") + ")";
      n.appendChild(title);
      if (state.opts && state.opts.openBot && b.guid != null) {
        n.addEventListener("click", (e) => { e.stopPropagation(); state.opts.openBot(b.guid); });
      }
      g.appendChild(n);
    }
    frag.appendChild(g);
  }

  function filteredRoster(query, kind) {
    const source = state.opts?.bots?.() || EMPTY_ROSTER;
    const world = state.world;
    const cached = state.rosterView;
    if (cached && cached.source === source && cached.world === world && cached.query === query && cached.kind === kind) return cached;
    const { shown, off } = botsOnContinents(source);
    const mapped = shown.filter(row => canLocate(row) && (!world || MD.frameOf(world, row.map)));
    state.rosterView = { source, world, query, kind, rows: filterCharacters(mapped, query, kind), total: mapped.length, off: off.length };
    return state.rosterView;
  }

  function updateMessage() {
    const dom = state.dom;
    if (!dom || !dom.off) return;
    dom.off.hidden = !!state.world;
  }

  // paint rebuilds the SVG for the current view, style and roster.
  function paint() {
    const dom = state.dom;
    if (!dom || !dom.svg) return;
    const world = state.world;
    let unit;
    if (world) {
      const w = +world.w || 1002, h = +world.h || 668;
      unit = { x: 0, y: 0, w: w, h: h };
    } else {
      const b = planeBounds(state.zones);
      if (!b) {
        dom.svg.replaceChildren();
        dom.svg.setAttribute("viewBox", "0 0 1002 668");
        updateMessage();
        if (dom.count) dom.count.textContent = "";
        if (dom.note) dom.note.textContent = "";
        dom.results.hidden = true;
        state.resultsKey = null;
        state.resultsRows = null;
        return;
      }
      unit = b;
    }
    const key = world ? "world:" + unit.w + "x" + unit.h : "grid:" + [unit.x, unit.y, unit.w, unit.h].map((n) => n.toFixed(1)).join(",");
    const unitChanged = key !== state.unitKey;
    state.unitKey = key;
    state.unit = unit;
    if (unitChanged || !state.view) fitView();
    const { rows, total, off } = filteredRoster(dom.search.value, dom.kind.value);
    const focus = state.pendingFocus ?? (unitChanged ? state.selected : null);
    if (focus !== null) {
      const target = rows.find(row => String(row.guid) === focus);
      if (target) {
        centerCharacter(target);
        if (state.pendingFocus !== null) dom.svg.scrollIntoView?.({ block: "nearest" });
        state.pendingFocus = null;
      }
    }
    if (state.selected !== null && !rows.some(row => String(row.guid) === state.selected)) state.selected = null;
    const v = state.view;
    dom.svg.setAttribute("viewBox", [v.x, v.y, v.w, v.h].map((n) => n.toFixed(3)).join(" "));
    const frag = document.createDocumentFragment();
    drawBackground(frag);
    drawLayers(frag);
    drawZones(frag);
    drawBots(frag, rows);
    dom.svg.replaceChildren(frag);
    renderResults(rows, total, off);
    updateMessage();
    if (dom.zoomLabel) dom.zoomLabel.textContent = Math.round(unit.w / v.w) + "×";
  }

  // ---- hover -------------------------------------------------------------

  function zoneAtPoint(u, v) {
    if (!state.shapes || !state.zones) return null;
    if (state.world) {
      const W = state.unit.w, H = state.unit.h;
      for (const c of state.world.continents || []) {
        const b = MD.frameBox(c, W, H);
        if (u < b.x0 || u > b.x1 || v < b.y0 || v > b.y1) continue;
        const p = MD.frameToPlane(c, u, v, W, H);
        const id = MD.zoneAt(state.shapes, c.map, -p.y, -p.x);
        if (id) return { map: +c.map, id: id };
      }
      return null;
    }
    for (const m of [0, 1]) {
      const id = MD.zoneAt(state.shapes, m, -v, -u);
      if (id) return { map: m, id: id };
    }
    return null;
  }

  function zoneName(hit) {
    const z = (state.zones || []).find((x) => +x.id === +hit.id && (+x.map | 0) === (hit.map | 0));
    return z ? z.name : "";
  }

  function onMove(e) {
    const dom = state.dom;
    if (!dom || !state.view) return;
    const rect = dom.svg.getBoundingClientRect();
    if (state.drag) {
      const m = metrics();
      const dx = e.clientX - state.drag.x, dy = e.clientY - state.drag.y;
      state.view.x -= dx / m.s;
      state.view.y -= dy / m.s;
      state.drag = { x: e.clientX, y: e.clientY };
      clampView();
      paint();
      return;
    }
    const at = toView(e.clientX - rect.left, e.clientY - rect.top);
    const hit = zoneAtPoint(at.x, at.y);
    const same = (hit && state.hover && hit.map === state.hover.map && String(hit.id) === String(state.hover.id)) || (!hit && !state.hover);
    if (!same) { state.hover = hit; paint(); }
    if (dom.tip) {
      if (hit) {
        const name = zoneName(hit);
        if (name) {
          dom.tip.textContent = name + " · " + (CONTINENTS[hit.map] || "Azeroth");
          dom.tip.hidden = false;
          dom.tip.style.left = Math.min(window.innerWidth - 220, e.clientX + 14) + "px";
          dom.tip.style.top = Math.min(window.innerHeight - 40, e.clientY + 16) + "px";
        } else dom.tip.hidden = true;
      } else dom.tip.hidden = true;
    }
  }

  // ---- DOM ---------------------------------------------------------------

  function init(opts) {
    state.opts = opts || {};
    if (state.dom) return;
    const svg = document.getElementById("wm-svg");
    if (!svg) return;
    const dom = {
      svg: svg,
      off: document.getElementById("wm-off"),
      note: document.getElementById("wm-note"),
      count: document.getElementById("wm-count"),
      search: document.getElementById("wm-search"),
      kind: document.getElementById("wm-kind"),
      results: document.getElementById("wm-results"),
      tip: document.getElementById("wm-tooltip"),
      zoomLabel: document.getElementById("wm-zoom-label"),
      bTerrain: document.getElementById("wm-style-terrain"),
      bAtlas: document.getElementById("wm-style-atlas"),
      bIn: document.getElementById("wm-zoom-in"),
      bOut: document.getElementById("wm-zoom-out"),
      bReset: document.getElementById("wm-zoom-reset")
    };
    state.dom = dom;
    state.style = styleLoad();
    const paintStyle = () => {
      if (dom.bTerrain) dom.bTerrain.classList.toggle("active", state.style === "terrain");
      if (dom.bAtlas) dom.bAtlas.classList.toggle("active", state.style === "atlas");
    };
    const setStyle = (s) => {
      const next = MD.styleOf(s);
      if (next === state.style) return;
      state.style = next; styleSave(next); paintStyle(); paint();
    };
    if (dom.bTerrain) dom.bTerrain.addEventListener("click", () => setStyle("terrain"));
    if (dom.bAtlas) dom.bAtlas.addEventListener("click", () => setStyle("atlas"));
    if (dom.bIn) dom.bIn.addEventListener("click", () => zoomAt(1.5, dom.svg.clientWidth / 2, dom.svg.clientHeight / 2));
    if (dom.bOut) dom.bOut.addEventListener("click", () => zoomAt(1 / 1.5, dom.svg.clientWidth / 2, dom.svg.clientHeight / 2));
    if (dom.bReset) dom.bReset.addEventListener("click", () => { fitView(); paint(); });
    const applyFilters = () => { state.pendingFocus = null; paint(); };
    dom.search.addEventListener("input", applyFilters);
    dom.kind.addEventListener("change", applyFilters);
    dom.results.addEventListener("click", e => {
      const button = e.target.closest("button[data-world-guid]");
      if (!button) return;
      state.pendingFocus = button.dataset.worldGuid;
      paint();
    });
    svg.addEventListener("wheel", (e) => {
      e.preventDefault();
      const r = svg.getBoundingClientRect();
      zoomAt(e.deltaY < 0 ? 1.25 : 1 / 1.25, e.clientX - r.left, e.clientY - r.top);
    }, { passive: false });
    svg.addEventListener("pointerdown", (e) => {
      if (e.button !== 0 || e.target.closest(".wm-bot")) return;
      state.drag = { x: e.clientX, y: e.clientY };
      svg.setPointerCapture(e.pointerId);
      svg.classList.add("dragging");
    });
    svg.addEventListener("pointermove", onMove);
    const endDrag = (e) => {
      if (!state.drag) return;
      state.drag = null;
      svg.classList.remove("dragging");
      if (e && e.pointerId != null && svg.hasPointerCapture(e.pointerId)) svg.releasePointerCapture(e.pointerId);
    };
    svg.addEventListener("pointerup", endDrag);
    svg.addEventListener("pointercancel", endDrag);
    svg.addEventListener("pointerleave", () => {
      if (!state.drag) return;
      state.drag = null;
      svg.classList.remove("dragging");
    });
    svg.addEventListener("dblclick", (e) => {
      const r = svg.getBoundingClientRect();
      zoomAt(2, e.clientX - r.left, e.clientY - r.top);
    });
    window.addEventListener("resize", () => schedule());
    paintStyle();
    state.asked.world = 0; state.asked.zones = 0; state.asked.shapes = 0;
    ensureData();
    paint();
  }

  // show is called when the tab opens: it builds the handlers once, then refreshes the roster picture.
  function show(opts) {
    if (opts) state.opts = opts;
    init(state.opts);
    state.shown = true;
    ensureData();
    paint();
  }

  function hide() {
    state.shown = false;
    state.pendingFocus = null;
  }

  function focusCharacter(guid) {
    if (!state.shown) return;
    state.pendingFocus = String(guid);
    state.selected = null;
    state.dom.search.value = "";
    state.dom.kind.value = "all";
    paint();
  }

  // render repaints on a live update and asks again for anything still missing, so an open tab recovers from a
  // failed first request without being reopened.
  function render(opts) {
    if (opts) state.opts = opts;
    if (!state.shown) return;
    ensureData();
    paint();
  }

  const api = {
    planeOf: planeOf, botsOnContinents: botsOnContinents, projectBot: projectBot, planeBounds: planeBounds,
    classColor: classColor, zoneAtPoint: zoneAtPoint, zoomView: zoomView,
    canLocate: canLocate, filterCharacters: filterCharacters, centeredView: centeredView, focusCharacter: focusCharacter,
    init: init, show: show, hide: hide, render: render
  };
  if (hasModule) module.exports = api; else root.WorldMap = api;
})(typeof self !== "undefined" ? self : this);
