# État des fonctionnalités — version 0.1.2

Légende : **C** = compilé en CI · **T** = testé automatiquement (CI) · **A** = nécessite un vrai iPhone 3GS.

| Fonctionnalité | C | T | A | Remarques |
|---|---|---|---|---|
| Arithmétique bande FM 87,5–108 MHz (pas 100 kHz, molette) | ✔ | ✔ | — | `core/fm_band.c`, tests hôte |
| Décodeur RDS (PI, PTY, TP/TA, PS 0A/0B, RadioText 2A/2B, jeu de caractères) | ✔ | ✔ | — | prêt, mais aucun bloc RDS réel ne peut encore être lu |
| Trames HCI H4 + liste blanche (refus des commandes constructeur et de HCI_Reset) | ✔ | ✔ | — | `core/hci.c` |
| Analyse des scripts BlueTool (port/débit, refus si ambigu) | ✔ | ✔ | A | syntaxe réelle à confirmer |
| Interface iPod nano (LCD 7 segments, échelle, molette, favoris) | ✔ | — | A | rendu jamais vu sur appareil |
| Favoris (NSUserDefaults) | ✔ | — | A | |
| Diagnostic passif (helper setuid) | ✔ | — | A | |
| Sonde HCI lecture seule (BTServer arrêté/relancé) | ✔ | — | A | opt-in |
| Sonde FM lecture seule (0xFC15, registres 0x00/01/09/0A/0B) | ✔ | ✔ trames | A | **expérimental**, commande non vérifiée sur firmware Apple |
| Test de syntonisation (FM on → fréquence → relecture → FM off) | ✔ | ✔ trames | A | écritures volatiles ; ne prouve pas la réception |
| Journal hexadécimal HCI, traces de lancement (`launch.log`) | ✔ | — | A | |
| Envoi du rapport (fichier USB + e-mail) | ✔ | — | A | |
| Démarrage iPhone OS 3.0 (crt maison, linkedit classique, LC_UNIXTHREAD) | ✔ | statique | A | vérifié par `scripts/verify-deb.sh` (en-têtes Mach-O), pas exécuté |
| Liaison dyld iPhone OS 3 (espace de noms plat, compat. 1.0.0, classes ≤ 3.0) | ✔ | statique | A | corrige le plantage au lancement des 0.1.0/0.1.1 (cause identifiée par analyse du binaire, pas encore confirmée sur l'appareil) |
| Paquet .deb (format 2.0, gzip, root, helper 4755) | ✔ | ✔ | A | |
| Dépôt APT (Packages, .gz, .bz2, Release) | ✔ | ✔ | A | HTTPS GitHub = TLS 1.2 : voir README |
| **Réception FM, recherche, signal, RDS en direct** | ✘ | ✘ | A | **impossible en 0.1.2** : commande FM non vérifiée, aucun registre de signal sourcé |
| **Audio FM / arrière-plan** | ✘ | ✘ | A | aucune route audio FM connue ; pas de multitâche sur iPhone OS 3 |

## Vérifications statiques effectuées par la CI (run 48416054696, vert)

* Toolchain : clang 11.1 (L1ghtmann/llvm-project), SDK iPhoneOS 10.3 (dernier SDK avec stubs armv7),
  cible `armv7-apple-ios3.0`.
* Les deux binaires : `LC_UNIXTHREAD` (pas de `LC_MAIN`), linkedit **classique** (pas de `LC_DYLD_INFO`,
  donc chargeable par le dyld d'iPhone OS 3.0), `LC_VERSION_MIN_IPHONEOS 3.0`, signature ldid,
  `LC_ENCRYPTION_INFO` avec `cryptid 0` (emplacement réservé normal).
* Bibliothèques chargées, toutes présentes dans iPhone OS 3.0 : `libobjc.A`, `libSystem.B`, `libgcc_s.1`,
  Foundation, CoreFoundation, UIKit, CoreGraphics, AudioToolbox, MessageUI (helper : CoreFoundation,
  libSystem, libgcc_s).
* `objc_msgSend_stret` est absent de la section armv7 du `libobjc.tbd` du SDK 10.3 : il est lié en
  « dynamic lookup » (`-Wl,-U`) et résolu au chargement dans le vrai libobjc d'iPhone OS 3.
* Aucune API postérieure à 3.0 (`-Werror=unguarded-availability`), aucun symbole FORTIFY (`__*_chk`).
* Paquet : `debian-binary`, `control.tar.gz`, `data.tar.gz` (gzip), format 2.0, fichiers root:root,
  helper `-rwsr-xr-x`.

Ce qui **n'a pas** pu être vérifié sans appareil : le démarrage effectif (crt maison), le rendu de l'interface,
le comportement réel du helper (scripts BlueTool, IORegistry, sonde HCI).
