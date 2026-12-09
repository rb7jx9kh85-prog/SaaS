# FM Radio 3GS

Application native Objective-C pour **iPhone 3GS jailbreaké sous iPhone OS 3.0 – 3.1.3** (armv7) qui
reproduit la radio FM de l'iPod nano (2009) et **diagnostique** le récepteur FM intégré au Broadcom BCM4325.

> **État honnête (0.1.0)** : l'interface et le diagnostic matériel sont compilés et empaquetés ; la **réception
> FM réelle n'est pas encore possible**. Aucune commande FM du BCM4325 n'a pu être vérifiée dans une source
> primaire, et le raccordement de l'antenne et de la sortie audio FM dans le 3GS est inconnu. L'application ne
> simule ni station, ni signal, ni son : elle affiche la raison technique. Détails : [docs/RESEARCH.md](docs/RESEARCH.md),
> [docs/STATUS.md](docs/STATUS.md).

## Dépôt (Melder / Cydia)

* URL : `https://rb7jx9kh85-prog.github.io/SaaS/` (dépôt APT plat : `Packages`, `Packages.gz`, `Packages.bz2`, `Release`).
* **Compatibilité TLS** : GitHub Pages impose HTTPS/TLS 1.2. iPhone OS 3 (CFNetwork, Cydia d'origine) ne gère
  que SSL 3/TLS 1.0. Cette URL ne fonctionne donc qu'avec un client embarquant une pile TLS moderne. Sinon :
  installation manuelle du `.deb` (`dpkg -i`) ou miroir HTTP (domaine personnel sans « Enforce HTTPS », ou
  serveur local). Voir `site/install.html`.

## Paquet

| Champ | Valeur |
|---|---|
| Package | `com.legacyfm.radio3gs` |
| Name | FM Radio 3GS |
| Version | 0.1.0 |
| Architecture | iphoneos-arm |
| Section | Multimedia |
| Contenu | `/Applications/FMRadio3GS.app`, `/usr/libexec/fmradio3gs/fmradio-helper` (setuid root, liste blanche) |

Pas de dépendance déclarée (le paquet virtuel `firmware` n'existe pas forcément hors Cydia) ; l'app vérifie
elle-même l'appareil.

## Arborescence

```
core/      C portable : bande FM, décodeur RDS, trames HCI + liste blanche, lecture des scripts BlueTool
helper/    outil root : diagnostic passif, sonde HCI en lecture seule
src/       application UIKit (MRC, API iPhone OS 3.0) + crt de démarrage pour iOS < 6
tests/     tests unitaires hôte du cœur C
scripts/   installation Theos (CI), empaquetage .deb, vérifications, génération du dépôt, icônes
site/      page d'accueil du dépôt, installation, description (depiction)
```

## Compilation

GitHub Actions (`.github/workflows/build.yml`) : tests du cœur → Theos + toolchain Linux (L1ghtmann) + SDK
armv7 (theos/sdks) → `make stage` → `scripts/package-deb.sh` → `scripts/verify-deb.sh` (structure du paquet,
en-têtes Mach-O : armv7, `LC_UNIXTHREAD`, version minimale 3.0, signature ldid) → publication GitHub Pages.

Localement : `make -C tests check` puis, avec Theos installé, `make stage && scripts/package-deb.sh`.

Points de compatibilité iPhone OS 3 :
* `-Werror=unguarded-availability` : toute API postérieure à iPhone OS 3.0 casse la compilation.
* Pas d'ARC, de blocks, de GCD ni de littéraux Objective-C.
* Démarrage : les SDK récents n'ont plus de `crt1.o` pour iOS < 6 ; `src/crt/ios3_crt.S` le remplace
  (`start`, `dyld_stub_binding_helper`, sections `__dyld` et `__program_vars`, d'après Csu d'Apple).
* `.deb` en gzip (le dpkg d'iPhone OS 3 ne lit ni xz ni zstd).
