#!/usr/bin/env python3
"""Crée docs/Manuel_utilisation.pdf à partir de manuel.html et des captures.

Nécessite Google Chrome ou Chromium (131 ou plus récent) et pdftotext (poppler-utils).
La version vient de CMakeLists.txt, le sommaire et ses numéros de page sont calculés.
"""
import datetime
import pathlib
import re
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
OUTPUT = HERE.parent / "Manuel_utilisation.pdf"
MONTHS = ["Janvier", "Février", "Mars", "Avril", "Mai", "Juin", "Juillet", "Août", "Septembre", "Octobre",
          "Novembre", "Décembre"]


def app_version():
    cmake = (HERE.parent.parent / "CMakeLists.txt").read_text(encoding="utf-8")
    number = re.search(r"project\(\S+ VERSION (\d+\.\d+\.\d+)", cmake)[1]
    return number + re.search(r'set\(APP_VERSION_SUFFIX "(.*)"\)', cmake)[1]


def chrome():
    for name in ("google-chrome", "chromium", "chromium-browser", "chrome"):
        if shutil.which(name):
            return name
    sys.exit("Google Chrome ou Chromium est nécessaire.")


def print_pdf(html, target, folder):
    page = HERE / ".manuel-impression.html"     # À côté des captures, dont les chemins sont relatifs
    page.write_text(html, encoding="utf-8")
    try:
        subprocess.run([chrome(), "--headless", "--disable-gpu", f"--user-data-dir={folder}/profil", "--no-pdf-header-footer",
                        f"--print-to-pdf={target}", page.as_uri()], check=True, capture_output=True, timeout=60)
    finally:
        page.unlink()


def main():
    html = (HERE / "manuel.html").read_text(encoding="utf-8")
    today = datetime.date.today()
    html = html.replace("{{VERSION}}", app_version()).replace("{{DATE}}", f"{MONTHS[today.month - 1]} {today.year}")

    # Espaces insécables avant la ponctuation double et dans les guillemets
    start = html.index("<main>")
    html = html[:start] + re.sub(r"(?<=«) | (?=[:;?!%»])", "\u00a0", html[start:])

    # Numéros des titres, et nom du chapitre en haut de chaque page
    headings, styles, chapter, section = [], [], 0, 0

    def number(match):
        nonlocal chapter, section
        level, text = int(match[1]), match[2]
        if level == 1:
            chapter, section = chapter + 1, 0
            label = f"{chapter}. {text}"
            styles.append(f'@page ch{chapter} {{ @top-right {{ content: "{label}"; }} }}')
            headings.append((1, label))
            return f'<h1 id="t{len(headings)}" style="page: ch{chapter}">{label}</h1>'
        section += 1
        label = f"{chapter}.{section} {text}"
        headings.append((2, label))
        return f'<h2 id="t{len(headings)}">{label}</h2>'

    html = re.sub(r"<h([12])>(.*?)</h\1>", number, html)
    # Chaque chapitre dans une section portant le nom de sa page
    parts = re.split(r'(?=<h1 id="t\d+" style="page: ch\d+">)', html)
    body, end = parts[-1].rsplit("</main>", 1)
    parts[-1] = body
    html = parts[0] + "".join(f'<section style="page: {re.search(r"page: (ch[0-9]+)", p)[1]}">{p}</section>' for p in parts[1:]) + "</main>" + end
    html = html.replace("/*PAGES*/", "\n".join(styles))

    def toc(pages):
        return "".join(f'<a class="n{level}" href="#t{i}"><span>{label}</span><i></i><b>{pages.get(i, "")}</b></a>'
                       for i, (level, label) in enumerate(headings, 1))

    with tempfile.TemporaryDirectory() as folder:
        draft = f"{folder}/manuel.pdf"
        # Premier passage : trouver la page de chaque titre
        print_pdf(html.replace("<!--SOMMAIRE-->", toc({})), draft, folder)
        text = subprocess.run(["pdftotext", "-layout", draft, "-"], check=True, capture_output=True, text=True).stdout
        pages, current = {}, 3
        sheets = text.split("\f")
        for i, (_, label) in enumerate(headings, 1):
            wanted = " ".join(label.split())
            while current <= len(sheets):
                lines = [" ".join(l.split()) for l in sheets[current - 1].splitlines()[1:]]
                if wanted in lines:
                    break
                current += 1
            else:
                sys.exit(f"Titre introuvable dans le PDF : {label}")
            pages[i] = current
        print_pdf(html.replace("<!--SOMMAIRE-->", toc(pages)), draft, folder)
        shutil.copyfile(draft, OUTPUT)
    print(OUTPUT, len(sheets) - 1, "pages")


main()
