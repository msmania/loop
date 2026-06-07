package runtime

import (
	"encoding/json"

	"alife-engine/wire"
)

// parseCommand decodes a command payload. Malformed JSON or an empty verb is
// rejected so a bad message can never disturb the loop.
func parseCommand(raw []byte) (wire.Command, bool) {
	var c wire.Command
	if err := json.Unmarshal(raw, &c); err != nil {
		return c, false
	}
	if c.Cmd == "" {
		return c, false
	}
	return c, true
}
