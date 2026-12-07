package main

import (
	"context"
	"net"
	"testing"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/history"
)

// TestStopDuringStartupFlushesQueuedHistory is the Windows launcher's stop request arriving while the daemon is still
// initialising: UDP ingestion has not started, so no new fight can be accepted, but what the history writer already holds
// must be written before the process leaves and the web port must be released.
func TestStopDuringStartupFlushesQueuedHistory(t *testing.T) {
	dir := t.TempDir()
	fights, err := history.Open(history.Config{Dir: dir}, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	start := time.Now().Unix() - 60
	fight := combat.Fight{ID: "f1", Commander: "Auralyn", Group: 1, Map: 249, Kind: "commander", Start: start, DurMS: 60000, Outcome: "kill"}
	if !fights.Enqueue(history.Item{Session: 3, Fight: fight, At: time.Now()}) {
		t.Fatal("Enqueue refused the fight")
	}
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	port := ln.Addr().String()
	ctx, cancel := context.WithCancel(context.Background())
	cancel()

	if !stopDuringStartup(ctx, ln, fights) {
		t.Fatal("a stop that arrived during startup was not reported")
	}
	assertFightOnDisk(t, dir, start)
	if conn, err := net.Dial("tcp", port); err == nil {
		_ = conn.Close()
		t.Fatal("the web port was still listening after the startup stop")
	}
	if fights.Enqueue(history.Item{Session: 3, Fight: combat.Fight{ID: "f2"}, At: time.Now()}) {
		t.Error("Enqueue after the startup stop accepted a fight")
	}
}

// TestStartupStopOnlyOnAStop guards the other side: a daemon nobody asked to stop keeps its port and its history writer.
func TestStartupStopOnlyOnAStop(t *testing.T) {
	fights, err := history.Open(history.Config{Dir: t.TempDir()}, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	defer fights.Close(context.Background())
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()

	if stopDuringStartup(context.Background(), ln, fights) {
		t.Fatal("a running context was reported as a startup stop")
	}
	conn, err := net.Dial("tcp", ln.Addr().String())
	if err != nil {
		t.Fatalf("the web port was closed without a stop: %v", err)
	}
	_ = conn.Close()
}
