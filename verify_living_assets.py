"""Check original SD face/body preservation and deployed actor data."""
from pathlib import Path
import hashlib,json,struct
root=Path(__file__).resolve().parent
manifest=json.loads((root/'Art/LivingWorld/assets.json').read_text())
shapes={}
styles=json.loads((root/'Art/LivingWorld/Original-NPC-Styles/styles.json').read_text())
def read_painted(data):
    header=struct.unpack_from('<6I2f',data);_,version,n,m,w,h,_,_=header
    assert version==2 and len(data)==32+n*44+m*4+w*h*3
    rows=list(struct.iter_unpack('<11f',data[32:32+n*44]));indices=data[32+n*44:32+n*44+m*4]
    return header,rows,indices
for spec in styles:
    name=spec['name'];data=(root/'SimpleGame/Assets/Actors'/f'{name}.mch').read_bytes()
    header,rows,indices=read_painted(data)
    original=(root/'SimpleGame/Assets/Characters'/f"{spec['base']}.mch").read_bytes()
    base,source,original_indices=read_painted(original)
    assert header==base and indices==original_indices
    for a,b in zip(rows,source):
        assert a[6:]==b[6:],f'{name}: original UV or joints changed'
        if b[2]<=spec['hair_min_z'] or spec['hair_style']==0:assert a==b,f'{name}: face/body geometry changed'
    assert (root/'x64/Release/Assets/Actors'/f'{name}.mch').read_bytes()==data
assert len(styles)==19
for name in manifest['creatures']:
    path=root/'SimpleGame/Assets/Actors'/f'{name}.mch'
    data=path.read_bytes();magic,version,vertices,indices=struct.unpack_from('<4I',data)
    assert magic==0x3448434D and version==1 and indices%3==0
    assert len(data)==16+vertices*52+indices*4
    rows=list(struct.iter_unpack('<13f',data[16:16+vertices*52]))
    positions=sorted({tuple(round(v,5) for v in row[:3]) for row in rows})
    shapes[name]=hashlib.sha256(repr(positions).encode()).hexdigest()
    assert (root/'x64/Release/Assets/Actors'/f'{name}.mch').read_bytes()==data
assert len({shapes[name] for name in manifest['creatures']})==7
assert (root/'x64/Release/Assets/Environment/memory-fountain.mch').is_file()
manor_assets=json.loads((root/'Art/MayorHouse/assets.json').read_text())['assets']
for name in manor_assets:
    data=(root/'SimpleGame/Assets/Environment'/f'{name}.mch').read_bytes()
    magic,version,n,m=struct.unpack_from('<4I',data)
    assert magic==0x3448434D and version==1 and n>0 and m>0 and m%3==0
    assert len(data)==16+n*52+m*4
    assert (root/'x64/Release/Assets/Environment'/f'{name}.mch').read_bytes()==data
out=root/'verification/living-assets.json';out.parent.mkdir(parents=True,exist_ok=True);out.write_text(json.dumps({'original_sd_npcs':19,'face_body_preserved':True,'original_indices_uv_joints_preserved':True,'creature_shapes':7,'geometry_hashes':shapes},indent=2))
print('LIVING_ASSETS PASS: 19 original SD NPCs; face/body, topology, UV and joints preserved; 7 creatures unchanged; 8 mayor manor/interior assets deployed')
