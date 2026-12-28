#!/usr/bin/env python3
"""Crée packaging/licences/ : composants tiers livrés avec l'application et textes de leurs licences.

À relancer quand la version de Qt change, avec les inventaires (SBOM) fournis par Qt pour chaque
plateforme : packaging/licences.py ~/Qt/6.8.3/gcc_64/sbom /chemin/vers/Qt/Windows/sbom
Les textes viennent de la liste SPDX et du projet ICU (accès à Internet nécessaire).
"""
import pathlib
import re
import sys
import urllib.request

SPDX = "https://raw.githubusercontent.com/spdx/license-list-data/main/text/{}.txt"
ICU = "https://raw.githubusercontent.com/unicode-org/icu/release-73-2/icu4c/LICENSE"
OUT = pathlib.Path(__file__).resolve().parent / "licences"
# Outils de compilation et tests de Qt : absents des paquets
IGNORED = ("Bootstrap", "Test_", "TestInternals")
# Composants livrés sans figurer dans l'inventaire de Qt : nom, version, licence, droits, usage
EXTRA = [
    ("ICU", "73.2", "ICU", "Copyright © 1991-2023 Unicode, Inc.", "Linux"),
    ("xcb-util-cursor", "", "X11", "Copyright © 2013 Michael Stapelberg", "AppImage"),
    ("libglvnd (libOpenGL)", "", "MIT", "Copyright © 2013-2017 NVIDIA Corporation ; 2007-2013 VMware, Inc ; "
     "2010 Intel Corporation ; 2010 Francisco Jerez ; 2007-2012 The Khronos Group Inc ; 1999-2006 Brian Paul ; "
     "2010 LunarG Inc ; 2009 Dave Gamble", "AppImage"),
    ("Bibliothèques d'exécution de GCC", "", "GPL-3.0-only WITH GCC-exception-3.1",
     "Copyright © Free Software Foundation, Inc.", "Windows, si compilé avec MinGW"),
    ("winpthreads (mingw-w64)", "", "MIT AND BSD-3-Clause",
     "Copyright © 2011-2016 mingw-w64 project ; 2010 Lockless Inc.", "Windows, si compilé avec MinGW"),
]


def packages(sbom):
    """Composants tiers d'un inventaire SPDX : {nom: (version, licence, droits)}"""
    found = {}
    for block in re.split(r"\n(?=PackageName: )", sbom)[1:]:
        name = block.split("\n", 1)[0][len("PackageName: "):]
        if not ("_Attribution_" in name or name.startswith("Bundled")) or name.startswith(IGNORED):
            continue
        def field(key):
            m = re.search(rf"^{key}: (?:<text>(.*?)</text>|(.*))$", block, re.M | re.S if key == "PackageCopyrightText" else re.M)
            return (m[1] or m[2] or "").strip() if m else ""
        title = re.search(r"^ +Name: (.*)$", block, re.M)
        title = title[1].strip() if title else re.sub("^Bundled", "", name.split("_Attribution_")[-1])
        version = field("PackageVersion")
        rights = " ; ".join(dict.fromkeys(" ".join(l.split()) for l in field("PackageCopyrightText").splitlines() if l.strip()))
        found[title] = ("" if version == "unknown" else version, field("PackageLicenseConcluded"),
                        "" if rights == "NOASSERTION" else rights)
    return found


def download(url):
    with urllib.request.urlopen(url, timeout=30) as r:
        return r.read().decode()


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    components, custom, qt = {}, {}, set()
    for folder in map(pathlib.Path, sys.argv[1:]):
        for module in ("qtbase", "qtdeclarative", "qtsvg"):
            path = next(p for p in sorted(folder.glob(f"{module}-*.spdx")) if ".source." not in p.name)
            qt.add(path.stem.split("-")[1])
            text = path.read_text(encoding="utf-8")
            components.update({k: v for k, v in packages(text).items() if k not in components})
            for m in re.finditer(r"LicenseID: (\S+)\nExtractedText: <text>(.*?)</text>", text, re.S):
                custom[m[1]] = m[2].strip() + "\n"
    rows = [(n, *v, "") for n, v in components.items()] + EXTRA
    used = set()
    for row in rows:
        used |= {w for w in re.findall(r"[A-Za-z0-9.+-]+", row[2]) if w not in ("AND", "OR", "WITH", "NOASSERTION")}
    used |= {"LGPL-3.0-only", "GPL-3.0-only"}

    texts = OUT / "textes"
    texts.mkdir(parents=True, exist_ok=True)
    for old in texts.glob("*.txt"):
        old.unlink()
    for licence in sorted(used):
        content = custom.get(licence) or download(ICU if licence == "ICU" else SPDX.format(licence))
        (texts / f"{licence}.txt").write_text(content, encoding="utf-8")

    version = " et ".join(sorted(qt))
    lines = [
        "# Licences", "",
        "**Gestion des absences** est distribué sous licence GNU GPL v3 (fichier `LICENSE`), sans aucune garantie.",
        "Son code source est disponible sur <https://github.com/chihebabid/GestionAbsences>.", "",
        "## Qt", "",
        f"L'application est livrée avec Qt {version}, utilisé sans modification sous licence GNU LGPL v3",
        "(`textes/LGPL-3.0-only.txt`, qui complète `textes/GPL-3.0-only.txt`).",
        "Copyright © The Qt Company Ltd. et autres contributeurs.", "",
        "Les bibliothèques de Qt sont des fichiers séparés, qui peuvent être remplacés par une version modifiée.",
        "Leur code source est disponible sur <https://download.qt.io/archive/qt/>.", "",
        "## Autres composants", "",
        "La plupart sont inclus dans Qt. Certains ne concernent qu'un seul système.",
        "Les textes des licences sont dans le dossier `textes`.", "",
    ]
    for name, version, licence, rights, usage in sorted(rows, key=lambda r: r[0].lower()):
        lines.append(f"### {name}{' ' + version if version else ''}")
        lines.append("")
        lines.append(f"- Licence : {licence}")
        if usage:
            lines.append(f"- Concerne : {usage}")
        if rights:
            lines.append(f"- {rights}")
        lines.append("")
    (OUT / "LICENCES.md").write_text("\n".join(lines), encoding="utf-8")
    print(len(rows), "composants,", len(used), "licences")


main()
