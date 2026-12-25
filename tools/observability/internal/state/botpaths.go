package state

import (
	"time"

	"tortoise-observability/internal/model"
)

const (
	pathMaxPoints = 32
	pathMaxBots   = 400
	// A record stands until the bot's next one; one this old is taken for a bot no longer watched.
	pathKeep = 10 * time.Minute
)

type botPath struct {
	p  model.BotPath
	at time.Time
}

// ApplyBotPaths keeps each bot's newest BOT_PATHS record. False for another format or an older server session.
func (s *Store) ApplyBotPaths(p *model.BotPathsPayload) bool {
	if p == nil || p.FMT != 1 {
		return false
	}
	now := s.now()
	st := &s.commanders
	st.mu.Lock()
	defer st.mu.Unlock()
	// The reports own st.session (a restart resets their state there); the records keep their own.
	if p.Session < st.session || p.Session < st.pathSession {
		return false
	}
	if p.Session > st.pathSession {
		st.pathSession, st.paths = p.Session, nil
	}
	if st.paths == nil {
		st.paths = map[uint32]botPath{}
	}
	for _, path := range p.Paths {
		if path.GUID == 0 {
			continue
		}
		if _, ok := st.paths[path.GUID]; !ok && len(st.paths) >= pathMaxBots {
			continue
		}
		if len(path.Points) > pathMaxPoints {
			path.Points = path.Points[:pathMaxPoints]
		}
		switch path.Reach {
		case "reached", "partial", "none":
		default:
			path.Reach = ""
		}
		// No points, no verdict, no destination and no stall: the bot left its run or fight, and the record is taken back.
		if len(path.Points) == 0 && path.Reach == "" && path.To == nil && path.StallMS == 0 {
			delete(st.paths, path.GUID)
			continue
		}
		st.paths[path.GUID] = botPath{p: path, at: now}
	}
	return true
}

// BotPaths is every record that still stands, by bot guid; the slices are shared and not to be changed.
func (s *Store) BotPaths() map[uint32]model.View3DPath {
	now := s.now()
	st := &s.commanders
	st.mu.Lock()
	defer st.mu.Unlock()
	out := map[uint32]model.View3DPath{}
	if st.session > st.pathSession {
		st.paths = nil // of a server that has restarted
	}
	for guid, b := range st.paths {
		age := now.Sub(b.at)
		if age > pathKeep {
			delete(st.paths, guid)
			continue
		}
		v := model.View3DPath{Points: b.p.Points, Reach: b.p.Reach, Requests: b.p.Requests, To: b.p.To}
		if b.p.StallMS > 0 {
			v.StallS = uint32((b.p.StallMS + uint64(age.Milliseconds())) / 1000)
		}
		out[guid] = v
	}
	return out
}
