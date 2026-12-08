!!! Most of this is vibe coded without due diligence on code review !!!

# cppdriver

Can you write an AI Agent in C++? Sure you can!
Can it do anything? Sure, it's calls cli. 
Is a local model smart enough? Likely in the 99% of software engineers on CLI tool use.
  - with mlx-community/Qwen3.5-35B-A3B-8bit

## Prerequisites

- CMake 3.16+
- C++20 compiler
- A local LLM server with OpenAI-compatible API (e.g. [mlx-vlm](https://github.com/Blaizzy/mlx-vlm))
- Apple M processor with at least 64GB RAM.

## Start the LLM server

```bash
pip install mlx-vlm
python -m mlx_vlm server
```

This starts an OpenAI-compatible server on `http://127.0.0.1:8080`.

## Build locally

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

This produces two binaries:

- `build/agent` — the AI agent REPL
- `build/browser` — Chrome CDP interactive shell

## Run the agent

```bash
./build/agent
```

Options:

```
--host HOST   LLM server host (default: 127.0.0.1)
--port PORT   LLM server port (default: 8080)
--model MODEL Model name (default: mlx-community/Qwen3.5-35B-A3B-8bit)
```

Example with a custom model:

```bash
./build/agent --port 1234 --model my-model
```

## Run the browser tool

Start Chrome with remote debugging enabled:

```bash
open -a "Google Chrome" --args --remote-debugging-port=9222
```

Then:

```bash
./build/browser
```

Type `help` for available commands (`go`, `text`, `html`, `md`, `screenshot`, `select`, `click`, `eval`, `tabs`, `switch`).

## Docker

Build the image:

```bash
docker build -t cppdriver .
```

Create and run a named container (so installed tools persist between sessions):

```bash
docker run -it --name agent cppdriver --host host.docker.internal --port 8080
```

Restart the same container later:

```bash
docker start -ai agent
```

> `host.docker.internal` lets the container reach services running on your host (macOS/Windows). On Linux, use `--network host` instead:

```bash
docker run -it --name agent --network host cppdriver --port 8080
```
