#!/usr/bin/env bash
# Puts a Leaf APK on the server, where the phone finds it (GET /v1/app/latest, /v1/app/apk).
#
#   apps/leaf/tools/publish-apk.sh <apk> <build> <version>
#   apps/leaf/tools/publish-apk.sh native/android/build/outputs/apk/release/app-release.apk 42 0.4.2
#
# Writes latest.json ({build, version, size, sha256, made_at}) beside the APK and copies both to
# server1's leaf data folder (mounted at /data in the leaf-server container). The APK goes first
# and each file lands under a temporary name before it is renamed, so the phone never reads a
# latest.json that points at a half-copied APK. LEAF_HOST and LEAF_APP_DIR change where.
set -euo pipefail

if [[ $# -ne 3 ]]; then
    echo "usage: $0 <apk> <build> <version>" >&2
    exit 2
fi
apk=$1 build=$2 version=$3
host=${LEAF_HOST:-server1}
dir=${LEAF_APP_DIR:-apps/leaf/server/data/leaf/app}

[[ -f $apk ]] || { echo "$apk: no such file" >&2; exit 2; }
[[ $build =~ ^[0-9]+$ ]] || { echo "build must be a whole number: $build" >&2; exit 2; }
[[ $version =~ ^[A-Za-z0-9._+-]+$ ]] || { echo "version: letters, digits and . _ + - only: $version" >&2; exit 2; }

# Signed with Leaf's key, or the phone refuses the update (and a fresh install would wipe it).
want=${LEAF_CERT_SHA256:-dd59d589f1d928833f59a17124c03651a8e5c6684bddcaed82de67e1d48e7465}
apksigner=$(ls -d "${ANDROID_HOME:-$HOME/Android/Sdk}"/build-tools/*/apksigner 2>/dev/null | sort -V | tail -1)
[[ -x $apksigner ]] || { echo "apksigner not found (set ANDROID_HOME): can't check the APK's key" >&2; exit 2; }
got=$("$apksigner" verify --print-certs "$apk" 2>/dev/null | sed -n 's/.*certificate SHA-256 digest: //p' | head -1)
if [[ $got != "$want" ]]; then
    echo "$apk is signed with ${got:-no key}, not Leaf's key ($want): the phone wouldn't install it over Leaf" >&2
    exit 2
fi

# With the server's second address built in (native/tools/build-lib.sh), or the phone is offline
# on any network that blocks the first (0.2714, 2026-11-28). LEAF_NO_ALT=1 publishes without.
if [[ -z ${LEAF_NO_ALT:-} ]]; then
    alt=${LEAF_ALT_BASE:-}
    main_dev="$(cd "$(git -C "$(dirname "$0")" rev-parse --git-common-dir)/.." && pwd)/apps/leaf/.dev"
    for f in "$(cd "$(dirname "$0")/.." && pwd)/.dev/alt-base" "$main_dev/alt-base"; do
        [[ -z $alt && -f $f ]] && alt=$(tr -d '[:space:]' < "$f")
    done
    [[ -n $alt ]] || { echo "no second address known (LEAF_ALT_BASE, or $main_dev/alt-base): can't check the APK has one (LEAF_NO_ALT=1 to publish without)" >&2; exit 2; }
    # Counted, not grep -q: its early exit would kill unzip, and pipefail would call that a miss.
    if [[ $(unzip -p "$apk" 'lib/*/libleaf.so' | grep -a -c -F "$alt") == 0 ]]; then
        echo "$apk has no second address built in ($alt): rebuild with native/tools/build-lib.sh (LEAF_NO_ALT=1 to publish without)" >&2
        exit 2
    fi
fi

size=$(stat -c %s "$apk")
sha=$(sha256sum "$apk" | cut -d' ' -f1)
made_at=$(( $(date +%s) * 1000 ))
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
printf '{"build":%s,"version":"%s","size":%s,"sha256":"%s","made_at":%s}\n' "$build" "$version" "$size" "$sha" "$made_at" > "$tmp/latest.json"

echo "Leaf $version (build $build): $size bytes, sha256 $sha"
ssh "$host" "mkdir -p '$dir'"
scp -q "$apk" "$host:$dir/leaf.apk.part"
scp -q "$tmp/latest.json" "$host:$dir/latest.json.part"
ssh "$host" "cd '$dir' && mv leaf.apk.part leaf.apk && mv latest.json.part latest.json && ls -l leaf.apk latest.json"
echo "published to $host:$dir"
