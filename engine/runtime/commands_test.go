package runtime

import (
	"testing"

	"alife-engine/wire"
)

func TestParseCommandValid(t *testing.T) {
	c, ok := parseCommand([]byte(`{"type":"command","cmd":"set_speed","tick_rate":12}`))
	if !ok {
		t.Fatal("expected valid command")
	}
	if c.Cmd != wire.CmdSetSpeed || c.TickRate != 12 {
		t.Fatalf("bad parse: %+v", c)
	}
}

func TestParseCommandRejectsJunk(t *testing.T) {
	if _, ok := parseCommand([]byte("not json")); ok {
		t.Fatal("malformed json should be rejected")
	}
	if _, ok := parseCommand([]byte(`{"type":"command"}`)); ok {
		t.Fatal("empty verb should be rejected")
	}
}
