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
