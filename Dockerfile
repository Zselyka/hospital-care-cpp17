# syntax=docker/dockerfile:1

# ==============================================================================
# Stage 1: C++17 Builder & Unit Test Gate (multi-arch: linux/arm64 & linux/amd64)
# ==============================================================================
FROM alpine:3.25 AS builder

RUN apk add --no-cache g++ make

WORKDIR /src
COPY Makefile ./
COPY include ./include
COPY src ./src
COPY tests ./tests

# Compile cleanly with -std=c++17 -Wall -Wextra -Wpedantic and gate on unit tests.
RUN make all test

# ==============================================================================
# Stage 2: Minimal Non-Root Alpine Runtime
# ==============================================================================
FROM alpine:3.25 AS runtime

RUN apk add --no-cache libstdc++ \
    && adduser -D -H -u 10001 hospital

WORKDIR /app
COPY --from=builder /src/hospital_care /usr/local/bin/hospital_care

USER hospital

ENTRYPOINT ["hospital_care"]
CMD ["--demo"]
