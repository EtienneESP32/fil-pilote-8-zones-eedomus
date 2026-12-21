# Brief firmware — ESP32 de la carte fil pilote v4 (2026-11-24)

Point de départ de la discussion « code ». Le matériel est figé : ne rien modifier dans `hardware/`.

**Légende :** [carte] lu dans le PCB v4 par script ; [fiche] lu dans une fiche technique ; [web] lu dans un résultat de recherche, page non ouverte ; [supposé] à vérifier.

## But

Firmware ESPHome pour commander huit zones par fil pilote, six ordres chacune, depuis une box eedomus en HTTP local. Pas de Home Assistant. Ethernet filaire.

## Règles de travail

- Réponses en français, simples, **une seule recommandation à la fois**.
- Étapes courtes, avec arrêt pour validation à chaque étape.
- Dire « vérifié » seulement pour ce qui a été ouvert, compilé ou essayé. Distinguer mesuré, lu, supposé.
- Pas de commit ni de push sans accord. **Le dépôt GitHub est public** : mots de passe et adresses dans `secrets.yaml`, déjà exclu par `.gitignore`.
- Toujours garder une sauvegarde. Ne rien supprimer sans montrer la liste.
- Pas de sous-agent, sauf pour lire une documentation en ligne.
- Premiers essais **sans 230 V**.

## Matériel

Carte Waveshare ESP32-S3-ETH-M : ESP32-S3R8, 16 Mo de flash, 8 Mo de PSRAM, Ethernet W5500 en SPI, sans PoE [fiche].

| Fonction | Broche ESP32 | Source |
|---|---|---|
| I2C SDA / SCL vers le MCP23017 | GPIO1 / GPIO2 | [carte] |
| W5500 RST / INT | GPIO9 / GPIO10 | [fiche] ordre du schéma Waveshare, [web] concordant |
| W5500 MOSI / MISO / SCLK / CS | GPIO11 / GPIO12 / GPIO13 / GPIO14 | idem |
| Réservées à la PSRAM | GPIO33 à GPIO37 | ancien document 02, à revérifier |
| LED WS2812 de la carte | GPIO21 | vérifié sur la carte le 2026-12-21 (clignotement vu) |

MCP23017 : adresse **0x20** (A0 à A2 à la masse). RESET relié au 3,3 V. INTA et INTB non reliées. Rappels I2C de 4,7 kΩ sur la carte [carte].

Aucune autre broche ESP32 n'est reliée : ni bouton, ni mesure, ni passage par zéro [carte].

## Voies de commande [carte]

Sortie MCP à 1 : le ULN2003 conduit, la LED de l'opto s'allume, l'alternance passe. Donc **pas d'inversion**.

`x1` = alternance positive, `x2` = alternance négative. Les numéros ESPHome vont de 0 (GPA0) à 15 (GPB7) [web].

| Zone | Positive | N° ESPHome | Négative | N° ESPHome |
|---:|---|---:|---|---:|
| 1 | GPA7 | 7 | GPA6 | 6 |
| 2 | GPA5 | 5 | GPA4 | 4 |
| 3 | GPA3 | 3 | GPA2 | 2 |
| 4 | GPA1 | 1 | GPA0 | 0 |
| 5 | GPB0 | 8 | GPB1 | 9 |
| 6 | GPB2 | 10 | GPB3 | 11 |
| 7 | GPB4 | 12 | GPB5 | 13 |
| 8 | GPB6 | 14 | GPB7 | 15 |

L'ancien document 02 (16 GPIO directs, sans MCP23017) est **dépassé**.

## Ordres

Codes et durées de `epsilonrt/gifam-chip`, référence communautaire et non normative.

| Code | Ordre | Positive | Négative |
|---:|---|---|---|
| 0 | Confort | 0 | 0 |
| 1 | Arrêt | 1 | 0 |
| 2 | Hors-gel | 0 | 1 |
| 3 | Éco | 1 | 1 |
| 4 | Confort -1 °C | 1 pendant 3 s toutes les 5 min | idem |
| 5 | Confort -2 °C | 1 pendant 7 s toutes les 5 min | idem |

À confirmer sur un radiateur : le sens des alternances (Arrêt et Hors-gel ne doivent pas être inversés).

## Comportement déjà décidé

- Perte du réseau ou d'eedomus : garder la dernière consigne.
- Redémarrage : reprendre la dernière consigne enregistrée, sans impulsion parasite.
- Commande invalide : refusée, consigne inchangée.
- Noms proposés : `zone1_mode` à `zone8_mode`, valeurs `confort`, `eco`, `hors_gel`, `arret`, `confort_moins_1`, `confort_moins_2`.

## Pièges à traiter

1. **RESET du MCP au 3,3 V :** il garde ses sorties quand l'ESP32 redémarre. Un blocage pendant les 3 ou 7 s d'un Confort -1/-2 laisserait la zone en Éco.
2. **Démarrage :** vérifier que l'initialisation du MCP par ESPHome ne crée pas d'impulsion. Au repos du MCP (entrées), les LED devraient être éteintes, soit Confort [supposé].
3. **`reboot_timeout` :** sans client API, ESPHome peut redémarrer tout seul [supposé, à vérifier]. Ne pas activer `api:`, ou mettre 0 s.
4. **Ethernet et Wi-Fi :** pas ensemble dans ESPHome [web]. Wi-Fi à laisser de côté.
5. **Usure de la flash :** ne pas écrire la consigne à chaque cycle de 5 min.
6. **Confort -1/-2 :** décaler les zones, pour ne pas allumer les 16 LED ensemble.
7. **Opto :** courant de maintien typique de 0,5 mA [fiche, unité illisible dans l'extrait]. Le courant du radiateur doit le dépasser : à essayer.
8. **USB :** ne jamais brancher l'USB avec le 230 V présent. Premier flashage ESP32 hors de la carte, ensuite mises à jour par Ethernet.

## Liaison eedomus

- eedomus a un « actionneur HTTP » ; ses documents montrent des appels GET et POST [web].
- L'API web d'ESPHome utilise l'URL `/domaine/nom/action` et un POST pour agir [web]. Forme exacte pour une liste (`select`) : non confirmée.
- Retour d'état vers eedomus : à choisir (lecture par eedomus, ou envoi par l'ESP32).

## Étapes proposées

0. Questions ci-dessous, puis choix d'architecture.
1. Outils sur le PC et compilation d'un projet vide.
2. ESP32 seul : Ethernet, page web, mise à jour par réseau.
3. ESP32 et MCP23017 sur la carte, sans 230 V : les 16 sorties une par une.
4. Six ordres par zone, cycles Confort -1/-2, mémorisation, redémarrage.
5. eedomus : commandes et retour d'état.
6. Essais sous 230 V : **pas avant la mesure du support d'opto** (6 mm, non mesurée) et les contrôles de la carte.

## Outils sur le PC (contrôlé le 2026-11-24)

Python 3.12.8 présent, lancé par `py` (la commande `python` ne marche pas). ESPHome, pip en commande directe, Docker et Node absents.

## Questions pour l'utilisateur

1. Modèle de box eedomus, et même réseau local que l'ESP32 ?
2. Retour d'état dans eedomus souhaité, ou commande seule ?
3. Adresse IP fixe, ou réservée par la box internet ?
4. Faut-il un mot de passe sur l'API locale ?

## Références

Schéma : [FilPilote_v4_schema.pdf](../hardware/kicad_v4/FilPilote_v4_schema.pdf). Comportement et ordres : [document 01](01_Cahier-des-charges.md), [document 05](05_Firmware-et-exploitation.md). Matériel : [document 13](13_Empreintes-etape1.md).
