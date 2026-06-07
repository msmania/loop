# Build the engine server.
FROM golang:1.26-alpine AS build
WORKDIR /src
COPY go.mod go.sum ./
RUN go mod download
COPY . .
RUN CGO_ENABLED=0 go build -o /out/engined ./cmd/engined

# Minimal runtime image.
FROM alpine:3.20
WORKDIR /app
COPY --from=build /out/engined /app/engined
# config/ is mounted by docker-compose at /config
ENTRYPOINT ["/app/engined"]
CMD ["--config", "/config"]
