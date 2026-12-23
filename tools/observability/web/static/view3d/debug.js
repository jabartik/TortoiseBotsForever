"use strict";
// The 3D view's debugging aids (issue #1274): why the run waits, what one bot is doing, and marks for what went wrong.
// The first half is pure (no page, no three.js) so node can check it; createPanels draws the two HUD boxes.
// Everything here reads only what the live feed already carries. History lives in the page and starts when it does.
(function (root) {
  const Core = root.View3DCore || (typeof require === "function" ? require("./core.js") : null);

  const RESULTS = { O: "ok", F: "failed", I: "impossible", U: "useless", P: "waiting on a prerequisite", V: "vetoed" };
  const CC = { s: "stunned", c: "confused", f: "fleeing", r: "rooted" };
  const REST = { d: "drinking", e: "eating" };

  const clean = (s, max) => Core.cleanText(s == null ? "" : s, max || 96);
  const isParty = (u) => !!u && (u.kind === "agent" || u.kind === "party");
  const castName = (u) => (u && u.cast_info && u.cast_info.name) || (u && typeof u.cast === "string" ? u.cast : "") || "";

  function clock(ms) {
    const d = new Date(ms);
    const two = (n) => String(n).padStart(2, "0");
    return two(d.getHours()) + ":" + two(d.getMinutes()) + ":" + two(d.getSeconds());
  }

  function nameOf(id, byId) {
    if (!id) return "";
    const u = byId.get(String(id));
    return u ? clean(u.name, 48) : Core.safeUnitName(id, byId, null, true);
  }

  // The run in words: where it is, why it waits, and the three steps after the current one that the feed carries.
  function runLines(run) {
    if (!run) return null;
    const where = [];
    if (run.leg) where.push(typeof run.leg === "number" ? "leg " + run.leg : run.leg);
    if (run.steps > 0) where.push("step " + run.step + "/" + run.steps);
    if (run.kind) where.push(run.kind);
    if (run.phase) where.push(run.phase);
    const text = (s) => [s.i, s.k, s.n || s.c].filter((v) => v !== "" && v != null).join(" · ");
    const steps = Array.isArray(run.plan_steps) ? run.plan_steps : [];
    const cur = steps.find((s) => s.i === run.step);
    return {
      state: run.state,
      where: where.join(" · "),
      reason: run.note || "",
      current: run.label || (cur ? cur.c || cur.n : "") || "",
      next: steps.filter((s) => s.i > run.step && !s.sk).slice(0, 3).map(text),
    };
  }

  // What one unit is doing right now, as the feed reports it: [label, value] pairs, empty values left out.
  function unitFacts(u, byId) {
    if (!u) return [];
    const out = [];
    const add = (k, v) => { if (v) out.push([k, v]); };
    const action = clean(u.action, 48);
    add("Doing", action && u.result && RESULTS[u.result] ? action + " (" + RESULTS[u.result] + ")" : action);
    add("Target", nameOf(u.target, byId));
    const spell = clean(castName(u), 48);
    if (spell) {
      const c = u.cast_info || {};
      const at = c.target ? nameOf(c.target, byId) : "";
      const left = c.left_ms > 0 ? " · " + (c.left_ms / 1000).toFixed(1) + "s" : "";
      add("Casting", spell + (at ? " → " + at : "") + left);
    }
    add("Control", CC[u.cc]);
    add("Resting", REST[u.rest]);
    add("Movement", u.moving ? "moving" : "");
    if (u.z_approx) add("Height", "guessed, put on the ground");
    return out;
  }

  // The last few decisions of each party unit: one row per change of action, verdict, target or spell.
  function createDecisionLog(keep) {
    const max = keep || 8;
    const byUnit = new Map();
    return {
      push(units, nowMs) {
        const byId = new Map((units || []).map((u) => [String(u.id), u]));
        for (const u of units || []) {
          if (!isParty(u)) continue;
          const action = clean(u.action, 48);
          const spell = clean(castName(u), 48);
          if (!action && !spell) continue;
          const key = [action, u.result || "", u.target || "", spell].join("|");
          let rows = byUnit.get(String(u.id));
          if (!rows) byUnit.set(String(u.id), rows = []);
          if (rows.length && rows[0].key === key) continue;
          const target = nameOf(u.target, byId);
          rows.unshift({
            key, at: nowMs,
            text: (action || "cast") + (RESULTS[u.result] ? " (" + RESULTS[u.result] + ")" : "") +
              (spell && spell !== action ? " · " + spell : "") + (target ? " → " + target : ""),
          });
          if (rows.length > max) rows.length = max;
        }
      },
      get(id) { return byUnit.get(String(id)) || []; },
      clear() { byUnit.clear(); },
    };
  }

  // ---- the two HUD boxes (run and marks) and the facts under the selected unit
  function createPanels(doc, column, popover, handlers) {
    const make = (tag, cls, parent) => {
      const e = doc.createElement(tag);
      if (cls) e.className = cls;
      if (parent) parent.appendChild(e);
      return e;
    };
    const line = (parent, cls, text) => {
      const e = make("div", cls, parent);
      e.textContent = text;
      return e;
    };
    const runBox = make("section", "v3d-panel v3d-run-panel", column);
    const facts = popover ? make("div", "v3d-facts", popover) : null;
    let runSig = "", factsSig = "";

    function renderRun(run) {
      const r = runLines(run);
      const sig = JSON.stringify(r);
      if (sig === runSig) return;
      runSig = sig;
      runBox.hidden = !r;
      runBox.replaceChildren();
      if (r) {
        const head = make("div", "v3d-panel-head", runBox);
        line(head, "v3d-panel-title", "Run");
        line(head, "v3d-run-state is-" + r.state, r.state);
        line(runBox, "v3d-run-where", r.where);
        if (r.current) line(runBox, "v3d-run-where", r.current);
        if (r.reason) line(runBox, "v3d-run-reason", r.reason);
        for (const t of r.next) line(runBox, "v3d-run-next", "next " + t);
        if (!r.next.length) line(runBox, "v3d-run-next", "next steps unknown");
      }
    }

    function renderFacts(unit, byId, rows) {
      if (!facts) return;
      const pairs = unitFacts(unit, byId);
      const sig = unit ? JSON.stringify([unit.id, pairs, rows.length && rows[0].at]) : "";
      if (sig === factsSig) return;
      factsSig = sig;
      facts.replaceChildren();
      for (const [k, v] of pairs) line(facts, "v3d-sel-sub", k + ": " + v);
      if (rows.length) line(facts, "v3d-panel-title", "Recent");
      for (const row of rows.slice(0, 5)) line(facts, "v3d-sel-sub", clock(row.at) + " " + row.text);
      if (unit && isParty(unit) && !unit.player) line(facts, "v3d-sel-hint", "Why not something else: .tb why " + clean(unit.name, 48).split(" ")[0]);
    }

    return {
      // view: {run, units, popoverId, history(id)}
      update(view) {
        const byId = new Map((view.units || []).map((u) => [String(u.id), u]));
        renderRun(view.run);
        const unit = view.popoverId ? byId.get(String(view.popoverId)) || null : null;
        renderFacts(unit, byId, unit ? view.history(unit.id) : []);
      },
      runBox, facts,
    };
  }

  const api = { runLines, unitFacts, createDecisionLog, createPanels, clock };
  if (typeof module !== "undefined" && module.exports) module.exports = api; else root.View3DDebug = api;
})(typeof self !== "undefined" ? self : this);
