#!/usr/bin/env bash
# Static checks of the package and its Mach-O binaries (what CI can verify without a device).
set -euo pipefail
DEB=$1
W=$(mktemp -d)
fail() { echo "ERREUR: $*"; exit 1; }
# Classes available since iPhone OS 2.0 (MFMailComposeViewController: 3.0), per Apple's API reference.
IOS3_CLASSES="NSObject NSArray NSMutableArray NSDictionary NSMutableDictionary NSString NSMutableString NSNumber
 NSData NSMutableData NSDate NSAutoreleasePool NSFileManager NSNotificationCenter NSUserDefaults NSTimer NSRunLoop
 NSThread NSBundle UIView UIViewController UIWindow UIColor UIFont UIButton UIScreen UIDevice UIAlertView
 UIActivityIndicatorView UIBarButtonItem UINavigationController UITableViewCell UITableViewController UITableView
 UITextView UIToolbar UIActionSheet UILabel UIImage UIImageView UIApplication MFMailComposeViewController"
IOS3_CLASSES=$(echo $IOS3_CLASSES)

echo "== archive ar"; cp "$DEB" "$W/p.deb"; (cd "$W" && ar x p.deb)
ar t "$DEB"
[ "$(ar t "$DEB" | tr '\n' ' ')" = "debian-binary control.tar.gz data.tar.gz " ] || fail "membres ar inattendus (gzip requis par dpkg d'iPhone OS 3)"
[ "$(cat "$W/debian-binary")" = "2.0" ] || fail "format deb != 2.0"

echo "== control"; dpkg-deb -f "$DEB"
for f in Package Name Version Architecture Section; do dpkg-deb -f "$DEB" "$f" | grep -q . || fail "champ $f manquant"; done
[ "$(dpkg-deb -f "$DEB" Package)" = com.legacyfm.radio3gs ] || fail Package
[ "$(dpkg-deb -f "$DEB" Architecture)" = iphoneos-arm ] || fail Architecture

echo "== contenu"; LIST=$(dpkg-deb -c "$DEB"); echo "$LIST"
echo "$LIST" | grep -q '^-rwsr-xr-x root/root .* ./usr/libexec/fmradio3gs/fmradio-helper$' || fail "helper non setuid root"
echo "$LIST" | grep -q '^-rwxr-xr-x root/root .* ./Applications/FMRadio3GS.app/FMRadio3GS$' || fail "exécutable app"
for f in Info.plist Icon.png Icon-Small.png Default.png; do
    echo "$LIST" | grep -q "./Applications/FMRadio3GS.app/$f\$" || fail "ressource $f manquante"
done

mkdir -p "$W/root"; dpkg-deb -x "$DEB" "$W/root"
for B in "$W/root/Applications/FMRadio3GS.app/FMRadio3GS" "$W/root/usr/libexec/fmradio3gs/fmradio-helper"; do
    echo "== Mach-O: ${B#$W/root}"
    H=$(llvm-objdump --macho --private-headers "$B")
    echo "$H" | grep -E 'magic|cmd LC_|version|sdk' | sed 's/^ */  /' | sort | uniq -c
    echo "$H" | grep -q 'ARM *V7' || echo "$H" | grep -Eq 'cputype +12' || fail "pas armv7"
    echo "$H" | grep -q 'cmd LC_MAIN' && fail "LC_MAIN présent (nécessite iOS 6)"
    echo "$H" | grep -q 'cmd LC_UNIXTHREAD' || fail "LC_UNIXTHREAD absent"
    FLAGS=$(llvm-readobj --file-headers "$B" | sed -n '/Flags \[/,/\]/p')
    echo "$FLAGS" | grep -q MH_TWOLEVEL && fail "espace de noms à deux niveaux: dyld d'iPhone OS 3 chercherait NSArray & co dans CoreFoundation (plantage au lancement)"
    echo "$H" | grep -A4 'cmd LC_LOAD_DYLIB' | grep 'compatibility version' | grep -vq 'compatibility version 1\.0\.0' \
        && fail "version de compatibilité > 1.0.0 dans un LC_LOAD_DYLIB (scripts/fix-dylib-compat.py non appliqué)"
    echo "  en-tête: $(llvm-readobj --file-headers "$B" | sed -n '/Flags \[/,/\]/p' | tr -s ' \n' ' ')"
    echo "$H" | grep -q 'cmd LC_CODE_SIGNATURE' || fail "pas de signature (ldid -S)"
    # ld64 always emits an LC_ENCRYPTION_INFO placeholder for iOS executables; only cryptid != 0 matters.
    if echo "$H" | grep -A5 'cmd LC_ENCRYPTION_INFO' | grep -Eq 'cryptid +[1-9]'; then fail "binaire chiffré"; fi
    if echo "$H" | grep -q 'cmd LC_DYLD_INFO'; then echo "  NOTE: LC_DYLD_INFO présent => iPhone OS 3.1 minimum"; else echo "  OK: linkedit classique (compatible iPhone OS 3.0)"; fi
    echo "$H" | grep -A3 'LC_VERSION_MIN_IPHONEOS' | grep -q 'version 3.0' || fail "version minimale != 3.0"
    echo "  -- bibliothèques chargées (doivent exister sur iPhone OS 3)"
    echo "$H" | grep -A2 'cmd LC_LOAD_DYLIB' | sed -n 's/^ *name \([^ ]*\).*/    \1/p'
    echo "$H" | grep -A2 'cmd LC_LOAD_DYLIB' | sed -n 's/^ *name \([^ ]*\).*/\1/p' | while read -r lib; do
        case "$lib" in
            /usr/lib/libSystem.B.dylib|/usr/lib/libobjc.A.dylib|/usr/lib/libgcc_s.1.dylib) ;;
            /System/Library/Frameworks/{UIKit,Foundation,CoreFoundation,CoreGraphics,AudioToolbox,MessageUI}.framework/*) ;;
            /System/Library/Frameworks/UIKit.framework/UIKit|/System/Library/Frameworks/Foundation.framework/Foundation) ;;
            /System/Library/Frameworks/CoreFoundation.framework/CoreFoundation|/System/Library/Frameworks/CoreGraphics.framework/CoreGraphics) ;;
            /System/Library/Frameworks/AudioToolbox.framework/AudioToolbox|/System/Library/Frameworks/MessageUI.framework/MessageUI) ;;
            *) fail "bibliothèque non garantie sur iPhone OS 3.0: $lib" ;;
        esac
    done
    llvm-nm -u "$B" | grep -q '___.*_chk$' && fail "symboles FORTIFY (__*_chk) importés"
    # Every Objective-C class referenced must exist on iPhone OS 3.0.
    for c in $(llvm-nm -u "$B" | sed -n 's/^_OBJC_\(META\)\{0,1\}CLASS_\$_//p' | sort -u); do
        case " $IOS3_CLASSES " in *" $c "*) ;; *) fail "classe Objective-C non vérifiée pour iPhone OS 3.0: $c" ;; esac
    done
    echo "  -- symboles importés"; llvm-nm -u "$B" | tr '\n' ' '; echo
done
echo "OK: paquet vérifié"
