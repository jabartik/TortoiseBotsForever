package state

import (
	"testing"

	"tortoise-observability/internal/model"
)

// The track records a bot's decision when it changes, with the fight it belongs to, and nothing for an unchanged report.
func TestTrackDecisionsOnlyOnChange(t *testing.T) {
	s := newTestStore(newClock())
	tank := func(edit func(*model.CommanderBot)) model.CommanderBot {
		b := trackBot(1, 1, 2, 10, 10)
		b.Name = "Tank"
		b.Action, b.Result, b.TargetName = "taunt", "O", "Murk Worm"
		if edit != nil {
			edit(&b)
		}
		return b
	}
	old := trackBot(2, 3, 4, 10, 10) // an older module: no action, no verdict
	steps := []struct {
		ts   int64
		edit func(*model.CommanderBot)
	}{
		{100, nil},
		{102, nil},
		{104, func(b *model.CommanderBot) { b.Action, b.Result, b.Why = "sunder armor", "F", "oom" }},
		{106, func(b *model.CommanderBot) { b.CC, b.Rest = "s", "" }},
		{108, func(b *model.CommanderBot) { b.Alive = false }},
	}
	for _, st := range steps {
		if !s.ApplyCommanders(trackPayload(1, st.ts, trackBinding("c", []model.CommanderBot{tank(st.edit), old}, nil))) {
			t.Fatalf("payload ts %d refused", st.ts)
		}
	}
	got := s.Decisions("c", 100, 200)
	want := []TrackDecision{
		{T: 100, GUID: 1, Name: "Tank", Action: "taunt", Result: "O", Target: "Murk Worm"},
		{T: 104, GUID: 1, Name: "Tank", Action: "sunder armor", Result: "F", Target: "Murk Worm", Why: "oom"},
		{T: 106, GUID: 1, Name: "Tank", Action: "taunt", Result: "O", Target: "Murk Worm", Why: "stunned"},
		{T: 108, GUID: 1, Name: "Tank", Action: "taunt", Result: "O", Target: "Murk Worm", Why: "dead"},
	}
	if len(got) != len(want) {
		t.Fatalf("decisions = %+v", got)
	}
	for i := range want {
		if got[i] != want[i] {
			t.Errorf("decision %d = %+v, want %+v", i, got[i], want[i])
		}
	}
	// A window that opens later starts with what stood then.
	later := s.Decisions("c", 107, 200)
	if len(later) != 2 || later[0] != want[2] || later[1] != want[3] {
		t.Fatalf("window from 107: %+v", later)
	}
	if len(s.Decisions("nobody", 0, 200)) != 0 {
		t.Error("an unknown commander has no decisions")
	}
}

func TestDecisionsKeepStandingBeforeWindowAfterTrim(t *testing.T) {
	s := newTestStore(newClock())
	b := trackBot(1, 1, 2, 10, 10)
	b.Name = "Tank"
	b.Action, b.Result, b.TargetName = "defensive stance", "O", "Boss"
	if !s.ApplyCommanders(trackPayload(1, 100, trackBinding("c", []model.CommanderBot{b}, nil))) {
		t.Fatal("initial payload refused")
	}
	// Push TrackMaxFrames newer frames with no decision changes so frame 100 is evicted off the front.
	for i := 1; i <= TrackMaxFrames; i++ {
		ts := int64(100 + i*2)
		if !s.ApplyCommanders(trackPayload(1, ts, trackBinding("c", []model.CommanderBot{b}, nil))) {
			t.Fatalf("payload %d refused", ts)
		}
	}
	got := s.Decisions("c", 1000, 1500)
	if len(got) != 1 || got[0].Action != "defensive stance" || got[0].T != 100 {
		t.Fatalf("decision evicted with old frame: %+v", got)
	}
}
