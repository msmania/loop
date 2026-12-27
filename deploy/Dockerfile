# Build from the top of the repository: docker build -f deploy/Dockerfile .

# Go cross-compiles, so this stage always runs on the builder's own platform.
FROM --platform=$BUILDPLATFORM golang:1.26-alpine AS build
WORKDIR /src
COPY go.mod go.sum ./
RUN go mod download
COPY . .
ARG TARGETOS TARGETARCH
RUN CGO_ENABLED=0 GOOS=$TARGETOS GOARCH=$TARGETARCH go build -trimpath -ldflags=-s -o /loop .

FROM alpine:3
WORKDIR /app
COPY --from=build /loop /usr/local/bin/loop
COPY fields ./fields
# Fields edited on the page are kept here. Mount a volume to keep them for good.
RUN mkdir /data && chown nobody /data
USER nobody
EXPOSE 8080
CMD ["sh", "-c", "exec loop serve -addr :8080 -dir /data fields/*.yaml"]
