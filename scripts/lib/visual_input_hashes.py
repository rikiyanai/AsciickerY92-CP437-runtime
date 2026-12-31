"""The source/compiler inputs of a compiled actor-visual table."""
import hashlib
import json


def source_input_hashes(root):
    bindings = root / 'assets/actor_visual_profiles/source/profile_bindings.json'
    custom = root / 'assets/actor_visual_profiles/source/custom_source_contract.json'
    stacks = root / 'assets/actor_visual_profiles/source/equipment/profiles.json'
    paths = {
        'scripts/compile_actor_visual_profiles.py',
        'scripts/lib/equipment_profiles.py',
        'scripts/lib/equipment_stack.py',
        'scripts/lib/visual_input_hashes.py',
        bindings.relative_to(root).as_posix(),
        custom.relative_to(root).as_posix(),
    }
    paths.update(row['source_xp'] for row in json.loads(bindings.read_text())['rows'])
    paths.update(row['source_xp'] for row in json.loads(custom.read_text())['entries'])
    if stacks.exists():
        paths.add(stacks.relative_to(root).as_posix())
        paths.update(row['path'] for row in json.loads(stacks.read_text())['sources'].values())
    return {name: hashlib.sha256((root / name).read_bytes()).hexdigest() for name in sorted(paths)}
