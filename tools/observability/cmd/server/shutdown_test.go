package main

import (
	"context"
	"encoding/json"
	"net"
	"net/http"
	"os"
	"path/filepath"
	"sync"
	"testing"
	"time"

	"tortoise-observability/internal/combat"
	"tortoise-observability/internal/history"
	"tortoise-observability/internal/metrics"
	"tortoise-observability/internal/ringbuf"
	"tortoise-observability/internal/state"
	"tortoise-observability/internal/udp"
)

type quietHub struct{}

func (quietHub) Broadcast(string, interface{}) {}

// One registry for the whole test binary: metrics.New registers on Prometheus's default registry, so a second call panics.
// Created on first use, not at package init: the process-level startup test re-executes this binary as the real daemon,
// whose main registers its own collectors.
var (
	shutdownMetricsOnce sync.Once
	shutdownMetrics     *metrics.Registry
)

func sharedMetrics() *metrics.Registry {
	shutdownMetricsOnce.Do(func() { shutdownMetrics = metrics.New() })
	return shutdownMetrics
}

type daemonFixture struct {
	ln       net.Listener
	server   *http.Server
	listener *udp.Listener
	fights   *history.Store
}

// newDaemonFixture starts HTTP and UDP ingestion and a history writer in dir, the parts shutdown stops.
func newDaemonFixture(t *testing.T, dir string) daemonFixture {
	t.Helper()
	listener := udp.NewListener("127.0.0.1", 0, state.New(state.Config{RosterTTL: 30 * time.Second}, ringbuf.New(16)),
		sharedMetrics(), quietHub{})
	fights, err := history.Open(history.Config{Dir: dir}, nil, nil)
	if err != nil {
		t.Fatal(err)
	}
	listener.SetHistory(fights)
	if err := listener.Start(); err != nil {
		t.Fatal(err)
	}
	ln, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	return daemonFixture{
		ln:       ln,
		server:   &http.Server{Handler: http.NewServeMux()},
		listener: listener,
		fights:   fights,
	}
}

// enqueueFight queues one finished fight and returns its start time.
func (f daemonFixture) enqueueFight(t *testing.T) int64 {
	t.Helper()
	start := time.Now().Unix() - 60
	fight := combat.Fight{ID: "f1", Commander: "Auralyn", Group: 1, Map: 249, Kind: "commander", Start: start, DurMS: 60000, Outcome: "kill"}
	if !f.fights.Enqueue(history.Item{Session: 3, Fight: fight, At: time.Now()}) {
		t.Fatal("Enqueue refused the fight")
	}
	return start
}

// assertFightOnDisk checks that the queued fight was flushed by a clean shutdown.
func assertFightOnDisk(t *testing.T, dir string, start int64) {
	t.Helper()
	day := time.Unix(start, 0).UTC().Format("2006-01-02")
	data, err := os.ReadFile(filepath.Join(dir, history.DirName("Auralyn"), day+".jsonl"))
	if err != nil {
		t.Fatalf("the queued fight was not flushed: %v", err)
	}
	var stored struct {
		Key   string `json:"key"`
		Fight struct {
			ID string `json:"id"`
		} `json:"fight"`
	}
	if err := json.Unmarshal(data, &stored); err != nil {
		t.Fatalf("stored line: %v", err)
	}
	if stored.Key != combat.Key("Auralyn", 3, "f1") || stored.Fight.ID != "f1" {
		t.Fatalf("stored line = %+v", stored)
	}
}

// TestShutdownFlushesQueuedFight runs the daemon's shutdown in process: HTTP and UDP ingestion are up, a fight is still inside
// the writer's six-second wait, and cancelling the context (what SIGTERM does) must leave the fight on disk.
func TestShutdownFlushesQueuedFight(t *testing.T) {
	dir := t.TempDir()
	f := newDaemonFixture(t, dir)
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	done := make(chan error, 1)
	go func() { done <- serve(ctx, f.server, f.ln, f.listener, f.fights) }()

	start := f.enqueueFight(t)
	cancel()
	select {
	case err := <-done:
		if err != nil {
			t.Fatalf("serve: %v", err)
		}
	case <-time.After(10 * time.Second):
		t.Fatal("shutdown did not finish")
	}

	assertFightOnDisk(t, dir, start)
	if f.fights.Enqueue(history.Item{Session: 3, Fight: combat.Fight{ID: "f2"}, At: time.Now()}) {
		t.Error("Enqueue after Close accepted a fight")
	}
}

// TestStdinEndFlushesQueuedFight is the same shutdown through the Windows stop request: the worldserver's auto-start cannot
// send a signal there, so it closes the stdin pipe it gave the child instead. The daemon must treat that end of file as the
// stop and still flush the fight still queued.
func TestStdinEndFlushesQueuedFight(t *testing.T) {
	dir := t.TempDir()
	f := newDaemonFixture(t, dir)
	stdinRead, stdinWrite, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	defer stdinRead.Close()
	ctx, cancel, _ := stopOnStdinEnd(context.Background(), stdinRead)
	defer cancel()
	done := make(chan error, 1)
	go func() { done <- serve(ctx, f.server, f.ln, f.listener, f.fights) }()

	start := f.enqueueFight(t)
	if err := stdinWrite.Close(); err != nil {
		t.Fatal(err)
	}
	select {
	case err := <-done:
		if err != nil {
			t.Fatalf("serve: %v", err)
		}
	case <-time.After(10 * time.Second):
		t.Fatal("shutdown did not finish")
	}

	assertFightOnDisk(t, dir, start)
}

// TestStopOnStdinEndReportsItsFirstRead guards the startup wait: a quiet pipe keeps the signal open (the daemon may then
// only wait its bound), data closes it without stopping, and the end of file still cancels the context.
func TestStopOnStdinEndReportsItsFirstRead(t *testing.T) {
	stdinRead, stdinWrite, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	defer stdinRead.Close()
	defer func() { _ = stdinWrite.Close() }()
	ctx, cancel, firstRead := stopOnStdinEnd(context.Background(), stdinRead)
	defer cancel()

	select {
	case <-firstRead:
		t.Fatal("the first read was reported while stdin was quiet")
	case <-time.After(50 * time.Millisecond):
	}
	if _, err := stdinWrite.Write([]byte("x")); err != nil {
		t.Fatal(err)
	}
	select {
	case <-firstRead:
	case <-time.After(5 * time.Second):
		t.Fatal("data on stdin did not report the first read")
	}
	if ctx.Err() != nil {
		t.Fatalf("data on stdin stopped the daemon: %v", ctx.Err())
	}
	if err := stdinWrite.Close(); err != nil {
		t.Fatal(err)
	}
	select {
	case <-ctx.Done():
	case <-time.After(5 * time.Second):
		t.Fatal("the end of stdin did not stop the daemon")
	}
}
