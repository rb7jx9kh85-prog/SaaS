#!/usr/bin/env bash
# Generates a flat APT repository (Cydia/Melder style: "deb URL ./") for GitHub Pages.
# usage: build-repo.sh <dir-with-debs> <output-dir> <public-url>
set -euo pipefail
DEBS=$1; OUT=$2; URL=${3%/}
rm -rf "$OUT"; mkdir -p "$OUT/debs"
cp -r site/. "$OUT/"
cp "$DEBS"/*.deb "$OUT/debs/"
touch "$OUT/.nojekyll"

# Keep the versions already published (if the site exists), so older releases stay installable.
if curl -fsSL --max-time 20 "$URL/Packages" -o /tmp/old-Packages 2>/dev/null; then
    sed -n 's/^Filename: //p' /tmp/old-Packages | while read -r f; do
        [ -f "$OUT/$f" ] || curl -fsSL --max-time 60 "$URL/$f" -o "$OUT/$f" || rm -f "$OUT/$f"
    done
fi

cd "$OUT"
dpkg-scanpackages -m debs /dev/null > Packages 2>/dev/null
gzip -9nc Packages > Packages.gz
bzip2 -9c Packages > Packages.bz2
{
    echo "Origin: LegacyFM"
    echo "Label: LegacyFM (iPhone OS 3)"
    echo "Suite: stable"
    echo "Version: 1.0"
    echo "Codename: legacyfm"
    echo "Architectures: iphoneos-arm"
    echo "Components: main"
    echo "Description: FM Radio 3GS - depot pour iPhone 3GS jailbreake (iPhone OS 3)"
    echo "Date: $(LC_ALL=C date -u '+%a, %d %b %Y %H:%M:%S UTC')"
    for algo in MD5Sum:md5sum SHA1:sha1sum SHA256:sha256sum; do
        echo "${algo%%:*}:"
        for f in Packages Packages.gz Packages.bz2; do
            printf ' %s %s %s\n' "$(${algo##*:} "$f" | cut -d' ' -f1)" "$(stat -c %s "$f")" "$f"
        done
    done
} > Release

# version list for the home page
LIST=$(awk '/^Package:/{p=$2} /^Version:/{v=$2} /^Filename:/{printf "<li><a href=\"%s\">%s %s</a></li>", $2, p, v}' Packages)
sed -i "s#<!--PACKAGES-->#${LIST}#; s#@REPO_URL@#${URL}/#g" index.html
sed -i "s#@REPO_URL@#${URL}/#g" depictions/com.legacyfm.radio3gs/index.html
echo "== Packages"; cat Packages
echo "== Release"; cat Release
