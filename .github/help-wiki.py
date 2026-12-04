#!/usr/bin/env python3
"""Turns the in-app help (docs/help/<lang>/**.md) into GitHub wiki pages.

    python3 .github/help-wiki.py docs/help OUT

writes OUT/<page>.md, OUT/_Sidebar.md, OUT/images/... and OUT/.pnqt-generated
(the list of written files, so a later run can remove pages that are gone).
Page names match HelpWindow::wikiUrl: "menus/edit" -> "menus-edit",
"options/editor.visualHelp" -> "options-editor-visualHelp",
"index" -> "Home", other languages with a prefix ("de-menus-edit", "de-Home").
The app's markers (<!-- ui: ... -->, <!-- id: ... -->, <!-- order: n -->)
are left out. The workflow .github/workflows/help-wiki.yml pushes OUT.
"""
import os
import posixpath
import re
import shutil
import sys

CATEGORIES = ["", "menus", "dialogs", "panes", "windows", "options", "guides"]
LABELS = {
    "en": {"": "Overview", "guides": "Guides", "menus": "Menus", "dialogs": "Dialogs", "panes": "Panes", "windows": "Windows and bars", "options": "Options"},
    "de": {"": "Übersicht", "guides": "Anleitungen", "menus": "Menüs", "dialogs": "Dialoge", "panes": "Bereiche", "windows": "Fenster und Leisten", "options": "Optionen"},
}
LANGUAGE_NAMES = {"en": "English", "de": "Deutsch", "it": "Italiano", "es": "Español", "fr": "Français", "zh": "中文"}
COMMENT = re.compile(r"<!--.*?-->\n?", re.S)
LINK = re.compile(r"(!?)\[([^\]]*)\]\(([^)\s]+)\)")


def wiki_name(path, lang):
    name = "Home" if path == "index" else path.replace("/", "-").replace(".", "-")
    return name if lang == "en" else f"{lang}-{name}"


def load(root):
    pages = {}   # lang -> list of dict(path, title, category, order, text)
    for lang in sorted(os.listdir(root)):
        base = os.path.join(root, lang)
        if not os.path.isdir(base):
            continue
        for dirpath, _, files in os.walk(base):
            for f in files:
                if not f.endswith(".md"):
                    continue
                full = os.path.join(dirpath, f)
                path = os.path.relpath(full, base)[:-3].replace(os.sep, "/")
                text = open(full, encoding="utf-8").read()
                title = next((l[2:].strip() for l in text.splitlines() if l.startswith("# ")), path)
                order = re.search(r"<!--\s*order:\s*(\d+)\s*-->", text)
                category = path.split("/")[0] if "/" in path else ""
                pages.setdefault(lang, []).append(
                    {"path": path, "title": title, "category": category,
                     "order": int(order.group(1)) if order else 1000, "text": text})
    return pages


def convert(page, lang, images):
    """The page's Markdown for the wiki: no markers, links to wiki pages."""
    base = posixpath.dirname(page["path"])

    def link(m):
        bang, label, target = m.groups()
        if re.match(r"^[a-z]+:", target) or target.startswith("#"):
            return m.group(0)
        path, _, anchor = target.partition("#")
        resolved = posixpath.normpath(posixpath.join(base, path))
        if bang:   # an image: copied to images/<lang>/...
            images.add((lang, resolved))
            return f"![{label}](images/{lang}/{resolved})"
        if resolved.endswith(".md"):
            resolved = resolved[:-3]
        return f"[{label}]({wiki_name(resolved, lang)}{'#' + anchor if anchor else ''})"

    text = COMMENT.sub("", page["text"])
    return LINK.sub(link, text).strip() + "\n"


def sidebar(pages):
    out = []
    languages = sorted(pages, key=lambda l: (l != "en", l))
    for lang in languages:
        labels = LABELS.get(lang, LABELS["en"])
        lines = []
        for cat in CATEGORIES:
            items = sorted((p for p in pages[lang] if p["category"] == cat), key=lambda p: (p["order"], p["title"].lower()))
            if not items:
                continue
            if cat:
                lines.append(f"**{labels[cat]}**\n")
            for p in items:
                lines.append(f"- [{p['title']}]({wiki_name(p['path'], lang)})")
            lines.append("")
        body = "\n".join(lines)
        if lang == "en":
            out.append(body)
        else:
            out.append(f"<details><summary>{LANGUAGE_NAMES.get(lang, lang)}</summary>\n\n{body}\n</details>\n")
    return "\n".join(out)


def main(root, out):
    pages = load(root)
    os.makedirs(out, exist_ok=True)
    # Remove what an earlier run wrote (pages that no longer exist).
    marker = os.path.join(out, ".pnqt-generated")
    if os.path.exists(marker):
        for name in open(marker, encoding="utf-8").read().split("\n"):
            target = os.path.join(out, name)
            if name and os.path.isfile(target):
                os.remove(target)
    written = []
    images = set()
    for lang, items in pages.items():
        for p in items:
            name = wiki_name(p["path"], lang) + ".md"
            with open(os.path.join(out, name), "w", encoding="utf-8") as f:
                f.write(convert(p, lang, images))
            written.append(name)
    for lang, path in sorted(images):
        src = os.path.join(root, lang, path)
        if not os.path.isfile(src):
            sys.exit(f"missing image {src}")
        dst = os.path.join(out, "images", lang, path)
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copyfile(src, dst)
        written.append(f"images/{lang}/{path}")
    with open(os.path.join(out, "_Sidebar.md"), "w", encoding="utf-8") as f:
        f.write(sidebar(pages))
    with open(os.path.join(out, "_Footer.md"), "w", encoding="utf-8") as f:
        f.write("Generated from [docs/help](../tree/main/docs/help), the help built into PN-Qt (F1). "
                "Edit the files there, not the wiki.\n")
    written += ["_Sidebar.md", "_Footer.md"]
    with open(marker, "w", encoding="utf-8") as f:
        f.write("\n".join(sorted(written)) + "\n")
    print(f"{len(written)} files written to {out}")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    main(sys.argv[1], sys.argv[2])
