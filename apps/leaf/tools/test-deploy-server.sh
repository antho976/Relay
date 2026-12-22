#!/usr/bin/env bash
# deploy-server.sh against a pretend server1, here: `ssh`, `docker` and the server's own `curl`
# (port 4580) are stand-ins on PATH, and "server1" is a folder. Nothing leaves this machine; the
# tests and the run here are the real ones. Needs apps/leaf/native to match HEAD for the cases
# past the first.
#
#   apps/leaf/tools/test-deploy-server.sh [dirty|ok|rollback|first]...   (all by default)
set -uo pipefail
tools=$(cd "$(dirname "$0")" && pwd)
fake=$(mktemp -d "${TMPDIR:-/tmp}/leaf-deploy-test.XXXXXX")
trap 'rm -r "$fake"' EXIT
mkdir -p "$fake/bin"
real_curl=$(command -v curl)

cat >"$fake/bin/ssh" <<'EOF'
#!/usr/bin/env bash
# As ssh runs a command: its words joined into one line for the remote shell, here in $FAKE/home.
shift
HOME=$FAKE/home exec bash -c "$*"
EOF
cat >"$fake/bin/docker" <<'EOF'
#!/usr/bin/env bash
echo "docker $*" >>"$FAKE/docker.log"
case "$*" in
    "image inspect -f {{.Id}} leaf-server:local") [[ -e $FAKE/has_image ]] && echo sha256:before ;;
    "image inspect leaf-server:local") [[ -e $FAKE/has_image ]] ;;
    tag*) [[ $2 == sha256:before || -e $FAKE/has_image ]] ;;
    *) true ;;
esac
EOF
cat >"$fake/bin/curl" <<EOF
#!/usr/bin/env bash
# The server's port answers as \$FAKE/answer says; every other address is the real curl.
url="" auth=""
for a in "\$@"; do
    case "\$a" in http://127.0.0.1:4580*) url=\$a ;; "Authorization: Bearer "*) auth=\${a#Authorization: Bearer } ;; esac
done
[[ -z \$url ]] && exec "$real_curl" "\$@"
echo "\${url#http://127.0.0.1:4580} \$auth" >>"\$FAKE/asked"
code=200
[[ \$auth == secret || \$url == */v1/ping ]] || code=401
[[ -e \$FAKE/fail_library && \$url == */v1/library ]] && code=500
printf %s "\$code"
EOF
chmod +x "$fake/bin/"*
export FAKE=$fake PATH="$fake/bin:$PATH" LEAF_HOST=pretend-server1

setup() { # .env line, whether an image runs now
    rm -r "$fake/home" 2>/dev/null
    mkdir -p "$fake/home/apps/leaf/native" "$fake/home/apps/leaf/server"
    printf '%b\n' "$1" >"$fake/home/apps/leaf/server/.env"
    rm -f "$fake/has_image" "$fake/fail_library" "$fake/asked" "$fake/docker.log"
    [[ $2 == image ]] && touch "$fake/has_image"
    return 0
}
fails=0
check() { # what, condition
    if eval "$2"; then echo "  ok: $1"; else echo "  FAILED: $1"; fails=$((fails + 1)); fi
}
deploy() { "$tools/deploy-server.sh" >"$fake/out" 2>&1; echo $? >"$fake/rc"; }

for case in "${@:-dirty ok rollback first}"; do for c in $case; do
    echo "== $c"
    case $c in
    dirty)
        setup 'LEAF_TOKEN=secret' image
        if [[ -z $(git -C "$tools" status --porcelain -- ../native) ]]; then echo "  (tree clean: skipped)"; continue; fi
        deploy
        check "refused before any test" "[[ \$(cat $fake/rc) == 1 ]] && grep -q 'differs from HEAD' $fake/out && ! grep -q '== tests' $fake/out"
        ;;
    ok)
        setup 'LEAF_TOKEN= "secret" \r' image
        deploy
        check "deployed" "[[ \$(cat $fake/rc) == 0 ]]"
        check "every route asked with the token unquoted" "[[ \$(grep -c ' secret\$' $fake/asked) == 11 ]]"
        check "the image before kept by id" "[[ \$(cat $fake/home/apps/leaf/previous.image) == sha256:before ]]"
        ;;
    rollback)
        setup "LEAF_TOKEN='secret'" image
        touch "$fake/fail_library"
        deploy
        check "failed" "[[ \$(cat $fake/rc) == 1 ]] && grep -q 'not answering: /v1/library(500)' $fake/out"
        check "the image before put back and started" "grep -q 'docker tag sha256:before leaf-server:local' $fake/docker.log && tail -1 $fake/docker.log | grep -q 'up -d leaf-server'"
        check "the code before put back" "[[ -d $fake/home/apps/leaf/native.failed && ! -e $fake/home/apps/leaf/native.previous ]]"
        ;;
    first)
        setup 'LEAF_TOKEN=secret' none
        touch "$fake/fail_library"
        deploy
        check "failed, saying there was no image before" "[[ \$(cat $fake/rc) == 1 ]] && grep -q 'no server image before' $fake/out"
        check "the new server stopped, nothing tagged" "tail -1 $fake/docker.log | grep -q 'stop leaf-server' && ! grep -q 'docker tag' $fake/docker.log"
        ;;
    esac
    [[ $fails == 0 ]] || { echo "--- output"; tail -15 "$fake/out"; }
done; done
echo "$fails failed"
[[ $fails == 0 ]]
