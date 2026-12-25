"""downloads_table.py: the table of what the install and its add-ons download, made from the scripts themselves.

    python GT5/scripts/downloads_table.py            print the table (Markdown)
    python GT5/scripts/downloads_table.py --write    put it into docs/SAFETY.md, between its two marker lines
    python GT5/scripts/downloads_table.py --check    exit 1 when docs/SAFETY.md holds another table than the scripts give

Every pinned download is read from where it is pinned: the @{ ... } blocks of the PowerShell scripts (Name, Version,
Url, Sha256 or Sha, Tag, Commit, Signer, MB), ps3_unlock.py's KEY_COMMIT and KEY_FILES, setup.ps1's pip pins,
gt5_updates.txt's rows and update.ps1's ps3recomp address. Each row names the script line that holds the checksum or
the commit, as a link, instead of the number itself: the docs carry no long hex runs (share_scan.py refuses them
outside the scripts that pin downloads), and a link to the line can't go out of date the way a copied number can.

Works in a clone of the published repository (the scripts at its top, GT5/scripts beside) and in the development tree
(the same scripts in share_docs). Standard library only.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
BASE = os.path.dirname(GT5)
# The published layout has get-toolchain.ps1 at the top; the development tree keeps the same files in share_docs.
ROOT = BASE if os.path.isfile(os.path.join(BASE, "get-toolchain.ps1")) else os.path.join(BASE, "share_docs")
DOC = os.path.join(ROOT, "docs", "SAFETY.md")
BEGIN = "<!-- downloads table: made by GT5/scripts/downloads_table.py --write; do not edit by hand -->"
END = "<!-- end of downloads table -->"

# What each script's downloads are for, and when they come. In the order the table lists them.
SOURCES = [
    ("get-git.ps1", "root", "Git, only on a PC without it", "install"),
    ("get-python.ps1", "root", "Python, for the build scripts", "install"),
    ("get-toolchain.ps1", "root", "Compiler tools, only on a PC without Visual Studio", "install"),
    ("get-ffmpeg.ps1", "root", "FFmpeg, for the game's movies", "install"),
    ("add_vulkan.ps1", "scripts", "The Vulkan renderer's parts", "install"),
    ("add_fsr.ps1", "scripts", "AMD FSR (anti-aliasing, upscaling)", "install"),
    ("add_dlss.ps1", "scripts", "NVIDIA DLSS, only on an NVIDIA RTX card", "install"),
    ("add_xess.ps1", "scripts", "Intel XeSS (upscaling)", "when you use it"),
    ("add_esrgan.ps1", "scripts", "Real-ESRGAN, for the HD pack maker", "when you use it"),
]


def path_of(name, where):
    return os.path.join(ROOT, name) if where == "root" else os.path.join(HERE, name)


def link_of(name, where, line):
    """A link from docs/SAFETY.md to the script's line (GitHub shows #L<n> as that line)."""
    rel = "../" + name if where == "root" else "../GT5/scripts/" + name
    shown = name if where == "root" else "GT5/scripts/" + name
    return f"[{shown} line {line}]({rel}#L{line})"


def read(path):
    with open(path, encoding="utf-8-sig") as f:
        return f.read()


def line_at(text, pos):
    return text.count("\n", 0, pos) + 1


def blocks(text):
    """The @{ ... } hashtables of a PowerShell script: (start offset, body), braces inside quotes skipped."""
    out = []
    for m in re.finditer(r"@\{", text):
        i, depth, quote = m.end(), 1, None
        while i < len(text) and depth:
            c = text[i]
            if quote:
                if c == quote:
                    quote = None
            elif c in "\"'":
                quote = c
            elif c == "#":
                i = text.find("\n", i)
                if i < 0:
                    break
                continue
            elif c == "{":
                depth += 1
            elif c == "}":
                depth -= 1
            i += 1
        out.append((m.end(), text[m.end():i - 1]))
    return out


FIELD = re.compile(r"\b(Name|Version|Url|Sha256|Sha|Tag|Commit|Signer|MB|Size)\s*=\s*(?:\"([^\"]*)\"|'([^']*)'|(\d+))")


def fields(text, start, body):
    """Key -> (value, line) for the fields this tool knows, in one block (nested blocks are read on their own)."""
    out = {}
    depth = 0
    for m in FIELD.finditer(body):
        depth = body.count("@{", 0, m.start()) - body.count("}", 0, m.start())
        if depth > 0:
            continue
        v = m.group(2) if m.group(2) is not None else m.group(3) if m.group(3) is not None else m.group(4)
        out.setdefault(m.group(1), (v, line_at(text, start + m.start())))
    return out


def host(url):
    m = re.match(r"https?://([^/]+)/([^/]+)?/?([^/]+)?", url or "")
    if not m:
        return ""
    h = m.group(1)
    if h in ("github.com", "raw.githubusercontent.com") and m.group(2):
        return f"{h}/{m.group(2)}" + (f"/{m.group(3).removesuffix('.git')}" if m.group(3) else "")
    return h


def size_of(f):
    if "MB" in f:
        return f"{int(f['MB'][0]):,} MB"
    if "Size" in f:
        return f"{int(f['Size'][0]) / 1e6:,.0f} MB"
    return ""


def rows():
    """(part, version, from, size, checked by, pinned at) for every pinned download."""
    out = []
    seen = set()
    for name, where, what, when in SOURCES:
        p = path_of(name, where)
        if not os.path.isfile(p):
            out.append((what, "", "", "", f"{name} is missing here", ""))
            continue
        text = read(p)
        tag_pin = None
        for start, body in blocks(text):
            f = fields(text, start, body)
            if "Url" not in f and "Sha" not in f and "Sha256" not in f:
                continue
            url = f.get("Url", ("", 0))[0]
            title = f.get("Name", (None, 0))[0] or (f"{what.split(',')[0]} {f['Version'][0]}" if "Version" in f else what)
            if "Sha256" in f:
                check = "SHA-256 of the download"
                if "Signer" in f:
                    check += ", and the program's signature (" + f["Signer"][0].replace("CN=", "") + ")"
                at = link_of(name, where, f["Sha256"][1])
            elif "Commit" in f:
                check = f"git: the release tag {f['Tag'][0]} must be the commit written in the script" if "Tag" in f else "git commit"
                at = link_of(name, where, f["Commit"][1])
                tag_pin = (title, url)
            elif "Sha" in f:
                # A file inside a release fetched by its tag (add_fsr.ps1's DLLs): from the same place.
                src = tag_pin[1] if tag_pin else url
                check = "SHA-256 of the file"
                at = link_of(name, where, f["Sha"][1])
                url = src
                title = f"{tag_pin[0] if tag_pin else what}: {f.get('Name', ('', 0))[0]}"
            else:
                continue
            key = (title, at)
            if key in seen:
                continue
            seen.add(key)
            out.append((title, what + ("" if when == "install" else f" ({when})"), host(url), size_of(f), check, at))
        if name == "get-python.ps1" and "Python Software Foundation" in text:
            for i, r in enumerate(out):
                if r[5].startswith("[get-python.ps1"):
                    out[i] = r[:4] + (r[4] + ", and python.exe's signature (Python Software Foundation)",) + r[5:]
        if name == "get-toolchain.ps1":
            m = re.search(r"\$MsvcArgs\s*=.*--msvc-version\",\s*\"([\d.]+)\".*--sdk-version\",\s*\"(\d+)\"", text)
            c = re.search(r"\$Channel\s*=", text)
            if m:
                out.append((f"Microsoft C++ libraries {m.group(1)} and Windows SDK 10.0.{m.group(2)}",
                            "Compiler tools, only on a PC without Visual Studio; after you accept Microsoft's licence",
                            "Microsoft's servers, through portable-msvc.py", "",
                            "SHA-256 of each file, from Microsoft's own catalog",
                            link_of(name, where, line_at(text, c.start() if c else m.start()))))
    # RPCS3's two public key files (ps3_unlock.py).
    p = os.path.join(HERE, "ps3_unlock.py")
    if os.path.isfile(p):
        text = read(p)
        c = re.search(r'^KEY_COMMIT\s*=\s*"[0-9a-f]+"\s*#\s*(.*)$', text, re.M)
        for m in re.finditer(r'^\s*"([\w.]+)":\s*\("([^"]+)",\s*"[0-9a-f]{64}"\)', text, re.M):
            out.append((f"RPCS3's {m.group(2)}", "Sony's key tables, read to unlock your EBOOT.BIN at install"
                        + (f" ({c.group(1).strip()})" if c else ""),
                        "raw.githubusercontent.com/RPCS3/rpcs3", "",
                        "SHA-256 of the file, at one fixed commit" + (f" ({link_of('ps3_unlock.py', 'scripts', line_at(text, c.start()))})" if c else ""),
                        link_of("ps3_unlock.py", "scripts", line_at(text, m.start()))))
    # Python packages (pip), pinned by version.
    p = os.path.join(ROOT, "setup.ps1")
    if os.path.isfile(p):
        text = read(p)
        m = re.search(r'^\$pins\s*=\s*@\(([^)]*)\)', text, re.M)
        if m:
            pk = ", ".join(re.findall(r'"([^"]+)"', m.group(1)))
            out.append((f"Python packages: {pk}", "Python, for the build scripts", "pypi.org", "",
                        "pinned by version only", link_of("setup.ps1", "root", line_at(text, m.start()))))
    # The port's own code: this repository, and ps3recomp at the commit this version names.
    p = os.path.join(ROOT, "update.ps1")
    if os.path.isfile(p):
        text = read(p)
        m = re.search(r'"(https://github\.com/sp00nznet/ps3recomp\.git)"', text)
        if m:
            out.append(("ps3recomp (the runtime the port builds on), with this version's patch", "The port's own code",
                        host(m.group(1)), "", "git, at the commit GT5/patches/ps3recomp-base.txt names",
                        link_of("update.ps1", "root", line_at(text, m.start()))))
    p = os.path.join(ROOT, "GT5-Installer.bat")
    if os.path.isfile(p):
        text = read(p)
        m = re.search(r'^\$RepoUrl\s*=\s*"([^"]+)"', text, re.M)
        if m:
            out.insert(0, ("GT5 Recomp (this repository)", "The port's own code", host(m.group(1)), "",
                           "git, at the release you install", link_of("GT5-Installer.bat", "root", line_at(text, m.start()))))
    # Sony's game updates (only when you pick a game version).
    p = os.path.join(HERE, "gt5_updates.txt")
    if os.path.isfile(p):
        text = read(p)
        n = [l for l in text.splitlines() if l and not l.startswith("#")]
        hosts = sorted({host(l.split(",")[4]) for l in n if l.count(",") >= 4})
        out.append((f"GT5's official game updates ({len(n)} packages)", "Game updates, only when you pick a game version",
                    ", ".join(hosts) + " (Sony's update server)", "", "size and SHA-1 of each package",
                    link_of("gt5_updates.txt", "scripts", 1)))
    return out


def table():
    head = "| Part | What for | From | Size | Checked by | Pinned in |\n|---|---|---|---|---|---|\n"
    body = "".join("| " + " | ".join(c.replace("|", "/") for c in r) + " |\n" for r in rows())
    return head + body


def main():
    t = table()
    if len(sys.argv) < 2:
        sys.stdout.write(t)
        return 0
    doc = read(DOC)
    a, b = doc.find(BEGIN), doc.find(END)
    if a < 0 or b < a:
        print(f"downloads_table: {DOC} has no marker lines")
        return 2
    new = doc[:a] + BEGIN + "\n\n" + t + "\n" + doc[b:]
    if sys.argv[1] == "--check":
        if new != doc:
            print("downloads_table: docs/SAFETY.md's table is not the one the scripts give: run with --write")
            return 1
        print("downloads_table: docs/SAFETY.md is up to date")
        return 0
    if sys.argv[1] == "--write":
        with open(DOC, "w", encoding="utf-8", newline="\n") as f:
            f.write(new)
        print(f"downloads_table: {len(t.splitlines()) - 2} rows written to docs/SAFETY.md")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main())
