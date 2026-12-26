package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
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
	seed := fs.Uint64("seed", 1, "seed of the first world; each reset adds one")
	origins := fs.String("origins", "localhost:*,127.0.0.1:*", "pages on these hosts may connect, besides this server's own page")
	fs.Parse(args)
	if fs.NArg() == 0 {
		return errors.New("serve needs at least one field file")
	}
	var servers []*server.Server
	var names []string
	for _, path := range fs.Args() {
		c, err := world.Load(path)
		if err != nil {
			return err
		}
		if slices.Contains(names, c.Name) {
			return fmt.Errorf("%s: another field is already named %q", path, c.Name)
		}
		names = append(names, c.Name)
		servers = append(servers, server.New(c, *seed, strings.Split(*origins, ",")))
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	for _, s := range servers {
		go s.Run(ctx)
	}
	h := &http.Server{Addr: *addr, Handler: server.Handler(servers), ReadHeaderTimeout: 10 * time.Second}
	go func() {
		<-ctx.Done()
		h.Close()
	}()
	fmt.Printf("serving %s on %s\n", strings.Join(names, ", "), *addr)
	if err := h.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
		return err
	}
	return nil
}
