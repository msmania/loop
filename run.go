package main

import (
	"errors"
	"flag"
	"fmt"
	"os"
	"runtime"
	"strings"
	"sync"
	"text/tabwriter"

	"github.com/msmania/loop/genome"
	"github.com/msmania/loop/world"
)

type result struct {
	extinctAt  int // 0 if it survived
	alive      int
	generation int
	mean       genome.Traits
	typical    genome.Genome // of the entity most like the mean
}

// run simulates every field with several seeds and compares the outcomes.
func run(args []string) error {
	fs := flag.NewFlagSet("run", flag.ExitOnError)
	ticks := fs.Int("ticks", 10000, "length of each run")
	seeds := fs.Int("seeds", 10, "number of runs for each field")
	founderText := fs.String("genome", "", "start with copies of this genome, or the one in this file, and no mutation")
	typical := fs.Bool("typical", false, "also print the most typical genome that evolved in each field")
	verbose := fs.Bool("v", false, "print every run")
	fs.Parse(args)
	if fs.NArg() == 0 {
		return errors.New("run needs at least one field file")
	}
	var founder *genome.Genome
	if *founderText != "" {
		text := *founderText
		if data, err := os.ReadFile(text); err == nil {
			text = string(data)
		}
		g, err := genome.Parse(text)
		if err != nil {
			return err
		}
		founder = &g
	}
	var fields []world.Config
	for _, path := range fs.Args() {
		c, err := world.Load(path)
		if err != nil {
			return err
		}
		fields = append(fields, c)
	}

	out := tabwriter.NewWriter(os.Stdout, 0, 0, 2, ' ', 0)
	fmt.Fprint(out, "field\tsurvived\talive\tgeneration")
	for _, g := range genome.Table {
		fmt.Fprintf(out, "\t%s", g.Name)
	}
	fmt.Fprintln(out)
	var found []string
	for _, c := range fields {
		var alive, generation int
		var means []genome.Traits
		var genomes []genome.Genome
		for seed, r := range runSeeds(c, *seeds, *ticks, founder) {
			if *verbose {
				fmt.Fprintf(out, "%s #%d\t%s\t%d\t%d%s\n", c.Name, seed+1, outcome(r), r.alive, r.generation, columns(r.mean))
			}
			if r.extinctAt == 0 {
				alive += r.alive
				generation += r.generation
				means = append(means, r.mean)
				genomes = append(genomes, r.typical)
			}
		}
		n := len(means)
		fmt.Fprintf(out, "%s\t%d/%d", c.Name, n, *seeds)
		if n > 0 {
			mean, i := genome.Mean(means)
			fmt.Fprintf(out, "\t%d\t%d%s", alive/n, generation/n, columns(mean))
			found = append(found, fmt.Sprintf("%s: %s", c.Name, genomes[i]))
		}
		fmt.Fprintln(out)
	}
	if err := out.Flush(); err != nil {
		return err
	}
	if *typical {
		fmt.Println()
		for _, line := range found {
			fmt.Println(line)
		}
	}
	return nil
}

func columns(t genome.Traits) string {
	var b strings.Builder
	for _, v := range t {
		fmt.Fprintf(&b, "\t%.2f", v)
	}
	return b.String()
}

func outcome(r result) string {
	if r.extinctAt > 0 {
		return fmt.Sprintf("extinct at %d", r.extinctAt)
	}
	return "yes"
}

// runSeeds runs seeds 1 to n, one per CPU at a time.
func runSeeds(c world.Config, n, ticks int, founder *genome.Genome) []result {
	results := make([]result, n)
	slots := make(chan struct{}, runtime.NumCPU())
	var wg sync.WaitGroup
	for i := range results {
		wg.Go(func() {
			slots <- struct{}{}
			defer func() { <-slots }()
			results[i] = simulate(c, uint64(i+1), ticks, founder)
		})
	}
	wg.Wait()
	return results
}

func simulate(c world.Config, seed uint64, ticks int, founder *genome.Genome) result {
	w := world.New(c, seed)
	w.NoMutate = founder != nil
	w.Spawn(c.Population, founder)
	for range ticks {
		w.Step()
		if len(w.Entities) == 0 {
			return result{extinctAt: w.Tick}
		}
	}
	mean, typical := w.Mean()
	r := result{alive: len(w.Entities), mean: mean, typical: typical.Genome}
	for _, e := range w.Entities {
		r.generation = max(r.generation, e.Generation)
	}
	return r
}
