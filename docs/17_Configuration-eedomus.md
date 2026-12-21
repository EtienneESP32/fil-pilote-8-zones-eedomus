# Configuration eedomus — carte fil pilote v4 (2026-11-25)

Ne mettre ici aucune adresse, aucun code API, aucun identifiant : le dépôt est public. Les valeurs réelles vont dans `firmware/secrets.yaml`.

**Légende :** [simulé] essayé avec l'ESP32 simulé et une fausse box ; [doc] lu dans la documentation eedomus ; [supposé] à vérifier sur la vraie box.

## Principe

- **Commande :** eedomus envoie un POST à l'ESP32, sans script [simulé].
- **Retour d'état :** l'ESP32 envoie l'ordre de la zone à l'API locale de la box, à chaque changement, au démarrage et toutes les 30 min [simulé].
- L'envoi utilise `update_only=1` : la valeur affichée change « sans demander d'action physique » [doc]. Il ne devrait donc pas renvoyer d'ordre à l'ESP32 [supposé].
- L'état affiché par eedomus après un ordre n'est sûr qu'après le retour de l'ESP32 : celui-ci répond 200 même à un ordre inconnu.

## 1. Créer un seul périphérique, pour la zone 1

Configuration / Ajouter ou supprimer un périphérique / Ajouter un autre type de périphérique / HTTP - Actionneur / Créer [doc].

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

- L'ordre va dans **Paramètres**, pas dans l'URL. Un POST sans contenu peut être refusé (erreur 411) par l'ESP32 [simulé]. Que fait la box quand « Paramètres » est vide : non documenté.
- **Pas de retour à la ligne** à la fin de « Paramètres » [doc].
- Minuscules, sans accent ni espace. Une faute de frappe ne change rien sur l'ESP32, sans message d'erreur.
- Utiliser le bouton « Tester » de chaque ligne [doc], et regarder la page de commande de l'ESP32.

## 2. Relier le retour d'état de la zone 1

Dans `firmware/secrets.yaml` :

| Clé | Contenu |
|---|---|
| `eedomus_adresse` | adresse IP de la box |
| `eedomus_api_user`, `eedomus_api_secret` | identifiants API (Mon compte / Paramètres) |
| `eedomus_periph_zone1` | code API du périphérique |
| `eedomus_periph_zone2` à `8` | `0` tant que les périphériques n'existent pas |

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

1. Cliquer les six ordres dans eedomus : la page de l'ESP32 suit.
2. Cliquer les six ordres sur la page de l'ESP32 : eedomus suit en quelques secondes.
3. Dans l'historique eedomus, un clic sur la page de l'ESP32 ne doit créer qu'un changement (contrôle de `update_only`).
4. Débrancher le réseau de la box : la page de l'ESP32 reste utilisable, et eedomus se remet à jour au retour.

Ensuite seulement, créer les zones 2 à 8 de la même façon, en changeant `zone1` dans les URL.

## Sources

[API eedomus](https://doc.eedomus.com/view/API_eedomus), [Pilotage HTTP](https://doc.eedomus.com/view/Pilotage_HTTP). Non trouvés dans ces pages : choix POST/GET, champ « Paramètres » vide, valeur brute. Le type POST vient du projet MSPA.
