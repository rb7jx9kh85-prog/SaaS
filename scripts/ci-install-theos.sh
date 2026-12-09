#!/usr/bin/env bash
# Installs Theos, the Linux iOS toolchain and an SDK that still contains armv7 stubs.
set -euo pipefail
: "${THEOS:?THEOS must be set}"

if [ ! -f "$THEOS/makefiles/common.mk" ]; then
    git clone --recursive --depth 1 https://github.com/theos/theos.git "$THEOS"
fi

if [ ! -x "$THEOS/toolchain/linux/iphone/bin/clang" ]; then
    mkdir -p "$THEOS/toolchain"
    curl -fsSL --retry 3 "https://github.com/L1ghtmann/llvm-project/releases/latest/download/iOSToolchain-$(uname -m).tar.xz" \
        | tar -xJf - -C "$THEOS/toolchain/"
fi

if ! ls -d "$THEOS"/sdks/iPhoneOS*.sdk >/dev/null 2>&1; then
    tmp=$(mktemp -d)
    git clone --depth 1 --filter=blob:none --sparse https://github.com/theos/sdks.git "$tmp/sdks"
    # 32-bit (armv7) stubs disappeared with iOS 11: use the newest SDK that still has them.
    for v in 10.3 9.3 10.2 9.2; do
        (cd "$tmp/sdks" && git sparse-checkout set "iPhoneOS$v.sdk")
        if [ -d "$tmp/sdks/iPhoneOS$v.sdk" ]; then
            mkdir -p "$THEOS/sdks"
            mv "$tmp/sdks/iPhoneOS$v.sdk" "$THEOS/sdks/"
            break
        fi
    done
    rm -rf "$tmp"
fi

echo "toolchain:"; ls "$THEOS/toolchain/linux/iphone/bin" | tr '\n' ' '; echo
"$THEOS/toolchain/linux/iphone/bin/clang" --version | head -1
echo "sdks:"; ls "$THEOS/sdks"
grep -m1 -A1 'archs' "$THEOS"/sdks/iPhoneOS*.sdk/usr/lib/libSystem.tbd || true
