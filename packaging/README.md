# Installateurs

| Plateforme | Fichier | Outil |
|---|---|---|
| Windows 10 et 11 (64 bits) | `GestionAbsences-<version>-windows-x64.exe` | CPack et NSIS |
| macOS (Intel et Apple Silicon) | `GestionAbsences-<version>-macos.dmg` | CPack |
| Debian, Ubuntu 22.04 et suivantes | `gestion-absences_<version>_amd64.deb` | CPack |
| Autres distributions Linux (64 bits) | `GestionAbsences-<version>-x86_64.AppImage` | appimagetool |

Qt est inclus : rien d'autre n'est à installer. Les données de l'utilisateur ne sont pas supprimées à la désinstallation.

## Créer les fichiers

Qt ne permet pas de créer un installateur Windows ou macOS depuis Linux. Le workflow GitHub
`.github/workflows/installers.yml` construit donc chaque fichier sur son système :

- onglet **Actions**, **Installateurs**, **Run workflow** ; ou
- pousser une étiquette de version : `git tag v1.0.0 && git push origin v1.0.0`.

Les fichiers sont ensuite à télécharger en bas de la page de l'exécution (*Artifacts*).

Sous Linux, `packaging/linux.sh /chemin/vers/Qt/6.8.3/gcc_64` crée le `.deb` et l'AppImage dans `dist/`.
Retirer d'abord les pilotes SQL inutiles avec `packaging/qt-sqlite-only.sh`, sur un Qt réservé à cet usage.
Lancer le script sur Ubuntu 22.04, avec un Qt officiel : un paquet ne fonctionne que sur des systèmes
au moins aussi récents que celui qui l'a créé.

La version vient de `project(... VERSION ...)` dans `CMakeLists.txt`.

## Signature

Les installateurs ne sont pas signés, ce qui demande un certificat payant. Au premier lancement :

- Windows SmartScreen : **Informations complémentaires**, puis **Exécuter quand même** ;
- macOS : **Réglages Système**, **Confidentialité et sécurité**, puis **Ouvrir quand même**.
