#!/usr/bin/env python3
"""Build optional, per-map filesystem overlays for the browser and solo server."""
import argparse
import gzip
import hashlib
import json
import struct
from pathlib import Path
from web_preload_assets import referenced_meshes

ROOT = Path(__file__).resolve().parents[1]
TOWN = Path("numabe/.run/fl4876_builds/live_numabe")
MAPS = {
    "sbu": (Path("assets/a3d/sbu_work.a3d"), "assets/a3d/sbu_work.a3d", Path("assets/meshes")),
    "numabe": (TOWN / "output.a3d", "assets/a3d/numabe_town/output.a3d", TOWN / "meshes"),
    "garden": (Path("assets/a3d/sculpture_garden.a3d"), "assets/a3d/sculpture_garden.a3d", Path("assets/meshes")),
}


def build(output: Path):
    output.mkdir(parents=True, exist_ok=True)
    moon = ROOT / "assets/a3d/game_map_y8.a3d"
    manifest = {"moon": {"source": "assets/a3d/game_map_y8.a3d",
                         "map_sha256": hashlib.sha256(moon.read_bytes()).hexdigest()}}
    for key, (source, target, meshes) in MAPS.items():
        scene = ROOT / source
        entries = [(target, scene)]
        for name in referenced_meshes(scene):
            file = ROOT / meshes / name
            if not file.is_file():
                file = ROOT / "assets/meshes" / name
            if not file.is_file():
                raise FileNotFoundError(f"{key}: {name}")
            entries.append((f"assets/meshes/{name}", file))
        digest = hashlib.sha256()
        with (output / f"{key}.pack").open("wb") as raw:
            with gzip.GzipFile(fileobj=raw, mode="wb", mtime=0) as pack:
                pack.write(b"AKMP1")
                for target, file in entries:
                    name = target.encode("utf-8")
                    data = file.read_bytes()
                    pack.write(struct.pack("<II", len(name), len(data)))
                    pack.write(name)
                    pack.write(data)
                    digest.update(name)
                    digest.update(hashlib.sha256(data).digest())
        manifest[key] = {"source": source.as_posix(), "files": len(entries), "sha256": digest.hexdigest(),
                         "map_sha256": hashlib.sha256(scene.read_bytes()).hexdigest()}
    (output / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n")
    # Keep the original attribution records alongside the served map packs.
    import html
    import shutil
    credits = output / "credits"
    credits.mkdir(exist_ok=True)
    shutil.copy2(ROOT / "docs/ATTRIBUTION.md", credits / "runtime-and-numabe.md")
    for file in (ROOT / "assets/a3d/sculpture_garden.licenses").iterdir():
        if file.is_file():
            shutil.copy2(file, credits / file.name)
    links = "".join(
        '<li><a href="credits/' + html.escape(file.name, quote=True) + '">' +
        html.escape(file.name) + '</a></li>'
        for file in sorted(credits.iterdir()) if file.is_file()
    )
    (output / "credits.html").write_text(
        '<!doctype html><html lang="en"><meta charset="utf-8"><title>Map credits</title>'
        '<h1>Map credits</h1><p>Numabe attribution and Sculpture Garden source and license records. '
        'Sculpture Garden includes non-commercially licensed source material.</p><ul>' +
        links + '</ul></html>\n', encoding="utf-8"
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("output", type=Path)
    build(parser.parse_args().output)
