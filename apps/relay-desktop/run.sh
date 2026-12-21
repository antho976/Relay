#!/usr/bin/env bash
# Opens Relay v5's window on an engine that is already running (the dev one unless named).
# It starts no engine: open Relay first, or `./run.sh` at the root. The window is a second
# window on that engine, so Relay v4 can stay open beside it. `./run.sh --v5` at the root starts
# the engine and opens this window alone.
#
#     apps/relay-desktop/run.sh [dev|stable|test]
set -euo pipefail

# A window on the desktop is the person's to open. An agent looks at it with scripts/stage.py.
if [[ -n "${RELAY_SESSION:-}" ]]; then
    echo "This opens a window on the desktop: run it from your own shell, not an agent's." >&2
    exit 2
fi

cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
export RELAY_INSTANCE="${1:-dev}"
if [[ $# -gt 1 || ! "$RELAY_INSTANCE" =~ ^(dev|stable|test)$ ]]; then
    echo "Usage: $0 [dev|stable|test]" >&2
    exit 2
fi
# Never inherit a stage's socket or a measuring run's switches.
unset RELAY_SOCKET RELAY_DESKTOP_WINDOW RELAY_DESKTOP_FRAMES

target="$PWD/../../target/relay-desktop"
mkdir -p "$target"
echo "Building Relay v5's window (compiler output: $target/launcher-build.log)…"
if cargo build --release --target-dir "$target" >"$target/launcher-build.log" 2>&1; then
    echo "Opening Relay v5 ($RELAY_INSTANCE)…"
    exec "$target/release/relay-desktop"
fi
tail -n 40 "$target/launcher-build.log" >&2
exit 1
