"""Source ownership and exact-key profile compilation for authored layer stacks."""
import hashlib,json
from pathlib import Path
from lib.equipment_stack import Compiler

class Profiles:
    def __init__(self,owner):
        self.owner=owner
        path=owner.REPO_ROOT/'assets/actor_visual_profiles/source/equipment/profiles.json'
        self.doc=json.loads(path.read_text())
        if self.doc.get('schema')!='actor_visual_authored_stacks/v1':raise ValueError('unknown equipment source schema')
        self.sources=self.doc['sources']
        self.sprites={}
        self.hashes={}
        for name,s in self.sources.items():
            data=(owner.REPO_ROOT/s['path']).read_bytes()
            if hashlib.sha256(data).hexdigest()!=s['sha256']:raise ValueError(f'{name}: source hash mismatch')
            sprite=owner._load_xp(owner.REPO_ROOT/s['path'])
            self.sprites[name]=sprite
            if set(map(int,s['raw_layers']))!=set(range(2,len(sprite.layers))):raise ValueError(f'{name}: a visible source layer has no ownership decision')
        self.compiler=Compiler(self.load)

    def load(self,name):
        if name not in self.sources:raise ValueError(f'undeclared source {name}')
        return self.sprites[name]

    def validate_binding(self,row):
        name=row.get('authored_recipe')
        if name not in self.doc['recipes']:raise ValueError(f'missing authored recipe {name}')
        recipe=self.doc['recipes'][name]
        body=next(p for p in recipe['parts'] if p['role']=='body')
        if row['source_xp']!=self.sources[body['source']]['path']:raise ValueError('binding does not identify its source body')
        for part in recipe['parts']:
            source=self.sources.get(part['source'])
            if source is None or part['role'] not in source['roles']:raise ValueError('layer role lacks authored ownership')
        return recipe

    def profile(self,key,row):
        r=self.validate_binding(row)
        frames=r['angles']*r['projections']*sum(r['animations'])
        layers=[]
        base_body=next(p for p in r['parts'] if p['role']=='body')
        base=self.load(base_body['source'])
        def frame_map(part,sprite):
            mapped=[]
            for angle in range(r['angles']):
                for projection in range(r['projections']):
                    for i in range(sum(r['animations'])):
                        f=i
                        if r.get('swoosh'):
                            anim=r['swoosh']['animation']
                            f=sum(base.anim_lens[:anim])+i%base.anim_lens[anim]
                        if part['role']=='mount':
                            anim=part['animation'];local=f
                            if anim is None:
                                anim=0
                                while anim<len(base.anim_lens)-1 and local>=base.anim_lens[anim]:local-=base.anim_lens[anim];anim+=1
                            f=sum(sprite.anim_lens[:anim])+local%sprite.anim_lens[anim]
                        mapped.append(angle*sprite.frame_cols+projection*sum(sprite.anim_lens)+f)
            return mapped
        for part in r['parts']:
            source=self.sources[part['source']];sprite=self.load(part['source'])
            for li in map(int,source['raw_layers']):
                # Each declared layer retains its identity in the compiled
                # table, including model-only adjustments and rear/front mounts.
                raw=source['raw_layers'][str(li)]
                cache=(part['source'],li)
                if cache not in self.hashes:self.hashes[cache]=self.owner._source_layer_sha256(sprite,li)
                layers.append(dict(source_xp=source['path'],source_xp_id=Path(source['path']).stem,
                    source_kind='VERIFIED_STATE_LAYER',layer_index=li,
                    render_operations=['seed_l2_base_accumulator'] if li==2 else ['ordinal_overlay_merge_into_l2'],
                    render_operation_mask=1 if li==2 else 2,
                    semantic_contributions=[raw],contract_review_unit_id=source['review_unit'],
                    source_layer_sha256=self.hashes[cache],required=True,
                    anim_lens=sprite.anim_lens,frame_map=frame_map(part,sprite),frame_map_count=frames))
        # A detached attack overlay remains a source-owned XP layer.
        if r.get('swoosh'):
            sw=r['swoosh'];source=self.sources[sw['source']];sprite=self.load(sw['source'])
            li=len(sprite.layers)-1 if sw['drawn'] else 2
            if not any(l['source_xp']==source['path'] and l['layer_index']==li for l in layers):
                mapping=[a*sprite.frame_cols+p*sum(sprite.anim_lens)+f for a in range(r['angles']) for p in range(r['projections']) for f in range(sum(r['animations']))]
                layers.append(dict(source_xp=source['path'],source_xp_id=Path(source['path']).stem,source_kind='VERIFIED_STATE_LAYER',layer_index=li,render_operations=['seed_l2_base_accumulator'],render_operation_mask=1,semantic_contributions=['attack_overlay'],contract_review_unit_id=source['review_unit'],source_layer_sha256=self.owner._source_layer_sha256(sprite,li),required=True,anim_lens=sprite.anim_lens,frame_map=mapping,frame_map_count=frames))
        kind=key['presentation_kind_id']
        body=next(p for p in r['parts'] if p['role']=='body')
        source=self.sources[body['source']]
        if row['walks'] and len(r['animations'])<2:
            raise ValueError('walking presentation requires the second native animation')
        moving=1 if row['walks'] else 0
        profile=dict(id=row['profile_id'],key=key,angles=r['angles'],projs=r['projections'],anim_lens=r['animations'],atlas_frames=frames,
            playback=row['playback'],
            steady_frame_index=r['animations'][0]-1 if row['playback']=='forward_clamp' else 0,
            locomotion_anim_track=[0,0,moving,moving] if row['walks'] else [0,0,0,0],
            timeline_source_xp=source['path'],timeline_source_xp_id=Path(source['path']).stem,
            timeline_source_kind='VERIFIED_STATE_LAYER',timeline_frame_map=frame_map(base_body,base),layers=layers,
            authored_recipe=r)
        provenance=dict(profile_id=row['profile_id'],composition_kind='authored_layer_stack',source_contract_kind='authored_stack',source_xp=source['path'],source_xp_id=Path(source['path']).stem,source_commit=self.doc['source_revision'],key=key)
        return profile,provenance

    def cells(self,profile):
        header,cells,meta=self.compiler.compile(profile['authored_recipe'])
        return dict(header,key=profile['key'],profile_id=profile['id']),cells,meta
