# Contrôleur Intelligent de Température (IOT)

Projet de programmation C avancée, École Nationale des Sciences de l'Informatique (ENSI), Tunis, 2025-2026.

**Auteur :** Achref AHMDI
**Sujet n°1 :** Application pour gérer un Contrôleur Intelligent de Température (keyword : IOT)

## 1. Présentation

Ce programme simule un système de surveillance de température (serre, salle serveur ou maison). Il lit des mesures données par un capteur simulé et les compare à des seuils. Il lance des alertes à trois niveaux, écrit chaque mesure dans un journal et crée un rapport journalier avec la moyenne, le minimum, le maximum, les alertes par niveau et la durée en état d'alerte.

Compilation : langage C11, bibliothèque standard et POSIX seulement (`time.h`, `stdio.h`, `stdlib.h`, `string.h`, `ctype.h`, `errno.h`, `math.h`), aucune dépendance externe. Le Makefile utilise `gcc -std=c11 -Wall -Wextra -Werror -O2 -lm`. Le programme est fait pour un système POSIX (Linux, macOS, WSL) : il utilise `localtime_r` et `nanosleep`.

## 2. Fonctionnalités par tâche

| Tâche | Contenu | Fichier |
|---|---|---|
| 1 | Configuration : `seuil_min`, `seuil_max` et `intervalle_mesure` sont lus et écrits dans `config.txt`. Si le fichier n'existe pas, il est créé avec les valeurs par défaut. Une valeur invalide ou des seuils incohérents (`seuil_min >= seuil_max`) donnent un message avec le fichier, la ligne et la clé. | `config.c` |
| 2 | Capteur simulé : valeur aléatoire (reproductible avec `graine`) ou valeur fixe pour les tests. | `capteur.c` |
| 3 | Moteur de décision : compare la température aux seuils et affiche les messages d'alerte. | `alertes.c` |
| 4 | Journalisation : une ligne avec la date et l'heure pour chaque mesure dans `journal.txt`. | `journal.c` |
| 5 | Alertes à 3 niveaux et compteur de mesures hors plage consécutives pour éviter les fausses alarmes. | `alertes.c` |
| 6 | Statistiques et rapport `rapport_journalier.txt`. | `stats.c` |
| 7 | Simulation accélérée avec une horloge virtuelle (`--simuler N`). | `capteur.c`, `main.c` |
| 8 | Hystérésis : l'alerte ne s'arrête que si la température revient dans la plage avec une marge. | `alertes.c` |
| 9 | Arguments en ligne de commande (`--config`, `--simuler N`, `--temperature X`, `--rapport`, `--help`) et tests unitaires (`make test`). | `main.c`, `tests.c` |

Le sujet demande « au minimum une autre tâche ». J'ai ajouté les tâches 7, 8 et 9.

## 3. Architecture des fichiers

```
controleur.h   types (Config, Mesure, NiveauAlerte, EtatControleur, Statistiques...) et prototypes
config.c       Tâche 1 : lecture, écriture et validation de config.txt
capteur.c      Tâche 2 : capteur simulé ; Tâche 7 : horloge réelle ou virtuelle
alertes.c      Tâches 3, 5 et 8 : niveaux, compteur consécutif, hystérésis, messages
journal.c      Tâche 4 : écriture et relecture de journal.txt
stats.c        Tâche 6 : statistiques et rapport_journalier.txt
main.c         menu console, arguments (Tâche 9), cycle de mesure
tests.c        tests unitaires (make test)
Makefile       cibles all, test, clean
config.txt     exemple de configuration
```

Pour chaque mesure, le programme fait : `capteur_lire`, puis `alertes_evaluer` (décision), puis affichage du message, puis `journal_ecrire`. Le rapport est calculé ensuite en relisant `journal.txt`.

## 4. Format de `config.txt`

Une ligne par paramètre, sous la forme `cle = valeur`. Les lignes vides sont ignorées, et le programme ignore aussi ce qui suit un `#`. Une clé absente garde sa valeur par défaut. Une clé inconnue est refusée. Quand le programme écrit lui-même `config.txt`, il écrit seulement les lignes `cle = valeur`.

| Clé | Défaut | Rôle |
|---|---|---|
| `seuil_min` | 18.00 | seuil bas (°C) |
| `seuil_max` | 26.00 | seuil haut (°C), strictement supérieur à `seuil_min` |
| `intervalle_mesure` | 300 | secondes entre deux mesures (de 1 à 86400) |
| `alertes_consecutives` | 3 | N : nombre de mesures hors plage de suite avant l'alerte (de 1 à 100) |
| `hysteresis` | 1.00 | marge de retour (°C), strictement inférieure à la moitié de la plage |
| `ecart_niveau1` | 2.00 | écart maximal du niveau 1 (°C) |
| `ecart_niveau2` | 5.00 | écart maximal du niveau 2 (°C), supérieur à `ecart_niveau1` |
| `critique_immediat` | 0 | 1 : une mesure de niveau 3 déclenche l'alerte sans attendre N |
| `capteur_mode` | aleatoire | `aleatoire` ou `fixe` |
| `temperature_fixe` | 22.00 | valeur du capteur en mode `fixe` |
| `capteur_pas` | 1.00 | amplitude du bruit aléatoire (°C) |
| `capteur_perturbation` | 1.50 | probabilité (en %) d'une perturbation brusque à chaque mesure |
| `graine` | 0 | graine aléatoire (0 = basée sur l'heure ; dans le `config.txt` d'exemple : 42) |

Les seuils et `temperature_fixe` doivent rester entre −40 et 85 °C (plage du capteur simulé).

## 5. Format du journal et du rapport

**`journal.txt`** : une ligne par mesure.

```
AAAA-MM-JJ HH:MM:SS | température | ETAT | niveau=N | hors_plage=k/N
```

`ETAT` vaut `NORMAL`, `SURVEILLANCE` (hors plage mais alerte pas encore confirmée), `ALERTE` ou `ALERTE_MAINTENUE` (hystérésis). `niveau` est le niveau d'alerte de la mesure (0 s'il n'y a pas d'alerte).

**`rapport_journalier.txt`** : calculé à partir du journal pour le dernier jour présent dans le journal. Il contient :

- le nombre de mesures, la première et la dernière mesure ;
- la température moyenne, minimale et maximale ;
- le nombre de mesures en alerte pour chaque niveau (1, 2, 3), le total et le nombre d'épisodes d'alerte distincts ;
- la durée totale en état d'alerte = nombre de mesures en alerte × `intervalle_mesure`.

## 6. Compilation et utilisation

```bash
make          # compile le programme ./controleur
make test     # compile et lance les tests unitaires
make clean    # supprime les binaires, le journal et le rapport
```

```bash
./controleur                       # menu interactif
./controleur --simuler 20          # 20 mesures sans attente (horloge virtuelle)
./controleur --simuler 288         # une journée complète avec intervalle_mesure = 300
./controleur --temperature 35      # une mesure avec une température fixe de 35 °C
./controleur --temperature 35 --simuler 5   # 5 mesures à 35 °C, l'alerte se déclenche à la 3e
./controleur --rapport             # refait le rapport depuis journal.txt
./controleur --config autre.txt    # autre fichier de configuration
./controleur --help
```

Codes de sortie : `0` si tout va bien, `1` pour une erreur d'exécution (fichier illisible, écriture impossible), `2` pour une erreur d'arguments ou de configuration.

### Menu interactif

```
 1. Afficher la configuration
 2. Modifier la configuration (seuil_min, seuil_max, intervalle_mesure)
 3. Effectuer une mesure (capteur simulé)
 4. Injecter une température manuelle (test)
 5. Surveillance en temps réel (N mesures)
 6. Simulation accélérée (N mesures, horloge virtuelle)
 7. Générer et afficher le rapport journalier
 0. Quitter
```

## 7. Choix de conception

### Niveaux d'alerte (Tâche 5)

L'écart est la distance au seuil dépassé : `température − seuil_max` au-dessus, `seuil_min − température` en dessous. Avec les valeurs par défaut (`ecart_niveau1 = 2`, `ecart_niveau2 = 5`) :

| Écart | Niveau | Signification |
|---|---|---|
| ≤ 2 °C | 1 | avertissement simple |
| ≤ 5 °C | 2 | alerte modérée |
| > 5 °C | 3 | alerte critique |

La règle est la même sous `seuil_min`. Exemple avec la plage 18-26 °C : 28,0 °C donne le niveau 1, 31,0 °C donne le niveau 2 et 31,01 °C donne le niveau 3.

### Compteur d'alertes consécutives (Tâche 5)

L'alerte se déclenche seulement après `alertes_consecutives` (N, 3 par défaut) mesures de suite hors plage. Avant cela, la mesure a l'état `SURVEILLANCE` (message « Hors plage (k/N) »). Une seule mesure dans la plage remet le compteur à zéro, donc un pic isolé ne déclenche pas d'alerte. Avec `critique_immediat = 1`, une mesure de niveau 3 déclenche l'alerte tout de suite (danger immédiat). Cette option est à 0 par défaut pour respecter la règle des N mesures.

Quand l'alerte est active, chaque mesure hors plage est classée selon son propre écart. Le niveau peut donc monter ou descendre pendant l'alerte.

### Hystérésis (Tâche 8)

Une alerte active s'arrête seulement quand la température revient dans `[seuil_min + hysteresis ; seuil_max − hysteresis]` (par défaut `[19 ; 25]` °C). Entre la limite de la plage et cette marge, l'état est `ALERTE_MAINTENUE`, compté au niveau 1. Cela évite que l'alerte s'allume et s'éteigne sans arrêt quand la température oscille autour d'un seuil. Avec `hysteresis = 0`, l'alerte s'arrête dès que la température est revenue dans la plage.

### Capteur simulé (Tâche 2)

En mode `aleatoire`, la température revient de 10 % vers le milieu de la plage à chaque mesure, avec un bruit de ± `capteur_pas`. Avec la probabilité `capteur_perturbation`, une perturbation brusque de 5 à 10 °C s'ajoute. Un petit générateur congruentiel linéaire écrit dans le projet donne la même suite pour la même `graine`. Les mesures sont arrondies au centième de degré, donc la valeur écrite dans le journal est celle utilisée pour la décision.

### Horloge virtuelle (Tâche 7)

Avec `--simuler N`, l'horodatage commence à minuit du jour courant et avance de `intervalle_mesure` à chaque mesure, sans attendre. `journal.txt` est vidé au début de la simulation. Avec `intervalle_mesure = 300`, `--simuler 288` donne une journée complète. Au-delà de 100 mesures, seules les mesures anormales sont affichées à l'écran, mais toutes sont écrites dans le journal.

### Gestion d'erreurs

- Configuration absente : le fichier est créé avec les valeurs par défaut.
- Valeur invalide, clé inconnue ou seuils incohérents : message avec le fichier, la ligne et la clé, et code de sortie 2.
- `--simuler 0` ou `--simuler` avec une valeur qui n'est pas un entier : refusé.
- Les allocations (`capteur_creer`, `journal_ouvrir`) sont vérifiées et libérées, et les écritures de fichiers sont contrôlées.

### Tests (Tâche 9)

Le programme de tests (`make test`) contrôle notamment : la validation de la configuration, la lecture et l'écriture de `config.txt` (cas valides et invalides), le capteur fixe et la reproductibilité du capteur aléatoire, les limites exactes des niveaux, le compteur consécutif, l'hystérésis des deux côtés, le format du journal, le calcul du rapport, et la cohérence entre les statistiques calculées en direct et celles relues dans le journal sur 288 mesures simulées.

## 8. Limites et perspectives

- Le capteur est simulé : aucune lecture de vrai matériel. Une sonde ou un port série pourrait remplacer `capteur_lire`.
- Le rapport porte sur le dernier jour du journal. Le journal n'est ni archivé ni changé automatiquement. Une simulation qui dépasse 24 h de temps virtuel ne rapporte que son dernier jour.
- La durée en alerte est calculée avec le nombre de mesures en alerte × l'`intervalle_mesure` actuel. Cela suppose un intervalle constant pendant la journée.
- Les mesures d'une alerte maintenue par l'hystérésis sont comptées au niveau 1.
- Le programme tourne dans un seul processus. Il n'envoie pas de notification (e-mail, SMS) et ne commande aucun appareil (ventilation, chauffage). Ce sont des améliorations possibles.
- Portabilité : POSIX (Linux, macOS, WSL). Windows natif n'est pas visé (utiliser WSL).

## 9. Auteur

Achref AHMDI, ENSI, 2025-2026.
