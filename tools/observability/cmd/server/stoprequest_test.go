//go:build !windows

package main

import (
	"io"
	"os"
	"strconv"
	"syscall"
	"testing"
)

// TestAcknowledgeStopHandleWritesOneByte covers the Windows start-up handshake from the side a Linux test can run: the
// launcher passes a pipe handle in TBDASH_READY_HANDLE, and the daemon must put exactly one byte on it before any work.
func TestAcknowledgeStopHandleWritesOneByte(t *testing.T) {
	r, w, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	defer r.Close()
	dup, err := syscall.Dup(int(w.Fd()))
	if err != nil {
		_ = w.Close()
		t.Fatal(err)
	}
	acknowledgeStopHandle(strconv.Itoa(dup), true)
	_ = w.Close()
	data, err := io.ReadAll(r)
	if err != nil {
		t.Fatal(err)
	}
	if string(data) != "\x01" {
		t.Fatalf("handshake wrote %q, want exactly one byte", data)
	}
}

// TestAcknowledgeStopHandleStaysOff guards the production path outside Windows: a TBDASH_READY_HANDLE inherited from the
// server's own shell must never make the daemon write to some other handle.
func TestAcknowledgeStopHandleStaysOff(t *testing.T) {
	for _, tc := range []struct {
		name    string
		raw     string
		enabled bool
	}{
		{"disabled", "1", false},
		{"empty", "", true},
		{"zero", "0", true},
	} {
		t.Run(tc.name, func(t *testing.T) {
			r, w, err := os.Pipe()
			if err != nil {
				t.Fatal(err)
			}
			defer r.Close()
			acknowledgeStopHandle(tc.raw, tc.enabled)
			_ = w.Close()
			data, err := io.ReadAll(r)
			if err != nil {
				t.Fatal(err)
			}
			if len(data) != 0 {
				t.Fatalf("wrote %q, want nothing", data)
			}
		})
	}
}
