# 📘 Application de Gestion des Absences

Une application de bureau permettant la **planification des séances** et la **gestion des absences** des étudiants, réalisée avec **Qt 6.8.x**, **QML** et **C++**, avec un stockage local **SQLite**.

## 🧰 Technologies utilisées

- **Qt 6.8.x** (style Material)
- **QML** (Qt Quick + Qt Quick Controls) pour l'interface
- **C++ 17** pour les modèles de données et la logique métier
- **SQLite** pour le stockage local, derrière une couche d'accès aux données indépendante du SGBD
- **Qt Print Support** pour les exports PDF

## ✨ Fonctionnalités

L'interface est organisée en onglets. Le menu latéral donne accès aux bases, à l'assistant de nouvelle année, aux sauvegardes et aux préférences.

### 🏠 Accueil : planification et appel

- 🎓 Sélection de la **section**, du **semestre** et du **module**
- ⏱️ Choix du **type de cours** (Cours, CI, TD, TP)
- 📅 **Planification d'une séance** :
  - **date** via un calendrier intégré
  - **heure de début** et **durée** par pas de 15 minutes
  - **répétition hebdomadaire** sur plusieurs semaines, en sautant les jours fériés et les vacances
  - **détection des chevauchements** avec les autres séances de la section (confirmation demandée)
- ✏️ **Report** et suppression d'une séance, de la séance et des suivantes, ou de **toute la série**
- 🚨 **Alertes** : séances passées sans appel (un clic ouvre l'appel) et étudiants au-dessus du seuil critique, les dépassements de moins d'une semaine étant signalés
- ✅ **Appel** : pour chaque étudiant, *Présent*, *Absent*, *Retard*, *Justifié* ou *Non marqué*, avec compteurs en direct et réinitialisation
- ⌨️ **Appel au clavier** : `P` présent, `A` absent, `R` retard, `J` justifié (puis étudiant suivant), `↑` / `↓` pour se déplacer
- 🔎 Affichage optionnel des séances passées et recherche d'étudiants (nom, prénom, n° d'inscription)
- 🖨️ Export PDF de la feuille d'absences d'une séance

### 🧑‍🎓 Fiche étudiant

- Bouton **Fiche** dans *Étudiants* et *Synthèse*, ou clic sur un étudiant dans les *Alertes*
- Bilan sur **tous les modules du semestre** : présences, absences, retards, heures et taux par module et au total
- Liste datée des absences et retards, avec justifications, et **export PDF individuel**

### 📅 Calendrier

- Emploi du temps par **semaine** ou par **mois**, pour une section ou toutes
- Séances **pointées** en vert, **passées sans appel** en orange, à venir en bleu ; jours fériés et vacances signalés
- Un clic sur une séance ouvre son appel
- Un clic sur un **créneau libre** (semaine) ou un jour (mois) ouvre la **planification** préremplie à cette date et cette heure, pour la section choisie
- **Export `.ics`** des séances de l'année (section choisie ou toutes), à importer dans Google Agenda, Outlook, Apple ou Thunderbird. Aucun nom d'étudiant ni absence n'est exporté. L'import n'est pas automatique : après une modification, exporter et importer de nouveau ; les séances supprimées sont à retirer à la main dans l'agenda

### 📊 Synthèse

- Tableau des absences par étudiant pour un module et des types de séances donnés
- Pourcentages calculés sur les **présences saisies** de chaque étudiant, comme dans les Statistiques. Les séances passées sans appel sont signalées.
- Absences justifiées comptées à part (« +N J »)
- **Double-clic sur un étudiant** : détail de ses séances avec un **camembert** de répartition (présent, absent, retard, justifié, non marqué), et saisie d'une **justification** avec note
- **Export PDF** et **export CSV** (séparateur `;`, compatible Excel)
- **Export Excel** (`.xlsx`) de toute la section : un onglet par module du semestre, tous types de séances
- **Avertissement par e-mail** des étudiants au-dessus d'un seuil (ouvre le client de messagerie), selon un modèle personnalisable

### 📈 Statistiques

Statistiques et courbes **par module** et **par section**, pour un semestre :

- **Chiffres clés** : séances effectuées / planifiées, nombre d'étudiants, taux d'absence, étudiants au-dessus des seuils d'alerte et critique
- **Camembert** de répartition des présences
- **Taux d'absence par module** (barres)
- **Évolution du taux d'absence par séance** (courbe et seuils)
- **Étudiants les plus absents** et **comparaison des sections**
- **Export PDF** (A4 paysage) reprenant les graphiques affichés

Taux d'absence = absences non justifiées / présences saisies, sur les séances passées. Par défaut, les retards, les absences justifiées et les séances non pointées n'y comptent pas (voir les préférences).

### ⚙️ Préférences

Communes à toutes les bases, elles sont enregistrées pour l'utilisateur :

- **Thème** clair, sombre ou celui du système (les exports PDF restent en clair)
- **Seuils** d'alerte et critique (15 % et 30 % par défaut)
- **Calcul du taux** par séances ou par **volume horaire**, avec conversion optionnelle des retards (ex. 3 retards = 1 absence, au prorata : un retard compte pour 1/3)
- **Modèle d'e-mail** avec les variables `{module}`, `{taux}` et `{seuil}` ; avec `{taux}`, les messages sont individuels
- **Jours fériés** de Tunisie par défaut. Les dates des fêtes religieuses sont estimées, à un jour près : elles peuvent être décochées et remplacées
- **Vacances** : celles de l'année universitaire 2026-2027 sont fournies, les autres sont à ajouter ou à **importer d'un calendrier `.ics`** (ex. jours fériés de Google Agenda). Les journées entières de l'année affichée sont proposées dans une liste à cocher ; les événements à heure fixe sont ignorés

### 🔄 Mises à jour

Menu **À propos**, **Rechercher les mises à jour** : l'application compare sa version à celle publiée sur [www.enhancetech.tn](https://www.enhancetech.tn/gestion-absences.html), puis propose d'ouvrir la page de téléchargement. Rien n'est vérifié sans action de l'utilisateur, et aucune donnée des bases n'est envoyée.

### 🗂️ Gestion des sections, modules et étudiants

- Ajout, renommage (édition directe dans la liste) et suppression avec confirmation
- Un module est rattaché à une section, un semestre et une année universitaire
- Ajout d'un étudiant ou **import CSV** d'une liste, avec aperçu (voir ci-dessous)

## 💾 Bases de données

- Une base SQLite par année universitaire, nommée `abs_AAAA_AAAA.db` (ex. `abs_2026_2027.db`).
- Les bases sont rangées dans le dossier de données de l'application :
  - Linux : `~/.local/share/EnhanceTech/GestionAbsences/`
  - Windows : `%APPDATA%\EnhanceTech\GestionAbsences\`
  - macOS : `~/Library/Application Support/EnhanceTech/GestionAbsences/`
- Au démarrage, la base de l'année universitaire en cours est ouverte. Si elle n'existe pas encore, l'application propose de la créer. Le menu permet d'**ouvrir** une autre base ou de **fermer** la base courante, et liste les **bases récentes**.
- **Nouvelle année** : crée la base d'une année en reconduisant les sections et les modules de la base ouverte (ou de l'année précédente).
- **Sauvegarder** : enregistre une copie datée de la base ouverte, `abs_AAAA_AAAA_sauvegarde_<date>.db`, que le menu Ouvrir accepte.
- Le schéma est versionné (`PRAGMA user_version`) et mis à jour automatiquement.
- Le journal SQLite est en mode WAL : pendant l'utilisation, des fichiers `.db-wal` et `.db-shm` accompagnent la base. Fermer l'application avant de copier une base.
- Les clés étrangères sont activées (suppressions en cascade), et les opérations multiples sont faites dans des transactions.

## 📥 Format de l'import CSV

- La première ligne est un en-tête et elle est ignorée.
- Le séparateur, `;` ou `,`, est détecté automatiquement.
- Les champs peuvent être entre guillemets.
- Colonnes : **inscription**, **nom**, **prénom**, **e-mail**. L'inscription et le nom sont obligatoires, l'e-mail est facultatif.

```csv
Inscription;Nom;Prénom;E-mail
E001;Ben Lina;Lina;lina.benlina@example.com
E002;Ben Kamel;Kamel;
```

- Encodage : UTF-8 ou celui de Windows (CSV enregistré par Excel).

Un **aperçu** montre toutes les lignes avant l'import. Celles en erreur sont signalées et ne sont pas importées : colonnes, numéro ou nom manquants, numéro d'inscription en double dans le fichier ou déjà présent dans la base. Rien n'est enregistré avant la validation.

## 📖 Manuel

Le manuel est dans [docs/Manuel_utilisation.pdf](docs/Manuel_utilisation.pdf). Sa source et la façon de le recréer sont dans [docs/manuel/](docs/manuel/README.md).

## 🏗️ Architecture

| Dossier | Rôle |
|---|---|
| `main.cpp`, `Main.qml` | Point d'entrée, fenêtre principale et onglets |
| `dal/` | Couche d'accès aux données : entités, interfaces des dépôts (`repositories.h`) et point d'accès `dal::dataStore()` |
| `dal/sqlite/` | Implémentation SQLite des dépôts |
| `models/` | Modèles exposés au QML (sections, modules, séances, étudiants, synthèse, statistiques…) |
| `managers/` | Services : ouverture des bases, étudiants et import CSV, impression et exports, préférences, recherche de mises à jour |
| `planner/` | Planification des séances, séries, détection des conflits et jours fériés |
| `misc/` | Fonctions communes et écriture des classeurs Excel |
| `tests/` | Tests automatiques (Qt Test) |
| `packaging/`, `.github/workflows/` | Installateurs Windows, macOS et Linux, tests automatiques sur GitHub |
| `qml/` | Couleurs des thèmes (`Theme.qml`) et composants réutilisables (`MyButton`, `MyComboBox`, `MyDialog`, graphiques `MyPieChart`, `MyBarChart`, `MyLineChart`…) |
| `ui/pages/` | Pages des onglets |
| `ui/dialogs/`, `ui/components/` | Boîtes de dialogue et composants de mise en page |
| `icons/`, `resources.qrc` | Ressources embarquées |

Les modèles et les services ne dépendent que des interfaces de `dal/`. Pour changer de SGBD, il suffit d'écrire une nouvelle implémentation de `IDataStore` : l'interface et les modèles restent inchangés.

## ✅ Prérequis

- Qt 6.8 ou plus récent, avec les modules Core, Qml, Quick, QuickControls2, Sql (pilote SQLite), PrintSupport, Svg et Network
- CMake 3.16+
- Un compilateur C++ 17

## 🔧 Compilation

```bash
cmake -S . -B build -G Ninja -DCMAKE_PREFIX_PATH=/chemin/vers/Qt/6.8.x/gcc_64
cmake --build build
./build/appGestionAbsences
```

Le projet peut aussi être ouvert directement dans **Qt Creator** (`CMakeLists.txt`).

## 🧪 Tests

```bash
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH=/chemin/vers/Qt/6.8.x/gcc_64
cmake --build build
ctest --test-dir build --output-on-failure
```
Les tests n'utilisent jamais les données de l'utilisateur : voir [tests/README.md](tests/README.md).


## 🚧 État du projet

🟡 **En développement actif** : la version est indiquée dans `CMakeLists.txt`.

## 📄 Licence

Distribué sous licence **GNU GPL v3** (voir [LICENSE](LICENSE)). Qt et les autres composants livrés avec les installateurs sont décrits dans [packaging/licences/LICENCES.md](packaging/licences/LICENCES.md).
