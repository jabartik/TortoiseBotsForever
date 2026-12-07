// Package worldmapjs runs the World map tab's pure logic (web/static/js/worldmap.js and mapdraw.js) under node.
package worldmapjs

import (
	"os/exec"
	"testing"
)

func runCheck(t *testing.T, check string, args ...string) {
	t.Helper()
	node, err := exec.LookPath("node")
	if err != nil {
		t.Skip("node is not installed")
	}
	out, err := exec.Command(node, append([]string{check}, args...)...).CombinedOutput()
	if err != nil {
		t.Fatalf("%s failed: %v\n%s", check, err, out)
	}
}

// TestMapDraw runs mapdraw_check.js: which art a style and a zoom draw, the frame that holds both continents, where a
// zone's name goes and when it is dropped, and which zone holds a world point.
func TestMapDraw(t *testing.T) {
	runCheck(t, "mapdraw_check.js", "../../web/static/js/mapdraw.js")
}

// TestWorldMap runs worldmap_check.js: the drawing-plane transform, the per-continent roster filtering, the projection
// through a continent's UiMap frame and the grid bounds without world.json.
func TestWorldMap(t *testing.T) {
	runCheck(t, "worldmap_check.js", "../../web/static/js/worldmap.js")
}
