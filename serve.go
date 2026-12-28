package main

import (
	"cmp"
	"context"
	"errors"
	"flag"
	"fmt"
	"net"
	"net/http"
	"os"
	"os/signal"
	"slices"
	"strings"
	"syscall"
	"time"

	"github.com/msmania/loop/server"
	"github.com/msmania/loop/world"
)

// serve runs fields until interrupted. They share an address, nothing else.
func serve(args []string) error {
	fs := flag.NewFlagSet("serve", flag.ExitOnError)
	addr := fs.String("addr", "localhost:8080", "address to listen on")
	dir := fs.String("dir", cmp.Or(os.Getenv("LOOP_DIR"), "data"), "directory that keeps the fields; LOOP_DIR sets the default")
	snapshot := fs.String("snapshot", cmp.Or(os.Getenv("LOOP_SNAPSHOT"), "1m"), "time between snapshots of each world, such as 30s or 10m, or 0 for none; LOOP_SNAPSHOT sets the default")
	seed := fs.Uint64("seed", 1, "seed of the first world; each reset adds one")
	origins := fs.String("origins", "localhost:*,127.0.0.1:*", "pages on these hosts may connect, besides this server's own page")
	fs.Parse(args)

	every, err := time.ParseDuration(*snapshot)
	if err != nil || every != 0 && every < time.Second {
		return fmt.Errorf("snapshot interval %q must be 0 or at least 1s, such as 30s or 10m", *snapshot)
	}
	var starters []world.Config
	for _, path := range fs.Args() {
		c, err := world.Load(path)
		if err != nil {
			return err
		}
		if slices.ContainsFunc(starters, func(o world.Config) bool { return o.Name == c.Name }) {
			return fmt.Errorf("%s: another field is already named %q", path, c.Name)
		}
		starters = append(starters, c)
	}
	// Never let the whole network edit fields by accident.
	password := os.Getenv("LOOP_PASSWORD")
	editable := password != "" || isLocal(*addr)
	fields, err := server.Open(server.Options{
		Dir: *dir, Snapshot: every, Seed: *seed, Origins: strings.Split(*origins, ","), Editable: editable, Password: password,
	}, starters)
	if err != nil {
		return err
	}
	defer fields.Close()

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()
	h := &http.Server{Addr: *addr, Handler: fields.Handler(), ReadHeaderTimeout: 10 * time.Second}
	go func() {
		<-ctx.Done()
		h.Close()
	}()
	fmt.Printf("serving %s on %s\n", strings.Join(fields.Names(), ", "), *addr)
	if !editable {
		fmt.Println("fields cannot be edited from the page: set LOOP_PASSWORD to allow it")
	}
	if err := h.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
		return err
	}
	return nil
}

// isLocal reports whether only this computer can reach the address.
func isLocal(addr string) bool {
	host, _, err := net.SplitHostPort(addr)
	return err == nil && (host == "localhost" || net.ParseIP(host).IsLoopback())
}
