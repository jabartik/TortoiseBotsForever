package state

import (
	"sort"
	"strings"
	"unsafe"

	"tortoise-observability/internal/model"
)

// TrackDecision is what one bound bot's report said it was doing, kept only when it differs from the report before: the
// engine's newest action and its verdict, the target, and why it holds back (dead, crowd control, drinking or eating, the
// code of a refused cast). The changes ride the fight track's frames, so they share its 30 minutes and its memory budget.
type TrackDecision struct {
	T      int64  `json:"t"` // unix seconds of the report that first said it
	GUID   uint32 `json:"g"`
	Name   string `json:"n"`
	Action string `json:"a,omitempty"`
	Result string `json:"r,omitempty"` // O ok, F failed, I impossible, U useless, P prereq, V vetoed, - none
	Target string `json:"tg,omitempty"`
	Why    string `json:"why,omitempty"`
}

var ccWords = map[rune]string{'s': "stunned", 'c': "confused", 'f': "fleeing", 'r': "rooted"}

func decisionOf(b model.CommanderBot) TrackDecision {
	var why []string
	if !b.Alive {
		why = append(why, "dead")
	} else {
		for _, c := range b.CC {
			if w := ccWords[c]; w != "" {
				why = append(why, w)
			}
		}
		if strings.ContainsRune(b.Rest, 'd') {
			why = append(why, "drinking")
		}
		if strings.ContainsRune(b.Rest, 'e') {
			why = append(why, "eating")
		}
		if b.Why != "" {
			why = append(why, b.Why)
		}
	}
	return TrackDecision{GUID: b.GUID, Name: b.Name, Action: b.Action, Result: b.Result, Target: b.TargetName,
		Why: strings.Join(why, ", ")}
}

// saysSomething: a report without action, target or reason (an older module) starts no record.
func (d TrackDecision) saysSomething() bool {
	return d.Action != "" || d.Target != "" || d.Why != ""
}

// noteDecision adds the bot's decision to the frame when it changed.
func (t *commanderTrack) noteDecision(f *TrackFrame, ts int64, bot model.CommanderBot) {
	d := decisionOf(bot)
	prev, seen := t.last[d.GUID]
	if (seen && prev == d) || (!seen && !d.saysSomething()) {
		return
	}
	if t.last == nil {
		t.last = map[uint32]TrackDecision{}
	}
	t.last[d.GUID] = d
	d.T = ts
	f.Dec = append(f.Dec, d)
}

func decisionBytes(d TrackDecision) int64 {
	return int64(unsafe.Sizeof(d)) + int64(len(d.Name)+len(d.Action)+len(d.Result)+len(d.Target)+len(d.Why))
}

// Decisions is a commander's decision changes over [from, to], led by what each bot was doing when the window opens.
func (s *Store) Decisions(commander string, from, to int64) []TrackDecision {
	st := &s.commanders
	st.mu.Lock()
	defer st.mu.Unlock()
	t := st.tracks[commander]
	if t == nil || from > to {
		return nil
	}
	standing := make(map[uint32]TrackDecision, len(t.base))
	for guid, d := range t.base {
		if d.T <= from {
			standing[guid] = d
		}
	}
	inWindow := map[uint32]bool{}
	var inside []TrackDecision
	for _, f := range t.frames {
		if f.T > to {
			break
		}
		if f.T >= from {
			for _, b := range f.Bots {
				inWindow[b.GUID] = true
			}
		}
		for _, d := range f.Dec {
			if f.T < from {
				standing[d.GUID] = d
			} else {
				inside = append(inside, d)
			}
		}
	}
	if len(inWindow) == 0 {
		return nil
	}
	out := make([]TrackDecision, 0, len(standing)+len(inside))
	for guid, d := range standing {
		if inWindow[guid] && d.saysSomething() {
			out = append(out, d)
		}
	}
	sort.Slice(out, func(i, j int) bool { return out[i].GUID < out[j].GUID })
	// A change made inside the window whose frame has been dropped still holds from its own time on. It is older than
	// every retained frame, so it goes before the changes read from them.
	var dropped []TrackDecision
	for guid, d := range t.base {
		if d.T > from && d.T <= to && inWindow[guid] {
			dropped = append(dropped, d)
		}
	}
	sort.Slice(dropped, func(i, j int) bool {
		if dropped[i].T != dropped[j].T {
			return dropped[i].T < dropped[j].T
		}
		return dropped[i].GUID < dropped[j].GUID
	})
	return append(append(out, dropped...), inside...)
}
