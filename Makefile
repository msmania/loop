PORT ?= 8080

.PHONY: build serve test clean

build:
	go build -o build/loop .

# Fields are kept in data/, which starts as a copy of fields/.
serve: build
	./build/loop serve -addr localhost:$(PORT) fields/*.yaml

test:
	go vet ./...
	go test ./...

clean:
	rm -rf build
