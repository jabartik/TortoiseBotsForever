package replays

import (
	"encoding/json"
	"errors"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/state"
)

type clock struct{ t time.Time }

func (c *clock) now() time.Time { return c.t }

func record(key string, track bool) Record {
	r := Record{Key: key, Commander: "Lead", Fight: combat.Fight{ID: key, Commander: "Lead", BossName: "Onyxia", Start: 1000, DurMS: 30000},
		Decisions: []state.TrackDecision{{T: 1002, GUID: 1, Name: "Tank", Action: "taunt"}}}
	if track {
		r.Track = json.RawMessage(`{"commander":"Lead","tracked":true,"frames":[{"t":1000}],"names":{}}`)
	}
	return r
}

func open(t *testing.T, dir string, c *clock, lim Limits) *Store {
	t.Helper()
	s, err := Open(dir, lim, c.now)
	if err != nil {
		t.Fatal(err)
	}
	return s
}

func keys(s *Store) string {
	list, _ := s.List("")
	var out []string
	for _, e := range list {
		out = append(out, e.Key)
	}
	return strings.Join(out, " ")
}

func TestSaveSurvivesRestart(t *testing.T) {
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{})
	e, err := s.Save(record("a", true))
	if err != nil || !e.HasTrack || e.Kept || e.ID == "" || e.Boss != "Onyxia" {
		t.Fatalf("saved %+v: %v", e, err)
	}
	s = open(t, dir, c, Limits{})
	r, ok := s.Get(e.ID)
	if !ok || r.V != Version || r.Fight.BossName != "Onyxia" || len(r.Decisions) != 1 || len(r.Track) == 0 {
		t.Fatalf("after a restart: %v %+v", ok, r)
	}
	if found, ok := s.Find("a"); !ok || found.ID != e.ID {
		t.Fatalf("find: %v %+v", ok, found)
	}
	// Keeping it later, when the positions are gone from memory, must not lose the saved ones.
	later := record("a", false)
	later.Kept, later.Decisions = true, nil
	e2, err := s.Save(later)
	if err != nil || e2.ID != e.ID || !e2.Kept || !e2.HasTrack {
		t.Fatalf("kept: %+v %v", e2, err)
	}
	if r, _ := s.Get(e.ID); len(r.Decisions) != 1 || len(r.Track) == 0 {
		t.Fatalf("positions or decisions lost: %+v", r)
	}
	// An automatic save of the same fight does not take the keep away.
	if e3, _ := s.Save(record("a", true)); !e3.Kept {
		t.Error("keep lost")
	}
	if !s.Delete(e.ID) || s.Delete(e.ID) || keys(s) != "" {
		t.Error("delete")
	}
	left, _ := os.ReadDir(dir)
	if len(left) != 0 {
		t.Errorf("files left: %v", left)
	}
}

func TestLimitsDropTheOldestFirst(t *testing.T) {
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{MaxFiles: 3, MaxAge: 100 * time.Hour})
	save := func(key string, kept bool) {
		c.t = c.t.Add(time.Minute)
		r := record(key, true)
		r.Kept = kept
		if _, err := s.Save(r); err != nil {
			t.Fatal(err)
		}
	}
	save("a", true)
	save("b", false)
	save("c", false)
	save("d", false)
	if got := keys(s); got != "d c a" { // b is the oldest not marked "keep"
		t.Fatalf("count: %q", got)
	}
	// Size: two files fit, a third drops the oldest unkept.
	one := int64(0)
	list, _ := s.List("")
	for _, e := range list {
		if e.Bytes > one {
			one = e.Bytes
		}
	}
	s = open(t, dir, c, Limits{MaxBytes: 2*one + 10, MaxAge: 100 * time.Hour})
	if got := keys(s); got != "d a" {
		t.Fatalf("size: %q", got)
	}
	c.t = c.t.Add(101 * time.Hour)
	save("e", false)
	if got := keys(s); got != "e" {
		t.Fatalf("age (keep does not stop it): %q", got)
	}
}

func TestDamagedAndForeignFiles(t *testing.T) {
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{})
	e, err := s.Save(record("a", true))
	if err != nil {
		t.Fatal(err)
	}
	write := func(name, body string) {
		if err := os.WriteFile(filepath.Join(dir, name), []byte(body), 0600); err != nil {
			t.Fatal(err)
		}
	}
	// Cut off, a newer format, a write that never finished.
	write("00000000000000aa.json", `{"v":1,"key":"x"`)
	write("00000000000000bb.json", `{"v":99,"key":"y"}`)
	write(".tmp-123", "half")
	write("notes.txt", "not ours")
	s = open(t, dir, c, Limits{})
	list, damaged := s.List("")
	if len(list) != 1 || damaged != 2 {
		t.Fatalf("list %+v damaged %d", list, damaged)
	}
	if _, err := os.Stat(filepath.Join(dir, ".tmp-123")); !os.IsNotExist(err) {
		t.Error("a stale temp file stays")
	}
	for _, name := range []string{"00000000000000aa.json", "00000000000000bb.json", "notes.txt"} {
		if _, err := os.Stat(filepath.Join(dir, name)); err != nil {
			t.Errorf("%s was removed", name)
		}
	}
	// A file damaged after the start is reported as absent, not a crash.
	write(e.ID+".json", "{")
	if _, ok := s.Get(e.ID); ok {
		t.Error("a damaged file opened")
	}
}

// A name from a request is only ever looked up, never joined into a path.
func TestRequestNamesAreNotPaths(t *testing.T) {
	root, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	outside := filepath.Join(root, "outside.json")
	if err := os.WriteFile(outside, []byte(`{"v":1,"key":"o"}`), 0600); err != nil {
		t.Fatal(err)
	}
	s := open(t, filepath.Join(root, "replays"), c, Limits{})
	for _, id := range []string{"../outside", "..%2Foutside", outside, "", "."} {
		if _, ok := s.Get(id); ok {
			t.Errorf("Get(%q) opened something", id)
		}
		if s.Delete(id) {
			t.Errorf("Delete(%q) deleted something", id)
		}
	}
	if _, err := os.Stat(outside); err != nil {
		t.Fatal("the outside file is gone")
	}
}

// Two saves in the same second keep save order so a full folder never prunes the newly saved fight ahead of an older one.
func TestSameSecondSavesDropOlderFirst(t *testing.T) {
	// Pick two keys whose hashes sort kNew < kOld so ID order alone would prune kNew.
	kOld, kNew := "same-sec-1", "same-sec-0"
	for i := 2; ID(kNew) >= ID(kOld); i++ {
		kNew = "same-sec-" + strconv.Itoa(i)
	}
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{MaxFiles: 2})
	if _, err := s.Save(record(kOld, true)); err != nil {
		t.Fatalf("first save: %v", err)
	}
	if _, err := s.Save(record(kNew, true)); err != nil {
		t.Fatalf("second save: %v", err)
	}
	if _, err := s.Save(record(kOld, false)); err != nil {
		t.Fatalf("save again: %v", err)
	}
	s = open(t, dir, c, Limits{MaxFiles: 1})
	if got := keys(s); got != kNew {
		t.Fatalf("after reopening with room for one: got %q, want %q", got, kNew)
	}
	if _, err := s.Save(record(kOld, true)); err != nil {
		t.Fatalf("new save after reopening: %v", err)
	}
	if got := keys(s); got != kOld {
		t.Fatalf("after saving a newer fight in the same second: got %q, want %q", got, kOld)
	}
}

func TestLimitsKeepMarkedFights(t *testing.T) {
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{MaxFiles: 2})
	for _, key := range []string{"a", "b"} {
		r := record(key, true)
		r.Kept = true
		if _, err := s.Save(r); err != nil {
			t.Fatal(err)
		}
	}
	s = open(t, dir, c, Limits{MaxFiles: 1})
	for _, keep := range []bool{false, true} {
		r := record("c", true)
		r.Kept = keep
		if _, err := s.Save(r); !errors.Is(err, ErrKeptFull) {
			t.Fatalf("save with kept=%v: %v", keep, err)
		}
	}
	if got := keys(s); got != "b a" {
		t.Fatalf("kept fights: %q", got)
	}
}

func TestLimitsDropNamedPackFightsBeforeBosses(t *testing.T) {
	dir, c := t.TempDir(), &clock{time.Unix(5000, 0)}
	s := open(t, dir, c, Limits{MaxFiles: 2})
	for _, tc := range []struct {
		key  string
		boss uint32
	}{
		{"boss-first", 1}, {"pack-first", 0}, {"pack-second", 0}, {"boss-second", 2},
	} {
		c.t = c.t.Add(time.Second)
		r := record(tc.key, true)
		r.Fight.Boss, r.Fight.BossName = tc.boss, "Fight label"
		if _, err := s.Save(r); err != nil {
			t.Fatal(err)
		}
	}
	r := record("pack-third", true)
	r.Fight.BossName = "Pack label"
	if _, err := s.Save(r); err == nil || errors.Is(err, ErrKeptFull) {
		t.Fatalf("a pack cannot replace a boss: %v", err)
	}
	if got := keys(s); got != "boss-second boss-first" {
		t.Fatalf("boss fights: %q", got)
	}
	r.Kept = true
	if _, err := s.Save(r); err != nil {
		t.Fatal(err)
	}
	if got := keys(s); got != "pack-third boss-second" {
		t.Fatalf("after keeping the pack fight: %q", got)
	}
}
