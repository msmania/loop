package server

import (
	"crypto/subtle"
	"encoding/json"
	"errors"
	"fmt"
	"net/http"
	"net/url"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"sync"
	"time"

	"github.com/msmania/loop/web"
	"github.com/msmania/loop/world"
)

const maxFields = 20 // each can keep a CPU busy

// Options are the settings all fields share.
type Options struct {
	Dir      string        // holds NAME.yaml and NAME.json, the last snapshot, for each field
	Snapshot time.Duration // between snapshots; if 0, every start is from tick 0
	Seed     uint64        // of each field's first world; each reset adds one
	Origins  []string      // hosts whose pages may connect, besides this server's own
	Editable bool          // whether browsers may add, change and delete fields
	Password string        // needed for that, unless empty
}

// Fields is a set of running fields, and the directory that remembers them.
type Fields struct {
	Options

	mu      sync.RWMutex
	servers []*Server // sorted by name
}

// Open starts every field in the directory. If there are none, it first copies
// the starters into it.
func Open(o Options, starters []world.Config) (*Fields, error) {
	if err := os.MkdirAll(o.Dir, 0o755); err != nil {
		return nil, err
	}
	paths, err := filepath.Glob(filepath.Join(o.Dir, "*.yaml"))
	if err != nil {
		return nil, err
	}
	var configs []world.Config
	for _, path := range paths {
		c, err := world.Load(path)
		if err != nil {
			return nil, err
		}
		if filepath.Base(path) != c.Name+".yaml" {
			return nil, fmt.Errorf("%s: the field in it is named %q; the two must match", path, c.Name)
		}
		configs = append(configs, c)
	}
	f := &Fields{Options: o}
	if len(configs) == 0 {
		for _, c := range starters {
			if err := c.Save(f.path(c.Name)); err != nil {
				return nil, err
			}
		}
		configs = starters
	}
	for _, c := range configs {
		f.insert(c)
	}
	return f, nil
}

// Close stops every field and saves its last snapshot.
func (f *Fields) Close() {
	f.mu.Lock()
	defer f.mu.Unlock()
	for _, s := range f.servers {
		s.stop()
	}
	for _, s := range f.servers {
		<-s.done
	}
}

// Names lists the fields in order.
func (f *Fields) Names() []string {
	f.mu.RLock()
	defer f.mu.RUnlock()
	names := make([]string, len(f.servers))
	for i, s := range f.servers {
		names[i] = s.name
	}
	return names
}

// Handler serves the page, the list of fields, and a stream for each. The first
// field is also at /ws, so that a host alone is enough to find it.
func (f *Fields) Handler() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("GET /ws", f.on((*Server).serveSocket))
	mux.HandleFunc("GET /ws/{name}", f.on((*Server).serveSocket))
	mux.HandleFunc("GET /fields/{name}/export", f.on((*Server).serveExport))
	mux.HandleFunc("GET /fields", func(rw http.ResponseWriter, r *http.Request) {
		rw.Header().Set("Content-Type", "application/json")
		json.NewEncoder(rw).Encode(map[string]any{
			"names": f.Names(), "editable": f.Editable, "password": f.Password != "",
			"settings": world.Settings, "default": world.Default(),
		})
	})
	mux.HandleFunc("POST /fields", f.edit(func(r *http.Request) error {
		c, err := readConfig(r)
		if err != nil {
			return err
		}
		return f.add(c)
	}))
	mux.HandleFunc("PUT /fields/{name}", f.edit(func(r *http.Request) error {
		c, err := readConfig(r)
		if err != nil {
			return err
		}
		if c.Name != r.PathValue("name") {
			return errors.New("a field cannot be renamed; add a new one instead")
		}
		return f.change(c)
	}))
	mux.HandleFunc("DELETE /fields/{name}", f.edit(func(r *http.Request) error {
		return f.remove(r.PathValue("name"))
	}))
	mux.Handle("GET /", http.FileServerFS(web.Files))
	// Without this, any page open in the same browser could edit fields.
	return http.NewCrossOriginProtection().Handler(mux)
}

// on passes a request to the field it names, or to the first one.
func (f *Fields) on(serve func(*Server, http.ResponseWriter, *http.Request)) http.HandlerFunc {
	return func(rw http.ResponseWriter, r *http.Request) {
		name := r.PathValue("name")
		f.mu.RLock()
		i, ok := f.find(name)
		if name == "" {
			ok = len(f.servers) > 0
		}
		var s *Server
		if ok {
			s = f.servers[i]
		}
		f.mu.RUnlock()
		if !ok {
			http.NotFound(rw, r)
			return
		}
		serve(s, rw, r)
	}
}

// edit wraps a change to the fields with the check of who may make it.
func (f *Fields) edit(change func(*http.Request) error) http.HandlerFunc {
	return func(rw http.ResponseWriter, r *http.Request) {
		if !f.Editable {
			http.Error(rw, "fields cannot be edited on this server", http.StatusForbidden)
			return
		}
		// Escaped, because a header cannot hold every character.
		given, _ := url.PathUnescape(strings.TrimPrefix(r.Header.Get("Authorization"), "Bearer "))
		if f.Password != "" && subtle.ConstantTimeCompare([]byte(given), []byte(f.Password)) != 1 {
			http.Error(rw, "wrong password", http.StatusForbidden)
			return
		}
		r.Body = http.MaxBytesReader(rw, r.Body, 1<<16)
		if err := change(r); err != nil {
			http.Error(rw, err.Error(), http.StatusBadRequest)
			return
		}
		rw.WriteHeader(http.StatusNoContent)
	}
}

func readConfig(r *http.Request) (world.Config, error) {
	c := world.Default()
	dec := json.NewDecoder(r.Body)
	dec.DisallowUnknownFields()
	if err := dec.Decode(&c); err != nil {
		return c, err
	}
	return c, c.Validate()
}

func (f *Fields) add(c world.Config) error {
	f.mu.Lock()
	defer f.mu.Unlock()
	if _, ok := f.find(c.Name); ok {
		return fmt.Errorf("there is already a field named %q", c.Name)
	}
	if len(f.servers) >= maxFields {
		return fmt.Errorf("a server has at most %d fields", maxFields)
	}
	// Do not continue a field of this name that was deleted by hand.
	if err := os.Remove(f.snapshotPath(c.Name)); err != nil && !errors.Is(err, os.ErrNotExist) {
		return err
	}
	if err := c.Save(f.path(c.Name)); err != nil {
		return err
	}
	f.insert(c)
	return nil
}

func (f *Fields) change(c world.Config) error {
	f.mu.Lock()
	defer f.mu.Unlock()
	i, ok := f.find(c.Name)
	if !ok {
		return fmt.Errorf("there is no field named %q", c.Name)
	}
	if err := c.Save(f.path(c.Name)); err != nil {
		return err
	}
	f.servers[i].configure(c)
	return nil
}

func (f *Fields) remove(name string) error {
	f.mu.Lock()
	defer f.mu.Unlock()
	i, ok := f.find(name)
	if !ok {
		return fmt.Errorf("there is no field named %q", name)
	}
	if err := os.Remove(f.path(name)); err != nil {
		return err
	}
	s := f.servers[i]
	f.servers = slices.Delete(f.servers, i, i+1)
	s.stop()
	<-s.done // it saves a last snapshot
	if err := os.Remove(f.snapshotPath(name)); err != nil && !errors.Is(err, os.ErrNotExist) {
		return err
	}
	return nil
}

func (f *Fields) path(name string) string { return filepath.Join(f.Dir, name+".yaml") }

func (f *Fields) snapshotPath(name string) string { return filepath.Join(f.Dir, name+".json") }

// find returns where a field is, or where it would go.
func (f *Fields) find(name string) (int, bool) {
	return slices.BinarySearchFunc(f.servers, name, func(s *Server, name string) int { return strings.Compare(s.name, name) })
}

func (f *Fields) insert(c world.Config) {
	i, _ := f.find(c.Name)
	f.servers = slices.Insert(f.servers, i, start(c, f.Options, f.snapshotPath(c.Name)))
}
