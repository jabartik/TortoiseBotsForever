"use strict";
// The 3D view's debugging aids (issue #1274): why the run waits, what one bot is doing, and marks for what went wrong.
// The first half is pure (no page, no three.js) so node can check it; createPanels draws the two HUD boxes.
// Everything here reads only what the live feed already carries. History lives in the page and starts when it does.
(function (root) {
  const Core = root.View3DCore || (typeof require === "function" ? require("./core.js") : null);

  const clean = (s, max) => Core.cleanText(s == null ? "" : s, max || 96);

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
    let runSig = "";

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

    return {
      // view: {run}
      update(view) {
        renderRun(view.run);
      },
      runBox,
    };
  }

  const api = { runLines, createPanels };
  if (typeof module !== "undefined" && module.exports) module.exports = api; else root.View3DDebug = api;
})(typeof self !== "undefined" ? self : this);
