# alife-engine build automation

BINARY := engined
PKG    := ./cmd/engined
BINDIR := build/bin

CONFIG ?= config

.DEFAULT_GOAL := build

.PHONY: build run vet fmt fmt-check tidy test clean

## build: compile the engine server into bin/
build:
	@mkdir -p $(BINDIR)
	go build -o $(BINDIR)/$(BINARY) $(PKG)

## run: build then run the engine server (needs a reachable REDIS_URL)
run: build
	./$(BINDIR)/$(BINARY) -config $(CONFIG)

## vet: run go vet on all packages
vet:
	go vet ./...

## fmt: format all Go sources in place
fmt:
	gofmt -w .

## fmt-check: fail if any source is not gofmt-clean
fmt-check:
	@unformatted=$$(gofmt -l .); \
	if [ -n "$$unformatted" ]; then \
		echo "not gofmt-clean:"; echo "$$unformatted"; exit 1; \
	fi

## tidy: sync go.mod/go.sum
tidy:
	go mod tidy

## test: run the test suite
test:
	go test ./...

## clean: remove build artifacts
clean:
	rm -rf build
