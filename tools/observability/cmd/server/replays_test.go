package main

import (
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"net/url"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/history"
	"tortoise-observability/internal/replays"
	"tortoise-observability/internal/state"
)

type fakeReplayTrack struct{ fakeTrack }

func (f *fakeReplayTrack) TrackWindow(commander string, from, to int64) ([]state.TrackFrame, map[uint32]string, bool) {
	return f.frames, nil, true
}

func (f *fakeReplayTrack) Decisions(commander string, from, to int64) []state.TrackDecision {
	if len(f.frames) == 0 {
		return nil
	}
	return []state.TrackDecision{
		{T: from - 5, GUID: 3, Name: "Pew", Action: "drink"},
		{T: from + 4, GUID: 3, Name: "Pew", Action: "frostbolt", Target: "Murk Worm"},
	}
}

func replayMux(rs *replays.Store, st *combat.Store, src replaySource) *http.ServeMux {
	mux := http.NewServeMux()
	mux.HandleFunc("GET /api/v1/combat/replays", replayListHandler(rs))
	mux.HandleFunc("POST /api/v1/combat/replays", replayKeepHandler(rs, st, nil, src))
	mux.HandleFunc("GET /api/v1/combat/replays/{id}", replayOpenHandler(rs, st))
	mux.HandleFunc("DELETE /api/v1/combat/replays/{id}", replayDeleteHandler(rs))
	return mux
}

func call(mux *http.ServeMux, method, path string) (int, map[string]json.RawMessage) {
	rec := httptest.NewRecorder()
	mux.ServeHTTP(rec, httptest.NewRequest(method, path, nil))
	var out map[string]json.RawMessage
	_ = json.Unmarshal(rec.Body.Bytes(), &out)
	return rec.Code, out
}

// Keep, list, open after a restart, delete: the saved file carries the fight, its positions, meters and decisions.
func TestReplayRoutes(t *testing.T) {
	st := combat.NewStore(nil)
	if !st.Add(1, meterFight("a")) {
		t.Fatal("Add refused")
	}
	dir := t.TempDir()
	rs, err := replays.Open(dir, replays.Limits{}, nil)
	if err != nil {
		t.Fatal(err)
	}
	src := &fakeReplayTrack{fakeTrack{frames: meterFrames(1000, 3)}}
	key := combat.Key("G", 1, "a")
	mux := replayMux(rs, st, src)
	if code, _ := call(mux, "POST", "/api/v1/combat/replays?key=nothing"); code != http.StatusNotFound {
		t.Fatalf("keep of an unknown fight: %d", code)
	}
	if code, got := call(mux, "POST", "/api/v1/combat/replays?key="+url.QueryEscape(key)); code != http.StatusOK || string(got["kept"]) != "true" {
		t.Fatalf("keep: %d %s", code, got)
	}
	// A restart: a new daemon has neither the fight nor the track, only the folder.
	rs, err = replays.Open(dir, replays.Limits{}, nil)
	if err != nil {
		t.Fatal(err)
	}
	mux = replayMux(rs, combat.NewStore(nil), &fakeReplayTrack{})
	id := replays.ID(key)
	code, got := call(mux, "GET", "/api/v1/combat/replays?commander=G")
	var list []replays.Entry
	_ = json.Unmarshal(got["replays"], &list)
	if code != http.StatusOK || len(list) != 1 || list[0].ID != id || !list[0].HasTrack {
		t.Fatalf("list: %d %+v", code, list)
	}
	code, got = call(mux, "GET", "/api/v1/combat/replays/"+id)
	var track struct {
		Frames []any `json:"frames"`
	}
	var dec []state.TrackDecision
	_ = json.Unmarshal(got["track"], &track)
	_ = json.Unmarshal(got["decisions"], &dec)
	if code != http.StatusOK || len(track.Frames) != 12 || got["fight"] == nil || got["meters"] == nil || got["warnings"] == nil {
		t.Fatalf("open: %d %s", code, got)
	}
	if len(dec) != 2 || dec[0].T != 0 || dec[1].T != 4000 || dec[1].Target != "Murk Worm" {
		t.Fatalf("decisions in ms from the start: %+v", dec)
	}
	// Keeping it again from the file alone keeps the positions.
	if code, got := call(mux, "POST", "/api/v1/combat/replays?key="+url.QueryEscape(key)); code != http.StatusOK || string(got["track"]) != "true" {
		t.Fatalf("keep again: %d %s", code, got)
	}
	if code, _ := call(mux, "DELETE", "/api/v1/combat/replays/"+id); code != http.StatusNoContent {
		t.Fatalf("delete: %d", code)
	}
	for _, p := range []string{id, "..%2F..%2Fetc%2Fpasswd"} {
		if code, _ := call(mux, "GET", "/api/v1/combat/replays/"+p); code != http.StatusNotFound {
			t.Errorf("GET %s: %d", p, code)
		}
		if code, _ := call(mux, "DELETE", "/api/v1/combat/replays/"+p); code != http.StatusNotFound {
			t.Errorf("DELETE %s: %d", p, code)
		}
	}
	off := replayMux(nil, st, src)
	if code, got := call(off, "GET", "/api/v1/combat/replays"); code != http.StatusOK || string(got["enabled"]) != "false" {
		t.Errorf("off: %d %s", code, got)
	}
}

func TestReplayKeepReportsNoRoom(t *testing.T) {
	st := combat.NewStore(nil)
	f := meterFight("a")
	if !st.Add(1, f) {
		t.Fatal("Add refused")
	}
	rs, err := replays.Open(t.TempDir(), replays.Limits{MaxFiles: 1}, nil)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := rs.Save(replays.Record{Key: "kept", Kept: true}); err != nil {
		t.Fatal(err)
	}
	mux := replayMux(rs, st, &fakeReplayTrack{})
	key := combat.Key(f.Commander, 1, f.ID)
	code, got := call(mux, "POST", "/api/v1/combat/replays?key="+url.QueryEscape(key))
	if code != http.StatusInsufficientStorage || string(got["error"]) != `"kept fights leave no room to save this fight"` {
		t.Fatalf("keep: %d %s", code, got)
	}
}

type countingSink struct{ n int }

func (c *countingSink) Enqueue(history.Item) bool { c.n++; return true }

// A finished fight is handed on to the history at once and saved when its track is complete; a shutdown saves what waits.
// A fight without kept positions takes no file.
func TestReplaySaver(t *testing.T) {
	rs, err := replays.Open(t.TempDir(), replays.Limits{}, nil)
	if err != nil {
		t.Fatal(err)
	}
	next := &countingSink{}
	s := newReplaySaver(rs, &fakeReplayTrack{fakeTrack{frames: meterFrames(1000, 3)}}, next)
	s.Enqueue(history.Item{Session: 1, Fight: meterFight("a"), At: time.Now()})
	if list, _ := rs.List(""); next.n != 1 || len(list) != 0 {
		t.Fatalf("before the wait: %d %+v", next.n, list)
	}
	s.Close()
	s.Close()
	if list, _ := rs.List(""); len(list) != 1 || list[0].Kept || list[0].Key != combat.Key("G", 1, "a") {
		t.Fatalf("after close: %+v", list)
	}
	s = newReplaySaver(rs, &fakeReplayTrack{}, nil)
	s.Enqueue(history.Item{Session: 1, Fight: meterFight("b"), At: time.Now()})
	s.Close()
	if list, _ := rs.List(""); len(list) != 1 {
		t.Fatalf("a fight without positions was saved: %+v", list)
	}
}

func TestReplayMutationsRequireSameOrigin(t *testing.T) {
	st := combat.NewStore(nil)
	if !st.Add(1, meterFight("a")) {
		t.Fatal("Add refused")
	}
	rs, err := replays.Open(t.TempDir(), replays.Limits{}, nil)
	if err != nil {
		t.Fatal(err)
	}
	src := &fakeReplayTrack{fakeTrack{frames: meterFrames(1000, 3)}}
	key := combat.Key("G", 1, "a")
	mux := http.NewServeMux()
	mux.HandleFunc("POST /api/v1/combat/replays", requireSameOrigin(replayKeepHandler(rs, st, nil, src)))
	mux.HandleFunc("DELETE /api/v1/combat/replays/{id}", requireSameOrigin(replayDeleteHandler(rs)))

	for _, origin := range []string{"", "http://evil.example", "null"} {
		for _, tc := range []struct{ method, path string }{
			{"POST", "/api/v1/combat/replays?key=" + url.QueryEscape(key)},
			{"DELETE", "/api/v1/combat/replays/" + replays.ID(key)},
		} {
			req := httptest.NewRequest(tc.method, tc.path, nil)
			req.Host = "127.0.0.1:8095"
			if origin != "" {
				req.Header.Set("Origin", origin)
			}
			rec := httptest.NewRecorder()
			mux.ServeHTTP(rec, req)
			if rec.Code != http.StatusForbidden {
				t.Errorf("%s %s Origin=%q: got %d, want 403", tc.method, tc.path, origin, rec.Code)
			}
		}
	}

	req := httptest.NewRequest("POST", "/api/v1/combat/replays?key="+url.QueryEscape(key), nil)
	req.Host = "127.0.0.1:8095"
	req.Header.Set("Origin", "http://127.0.0.1:8095")
	rec := httptest.NewRecorder()
	mux.ServeHTTP(rec, req)
	if rec.Code != http.StatusOK {
		t.Fatalf("same-origin POST: got %d", rec.Code)
	}
	req = httptest.NewRequest("DELETE", "/api/v1/combat/replays/"+replays.ID(key), nil)
	req.Host = "127.0.0.1:8095"
	req.Header.Set("Origin", "http://127.0.0.1:8095")
	rec = httptest.NewRecorder()
	mux.ServeHTTP(rec, req)
	if rec.Code != http.StatusNoContent {
		t.Fatalf("same-origin DELETE: got %d", rec.Code)
	}
}

// TestReplayDeleteSaysWhichFailure: a fight that is not there and one the disk would not give up are two answers, and
// neither names a path.
func TestReplayDeleteSaysWhichFailure(t *testing.T) {
	dir := t.TempDir()
	rs, err := replays.Open(dir, replays.Limits{}, nil)
	if err != nil {
		t.Fatal(err)
	}
	e, err := rs.Save(replays.Record{Key: "k", Commander: "G"})
	if err != nil {
		t.Fatal(err)
	}
	// A folder with something in it in the file's place cannot be removed, whoever runs the test.
	path := filepath.Join(dir, e.ID+".json")
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	if err := os.MkdirAll(filepath.Join(path, "x"), 0700); err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	mux.HandleFunc("DELETE /api/v1/combat/replays/{id}", replayDeleteHandler(rs))
	for _, tc := range []struct {
		id   string
		code int
		want string
	}{
		{"0000000000000000", http.StatusNotFound, "no such saved fight"},
		{e.ID, http.StatusInternalServerError, "could not be deleted; see the dashboard log"},
	} {
		rec := httptest.NewRecorder()
		mux.ServeHTTP(rec, httptest.NewRequest("DELETE", "/api/v1/combat/replays/"+tc.id, nil))
		body := rec.Body.String()
		if rec.Code != tc.code || !strings.Contains(body, tc.want) || strings.Contains(body, dir) {
			t.Errorf("delete %s: got %d %q, want %d with %q and no path", tc.id, rec.Code, body, tc.code, tc.want)
		}
	}
}
