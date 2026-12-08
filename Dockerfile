FROM ubuntu:24.04 AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential cmake git ca-certificates libz-dev libssl-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt .
COPY src/ src/

RUN cmake -B build -DCMAKE_BUILD_TYPE=Release \
    && cmake --build build -j$(nproc)

# ── runtime ──────────────────────────────────────────────────────────
FROM ubuntu:24.04

COPY --from=builder /src/build/agent /agent
COPY --from=builder /src/build/browser /browser

ENTRYPOINT ["/agent"]
