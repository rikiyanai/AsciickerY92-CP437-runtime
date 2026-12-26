#!/usr/bin/env python3
"""Finishes the single player build, see build-pages.sh.

Lists the files in index.data for the in-page server, and adds solo.js to the page.
"""

import json
import re
import sys
from pathlib import Path

SCRIPT = '<script src="solo.js"></script>'


def packed_files(loader: str) -> list[dict]:
    """The file table that Emscripten writes into index.js."""
    files = [
        {"filename": name, "start": int(start), "end": int(end)}
        for name, start, end in re.findall(
            r'\{\s*"?filename"?:\s*"([^"]+)",\s*"?start"?:\s*(\d+),\s*"?end"?:\s*(\d+)', loader
        )
    ]
    if not files:
        raise SystemExit("no file table found in index.js")
    return files


def main() -> None:
    web = Path(sys.argv[1])
    files = packed_files((web / "index.js").read_text(encoding="utf-8"))
    size = (web / "index.data").stat().st_size
    if max(f["end"] for f in files) != size:
        raise SystemExit("the file table does not match index.data")
    # The server is silent and has no menu.
    files = [f for f in files if not f["filename"].endswith((".ogg", ".png"))]
    (web / "solo-files.json").write_text(json.dumps(files), encoding="utf-8")

    page = web / "index.html"
    html = page.read_text(encoding="utf-8")
    if SCRIPT not in html:
        if html.count("<head>") != 1:
            raise SystemExit("expected one <head> in index.html")
        page.write_text(html.replace("<head>", "<head>\n    " + SCRIPT), encoding="utf-8")
    print(f"{len(files)} files for the in-page server")


if __name__ == "__main__":
    main()
