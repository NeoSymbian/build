# SPDX-License-Identifier: Apache-2.0
# apps-sdk.sh -- sourced by apps-std.sh and apps.sh (mesa), inside the build image: the browser's C SDK
# (armv8-symbian-gcc and friends, browser's tools/symbian-sdk.sh) in $WORK/sdk, on PATH, NEOSYMBIAN_SDK set.
# Needs SRC (a browser checkout), WORK (.apps) and VOL (the build volume).
# the SDK: the image's Arm GNU toolchain (the version symbian-sdk.sh fetches on a Mac) and the volume's headers
SDK=$WORK/sdk
mkdir -p "$SDK/epoc32/include" "$SDK/epoc32/def"
[ -e "$SDK/arm-gnu" ] || ln -s /opt/arm-gnu "$SDK/arm-gnu"
cp -R "$VOL/.epoc32/include/." "$SDK/epoc32/include/"
cp "$VOL/toolchain/symbian_gcc_prefix.h" "$SDK/epoc32/include/"
for d in oss.FCL.sf.os.ossrv/genericopenlibs/openenvcore/libc/eabi/libcu.def \
	oss.FCL.sf.os.ossrv/genericopenlibs/openenvcore/libm/eabi/libmu.def \
	oss.FCL.sf.os.ossrv/genericopenlibs/openenvcore/libpthread/eabi/libpthreadu.def \
	oss.FCL.sf.os.kernelhwsrv/kernel/eka/eabi/euseru.def; do
	cp "$VOL/src/$d" "$SDK/epoc32/def/"
done
export NEOSYMBIAN_SDK=$SDK	# symbian-sdk.sh and the build scripts (symbian_cc::sdk_bin) find it here
sh "$SRC/tools/symbian-sdk.sh" >/dev/null
export PATH=$SDK/bin:$PATH
