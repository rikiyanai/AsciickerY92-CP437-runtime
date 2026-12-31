"""Server-derived equipment reachability and raw source ownership regression tests."""
import copy,importlib.util,json,sys
from pathlib import Path
import pytest
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'scripts'))

def compiler():
    spec=importlib.util.spec_from_file_location('equipment_candidate_compiler',ROOT/'scripts/compile_actor_visual_profiles.py')
    c=importlib.util.module_from_spec(spec);spec.loader.exec_module(c)
    return c

def test_deleting_authored_row_cannot_delete_server_requirement(tmp_path):
    c=compiler();server,keys=c._server_reachable_keys()
    doc=json.loads(c.PROFILE_BINDINGS.read_text())
    index=next(i for i,r in enumerate(doc['rows']) if r['key']['head_item_id']==440)
    doc['rows'].pop(index);doc['row_count']=len(doc['rows'])
    p=tmp_path/'missing.json';p.write_text(json.dumps(doc));c.PROFILE_BINDINGS=p
    with pytest.raises(SystemExit,match='missing|coverage|exact|server'):
        c._profile_bindings(server,keys)

def test_every_playable_server_skin_publishes_shared_mixed_equipment():
    c=compiler();server,keys=c._server_reachable_keys()
    full={p['skin_definition_id'] for p in server['catalog_profiles'] if p['slug']!='gromit_companion'}
    assert len(full)>=5
    for skin in full:
        assert any(k['skin_id']==skin and k['head_item_id']==440 and k['weapon_item_id']==441 and k['mount_id']==972 and k['chest_item_id'] and k['shield_item_id'] for k in keys),skin

def test_raw_visible_layer_requires_explicit_ownership():
    c=compiler();p=c._equipment_owner()
    recipe=next(r for r in p.doc['recipes'].values() if any(x['role']=='mount' for x in r['parts']))
    row={'authored_recipe':recipe['name'],'source_xp':p.sources[next(x['source'] for x in recipe['parts'] if x['role']=='body')]['path']}
    part=next(x for x in recipe['parts'] if x['role']=='mount')
    p.sources[part['source']]['roles']=[]
    with pytest.raises(ValueError,match='ownership'):
        p.validate_binding(row)

@pytest.mark.parametrize('field',['anchors','animations','angles','projections'])
def test_recipe_cannot_redefine_xp_frame_contract(field):
    c=compiler();p=c._equipment_owner()
    recipe=copy.deepcopy(next(iter(p.doc['recipes'].values())))
    if field=='anchors':recipe[field][0][1]+=1
    elif field=='animations':recipe[field][0]+=1
    else:recipe[field]+=1
    with pytest.raises(ValueError,match='anchors|topology'):
        p.compiler.compile(recipe)

@pytest.mark.parametrize('relative',[
    'scripts/lib/equipment_stack.py',
    'assets/actor_visual_profiles/source/equipment/profiles.json',
])
def test_compiled_input_hash_tracks_compositor_and_authored_content(tmp_path,relative):
    from lib.visual_input_hashes import source_input_hashes
    # Copy the real input closure, then alter one actual input without changing
    # bindings or the server keyset. No live candidate files are modified.
    before=source_input_hashes(ROOT)
    for name in before:
        path=tmp_path/name;path.parent.mkdir(parents=True,exist_ok=True)
        path.write_bytes((ROOT/name).read_bytes())
    spec=importlib.util.spec_from_file_location('equipment_freshness_checker',ROOT/'scripts/check_actor_visual_table_coverage.py')
    checker=importlib.util.module_from_spec(spec);spec.loader.exec_module(checker)
    checker.REPO_ROOT=tmp_path
    paths=(checker.DEFAULT_TABLE,checker.DEFAULT_REACHABILITY,
           checker.DEFAULT_BINDINGS,checker.DEFAULT_CONTRACT_FREEZE,
           checker.DEFAULT_CELL_DECISIONS,checker.DEFAULT_CUTOVER_RECEIPT)
    checker._check_freshness(*paths)
    path=tmp_path/relative;path.write_bytes(path.read_bytes()+b'\n')
    after=source_input_hashes(tmp_path)
    assert after[relative]!=before[relative]
    assert {k for k in before if before[k]!=after[k]}=={relative}
    with pytest.raises(SystemExit,match='compiled XP/compiler inputs'):
        checker._check_freshness(*paths)
