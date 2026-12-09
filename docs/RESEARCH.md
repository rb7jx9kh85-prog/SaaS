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

## 2. Non vérifié (donc **non embarqué** dans l'application)

* **Commandes FM par HCI constructeur.** Des sources secondaires (forums) évoquent un accès aux registres FM
  par une commande HCI constructeur (OGF 0x3F) sur BCM4329. Aucune source primaire (code source publié,
  documentation Broadcom) n'a pu être consultée pour confirmer opcode, format et sémantique pour le **BCM4325**.
  Le code refuse donc toute commande constructeur (`core/hci.c`, test unitaire dédié).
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

## 4. Ce que fait la version 0.1.0

* **Diagnostic passif** (aucune écriture matérielle) : modèle (`hw.machine`), version d'iPhone OS, processus
  BTServer/BlueTool, fichiers et lignes pertinentes de `/etc/bluetool`, nœuds `/dev` liés au Bluetooth/UART,
  IORegistry (plans IODeviceTree et IOService), route audio, état Bluetooth.
* **Sonde HCI facultative** (confirmation explicite) : `launchctl unload` de BTServer **sans `-w`** (rien de
  persistant), ouverture de l'UART **seulement** si port et débit sont non ambigus et que le débit actuel du port
  correspond, envoi de `Read_Local_Version_Information` et `Read_Local_Supported_Features`, puis `launchctl load`.
* **Aucune** écriture NOR, baseband, firmware, ni commande constructeur.

## 5. Étapes suivantes (après un premier rapport d'appareil)

1. Récupérer `diagnostic.txt` (sonde HCI comprise) d'un vrai 3GS.
2. Obtenir une source primaire des commandes FM Broadcom (code publié par Broadcom/Android pour BCM4325/4329)
   et la citer dans le code avant toute activation.
3. Ajouter une étape « mise sous tension FM + lecture RSSI » derrière un nouvel interrupteur explicite, puis RDS
   (le décodeur RDS est déjà écrit et testé : `core/rds.c`).
4. Étudier le routage audio (PCM → codec) seulement si un signal est mesuré.
