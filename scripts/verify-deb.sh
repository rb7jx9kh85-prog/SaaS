#!/usr/bin/env bash
# Static checks of the package and its Mach-O binaries (what CI can verify without a device).
set -euo pipefail
DEB=$1
W=$(mktemp -d)
fail() { echo "ERREUR: $*"; exit 1; }

echo "== archive ar"; cp "$DEB" "$W/p.deb"; (cd "$W" && ar x p.deb)
ar t "$DEB"
[ "$(ar t "$DEB" | tr '\n' ' ')" = "debian-binary control.tar.gz data.tar.gz " ] || fail "membres ar inattendus (gzip requis par dpkg d'iPhone OS 3)"
[ "$(cat "$W/debian-binary")" = "2.0" ] || fail "format deb != 2.0"

echo "== control"; dpkg-deb -f "$DEB"
for f in Package Name Version Architecture Section; do dpkg-deb -f "$DEB" "$f" | grep -q . || fail "champ $f manquant"; done
[ "$(dpkg-deb -f "$DEB" Package)" = com.legacyfm.radio3gs ] || fail Package
[ "$(dpkg-deb -f "$DEB" Architecture)" = iphoneos-arm ] || fail Architecture

echo "== contenu"; dpkg-deb -c "$DEB"
dpkg-deb -c "$DEB" | grep -q '^-rwsr-xr-x root/root .* ./usr/libexec/fmradio3gs/fmradio-helper$' || fail "helper non setuid root"
dpkg-deb -c "$DEB" | grep -q '^-rwxr-xr-x root/root .* ./Applications/FMRadio3GS.app/FMRadio3GS$' || fail "exécutable app"
for f in Info.plist Icon.png Icon-Small.png Default.png; do
    dpkg-deb -c "$DEB" | grep -q "./Applications/FMRadio3GS.app/$f\$" || fail "ressource $f manquante"
done

mkdir -p "$W/root"; dpkg-deb -x "$DEB" "$W/root"
for B in "$W/root/Applications/FMRadio3GS.app/FMRadio3GS" "$W/root/usr/libexec/fmradio3gs/fmradio-helper"; do
    echo "== Mach-O: ${B#$W/root}"
    H=$(llvm-objdump --macho --private-headers "$B")
    echo "$H" | grep -E 'magic|cmd LC_|version|sdk' | sed 's/^ */  /' | sort | uniq -c
    echo "$H" | grep -q 'ARM *V7' || echo "$H" | grep -Eq 'cputype +12' || fail "pas armv7"
    echo "$H" | grep -q 'cmd LC_MAIN' && fail "LC_MAIN présent (nécessite iOS 6)"
    echo "$H" | grep -q 'cmd LC_UNIXTHREAD' || fail "LC_UNIXTHREAD absent"
    echo "$H" | grep -q 'cmd LC_CODE_SIGNATURE' || fail "pas de signature (ldid -S)"
    # ld64 always emits an LC_ENCRYPTION_INFO placeholder for iOS executables; only cryptid != 0 matters.
    if echo "$H" | grep -A5 'cmd LC_ENCRYPTION_INFO' | grep -Eq 'cryptid +[1-9]'; then fail "binaire chiffré"; fi
    if echo "$H" | grep -q 'cmd LC_DYLD_INFO'; then echo "  NOTE: LC_DYLD_INFO présent => iPhone OS 3.1 minimum"; else echo "  OK: linkedit classique (compatible iPhone OS 3.0)"; fi
    echo "$H" | grep -A3 'LC_VERSION_MIN_IPHONEOS' | grep -q 'version 3.0' || fail "version minimale != 3.0"
    echo "  -- bibliothèques"; llvm-objdump --macho --dylibs-used "$B" | tail -n +2
    echo "  -- symboles importés"; llvm-nm -u "$B" | tr '\n' ' '; echo
done
echo "OK: paquet vérifié"
