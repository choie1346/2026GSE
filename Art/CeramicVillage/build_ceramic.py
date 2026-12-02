"""Reference-based ceramic houses and living landscape meshes for the game."""
from pathlib import Path
from math import pi,sin,cos
import sys
import json
import argparse

import bpy
import numpy as np
from mathutils import Vector

ROOT=Path(__file__).resolve().parent
sys.path.insert(0,str(ROOT.parent/'VillageHouse'))
import build_house as h

HOUSES=(
    ('house-red','Gabled house',(1.20,1.10,.75),(.38,.040,.069)),
    ('house-teal','Cottage',(1.18,1.05,.38),(.056,.26,.24)),
    ('house-blue','Wide house',(1.44,1.12,.72),(.095,.20,.34)),
    ('house-plum','Tall house',(.98,1.03,1.05),(.235,.085,.22)),
    ('house-moss','Hipped roof',(1.27,1.12,.72),(.19,.30,.095)),
    ('house-sand','House with side wing',(1.12,1.10,.76),(.49,.25,.07)),
)
NATURE=('round-tree','pine','round-rock','angular-rock','stone-spire','shrub','grass-tuft','stone-path','grass-tile','dirt-tile','water-tile')


def smooth_sphere(name,p,size,material):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=16,location=p)
    obj=bpy.context.object;obj.scale=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    h.finish(obj,name,material,0)
    for poly in obj.data.polygons:poly.use_smooth=True
    return obj


def cylinder(name,p,radius,depth,material,top=None):
    bpy.ops.mesh.primitive_cone_add(vertices=24,radius1=radius,radius2=radius if top is None else top,depth=depth,location=p)
    obj=bpy.context.object;h.finish(obj,name,material,.035)
    for poly in obj.data.polygons:poly.use_smooth=True
    return obj


def ceramic_materials():
    for material in h.MATERIALS.values():
        nodes=material.node_tree.nodes
        bs=nodes.get('Principled BSDF')
        bs.inputs['Roughness'].default_value=.32
        bs.inputs['Coat Weight'].default_value=.24
        bs.inputs['Coat Roughness'].default_value=.27
        for link in list(material.node_tree.links):
            if link.to_socket==bs.inputs['Normal']:material.node_tree.links.remove(link)


def bake_shape(objects,scale):
    deps=bpy.context.evaluated_depsgraph_get()
    result=[]
    for obj in objects:
        data=bpy.data.meshes.new_from_object(obj.evaluated_get(deps),depsgraph=deps)
        data.transform(obj.matrix_world)
        for v in data.vertices:
            v.co.x*=scale[0];v.co.y*=scale[1]
            if v.co.z>1.40:v.co.z=1.40+(v.co.z-1.40)*scale[2]
        data.update()
        target=bpy.data.objects.new(obj.name,data)
        bpy.context.collection.objects.link(target);result.append(target)
        bpy.data.objects.remove(obj,do_unlink=True)
    return result


def build_house(index):
    name,title,scale,color=HOUSES[index]
    before=set(bpy.context.scene.objects)
    h.build()
    objects=list(set(bpy.context.scene.objects)-before)
    h.MATERIALS['Roof'].node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*color,1)
    walls=((.70,.69,.53),(.65,.73,.64),(.75,.70,.58),(.73,.61,.60),(.69,.72,.59),(.72,.58,.40))
    h.MATERIALS['Plaster'].node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*walls[index],1)
    h.MATERIALS['Tile seam'].node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=(*(np.array(color)*1.15),1)
    ceramic_materials()
    for obj in list(objects):
        if index==1 and obj.name.startswith(('Inset arched glass','Arched timber','Window centre','Window horizontal')):
            coords=[obj.matrix_world@Vector(v) for v in obj.bound_box]
            if min(v.z for v in coords)>1.5:
                objects.remove(obj);bpy.data.objects.remove(obj,do_unlink=True);continue
        if obj.name.startswith(('Entrance door','Door stone','Door lintel','Doorstep','Recessed wooden','Door handle')):
            obj.location.x*=1.35;obj.scale.x*=1.35
        for modifier in obj.modifiers:
            if modifier.type=='BEVEL':
                modifier.width*=2.0;modifier.segments=4
    if index==4:
        for obj in list(objects):
            if obj.name.startswith(('Front pitched roof','Rear pitched roof','Plaster gable','Roof ridge cap','Fine roof tile joint','Ochre gable fascia')):
                objects.remove(obj);bpy.data.objects.remove(obj,do_unlink=True)
        extra=set(bpy.context.scene.objects)
        h.roof('Front hip roof',(-1.52,-1.14,2.58),(1.52,-1.14,2.58),(.65,0,3.48),(-.65,0,3.48))
        h.roof('Rear hip roof',(-.65,0,3.48),(.65,0,3.48),(1.52,1.14,2.58),(-1.52,1.14,2.58))
        h.mesh('Left hip roof',[(-1.52,-1.14,2.58),(-.65,0,3.48),(-1.52,1.14,2.58)],[(0,1,2)],'Roof',.020)
        h.mesh('Right hip roof',[(1.52,1.14,2.58),(.65,0,3.48),(1.52,-1.14,2.58)],[(0,1,2)],'Roof',.020)
        objects+=list(set(bpy.context.scene.objects)-extra)
    if index==5:
        extra=set(bpy.context.scene.objects)
        h.box('Side wing',(1.70,.13,.69),(1.0,1.60,1.38),'Plaster',.05)
        h.box('Wing foundation',(1.70,.13,.10),(1.06,1.66,.20),'Trim',.03)
        h.roof('Wing lean-to roof',(1.25,-.82,1.70),(2.35,-.82,1.43),(2.35,1.08,1.43),(1.25,1.08,1.70))
        h.window(1.75,-.687,.46,.27,.63)
        objects+=list(set(bpy.context.scene.objects)-extra)
    return name,title,bake_shape(objects,scale)


def natural_materials():
    h.material('Tree crown',(.28,.51,.075),.36)
    h.material('Tree trunk',(.21,.105,.037),.42)
    h.material('Pine green',(.095,.235,.145),.39)
    h.material('Pine highlight',(.13,.28,.17),.39)
    h.material('Stone gray',(.31,.335,.35),.43)
    h.material('Stone warm',(.39,.35,.28),.43)
    h.material('Stone light',(.41,.44,.45),.43)
    h.material('Grass',(.29,.48,.14),.43)
    h.material('Earth',(.48,.285,.115),.48)
    h.material('Water',(.12,.48,.62),.20)
    h.material('Water rim',(.28,.65,.72),.25)
    h.material('Path base',(.22,.23,.19),.46)
    ceramic_materials()


def tuft(x=0,y=0,z=0,scale=1):
    for i,lean in enumerate((-.16,0,.16)):
        obj=smooth_sphere('Short rounded grass blade',(x+lean*.28*scale,y,z+.13*scale),(.033*scale,.034*scale,(.12+i%2*.035)*scale),'Grass')
        obj.rotation_euler.y=lean*3


def boulder(name,p,size,seed,material='Stone gray'):
    rng=np.random.default_rng(seed)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2,radius=1,location=p)
    obj=bpy.context.object
    for v in obj.data.vertices:
        v.co*=1+rng.uniform(-.10,.10)
        v.co.z=max(v.co.z,-.65)
    obj.scale=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    h.finish(obj,name,material,.065)
    for face in obj.data.polygons:face.use_smooth=True
    return obj


def build_nature(name):
    before=set(bpy.context.scene.objects)
    if name=='round-tree':
        cylinder('Tapered living trunk',(0,0,.88),.18,1.76,'Tree trunk',.125)
        smooth_sphere('Single rounded canopy',(0,0,2.0),(1.04,1.01,1.12),'Tree crown')
        for i,(r,z) in enumerate(((.27,.24),(.20,.55),(.13,.78))):
            smooth_sphere('Small companion shrub',(-.48,-.32,z),(r,r,r*.9),'Tree crown')
    elif name=='pine':
        cylinder('Pine trunk',(0,0,1.02),.19,2.04,'Tree trunk',.12)
        for tier in range(6):
            radius=1.05-tier*.135;z=1.04+tier*.49
            vertices=[];segments=24
            for ring in range(3):
                for i in range(segments):
                    a=2*pi*i/segments
                    r=(.07,.63,1.0)[ring]*radius
                    height=z+(.96,.46,0)[ring]
                    if ring==2:
                        r*=1.0 if i%2==0 else .70
                        height+=-.12 if i%2==0 else .18
                    vertices.append((r*cos(a),r*sin(a),height))
            faces=[]
            for ring in range(2):
                for i in range(segments):faces.append((ring*segments+i,(ring+1)*segments+i,(ring+1)*segments+(i+1)%segments,ring*segments+(i+1)%segments))
            faces += [tuple(range(segments)),tuple(range(48,72))[::-1]]
            obj=h.mesh('Layered pointed pine foliage',vertices,faces,'Pine green' if tier%2 else 'Pine highlight',.016)
            for p in obj.data.polygons:p.use_smooth=True
    elif name=='round-rock':
        boulder('Large rounded stone',(0,0,.55),(.78,.61,.79),11)
        boulder('Companion pebble',(-.68,-.25,.18),(.30,.28,.28),12,'Stone light')
    elif name=='angular-rock':
        boulder('Low warm stone',(0,0,.34),(.67,.56,.53),21,'Stone warm')
        boulder('Small gray stone',(.49,.05,.18),(.28,.25,.29),22)
    elif name=='stone-spire':
        rings=((.12,.43,.36,-.07),(.63,.44,.37,-.07),(.68,.33,.30,0),(1.48,.32,.29,0),(1.54,.24,.25,.06),(2.36,.20,.21,.06),(2.48,.08,.09,.02))
        vertices=[(offset+rx*cos(i*pi/4),ry*sin(i*pi/4),z) for z,rx,ry,offset in rings for i in range(8)]
        faces=[(r*8+i,r*8+(i+1)%8,(r+1)*8+(i+1)%8,(r+1)*8+i) for r in range(len(rings)-1) for i in range(8)]
        faces += [tuple(range(8))[::-1],tuple(range(48,56))]
        h.mesh('Faceted stepped standing stone',vertices,faces,'Stone warm',.045)
        boulder('Spire foundation',(.02,0,.18),(.84,.63,.28),32)
        boulder('Spire companion',(.65,.10,.26),(.27,.25,.40),33,'Stone light')
    elif name=='shrub':
        for x,y,r in ((-.24,0,.32),(.19,-.05,.35),(0,.1,.30)):
            smooth_sphere('Rounded shrub',(x,y,r*.7),(r,r,r),'Tree crown')
    elif name=='grass-tuft':tuft(scale=1.15)
    elif name=='stone-path':
        h.box('Rounded path substrate',(0,0,.07),(2.10,2.10,.14),'Path base',.10)
        rng=np.random.default_rng(43)
        for row in range(5):
            for col in range(5):
                x=-.83+col*.41+(row%2)*.055;y=-.83+row*.415
                obj=smooth_sphere('Smooth path cobble',(x,y,.15),(.205+rng.uniform(-.02,.025),.19+rng.uniform(-.025,.02),.105),'Stone gray' if (row+col)%3 else 'Stone warm')
                obj.rotation_euler.z=rng.uniform(-.25,.25)
        for x,y in ((-.63,.46),(.51,-.63),(.82,.43)):tuft(x,y,.17,.65)
    elif name in ('grass-tile','dirt-tile'):
        mat='Grass' if name=='grass-tile' else 'Earth'
        h.box('Soft terrain tile',(0,0,.09),(2.1,2.1,.18),mat,.13)
        rng=np.random.default_rng(13)
        for i in range(11):
            x,y=rng.uniform(-.83,.83,2)
            if name=='grass-tile':tuft(x,y,.18,.65)
            else:smooth_sphere('Tiny earth pebble',(x,y,.19),(.025,.028,.017),'Stone warm')
    elif name=='water-tile':
        outline=[]
        for a in np.linspace(0,2*pi,81):
            x=np.sign(cos(a))*abs(cos(a))**.55
            y=np.sign(sin(a))*abs(sin(a))**.55
            outline.append((x*(1+.035*sin(a*5)),y*(1+.04*sin(a*4+.7)),.18))
        h.line('Continuous fluid cyan rim',outline,.075,'Water rim')
        vertices=[(0,0,.15)]+[(x*.95,y*.95,.15+.012*sin(x*4+y*3)) for x,y,_ in outline[:-1]]
        h.mesh('Smooth blue water surface',vertices,[(0,i+1,(i+1)%80+1) for i in range(80)],'Water',0)
        h.box('Basin underside',(0,0,.065),(1.91,1.91,.13),'Water',.17)
        for i in range(5):
            points=[(-.67+j*.04,-.63+i*.30+.10*sin(j*.18+i),.166+.008*sin(j*.31+i)) for j in range(30+i)]
            h.line('Soft curved water highlight',points,.008,'Water rim')
    return name,name.replace('-',' ').title(),list(set(bpy.context.scene.objects)-before)


def studio(scene):
    h.material('Studio',(.56,.45,.29),.65)
    floor=h.box('Studio floor',(0,0,-.10),(100,100,.12),'Studio',.01)
    floor.hide_set(True)
    scene.world=bpy.data.worlds.new('Warm ceramic studio');scene.world.use_nodes=True
    scene.world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.73,.78,.85,1)
    scene.world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.55
    light=bpy.data.lights.new('Large warm softbox','AREA');light.energy=550;light.size=5.0
    obj=bpy.data.objects.new('Large warm softbox',light);scene.collection.objects.link(obj);obj.location=(-3,-4,7)
    obj.rotation_euler=(Vector((0,0,1.4))-obj.location).to_track_quat('-Z','Y').to_euler()
    camera=bpy.data.cameras.new('Asset camera');camera.type='ORTHO';camera.ortho_scale=5.8
    obj=bpy.data.objects.new('Asset camera',camera);scene.collection.objects.link(obj);scene.camera=obj
    scene.render.engine='CYCLES';scene.cycles.samples=16
    scene.render.resolution_x=800;scene.render.resolution_y=800
    scene.view_settings.view_transform='AgX'
    return floor


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--previews',nargs='*')
    selected=parser.parse_args().previews
    h.OUT=ROOT
    bpy.ops.wm.read_factory_settings(use_empty=True)
    entries=[]
    for i in range(len(HOUSES)):
        name,title,objects=build_house(i)
        h.export(name,objects);entries.append((name,title,objects))
    natural_materials()
    for name in NATURE:
        entry=build_nature(name);h.export(name,entry[2]);entries.append(entry)
    scene=bpy.context.scene
    for index,(name,title,objects) in enumerate(entries):
        root=bpy.data.objects.new(title,None);scene.collection.objects.link(root)
        for obj in objects:obj.parent=root
        root.location=((index%6)*6,(index//6)*6,0)
        root['runtime_asset']=name+'.mch'
    floor=studio(scene)
    before=set(scene.objects)
    bpy.ops.import_scene.gltf(filepath=str(ROOT.parent/'Characters-SD/hero.glb'))
    comparison=list(set(scene.objects)-before)
    context=bpy.data.objects.new('Hero scale reference',None);scene.collection.objects.link(context)
    for obj in comparison:
        if obj.parent not in comparison:obj.parent=context
    context.location=(-.18,-2.0,0);context.scale=(1.12/2.45,)*3
    for image in bpy.data.images:
        if image.source=='FILE' and not image.packed_file:image.pack()
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.object.select_all(action='DESELECT')
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                area.spaces.active.shading.type='MATERIAL'
                area.spaces.active.region_3d.view_location=(9,3,1.7)
                area.spaces.active.region_3d.view_distance=24
    target=Vector((0,-.2,1.55))
    scene.camera.location=target+Vector((6,-9,5.7))
    scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    for _,_,group in entries[1:]:
        for obj in group:obj.hide_render=True
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Ceramic-Village.blend'))
    (ROOT/'assets.json').write_text(json.dumps({'house_scale_in_game':2.45,'village_layout_scale':2.5,'assets':[name for name,_,_ in entries]},indent=2))
    for index,(name,title,objects) in enumerate(entries):
        if selected is not None and name not in selected:continue
        for obj in comparison:obj.hide_render=True
        for _,_,group in entries:
            for obj in group:obj.hide_render=True
        for obj in objects:obj.hide_render=False
        root=objects[0].parent
        center=root.location+Vector((0,0,1.7 if index<8 else .9))
        softbox=bpy.data.objects['Large warm softbox']
        softbox.location=center+Vector((-3,-4,6))
        softbox.rotation_euler=(center-softbox.location).to_track_quat('-Z','Y').to_euler()
        scene.camera.location=center+Vector((6,-9,5.7))
        scene.camera.rotation_euler=(center-scene.camera.location).to_track_quat('-Z','Y').to_euler()
        scene.camera.data.ortho_scale=6.0 if index<6 else 5.2 if name in ('pine','round-tree') else 3.9
        scene.render.filepath=str(ROOT/(name+'.png'))
        bpy.ops.render.render(write_still=True)
    if selected is not None:
        print('CERAMIC_ASSETS_COMPLETE',len(entries),flush=True)
        return
    for _,_,group in entries:
        for obj in group:obj.hide_render=True
    for obj in entries[0][2]+comparison:obj.hide_render=False
    target=Vector((0,-.2,1.55))
    scene.camera.location=target+Vector((6,-9,5.7))
    scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    scene.camera.data.ortho_scale=5.8
    softbox.location=target+Vector((-3,-4,6))
    softbox.rotation_euler=(target-softbox.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(ROOT/'house-character-scale.png')
    bpy.ops.render.render(write_still=True)
    print('CERAMIC_ASSETS_COMPLETE',len(entries),flush=True)


if __name__=='__main__':main()
