# Tests

```bash
cmake -S . -B build -G Ninja -DBUILD_TESTING=ON -DCMAKE_PREFIX_PATH=/chemin/vers/Qt/6.8.x/gcc_64
cmake --build build
ctest --test-dir build --output-on-failure
```

| Test | Ce qu'il vérifie |
|---|---|
| `tst_database` | Création de la base, mise à jour des anciens schémas, contraintes, transactions, sauvegarde |
| `tst_planning` | Séances répétées, séries, chevauchements, jours fériés et vacances |
| `tst_rates` | Taux d'absence (Synthèse, Statistiques, fiche étudiant), seuils, alertes, appel, e-mails |
| `tst_exchange` | Import CSV, calendriers `.ics`, exports PDF, CSV et Excel |
| `tst_years` | Nouvelle année, bases récentes, sauvegarde et erreurs d'ouverture |
| `tst_update` | Recherche de mise à jour : comparaison des versions, erreurs du site et du réseau |
| `tst_startup` | L'application démarre sans erreur QML (Linux) |

## Protection des données

`testenvironment.h` redirige les bases et les préférences vers un dossier temporaire avant tout autre code,
et arrête le programme si le dossier de données n'est pas celui des tests. Tout nouveau test doit donc
utiliser `ABSENCES_TEST_MAIN` à la place de `QTEST_MAIN`.

Les étudiants, sections et modules des tests sont fictifs.
