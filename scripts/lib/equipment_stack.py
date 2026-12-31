"""Compile declared native XP layer stacks without character-specific drawing.

The recipe is authored profile content. The server's C++ enumeration, not the
recipe document, determines the required keys. Golden comparison with the Rust
Canvas compiler is performed for every exported recipe before publication.
"""
from collections import Counter
from functools import lru_cache

KEY=(255,255,85)
THROUGH=(255,0,255)
CYAN=(0,255,255)
FILL={219:(0,1,2,3),220:(2,3),221:(0,2),222:(1,3),223:(0,1)}
EMPTY=(32,KEY,KEY)

def over(below,above):
    g,f,b=above
    ft,bt=f==THROUGH,b==THROUGH
    blank=g in (0,32,255)
    if (blank and bt) or (g==219 and ft) or (ft and bt):return below
    if blank or g==219:return g,KEY if ft else f,KEY if bt else b
    if not ft and not bt:return above
    q=[below[1] if i in FILL.get(below[0],()) else below[2] for i in range(4)]
    seen=[q[i] for i in range(4) if (i in FILL.get(g,()))==ft]
    stay=max(seen,key=lambda c:seen.count(c)) if seen else KEY
    return (g,stay,b) if ft else (g,f,stay)

class Compiler:
    def __init__(self,load):
        self.load=lru_cache(maxsize=None)(load)
        self.pieces={}
        self.compiled={}
        self.cell_values={}

    @staticmethod
    def merge(sprite,below,above,key,last=True):
        result=sprite._merge_raw_cell(below,above,key,last)
        # Native layer composition retains transparent space beside a half
        # swoosh. Treating that palette sentinel as a colour paints a border.
        if last and above[1]==CYAN and above[0] in (220,221,222,223) and above[2]==key[2]:
            mask={220:3,221:5,222:10,223:12}[above[0]]
            hidden=below[2]==THROUGH
            fg=255 if hidden or below[1]==key[2] else sprite._rgb2pal(below[1])
            bg=255 if hidden or below[2]==key[2] else sprite._rgb2pal(below[2])
            a=sprite._average_glyph_transp(below[0],fg,bg,mask)
            b=sprite._average_glyph_transp(below[0],fg,bg,15^mask)
            if a==255 or b==255:result=(result[0],result[1],key[2])
        return result

    def piece(self,source,role):
        key=source,role
        if key in self.pieces:return self.pieces[key]
        s=self.load(source)
        raw=list(s.layers[2].cells)
        if role not in ('gear','swoosh'):
            for i,layer in enumerate(s.layers[3:],3):
                raw=[self.merge(s,b,o,k,i==len(s.layers)-1) for b,o,k in zip(raw,layer.cells,s.layers[0].cells)]
        def frames(raw):
            out=[]
            for a in range(s.angles):
                for col in range(s.frame_cols):
                    cells=[]
                    for x in range(s.frame_width):
                        for y in range(s.frame_height):
                            i=(col*s.frame_width+x)*s.height+a*s.frame_height+y
                            g,f,b=raw[i]
                            if role not in ('gear','swoosh') and b==THROUGH and f!=CYAN:continue
                            k=s.layers[0].cells[i][2]
                            dst=KEY if role in ('gear','swoosh') else THROUGH
                            f=dst if f==k else f
                            b=dst if b==k else b
                            if f!=THROUGH or b!=THROUGH:cells.append((x,y,(g,f,b)))
                    out.append(cells)
            return out
        p=dict(sprite=s,frames=frames(raw),model=frames(s.layers[3].cells) if role in ('gear','swoosh') and len(s.layers)>3 else None)
        self.pieces[key]=p
        return p

    def compile(self,recipe):
        name=recipe['name']
        if name in self.compiled:return self.compiled[name]
        parts=[(p,self.piece(p['source'],p['role'])) for p in recipe['parts']]
        body=next(piece for part,piece in parts if part['role']=='body')
        largest=body
        for part,piece in parts:
            s=piece['sprite'];b=largest['sprite']
            if part['role']!='mount' and s.frame_width*s.frame_height>b.frame_width*b.frame_height:largest=piece
            if part['role']!='mount' and (s.angles,s.projs,s.anim_lens)!=(body['sprite'].angles,body['sprite'].projs,body['sprite'].anim_lens):
                raise ValueError(f"{name}: incompatible source topology: {part['source']}")
        big=largest['sprite'];bw,bh=big.frame_width,big.frame_height
        if [bw,bh]!=[recipe['width'],recipe['height']]:raise ValueError(f'{name}: canvas does not match native recipe')
        half=sum(big.anim_lens)
        cells=[];metadata=[]
        sw=recipe.get('swoosh')
        animations=list(big.anim_lens)
        if sw:
            s=self.load(sw['source'])
            if (s.angles,s.projs)!=(big.angles,big.projs) or s.frame_width>bw or s.frame_height>bh:
                raise ValueError(f'{name}: incompatible swoosh topology')
            if not 0<=sw['animation']<len(big.anim_lens):
                raise ValueError(f'{name}: invalid source animation')
            animations=s.anim_lens[:1]
        if (recipe['angles'],recipe['projections'],recipe['animations'])!=(big.angles,big.projs,animations):
            raise ValueError(f'{name}: declared topology does not match XP sources')
        # Native Canvas inherits the largest sheet's L0 anchors. A recipe may
        # describe those anchors, but cannot redefine the source's ground/ref.
        def digit(x,y):
            g=big.layers[0].cells[x*big.height+y][0]
            return g-48 if 48<=g<=57 else g-65+10 if 65<=g<=90 else -1
        anchors=[[bw,0,0],[bw,2*bh,0]]
        for reflection in range(2):
            y=digit(reflection,1) if big.height>1 and big.width>reflection else -1
            if 0<=y<=2*bh:anchors[reflection][1]=2*bh-y if reflection else y
            z=digit(reflection,2) if big.height>2 and big.width>reflection else -1
            if z>=0:anchors[reflection][2]=-z
        if recipe['anchors']!=anchors:
            raise ValueError(f'{name}: declared anchors do not match XP sources')
        output_half=sum(recipe['animations'])
        for angle in range(big.angles):
            for refl in range(big.projs):
                for frame in range(output_half):
                    f=frame
                    if sw:
                        i=sw['animation'];f=sum(big.anim_lens[:i])+frame%big.anim_lens[i]
                    col=f+refl*half
                    canvas=[EMPTY]*(bw*bh)
                    def corner(s):return (bw-s.frame_width)//2,0 if refl else bh-s.frame_height
                    def from_crown(points):
                        crown=recipe['crown']
                        if not crown:return set()
                        s=body['sprite'];left,top=corner(s)
                        return {(left+crown['columns'][angle]+c,top+(s.frame_height-1-crown['row']-r if refl else crown['row']+r)) for r,c in points}
                    def changes(part):return [a for a in part['adjustments'] if angle in a['angles'] and f in a['frames']]
                    def shown(part,piece,model=False):
                        s=piece['sprite'];rules=changes(part)
                        if not part['single'] and any(r['offset']!=[0,0] or r['is_behind'] for r in rules):return []
                        left,top=corner(s)
                        left+=sum(r['offset'][0] for r in rules)
                        top+=sum((1 if refl else -1)*r['offset'][1] for r in rules)
                        mask=from_crown([q for r in rules for q in r['mask']])
                        fill=from_crown([q for r in rules for q in r['fill']])
                        frames=piece['model'] if model else piece['frames']
                        if frames is None:return []
                        out=[]
                        for x,y,(g,fg,bg) in frames[angle*s.frame_cols+col]:
                            xy=x+left,y+top
                            if xy in mask:continue
                            if part['single'] and xy in fill:
                                if fg==THROUGH:fg=bg
                                elif bg==THROUGH:bg=fg
                            out.append((*xy,(g,fg,bg)))
                        return out
                    def put(items,swoosh=False):
                        for x,y,c in items:
                            if 0<=x<bw and 0<=y<bh:
                                i=y*bw+x
                                if swoosh and c[1]==CYAN:canvas[i]=self.merge(big,canvas[i],c,(32,KEY,KEY),True)
                                else:canvas[i]=over(canvas[i],c)
                    hidden=set();behind=[];above=[]
                    for part,piece in parts:
                        if part['role'] not in ('gear','swoosh'):continue
                        places=shown(part,piece)
                        for r in changes(part):
                            hidden|=from_crown(r['covers'])
                            if r['hides_body'] and part['role']=='gear' and part['single']:hidden|={(x,y) for x,y,c in places}
                        if any(r['is_behind'] for r in changes(part)):behind.append((places,part['role']=='swoosh'))
                        else:
                            if recipe['model']:
                                own=shown(part,piece,True);xy={(x,y) for x,y,c in own}
                                places=[c for c in places if c[:2] not in xy]+own
                            above.append((places,part['role']=='swoosh'))
                    def mounts(selected):
                        for part,piece in selected:
                            if part['role']!='mount':continue
                            s=piece['sprite'];anim=part['animation']
                            fi=f
                            if anim is None:
                                anim=0
                                while anim<len(big.anim_lens)-1 and fi>=big.anim_lens[anim]:fi-=big.anim_lens[anim];anim+=1
                            else:fi=f
                            mapped=sum(s.anim_lens[:anim])+fi%s.anim_lens[anim]+refl*sum(s.anim_lens)
                            left,top=corner(s)
                            put([(x+left,y+top,c) for x,y,c in piece['frames'][angle*s.frame_cols+mapped]])
                    at=next(i for i,(p,_) in enumerate(parts) if p['role']=='body')
                    mounts(parts[:at])
                    for places,is_swoosh in behind:put(places,is_swoosh)
                    left,top=corner(body['sprite'])
                    put([(x+left,y+top,c) for x,y,c in body['frames'][angle*body['sprite'].frame_cols+col] if (x+left,y+top) not in hidden])
                    mounts(parts[at:])
                    for places,is_swoosh in above:put(places,is_swoosh)
                    heights=[]
                    for y in range(bh):
                        for x in range(bw):
                            i=(col*bw+x)*big.height+angle*bh+y
                            glyph=big.layers[1].cells[i][0]
                            heights.append(glyph-48 if 48<=glyph<=57 else glyph-65+10 if 65<=glyph<=90 else 255)
                    out=[]
                    for y in range(bh-1,-1,-1):
                        for x in range(bw):
                            i=y*bw+x;g,fg,bg=canvas[i]
                            def colour(c):
                                if c==CYAN:return 254
                                if bg==THROUGH or c==KEY:return 255
                                return big._quantize(c,400 if refl else 255)&255
                            out.append((g,colour(fg),colour(bg),heights[i]))
                    if sw:
                        s=self.load(sw['source']);layer=len(s.layers)-1 if sw['drawn'] else 2
                        mapped=angle*s.frame_cols+refl*sum(s.anim_lens)+frame
                        over_cells=s.frame_cells(layer,mapped)
                        for y in range(s.frame_height):
                            for x in range(s.frame_width):
                                c=over_cells[y*s.frame_width+x]
                                # Native with_swoosh copies visible cells over the base atlas.
                                invisible=(c[0] in (0,32,255) and c[2]==255) or (c[0]==219 and c[1]==255) or (c[1]==255 and c[2]==255)
                                if not invisible:out[y*bw+x]=c
                    cells.extend(out)
                    metadata.append((tuple(recipe['anchors'][refl]),(0,0)))
        # Reuse equal immutable cells across recipes. Keeping a fresh Python
        # tuple for every repeated transparent/ink cell used several GB.
        cells=[self.cell_values.setdefault(cell,cell) for cell in cells]
        result=(dict(width=bw,height=bh,frames=len(metadata)),cells,metadata)
        self.compiled[name]=result
        return result
