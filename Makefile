FIELD ?= *
PORT  ?= 8080

.PHONY: build serve test clean

build:
	go build -o build/loop .

# Every field, or only one: make serve FIELD=desert PORT=8081
serve: build
	./build/loop serve -addr localhost:$(PORT) fields/$(FIELD).yaml

test:
	go vet ./...
	go test ./...

clean:
	rm -rf build
