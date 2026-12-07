package main

import (
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"sync"
	"testing"
	"time"
)

// TestMain lets the test binary act as the daemon for the process-level startup test: the child re-executes itself with
// this variable set and parses only the arguments the test hands it.
func TestMain(m *testing.M) {
	if os.Getenv("TBDASH_TEST_RUN_DAEMON") == "1" {
		main()
		os.Exit(0)
	}
	os.Exit(m.Run())
}

// envWithout returns env without every entry of key.
func envWithout(env []string, key string) []string {
	kept := make([]string, 0, len(env))
	for _, kv := range env {
		if strings.HasPrefix(kv, key+"=") {
			continue
		}
		kept = append(kept, kv)
	}
	return kept
}

// TestStopOnStdinEOFFlagAloneStopsAtStartup runs the daemon with stdin at its end and only the command-line flag (the
// environment variable is removed): a flag read after parsing reaches the reader, so the daemon takes the startup stop and
// exits cleanly. Read before parsing it would ignore the flag, keep serving, and this test would time out.
func TestStopOnStdinEOFFlagAloneStopsAtStartup(t *testing.T) {
	dir := t.TempDir()
	cmd := exec.Command(os.Args[0],
		"-stop-on-stdin-eof",
		"-http-port", "0",
		"-udp-port", "0",
		"-fight-history-dir", filepath.Join(dir, "history"),
		"-activity-state-file", filepath.Join(dir, "activity.json"),
	)
	cmd.Env = append(
		envWithout(envWithout(os.Environ(), "TBDASH_STOP_ON_STDIN_EOF"), "TBDASH_READY_HANDLE"),
		"TBDASH_TEST_RUN_DAEMON=1",
		"ICON_CACHE_DIR="+filepath.Join(dir, "icons"),
	)
	cmd.Stdin = nil // the null device: stdin is at its end before the reader starts
	var out strings.Builder
	cmd.Stdout, cmd.Stderr = &out, &out
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	done := make(chan error, 1)
	go func() { done <- cmd.Wait() }()
	select {
	case err := <-done:
		if err != nil {
			t.Fatalf("daemon exit: %v\n%s", err, out.String())
		}
	case <-time.After(30 * time.Second):
		_ = cmd.Process.Kill()
		<-done
		t.Fatalf("the daemon kept running with -stop-on-stdin-eof and stdin at its end\n%s", out.String())
	}
	if !strings.Contains(out.String(), "Stopping before ingestion") {
		t.Fatalf("the daemon did not take the startup stop:\n%s", out.String())
	}
}

// syncBuffer accepts the child's output from its writing goroutines while the test reads it.
type syncBuffer struct {
	mu sync.Mutex
	b  strings.Builder
}

func (s *syncBuffer) Write(p []byte) (int, error) {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.b.Write(p)
}

func (s *syncBuffer) String() string {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.b.String()
}

// TestStopOnStdinEOFQuietStdinStartsThenStopsAtEnd keeps stdin open and quiet: startup must wait at most its bound for the
// first read and then proceed, and the end of file arriving after startup must still take the normal stop, not the startup
// one.
func TestStopOnStdinEOFQuietStdinStartsThenStopsAtEnd(t *testing.T) {
	dir := t.TempDir()
	stdinRead, stdinWrite, err := os.Pipe()
	if err != nil {
		t.Fatal(err)
	}
	defer stdinRead.Close()
	defer func() { _ = stdinWrite.Close() }()
	cmd := exec.Command(os.Args[0],
		"-stop-on-stdin-eof",
		"-http-port", "0",
		"-udp-port", "0",
		"-fight-history-dir", filepath.Join(dir, "history"),
		"-activity-state-file", filepath.Join(dir, "activity.json"),
	)
	cmd.Env = append(
		envWithout(envWithout(os.Environ(), "TBDASH_STOP_ON_STDIN_EOF"), "TBDASH_READY_HANDLE"),
		"TBDASH_TEST_RUN_DAEMON=1",
		"ICON_CACHE_DIR="+filepath.Join(dir, "icons"),
	)
	cmd.Stdin = stdinRead // open and quiet: the first read only returns when we write or close it
	out := &syncBuffer{}
	cmd.Stdout, cmd.Stderr = out, out
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	done := make(chan error, 1)
	go func() { done <- cmd.Wait() }()
	exited := false
	defer func() {
		if !exited {
			_ = cmd.Process.Kill()
			<-done
		}
	}()

	deadline := time.Now().Add(30 * time.Second)
	for !strings.Contains(out.String(), "Dashboard & API running") {
		if time.Now().After(deadline) {
			t.Fatalf("startup did not proceed with stdin open and quiet:\n%s", out.String())
		}
		select {
		case err := <-done:
			exited = true
			t.Fatalf("the daemon exited before startup although stdin was still open: %v\n%s", err, out.String())
		case <-time.After(20 * time.Millisecond):
		}
	}
	if err := stdinWrite.Close(); err != nil {
		t.Fatal(err)
	}
	select {
	case err := <-done:
		exited = true
		if err != nil {
			t.Fatalf("daemon exit: %v\n%s", err, out.String())
		}
	case <-time.After(30 * time.Second):
		t.Fatalf("the daemon kept running after stdin ended:\n%s", out.String())
	}
	if got := out.String(); !strings.Contains(got, "Stopping on stdin end of file") {
		t.Fatalf("the daemon did not stop on the later end of file:\n%s", got)
	} else if strings.Contains(got, "Stopping before ingestion") {
		t.Fatalf("the daemon took the startup stop although stdin stayed open past startup:\n%s", got)
	}
}
