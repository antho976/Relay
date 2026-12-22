#!/usr/bin/env bash
# Build libavex.so for Android into android/app/src/main/jniLibs/<abi>/, for the Gradle shell to
# pack. Relay Code's tools/build-lib.sh, without its server and build-number settings.
#
#   tools/build-lib.sh [abi ...]     abis: arm64-v8a (default) x86_64
#
# Needs a Rust toolchain with the Android standard library. The Arch rust package has none, so it
# uses the official one in $AVEX_RUST (default ~/.local/share/rust-android: rustc, cargo and
# rust-std for x86_64-linux-gnu and aarch64-linux-android from static.rust-lang.org), and the NDK
# under $ANDROID_HOME (default ~/Android/Sdk). Output stays in this workspace's target/.
set -euo pipefail
cd "$(dirname "$0")/.."

RUST="${AVEX_RUST:-$HOME/.local/share/rust-android}"
SDK="${ANDROID_HOME:-$HOME/Android/Sdk}"
NDK="${ANDROID_NDK_HOME:-$(ls -d "$SDK"/ndk/* | sort -V | tail -1)}"
BIN="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin"
API=26
ABIS=("$@"); [ ${#ABIS[@]} -eq 0 ] && ABIS=(arm64-v8a)

for abi in "${ABIS[@]}"; do
  case "$abi" in
    arm64-v8a) triple=aarch64-linux-android ;;
    x86_64)    triple=x86_64-linux-android ;;
    *) echo "unknown abi $abi" >&2; exit 2 ;;
  esac
  var=$(echo "$triple" | tr 'a-z-' 'A-Z_')
  low=${triple//-/_}
  # 16 KB pages (Android 15+ devices): NDKs before r28 link with 4 KB alignment by default.
  env PATH="$RUST/bin:$PATH" \
      "CARGO_TARGET_${var}_LINKER=$BIN/$triple$API-clang" \
      "CC_$low=$BIN/$triple$API-clang" "CXX_$low=$BIN/$triple$API-clang++" "AR_$low=$BIN/llvm-ar" \
      "CARGO_TARGET_${var}_RUSTFLAGS=-C link-arg=-Wl,-z,max-page-size=16384" \
      cargo build --release -p avex-rs --lib --target "$triple"
  mkdir -p "android/app/src/main/jniLibs/$abi"
  cp "target/$triple/release/libavex.so" "android/app/src/main/jniLibs/$abi/"
  ls -la "android/app/src/main/jniLibs/$abi/"
done

# Gradle packs every ABI under jniLibs: a libavex.so left from an earlier run for an ABI not
# built now would ship stale. Remove those (only the library this script makes), and the folder
# when that leaves it empty.
for dir in android/app/src/main/jniLibs/*/; do
  [ -d "$dir" ] || continue
  dir=${dir%/}
  abi=$(basename "$dir")
  keep=false
  for built in "${ABIS[@]}"; do [ "$built" = "$abi" ] && keep=true; done
  if ! $keep && [ -f "$dir/libavex.so" ]; then
    echo "removing stale $dir/libavex.so (not built in this run)"
    rm -f "$dir/libavex.so"
    rmdir "$dir" 2>/dev/null || true
  fi
done
