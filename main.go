// Command loop simulates artificial life in a field.
package main

import (
	"fmt"
	"os"
)

const usage = `usage:
  loop run   [flags] FIELD.yaml...   simulate without a browser and print a summary
  loop serve [flags] [FIELD.yaml...] run the fields in -dir and serve them to browsers;
                                     if it has none, start with copies of these

Use "loop run -h" or "loop serve -h" for the flags.`

func main() {
	if len(os.Args) < 2 {
		fmt.Fprintln(os.Stderr, usage)
		os.Exit(2)
	}
	var err error
	switch os.Args[1] {
	case "run":
		err = run(os.Args[2:])
	case "serve":
		err = serve(os.Args[2:])
	default:
		fmt.Fprintln(os.Stderr, usage)
		os.Exit(2)
	}
	if err != nil {
		fmt.Fprintln(os.Stderr, "loop:", err)
		os.Exit(1)
	}
}
