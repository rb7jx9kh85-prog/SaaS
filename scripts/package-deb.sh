#!/usr/bin/env bash
# Builds the .deb from Theos' staging dir with settings that old dpkg (iPhone OS 3) accepts:
# format 2.0, gzip for both control.tar and data.tar, root:wheel ownership, setuid helper.
set -euo pipefail
STAGE=${1:-.theos/_}
OUT=${2:-packages}
PKG=$(sed -n 's/^Package: //p' control)
VER=$(sed -n 's/^Version: //p' control)
ARCH=$(sed -n 's/^Architecture: //p' control)
ROOT=$(mktemp -d)/pkg

mkdir -p "$ROOT" "$OUT"
cp -a "$STAGE"/. "$ROOT"/ && rm -rf "$ROOT/DEBIAN"
mkdir -p "$ROOT/DEBIAN"
cp layout/DEBIAN/postinst layout/DEBIAN/postrm "$ROOT/DEBIAN/"

# Lower LC_LOAD_DYLIB compatibility versions (see scripts/fix-dylib-compat.py), then re-sign (SHA-1 only).
if [ -z "${LDID:-}" ]; then
    for c in "$(command -v ldid || true)" "${THEOS:-}/toolchain/linux/iphone/bin/ldid" "${THEOS:-}/bin/ldid" "${THEOS:-}/toolchain/linux/host/bin/ldid"; do
        [ -n "$c" ] && [ -x "$c" ] && { LDID=$c; break; }
    done
fi
LDID=${LDID:-ldid}
[ -x "$LDID" ] || { echo "ldid introuvable ($LDID)"; exit 1; }
for B in "$ROOT/Applications/FMRadio3GS.app/FMRadio3GS" "$ROOT/usr/libexec/fmradio3gs/fmradio-helper"; do
    python3 "$(dirname "$0")/fix-dylib-compat.py" "$B"
    "$LDID" -S -Hsha1 "$B"
done

# permissions
find "$ROOT" -type d -exec chmod 755 {} +
find "$ROOT" -type f -exec chmod 644 {} +
chmod 755 "$ROOT/DEBIAN/postinst" "$ROOT/DEBIAN/postrm"
chmod 755 "$ROOT/Applications/FMRadio3GS.app/FMRadio3GS"
chmod 4755 "$ROOT/usr/libexec/fmradio3gs/fmradio-helper"

SIZE=$(du -sk --exclude=DEBIAN "$ROOT" | cut -f1)
{ grep -v '^Installed-Size:' control; } | awk -v s="$SIZE" '/^Description:/ && !d {print "Installed-Size: " s; d=1} {print}' > "$ROOT/DEBIAN/control"

DEB="$OUT/${PKG}_${VER}_${ARCH}.deb"
dpkg-deb --root-owner-group -Zgzip -z9 --deb-format=2.0 -b "$ROOT" "$DEB"
echo "$DEB"
