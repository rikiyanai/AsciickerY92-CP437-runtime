# Shared source-owned equipment

The C++ catalog permits hat 440, wand 441 and broom item 442/mount 972 on every
playable character. Existing armor and shields remain independent equipment.
The server publishes the appearance IDs. The client selects an exact compiled
row and composes the ordered body/wearable/mount result, without character or
kit-specific selection branches.

Required keys come from the actual server runtime/catalog enumeration:

```
python scripts/dump_actor_visual_reachability.py --check
python scripts/check_actor_visual_sources.py
python scripts/compile_actor_visual_profiles.py
python scripts/check_actor_visual_table_coverage.py
bash scripts/test_world_item_sources.sh
```

`assets/actor_visual_profiles/source/equipment/profiles.json` owns authored XP
references, every visible raw layer and native composition operations. It is
content to validate against the server, not an authority that can erase required
states. The original 253 bindings and frozen upstream UV ledger remain intact.
New recipes retain source hashes and the exact Rust source revision; the two
ports share the same native XP, map pickup table and projectile definition data.

The producer is the Rust port's engine-port/scripts/equipment directory. Its
export_equipment example writes native source recipes and separate rendered
cell oracles. sync_cp437.py copies only source XP/configuration/recipes to this
repository; the CP437 compiler produces its own cells. Production stores exact
cells using shared value/frame pools and packed lossless varint runs. The
production decoder rejects malformed offsets, values and incomplete frames.

Use the canonical `/y92-sprite-authoring-guide` from the private skills repository
and the public
[XP Sprite Inspector](https://github.com/rikiyanai/AsciickerY92-normalized-xp-sprite-inspector)
for body-region UV ownership. New viewer annotations never amend the frozen
original contract or certify human approval. Native viewer checks, byte parity
and server tests remain distinct from headed gameplay and device performance.

Loose mounts retain their authored projection origin. Only placeable blocks
must obey the block anchor and collision-size rules. Applying that block-only
rule to ordinary equipment hid original wolf/bee and new broom pickups.
