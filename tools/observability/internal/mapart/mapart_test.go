package mapart

import (
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// pngMagic is the eight-byte signature a served picture must start with; the fake bodies carry it so they pass
// the signature check.
const pngMagic = "\x89PNG\r\n\x1a\n"

// writeFile writes one file of the map art folder, making its sub-folders.
func writeFile(t *testing.T, dir, rel, body string) {
	t.Helper()
	full := filepath.Join(dir, filepath.FromSlash(rel))
	if err := os.MkdirAll(filepath.Dir(full), 0o755); err != nil {
		t.Fatal(err)
	}
	if err := os.WriteFile(full, []byte(body), 0o644); err != nil {
		t.Fatal(err)
	}
}

// writeManifest writes <map id>.json and the tiles it names, each a fake PNG.
func writeManifest(t *testing.T, dir, name, manifest string, tiles ...string) {
	t.Helper()
	for _, f := range tiles {
		writeFile(t, dir, f, pngMagic+"fake")
	}
	writeFile(t, dir, name, manifest)
}

// oneTile is a manifest of map 0 with one layer and one tile.
func oneTile(file string, x, y, w, h float64) string {
	return fmt.Sprintf(`{"map":0,"name":"Eastern Kingdoms","layers":[{"id":"atlas","label":"Atlas","tiles":[{"file":%q,"x":%v,"y":%v,"w":%v,"h":%v}]}]}`,
		file, x, y, w, h)
}

// newDir opens a folder for the tests.
func newDir(t *testing.T, root string) *Dir {
	t.Helper()
	d, err := New(root)
	if err != nil {
		t.Fatal(err)
	}
	return d
}

// newServer wires the four routes with an identity gate and returns the server.
func newServer(t *testing.T, d *Dir) *httptest.Server {
	t.Helper()
	mux := http.NewServeMux()
	Register(mux, func(h http.HandlerFunc) http.HandlerFunc { return h }, d)
	srv := httptest.NewServer(mux)
	t.Cleanup(srv.Close)
	return srv
}

// get fetches one path of a test server and returns its status, content type, cache control and body.
func get(t *testing.T, srv *httptest.Server, path string) (code int, ct, cache, body string) {
	t.Helper()
	resp, err := http.Get(srv.URL + path)
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	b, _ := io.ReadAll(resp.Body)
	return resp.StatusCode, resp.Header.Get("Content-Type"), resp.Header.Get("Cache-Control"), string(b)
}

// The extractor's manifest: two layers, the file's order kept as the draw order, every file checked inside the folder.
func TestMapArtManifest(t *testing.T) {
	dir := t.TempDir()
	const man = `{"map":0,"name":"Eastern Kingdoms","layers":[
		{"id":"atlas","label":"Atlas (drawn map)","max_ypp":12,"tiles":[
			{"file":"atlas/23_8.png","x":-16000,"y":-7466.6,"w":1427.5,"h":1427.5},
			{"file":"atlas/24_8.png","x":-14572.5,"y":-7466.6,"w":1427.5,"h":1427.5}]},
		{"id":"city","label":"Stormwind","max_ypp":2,"tiles":[
			{"file":"city/stormwind.png","x":-9000,"y":-1000,"w":800,"h":600}]}]}`
	writeManifest(t, dir, "0.json", man, "atlas/23_8.png", "atlas/24_8.png", "city/stormwind.png")

	art, err := newDir(t, dir).LoadMapArt(0)
	if err != nil {
		t.Fatal(err)
	}
	if art.Map != 0 || art.Name != "Eastern Kingdoms" || len(art.Layers) != 2 {
		t.Fatalf("art = %+v", art)
	}
	if l := art.Layers[0]; l.ID != "atlas" || l.Label != "Atlas (drawn map)" || l.MaxYPP != 12 || len(l.Tiles) != 2 {
		t.Errorf("atlas = %+v", l)
	}
	if got, want := art.Layers[1].Tiles[0].URL, "/mapart/0/city/stormwind.png"; got != want {
		t.Errorf("url = %s, want %s", got, want)
	}
	if tl := art.Layers[1].Tiles[0]; tl.X != -9000 || tl.Y != -1000 || tl.W != 800 || tl.H != 600 {
		t.Errorf("rectangle = %+v", tl)
	}
	// a map the folder has no manifest for is no art at all
	if _, err := newDir(t, dir).LoadMapArt(1); err == nil || !strings.Contains(err.Error(), "no 1.json") {
		t.Errorf("map 1 = %v, want the missing manifest reason", err)
	}
	// a layer's absent max_ypp draws it at every zoom
	writeFile(t, dir, "always.png", pngMagic+"fake")
	writeManifest(t, dir, "1.json", `{"map":1,"name":"x","layers":[{"id":"a","tiles":[{"file":"always.png","x":0,"y":0,"w":1,"h":1}]}]}`)
	if art, err := newDir(t, dir).LoadMapArt(1); err != nil || art.Layers[0].MaxYPP != 0 {
		t.Errorf("map 1 = %+v, %v, want max_ypp 0", art, err)
	}
}

// A manifest is refused when its map id is not the file's, a layer or tile list is empty, a number is not finite and
// positive, or a file is not a relative .png that resolves inside the folder.
func TestMapArtRefused(t *testing.T) {
	tests := []struct {
		name     string
		manifest string
		tile     string
	}{
		{"map id does not match the file name", strings.Replace(oneTile("a.png", 0, 0, 1, 1), `"map":0`, `"map":1`, 1), "a.png"},
		{"no map id", strings.Replace(oneTile("a.png", 0, 0, 1, 1), `"map":0,`, "", 1), "a.png"},
		{"no layers", `{"map":0,"name":"x","layers":[]}`, ""},
		{"no tiles", `{"map":0,"name":"x","layers":[{"id":"a","tiles":[]}]}`, ""},
		{"a layer without an id", `{"map":0,"name":"x","layers":[{"id":" ","tiles":[{"file":"a.png","x":0,"y":0,"w":1,"h":1}]}]}`, "a.png"},
		{"a negative max_ypp", strings.Replace(oneTile("a.png", 0, 0, 1, 1), `"tiles"`, `"max_ypp":-1,"tiles"`, 1), "a.png"},
		{"a zero width", oneTile("a.png", 0, 0, 0, 1), "a.png"},
		{"a negative height", oneTile("a.png", 0, 0, 1, -1), "a.png"},
		{"an absolute file", oneTile("/a.png", 0, 0, 1, 1), ""},
		{"a dot-dot file", oneTile("../a.png", 0, 0, 1, 1), ""},
		{"a backslash file", oneTile(`atlas\a.png`, 0, 0, 1, 1), ""},
		{"a file that is not a png", oneTile("a.jpg", 0, 0, 1, 1), ""},
		{"a missing tile", oneTile("gone.png", 0, 0, 1, 1), ""},
		{"not JSON", `{broken`, ""},
	}
	for _, tc := range tests {
		t.Run(tc.name, func(t *testing.T) {
			dir := t.TempDir()
			if tc.tile != "" {
				writeFile(t, dir, tc.tile, pngMagic+"fake")
			}
			writeFile(t, dir, "0.json", tc.manifest)
			if art, err := newDir(t, dir).LoadMapArt(0); err == nil {
				t.Fatalf("loaded %+v, want a refusal", art)
			} else if err.Error() == "" {
				t.Error("the refusal has no reason")
			}
		})
	}

	// a manifest too big to be one is not read
	big := t.TempDir()
	writeFile(t, big, "0.json", strings.Repeat(" ", maxMapArtManifest+1)+oneTile("a.png", 0, 0, 1, 1))
	if _, err := newDir(t, big).LoadMapArt(0); err == nil {
		t.Error("an oversized manifest was read")
	}

	// a tile that is a symbolic link out of the folder is refused, one that resolves inside it is served
	outside := t.TempDir()
	writeFile(t, outside, "a.png", pngMagic+"fake")
	link := t.TempDir()
	if err := os.Symlink(filepath.Join(outside, "a.png"), filepath.Join(link, "a.png")); err != nil {
		t.Log("no symbolic links here: the escape by link is not checked")
	} else {
		writeFile(t, link, "0.json", oneTile("a.png", 0, 0, 1, 1))
		if _, err := newDir(t, link).LoadMapArt(0); err == nil {
			t.Error("a symlinked tile out of the folder was loaded")
		}
	}
	inside := t.TempDir()
	writeFile(t, inside, "real.png", pngMagic+"fake")
	if err := os.Symlink("real.png", filepath.Join(inside, "link.png")); err == nil {
		writeFile(t, inside, "0.json", oneTile("link.png", 0, 0, 1, 1))
		if _, err := newDir(t, inside).LoadMapArt(0); err != nil {
			t.Errorf("a symlink inside the folder = %v, want it loaded", err)
		}
	}
}

// The two routes: one map's art as JSON with a URL per tile, the tiles themselves as image/png from inside the
// folder only, and 404 with one line of reason when there is no folder or no manifest.
func TestMapArtRoutes(t *testing.T) {
	dir := t.TempDir()
	const man = `{"map":0,"name":"Eastern Kingdoms","layers":[
		{"id":"atlas","label":"Atlas (drawn map)","max_ypp":12,"tiles":[{"file":"atlas/23_8.png","x":-16000,"y":-7466.6,"w":1427.5,"h":1427.5}]},
		{"id":"city","label":"Stormwind","max_ypp":2,"tiles":[{"file":"city/stormwind.png","x":-9000,"y":-1000,"w":800,"h":600}]}]}`
	writeManifest(t, dir, "0.json", man, "atlas/23_8.png", "city/stormwind.png")
	writeFile(t, dir, "stray.txt", "no")
	writeFile(t, dir, "9/stray.png", pngMagic+"fake") // a picture of a map with no manifest is not art
	srv := newServer(t, newDir(t, dir))

	code, ct, _, body := get(t, srv, "/api/v1/mapart/0")
	if code != 200 || ct != "application/json" {
		t.Fatalf("/api/v1/mapart/0 = %d %s %s", code, ct, body)
	}
	var art struct {
		Map    uint32 `json:"map"`
		Name   string `json:"name"`
		Layers []struct {
			ID     string  `json:"id"`
			Label  string  `json:"label"`
			MaxYPP float64 `json:"max_ypp"`
			Tiles  []struct {
				URL string  `json:"url"`
				X   float64 `json:"x"`
				Y   float64 `json:"y"`
				W   float64 `json:"w"`
				H   float64 `json:"h"`
			} `json:"tiles"`
		} `json:"layers"`
	}
	if err := json.Unmarshal([]byte(body), &art); err != nil {
		t.Fatalf("art = %s: %v", body, err)
	}
	if art.Map != 0 || art.Name != "Eastern Kingdoms" || len(art.Layers) != 2 {
		t.Fatalf("art = %+v", art)
	}
	if l := art.Layers[0]; l.ID != "atlas" || l.MaxYPP != 12 || len(l.Tiles) != 1 || l.Tiles[0].URL != "/mapart/0/atlas/23_8.png" {
		t.Errorf("atlas = %+v", l)
	}
	if tl := art.Layers[1].Tiles[0]; tl.X != -9000 || tl.W != 800 || tl.H != 600 {
		t.Errorf("city tile = %+v", tl)
	}

	// no manifest, a bad id or a longer path: 404, JSON, one line of reason
	for _, path := range []string{"/api/v1/mapart/1", "/api/v1/mapart/abc", "/api/v1/mapart/", "/api/v1/mapart/-1", "/api/v1/mapart/0/x"} {
		code, ct, _, body := get(t, srv, path)
		if code != 404 || ct != "application/json" {
			t.Errorf("%s = %d %s %s, want 404 JSON", path, code, ct, body)
			continue
		}
		var reason struct {
			Reason string `json:"reason"`
		}
		if err := json.Unmarshal([]byte(body), &reason); err != nil || reason.Reason == "" {
			t.Errorf("%s reason = %s", path, body)
		}
	}
	if _, _, _, body := get(t, srv, "/api/v1/mapart/1"); !strings.Contains(body, "no 1.json") {
		t.Errorf("missing manifest reason = %s", body)
	}

	if code, ct, _, body := get(t, srv, "/mapart/0/atlas/23_8.png"); code != 200 || ct != "image/png" || !strings.HasPrefix(body, "\x89PNG") {
		t.Errorf("image = %d %s %q", code, ct, body)
	}
	for _, path := range []string{
		"/mapart/0/0.json", "/mapart/0/stray.txt", "/mapart/0/atlas/23_8.jpg", "/mapart/0/atlas", "/mapart/0/",
		"/mapart/", "/mapart/abc/atlas/23_8.png", "/mapart/0/nope.png", "/mapart/0/../0.json", "/mapart/0/%2e%2e/0.json",
		"/mapart/9/stray.png",
	} {
		if code, _, _, body := get(t, srv, path); code == 200 {
			t.Errorf("%s was served: %s", path, body)
		}
	}

	// a tile that is a symbolic link out of the folder is never served
	outside := t.TempDir()
	writeFile(t, outside, "x.png", pngMagic+"out")
	if err := os.Symlink(filepath.Join(outside, "x.png"), filepath.Join(dir, "x.png")); err != nil {
		t.Log("no symbolic links here")
	} else {
		writeFile(t, dir, "0b.json", oneTile("x.png", 0, 0, 1, 1))
		if code, _, _, body := get(t, srv, "/mapart/0/x.png"); code == 200 {
			t.Errorf("a symlinked tile out of the folder was served: %s", body)
		}
	}

	// the routes are read-only, and HEAD is answered
	resp, err := http.Post(srv.URL+"/api/v1/mapart/0", "text/plain", nil)
	if err != nil {
		t.Fatal(err)
	}
	resp.Body.Close()
	if resp.StatusCode != http.StatusMethodNotAllowed {
		t.Errorf("POST /api/v1/mapart/0 = %d, want 405", resp.StatusCode)
	}
	resp, err = http.Head(srv.URL + "/mapart/0/atlas/23_8.png")
	if err != nil {
		t.Fatal(err)
	}
	resp.Body.Close()
	if resp.StatusCode != 200 {
		t.Errorf("HEAD image = %d, want 200", resp.StatusCode)
	}
}

// A daemon without the folder answers every route with 404 and the --map-art-dir reason.
func TestMapArtNoFolder(t *testing.T) {
	srv := newServer(t, nil)
	for _, path := range []string{
		"/api/v1/mapart", "/api/v1/mapart/0", "/api/v1/mapdata/zones", "/mapart/0/a.png",
	} {
		code, ct, _, body := get(t, srv, path)
		if code != 404 || ct != "application/json" || !strings.Contains(body, "--map-art-dir") {
			t.Errorf("%s without a folder = %d %s %s, want 404 JSON with the --map-art-dir reason", path, code, ct, body)
		}
	}
}

// Every route goes through the session gate the caller passes: without a session nothing is served.
func TestMapArtRequiresAuth(t *testing.T) {
	mux := http.NewServeMux()
	Register(mux, func(http.HandlerFunc) http.HandlerFunc {
		return func(w http.ResponseWriter, r *http.Request) {
			w.Header().Set("Content-Type", "application/json")
			w.WriteHeader(http.StatusUnauthorized)
			_, _ = w.Write([]byte(`{"reason":"login required"}`))
		}
	}, nil)
	srv := httptest.NewServer(mux)
	defer srv.Close()
	for _, path := range []string{
		"/api/v1/mapart", "/api/v1/mapart/0", "/api/v1/mapdata/world", "/mapart/0/a.png",
	} {
		if code, _, _, _ := get(t, srv, path); code != http.StatusUnauthorized {
			t.Errorf("%s = %d, want 401 from the gate", path, code)
		}
	}
}

// A layer's style says what the art is made of: "terrain" and "atlas" are kept, a layer with no style carries none,
// and any other value is refused with the layer named.
func TestMapArtLayerStyle(t *testing.T) {
	dir := t.TempDir()
	const man = `{"map":0,"name":"Eastern Kingdoms","layers":[
		{"id":"terrain","label":"Terrain","style":"terrain","tiles":[{"file":"t/a.png","x":0,"y":0,"w":1,"h":1}]},
		{"id":"atlas","label":"Atlas","style":"atlas","max_ypp":12,"tiles":[{"file":"a/b.png","x":0,"y":0,"w":1,"h":1}]},
		{"id":"city","label":"Stormwind","max_ypp":2,"tiles":[{"file":"c/d.png","x":0,"y":0,"w":1,"h":1}]}]}`
	writeManifest(t, dir, "0.json", man, "t/a.png", "a/b.png", "c/d.png")

	art, err := newDir(t, dir).LoadMapArt(0)
	if err != nil {
		t.Fatal(err)
	}
	if len(art.Layers) != 3 {
		t.Fatalf("layers = %+v", art.Layers)
	}
	if got := art.Layers[0].Style; got != "terrain" {
		t.Errorf("terrain style = %q, want terrain", got)
	}
	if got := art.Layers[1].Style; got != "atlas" {
		t.Errorf("atlas style = %q, want atlas", got)
	}
	if got := art.Layers[2].Style; got != "" {
		t.Errorf("a layer with no style = %q, want it empty", got)
	}

	srv := newServer(t, newDir(t, dir))
	code, ct, _, body := get(t, srv, "/api/v1/mapart/0")
	if code != 200 || ct != "application/json" {
		t.Fatalf("/api/v1/mapart/0 = %d %s %s", code, ct, body)
	}
	var served struct {
		Layers []struct {
			ID    string `json:"id"`
			Style string `json:"style"`
		} `json:"layers"`
	}
	if err := json.Unmarshal([]byte(body), &served); err != nil {
		t.Fatalf("art = %s: %v", body, err)
	}
	if len(served.Layers) != 3 || served.Layers[0].Style != "terrain" || served.Layers[1].Style != "atlas" || served.Layers[2].Style != "" {
		t.Errorf("served layers = %+v", served.Layers)
	}
	if n := strings.Count(body, `"style"`); n != 2 {
		t.Errorf("style appears %d times in %s, want only the two layers that have one", n, body)
	}

	bad := t.TempDir()
	const zone = `{"map":0,"name":"x","layers":[{"id":"floors","style":"zone","tiles":[{"file":"x.png","x":0,"y":0,"w":1,"h":1}]}]}`
	writeManifest(t, bad, "0.json", zone, "x.png")
	if _, err := newDir(t, bad).LoadMapArt(0); err == nil {
		t.Error("a layer of style zone was loaded")
	} else if !strings.Contains(err.Error(), `layer "floors" has style "zone"`) || !strings.Contains(err.Error(), "terrain") {
		t.Errorf("style refusal = %v, want the layer and the wanted values named", err)
	}
}

// The art index lists every <map id>.json the folder holds, by map id, and answers 404 with one line of reason
// when the folder has none.
func TestMapArtIndex(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "1.json", strings.Replace(oneTile("one.png", 0, 0, 1, 1), `"map":0`, `"map":1`, 1), "one.png")
	writeManifest(t, dir, "0.json", oneTile("zero.png", 0, 0, 1, 1), "zero.png")
	writeFile(t, dir, "junk.txt", "no")
	writeFile(t, dir, "notes.json", `{"map":2,"name":"Notes"}`)
	writeFile(t, dir, "01.json", `{"map":3,"name":"Leading zero"}`)

	maps, err := newDir(t, dir).MapArtIndex()
	if err != nil {
		t.Fatal(err)
	}
	if len(maps) != 2 || maps[0].Map != 0 || maps[1].Map != 1 {
		t.Fatalf("index = %+v, want maps 0 and 1", maps)
	}

	srv := newServer(t, newDir(t, dir))
	code, ct, _, body := get(t, srv, "/api/v1/mapart")
	if code != 200 || ct != "application/json" {
		t.Fatalf("/api/v1/mapart = %d %s %s", code, ct, body)
	}
	var got struct {
		Maps []MapArtIndexEntry `json:"maps"`
	}
	if err := json.Unmarshal([]byte(body), &got); err != nil {
		t.Fatalf("index = %s: %v", body, err)
	}
	if len(got.Maps) != 2 || got.Maps[0].Map != 0 || got.Maps[1].Map != 1 {
		t.Fatalf("index = %+v, want maps 0 and 1", got.Maps)
	}
	if i, j := strings.Index(body, `"map":0`), strings.Index(body, `"map":1`); i < 0 || j < 0 || i > j {
		t.Errorf("index body = %s, want map 0 before map 1", body)
	}
	if code, _, _, body := get(t, srv, "/api/v1/mapart/0"); code != 200 || !strings.Contains(body, `"layers"`) {
		t.Errorf("/api/v1/mapart/0 = %d %s, want the art", code, body)
	}

	empty := t.TempDir()
	writeFile(t, empty, "junk.txt", "no")
	code, ct, _, body = get(t, newServer(t, newDir(t, empty)), "/api/v1/mapart")
	if code != 404 || ct != "application/json" || !strings.Contains(body, `"reason"`) || !strings.Contains(body, "manifest") {
		t.Errorf("/api/v1/mapart of an empty folder = %d %s %s, want 404 JSON with a reason", code, ct, body)
	}
}

// The map data routes pass the extractor's bytes through untouched: zones, zone shapes and the world frame, each
// only at its own path, with no-store, and 404 for anything else.
func TestMapArtMapData(t *testing.T) {
	dir := t.TempDir()
	const zones = `{"zones":[{"name":"Elwynn Forest","min":0,"max":100}]}` + "\n"
	const shapes = `{"shapes":[{"id":1,"points":[[0,0],[1,0],[1,1]]}]}`
	const world = `{"world":{"width":1000,"height":500},"origin":{"x":-16000,"y":-7466.6}}`
	writeFile(t, dir, "zones.json", zones)
	writeFile(t, dir, "zone_shapes.json", shapes)
	writeFile(t, dir, "world.json", world)
	writeFile(t, dir, "secret.json", `{"secret":true}`)

	srv := newServer(t, newDir(t, dir))
	for _, tc := range []struct{ path, want string }{
		{"/api/v1/mapdata/zones", zones},
		{"/api/v1/mapdata/zone-shapes", shapes},
		{"/api/v1/mapdata/world", world},
	} {
		code, ct, cache, body := get(t, srv, tc.path)
		if code != 200 || ct != "application/json" || cache != "no-store" {
			t.Errorf("%s = %d %s %q, want 200 application/json no-store", tc.path, code, ct, cache)
		}
		if body != tc.want {
			t.Errorf("%s = %q, want the file's exact bytes %q", tc.path, body, tc.want)
		}
	}
	for _, path := range []string{"/api/v1/mapdata/secret", "/api/v1/mapdata/zones/extra", "/api/v1/mapdata/", "/api/v1/mapdata"} {
		code, ct, _, body := get(t, srv, path)
		if code != 404 || ct != "application/json" || !strings.Contains(body, "\"reason\"") {
			t.Errorf("%s = %d %s %s, want 404 JSON with a reason", path, code, ct, body)
		}
	}
	if code, _, _, body := get(t, srv, "/api/v1/mapdata/../secret"); code != 404 || strings.Contains(body, "true") {
		t.Errorf("/api/v1/mapdata/../secret = %d %s, want 404 and no file", code, body)
	}

	part := t.TempDir()
	writeFile(t, part, "zones.json", zones)
	if code, ct, _, body := get(t, newServer(t, newDir(t, part)), "/api/v1/mapdata/world"); code != 404 || ct != "application/json" || !strings.Contains(body, "world.json") {
		t.Errorf("/api/v1/mapdata/world with no file = %d %s %s, want 404 naming world.json", code, ct, body)
	}
}

// The map data guard refuses a file over the cap, checked directly and through a sparse file.
func TestMapArtMapDataCap(t *testing.T) {
	if maxMapData != 8<<20 {
		t.Errorf("maxMapData = %d, want 8 MiB", maxMapData)
	}
	if mapDataFits(maxMapData + 1) {
		t.Errorf("mapDataFits(%d) = true, want one byte over the cap refused", maxMapData+1)
	}
	if !mapDataFits(maxMapData) {
		t.Errorf("mapDataFits(%d) = false, want the cap itself served", maxMapData)
	}

	dir := t.TempDir()
	writeFile(t, dir, "zones.json", "{}")
	if err := os.Truncate(filepath.Join(dir, "zones.json"), maxMapData+1); err != nil {
		t.Fatal(err)
	}
	code, ct, _, body := get(t, newServer(t, newDir(t, dir)), "/api/v1/mapdata/zones")
	if code != 404 || ct != "application/json" || !strings.Contains(body, "cap") {
		t.Errorf("an oversized zones.json = %d %s %s, want 404 JSON naming the cap", code, ct, body)
	}
}

// The index bounds its scan, not only its answer.
func TestMapArtIndexCap(t *testing.T) {
	dir := t.TempDir()
	for id := range maxMapArtIndex + 6 {
		man := fmt.Sprintf(`{"map":%d,"name":"m%d","layers":[{"id":"a","tiles":[{"file":"a%d.png","x":0,"y":0,"w":1,"h":1}]}]}`, id, id, id)
		writeManifest(t, dir, fmt.Sprintf("%d.json", id), man, fmt.Sprintf("a%d.png", id))
	}
	maps, err := newDir(t, dir).MapArtIndex()
	if err != nil {
		t.Fatal(err)
	}
	if len(maps) != maxMapArtIndex {
		t.Fatalf("index = %d entries, want the %d cap", len(maps), maxMapArtIndex)
	}
	for i, m := range maps {
		if m.Map != uint32(i) {
			t.Fatalf("entry %d = map %d, want the lowest ids in order", i, m.Map)
		}
	}
}

// A .png the map's manifest does not list is not that map's art, even when it sits in the folder.
func TestMapArtImageUnlisted(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("a.png", 0, 0, 1, 1), "a.png")
	writeFile(t, dir, "b.png", pngMagic+"fake")
	srv := newServer(t, newDir(t, dir))
	if code, _, _, body := get(t, srv, "/mapart/0/a.png"); code != 200 {
		t.Fatalf("the listed picture = %d %s, want 200", code, body)
	}
	if code, _, _, body := get(t, srv, "/mapart/0/b.png"); code != 404 {
		t.Fatalf("an unlisted picture = %d %s, want 404", code, body)
	}
}

// A listed picture over the map data cap is refused with the cap named, like the JSON files.
func TestMapArtImageCap(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("big.png", 0, 0, 1, 1), "big.png")
	if err := os.Truncate(filepath.Join(dir, "big.png"), maxMapData+1); err != nil {
		t.Fatal(err)
	}
	code, ct, _, body := get(t, newServer(t, newDir(t, dir)), "/mapart/0/big.png")
	if code != 404 || ct != "application/json" || !strings.Contains(body, "cap") {
		t.Errorf("an oversized picture = %d %s %s, want 404 JSON naming the cap", code, ct, body)
	}
}

// A picture that grows after its size is checked is still served no further than the size the route accepted, for
// GET, HEAD and a range alike, so an in-place re-export cannot stream past the cap.
func TestMapArtImageGrowthBounded(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("grow.png", 0, 0, 1, 1), "grow.png")
	body := pngMagic + "small"
	path := filepath.Join(dir, "grow.png")
	writeFile(t, dir, "grow.png", body)
	shrink := func() {
		if err := os.Truncate(path, int64(len(body))); err != nil {
			t.Fatalf("shrink: %v", err)
		}
	}
	testHookAfterImageStat = func(string) {
		if err := os.Truncate(path, maxMapData+1); err != nil {
			t.Errorf("grow: %v", err)
		}
	}
	t.Cleanup(func() { testHookAfterImageStat = nil })
	srv := newServer(t, newDir(t, dir))

	for _, tc := range []struct {
		name   string
		method string
		rangeH string
		want   int
	}{
		{"GET", http.MethodGet, "", http.StatusOK},
		{"HEAD", http.MethodHead, "", http.StatusOK},
		{"range", http.MethodGet, "bytes=0-3", http.StatusPartialContent},
	} {
		shrink()
		req, err := http.NewRequest(tc.method, srv.URL+"/mapart/0/grow.png", nil)
		if err != nil {
			t.Fatal(err)
		}
		if tc.rangeH != "" {
			req.Header.Set("Range", tc.rangeH)
		}
		resp, err := http.DefaultClient.Do(req)
		if err != nil {
			t.Fatal(err)
		}
		got, _ := io.ReadAll(resp.Body)
		resp.Body.Close()
		if resp.StatusCode != tc.want {
			t.Errorf("%s on a grown picture = %d, want %d", tc.name, resp.StatusCode, tc.want)
			continue
		}
		switch tc.name {
		case "GET":
			if len(got) != len(body) {
				t.Errorf("GET served %d bytes after the file grew, want the %d accepted", len(got), len(body))
			}
		case "HEAD":
			if len(got) != 0 {
				t.Errorf("HEAD returned %d body bytes, want none", len(got))
			}
		case "range":
			if len(got) != 4 {
				t.Errorf("range served %d bytes after the file grew, want 4", len(got))
			}
		}
	}
}

// A listed .png that does not start with the eight-byte PNG signature is refused instead of being served as
// image/png.
func TestMapArtImageSignature(t *testing.T) {
	dir := t.TempDir()
	const man = `{"map":0,"name":"x","layers":[{"id":"a","tiles":[
		{"file":"gif.png","x":0,"y":0,"w":1,"h":1},
		{"file":"short.png","x":1,"y":0,"w":1,"h":1},
		{"file":"good.png","x":2,"y":0,"w":1,"h":1}]}]}`
	writeManifest(t, dir, "0.json", man, "gif.png", "short.png", "good.png")
	writeFile(t, dir, "gif.png", "GIF89a")
	writeFile(t, dir, "short.png", "PN")
	srv := newServer(t, newDir(t, dir))
	for _, name := range []string{"gif.png", "short.png"} {
		code, ct, _, body := get(t, srv, "/mapart/0/"+name)
		if code != 404 || ct != "application/json" || !strings.Contains(body, "PNG") {
			t.Errorf("%s = %d %s %s, want 404 JSON naming the PNG signature", name, code, ct, body)
		}
	}
	if code, ct, _, body := get(t, srv, "/mapart/0/good.png"); code != 200 || ct != "image/png" || !strings.HasPrefix(body, pngMagic) {
		t.Errorf("a real PNG signature = %d %s %q, want 200 image/png", code, ct, body)
	}
}

// world.json's pictures are served under the map id the page asks them with, even though only world.json names
// them; a name of another shape admits nothing, and a rewritten file is seen on the next request.
func TestMapArtWorldPictures(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("a.png", 0, 0, 1, 1), "a.png")
	writeManifest(t, dir, "1.json", strings.Replace(oneTile("b.png", 0, 0, 1, 1), `"map":0`, `"map":1`, 1), "b.png")
	const world = `{"w":1002,"h":668,"atlas":"world_atlas.png","continents":[
		{"map":0,"name":"Eastern Kingdoms","terrain":"world_crop_0.png"},
		{"map":1,"name":"Kalimdor","terrain":"world_crop_1.png"}]}`
	writeFile(t, dir, "world.json", world)
	writeFile(t, dir, "world_atlas.png", pngMagic+"atlas")
	writeFile(t, dir, "world_crop_0.png", pngMagic+"crop")
	writeFile(t, dir, "world_crop_1.png", pngMagic+"crop")
	writeFile(t, dir, "stray.png", pngMagic+"stray")
	srv := newServer(t, newDir(t, dir))

	for _, path := range []string{
		"/mapart/0/world_crop_0.png", "/mapart/1/world_crop_1.png", "/mapart/0/world_atlas.png",
	} {
		if code, ct, _, body := get(t, srv, path); code != 200 || ct != "image/png" {
			t.Errorf("%s = %d %s %q, want 200 image/png", path, code, ct, body)
		}
	}
	if code, _, _, body := get(t, srv, "/mapart/0/stray.png"); code != 404 {
		t.Errorf("a picture in neither file = %d %s, want 404", code, body)
	}

	// The names are cached by world.json's size and time: a rewrite is seen on the next request, and a name the
	// new file dropped stops being admitted.
	writeFile(t, dir, "world.json", `{"atlas":"atlas_two.png","continents":[{"map":0,"terrain":"crop_two.png"}]}`)
	for _, name := range []string{"atlas_two.png", "crop_two.png"} {
		writeFile(t, dir, name, pngMagic+"again")
	}
	for _, path := range []string{"/mapart/0/atlas_two.png", "/mapart/0/crop_two.png"} {
		if code, ct, _, body := get(t, srv, path); code != 200 || ct != "image/png" {
			t.Errorf("after the rewrite %s = %d %s %q, want 200 image/png", path, code, ct, body)
		}
	}
	if code, _, _, body := get(t, srv, "/mapart/0/world_crop_0.png"); code == 200 {
		t.Errorf("a name the rewritten world.json dropped was still served: %s", body)
	}

	// A world.json that names a path outside the folder shape, or a file that is not a .png, admits nothing.
	writeFile(t, dir, "world.json", `{"atlas":"../secret.png","continents":[{"map":0,"terrain":"world_crop_0.jpg"}]}`)
	writeFile(t, dir, "secret.png", pngMagic+"secret")
	for _, path := range []string{"/mapart/0/secret.png", "/mapart/0/world_crop_0.jpg"} {
		if code, _, _, body := get(t, srv, path); code == 200 {
			t.Errorf("%s was served through a refused world.json name: %s", path, body)
		}
	}
}

// Every image URL the page builds is served: each layer tile under its map, and the world frame's pictures in both
// styles (each continent's terrain crop under its map id, the atlas under the first one).
func TestMapArtPageImageURLs(t *testing.T) {
	dir := t.TempDir()
	const man0 = `{"map":0,"name":"Eastern Kingdoms","layers":[
		{"id":"terrain","style":"terrain","max_ypp":0,"tiles":[{"file":"terrain_0.png","x":-16000,"y":-7466.6,"w":35199.9,"h":26399.9}]},
		{"id":"atlas","style":"atlas","max_ypp":12,"tiles":[{"file":"atlas/0_0.png","x":-16000,"y":-7466.6,"w":1427.5,"h":1427.5}]},
		{"id":"city","style":"atlas","max_ypp":5,"tiles":[{"file":"city/1.png","x":-9000,"y":-1000,"w":800,"h":600}]}]}`
	const man1 = `{"map":1,"name":"Kalimdor","layers":[
		{"id":"terrain","style":"terrain","max_ypp":0,"tiles":[{"file":"terrain_1.png","x":-12800,"y":-9600,"w":12266.7,"h":6933.3}]},
		{"id":"atlas","style":"atlas","max_ypp":12,"tiles":[{"file":"atlas/1_0.png","x":-12800,"y":-9600,"w":1427.5,"h":1427.5}]}]}`
	writeManifest(t, dir, "0.json", man0, "terrain_0.png", "atlas/0_0.png", "city/1.png")
	writeManifest(t, dir, "1.json", man1, "terrain_1.png", "atlas/1_0.png")
	const world = `{"w":1002,"h":668,"atlas":"world_atlas.png","continents":[
		{"map":0,"name":"Eastern Kingdoms","terrain":"world_crop_0.png"},
		{"map":1,"name":"Kalimdor","terrain":"world_crop_1.png"}]}`
	writeFile(t, dir, "world.json", world)
	for _, name := range []string{"world_atlas.png", "world_crop_0.png", "world_crop_1.png"} {
		writeFile(t, dir, name, pngMagic+"world")
	}
	srv := newServer(t, newDir(t, dir))

	var urls []string
	for _, id := range []string{"0", "1"} {
		code, _, _, body := get(t, srv, "/api/v1/mapart/"+id)
		if code != 200 {
			t.Fatalf("/api/v1/mapart/%s = %d %s", id, code, body)
		}
		var art struct {
			Layers []struct {
				Tiles []struct {
					URL string `json:"url"`
				} `json:"tiles"`
			} `json:"layers"`
		}
		if err := json.Unmarshal([]byte(body), &art); err != nil {
			t.Fatalf("art %s = %s: %v", id, body, err)
		}
		for _, l := range art.Layers {
			for _, tl := range l.Tiles {
				urls = append(urls, tl.URL)
			}
		}
	}
	var w struct {
		Atlas      string `json:"atlas"`
		Continents []struct {
			Map     uint32 `json:"map"`
			Terrain string `json:"terrain"`
		} `json:"continents"`
	}
	code, _, _, body := get(t, srv, "/api/v1/mapdata/world")
	if code != 200 {
		t.Fatalf("/api/v1/mapdata/world = %d %s", code, body)
	}
	if err := json.Unmarshal([]byte(body), &w); err != nil {
		t.Fatalf("world = %s: %v", body, err)
	}
	for _, c := range w.Continents {
		urls = append(urls, fmt.Sprintf("/mapart/%d/%s", c.Map, c.Terrain))
	}
	if len(w.Continents) > 0 {
		urls = append(urls, fmt.Sprintf("/mapart/%d/%s", w.Continents[0].Map, w.Atlas))
	}
	if len(urls) < 4 {
		t.Fatalf("only %d image URLs built: %v", len(urls), urls)
	}
	for _, path := range urls {
		if code, ct, _, body := get(t, srv, path); code != 200 || ct != "image/png" {
			t.Errorf("the page asks %s = %d %s %q, want 200 image/png", path, code, ct, body)
		}
	}
}

// A broken low-id manifest does not consume an index slot.
func TestMapArtIndexSkipsBroken(t *testing.T) {
	dir := t.TempDir()
	writeFile(t, dir, "0.json", "{broken")
	writeFile(t, dir, "1.json", `{"map":2,"name":"names another map"}`)
	writeFile(t, dir, "2.json", strings.Repeat(" ", maxMapArtManifest+1)+oneTile("a.png", 0, 0, 1, 1))
	writeManifest(t, dir, "3.json", strings.Replace(oneTile("c.png", 0, 0, 1, 1), `"map":0`, `"map":3`, 1), "c.png")
	writeManifest(t, dir, "4.json", strings.Replace(oneTile("d.png", 0, 0, 1, 1), `"map":0`, `"map":4`, 1), "d.png")

	maps, err := newDir(t, dir).MapArtIndex()
	if err != nil {
		t.Fatal(err)
	}
	if len(maps) != 2 || maps[0].Map != 3 || maps[1].Map != 4 {
		t.Fatalf("index = %+v, want maps 3 and 4", maps)
	}
}

// A manifest that is a symbolic link out of the folder is refused.
func TestMapArtSymlinkedManifest(t *testing.T) {
	outside := t.TempDir()
	writeManifest(t, outside, "0.json", oneTile("a.png", 0, 0, 1, 1), "a.png")
	dir := t.TempDir()
	if err := os.Symlink(filepath.Join(outside, "0.json"), filepath.Join(dir, "0.json")); err != nil {
		t.Skip("no symbolic links here: the symlinked manifest is not checked")
	}
	if _, err := newDir(t, dir).LoadMapArt(0); err == nil {
		t.Fatal("a manifest symlinked out of the folder was loaded")
	}
}

// The handlers refuse a non-GET request even when mounted without a method pattern.
func TestMapArtReadOnlyHandlers(t *testing.T) {
	d := newDir(t, t.TempDir())
	for name, h := range map[string]http.HandlerFunc{
		"index": d.HandleIndex,
		"art":   d.HandleArt,
		"data":  d.HandleData,
		"image": d.HandleImage,
	} {
		rec := httptest.NewRecorder()
		h(rec, httptest.NewRequest(http.MethodPost, "/x", nil))
		if rec.Code != http.StatusMethodNotAllowed {
			t.Errorf("%s POST = %d, want 405", name, rec.Code)
		}
		if got := rec.Header().Get("Allow"); got != "GET, HEAD" {
			t.Errorf("%s Allow = %q", name, got)
		}
	}
}

// fdCount is the test's view of the process's open descriptors; absent /proc it skips.
func fdCount(t *testing.T) int {
	t.Helper()
	ents, err := os.ReadDir("/proc/self/fd")
	if err != nil {
		t.Skip("no /proc/self/fd here")
	}
	return len(ents)
}

// Repeated manifest, world and image requests close every handle they open: the daemon must not run out of
// descriptors after a few hundred map loads.
func TestMapArtNoDescriptorLeak(t *testing.T) {
	dir := t.TempDir()
	const man = `{"map":0,"name":"Eastern Kingdoms","layers":[
		{"id":"a","tiles":[{"file":"a.png","x":0,"y":0,"w":1,"h":1}]},
		{"id":"b","tiles":[{"file":"b.png","x":1,"y":0,"w":1,"h":1}]}]}`
	writeManifest(t, dir, "0.json", man, "a.png", "b.png")
	writeFile(t, dir, "world.json", `{"atlas":"world_atlas.png","continents":[{"map":0,"terrain":"crop_0.png"}]}`)
	writeFile(t, dir, "world_atlas.png", pngMagic+"atlas")
	writeFile(t, dir, "crop_0.png", pngMagic+"crop")
	srv := newServer(t, newDir(t, dir))

	http.DefaultClient.CloseIdleConnections()
	before := fdCount(t)
	for range 60 {
		for _, path := range []string{
			"/api/v1/mapart/0",
			"/api/v1/mapart",
			"/api/v1/mapdata/world",
			"/mapart/0/a.png",
			"/mapart/0/world_atlas.png",
			"/mapart/0/crop_0.png",
			"/mapart/0/missing.png",
		} {
			get(t, srv, path)
		}
	}
	http.DefaultClient.CloseIdleConnections()
	if after := fdCount(t); after > before+8 {
		t.Fatalf("descriptors %d -> %d after 420 requests, want them closed", before, after)
	}
}

// A name swapped for a link out of the folder between the containment check and the open is refused by the
// post-open check, so a concurrent asset update cannot hand out a file from outside.
func TestMapArtSwappedOut(t *testing.T) {
	outside := t.TempDir()
	writeFile(t, outside, "secret.png", pngMagic+"secret")
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("a.png", 0, 0, 1, 1), "a.png")

	testHookAfterResolve = func(resolved string) {
		testHookAfterResolve = nil
		_ = os.Remove(resolved)
		_ = os.Symlink(filepath.Join(outside, "secret.png"), resolved)
	}
	t.Cleanup(func() { testHookAfterResolve = nil })
	d := newDir(t, dir)
	if _, err := d.statIn("a.png"); err == nil {
		t.Fatal("a name swapped for a link out of the folder was opened")
	}
	if _, err := d.LoadMapArt(0); err == nil {
		t.Fatal("a manifest with a swapped tile was loaded")
	}
}
