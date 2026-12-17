#!/usr/bin/env python3
"""How long a local model takes to load and to answer its first request, started as Relay starts it
(crates/relay-core/src/local_models.rs: context, cache type, template, thinking budget).

    python3 scripts/perf/local-model-load.py MODEL.gguf [--runs 3] [--prompt-tokens 5000]

`cold` drops the file's pages from memory first; `warm` starts again with them there. Each row:
seconds to a ready /health, seconds to the first token of a prompt of about --prompt-tokens, the
speeds the server reports, and the card memory it holds. Takes the graphics card: run it in a
Relay turn, and only when its owner says the card is free. Standard library only.
"""
import argparse, json, os, socket, subprocess, sys, tempfile, time, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEMPLATE = ROOT / "crates/relay-core/src/local_models/qwen3.5.jinja"


def card_mib(pid):
    out = subprocess.run(["nvidia-smi", "--query-compute-apps=pid,used_memory", "--format=csv,noheader,nounits"],
                         capture_output=True, text=True).stdout
    return sum(int(l.split(",")[-1]) for l in out.splitlines() if l.split(",")[0].strip() == str(pid))


def drop(path):
    fd = os.open(path, os.O_RDONLY)
    os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
    os.close(fd)


def once(model, cache, prompt_tokens):
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    log = tempfile.NamedTemporaryFile("w+", suffix=".log")
    argv = ["llama-server", "-m", model, "--host", "127.0.0.1", "--port", str(port), "-c", "65536", "-np", "1", "--jinja",
            "--no-webui", "--cache-type-k", cache, "--cache-type-v", cache, "--reasoning", "on", "--reasoning-budget", "512",
            "--reasoning-budget-message", "Time to answer.", "--chat-template-file", str(TEMPLATE), "--no-slots"]
    t = time.monotonic()
    p = subprocess.Popen(argv, stdout=log, stderr=log)
    try:
        while True:
            if p.poll() is not None:
                log.seek(0)
                raise SystemExit("the server stopped: " + log.read()[-800:])
            try:
                if urllib.request.urlopen(f"http://127.0.0.1:{port}/health", timeout=1).status == 200:
                    break
            except OSError:
                pass
            if time.monotonic() - t > 180:
                raise SystemExit("not ready within 180 s")
            time.sleep(0.02)
        ready = time.monotonic() - t
        card = card_mib(p.pid)
        # About 1 token a word; numbered, so nothing of it is cached from a run before.
        words = " ".join(f"entry {i} groceries" for i in range(prompt_tokens // 5))
        body = {"messages": [{"role": "user", "content": words + "\nHow many entries are there? One short sentence."}],
                "stream": True, "max_tokens": 200, "temperature": 0, "stream_options": {"include_usage": True}, "timings_per_token": True}
        req = urllib.request.Request(f"http://127.0.0.1:{port}/v1/chat/completions", json.dumps(body).encode(),
                                     {"Content-Type": "application/json"})
        t1, first, timings = time.monotonic(), None, {}
        for line in urllib.request.urlopen(req, timeout=180):
            if not line.startswith(b"data: {"):
                continue
            j = json.loads(line[6:])
            d = (j.get("choices") or [{}])[0].get("delta") or {}
            if first is None and (d.get("content") or d.get("reasoning_content")):
                first = time.monotonic() - t1
            timings = j.get("timings") or timings
        return {"ready_s": round(ready, 2), "first_token_s": round(first or -1, 2), "prompt_tokens": timings.get("prompt_n"),
                "reads_per_s": round(timings.get("prompt_per_second", 0)), "writes_per_s": round(timings.get("predicted_per_second", 0)), "card_mib": card}
    finally:
        p.terminate()
        try:
            p.wait(10)
        except subprocess.TimeoutExpired:
            p.kill()
            p.wait()
        time.sleep(1)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("models", nargs="+")
    ap.add_argument("--runs", type=int, default=3)
    ap.add_argument("--cache", default="f16")
    ap.add_argument("--prompt-tokens", type=int, default=5000)
    a = ap.parse_args()
    for m in a.models:
        for state in ("cold", "warm"):
            for _ in range(a.runs):
                if state == "cold":
                    drop(m)
                print(Path(m).stem, state, json.dumps(once(m, a.cache, a.prompt_tokens)), flush=True)


if __name__ == "__main__":
    sys.exit(main())
