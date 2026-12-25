// Package replays keeps finished fights on disk so their replay survives a restart of the daemon: the fight itself, its
// meters, the kept positions as GET /api/v1/commanders/track answers them, and the bots' decision changes. One JSON file
// per fight, named by a hash of the fight's key; the store holds only each file's summary in memory.
package replays

import (
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"log"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strings"
	"sync"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/state"
)

// Version is the file format written. A file of a newer format is skipped, not deleted.
const Version = 1

// The default limits; the oldest file goes first when one is passed.
const (
	DefaultMaxFiles = 50
	DefaultMaxBytes = 200 << 20
	DefaultMaxAge   = 14 * 24 * time.Hour
)

// Limits bounds the folder; a zero field takes its default.
type Limits struct {
	MaxFiles int
	MaxBytes int64
	MaxAge   time.Duration
}

// Record is one file.
type Record struct {
	V         int                   `json:"v"`
	SavedAt   int64                 `json:"saved_at"` // unix seconds of the first save
	Kept      bool                  `json:"kept"`     // marked "keep this": dropped for count or size only after the unmarked ones
	Commander string                `json:"commander"`
	Key       string                `json:"key"` // the fight's key in the debugger
	Fight     combat.Fight          `json:"fight"`
	Meters    json.RawMessage       `json:"meters,omitempty"`
	Track     json.RawMessage       `json:"track,omitempty"`
	Decisions []state.TrackDecision `json:"decisions,omitempty"`
}

// Entry is a file's line in the list.
type Entry struct {
	ID        string `json:"id"`
	Key       string `json:"key"`
	Commander string `json:"commander"`
	Boss      string `json:"boss,omitempty"`
	Start     int64  `json:"start"`
	DurMS     uint32 `json:"dur_ms"`
	Outcome   string `json:"outcome,omitempty"`
	SavedAt   int64  `json:"saved_at"`
	Kept      bool   `json:"kept"`
	Bytes     int64  `json:"bytes"`
	HasTrack  bool   `json:"track"`
	order     uint64
}

// Store is the folder and its index.
type Store struct {
	dir       string
	lim       Limits
	now       func() time.Time
	mu        sync.Mutex
	entries   map[string]Entry // by id; the only way a request reaches a file
	damaged   int
	nextOrder uint64
}

var fileName = regexp.MustCompile(`^([0-9a-f]{16})\.json$`)

// Open reads the folder's summaries, removes unfinished temp files and applies the limits.
func Open(dir string, lim Limits, now func() time.Time) (*Store, error) {
	if dir == "" {
		return nil, errors.New("no replay directory")
	}
	if lim.MaxFiles <= 0 {
		lim.MaxFiles = DefaultMaxFiles
	}
	if lim.MaxBytes <= 0 {
		lim.MaxBytes = DefaultMaxBytes
	}
	if lim.MaxAge <= 0 {
		lim.MaxAge = DefaultMaxAge
	}
	if now == nil {
		now = time.Now
	}
	if err := os.MkdirAll(dir, 0700); err != nil {
		return nil, err
	}
	s := &Store{dir: dir, lim: lim, now: now, entries: map[string]Entry{}}
	names, err := os.ReadDir(dir)
	if err != nil {
		return nil, err
	}
	for _, n := range names {
		if strings.HasPrefix(n.Name(), ".tmp-") {
			_ = os.Remove(filepath.Join(dir, n.Name()))
			continue
		}
		m := fileName.FindStringSubmatch(n.Name())
		if m == nil || !n.Type().IsRegular() {
			continue
		}
		rec, size, err := readRecord(filepath.Join(dir, n.Name()))
		if err != nil {
			s.damaged++
			log.Printf("[Replays] %s skipped: %v", n.Name(), err)
			continue
		}
		s.entries[m[1]] = entryOf(m[1], rec, size)
	}
	s.prune()
	return s, nil
}

func readRecord(path string) (Record, int64, error) {
	raw, err := os.ReadFile(path)
	if err != nil {
		return Record{}, 0, err
	}
	var r Record
	if err := json.Unmarshal(raw, &r); err != nil {
		return Record{}, 0, errors.New("damaged: " + err.Error())
	}
	if r.V < 1 || r.V > Version || r.Key == "" {
		return Record{}, 0, errors.New("not a replay file this version reads")
	}
	return r, int64(len(raw)), nil
}

func entryOf(id string, r Record, size int64) Entry {
	return Entry{ID: id, Key: r.Key, Commander: r.Commander, Boss: r.Fight.BossName, Start: r.Fight.Start, DurMS: r.Fight.DurMS,
		Outcome: r.Fight.Outcome, SavedAt: r.SavedAt, Kept: r.Kept, Bytes: size, HasTrack: len(r.Track) > 0}
}

// ID is the file id of a fight key.
func ID(key string) string {
	sum := sha256.Sum256([]byte(key))
	return hex.EncodeToString(sum[:8])
}

func (s *Store) path(id string) string { return filepath.Join(s.dir, id+".json") }

// Save writes a fight, to a temp file first and then renamed over the final name. A fight saved before keeps its first
// save time and its keep mark, and what the new record lacks (positions that left memory) stays from the old file.
func (s *Store) Save(r Record) (Entry, error) {
	if r.Key == "" {
		return Entry{}, errors.New("a replay needs a fight key")
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	id := ID(r.Key)
	r.V, r.SavedAt = Version, s.now().Unix()
	var oldOrder uint64
	if prev, ok := s.entries[id]; ok {
		oldOrder = prev.order
		if old, _, err := readRecord(s.path(id)); err == nil && old.Key == r.Key {
			r.SavedAt, r.Kept = old.SavedAt, r.Kept || old.Kept
			if len(r.Track) == 0 {
				r.Track = old.Track
			}
			if len(r.Decisions) == 0 {
				r.Decisions = old.Decisions
			}
			if len(r.Meters) == 0 {
				r.Meters = old.Meters
			}
		}
	}
	raw, err := json.Marshal(r)
	if err != nil {
		return Entry{}, err
	}
	if int64(len(raw)) > s.lim.MaxBytes {
		return Entry{}, errors.New("the fight is larger than the replay folder's size limit")
	}
	if err := writeAtomic(s.dir, s.path(id), raw); err != nil {
		return Entry{}, err
	}
	e := entryOf(id, r, int64(len(raw)))
	if oldOrder != 0 {
		e.order = oldOrder
	} else {
		s.nextOrder++
		e.order = s.nextOrder
	}
	s.entries[id] = e
	s.prune()
	if _, ok := s.entries[id]; !ok {
		return Entry{}, errors.New("the replay folder is full of kept fights")
	}
	return e, nil
}

func writeAtomic(dir, path string, raw []byte) error {
	f, err := os.CreateTemp(dir, ".tmp-*")
	if err != nil {
		return err
	}
	_, err = f.Write(raw)
	if err == nil {
		err = f.Sync()
	}
	if cerr := f.Close(); err == nil {
		err = cerr
	}
	if err == nil {
		err = os.Rename(f.Name(), path)
	}
	if err != nil {
		_ = os.Remove(f.Name())
	}
	return err
}

// newestFirst orders entries for the list; pruning reads it from the end.
func (s *Store) newestFirst() []Entry {
	out := make([]Entry, 0, len(s.entries))
	for _, e := range s.entries {
		out = append(out, e)
	}
	sort.Slice(out, func(i, j int) bool {
		if out[i].SavedAt != out[j].SavedAt {
			return out[i].SavedAt > out[j].SavedAt
		}
		if out[i].order != out[j].order {
			return out[i].order > out[j].order
		}
		return out[i].ID > out[j].ID
	})
	return out
}

// prune drops what is over the age limit, then the oldest unmarked files, then the oldest kept ones, until count and size
// fit. Called with the lock held.
func (s *Store) prune() {
	cutoff := s.now().Add(-s.lim.MaxAge).Unix()
	count, total := 0, int64(0)
	for _, e := range s.newestFirst() {
		if e.SavedAt < cutoff {
			s.removeLocked(e.ID)
			continue
		}
		count++
		total += e.Bytes
	}
	for _, kept := range []bool{false, true} {
		list := s.newestFirst()
		for i := len(list) - 1; i >= 0 && (count > s.lim.MaxFiles || total > s.lim.MaxBytes); i-- {
			if list[i].Kept == kept && s.removeLocked(list[i].ID) {
				count--
				total -= list[i].Bytes
			}
		}
	}
}

func (s *Store) removeLocked(id string) bool {
	if _, ok := s.entries[id]; !ok {
		return false
	}
	if err := os.Remove(s.path(id)); err != nil && !errors.Is(err, os.ErrNotExist) {
		log.Printf("[Replays] %s not removed: %v", id, err)
		return false
	}
	delete(s.entries, id)
	return true
}

// List is the saved fights, newest first ("" lists every commander), and how many files the start skipped as damaged.
func (s *Store) List(commander string) ([]Entry, int) {
	s.mu.Lock()
	defer s.mu.Unlock()
	out := []Entry{}
	for _, e := range s.newestFirst() {
		if commander == "" || e.Commander == commander {
			out = append(out, e)
		}
	}
	return out, s.damaged
}

// Find is the entry of a fight key.
func (s *Store) Find(key string) (Entry, bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	e, ok := s.entries[ID(key)]
	return e, ok && e.Key == key
}

// Get reads a saved fight by id; false when there is none or its file no longer reads.
func (s *Store) Get(id string) (Record, bool) {
	s.mu.Lock()
	defer s.mu.Unlock()
	if _, ok := s.entries[id]; !ok {
		return Record{}, false
	}
	r, _, err := readRecord(s.path(id))
	if err != nil {
		log.Printf("[Replays] %s: %v", id, err)
		return Record{}, false
	}
	return r, true
}

// Has says whether a fight of this id is listed.
func (s *Store) Has(id string) bool {
	s.mu.Lock()
	defer s.mu.Unlock()
	_, ok := s.entries[id]
	return ok
}

// Delete removes a saved fight by id.
func (s *Store) Delete(id string) bool {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.removeLocked(id)
}
