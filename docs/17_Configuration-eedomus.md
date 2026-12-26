# Configuration eedomus — carte fil pilote v4 (2026-11-25, validée le 2026-12-26)

Ne mettre ici aucune adresse, aucun code API, aucun identifiant : le dépôt est public. Les valeurs réelles vont dans `firmware/secrets.yaml`.

**Légende :** [vérifié] essayé sur la vraie box et la vraie carte le 2026-12-26 ; [simulé] essayé seulement avec l'ESP32 simulé et une fausse box ; [doc] lu dans la documentation eedomus ; [non essayé] pas encore contrôlé.

## Principe

- **Commande :** eedomus envoie un POST à l'ESP32, sans script [vérifié].
- **Retour d'état :** l'ESP32 envoie l'ordre de la zone à l'API locale de la box, à chaque changement, au démarrage et toutes les 30 min [vérifié pour le changement et le démarrage].
- L'envoi utilise `update_only=1` : la valeur affichée change « sans demander d'action physique » [doc]. Il ne renvoie pas d'ordre à l'ESP32 : un clic sur la page de l'ESP32 ne crée qu'un changement dans l'historique eedomus [vérifié].
- L'état affiché par eedomus après un ordre n'est sûr qu'après le retour de l'ESP32 : celui-ci répond 200 même à un ordre inconnu.
- La carte n'envoie à eedomus que les **changements** : renvoyer à une zone l'ordre qu'elle a déjà ne met pas eedomus à jour. Si l'affichage eedomus est faux, l'envoi des 30 min le corrige.

## 1. Créer un seul périphérique, pour la zone 1

Configuration / Ajouter ou supprimer un périphérique / Ajouter un autre type de périphérique / HTTP - Actionneur / Créer [vérifié].

| Champ | Valeur |
|---|---|
| Nom | Fil pilote zone 1 |
| VAR1 | adresse IP de l'ESP32 |
| Requête de mise à jour, XPATH, fréquence | vides |

Six valeurs. Même URL partout, type **POST** :

`http://[VAR1]/select/zone1_mode/set`

| Valeur brute | Description | Paramètres |
|---:|---|---|
| 0 | Confort | `option=confort` |
| 4 | Confort -1 | `option=confort_moins_1` |
| 5 | Confort -2 | `option=confort_moins_2` |
| 3 | Éco | `option=eco` |
| 2 | Hors-gel | `option=hors_gel` |
| 1 | Arrêt | `option=arret` |

Points d'attention :

- L'ordre va dans **Paramètres**, pas dans l'URL [vérifié]. Un POST sans contenu est refusé par l'ESP32 (erreur 411) [vérifié].
- **Pas de retour à la ligne** à la fin de « Paramètres » [doc].
- Minuscules, sans accent ni espace. Une faute de frappe ne change rien sur l'ESP32, sans message d'erreur.
- Le bouton « Tester » de chaque ligne envoie l'ordre pour de vrai ; eedomus affiche alors « résultat : 1 » [vérifié]. Regarder la page de commande de l'ESP32 en même temps.

## 2. Relier le retour d'état de la zone 1

Dans `firmware/secrets.yaml` :

| Clé | Contenu |
|---|---|
| `eedomus_adresse` | adresse IP de la box |
| `eedomus_api_user`, `eedomus_api_secret` | identifiants API (Mon compte / Paramètres) |
| `eedomus_periph_zone1` | code API du périphérique (affiché dans sa configuration) |
| `eedomus_periph_zone2` à `8` | `0` tant que les périphériques n'existent pas |

Pas d'espace en fin de ligne : YAML l'ignore, mais un script qui relit le fichier l'emporterait dans le secret.

**Ne jamais copier ailleurs la sortie de `esphome config`** : le secret y est masqué à l'écran, mais présent dans le texte copié [simulé]. Le fichier compilé (`.bin`) contient aussi le secret : ne pas le publier. Le secret n'apparaît ni sur la page ni dans le journal de l'ESP32.

Recompiler, envoyer par le réseau, puis contrôler le bas de la page de commande :

| Texte | Sens |
|---|---|
| non configuré | aucun code API renseigné |
| envoi en attente | un envoi va partir |
| à jour | la box a accepté le dernier envoi |
| box injoignable | adresse fausse, box arrêtée, ou réponse en plus de 2 s |
| zone N refusée (code 1) | identifiants faux |
| zone N refusée (code 3) | mauvais code API |
| zone N refusée (code 6) | valeur absente de la liste du périphérique |
| zone N refusée (code 100) | réponse de la box non comprise |

## 3. Vérifier la zone 1 avant de créer les autres

1. Cliquer les six ordres dans eedomus : la page de l'ESP32 suit [vérifié].
2. Cliquer les six ordres sur la page de l'ESP32 : eedomus suit en quelques secondes [vérifié].
3. Dans l'historique eedomus, un clic sur la page de l'ESP32 ne doit créer qu'un changement (contrôle de `update_only`) [vérifié].
4. Débrancher le réseau de la box : la page de l'ESP32 reste utilisable, et eedomus se remet à jour au retour [non essayé].

## 4. Créer les zones 2 à 8

Même chose que la zone 1, en changeant le nom et `zone1` dans les URL [vérifié].

**Piège :** en dupliquant la zone 1, il faut changer `zone1` dans **les six** URL. Le 2026-12-26, les sept copies gardaient `zone1_mode` : eedomus répondait `[OK]`, mais chaque ordre pilotait la zone 1. Seul un essai zone par zone le montre.

Puis mettre les sept codes API dans `secrets.yaml`, recompiler et envoyer par le réseau.

## 5. Essai complet des 8 zones

Fait le 2026-12-26, sans toucher à l'interface eedomus, avec l'API locale de la box :

- `api/set?action=periph.value&periph_id=…&value=…` **sans** `update_only` fait faire à la box le même POST qu'un clic : c'est un essai réel de l'URL et des Paramètres saisis dans eedomus.
- `api/get?action=periph.caract&periph_id=…` lit la valeur affichée (`last_value`, valeur brute).

Pour chaque zone : changement d'ordre par eedomus, contrôle que seule cette zone a changé sur l'ESP32, puis retour au mode de départ depuis l'ESP32 et contrôle qu'eedomus suit. Résultat : 8 zones correctes dans les deux sens, aucune zone voisine touchée, 0 échec d'envoi.

## Sources

[API eedomus](https://doc.eedomus.com/view/API_eedomus), [Pilotage HTTP](https://doc.eedomus.com/view/Pilotage_HTTP). Non trouvés dans ces pages : choix POST/GET, champ « Paramètres » vide, valeur brute. Le type POST vient du projet MSPA et a été confirmé sur la vraie box.
