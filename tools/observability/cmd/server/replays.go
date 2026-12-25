package main

import (
	"encoding/json"
	"errors"
	"log"
	"net/http"
	"sync"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/history"
	"tortoise-observability/internal/meters"
	"tortoise-observability/internal/replays"
	"tortoise-observability/internal/state"
	"tortoise-observability/internal/udp"
)

// replaySource is what a saved replay is made from: the store's fight track with its decision changes.
type replaySource interface {
	trackSource
	TrackWindow(commander string, from, to int64) ([]state.TrackFrame, map[uint32]string, bool)
	Decisions(commander string, from, to int64) []state.TrackDecision
}

// fightDecisions is the bots' decision changes over a fight, with t in ms from its start (what already stood then is at 0);
// nil when the source keeps none.
func fightDecisions(src any, f combat.Fight) []state.TrackDecision {
	d, ok := src.(interface {
		Decisions(commander string, from, to int64) []state.TrackDecision
	})
	if !ok {
		return nil
	}
	out := d.Decisions(f.Commander, f.Start, f.Start+int64(f.DurMS)/1000+1)
	for i := range out {
		out[i].T = max(0, (out[i].T-f.Start)*1000)
	}
	return out
}

// replayRecord builds a fight's saved replay from what memory still holds of it.
func replayRecord(src replaySource, key string, f combat.Fight) replays.Record {
	from, to := f.Start-state.TrackEdgeSec, f.Start+int64(f.DurMS)/1000+state.TrackEdgeSec+5
	rec := replays.Record{Key: key, Commander: f.Commander, Fight: f, Meters: metersJSON(src, f), Decisions: fightDecisions(src, f)}
	if frames, names, tracked := src.TrackWindow(f.Commander, from, to); len(frames) > 0 {
		if raw, err := json.Marshal(state.TrackJSONX(f.Commander, frames, names, tracked)); err == nil {
			rec.Track = raw
		}
	}
	return rec
}

// replaySaveDelay is the wait before a finished fight is saved, so the track holds its last reports (as the history waits).
const replaySaveDelay = 6 * time.Second

// replaySaver saves every finished fight that has kept positions, and hands it on to the history.
type replaySaver struct {
	store *replays.Store
	src   replaySource
	next  udp.HistorySink // nil: no history

	mu      sync.Mutex
	pending map[*time.Timer]history.Item
	closed  bool
	running sync.WaitGroup
}

func newReplaySaver(store *replays.Store, src replaySource, next udp.HistorySink) *replaySaver {
	return &replaySaver{store: store, src: src, next: next, pending: map[*time.Timer]history.Item{}}
}

// Enqueue never blocks: the fight is saved later, off the caller's goroutine.
func (s *replaySaver) Enqueue(it history.Item) bool {
	s.mu.Lock()
	if !s.closed {
		var t *time.Timer
		s.running.Add(1)
		t = time.AfterFunc(replaySaveDelay, func() {
			s.mu.Lock()
			item, ok := s.pending[t]
			delete(s.pending, t)
			s.mu.Unlock()
			if ok {
				s.save(item)
				s.running.Done()
			}
		})
		s.pending[t] = it
	}
	s.mu.Unlock()
	if s.next != nil {
		return s.next.Enqueue(it)
	}
	return true
}

func (s *replaySaver) save(it history.Item) {
	f := it.Fight
	rec := replayRecord(s.src, combat.Key(f.Commander, it.Session, f.ID), f)
	if len(rec.Track) == 0 {
		return // no positions were kept: nothing the history does not already hold
	}
	if _, err := s.store.Save(rec); err != nil {
		log.Printf("[Replays] fight of %s not saved: %v", f.Commander, err)
	}
}

// Close saves what still waits, and waits for a save that is running.
func (s *replaySaver) Close() {
	s.mu.Lock()
	s.closed = true
	var left []history.Item
	for t, it := range s.pending {
		t.Stop()
		delete(s.pending, t)
		left = append(left, it)
	}
	s.mu.Unlock()
	for _, it := range left {
		s.save(it)
		s.running.Done()
	}
	s.running.Wait()
}

func replayError(w http.ResponseWriter, status int, msg string) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(map[string]string{"error": msg})
}

// replayListHandler serves GET /api/v1/combat/replays?commander=: the saved fights, newest first.
func replayListHandler(rs *replays.Store) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if rs == nil {
			writeJSON(w, map[string]any{"enabled": false, "replays": []replays.Entry{}})
			return
		}
		list, damaged := rs.List(r.URL.Query().Get("commander"))
		writeJSON(w, map[string]any{"enabled": true, "replays": list, "damaged": damaged})
	}
}

// replayOpenHandler serves GET /api/v1/combat/replays/{id}: the fight as the detail route answers it, with its positions.
func replayOpenHandler(rs *replays.Store, combatStore *combat.Store) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		var rec replays.Record
		ok := false
		if rs != nil {
			rec, ok = rs.Get(r.PathValue("id"))
		}
		if !ok {
			replayError(w, http.StatusNotFound, "no such saved fight, or its file is damaged")
			return
		}
		writeJSON(w, struct {
			Fight     combat.Fight          `json:"fight"`
			Warnings  []combat.Warning      `json:"warnings"`
			Meters    *meters.Series        `json:"meters,omitempty"`
			Decisions []state.TrackDecision `json:"decisions,omitempty"`
			Track     json.RawMessage       `json:"track,omitempty"`
			Saved     map[string]any        `json:"saved"`
		}{rec.Fight, combat.Judge(rec.Fight, combatStore.Rules()), decodeMeters(rec.Meters), rec.Decisions, rec.Track,
			map[string]any{"id": replays.ID(rec.Key), "kept": rec.Kept, "track": len(rec.Track) > 0}})
	}
}

// replayDeleteHandler serves DELETE /api/v1/combat/replays/{id}.
func replayDeleteHandler(rs *replays.Store) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		id := r.PathValue("id")
		if rs == nil || !rs.Delete(id) {
			// A file the disk would not give up is still listed: that is not the same answer as one that is not there.
			if rs != nil && rs.Has(id) {
				replayError(w, http.StatusInternalServerError, "the saved fight could not be deleted; see the dashboard log")
				return
			}
			replayError(w, http.StatusNotFound, "no such saved fight")
			return
		}
		w.WriteHeader(http.StatusNoContent)
	}
}

// replayKeepHandler serves POST /api/v1/combat/replays?key=: "keep this". A fight already saved is only marked; another is
// built from the fight still in memory or in the history, with whatever positions memory holds.
func replayKeepHandler(rs *replays.Store, combatStore *combat.Store, historyStore *history.Store, src replaySource) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		if rs == nil {
			replayError(w, http.StatusNotFound, "saved replays are off")
			return
		}
		key := r.URL.Query().Get("key")
		var rec replays.Record
		found := false
		if e, ok := rs.Find(key); ok && e.HasTrack {
			rec, found = rs.Get(e.ID)
		}
		if !found {
			if f, _, ok := combatStore.GetKey(key); ok {
				rec, found = replayRecord(src, key, f), true
			} else if historyStore != nil {
				if f, _, raw, ok := historyStore.FightMeters(key); ok {
					rec, found = replayRecord(src, key, f), true
					if len(raw) > 0 {
						rec.Meters = raw
					}
				}
			}
		}
		if !found {
			replayError(w, http.StatusNotFound, "no finished fight with that key")
			return
		}
		rec.Kept = true
		e, err := rs.Save(rec)
		if err != nil {
			if errors.Is(err, replays.ErrKeptFull) {
				replayError(w, http.StatusInsufficientStorage, err.Error())
				return
			}
			log.Printf("[Replays] keep: %v", err)
			replayError(w, http.StatusInsufficientStorage, "the fight could not be saved; see the dashboard log")
			return
		}
		writeJSON(w, e)
	}
}
