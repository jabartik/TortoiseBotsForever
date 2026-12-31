"use strict";
// The 3D view's debugging aids (issue #1274): why the run waits, what one bot is doing, and marks for what went wrong.
// The first half is pure (no page, no three.js) so node can check it; createPanels draws the two HUD boxes.
// Everything here reads only what the live feed already carries. History lives in the page and starts when it does.
(function (root) {
  const Core = root.View3DCore || (typeof require === "function" ? require("./core.js") : null);

  const RESULTS = { O: "ok", F: "failed", I: "impossible", U: "useless", P: "waiting on a prerequisite", V: "vetoed" };
  const CC = { s: "stunned", c: "confused", f: "fleeing", r: "rooted" };
  const REST = { d: "drinking", e: "eating" };
  // The module's short codes for a refused cast (runtime/CommanderTelemetry.h); an unknown code is not put into words.
  const REFUSED = { oom: "out of mana or rage", range: "out of range", los: "no line of sight", cd: "on cooldown",
    moving: "cannot cast while moving", casting: "another cast is running", "no-item": "a required item is missing",
    "no-target": "no valid target" };
  const MARK_KINDS = { death: "Death", wipe: "Wipe", pause: "Pause", stall: "Stall", switch: "Left the tank", late: "Joined late", gap: "Gap" };
  const EXPENDABLE = { late: true, switch: true, gap: true }; // dropped first when the list is full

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

  // Whether a bot attacks, and if not why, in one line. Every word comes from a field of the feed; where none says why,
  // the line says that the reason is not known.
  function attackLine(u, byId) {
    if (!isParty(u) || u.player) return "";
    const no = (why) => "Not attacking: " + why;
    if (u.dead) return no("dead");
    if (u.mc) return no("charmed or mind controlled");
    if (u.cc === "s" || u.cc === "c" || u.cc === "f") return no(CC[u.cc]);
    const spell = clean(castName(u), 48);
    if (spell) {
      const c = u.cast_info || {};
      const at = c.target ? byId.get(String(c.target)) : null;
      if (!at) return "Casting " + spell;
      const foe = at.kind === "hostile" || at.kind === "neutral";
      return (foe ? "Attacking: casting " : "Not attacking: casting ") + spell + " on " + clean(at.name, 48);
    }
    const targetUnit = u.target ? byId.get(String(u.target)) : null;
    const victim = targetUnit
      ? (targetUnit.kind === "hostile" || targetUnit.kind === "neutral" ? clean(targetUnit.name, 48) : "")
      : (nameOf(u.target, byId) || "its target");
    if (u.atk === "m") return victim ? "Attacking: melee on " + victim : "Attacking: melee";
    if (u.atk === "r") return victim ? "Attacking: shooting at " + victim : "Attacking: shooting";
    if (u.atk === "c") return victim ? "Not attacking yet: out of melee reach of " + victim : "Not attacking yet: out of melee reach";
    if (u.ai_off) return no("its AI is not running (" + clean(u.ai_off, 96) + ")");
    // The passive strategy is per engine: the combat list counts in combat, the other one out of it.
    const passive = String(u.passive || "").split(" ");
    if (u.st === "c" ? passive.includes("co") : u.st === "n" ? passive.includes("nc") : !!u.passive) return no("the passive strategy is on");
    if (REST[u.rest]) return no(REST[u.rest]);
    if (u.trace) return "Why trace: " + clean(u.trace, 96);
    const action = clean(u.action, 48);
    if (action && REFUSED[u.why]) return "Last try failed: " + action + ", " + REFUSED[u.why];
    if (u.cc === "r") return no("rooted");
    if (!u.target && u.st === "n") return no("no target, not in combat");
    if (!u.target && u.st === "c") return no("no target");
    return "No attack seen, reason not known (.tb why " + clean(u.name, 48).split(" ")[0] + " records it)";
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
          if (byUnit.size > 300) byUnit.delete(byUnit.keys().next().value);
        }
      },
      get(id) { return byUnit.get(String(id)) || []; },
      clear() { byUnit.clear(); },
    };
  }

  const STALL_MS = 60000;    // a running run with no step change, fight or movement for this long
  const STALL_YD = 3;
  const PULL_MS = 5000;      // hostiles that join within this time of the first belong to the pull
  const GAP_MS = 10000;      // a longer hole in the feed (hidden tab, pause, lost serve): only deaths are compared across it
  const DEATH_WHY_MS = 10000;
  const DEATH_MATCH_MS = 5000;

  // Watches consecutive frames and keeps a mark for each death, wipe, pause or stop, stall, tank loss, late join and hole.
  function createWatcher(keep) {
    const max = keep || 40;
    let marks = [], version = 0, nextId = 1;
    let prev = new Map(), firstAt = 0, lastAt = 0, runState = "", fightState = "", wiped = false;
    let still = null, pull = null, switched = new Map();
    let heard = new Map(); // a member's death event -> when the page first saw it
    const pending = new Map();
    let pack = null; // the expected pack of the step the run stands on
    let gap = null; // the row of the hole the feed is still in

    function reset() {
      prev = new Map(); firstAt = lastAt = 0; runState = fightState = ""; wiped = false;
      still = pull = null; switched = new Map(); heard = new Map(); gap = null;
      pending.clear();
      pack = null;
    }
    // The pack the plan expects on this step against the units in view, matched by spawn id only. A spawn that fought
    // the party stays joined while it lives. Keep a death after the corpse leaves the view.
    function trackPack(run, units, engaged, events, byId, priorAt, nowMs, serverTimed) {
      const expected = run && Array.isArray(run.expected) ? run.expected : [];
      if (!expected.length) { pack = null; return; }
      const key = run.plan + "|" + run.step;
      if (!pack || pack.key !== key) {
        pack = { key, joined: new Set(), dead: new Set(), sameReport: new Map(), since: nowMs };
      }
      const bySpawn = new Map();
      for (const u of units) {
        if (!u.spawn) continue;
        if (!bySpawn.has(u.spawn) || !u.dead) bySpawn.set(u.spawn, u);
      }
      for (const [mob] of engaged) if (mob.spawn) pack.joined.add(mob.spawn);
      for (const [spawn, u] of bySpawn) {
        if (!u.dead) {
          pack.dead.delete(spawn);
          pack.sameReport.delete(spawn);
          continue;
        }
        // A corpse alone does not tell us whether it fought this party.
        const sameReport = pack.sameReport.get(spawn);
        if (priorAt && serverTimed && sameReport && sameReport.diedAt === Infinity) {
          for (const e of events) {
            if (e && e.kind === "death" && String(e.dst) === String(u.id) && e.t > priorAt && e.t >= sameReport.joinedAt) {
              sameReport.diedAt = Math.min(sameReport.diedAt, e.t);
            }
          }
        } else if (priorAt && (serverTimed || !pack.dead.has(spawn)) && !pack.joined.has(spawn) &&
            expected.some((e) => e.spawn === spawn)) {
          const id = String(u.id);
          const diedAt = events.filter((e) => e && e.kind === "death" && String(e.dst) === id && e.t > priorAt)
            .reduce((first, e) => Math.min(first, e.t), Infinity);
          const hit = events.filter((e) => {
            if (!e || e.kind !== "damage" || (e.t > 0 && (e.t <= priorAt || e.t > diedAt))) return false;
            return (String(e.dst) === id && isParty(byId.get(String(e.src)))) ||
              (String(e.src) === id && isParty(byId.get(String(e.dst))));
          });
          if (hit.length || isParty(byId.get(String(u.target)))) {
            const joinedAt = hit.reduce((first, e) => e.t > 0 ? Math.min(first, e.t) : first, Infinity);
            pack.joined.add(spawn);
            pack.sameReport.set(spawn, { joinedAt, diedAt });
          }
        }
        pack.dead.add(spawn);
      }
      pack.cut = !!run.expected_cut;
      pack.rows = expected.map((e) => {
        const u = bySpawn.get(e.spawn);
        const state = pack.dead.has(e.spawn) ? "dead" : pack.joined.has(e.spawn) ? "joined" : "missing";
        return { spawn: e.spawn, name: clean(e.n || (u && u.name) || "unknown creature", 48), state, id: u ? String(u.id) : "",
          x: e.x, y: e.y, z: e.z };
      });
    }
    function packView() {
      if (!pack) return null;
      const count = (state) => pack.rows.filter((r) => r.state === state).length;
      const deadUnseen = pack.rows.filter((r) => r.state === "dead" && !pack.joined.has(r.spawn)).length;
      return {
        expected: pack.rows.length, joined: count("joined"), dead: count("dead"), missing: count("missing"), cut: pack.cut,
        rows: pack.rows, deadUnseen,
        sameReport: pack.rows.filter((r) => pack.sameReport.has(r.spawn))
          .map((r) => ({ name: r.name, ...pack.sameReport.get(r.spawn) })),
        late: marks.filter((m) => m.kind === "late" && m.at >= pack.since).map((m) => m.title.replace(/ joined late$/, "")),
      };
    }
    function add(kind, at, pos, title, reason) {
      const m = { id: nextId++, kind, at, x: pos.x, y: pos.y, z: pos.z, title: clean(title, 96), reason: clean(reason, 180) };
      marks.unshift(m);
      if (marks.length > max) {
        let drop = marks.length - 1;
        while (drop >= 0 && !EXPENDABLE[marks[drop].kind]) drop--;
        marks.splice(drop < 0 ? marks.length - 1 : drop, 1);
      }
      version++;
      return m;
    }
    const posOf = (u) => ({ x: +u.x || 0, y: +u.y || 0, z: +u.z || 0 });
    // Where the party is: its tank, else the middle of its living members (else of all of them).
    function anchor(party) {
      const alive = party.filter((u) => !u.dead);
      const tank = alive.find((u) => u.role === "tank");
      if (tank) return posOf(tank);
      const list = alive.length ? alive : party;
      const sum = list.reduce((s, u) => ({ x: s.x + (+u.x || 0), y: s.y + (+u.y || 0), z: s.z + (+u.z || 0) }), { x: 0, y: 0, z: 0 });
      const n = list.length || 1;
      return { x: sum.x / n, y: sum.y / n, z: sum.z / n };
    }

    // The feed was not read for a while. One row covers a run of slow polls; who was alive is kept, the rest starts afresh.
    function missed(from, to, serverTimed) {
      if (!gap) gap = Object.assign(add("gap", to, { x: 0, y: 0, z: 0 }, "", "Only deaths are compared across it"), { from });
      if (marks.includes(gap)) {
        gap.at = to;
        gap.title = "Not watching from " + clock(gap.from) + " to " + clock(to);
        version++;
      }
      prev = new Map([...prev].map(([id, was]) => [id, serverTimed ? { ...was, target: "" } : { dead: was.dead }]));
      runState = fightState = "";
      still = pull = null;
      switched = new Map();
    }

    function push(frame, receivedAt) {
      // The server measures the roster's age when it copies the roster for this report.
      const rosterAt = Date.parse(frame && frame.at);
      const serverTimed = Number.isFinite(rosterAt);
      const nowMs = serverTimed ? rosterAt + (Number(frame.age_ms) || 0) : receivedAt;
      const priorAt = lastAt;
      if (!firstAt) firstAt = nowMs;
      const units = (frame && frame.units) || [];
      let events = (frame && frame.events) || [];
      if (serverTimed) {
        events = events.filter((e) => {
          if (!e || !(e.t > nowMs)) return true;
          pending.set(JSON.stringify(e), e);
          return false;
        });
        const ready = events.length;
        for (const [key, e] of pending) {
          if (e.t > nowMs) continue;
          events.push(e);
          pending.delete(key);
        }
        if (events.length > ready) events.sort((a, b) => (a?.t || 0) - (b?.t || 0));
      }
      const run = (frame && frame.run) || null;
      const fight = (frame && frame.fight) || null;
      const afterGap = !!lastAt && nowMs - lastAt > GAP_MS;
      if (afterGap) missed(lastAt, nowMs, serverTimed);
      else gap = null;
      lastAt = nowMs;

      const byId = new Map(units.map((u) => [String(u.id), u]));
      const party = units.filter(isParty);
      const fState = fight ? String(fight.state || "") : "";

      const fresh = prev.size ? nowMs : -Infinity;
      const reportedDeaths = new Map();
      function inferDeaths() {
        for (const u of party) {
          const id = String(u.id), was = prev.get(id);
          if (!was) continue;
          if (serverTimed && was.dead && !u.dead && was.inferredDeath) was.inferredDeath.revivedAt = nowMs;
          const eventSeen = serverTimed ? nowMs - was.reportedAt <= DEATH_MATCH_MS : was.reportedDeath;
          if (was.dead || !u.dead || eventSeen || reportedDeaths.has(id)) continue;
          const m = add("death", nowMs, posOf(u), clean(u.name, 48) + " died", "");
          Object.assign(m, { unit: id, since: priorAt, noticed: afterGap });
          if (serverTimed) {
            m.lifeSince = was.revivedAt;
            was.inferredDeath = m;
          }
        }
      }
      // A delayed event from an earlier death must leave the current state transition available for its own event.
      if (serverTimed) inferDeaths();
      for (const e of events) {
        if (!e || e.kind !== "death") continue;
        const id = String(e.dst), key = e.t + "|" + id + "|" + (e.dst ? "" : e.text);
        if (heard.has(key)) continue;
        heard.set(key, { e, at: fresh });
        const u = byId.get(id);
        const was = prev.get(id);
        if (!isParty(u) || !was) continue;
        const candidates = marks.filter((m) => m.kind === "death" && m.unit === id && !m.reported);
        let inferred = candidates.find((m) => e.t > m.since && e.t <= m.at);
        if (serverTimed && !inferred) {
          const close = candidates.filter((m) => e.t >= m.since - DEATH_MATCH_MS && e.t <= m.at + DEATH_MATCH_MS);
          inferred = close.find((m) => (!m.lifeSince || e.t > m.lifeSince) && (!m.revivedAt || e.t <= m.revivedAt)) ||
            close.find((m) => u.dead ? !m.revivedAt : m.revivedAt && e.t > m.revivedAt);
        }
        if (!(e.t > firstAt) && !(serverTimed && inferred)) continue;
        const title = clean(u.name, 48) + " died";
        const m = inferred || add("death", e.t, posOf(u), title, "");
        Object.assign(m, { unit: id, at: e.t, noticed: false, reason: clean(e.text, 180), reported: true });
        if (!serverTimed || (!inferred && !u.dead && !was.dead && e.t > (was.revivedAt || 0))) {
          reportedDeaths.set(id, e.t);
        }
        marks.sort((a, b) => b.at - a.at || b.id - a.id);
        version++;
      }
      if (!serverTimed) inferDeaths();
      if (heard.size > 300) heard = new Map([...heard].slice(-200));
      for (const m of marks) {
        if (m.kind !== "death" || m.reason || nowMs - m.at > DEATH_WHY_MS) continue;
        let why = null;
        for (const h of heard.values()) {
          if (h.at < m.at - DEATH_WHY_MS) continue;
          if (serverTimed && (h.e.dst || h.e.t <= m.since || h.e.t > m.at)) continue;
          if (m.unit === String(h.e.dst) || String(h.e.text || "").startsWith(m.title)) why = h.e;
        }
        if (why) { m.reason = clean(why.text, 180); version++; }
      }

      const allDead = party.length > 0 && party.every((u) => u.dead);
      // One member among other characters says nothing about the rest of its group (the feed may not know its side).
      const known = party.length > 1 || !units.some((u) => !isParty(u) && u.kind !== "pet" && (u.class || u.faction));
      const anyAlive = party.some((u) => !u.dead);
      if (!wiped && ((fState === "wipe" && fightState && fightState !== "wipe") || (allDead && known && party.some((u) => {
        const was = prev.get(String(u.id));
        return was && !was.dead;
      })))) {
        wiped = true;
        add("wipe", nowMs, anchor(party), "Wipe" + (fight && fight.name ? ": " + fight.name : ""), run ? run.note : "").noticed = afterGap;
      } else if (wiped && anyAlive && fState !== "wipe") {
        wiped = false;
      }
      fightState = fState;

      const rState = run ? run.state : "";
      if ((rState === "paused" || rState === "stopped") && runState === "running" && party.length) {
        add("pause", nowMs, anchor(party), "Run " + rState + " at step " + run.step, run.note);
      }
      runState = rState;

      // Creatures that fight the party now. A roster character (it has a class or a faction) is not one, even when the
      // feed calls it hostile.
      const engaged = [];
      for (const u of units) {
        if ((u.kind !== "hostile" && u.kind !== "neutral") || u.faction || u.class || u.dead || !u.target) continue;
        const victim = Core.resolveTarget(u, units, byId);
        if (victim && (isParty(victim) || victim.kind === "pet")) engaged.push([u, victim]);
      }

      const busy = !run || run.state !== "running" || !party.length || fState === "combat" || engaged.length > 0 || allDead || party.some((u) => u.rest);
      if (busy) still = null;
      else if (!still || still.step !== run.step || party.some((u) => {
        const at = still.pos.get(String(u.id));
        return !at || Math.hypot((+u.x || 0) - at.x, (+u.y || 0) - at.y) > STALL_YD;
      })) {
        still = { step: run.step, since: nowMs, marked: false, pos: new Map(party.map((u) => [String(u.id), posOf(u)])) };
      } else if (!still.marked && nowMs - still.since >= STALL_MS) {
        still.marked = true;
        add("stall", nowMs, anchor(party), "No progress at step " + run.step,
          "No movement or step change since " + clock(still.since) + (run.note ? ": " + run.note : ""));
      }

      if (engaged.length) {
        // A page that opens in the middle of a fight takes everyone it sees as the pull.
        if (!pull) pull = { start: prev.size ? nowMs : nowMs - PULL_MS - 1, ids: new Set(), quiet: 0, all: !prev.size };
        pull.quiet = 0;
        for (const [mob, victim] of engaged) {
          const id = String(mob.id);
          if (pull.ids.has(id)) continue;
          if (!pull.all && nowMs - pull.start > PULL_MS) {
            add("late", nowMs, posOf(mob), clean(mob.name, 48) + " joined late", "Went for " + clean(victim.name, 48) + " (may be a summon or the next pull)");
          }
          pull.ids.add(id);
        }
        pull.all = false;
      } else if (pull) {
        if (!pull.quiet) pull.quiet = nowMs;
        else if (nowMs - pull.quiet >= PULL_MS) { pull = null; switched.clear(); }
      }

      // A mob that leaves a living tank for somebody else.
      for (const [mob, victim] of engaged) {
        const was = prev.get(String(mob.id));
        if (!was || !was.target || victim.role === "tank" || !isParty(victim) || victim.dead) continue;
        const old = byId.get(was.target);
        if (!old || old === victim || old.dead || old.role !== "tank") continue;
        if (nowMs - (switched.get(String(mob.id)) || -GAP_MS) < GAP_MS) continue;
        switched.set(String(mob.id), nowMs);
        add("switch", nowMs, posOf(victim), clean(mob.name, 48) + " left " + clean(old.name, 48), "Now on " + clean(victim.name, 48));
      }

      trackPack(run, units, engaged, events, byId, priorAt, nowMs, serverTimed);

      const next = new Map();
      for (const u of units) {
        const victim = u.target ? Core.resolveTarget(u, units, byId) : null;
        const id = String(u.id);
        const was = prev.get(id);
        const seen = { dead: !!u.dead, target: victim ? String(victim.id) : "", reportedDeath: reportedDeaths.has(id) };
        if (serverTimed && was) {
          seen.revivedAt = was.dead && !u.dead ? nowMs : was.revivedAt;
          seen.inferredDeath = u.dead ? was.inferredDeath : null;
          const reportedAt = reportedDeaths.get(id) || was.reportedAt;
          if (!u.dead && !was.dead && nowMs - reportedAt <= DEATH_MATCH_MS) {
            seen.reportedAt = reportedAt;
          }
        }
        next.set(id, seen);
      }
      prev = next;
    }

    return {
      push,
      pack: packView,
      marks: () => marks,
      version: () => version,
      clear() { marks = []; version++; reset(); },
    };
  }

  function pathAge(path) {
    const age = Math.trunc(+path.age_s);
    // An unchanged path is not sent again, so a short silence says nothing.
    return age >= 5 ? "no news for " + age + " seconds" : "";
  }

  // Where a bot walks, in words (module key TortoiseBots.Dashboard.PathCapture); "" without a record.
  function pathLine(u) {
    const path = u && u.path;
    if (!path) return "";
    const walks = Array.isArray(path.p) && path.p.length > 0;
    const verdict = path.st === "partial" ? "the path stops short (partial)" : path.st === "none" ? "no path found" :
      path.st === "reached" ? "a full path was found" : walks ? "on a path" :
        path.to ? "move refused" : "trying to move";
    const away = path.to ? Math.round(Math.hypot((+path.to[0] || 0) - (+u.x || 0), (+path.to[1] || 0) - (+u.y || 0))) : 0;
    const n = Math.max(0, Math.trunc(+path.n) || 0), stalled = Math.trunc(+path.stall_s) || 0;
    const age = pathAge(path);
    return "Walking: " + verdict + (path.to ? " · asked to go " + away + " yd away" : "") +
      (stalled > 0 ? " · no progress for " + stalled + " s" : "") +
      " · " + n + " move request" + (n === 1 ? "" : "s") + (age ? " · " + age : "");
  }

  // The expected pack in words, under the run's reason.
  function packLines(pack) {
    if (!pack) return [];
    const list = (rows) => {
      const names = rows.slice(0, 6).map((r) => r.name + (r.id ? "" : " (not in view)"));
      return names.join(", ") + (rows.length > 6 ? " and " + (rows.length - 6) + " more" : "");
    };
    const unseen = pack.deadUnseen ? " (" + pack.deadUnseen + " not seen joining since this page opened)" : "";
    const out = ["Pull: expected " + pack.expected + " · joined " + pack.joined + " · missing " + pack.missing +
      (pack.dead ? " · dead " + pack.dead + unseen : "") + (pack.cut ? " (the plan's list is cut short)" : "")];
    const missing = pack.rows.filter((r) => r.state === "missing");
    if (missing.length) out.push("missing: " + list(missing));
    for (const { name, joinedAt, diedAt } of pack.sameReport.slice(0, 6)) {
      out.push(Number.isFinite(joinedAt) && Number.isFinite(diedAt)
        ? name + " joined at " + clock(joinedAt) + " and died at " + clock(diedAt)
        : name + " joined and died");
    }
    if (pack.late.length) out.push("joined late: " + pack.late.slice(0, 6).join(", ") +
      (pack.late.length > 6 ? " and " + (pack.late.length - 6) + " more" : ""));
    return out;
  }

  // What the picture lacks, in words, so a guess is not read as a fact.
  function missingNotes(units, hasGround, artMissing) {
    const out = [];
    if (hasGround === false) out.push("No ground loaded for this map: heights and walls are not shown.");
    const guessed = (units || []).filter((u) => u && u.z_approx && !u.dead).length;
    if (guessed) out.push("Height guessed for " + guessed + (guessed === 1 ? " creature." : " creatures."));
    if (artMissing) out.push("Some model files are missing: those units are plain figures.");
    return out;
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
    const marksBox = make("section", "v3d-panel v3d-marks-panel", column);
    const facts = popover ? make("div", "v3d-facts", popover) : null;
    runBox.hidden = marksBox.hidden = true;
    let runSig = "", marksSig = "", factsSig = "", openMark = 0, openRow = null, last = null;

    function renderRun(run, notes, pack) {
      const r = runLines(run);
      const packed = r ? packLines(pack) : [];
      const sig = JSON.stringify([r, notes, packed]);
      if (sig === runSig) return;
      runSig = sig;
      runBox.hidden = !r && !notes.length;
      runBox.replaceChildren();
      if (r) {
        const head = make("div", "v3d-panel-head", runBox);
        line(head, "v3d-panel-title", "Run");
        line(head, "v3d-run-state is-" + r.state, r.state);
        line(runBox, "v3d-run-where", r.where);
        if (r.current) line(runBox, "v3d-run-where", r.current);
        if (r.reason) line(runBox, "v3d-run-reason", r.reason);
        for (const t of packed) line(runBox, "v3d-run-pack", t);
        for (const t of r.next) line(runBox, "v3d-run-next", "next " + t);
        if (!r.next.length) line(runBox, "v3d-run-next", "next steps unknown");
      }
      for (const n of notes) line(runBox, "v3d-run-missing", n);
    }

    function renderMarks(marks, version) {
      const sig = version + ":" + openMark;
      if (sig === marksSig) return;
      marksSig = sig;
      marksBox.hidden = !marks.length;
      marksBox.replaceChildren();
      openRow = null;
      if (!marks.length) return;
      const head = make("div", "v3d-panel-head", marksBox);
      line(head, "v3d-panel-title", "Marks");
      line(head, "v3d-run-next", String(marks.length));
      for (const m of marks) {
        const row = make("div", "v3d-mark is-" + m.kind, marksBox);
        line(row, "", (m.noticed ? "noticed at " : "") + clock(m.at) + " · " + m.title);
        if (m.id === openMark) {
          line(row, "v3d-run-reason", MARK_KINDS[m.kind] + ": " + (m.reason || "no reason reported"));
          openRow = row;
        }
        row.addEventListener("click", () => open(openMark === m.id ? 0 : m.id));
      }
    }

    function renderFacts(unit, byId, rows) {
      if (!facts) return;
      const pairs = unitFacts(unit, byId);
      const attack = unit ? attackLine(unit, byId) : "";
      const walk = pathLine(unit);
      const sig = unit ? JSON.stringify([unit.id, attack, walk, pairs, rows.length && rows[0].at]) : "";
      if (sig === factsSig) return;
      factsSig = sig;
      facts.replaceChildren();
      if (attack) line(facts, "v3d-sel-why", attack);
      if (walk) line(facts, "v3d-sel-sub", walk);
      for (const [k, v] of pairs) line(facts, "v3d-sel-sub", k + ": " + v);
      if (rows.length) line(facts, "v3d-panel-title", "Recent");
      for (const row of rows.slice(0, 5)) line(facts, "v3d-sel-sub", clock(row.at) + " " + row.text);
      if (unit && isParty(unit) && !unit.player && !attack.includes(".tb why")) line(facts, "v3d-sel-hint", "Why not something else: .tb why " + clean(unit.name, 48).split(" ")[0]);
    }

    function open(id) {
      openMark = id;
      if (!last) return;
      renderMarks(last.marks, last.version);
      // The list scrolls on its own: bring the opened row into it, without moving the column.
      if (openRow && openRow.offsetParent) {
        const top = openRow.offsetTop - marksBox.offsetTop;
        if (top < marksBox.scrollTop || top + openRow.offsetHeight > marksBox.scrollTop + marksBox.clientHeight) marksBox.scrollTop = top - 4;
      }
      if (handlers && handlers.onMark) handlers.onMark(id);
    }

    return {
      // view: {run, units, popoverId, marks, version, history(id), hasGround, artMissing}
      update(view) {
        last = view;
        const byId = new Map((view.units || []).map((u) => [String(u.id), u]));
        renderRun(view.run, missingNotes(view.units, view.hasGround, view.artMissing), view.pack);
        renderMarks(view.marks, view.version);
        const unit = view.popoverId ? byId.get(String(view.popoverId)) ||
          view.away?.find(u => String(u.id) === view.popoverId) || null : null;
        renderFacts(unit, byId, unit ? view.history(unit.id) : []);
      },
      open,
      openId: () => openMark,
      runBox, marksBox, facts,
    };
  }

  const api = { runLines, packLines, attackLine, pathLine, pathAge, unitFacts, createDecisionLog, createWatcher,
    missingNotes, createPanels, clock, MARK_KINDS };
  if (typeof module !== "undefined" && module.exports) module.exports = api; else root.View3DDebug = api;
})(typeof self !== "undefined" ? self : this);
