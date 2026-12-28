package server

import (
	"context"
	"encoding/json"
	"net/http"
	"net/http/httptest"
	"slices"
	"strings"
	"testing"
	"time"

	"github.com/coder/websocket"
	"github.com/coder/websocket/wsjson"

	"github.com/msmania/loop/world"
)

func TestEditingFields(t *testing.T) {
	o := Options{Dir: t.TempDir(), Seed: 1, Editable: true, Password: "pass wörd"}
	open := func(o Options) (*Fields, *httptest.Server) {
		starter := world.Default()
		f, err := Open(o, []world.Config{starter})
		if err != nil {
			t.Fatal(err)
		}
		s := httptest.NewServer(f.Handler())
		t.Cleanup(s.Close)
		return f, s
	}
	f, s := open(o)
	try := func(want int, method, path, password, body string, header ...string) {
		t.Helper()
		r, _ := http.NewRequest(method, s.URL+path, strings.NewReader(body))
		r.Header.Set("Authorization", "Bearer "+password)
		if len(header) > 0 {
			r.Header.Set(header[0], header[1])
		}
		res, err := http.DefaultClient.Do(r)
		if err != nil {
			t.Fatal(err)
		}
		res.Body.Close()
		if res.StatusCode != want {
			t.Errorf("%s %s %s: status %d, want %d", method, path, body, res.StatusCode, want)
		}
	}
	const good = "pass%20w%C3%B6rd"

	// Refused, and nothing changes.
	try(403, "POST", "/fields", "", `{"name":"new"}`)
	try(403, "PUT", "/fields/default", "wrong", `{"name":"default"}`)
	try(403, "DELETE", "/fields/default", "wrong", "")
	try(403, "DELETE", "/fields/default", good, "", "Sec-Fetch-Site", "cross-site")
	try(400, "POST", "/fields", good, `{"name":"default"}`)
	try(400, "POST", "/fields", good, `{"name":"../new"}`)
	try(400, "POST", "/fields", good, `{"name":"new","width":1e9}`)
	try(400, "PUT", "/fields/default", good, `{"name":"other"}`)
	try(400, "DELETE", "/fields/..%2Fdefault", good, "")
	if got := f.Names(); !slices.Equal(got, []string{"default"}) {
		t.Fatalf("fields are %v", got)
	}

	// A change reaches a browser that is watching; deleting disconnects it.
	try(204, "POST", "/fields", good, `{"name":"new","width":300}`)
	ctx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	conn, _, err := websocket.Dial(ctx, s.URL+"/ws/new", nil)
	if err != nil {
		t.Fatal(err)
	}
	defer conn.CloseNow()
	conn.SetReadLimit(1 << 20)
	waitForWidth := func(want float64) {
		t.Helper()
		for {
			var msg struct {
				Type  string
				Field json.RawMessage
			}
			if err := wsjson.Read(ctx, conn, &msg); err != nil {
				t.Fatal(err)
			}
			var c world.Config
			if msg.Type == "hello" && json.Unmarshal(msg.Field, &c) == nil && c.Width == want {
				return
			}
		}
	}
	waitForWidth(300)
	try(204, "PUT", "/fields/new", good, `{"name":"new","width":400}`)
	waitForWidth(400)
	try(204, "DELETE", "/fields/default", good, "")

	// A restart finds the same fields, and does not bring the starter back.
	again, _ := open(o)
	if got := again.Names(); !slices.Equal(got, []string{"new"}) || again.servers[0].config.Width != 400 {
		t.Errorf("after a restart the fields are %v", got)
	}

	try(204, "DELETE", "/fields/new", good, "")
	for err == nil {
		_, _, err = conn.Read(ctx)
	}
	if ctx.Err() != nil {
		t.Error("still connected to a deleted field")
	}

	o.Editable, o.Password = false, ""
	_, s = open(o)
	try(403, "DELETE", "/fields/default", "", "")
}

func TestRestartContinuesTheWorld(t *testing.T) {
	o := Options{Dir: t.TempDir(), Seed: 1, Snapshot: time.Hour, Editable: true}
	open := func() (*Fields, *Server) {
		f, err := Open(o, []world.Config{world.Default()})
		if err != nil {
			t.Fatal(err)
		}
		return f, f.servers[0]
	}
	f, s := open()
	s.call(t.Context(), func() {
		s.apply(command{Cmd: "pause"}, nil)
		for range 50 {
			s.world.Step()
		}
	})
	f.Close()
	want := s.world.Tick

	f, s = open()
	if s.world.Tick != want || !s.paused {
		t.Errorf("continues at tick %d, paused %v; want tick %d, paused", s.world.Tick, s.paused, want)
	}
	// A deleted field must not come back to life in a new one of the same name.
	if err := f.remove("default"); err != nil {
		t.Fatal(err)
	}
	if err := f.add(world.Default()); err != nil {
		t.Fatal(err)
	}
	f.Close()
	if s = f.servers[0]; s.world.Tick >= want {
		t.Errorf("a new field starts at tick %d", s.world.Tick)
	}
}
