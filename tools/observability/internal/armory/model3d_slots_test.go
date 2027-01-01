package armory

import (
	"encoding/json"
	"reflect"
	"strings"
	"testing"
)

func TestModelItemFor(t *testing.T) {
	cases := []struct {
		name    string
		slot    uint8
		invType uint32
		display uint32
		want    modelItem
		ok      bool
	}{
		{"a two-hander in the main hand takes the main-hand visual", slotMainHand, 17, 100, modelItem{slotMainHand, 21, 100}, true},
		{"a shield keeps its own type for the forearm attachment", slotOffHand, 14, 200, modelItem{slotOffHand, 14, 200}, true},
		{"a one-hander in the off hand is an off-hand weapon", slotOffHand, 13, 300, modelItem{slotOffHand, 22, 300}, true},
		{"a bow keeps its ranged type (the viewer's left hand)", slotRanged, 15, 400, modelItem{slotRanged, 15, 400}, true},
		{"a gun keeps its ranged-right type (the right hand)", slotRanged, 26, 500, modelItem{slotRanged, 26, 500}, true},
		{"a relic has no visual slot in the viewer", slotRanged, 28, 501, modelItem{}, false},
		{"a ranged slot with missing catalog metadata can be reported", slotRanged, 0, 0, modelItem{slotRanged, 0, 0}, true},
		{"a robe replaces the chest visual", 4, 20, 600, modelItem{4, 20, 600}, true},
		{"a head piece maps through the slot table", 0, 1, 700, modelItem{0, 1, 700}, true},
		{"a neck item has no visual slot", 1, 2, 800, modelItem{}, false},
	}
	for _, c := range cases {
		got, ok := modelItemFor(c.slot, c.invType, c.display)
		if ok != c.ok || got != c.want {
			t.Errorf("%s: got %+v, %v; want %+v, %v", c.name, got, ok, c.want, c.ok)
		}
	}
}

func TestPreviewItems(t *testing.T) {
	warrior := []modelItem{
		{slotMainHand, 21, 100},
		{slotOffHand, 14, 200},
		{slotRanged, 26, 300},
	}
	cases := []struct {
		name  string
		class uint8
		items []modelItem
		want  [][2]uint32
	}{
		{"a warrior keeps the sword and shield, the gun replaces the sword", 1, warrior,
			[][2]uint32{{21, 100}, {14, 200}}},
		{"a hunter with a bow keeps its armor and uses the bow instead of both melee weapons", 3, []modelItem{
			{0, 1, 50}, {4, 5, 60}, {slotMainHand, 21, 100}, {slotOffHand, 22, 200}, {slotRanged, 15, 300},
		}, [][2]uint32{{1, 50}, {5, 60}, {15, 300}}},
		{"a hunter without a ranged weapon keeps both melee hands", 3, []modelItem{
			{slotMainHand, 21, 100}, {slotOffHand, 22, 200},
		}, [][2]uint32{{21, 100}, {22, 200}}},
		{"another class drops the ranged slot", 5, []modelItem{
			{slotMainHand, 21, 100}, {slotRanged, 15, 300},
		}, [][2]uint32{{21, 100}}},
	}
	for _, c := range cases {
		got, missing := previewItems(c.class, c.items)
		if !reflect.DeepEqual(got, c.want) || len(missing) != 0 {
			t.Errorf("%s: got %v, want %v", c.name, got, c.want)
		}
	}
}

func TestMissingPreviewEquipment(t *testing.T) {
	items := []modelItem{{0, 1, 0}, {slotMainHand, 21, 0}, {slotRanged, 15, 300}}
	_, missing := previewItems(3, items)
	if !reflect.DeepEqual(missing, []uint32{0}) {
		t.Fatalf("only the helmet is missing while the bow hides the main hand: %v", missing)
	}
	items[1].display, items[2].display = 200, 0
	got, missing := previewItems(3, items)
	if !reflect.DeepEqual(got, [][2]uint32{{21, 200}}) || !reflect.DeepEqual(missing, []uint32{0, uint32(slotRanged)}) {
		t.Fatalf("a missing bow falls back to the melee weapon and reports both missing appearances: %v, %v", got, missing)
	}
	_, missing = previewItems(1, items)
	if !reflect.DeepEqual(missing, []uint32{0}) {
		t.Fatalf("a non-hunter preview omits the ranged weapon without a warning: %v", missing)
	}
}

func TestMissingPreviewEquipmentJSON(t *testing.T) {
	data, err := json.Marshal(ModelAppearance{MissingSlots: []uint32{0, 4}})
	if err != nil || !strings.Contains(string(data), `"missingEquipmentSlots":[0,4]`) {
		t.Fatalf("the dashboard needs a JSON array of slot IDs: %s (%v)", data, err)
	}
}
