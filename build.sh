#!/bin/bash
# Build the kext on macOS. Usage: SDK=/path/to/MacKernelSDK bash build.sh [OUTPUT_DIR]
set -euo pipefail
out=${1:-.}
mkdir -p "$out"
out=$(cd "$out" && pwd -P)
cd "$(dirname "$0")"
: "${SDK:?set it to a checkout of https://github.com/acidanthera/MacKernelSDK}"
name=$(plutil -extract CFBundleName raw Info.plist)
kext="$out/$name.kext"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
flags=(-target x86_64-apple-macos10.15 -mkernel -nostdlibinc -DKERNEL -DKERNEL_PRIVATE -DAPPLE -Os -Wall -Werror
  -Wno-inconsistent-missing-override -isystem "$SDK/Headers")
cat > "$work/info.c" <<C
#include <mach/mach_types.h>
extern kern_return_t _start(kmod_info_t *, void *);
extern kern_return_t _stop(kmod_info_t *, void *);
KMOD_EXPLICIT_DECL(local.ux582.$name, "$(plutil -extract CFBundleVersion raw Info.plist)", _start, _stop)
__private_extern__ kmod_start_func_t *_realmain = 0;
__private_extern__ kmod_stop_func_t *_antimain = 0;
__private_extern__ int _kext_apple_cc = __APPLE_CC__;
C
clang "${flags[@]}" -c "$work/info.c" -o "$work/info.o"
clang++ "${flags[@]}" -std=gnu++17 -fapple-kext -fno-rtti -fno-exceptions -c "$name.cpp" -o "$work/$name.o"
mkdir -p "$kext/Contents/MacOS"
cp Info.plist "$kext/Contents/"
clang++ -target x86_64-apple-macos10.15 -nostdlib -Xlinker -kext -Xlinker -export_dynamic \
  "$work/info.o" "$work/$name.o" -L"$SDK/Library/x86_64" -lkmod -lcc_kext -o "$kext/Contents/MacOS/$name"
codesign -f -s - "$kext"
echo "Built $kext"
