"""Skis (presentation kinds 605 and 606) for every skin that a player can have.

The sheets come from the Rust port, where its compositor puts the same gear on the same bodies.
"""

import gzip
import json
import re
import struct
from collections import Counter
from pathlib import Path

import pytest


REPO_ROOT = Path(__file__).resolve().parents[1]
SPRITES = REPO_ROOT / "assets/sprites"
KEY, MAGENTA = (255, 255, 85), (255, 0, 255)
SKI, SKI_ATTACK = 605, 606
SWORD = 409
ADVENTURER, GROMIT = 101, 103
WIDTH, HEIGHT, ANGLES = 11, 10, 8


def _rows() -> list[dict]:
    path = REPO_ROOT / "assets/actor_visual_profiles/source/profile_bindings.json"
    return json.loads(path.read_text(encoding="utf-8"))["rows"]


def _ski_rows() -> list[dict]:
    return [row for row in _rows() if row["key"]["presentation_kind_id"] in (SKI, SKI_ATTACK)]


def _layers(name: str) -> list[tuple[int, int, list[tuple]]]:
    data = gzip.decompress((SPRITES / f"{name}.xp").read_bytes())
    count, at, layers = struct.unpack_from("<i", data, 4)[0], 8, []
    for _ in range(count):
        width, height = struct.unpack_from("<ii", data, at)
        cells = [
            (cell[0], cell[1:4], cell[4:7])
            for cell in struct.iter_unpack("<I6B", data[at + 8 : at + 8 + 10 * width * height])
        ]
        layers.append((width, height, cells))
        at += 8 + 10 * width * height
    return layers


def test_every_player_on_foot_has_the_same_rows_on_skis() -> None:
    def loadout(row: dict) -> tuple:
        key = row["key"]
        return key["skin_id"], *(key[f"{slot}_item_id"] for slot in ("head", "chest", "weapon", "shield"))

    def of(kind: int) -> set:
        rows = (row for row in _rows() if row["key"]["presentation_kind_id"] == kind)
        return {loadout(row) for row in rows if row["key"]["mount_id"] == 0}

    # The dog of Wallace is no player.
    assert of(SKI) == {key for key in of(600) if key[0] != GROMIT}
    assert of(SKI_ATTACK) == of(601)
    assert all(row["key"]["mount_id"] == 0 for row in _ski_rows())
    skins = Counter(row["key"]["skin_id"] for row in _ski_rows())
    assert skins == {ADVENTURER: 40, 102: 2, 104: 2, 105: 2, 106: 2, 107: 2}


def test_sheets_show_the_gear_of_their_key() -> None:
    for row in _ski_rows():
        key, name = row["key"], row["source_xp_id"]
        if key["skin_id"] == 107:
            assert name == ("ski-attack-cooker" if key["presentation_kind_id"] == SKI_ATTACK else "ski-cooker")
            continue
        if key["skin_id"] != ADVENTURER:
            assert name == "ski-" + row["profile_id"].split("_")[0]
            continue
        weapon = {0: "0", SWORD: "1"}.get(key["weapon_item_id"], "2")
        worn = [str(int(key[f"{slot}_item_id"] != 0)) for slot in ("chest", "head", "shield")]
        is_swing = key["presentation_kind_id"] == SKI_ATTACK and weapon == "1"
        assert name == ("ski-attack-" if is_swing else "ski-") + "".join(worn) + weapon


@pytest.mark.parametrize("name", sorted({row["source_xp_id"] for row in _ski_rows()}))
def test_sheet_has_native_frames(name: str) -> None:
    layers = _layers(name)
    assert len(layers) == 3
    lengths = [8] if name.startswith("ski-attack-") else [1, 8]
    columns = 2 * sum(lengths)
    # Cooker has an extra row for the wheels. Check against the supplied standing sheet.
    frame_rows = 11 if name.endswith("-cooker") else HEIGHT
    if name.endswith("-cooker"):
        assert _layers("cooker-body")[2][1] == frame_rows * ANGLES
    for width, height, cells in layers:
        assert (width, height) == (WIDTH * columns, frame_rows * ANGLES)
        assert all(cell[0] < 256 for cell in cells)
    digits = [chr(layers[0][2][x * frame_rows * ANGLES][0]) for x in range(1 + len(lengths))]
    assert digits == [str(ANGLES), *map(str, lengths)]
    # Each frame shows something, for the player and for the reflection in water.
    seen = set()
    for i, (_glyph, foreground, background) in enumerate(layers[2][2]):
        if background != MAGENTA and (foreground, background) != (KEY, KEY):
            x, y = divmod(i, frame_rows * ANGLES)
            seen.add((x // WIDTH, y // frame_rows))
    assert len(seen) == columns * ANGLES


def test_table_glides_when_idle_and_strides_when_moving() -> None:
    source = (REPO_ROOT / "scripts/compile_actor_visual_profiles.py").read_text(encoding="utf-8")
    assert re.search(r"LOCOMOTION_PRESENTATIONS = \(PRESENTATION_IDLE_WALK, PRESENTATION_SKI\)", source)
    header = REPO_ROOT / "engine/actor_visual_profile_table.generated.h"
    wanted = {row["profile_id"] for row in _ski_rows()}
    found = set()
    with header.open(encoding="utf-8") as lines:
        for line in lines:
            found |= {name for name in re.findall(r'"([a-z0-9_]+)"', line) if name in wanted}
    assert found == wanted and len(wanted) == 50
