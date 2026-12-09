# Investigation matérielle — FM sur iPhone 3GS (BCM4325)

Ce document distingue **ce qui est établi par une source**, **ce qui est plausible mais non vérifié**
et **ce qui reste inconnu**. Aucune fonctionnalité n'est supposée exploitable du seul fait qu'elle existe
dans la puce.

## 1. Ce qui est établi

| Fait | Source |
|---|---|
| Le BCM4325 réunit Wi-Fi 802.11a/b/g, Bluetooth 2.1+EDR et un **récepteur FM** sur une seule puce (65 nm). | Annonce Broadcom / presse 2007 ([The Register](https://www.theregister.com/2007/02/02/broadcom_samples_bcm4325/), [Electronic Design](https://www.electronicdesign.com/technologies/communications/article/21759188/broadcom-delivers-first-single-chip-wi-fi-bluetooth-and-fm-combo)) |
| Le BCM4325 équipe l'iPhone 3GS (et l'iPod touch 2G). | [The iPhone Wiki — BCM4325](https://theiphonewiki.com/wiki/BCM4325), [iFixit](https://ifixit.com/Teardown/edit/1158/6203) |
| Apple n'a **jamais activé** la radio FM ; l'iPhone Wiki la décrit comme « non encore activée ». Commande FM via l'UART/I²C du Bluetooth, audio numérique via I²S/PCM. | [The iPhone Wiki](https://theiphonewiki.com/wiki/BCM4325) (résumé de recherche ; page non consultable directement depuis l'environnement de build) |
| Sur un téléphone voisin (Nexus One, BCM4329), la présence des composants externes de l'antenne FM sur la carte était elle-même incertaine ; les essais rapportés utilisaient le câble des écouteurs comme antenne. | [XDA — BCM4329 FM](https://xdaforums.com/t/fm-transmitter-receiver-broadcom-bcm4329ekubg.697983/), [XDA — FM Radio ?](https://xdaforums.com/t/q-fm-radio.1314191/) |
| Le transport HCI UART (H4) et les commandes `Read_Local_Version_Information` (0x1001), `Read_Local_Supported_Features` (0x1003) sont normalisés. | Bluetooth Core Specification, Vol 4 Part A et Vol 2 Part E |
| Les puces combo Broadcom exigent le chargement d'un « mini-driver » / fichier `.hcd` au démarrage ; sans lui, les commandes constructeur peuvent ne pas répondre. | Fil LKML sur l'initialisation BCM (voir [lore.kernel.org](https://lore.kernel.org/all/575FD5FB.4000404@intel.com/T/)) |

### Apports du dossier « BCM4325 — iPhone 3GS » fourni par l'utilisateur (décembre 2026)

* La fiche technique Broadcom 4325-DS04-R renvoie à deux documents qui contiennent les commandes FM :
  **4325-QSG100-X** (*FM_RDS Block Setup Quick Start Guide*) et **4325-AN400-X** (*FM Command and Control
  Specification*). Aucun des deux n'a été trouvé publiquement ; ils semblent réservés aux clients sous NDA.
* Les fiches de puces Broadcom plus récentes de la même famille (BCM4329, BCM43303, publiées par Cypress)
  indiquent que le sous-système FM se commande **par l'interface HCI Bluetooth** (commandes constructeur),
  ce qui conforte l'approche UART/HCI du helper — sans donner les opcodes du BCM4325.
* Le dossier recommande de ne jamais envoyer `HCI_Reset` à un contrôleur exploité par iPhone OS : c'est déjà
  le cas (la liste blanche de `core/hci.c` le refuse, test unitaire à l'appui).

### Apports du second message de l'utilisateur (décembre 2026) — non consultés directement

L'utilisateur rapporte (sources non consultables depuis l'environnement de build, réseau restreint) :
* fiche Broadcom **4325-DS04-R** (30 juin 2009) : FM 76–108 MHz, stéréo, RDS/RBDS, contrôle **par HCI ou
  BSC/I²C**, sortie I²S/PCM (48 kHz) ou DAC stéréo 16 bits, alimentation FM indépendante ;
* rétro-ingénierie Android (journal « AOTR », janvier 2011 ; projet AndroidFM de Mike Reid) : commande
  constructeur **OGF 0x3F / OCF 0x15 (0xFC15)**, écriture `reg, 0x00, valeur`, lecture `reg, 0x01, longueur`,
  registres 0x00 (système FM/RDS), 0x01 (contrôle), 0x09 (mode recherche/syntonisation, 0x01 = preset),
  0x0A/0x0B (fréquence = kHz − 64000, petit-boutiste) ;
* The Apple Wiki : UART Bluetooth du 3GS = `/dev/uart.bluetooth`.

Recoupement : le pilote Linux `radio-bcm2048` (puce sœur) utilise la même carte pour 0x00 (`FM_ON` = 0x01),
0x01, 0x09, 0x0A/0x0B et le même décalage de 64 MHz. Cela rend la piste crédible, **sans la vérifier pour le
firmware Apple** : c'est exactement ce que la sonde FM de la 0.1.2 permet de trancher sur l'appareil.

## 2. Non vérifié (embarqué en 0.1.2 uniquement derrière des sondes explicites)

* **Commande FM 0xFC15.** Issue de rétro-ingénierie sur Android, pas d'un document Broadcom/Apple. En 0.1.2 elle
  n'est construite que par `core/bcm_fm.c`, qui n'accepte que : lecture des registres 0x00, 0x01, 0x09, 0x0A,
  0x0B ; écriture de 0x00 (0x00/0x01), 0x0A/0x0B (fréquence dans 87,5–108 MHz), 0x09 (0x01). Tout le reste
  (autres commandes constructeur, `HCI_Reset`, accès firmware/NVRAM) reste refusé (tests unitaires).
* **Format de la réponse de 0xFC15** : seul l'octet de statut HCI est standard ; « valeur = dernier octet » est
  une hypothèse, d'où le journal hexadécimal complet de chaque échange.
* **Registre de niveau de signal (RSSI)** et **routage audio FM** : aucune source fournie ; non implémentés.
* **Carte des registres FM.** Le pilote Linux `radio-bcm2048` (BCM2048, puce BT/FM voisine, en I²C) documente
  des registres (`BCM2048_I2C_FM_RDS_SYSTEM` = 0x00, bits `FM_ON` = 0x01, `RDS_ON` = 0x02, `FM_CTRL` = 0x01…),
  mais rien ne prouve que le BCM4325 utilise la même carte ni qu'elle soit atteignable par HCI.
* **Syntaxe des scripts BlueTool** (`/etc/bluetool/*.script`) : non documentée publiquement. Le diagnostic les lit
  en lecture seule et n'en extrait que des candidats (port UART, débit), sans jamais deviner en cas d'ambiguïté.

## 3. Inconnu — nécessite un véritable iPhone 3GS

1. **Antenne** : la broche d'entrée RF FM du BCM4325 est-elle routée (vers le câble écouteurs ou autre) ? Aucun
   schéma public ne l'indique. Sans antenne, aucune réception utile n'est possible même si la commande marche.
2. **Audio** : la sortie FM (analogique ou PCM/I²S) est-elle reliée au codec audio ? Le PCM Bluetooth du 3GS
   sert aux appels Bluetooth (SCO) ; iPhone OS n'expose aucune route audio « FM ». Sans route, on pourrait au mieux
   lire RSSI et RDS, pas écouter.
3. **Accès au contrôleur** : BTServer possède l'UART ; il faut l'arrêter temporairement. Le port et le débit
   exacts proviennent des scripts d'Apple de l'appareil (lus par le diagnostic).
4. **Firmware** : le patch `.hcd` chargé par Apple active-t-il le cœur FM ?

## 4. Ce que fait la version 0.1.2 (en plus de la 0.1.0)

* **Correctif de lancement** : liaison en espace de noms plat (le SDK 10.3 place NSArray, NSDate, NSUserDefaults…
  dans CoreFoundation, iPhone OS 3 dans Foundation) et versions de compatibilité des bibliothèques ramenées à
  1.0.0 ; `scripts/verify-deb.sh` refuse désormais un binaire à deux niveaux ou une classe non disponible en 3.0.
* **Sonde FM** (`fmradio-helper fm-probe --confirm`) : identification HCI standard, puis **lecture seule** des
  registres FM. Verdicts possibles : commande acceptée, inconnue du firmware Apple (statut 0x01), refusée, muette.
* **Test de syntonisation** (`fmradio-helper fm-tune --confirm KHZ`) : seulement si la lecture a réussi ; FM
  allumée, fréquence écrite, mode preset, relecture de la fréquence, **FM éteinte** (aussi sur signal), BTServer
  relancé. Aucun son n'est attendu ni annoncé.
* Journal hexadécimal de chaque paquet HCI émis/reçu ; traces de lancement dans
  `/var/mobile/Media/FMRadio3GS/launch.log`.

## 4 bis. Ce que fait la version 0.1.0

* **Diagnostic passif** (aucune écriture matérielle) : modèle (`hw.machine`), version d'iPhone OS, processus
  BTServer/BlueTool, fichiers et lignes pertinentes de `/etc/bluetool`, nœuds `/dev` liés au Bluetooth/UART,
  IORegistry (plans IODeviceTree et IOService), route audio, état Bluetooth.
* **Sonde HCI facultative** (confirmation explicite) : `launchctl unload` de BTServer **sans `-w`** (rien de
  persistant), ouverture de l'UART **seulement** si port et débit sont non ambigus et que le débit actuel du port
  correspond, envoi de `Read_Local_Version_Information` et `Read_Local_Supported_Features`, puis `launchctl load`.
* **Aucune** écriture NOR, baseband, firmware, ni commande constructeur.

## 5. Étapes suivantes (après un premier rapport d'appareil)

1. Récupérer `diagnostic.txt` d'un vrai 3GS : sonde HCI, sonde FM, puis test de syntonisation.
2. Si 0xFC15 est accepté et la fréquence relue identique : sourcer le registre RSSI et les registres RDS
   avant de les ajouter à la liste autorisée (le décodeur RDS est déjà écrit et testé : `core/rds.c`).
3. Si 0xFC15 est inconnu (statut 0x01) : le firmware d'Apple n'expose pas le cœur FM par HCI ; reste la voie
   BSC/I²C, dont le câblage sur le 3GS est inconnu.
4. Étudier le routage audio (PCM → codec) seulement si un signal est mesuré.
