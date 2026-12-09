# État des fonctionnalités — version 0.1.0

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
| Envoi du rapport (fichier USB + e-mail) | ✔ | — | A | |
| Démarrage iPhone OS 3.0 (crt maison, linkedit classique, LC_UNIXTHREAD) | ✔ | statique | A | vérifié par `scripts/verify-deb.sh` (en-têtes Mach-O), pas exécuté |
| Paquet .deb (format 2.0, gzip, root, helper 4755) | ✔ | ✔ | A | |
| Dépôt APT (Packages, .gz, .bz2, Release) | ✔ | ✔ | A | HTTPS GitHub = TLS 1.2 : voir README |
| **Réception FM, recherche, signal, RDS en direct** | ✘ | ✘ | A | **impossible en 0.1.0** : aucune commande FM vérifiée |
| **Audio FM / arrière-plan** | ✘ | ✘ | A | aucune route audio FM connue ; pas de multitâche sur iPhone OS 3 |
