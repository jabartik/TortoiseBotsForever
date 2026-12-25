package state

import (
	"testing"
	"time"

	"tortoise-observability/internal/model"
)

// A path stays until an update, a new session or expiry. Its age is separate from the reported stall.
func TestBotPaths(t *testing.T) {
	c := newClock()
	s := newTestStore(c)
	pay := func(session uint64, tsMs int64, p ...model.BotPath) *model.BotPathsPayload {
		return &model.BotPathsPayload{V: 12, FMT: 1, Session: session, TSMs: tsMs, Type: "BOT_PATHS", Commander: "c", Paths: p}
	}
	long := make([][3]float64, 50)
	if !s.ApplyBotPaths(pay(5, 1000, model.BotPath{GUID: 1, Requests: 3, Reach: "partial", Points: long},
		model.BotPath{GUID: 2, Reach: "nonsense", StallMS: 4000, Points: [][3]float64{{1, 2, 3}}})) {
		t.Fatal("refused")
	}
	got := s.BotPaths()
	if len(got) != 2 || got[1].Reach != "partial" || len(got[1].Points) != 32 || got[1].Requests != 3 || got[1].StallS != 0 {
		t.Fatalf("paths: %+v", got)
	}
	if got[2].Reach != "" || got[2].StallS != 4 {
		t.Fatalf("an unknown verdict is not shown, a stall counts: %+v", got[2])
	}
	c.Advance(10 * time.Second)
	if got := s.BotPaths(); got[2].StallS != 4 || got[2].AgeS != 10 || got[1].AgeS != 10 {
		t.Fatalf("time since the last report: %+v", got)
	}
	if s.ApplyBotPaths(pay(4, 2000, model.BotPath{GUID: 1})) || s.ApplyBotPaths(&model.BotPathsPayload{FMT: 2, Session: 5}) || s.ApplyBotPaths(nil) {
		t.Fatal("an older session, another format or nothing was accepted")
	}
	s.ApplyBotPaths(pay(5, 2500, model.BotPath{GUID: 2}))
	if got := s.BotPaths(); len(got) != 1 {
		t.Fatalf("an empty record takes the bot's record back: %+v", got)
	}
	s.ApplyBotPaths(pay(5, 2600, model.BotPath{GUID: 2, To: &[3]float64{4, 5, 6}}))
	if got := s.BotPaths(); len(got) != 2 || got[2].To == nil || got[2].To[0] != 4 || len(got[2].Points) != 0 {
		t.Fatalf("a destination alone is a record: %+v", got)
	}
	c.Advance(time.Hour)
	if got := s.BotPaths(); len(got) != 0 {
		t.Fatalf("an hour old: %+v", got)
	}
	s.ApplyBotPaths(pay(5, 3000, model.BotPath{GUID: 1, Points: long}))
	s.ApplyBotPaths(pay(6, 100, model.BotPath{GUID: 7, Reach: "none"}))
	if got := s.BotPaths(); len(got) != 1 {
		t.Fatalf("a new server session starts afresh: %+v", got)
	}
	// A stall without points (after a path was taken back) is kept until an empty record clears it.
	s.ApplyBotPaths(pay(6, 200, model.BotPath{GUID: 8, StallMS: 3500, Requests: 3}))
	if got := s.BotPaths(); got[8].StallS != 3 || got[8].Requests != 3 {
		t.Fatalf("stall without points: %+v", got[8])
	}
	s.ApplyBotPaths(pay(6, 300, model.BotPath{GUID: 8}))
	if got := s.BotPaths(); len(got) != 1 {
		t.Fatalf("clearing the no-points stall: %+v", got)
	}
}
