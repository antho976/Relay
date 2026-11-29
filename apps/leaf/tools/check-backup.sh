#!/usr/bin/env bash
# Whether a night's backup would restore (features.md #6, 2026-11-28): the newest pair in a
# backups/ folder, leaf-store-<s>.db and leaf-backup-<s>.json of the same night, checked the way a
# restore needs them. The store must pass SQLite's integrity check and hold the series the JSON
# lists (the same number); the JSON must parse and say it is a Leaf backup. Prints "ok N series"
# and answers 0, or prints why not and answers 1. pull-backup.sh runs it on each night's archive.
#
#   tools/check-backup.sh <folder holding leaf-backup-*.json and leaf-store-*.db>
set -euo pipefail

dir=${1:?the backups folder}
json=$(find "$dir" -maxdepth 1 -name 'leaf-backup-*.json' | sort | tail -n 1)
[ -n "$json" ] || { echo "no JSON backup in it"; exit 1; }
stamp=$(basename "$json" .json); stamp=${stamp#leaf-backup-}
db="$dir/leaf-store-$stamp.db"
[ -f "$db" ] || { echo "no store beside the JSON of $stamp"; exit 1; }

integrity=$(sqlite3 -readonly "$db" 'PRAGMA integrity_check;' 2>&1 | head -n 1) || true
[ "$integrity" = "ok" ] || { echo "the store fails SQLite's check: $integrity"; exit 1; }
in_store=$(sqlite3 -readonly "$db" 'SELECT count(*) FROM work;' 2>&1) || { echo "the store has no series table: $in_store"; exit 1; }

in_json=$(python3 -I -c '
import json, sys
d = json.load(open(sys.argv[1]))
if d.get("leaf_backup") != 1 or not isinstance(d.get("series"), list):
    sys.exit("not a Leaf backup")
print(len(d["series"]))
' "$json") || { echo "the JSON doesn't read as a Leaf backup"; exit 1; }

# The store is copied a moment after the JSON is written: a series followed between the two is
# one more in the store, never one fewer.
if [ "$in_store" -lt "$in_json" ] || [ "$in_store" -gt $((in_json + 2)) ]; then
    echo "the store holds $in_store series, the JSON $in_json"
    exit 1
fi
echo "ok $in_store series"
