#!/usr/bin/env python3
"""Print one CHANGELOG.md section as simple HTML for the update page's "What's new" box.

    notes.py CHANGELOG.md Unreleased      -> the "## Unreleased ..." section (Dev)
    notes.py CHANGELOG.md v1.1.0-pre.1    -> the "## v1.1.0-pre.1 ..." section

Handles what the changelog uses: paragraphs, "- " lists (one level of nesting,
wrapped lines), **bold** and `code`. Everything else is escaped as text.
"""
import html
import re
import sys


def inline(text):
    t = html.escape(text, quote=False)
    t = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", t)
    t = re.sub(r"`(.+?)`", r"<code>\1</code>", t)
    return t


def section(lines, name):
    out, inside = [], False
    for line in lines:
        if line.startswith("## "):
            if inside:
                break
            head = line[3:].strip()
            inside = head == name or head.startswith(name + " ")   # v1.1.0 must not match v1.1.0-pre.1
            continue
        if inside:
            out.append(line.rstrip("\n"))
    return out


def to_html(lines):
    # Join wrapped lines into blocks: list items (with depth) and paragraphs.
    blocks = []
    for line in lines:
        m = re.match(r"^(\s*)- (.*)$", line)
        if m:
            blocks.append(["li", len(m.group(1)) // 2, m.group(2)])
        elif not line.strip():
            blocks.append(["gap", 0, ""])
        elif blocks and blocks[-1][0] in ("li", "p"):
            blocks[-1][2] += " " + line.strip()
        else:
            blocks.append(["p", 0, line.strip()])
    out, depth = [], -1
    for kind, d, text in blocks:
        if kind == "gap":
            continue
        if kind == "p":
            while depth >= 0:
                out.append("</li></ul>")
                depth -= 1
            out.append(f"<p>{inline(text)}</p>")
            continue
        if d > depth:
            out.append("<ul><li>")
            depth += 1
        else:
            while depth > d:
                out.append("</li></ul>")
                depth -= 1
            out.append("</li><li>")
        out.append(inline(text))
    while depth >= 0:
        out.append("</li></ul>")
        depth -= 1
    return "".join(out)


if __name__ == "__main__":
    with open(sys.argv[1], encoding="utf-8") as f:
        print(to_html(section(f.readlines(), sys.argv[2])))
