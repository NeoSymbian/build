#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# apps-std.sh BROWSER_CHECKOUT -- STOREGET.EXE (NeoStore's HTTPS, std Rust) for `neo apps`, inside the build image:
# the `neosymbian` toolchain (the pinned nightly + NeoSymbian/rust's library/, as browser's
# tools/neosymbian-toolchain.sh makes it, without rsync) and the C SDK (browser's tools/symbian-sdk.sh over the image's
# Arm GNU toolchain and the build volume's device headers), then `cargo sym -p storeget` in browser/std.
set -eu
SRC=$(cd "$1" && pwd)
WORK=$(cd "$(dirname "$0")/.." && pwd)/.apps
VOL=${VOL:-/vol}
NIGHTLY=$(sed -n 's/^NIGHTLY=\([^[:space:]]*\).*/\1/p' "$SRC/tools/neosymbian-toolchain.sh")

# the toolchain: NeoSymbian/rust's library/ over the nightly's (its vendored crates and .cargo config kept)
LIB=$WORK/neosymbian-toolchain/lib/rustlib/src/rust/library
if ! rustup run neosymbian rustc -V >/dev/null 2>&1 || [ ! -d "$WORK/rust" ] || [ ! -d "$LIB/backtrace/src" ]; then
	rustup -q toolchain install "$NIGHTLY" --profile minimal --component rust-src
	rm -rf "$WORK/rust" "$WORK/neosymbian-toolchain"
	git clone -q --depth 1 --filter=blob:none --sparse --branch neosymbian https://github.com/NeoSymbian/rust.git "$WORK/rust"
	git -C "$WORK/rust" sparse-checkout set library
	cp -R "$(rustup run "$NIGHTLY" rustc --print sysroot)/." "$WORK/neosymbian-toolchain/"
	find "$LIB" -mindepth 1 -maxdepth 1 ! -name vendor ! -name .cargo ! -name Cargo.lock -exec rm -rf {} +
	cp -R "$WORK/rust/library/." "$LIB/"
	# backtrace is a submodule the sparse clone leaves empty: the nightly's copy (browser's neosymbian-toolchain.sh)
	rm -rf "$LIB/backtrace"
	cp -R "$(rustup run "$NIGHTLY" rustc --print sysroot)/lib/rustlib/src/rust/library/backtrace" "$LIB/backtrace"
	rustup toolchain link neosymbian "$WORK/neosymbian-toolchain"
fi

. "$(dirname "$0")/apps-sdk.sh"

# aws-lc-sys wants CMake; the image has none
if ! command -v cmake >/dev/null; then
	CM=cmake-3.31.6-linux-$(uname -m)
	[ -x "$WORK/$CM/bin/cmake" ] || curl -fsSL "https://github.com/Kitware/CMake/releases/download/v3.31.6/$CM.tar.gz" | tar -xz -C "$WORK"
	export PATH=$WORK/$CM/bin:$PATH
fi

# the workspace narrowed to STOREGET and its C++ shims (webengine's Servo is a path into a fork/ checkout)
cd "$SRC/std"
sed -i 's/^members = .*/members = ["storeget", "cxxrt", "symbian-cc"]/' Cargo.toml
cargo sym -p storeget -Zgit=shallow-deps
