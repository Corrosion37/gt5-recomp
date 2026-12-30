"""mods_table.py: the list of the mods in docs/MODS-AND-SAVES.md, made from the texts on the launcher's cards.

    python GT5/scripts/mods_table.py            print the list (Markdown)
    python GT5/scripts/mods_table.py --write    put it into the page, between its two marker lines
    python GT5/scripts/mods_table.py --check    exit 1 when the page holds another list than the cards give

Works in a clone of the published repository and in the development tree. Standard library only.
"""
import os
import re
import sys

BASE = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
ROOT = BASE if os.path.isfile(os.path.join(BASE, "get-toolchain.ps1")) else os.path.join(BASE, "share_docs")
APP, DOC = os.path.join(ROOT, "launcher", "app"), os.path.join(ROOT, "docs", "MODS-AND-SAVES.md")
BEGIN = "<!-- list of mods: made by GT5/scripts/mods_table.py --write; do not edit by hand -->"
END = "<!-- end of the list of mods -->"


def read(path):
    with open(path, encoding="utf-8-sig", newline="") as f:
        return f.read().replace("\r\n", "\n")


def table():
    words = dict(re.findall(r'\{ "([a-zA-Z.0-9]+)", new\[\] \{ "((?:[^"\\]|\\.)*)"', read(os.path.join(APP, "TextsMods.cs")) + read(os.path.join(APP, "Texts.cs"))))
    cards = read(os.path.join(APP, "Gallery.cs"))
    cards = cards[cards.index("list = new List<ModCard>"):]
    out, page = [], None
    for m in re.finditer(r'\b(?:Win|Set|Key)\("([a-z]+)", "([a-z]+)"|Id = "([a-z]+)", Page = "([a-z]+)"', cards):
        cid, at = m.group(1) or m.group(3), m.group(2) or m.group(4)
        if at != page:
            out += ["", "**%s**" % words["g.p." + at], ""]
            page = at
        out.append("- **%s:** %s" % (words["g." + cid], words["g.%s.l" % cid]))
    return "\n".join(out[1:])


def main():
    t = table()
    if len(sys.argv) < 2:
        print(t)
        return 0
    s = read(DOC)
    if s.count(BEGIN) != 1 or s.count(END) != 1:
        print("mods_table: %s has no marker lines" % DOC)
        return 1
    i, j = s.index(BEGIN) + len(BEGIN), s.index(END)
    new = s[:i] + "\n\n" + t + "\n\n" + s[j:]
    if new == s:
        print("mods_table: docs/MODS-AND-SAVES.md is up to date")
        return 0
    if sys.argv[1] != "--write":
        print("mods_table: docs/MODS-AND-SAVES.md's list is not the one on the cards: run with --write")
        return 1
    with open(DOC, "w", encoding="utf-8", newline="\n") as f:
        f.write(new)
    print("mods_table: %d mods written to docs/MODS-AND-SAVES.md" % t.count("- **"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
