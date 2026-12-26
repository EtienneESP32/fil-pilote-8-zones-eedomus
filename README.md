# Contrôleur fil pilote 8 zones — ESP32-S3 / ESPHome / eedomus / Home Assistant

Carte pour rail DIN qui commande huit zones de chauffage électrique par fil pilote (6 ordres : Confort, Confort -1, Confort -2, Éco, Hors-gel, Arrêt). Contrôleur Waveshare ESP32-S3-ETH-M en Ethernet, sans PoE. Firmware ESPHome, page de commande intégrée, liaison eedomus et API native ESPHome pour Home Assistant.

*8-zone French "fil pilote" (pilot wire) controller for electric heaters, DIN rail, ESP32-S3 with Ethernet, ESPHome firmware. Works with eedomus and Home Assistant (native ESPHome API), and with any home automation system able to send HTTP requests (Jeedom, Domoticz, openHAB, Node-RED…).*

![Carte v4](hardware/kicad_v4/etape4_vue3D.png)

> **Danger : 230 V.** Carte fabriquée en quelques exemplaires et en essai chez l'auteur. Aucune conformité n'est établie. Elle doit être relue par une personne qualifiée avant tout raccordement au secteur.

## La carte v4

**[Schéma, vues, contrôles et fichiers de la carte v4](hardware/kicad_v4/README.md)**

| Étape | État au 26/12/2026 |
|---|---|
| Schéma et PCB | Terminés, DRC et ERC à 0 |
| Gerbers | Dans [`hardware/kicad_v4/fabrication`](hardware/kicad_v4/fabrication) |
| Fabrication et montage | Fait : carte montée, 16 optos en place |
| Sorties sous 230 V | Les 6 ordres mesurés corrects (Confort, Confort -1, Confort -2, Éco, Hors-gel, Arrêt) |
| Optotriacs | **Souder directement les optos, sans support.** Les supports ont été utilisés sur la carte de l'auteur, mais ils sont déconseillés : ils traversent la barrière d'isolement 230 V et leur tenue annoncée (1000 V RMS) est inférieure à ce qu'exige une isolation renforcée |
| Firmware | Version 1.1.0 en service, dans [`firmware/`](firmware) |
| eedomus | 8 zones essayées dans les deux sens ([guide](docs/17_Configuration-eedomus.md)) |

Une seule phase pilote alimente les huit sorties, choix propre à l'installation visée. À vérifier pour toute autre installation, en particulier en triphasé.

## Compatibilité domotique

La carte se commande de trois façons, utilisables en même temps. Le dernier ordre reçu l'emporte.

| Système | Moyen | État |
|---|---|---|
| **eedomus** | HTTP - Actionneur, retour d'état poussé par la carte | Essayé sur une vraie box, 8 zones ([guide](docs/17_Configuration-eedomus.md)) |
| **Home Assistant** | API native ESPHome, chiffrée : détection de la carte, 8 listes de choix, état instantané | API essayée avec `aioesphomeapi` (la bibliothèque de Home Assistant). Pas encore essayée dans Home Assistant lui-même |
| **Jeedom**, **Domoticz**, **openHAB**, **Node-RED**, **ioBroker**, **Homey**, **Fibaro HC3**, **Loxone** | Requêtes HTTP (ci-dessous) | Possible, non essayé |
| Navigateur | Page de commande de la carte : 8 zones × 6 ordres | Essayé |

Par Home Assistant, la carte est aussi accessible depuis Google Home, Alexa, Apple Maison (HomeKit) ou Matter, à travers les intégrations de Home Assistant.

### Commande en HTTP

Ordres possibles : `confort`, `confort_moins_1`, `confort_moins_2`, `eco`, `hors_gel`, `arret`.

```sh
# Mettre la zone 3 en Éco (l'ordre va dans le corps de la requête : un POST vide est refusé, erreur 411)
curl -X POST -d "option=eco" http://ADRESSE_DE_LA_CARTE/select/zone3_mode/set

# Lire l'ordre de la zone 3 (réponse JSON : {"id":"select/zone3_mode","value":"eco",...})
curl http://ADRESSE_DE_LA_CARTE/select/zone3_mode
```

Les changements sont aussi diffusés en continu sur `http://ADRESSE_DE_LA_CARTE/events` (Server-Sent Events). Hors eedomus, la carte ne prévient pas les autres systèmes d'un changement : ils doivent relire l'état, ou écouter `/events`.

La page et l'API HTTP n'ont pas encore de mot de passe : réserver la carte à un réseau domotique fermé.

## Documents à jour

- [Configuration eedomus](docs/17_Configuration-eedomus.md)
- [Brief du firmware](docs/16_Brief-firmware.md)
- [Empreintes et brochages](docs/13_Empreintes-etape1.md)
- [Routage et distances](docs/14_Routage-etape4.md)
- [Contrôle final](docs/15_Controle-etape5.md)
- [Liste d'achat RS](docs/Liste_RS_Particuliers.csv) et [autres achats](docs/Liste_Farnell_et_autres.csv)

## Historique

- [`docs/`](docs/README.md), documents 01 à 12 : études précédentes, dépassées sur plusieurs points (pièces, commande des optos, PoE). En cas d'écart, les documents ci-dessus font foi.
- [`hardware/kicad`](hardware/kicad) : ancienne carte, **à ne pas fabriquer** (distances secteur non respectées).
- `SCH_...json`, `Schematic_...pdf`, `contour du projet.docx`, `Analyse et commentaires.md` : sources de départ.
