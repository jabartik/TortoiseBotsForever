// Package mapart serves the dashboard's optional world-map folder: one <map id>.json manifest of pre-baked
// pictures per map, the PNGs it names, and the world frame and zone files the World map tab draws.
//
// Ported from TortoiseBots/forever-agent (AGPL-3.0), PR #362 by ydem: internal/dashboard/mapart.go. The routes
// follow this daemon's names (/api/v1/mapart, /api/v1/mapdata/*, /mapart/<map id>/<file>.png).
//
// The folder is optional throughout: without --map-art-dir (or TBDASH_MAP_ART_DIR) every route answers 404 with
// a one-line reason and the page draws nothing. Every name a request can influence is checked before it reaches
// the filesystem: a manifest or picture is a relative path inside the folder, a picture is a .png, the file is
// regular before it is opened (a symbolic link is followed only when it resolves inside the folder), the request
// is GET or HEAD, a served file is capped (1 MiB for a manifest, 8 MiB for a map data file or picture), and a
// served picture must start with the PNG signature.
//
// The folder is operator-owned: keep it and its ancestors writable only by the operator, because a writer who can
// replace folders inside it can race path resolution between the checks below and the open.
package mapart

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"io/fs"
	"math"
	"net/http"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"sync"
)

const (
	// IndexPrefix answers the list of maps the folder has art for.
	IndexPrefix = "/api/v1/mapart"
	// ArtPrefix answers one map's manifest; the id is the rest of the path.
	ArtPrefix = "/api/v1/mapart/"
	// DataPrefix serves the world frame and the zone files.
	DataPrefix = "/api/v1/mapdata/"
	// ImagePrefix serves the pictures the manifests and the world frame name.
	ImagePrefix = "/mapart/"
)

// Dir is a map art folder.
type Dir struct{ root string }

// New opens the folder. An empty path gives a nil Dir (the feature is off); a path that is not a directory is an
// error.
func New(root string) (*Dir, error) {
	if strings.TrimSpace(root) == "" {
		return nil, nil
	}
	abs, err := filepath.Abs(root)
	if err != nil {
		return nil, err
	}
	resolved, err := filepath.EvalSymlinks(abs)
	if err != nil {
		return nil, err
	}
	st, err := os.Stat(resolved)
	if err != nil {
		return nil, err
	}
	if !st.IsDir() {
		return nil, fmt.Errorf("%s is not a directory", abs)
	}
	return &Dir{root: resolved}, nil
}

// Root is the folder.
func (d *Dir) Root() string {
	if d == nil {
		return ""
	}
	return d.root
}

// Register wires the four routes, each behind requireAuth like every other dashboard API and the client pictures.
func Register(mux *http.ServeMux, requireAuth func(http.HandlerFunc) http.HandlerFunc, d *Dir) {
	mux.HandleFunc("GET "+IndexPrefix, requireAuth(d.HandleIndex))
	mux.HandleFunc("GET "+ArtPrefix, requireAuth(d.HandleArt))
	mux.HandleFunc("GET "+DataPrefix, requireAuth(d.HandleData))
	mux.HandleFunc("GET "+ImagePrefix, requireAuth(d.HandleImage))
}

// maxMapArtManifest bounds a manifest: a few KB in practice, and a continent's whole atlas still fits well under
// this.
const maxMapArtManifest = 1 << 20

// maxMapData bounds a map data file: the zone list is about 13 KB and the zone shapes about 216 KB.
const maxMapData = 8 << 20

// pngSignature is the eight bytes every PNG starts with. The page declares image/png, so a file that is not one
// is refused instead of being handed out under that type.
const pngSignature = "\x89PNG\r\n\x1a\n"

// errNotRegular and errTooBig are the read helper's two refusals.
var (
	errNotRegular = errors.New("not a regular file")
	errTooBig     = errors.New("over the cap")
)

// mapArtNoFolder is the one line the page gets when the daemon runs without the folder.
const mapArtNoFolder = "no map art: the dashboard has no --map-art-dir folder"

// safeRel reports whether name is a relative path inside the folder: no absolute path, no backslash, no NUL and
// no empty, "." or ".." segment. The manifest and picture names are checked further below.
func safeRel(name string) bool {
	if name == "" || filepath.IsAbs(name) || strings.ContainsAny(name, "\\\x00") {
		return false
	}
	for _, seg := range strings.Split(name, "/") {
		if seg == "" || seg == "." || seg == ".." {
			return false
		}
	}
	return true
}

// mapArtPath is the shape of a picture: folders of letters, digits, dots, dashes and underscores, ending in a
// .png, each segment starting with a letter or a digit. An absolute path, a backslash, a dot-dot and a dot file
// are refused before any open.
var mapArtPath = regexp.MustCompile(`^(?:[A-Za-z0-9][A-Za-z0-9._-]*/)*[A-Za-z0-9][A-Za-z0-9._-]*\.png$`)

// testHookAfterResolve, set only by tests, runs between the containment check and the pre-open Lstat so a test can
// swap the name for a link out of the folder and prove the post-open checks refuse it.
var testHookAfterResolve func(string)

// testHookBeforeOpen, set only by tests, runs after the pre-open Lstat so a test can replace the checked file with
// a FIFO and prove the open neither follows it nor waits on it.
var testHookBeforeOpen func(string)

// testHookAfterImageStat, set only by tests, runs between a picture's size check and its serve so a test can grow
// the file and prove the response stays within the size the route accepted.
var testHookAfterImageStat func(string)

// openIn opens one file of the folder and returns it with its stat. The name and the file it resolves to must
// both stay inside the folder: a symbolic link is followed only when its target does, like every other served
// folder here. A non-regular file is refused before the open, the open does not follow a final link and does not
// wait on a FIFO, and the opened descriptor must be the regular file the Lstat measured. After the open the name
// is resolved once more and compared with the handle, so a path component swapped for a link between the check
// and the open is refused instead of read.
func (d *Dir) openIn(name string) (*os.File, os.FileInfo, error) {
	if d == nil || d.root == "" {
		return nil, nil, errors.New(mapArtNoFolder)
	}
	if !safeRel(name) {
		return nil, nil, fs.ErrNotExist
	}
	full := filepath.Join(d.root, filepath.FromSlash(name))
	resolved, err := filepath.EvalSymlinks(full)
	if err != nil {
		return nil, nil, err
	}
	if !insideRoot(d.root, resolved) {
		return nil, nil, fs.ErrNotExist
	}
	if testHookAfterResolve != nil {
		testHookAfterResolve(resolved)
	}
	pre, err := os.Lstat(resolved)
	if err != nil {
		return nil, nil, err
	}
	if !pre.Mode().IsRegular() {
		return nil, nil, errNotRegular
	}
	if testHookBeforeOpen != nil {
		testHookBeforeOpen(resolved)
	}
	f, err := openNoFollow(resolved)
	if err != nil {
		return nil, nil, err
	}
	st, err := f.Stat()
	if err != nil {
		f.Close()
		return nil, nil, err
	}
	if !os.SameFile(pre, st) || !st.Mode().IsRegular() {
		f.Close()
		return nil, nil, fs.ErrNotExist
	}
	again, err := filepath.EvalSymlinks(full)
	if err != nil || again != resolved || !insideRoot(d.root, again) {
		f.Close()
		return nil, nil, fs.ErrNotExist
	}
	if cur, err := os.Stat(resolved); err != nil || !os.SameFile(st, cur) {
		f.Close()
		return nil, nil, fs.ErrNotExist
	}
	return f, st, nil
}

// insideRoot reports whether path is the resolved folder or lies under it.
func insideRoot(root, path string) bool {
	rel, err := filepath.Rel(root, path)
	return err == nil && rel != ".." && !strings.HasPrefix(rel, ".."+string(filepath.Separator))
}

// statIn measures one file of the folder without keeping its handle open.
func (d *Dir) statIn(name string) (os.FileInfo, error) {
	f, st, err := d.openIn(name)
	if err != nil {
		return nil, err
	}
	_ = f.Close()
	return st, nil
}

// readIn returns at most max bytes of a file of the folder. The regular-file test and the size cap run on the
// opened handle, and the read is an io.LimitReader at cap+1, so a file that grows or is swapped between a check
// and the read cannot pass either.
func (d *Dir) readIn(name string, max int64) ([]byte, error) {
	f, st, err := d.openIn(name)
	if err != nil {
		return nil, err
	}
	defer f.Close()
	if !st.Mode().IsRegular() {
		return nil, errNotRegular
	}
	if st.Size() > max {
		return nil, errTooBig
	}
	b, err := io.ReadAll(io.LimitReader(f, max+1))
	if err != nil {
		return nil, err
	}
	if int64(len(b)) > max {
		return nil, errTooBig
	}
	return b, nil
}

// MapArtTile is one picture of a layer: the rectangle it covers in the drawing plane (x,y is its top-left corner,
// w,h its size in yards) and the URL it is served at.
type MapArtTile struct {
	URL string  `json:"url"`
	X   float64 `json:"x"`
	Y   float64 `json:"y"`
	W   float64 `json:"w"`
	H   float64 `json:"h"`
}

// MapArtLayer is one layer of a map's art: its pictures in draw order, first furthest back. MaxYPP is the coarsest
// view the layer is drawn at (yards per pixel); 0 draws it at every zoom. Style is "terrain", "atlas" or empty for
// both.
type MapArtLayer struct {
	ID     string       `json:"id"`
	Label  string       `json:"label"`
	Style  string       `json:"style,omitempty"`
	MaxYPP float64      `json:"max_ypp"`
	Tiles  []MapArtTile `json:"tiles"`
}

// MapArt is a map's pre-baked art: the map id, its name and its layers back to front.
type MapArt struct {
	Map    uint32        `json:"map"`
	Name   string        `json:"name"`
	Layers []MapArtLayer `json:"layers"`
}

type mapArtManifest struct {
	Map    *uint32               `json:"map"`
	Name   string                `json:"name"`
	Layers []mapArtManifestLayer `json:"layers"`
}

type mapArtManifestLayer struct {
	ID     string               `json:"id"`
	Label  string               `json:"label"`
	Style  string               `json:"style"`
	MaxYPP float64              `json:"max_ypp"`
	Tiles  []mapArtManifestTile `json:"tiles"`
}

type mapArtManifestTile struct {
	File string  `json:"file"`
	X    float64 `json:"x"`
	Y    float64 `json:"y"`
	W    float64 `json:"w"`
	H    float64 `json:"h"`
}

// LoadMapArt reads <id>.json and checks every tile it names: the manifest must be this map's, hold at least one
// layer and every layer at least one picture, the rectangles finite and positive, and every file a relative .png
// inside the folder (and there, so a manifest that lost its pictures is no art).
func (d *Dir) LoadMapArt(id uint32) (MapArt, error) {
	if d == nil || d.root == "" {
		return MapArt{}, errors.New(mapArtNoFolder)
	}
	base := strconv.FormatUint(uint64(id), 10)
	b, err := d.readIn(base+".json", maxMapArtManifest)
	if err != nil {
		if errors.Is(err, errTooBig) {
			return MapArt{}, fmt.Errorf("map art for map %d is unusable: %s.json is bigger than a manifest", id, base)
		}
		if errors.Is(err, fs.ErrNotExist) {
			return MapArt{}, fmt.Errorf("no map art for map %d: the folder has no %s.json", id, base)
		}
		return MapArt{}, fmt.Errorf("map art for map %d is unusable: %s.json is not a manifest", id, base)
	}
	var man mapArtManifest
	if err := json.Unmarshal(b, &man); err != nil {
		return MapArt{}, fmt.Errorf("map art for map %d is not JSON", id)
	}
	if man.Map == nil {
		return MapArt{}, fmt.Errorf("map art for map %d has no map id: %s.json must say which map it is", id, base)
	}
	if *man.Map != id {
		return MapArt{}, fmt.Errorf("map art for map %d is %s.json of map %d: the file's name and its map must agree", id, base, *man.Map)
	}
	if len(man.Layers) == 0 {
		return MapArt{}, fmt.Errorf("map art for map %d has no layers", id)
	}
	art := MapArt{Map: id, Name: man.Name, Layers: make([]MapArtLayer, 0, len(man.Layers))}
	for _, in := range man.Layers {
		if strings.TrimSpace(in.ID) == "" {
			return MapArt{}, fmt.Errorf("map art for map %d has a layer without an id", id)
		}
		if in.Style != "" && in.Style != "terrain" && in.Style != "atlas" {
			return MapArt{}, fmt.Errorf("map art for map %d: layer %q has style %q, want \"terrain\", \"atlas\" or nothing", id, in.ID, in.Style)
		}
		if math.IsNaN(in.MaxYPP) || math.IsInf(in.MaxYPP, 0) || in.MaxYPP < 0 {
			return MapArt{}, fmt.Errorf("map art for map %d: layer %q has max_ypp %v, want a zoom in yards per pixel or 0 for every zoom", id, in.ID, in.MaxYPP)
		}
		if len(in.Tiles) == 0 {
			return MapArt{}, fmt.Errorf("map art for map %d: layer %q has no tiles", id, in.ID)
		}
		l := MapArtLayer{ID: in.ID, Label: in.Label, Style: in.Style, MaxYPP: in.MaxYPP, Tiles: make([]MapArtTile, 0, len(in.Tiles))}
		for _, t := range in.Tiles {
			if !mapArtPath.MatchString(t.File) {
				return MapArt{}, fmt.Errorf("map art for map %d: layer %q names %q, want a relative .png inside the folder", id, in.ID, t.File)
			}
			if !finiteRect(t.X, t.Y, t.W, t.H) || t.W <= 0 || t.H <= 0 {
				return MapArt{}, fmt.Errorf("map art for map %d: tile %q has rectangle %v,%v %vx%v, want finite numbers and a size above zero", id, t.File, t.X, t.Y, t.W, t.H)
			}
			if st, err := d.statIn(t.File); err != nil || !st.Mode().IsRegular() {
				return MapArt{}, fmt.Errorf("map art for map %d: tile %q is not in the folder", id, t.File)
			}
			l.Tiles = append(l.Tiles, MapArtTile{URL: ImagePrefix + base + "/" + t.File, X: t.X, Y: t.Y, W: t.W, H: t.H})
		}
		art.Layers = append(art.Layers, l)
	}
	return art, nil
}

// finiteRect reports whether all four numbers of a rectangle are finite.
func finiteRect(x, y, w, h float64) bool {
	for _, f := range []float64{x, y, w, h} {
		if math.IsNaN(f) || math.IsInf(f, 0) {
			return false
		}
	}
	return true
}

// HandleArt answers GET /api/v1/mapart/<map id> with the map's layers, or 404 with one line of reason.
func (d *Dir) HandleArt(w http.ResponseWriter, r *http.Request) {
	if !readOnly(w, r) {
		return
	}
	id, err := strconv.ParseUint(strings.TrimPrefix(r.URL.Path, ArtPrefix), 10, 32)
	if err != nil || strings.Contains(strings.TrimPrefix(r.URL.Path, ArtPrefix), "/") {
		mapArtMissing(w, "No map art for this id: the route takes /api/v1/mapart/<map id>")
		return
	}
	art, err := d.LoadMapArt(uint32(id))
	if err != nil {
		mapArtMissing(w, err.Error())
		return
	}
	b, _ := json.Marshal(art)
	writeJSON(w, b)
}

// mapArtWorld is world.json as the image route needs it: the atlas picture and each continent's terrain crop.
type mapArtWorld struct {
	Atlas      string `json:"atlas"`
	Continents []struct {
		Terrain string `json:"terrain"`
	} `json:"continents"`
}

// worldNamesCache holds each folder's world.json picture names, keyed by the file's size and modification time.
type worldNamesCache struct {
	mu    sync.Mutex
	byDir map[string]worldNamesEntry
}

type worldNamesEntry struct {
	key   string
	names map[string]bool
}

var artWorldNames = worldNamesCache{byDir: map[string]worldNamesEntry{}}

// mapArtWorldFiles lists the pictures world.json names: the atlas and every continent's terrain crop. The names
// are held to the picture path shape, so a world.json that names anything else admits nothing.
func (d *Dir) mapArtWorldFiles() map[string]bool {
	if d == nil || d.root == "" {
		return map[string]bool{}
	}
	st, err := d.statIn("world.json")
	if err != nil || !st.Mode().IsRegular() {
		artWorldNames.mu.Lock()
		delete(artWorldNames.byDir, d.root)
		artWorldNames.mu.Unlock()
		return map[string]bool{}
	}
	key := fmt.Sprintf("%d|%d", st.Size(), st.ModTime().UnixNano())
	artWorldNames.mu.Lock()
	if e, ok := artWorldNames.byDir[d.root]; ok && e.key == key {
		names := e.names
		artWorldNames.mu.Unlock()
		return names
	}
	artWorldNames.mu.Unlock()
	b, err := d.readIn("world.json", maxMapData)
	var w mapArtWorld
	if err != nil || json.Unmarshal(b, &w) != nil {
		return map[string]bool{}
	}
	names := map[string]bool{}
	if mapArtPath.MatchString(w.Atlas) {
		names[w.Atlas] = true
	}
	for _, c := range w.Continents {
		if mapArtPath.MatchString(c.Terrain) {
			names[c.Terrain] = true
		}
	}
	artWorldNames.mu.Lock()
	artWorldNames.byDir[d.root] = worldNamesEntry{key: key, names: names}
	artWorldNames.mu.Unlock()
	return names
}

// mapArtListed reports whether the map's art names this file: a picture the map's own <id>.json lists, or one
// world.json names (the world frame asks for each continent's crop under that continent's map id and for the
// atlas under the first one).
func (d *Dir) mapArtListed(id uint32, file string) (bool, error) {
	if d.mapArtWorldFiles()[file] {
		return true, nil
	}
	base := strconv.FormatUint(uint64(id), 10)
	b, err := d.readIn(base+".json", maxMapArtManifest)
	if err != nil {
		if errors.Is(err, fs.ErrNotExist) {
			return false, fmt.Errorf("no map art for map %d: the folder has no %s.json", id, base)
		}
		return false, fmt.Errorf("map art for map %d is unusable: %s.json is not a manifest", id, base)
	}
	var man mapArtManifest
	if err := json.Unmarshal(b, &man); err != nil || man.Map == nil || *man.Map != id {
		return false, fmt.Errorf("map art for map %d is unusable: %s.json is not a manifest", id, base)
	}
	for _, l := range man.Layers {
		for _, t := range l.Tiles {
			if t.File == file {
				return true, nil
			}
		}
	}
	return false, nil
}

// HandleImage serves GET /mapart/<map id>/<file>.png: a .png the map's art names, opened inside the folder.
func (d *Dir) HandleImage(w http.ResponseWriter, r *http.Request) {
	if !readOnly(w, r) {
		return
	}
	if d == nil || d.root == "" {
		mapArtMissing(w, mapArtNoFolder)
		return
	}
	name := strings.TrimPrefix(r.URL.Path, ImagePrefix)
	idText, file, ok := strings.Cut(name, "/")
	id, err := strconv.ParseUint(idText, 10, 32)
	if !ok || err != nil || !mapArtPath.MatchString(file) {
		mapArtMissing(w, "No such map art picture: the route takes /mapart/<map id>/<file>.png")
		return
	}
	listed, err := d.mapArtListed(uint32(id), file)
	if err != nil {
		mapArtMissing(w, err.Error())
		return
	}
	if !listed {
		mapArtMissing(w, "No such map art picture: neither the map's manifest nor world.json lists it")
		return
	}
	f, st, err := d.openIn(file)
	if err != nil || !st.Mode().IsRegular() {
		if f != nil {
			_ = f.Close()
		}
		mapArtMissing(w, "No such map art picture: the folder does not hold it")
		return
	}
	defer f.Close()
	if st.Size() > maxMapData {
		mapArtMissing(w, fmt.Sprintf("No such map art picture: %s is over the %d byte cap", file, maxMapData))
		return
	}
	if testHookAfterImageStat != nil {
		testHookAfterImageStat(file)
	}
	// Read the picture once, bounded to the size that passed the check, and serve that snapshot: checking the
	// signature on one read and then serving a second could hand out bytes that changed in between.
	b, err := io.ReadAll(io.LimitReader(f, st.Size()))
	if err != nil {
		mapArtMissing(w, "No such map art picture: it cannot be read")
		return
	}
	if len(b) < len(pngSignature) || string(b[:len(pngSignature)]) != pngSignature {
		mapArtMissing(w, "No such map art picture: its first bytes are not the PNG signature")
		return
	}
	w.Header().Set("Content-Type", "image/png")
	w.Header().Set("Cache-Control", "no-cache")
	http.ServeContent(w, r, file, st.ModTime(), bytes.NewReader(b))
}

// upperFirst capitalises a lower-case error string for the page's one-line reason.
func upperFirst(r string) string {
	if r == "" {
		return r
	}
	if c := r[0]; c >= 'a' && c <= 'z' {
		return string(c-'a'+'A') + r[1:]
	}
	return r
}

// shortReason keeps a reason to one line of printable text.
func shortReason(s string) string {
	s = strings.TrimSpace(strings.NewReplacer("\r", " ", "\n", " ", "\t", " ").Replace(s))
	if len(s) > 300 {
		s = s[:300]
	}
	return s
}

// mapArtMissing answers 404 with one line of reason, the shape the page's other missing data carries.
func mapArtMissing(w http.ResponseWriter, reason string) {
	b, _ := json.Marshal(struct {
		Reason string `json:"reason"`
	}{upperFirst(shortReason(reason))})
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	w.WriteHeader(http.StatusNotFound)
	_, _ = w.Write(b)
}

// readOnly refuses anything but GET and HEAD, so a route mounted without a method pattern stays read-only.
func readOnly(w http.ResponseWriter, r *http.Request) bool {
	if r.Method == http.MethodGet || r.Method == http.MethodHead {
		return true
	}
	w.Header().Set("Allow", "GET, HEAD")
	http.Error(w, "method not allowed", http.StatusMethodNotAllowed)
	return false
}

// maxMapArtIndex bounds the art index and maxMapArtScan how many candidates it opens.
const (
	maxMapArtIndex = 64
	maxMapArtScan  = 4 * maxMapArtIndex
)

// MapArtIndexEntry is one map of the art index.
type MapArtIndexEntry struct {
	Map  uint32 `json:"map"`
	Name string `json:"name"`
}

// MapArtIndex lists the maps the folder has art for, sorted by map id: plain decimal <id>.json names only, each
// read for its map id and name. A broken manifest is skipped rather than failing the list.
func (d *Dir) MapArtIndex() ([]MapArtIndexEntry, error) {
	if d == nil || d.root == "" {
		return nil, errors.New(mapArtNoFolder)
	}
	ents, err := os.ReadDir(d.root)
	if err != nil {
		return nil, errors.New("no map art: the --map-art-dir folder cannot be read")
	}
	type candidate struct {
		id   uint32
		name string
	}
	cands := make([]candidate, 0, len(ents))
	for _, e := range ents {
		stem, ok := strings.CutSuffix(e.Name(), ".json")
		if !ok || e.IsDir() {
			continue
		}
		id, err := strconv.ParseUint(stem, 10, 32)
		if err != nil || strconv.FormatUint(id, 10) != stem {
			continue
		}
		cands = append(cands, candidate{id: uint32(id), name: e.Name()})
	}
	// The answer is the lowest VALID ids: a broken manifest does not consume a slot, and only the first
	// maxMapArtScan candidates are opened.
	sort.Slice(cands, func(i, j int) bool { return cands[i].id < cands[j].id })
	out := make([]MapArtIndexEntry, 0, maxMapArtIndex)
	for scanned, c := range cands {
		if len(out) == maxMapArtIndex || scanned == maxMapArtScan {
			break
		}
		b, err := d.readIn(c.name, maxMapArtManifest)
		if err != nil {
			continue
		}
		var man mapArtManifest
		if json.Unmarshal(b, &man) != nil || man.Map == nil || *man.Map != c.id {
			continue
		}
		out = append(out, MapArtIndexEntry{Map: c.id, Name: man.Name})
	}
	return out, nil
}

// HandleIndex answers GET /api/v1/mapart with every map the folder has art for.
func (d *Dir) HandleIndex(w http.ResponseWriter, r *http.Request) {
	if !readOnly(w, r) {
		return
	}
	maps, err := d.MapArtIndex()
	if err != nil {
		mapArtMissing(w, err.Error())
		return
	}
	if len(maps) == 0 {
		mapArtMissing(w, "No map art: the --map-art-dir folder has no <map id>.json manifest")
		return
	}
	b, _ := json.Marshal(struct {
		Maps []MapArtIndexEntry `json:"maps"`
	}{maps})
	writeJSON(w, b)
}

// mapDataFits reports whether a map data file of size bytes is small enough to serve.
func mapDataFits(size int64) bool { return size <= maxMapData }

// mapDataFiles is the whitelist of the map data routes: the exact path and the one file it serves.
var mapDataFiles = map[string]string{
	DataPrefix + "zones":       "zones.json",
	DataPrefix + "zone-shapes": "zone_shapes.json",
	DataPrefix + "world":       "world.json",
}

// HandleData answers /api/v1/mapdata/zones, /zone-shapes and /world with the exact bytes of their file.
func (d *Dir) HandleData(w http.ResponseWriter, r *http.Request) {
	if !readOnly(w, r) {
		return
	}
	file, ok := mapDataFiles[r.URL.Path]
	if !ok {
		mapArtMissing(w, "No such map data: the route takes /api/v1/mapdata/zones, /api/v1/mapdata/zone-shapes or /api/v1/mapdata/world")
		return
	}
	if d == nil || d.root == "" {
		mapArtMissing(w, mapArtNoFolder)
		return
	}
	b, err := d.readIn(file, maxMapData)
	if err != nil {
		if errors.Is(err, errTooBig) {
			mapArtMissing(w, fmt.Sprintf("Map data %s is unusable: %s is over the %d byte cap", r.URL.Path, file, maxMapData))
			return
		}
		mapArtMissing(w, "No map data: the --map-art-dir folder has no "+file)
		return
	}
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	_, _ = w.Write(b)
}

// writeJSON answers one JSON document.
func writeJSON(w http.ResponseWriter, b []byte) {
	w.Header().Set("Content-Type", "application/json")
	_, _ = w.Write(b)
}
