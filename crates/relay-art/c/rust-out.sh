#!/usr/bin/env bash
# rust-out.sh: takes the Rust out of the tree (SWITCH.md, step 6): staged, not committed; `git reset --hard` or a revert of the commit brings it back.
# It stays at the tag relay-art-rust, without which nothing is taken out. What of src/ is no Rust stays where it is: texts and scripts
# the C has in it (#embed), and the .wgsl which c/gpu/spirv was made from. tests/c_*.rs stay too: with the key and the Rust's sources laid
# back for as long (`git checkout relay-art-rust -- crates/relay-art/src crates/relay-art/tests`) c/against.sh still compares.
set -e
cd "$(git -C "$(dirname "$0")" rev-parse --show-toplevel)"
tag=${FROM:-relay-art-rust}; git rev-parse -q --verify "$tag^{commit}" > /dev/null || { echo "rust-out: no tag $tag, so the Rust would be nowhere: nothing done"; exit 1; }
git diff --quiet HEAD -- crates/relay-art || { echo "rust-out: something in crates/relay-art is not committed"; exit 1; }
a=crates/relay-art
git ls-files "$a/src" "$a/tests" "$a/Cargo.toml" "$a/Cargo.lock" "$a/build.rs" | grep -E "^$a/(Cargo\.|build\.rs|src/.*\.rs$|tests/([^/]*\.rs$|godot/|room/))" | grep -vE "^$a/tests/c_[^/]*\.rs$" | xargs -d '\n' git rm -q --
echo "rust-out: $(git diff --cached --name-only | wc -l) files out, $(git diff --cached --shortstat)"
