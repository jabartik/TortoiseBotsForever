package udp

import (
	"context"
	"errors"
	"testing"
)

// TestStartContextDoesNotOpenIngestionWhenCancelled pins the startup stop: a caller that is already stopping must get the
// cancellation back with no socket left open and no read loop running, so a daemon on its way out accepts no telemetry.
func TestStartContextDoesNotOpenIngestionWhenCancelled(t *testing.T) {
	l, _, _ := newTestListener()
	ctx, cancel := context.WithCancel(context.Background())
	cancel()
	if err := l.StartContext(ctx); !errors.Is(err, context.Canceled) {
		t.Fatalf("StartContext = %v, want context.Canceled", err)
	}
	if l.conn != nil {
		t.Fatal("a cancelled start kept the socket")
	}
}

// TestStartContextRunsNormallyWithoutAStop keeps the ordinary path: a live context opens ingestion like Start does.
func TestStartContextRunsNormallyWithoutAStop(t *testing.T) {
	l, _, _ := newTestListener()
	if err := l.StartContext(context.Background()); err != nil {
		t.Fatalf("StartContext: %v", err)
	}
	t.Cleanup(l.Stop)
	if l.conn == nil {
		t.Fatal("a live context did not open the socket")
	}
}
