//go:build unix

package mapart

import (
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"sync"
	"syscall"
	"testing"
	"time"
)

// A FIFO named like a listed picture is refused before the open, so the route answers 404 instead of blocking on
// a read that has no writer.
func TestMapArtImageRefusesFIFO(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("fifo.png", 0, 0, 1, 1), "fifo.png")
	path := filepath.Join(dir, "fifo.png")
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	if err := syscall.Mkfifo(path, 0o600); err != nil {
		t.Skipf("cannot make a FIFO here: %v", err)
	}
	d := newDir(t, dir)
	done := make(chan int, 1)
	go func() {
		rec := httptest.NewRecorder()
		d.HandleImage(rec, httptest.NewRequest(http.MethodGet, ImagePrefix+"0/fifo.png", nil))
		done <- rec.Code
	}()
	select {
	case code := <-done:
		if code != http.StatusNotFound {
			t.Fatalf("FIFO = %d, want 404", code)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("the request hung on a FIFO named like a picture")
	}
}

// A FIFO swapped in after the pre-open Lstat must neither block the request nor be served: the non-blocking open
// returns the pipe and the same-file check against the Lstat refuses it. Without O_NONBLOCK this test hangs until
// its deadline.
func TestMapArtImageRefusesFIFOSwappedAfterCheck(t *testing.T) {
	dir := t.TempDir()
	writeManifest(t, dir, "0.json", oneTile("swap.png", 0, 0, 1, 1), "swap.png")
	var once sync.Once
	testHookBeforeOpen = func(path string) {
		if filepath.Base(path) != "swap.png" {
			return
		}
		once.Do(func() {
			if err := os.Remove(path); err != nil {
				t.Errorf("remove: %v", err)
				return
			}
			if err := syscall.Mkfifo(path, 0o600); err != nil {
				t.Errorf("mkfifo: %v", err)
			}
		})
	}
	t.Cleanup(func() { testHookBeforeOpen = nil })
	d := newDir(t, dir)
	done := make(chan int, 1)
	go func() {
		rec := httptest.NewRecorder()
		d.HandleImage(rec, httptest.NewRequest(http.MethodGet, ImagePrefix+"0/swap.png", nil))
		done <- rec.Code
	}()
	select {
	case code := <-done:
		if code != http.StatusNotFound {
			t.Fatalf("FIFO swapped after the check = %d, want 404", code)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("the request hung on a FIFO swapped in after the regular-file check")
	}
}
