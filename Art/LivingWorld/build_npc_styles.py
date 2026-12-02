"""Preserve the original painted SD models; vary only paint and the hair crown."""
from pathlib import Path
import sys,struct,json,hashlib
ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT.parent/'Characters-SD'))
import numpy as np
from PIL import Image
import bpy
import build_sd as sd

NAMES=('mara','toben','ilse','ren','nia','orin','sella','eda','don','juri','kade','mira','bora','yuna','hane','sori','iven','garan','bram')
BASES=('elder','villager','villager','knight','villager','herbalist','villager','villager','villager','villager','villager','villager','villager','villager','knight','herbalist','villager','elder','villager')
PALETTES=(-1,1,7,-1,3,-1,5,0,6,3,1,2,4,3,-1,-1,4,-1,0)
STYLES=(0,1,2,0,3,0,4,2,1,5,3,5,4,2,0,3,4,0,0)
RUNTIME=ROOT.parents[1]/'SimpleGame/Assets'
OUT=ROOT/'Original-NPC-Styles'
HAIR_MIN=1.80

def read(path):
    data=path.read_bytes();header=struct.unpack_from('<6I2f',data);magic,version,n,m,width,height,_,_=header
    assert magic==0x3448434D and version==2
    rows=np.frombuffer(data,dtype='<f4',count=n*11,offset=32).reshape(n,11).copy()
    indices=np.frombuffer(data,dtype='<u4',count=m,offset=32+n*44).copy()
    atlas=np.frombuffer(data,dtype=np.uint8,offset=32+n*44+m*4).reshape(height,width,3).copy()
    return data,header,rows,indices,atlas

def morph(points,style):
    p=points.copy();t=np.clip((p[:,2]-HAIR_MIN)/.32,0,1);w=t*t*(3-2*t)
    if style==1:p[:,0]*=1-.045*w;p[:,2]-=.060*w
    elif style==2:p[:,0]+=.060*w;p[:,2]+=.025*w*np.tanh(p[:,0]*4)
    elif style==3:p[:,0]-=.055*w;p[:,2]+=.025*w*np.sin(p[:,1]*7)
    elif style==4:p[:,2]+=.035*w*np.cos(p[:,0]*7);p[:,1]*=1+.035*w
    elif style==5:p[:,0]*=1+.055*w;p[:,2]-=.035*w
    return p

def hair(rows,style):
    result=rows.copy()
    if not style:return result
    selected=rows[:,2]>HAIR_MIN
    points=rows[selected,:3].astype(float);normals=rows[selected,3:6].astype(float)
    result[selected,:3]=morph(points,style)
    # Transform the existing smooth normals with the same small deformation.
    jacobian=np.zeros((len(points),3,3));eps=1e-4
    for axis in range(3):
        shift=np.zeros_like(points);shift[:,axis]=eps
        jacobian[:,:,axis]=(morph(points+shift,style)-morph(points-shift,style))/(2*eps)
    normals=np.einsum('nij,nj->ni',np.linalg.inv(jacobian).transpose(0,2,1),normals)
    normals/=np.linalg.norm(normals,axis=1)[:,None]
    result[selected,3:6]=normals
    assert np.array_equal(result[~selected],rows[~selected])
    assert np.array_equal(result[:,6:],rows[:,6:])
    return result

def paint(atlas,base,name):
    result=atlas.copy()
    if name=='hane':
        rgb=result.astype(float);lo=rgb.min(axis=2);hi=rgb.max(axis=2)
        steel=(hi-lo<38)&(lo>64)&(hi<232)
        # Same original plate and helmet, with a slightly warmer steel finish.
        rgb[steel]*=np.array((1.04,.99,.90));result=np.clip(np.round(rgb),0,255).astype(np.uint8)
    if name=='garan':
        # Preserve the original chief's face, beard, hands and shading.
        rgb=result.astype(float);red,green,blue=np.moveaxis(rgb,-1,0);yy=np.arange(rgb.shape[0])[:,None]
        cloth=(yy<520)&(yy>225)&(red<green*1.12)&(blue>green*.9)
        rgb[cloth]*=np.array((.90,.97,1.04));result=np.clip(np.round(rgb),0,255).astype(np.uint8)
    return result

def source_hash(rows):
    return hashlib.sha256(rows[rows[:,2]<=HAIR_MIN].tobytes()).hexdigest()

def main():
    OUT.mkdir(parents=True,exist_ok=True);(RUNTIME/'Actors').mkdir(parents=True,exist_ok=True)
    bank=(RUNTIME/'Characters/villager.vct').read_bytes();_,_,count,width,height=struct.unpack_from('<5I',bank)
    palettes=np.frombuffer(bank,dtype=np.uint8,offset=20).reshape(count,height,width,3)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    records=[]
    for index,(name,base,palette,style) in enumerate(zip(NAMES,BASES,PALETTES,STYLES)):
        data,header,original,indices,atlas=read(RUNTIME/'Characters'/f'{base}.mch')
        rows=hair(original,style)
        if palette>=0:atlas=palettes[palette].copy()
        atlas=paint(atlas,base,name)
        target=RUNTIME/'Actors'/f'{name}.mch'
        target.write_bytes(struct.pack('<6I2f',*header)+rows.astype('<f4').tobytes()+indices.astype('<u4').tobytes()+atlas.tobytes())
        image_path=OUT/f'{name}.png';Image.fromarray(atlas[::-1]).save(image_path)
        image=bpy.data.images.load(str(image_path));image.pack();material=sd.node_material(name,image)
        mesh=bpy.data.meshes.new(name);mesh.from_pydata(rows[:,:3].tolist(),[],indices.reshape(-1,3).tolist());mesh.update()
        uv=mesh.uv_layers.new(name='Original SD paint')
        uv.data.foreach_set('uv',rows[indices,6:8].reshape(-1))
        for polygon in mesh.polygons:polygon.use_smooth=True
        mesh.normals_split_custom_set(rows[indices,3:6].tolist())
        joints=mesh.attributes.new('Original Joint',type='FLOAT',domain='POINT');joints.data.foreach_set('value',rows[:,10])
        mesh.materials.append(material)
        obj=bpy.data.objects.new(name,mesh);bpy.context.collection.objects.link(obj)
        obj['original_base']=base;obj['hair_style']=style;obj['palette']=palette
        bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active=obj
        bpy.ops.export_scene.gltf(filepath=str(OUT/f'{name}.glb'),use_selection=True,export_format='GLB')
        obj.location=((index%5)*2.3,(index//5)*2.8,0)
        records.append({'name':name,'base':base,'hair_style':style,'hair_min_z':HAIR_MIN,'palette':palette,'preserved_face_body_hash':source_hash(original)})
        print('ORIGINAL_SD_NPC',name,base,'hair',style,flush=True)
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Original-NPC-Styles.blend'))
    (OUT/'styles.json').write_text(json.dumps(records,indent=2))
    manifest=ROOT/'assets.json';content=json.loads(manifest.read_text());content['npc_style_source']='Original-NPC-Styles/styles.json';content['npc_models']='original painted SD models with paint and hair-only variants';manifest.write_text(json.dumps(content,indent=2))
    print('ORIGINAL_SD_NPCS_COMPLETE',len(records),flush=True)
if __name__=='__main__':main()
