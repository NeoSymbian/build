#!/bin/sh
# SPDX-License-Identifier: Apache-2.0
# apps.sh -- `neo apps`: NeoSymbian's Rust apps for rust/ (exes.txt, the staticlibs, npk.toml, icons/), built from
# their repos the way neoui's virt-taps CI does (docs apps/store-system-apps.md, ST16). Runs inside the build image
# (neo starts it); rustup, cargo and the clones are kept in .apps/ (gitignored) between runs.
#
#   <REPO>_REF=branch   build that branch instead of main (NEOUI_REF, PHONE_REF, ..., BROWSER_REF, STORE_REF)
#   STORE_SRC=dir       clone the store from this git repo instead of GitHub (it is private until NS18 publishes it)
#   APPS="neoui phone"  only these repos (default: all of them; mesa = NeoSymbian/mesa at its sources.lock pin, from src/mesa)
set -eu
HERE=$(cd "$(dirname "$0")/.." && pwd)
WORK=$HERE/.apps
RUST=$HERE/rust
VOL=${VOL:-/vol}	# the build volume (read-only): the device headers for the browser's C deps
export CARGO_HOME=$WORK/cargo RUSTUP_HOME=$WORK/rustup HOME=$WORK/home
export PATH=$CARGO_HOME/bin:$PATH
mkdir -p "$WORK/src" "$HOME" "$RUST/icons"

[ -x "$CARGO_HOME/bin/rustup" ] || curl -fsSL https://sh.rustup.rs | sh -s -- -y -q --no-modify-path --default-toolchain none
[ -x "$CARGO_HOME/bin/resvg" ] || cargo +stable install -q --locked resvg 2>/dev/null \
	|| { rustup -q toolchain install stable --profile minimal && cargo +stable install -q --locked resvg; }

clone() {	# clone REPO: $WORK/src/REPO at REPO_REF (default main), fresh each run
	ref=$(eval "echo \${$(echo "$1" | tr a-z A-Z)_REF:-main}")
	rm -rf "$WORK/src/$1"
	# whole history, blobs on demand: npk_stamp's build number is the commit count
	git clone -q --filter=blob:none --branch "$ref" "${2:-https://github.com/NeoSymbian/$1.git}" "$WORK/src/$1"
	git -C "$WORK/src/$1" remote set-url origin "https://github.com/NeoSymbian/$1.git"
	echo "== $1 $ref $(git -C "$WORK/src/$1" rev-parse --short HEAD)"
}

take() {	# take DIR TARGETDIR [REGEX]: the built staticlibs of DIR/exes.txt's lines (matching REGEX) into rust/
	grep -E "^[A-Z0-9_]+\.EXE[[:space:]]" "$1/exes.txt" | grep -E "${3:-.}" | while read -r exe uid lib rest; do
		if [ -f "$2/$lib" ]; then
			cp "$2/$lib" "$RUST/" && echo "$exe $uid $lib $rest" >> "$RUST/exes.txt" && echo "   $exe"
		else
			echo "   $exe: no $lib (not built), left out"
		fi
	done
	[ ! -f "$1/npk.toml" ] || python3 -I "$HERE/tools/npk_stamp.py" "$1/npk.toml" >> "$RUST/npk.toml"
}

: > "$RUST/exes.txt"; : > "$RUST/npk.toml"; failed=""
REL=target/armv8a-neosymbian-eabi/release
for repo in ${APPS:-neoui phone files datetime neoterm legacy browser store mesa}; do
	start=$(date +%s)
	case $repo in
	store)	clone store "${STORE_SRC:-}" ;;
	mesa)	[ -d "$WORK/src/browser" ] || clone browser ;;	# mesa itself is pinned: src/mesa (sources.lock, neo fetch)
	*)	clone "$repo" ;;
	esac
	src=$WORK/src/$repo
	case $repo in
	legacy)	(cd "$src/classic" && rustup -q toolchain install && cargo arm) && take "$src/classic" "$src/classic/$REL" \
			|| failed="$failed $repo" ;;
	browser)
		# NEOWEB (no_std, the browser's UI) and STOREGET (std: NeoStore's HTTPS, in the store package)
		(cd "$src/symbian" && rustup -q toolchain install && cargo arm -p neoweb) && take "$src/symbian" "$src/symbian/$REL" '^NEOWEB\.EXE' \
			|| failed="$failed browser"
		sh "$HERE/tools/apps-std.sh" "$src" && take "$src/std" "$src/std/target/armv8a-symbian-eabi/release" '^STOREGET\.EXE' \
			|| failed="$failed storeget" ;;
	mesa)
		# NEOGL and NEOGLES (docs hardware/gpu-mesa.md GL1, GL2): Mesa's freedreno + GLES as static archives, with the
		# browser's C SDK and C++ runtime and the kernel's neo_gpu.h (neo mounts KERNEL)
		[ -f "$HERE/src/mesa/neosymbian/build.sh" ] || { echo "   no src/mesa: neo fetch first"; failed="$failed mesa"; continue; }
		(SRC=$WORK/src/browser; . "$HERE/tools/apps-sdk.sh"
			NEOSYMBIAN_BROWSER=$SRC BUILDTYPE=minsize STRIP=1 JOBS=$(nproc) sh "$HERE/src/mesa/neosymbian/build.sh" "$WORK/mesa") \
			&& take "$HERE/src/mesa/neosymbian" "$WORK/mesa/neosymbian" || failed="$failed mesa" ;;
	*)	(cd "$src/symbian" && rustup -q toolchain install && cargo arm --workspace) && take "$src/symbian" "$src/symbian/$REL" \
			|| failed="$failed $repo" ;;
	esac
	echo "   $(( $(date +%s) - start )) s"
done

# the listings' icons (NS18): neoui's launcher SVGs at the store's 512x512, for the keys exes.txt packages
icons=$WORK/src/neoui/ui/icons/apps
for key in $(sed -n 's/.*npk=\([a-z0-9_.-]*\).*/\1/p' "$RUST/exes.txt"); do
	case $key in kit) svg=menu ;; terminal) svg=devtools ;; classic) svg=legacy ;; dtsrv) svg=clock ;; *) svg=$key ;; esac
	if [ -f "$icons/$svg.svg" ]; then
		resvg -w 512 -h 512 "$icons/$svg.svg" "$RUST/icons/$key.png"
	else
		echo "icon: no $svg.svg for $key"
	fi
done
echo "rust/: $(grep -c . "$RUST/exes.txt") EXEs, $(grep -c '^\[' "$RUST/npk.toml") packages, $(ls "$RUST/icons" | wc -l) icons"
[ -z "$failed" ] || { echo "neo apps: failed:$failed" >&2; exit 1; }
