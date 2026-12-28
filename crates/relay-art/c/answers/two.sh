#!/usr/bin/env bash
# answers/two.sh <program then> <program now> [names ..]: two programs asked the same recipes on this machine (answers.py's names; `repo` and `quoted` are
# all of them), and what the later one says otherwise. For a machine whose maths is not that of the written answers (libm.sh), and for a change held
# against the commit before it. What the first said lies in target/two/. JOBS= and MINUTES= as answers.py has them. 1: something differs.
set -e
here=$(cd "$(dirname "$0")" && pwd); then=$(realpath "$1"); now=$(realpath "$2"); shift 2
to=$here/../../target/two; rm -rf "$to"; mkdir -p "$to"; cp "$here/answers.py" "$here/quoted.txt" "$to/"
python3 -I "$to/answers.py" write "$then" "$@"
python3 -I "$to/answers.py" hold "$now" "$@"
