#!/bin/bash
# Crée le paquet .deb et l'AppImage dans dist/. À lancer sur la plus ancienne distribution visée
# (Ubuntu 22.04), avec un Qt officiel : packaging/linux.sh /chemin/vers/Qt/6.8.x/gcc_64
set -euo pipefail
qt=${1:?"Chemin de Qt attendu, ex. ~/Qt/6.8.3/gcc_64"}
root=$(cd "$(dirname "$0")/.." && pwd)
build=${BUILD_DIR:-$root/build-package}
dist=${DIST_DIR:-$root/dist}
mkdir -p "$dist"

if find "$qt/plugins/sqldrivers" -type f ! -name '*qsqlite*' | grep -q .; then
    echo "Pilotes SQL inutiles dans Qt : lancer d'abord packaging/qt-sqlite-only.sh $qt" >&2
    exit 1
fi

cmake -S "$root" -B "$build" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH="$qt"
cmake --build "$build"

# Paquet Debian / Ubuntu
(cd "$build" && cpack -G DEB)
cp "$build"/gestion-absences_*_amd64.deb "$dist/"

# AppImage : même contenu, avec deux bibliothèques souvent absentes des systèmes
appdir=$build/AppDir
rm -rf "$appdir"
DESTDIR=$appdir cmake --install "$build" --prefix /usr --strip
for lib in libxcb-cursor.so.0 libOpenGL.so.0; do
    cp -L "$(ldconfig -p | awk -v lib="$lib" '$1 == lib {print $NF; exit}')" "$appdir/usr/lib/gestion-absences/lib/"
done
cp "$root/packaging/gestion-absences.desktop" "$root/packaging/gestion-absences.png" "$appdir/"
ln -s usr/bin/gestion-absences "$appdir/AppRun"
tool=$build/appimagetool
[ -x "$tool" ] || { curl -fsSL -o "$tool" https://github.com/AppImage/appimagetool/releases/download/continuous/appimagetool-x86_64.AppImage; chmod +x "$tool"; }
version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
ARCH=x86_64 "$tool" --appimage-extract-and-run "$appdir" "$dist/GestionAbsences-$version-x86_64.AppImage"
ls -lh "$dist"
