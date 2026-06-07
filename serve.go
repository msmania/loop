package main

import (
	"context"
	"errors"
	"flag"
	"fmt"
	"net/http"
	"os"
	"os/signal"
	"strings"

	"github.com/msmania/loop/server"
	"github.com/msmania/loop/world"
)

// serve runs one field until interrupted.
func serve(args []string) error {
	fs := flag.NewFlagSet("serve", flag.ExitOnError)
	addr := fs.String("addr", "localhost:8080", "address to listen on")
	seed := fs.Uint64("seed", 1, "seed of the first world; each reset adds one")
	origins := fs.String("origins", "localhost:*,127.0.0.1:*", "pages on these hosts may connect, besides this server's own page")
	fs.Parse(args)
	if fs.NArg() != 1 {
		return errors.New("serve needs exactly one field file")
	}
	c, err := world.Load(fs.Arg(0))
	if err != nil {
		return err
	}
	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt)
	defer stop()

	s := server.New(c, *seed, strings.Split(*origins, ","))
	go s.Run(ctx)
	h := &http.Server{Addr: *addr, Handler: s.Handler()}
	go func() {
		<-ctx.Done()
		h.Close()
	}()
	fmt.Printf("%s is at http://%s\n", c.Name, *addr)
	if err := h.ListenAndServe(); !errors.Is(err, http.ErrServerClosed) {
		return err
	}
	return nil
}
