#!/bin/bash
# Retire d'une installation de Qt les pilotes SQL autres que SQLite, seul utilisé par l'application.
# Leurs bibliothèques (Mimer, PostgreSQL, ODBC...) manquent en général et bloquent la création des paquets.
# Modifie le dossier de Qt : à utiliser sur une installation réservée aux paquets.
set -euo pipefail
qt=${1:?"Chemin de Qt attendu"}
[ -d "$qt/plugins/sqldrivers" ] || { echo "Pas de pilotes SQL dans $qt" >&2; exit 1; }
find "$qt/plugins/sqldrivers" -type f ! -iname '*qsqlite*' -print -delete
find "$qt/lib/cmake/Qt6Sql" -type f -name 'Qt6Q*DriverPlugin*' ! -name 'Qt6QSQLite*' -print -delete
