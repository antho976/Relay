#!/usr/bin/env bash
# Puts this checkout's leaf-server on server1: tried here first, and put back as it was if it
# doesn't answer there.
#
#   apps/leaf/tools/deploy-server.sh            # the committed code (HEAD), not what is unsaved
#
# 0. apps/leaf/native must match HEAD (nothing changed, nothing untracked): the tests and the run
#    here build the working tree, and HEAD is what ships, so they must be the same code.
# 1. Tests: leaf-server's and leaf-proto's.
# 2. A run here: the debug build on a loopback port with an empty data folder and a Suwayomi
#    nothing answers. Each route is asked twice and must answer within 10 s (2026-11-28: a store
#    lock taken twice froze every request after the first /v1/server; this step would have
#    caught it).
# 3. The code staged from HEAD: leaf-proto, leaf-server, and a Cargo.lock trimmed to them (the
#    server's workspace has no leaf-app), resolved offline so no version moves.
# 4. On server1: the running image tagged leaf-server:previous and its code kept as
#    native.previous; the new code put in place, built, started.
# 5. Its routes asked through loopback with the server's token, within 30 s each. Any that
#    doesn't answer 200: native.previous and the image that ran before put back and started (or,
#    with no image before, the new one stopped), and the script fails with what didn't answer.
#    The token is read from .env as Compose reads it: quotes, spaces and a CR around it dropped.
#
# LEAF_HOST (server1) and LEAF_DIR (apps/leaf, under the remote home) change where.
set -euo pipefail

host=${LEAF_HOST:-server1}
dir=${LEAF_DIR:-apps/leaf}
here=$(cd "$(dirname "$0")/.." && pwd)
native="$here/native"
repo=$(git -C "$here" rev-parse --show-toplevel)
commit=$(git -C "$repo" rev-parse --short HEAD)
routes=(/v1/ping /v1/health /v1/server /v1/library /v1/lists /v1/recs /v1/updates /v1/events /v1/duplicates /v1/app/latest /v1/server)

say() { printf '\n== %s\n' "$*"; }

# What is tested must be what ships: refuse while apps/leaf/native differs from HEAD.
same_as_head() {
    local dirty
    dirty=$(git -C "$repo" status --porcelain -- apps/leaf/native)
    if [[ -n $dirty ]]; then
        echo "apps/leaf/native differs from HEAD ($commit), and HEAD is what would ship: commit or set aside" >&2
        echo "$dirty" | head -10 >&2
        echo "nothing deployed" >&2
        exit 1
    fi
}
same_as_head

say "tests ($commit)"
(cd "$native" && cargo test --locked -q -p leaf-proto -p leaf-server 2>&1 | grep -E '^test result|FAILED|panicked' || true)
(cd "$native" && cargo test --locked -q -p leaf-proto -p leaf-server >/dev/null 2>&1) || { echo "tests fail: nothing deployed" >&2; exit 1; }

say "a run here"
(cd "$native" && cargo build --locked -q -p leaf-server)
tmp=$(mktemp -d)
trap 'kill "${pid:-0}" 2>/dev/null || true; rm -rf "$tmp"' EXIT
port=$((45900 + RANDOM % 90))
LEAF_DATA="$tmp/data" LEAF_BIND="127.0.0.1:$port" SUWAYOMI_URL=http://127.0.0.1:9 LEAF_TICK_SECS=86400 \
    "$native/target/debug/leaf-server" >"$tmp/log" 2>&1 &
pid=$!
for _ in $(seq 50); do
    curl -s -m 1 -o /dev/null "http://127.0.0.1:$port/v1/ping" && break
    sleep 0.2
done
for round in 1 2; do
    for r in "${routes[@]}"; do
        code=$(curl -s -m 10 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$port$r" || true)
        if [[ $code == 000 ]]; then
            echo "here: $r didn't answer within 10 s (round $round): nothing deployed" >&2
            tail -5 "$tmp/log" >&2
            exit 1
        fi
    done
done
kill "$pid" 2>/dev/null || true
echo "every route answered, twice"

say "staging"
same_as_head
stage="$tmp/stage"
mkdir -p "$stage"
git -C "$repo" archive HEAD apps/leaf/native/Cargo.toml apps/leaf/native/Cargo.lock apps/leaf/native/crates/leaf-proto apps/leaf/native/crates/leaf-server | tar -x -C "$stage"
s="$stage/apps/leaf/native"
sed -i 's|^members = .*|members = ["crates/leaf-proto", "crates/leaf-server"]|' "$s/Cargo.toml"
# Drops what only leaf-app used, moving no version; then proves the lock is whole.
(cd "$s" && cargo metadata --offline --format-version 1 >/dev/null && cargo metadata --locked --offline --format-version 1 >/dev/null)
echo "leaf-proto and leaf-server at $commit"

say "server1: keeping what runs, building"
ssh "$host" "bash -c 'cd ~/$dir && rm -rf native.next && mkdir native.next'"
tar -C "$s" -c Cargo.toml Cargo.lock crates | ssh "$host" "tar -x -C ~/$dir/native.next"
ssh "$host" bash -s -- "$dir" <<'EOF'
set -euo pipefail
cd ~/"$1"
# The image running now, by id, for a rollback; none (a first deploy): a rollback stops the new one.
if docker image inspect leaf-server:local >/dev/null 2>&1; then
    docker image inspect -f '{{.Id}}' leaf-server:local >previous.image
    docker tag leaf-server:local leaf-server:previous
else
    rm -f previous.image
fi
rm -rf native.previous
mv native native.previous
mv native.next native
cd server
if ! docker compose build leaf-server >build.log 2>&1; then
    tail -20 build.log >&2
    cd .. && rm -rf native.failed && mv native native.failed && mv native.previous native
    echo "the build failed: the old code is back in place, the old server still runs" >&2
    exit 1
fi
docker compose up -d leaf-server
EOF

say "server1: asking it"
# ssh joins its words into one line that server1's shell splits again: quoted, the routes stay one.
ssh "$host" bash -s -- "$dir" "$(printf %q "${routes[*]}")" <<'EOF'
set -uo pipefail
cd ~/"$1"/server
# As Compose reads it and leaf-server trims it: the last line wins; a CR, the spaces around it and
# one pair of quotes go.
token=$(grep '^LEAF_TOKEN=' .env | tail -1 | cut -d= -f2- | tr -d '\r')
trim() { local v=${1#"${1%%[![:space:]]*}"}; printf '%s' "${v%"${v##*[![:space:]]}"}"; }
token=$(trim "$token")
if [[ ${#token} -ge 2 && ( ( $token == \"*\" ) || ( $token == \'*\' ) ) ]]; then
    token=$(trim "${token:1:${#token}-2}")
fi
up=0
for _ in $(seq 60); do
    curl -s -m 2 -o /dev/null http://127.0.0.1:4580/v1/ping && { up=1; break; }
    sleep 1
done
bad=""
if [[ $up == 1 ]]; then
    for r in $2; do
        code=$(curl -s -m 30 -o /dev/null -w '%{http_code}' -H "Authorization: Bearer $token" "http://127.0.0.1:4580$r")
        echo "$r $code"
        [[ $code == 200 ]] || bad="$bad $r($code)"
    done
else
    bad="it never started"
fi
if [[ -n $bad ]]; then
    docker compose logs --tail 20 leaf-server >&2
    cd .. && rm -rf native.failed && mv native native.failed && mv native.previous native
    if [[ -s previous.image ]]; then
        echo "not answering:$bad. Putting the old server back." >&2
        if docker tag "$(cat previous.image)" leaf-server:local && docker compose -f server/compose.yml up -d leaf-server; then
            echo "the old server runs again" >&2
        else
            echo "the old server did NOT start again: look at server1 now" >&2
        fi
    else
        echo "not answering:$bad. There was no server image before this one: stopping the new one." >&2
        docker compose -f server/compose.yml stop leaf-server || echo "it did NOT stop: look at server1 now" >&2
    fi
    exit 1
fi
EOF
say "deployed $commit; the one before is leaf-server:previous and ~/$dir/native.previous on $host"
