"""Author the reference-inspired village house and export its actual game mesh."""
from pathlib import Path
from math import pi, sin, cos
import json
import struct

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

OUT=Path(__file__).resolve().parent
RUNTIME=OUT.parents[1]/'SimpleGame/Assets/Environment'
MATERIALS={}


def material(name,color,roughness=.78):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*color,1)
    m.use_nodes=True
    bs=m.node_tree.nodes.get('Principled BSDF')
    bs.inputs['Base Color'].default_value=(*color,1)
    bs.inputs['Roughness'].default_value=roughness
    noise=m.node_tree.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value=170
    bump=m.node_tree.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.10
    bump.inputs['Distance'].default_value=.004
    m.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
    m.node_tree.links.new(bump.outputs['Normal'],bs.inputs['Normal'])
    MATERIALS[name]=m


def finish(obj,name,mat,bevel=.012):
    obj.name=name
    obj.data.materials.append(MATERIALS[mat])
    if bevel:
        mod=obj.modifiers.new('Soft miniature edges','BEVEL')
        mod.width=bevel
        mod.segments=3
        normals=obj.modifiers.new('Weighted corner normals','WEIGHTED_NORMAL')
        normals.keep_sharp=True
    return obj


def box(name,p,size,mat,bevel=.012):
    bpy.ops.mesh.primitive_cube_add(size=1,location=p)
    obj=bpy.context.object
    obj.scale=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    return finish(obj,name,mat,bevel)


def mesh(name,vertices,faces,mat,bevel=.008):
    data=bpy.data.meshes.new(name)
    data.from_pydata(vertices,[],faces)
    data.update()
    obj=bpy.data.objects.new(name,data)
    bpy.context.collection.objects.link(obj)
    return finish(obj,name,mat,bevel)


def line(name,points,width,mat):
    curve=bpy.data.curves.new(name,'CURVE')
    curve.dimensions='3D'
    curve.bevel_depth=width
    curve.bevel_resolution=2
    poly=curve.splines.new('POLY')
    poly.points.add(len(points)-1)
    for point,co in zip(poly.points,points):point.co=(*co,1)
    obj=bpy.data.objects.new(name,curve)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(MATERIALS[mat])
    return obj


def roof(name,a,b,c,d):
    # A shallow solid panel gives the eave thickness seen in the reference.
    vertices=[a,b,c,d]+[(x,y,z-.052) for x,y,z in (a,b,c,d)]
    return mesh(name,vertices,[(0,1,2,3),(7,6,5,4),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)],'Roof')


def window(x,y,z,width=.24,height=.58,side=False):
    radius=width/2
    spring=z+height-radius
    def position(u,v,offset=0):
        return (x+offset,y+u,v) if side else (x+u,y-offset,v)
    outline=[position(-radius,z),position(radius,z)]
    outline += [position(radius*cos(t),spring+radius*sin(t)) for t in np.linspace(0,pi,17)]
    obj=mesh('Inset arched glass',outline,[tuple(range(len(outline)))],'Glass',0)
    solid=obj.modifiers.new('Glass thickness','SOLIDIFY');solid.thickness=.012
    line('Arched timber window surround',[position(-radius,z,.009),position(radius,z,.009)] +
         [position(radius*cos(t),spring+radius*sin(t),.009) for t in np.linspace(0,pi,25)]+[position(-radius,z,.009)],.018,'Window frame')
    line('Window centre mullion',[position(0,z+.015,.016),position(0,z+height-.018,.016)],.008,'Window frame')
    for v in (z+.20,z+.38):
        line('Window horizontal mullion',[position(-radius+.018,v,.016),position(radius-.018,v,.016)],.007,'Window frame')


def build():
    material('Plaster',(.70,.69,.53))
    material('Trim',(.53,.36,.105))
    material('Roof',(.34,.047,.085),.67)
    material('Tile seam',(.40,.067,.10),.76)
    material('Window frame',(.13,.12,.071))
    material('Glass',(.69,.76,.70),.38)
    material('Door',(.19,.17,.087))
    material('Door panel',(.15,.14,.071))
    material('Brass',(.51,.35,.09),.40)
    material('Chimney cavity',(.08,.075,.045))
    material('Bush',(.25,.47,.067))
    box('Two storey plaster walls',(0,0,1.30),(2.62,1.90,2.60),'Plaster',.025)
    box('Ochre foundation',(0,0,.105),(2.70,1.98,.21),'Trim')
    box('Continuous first floor cornice',(0,0,1.29),(2.73,2.01,.135),'Trim')
    box('Eave apron',(0,0,2.55),(2.72,2.0,.105),'Trim')
    for x in (-1.31,1.31):
        mesh('Plaster gable',[(x,-.95,2.58),(x,.95,2.58),(x,0,3.43)],[(0,1,2)],'Plaster',0)
    roof('Front pitched roof',(-1.52,-1.14,2.58),(1.52,-1.14,2.58),(1.52,0,3.53),(-1.52,0,3.53))
    roof('Rear pitched roof',(-1.52,0,3.53),(1.52,0,3.53),(1.52,1.14,2.58),(-1.52,1.14,2.58))
    for x in (-1.52,1.52):
        line('Ochre gable fascia',[(x,-1.14,2.55),(x,0,3.50),(x,1.14,2.55)],.027,'Trim')
    line('Roof ridge cap',[(-1.53,0,3.55),(1.53,0,3.55)],.030,'Roof')
    for x in np.arange(-1.42,1.50,.175):
        for side in (-1,1):
            if side<0 and abs(x)<.66:continue
            line('Fine roof tile joint',[(x,0,3.536),(x,side*1.14,2.588)],.0028,'Tile seam')
    # Projecting central bay rises into a cross gable above the entrance.
    box('Central entrance bay',(0,-.99,1.31),(1.0,.40,2.62),'Plaster',.012)
    box('Bay foundation',(0,-1.00,.105),(1.08,.43,.21),'Trim')
    box('Bay floor cornice',(0,-1.015,1.29),(1.11,.46,.135),'Trim')
    mesh('Central bay gable',[(-.50,-1.195,2.61),(.50,-1.195,2.61),(0,-1.195,3.19)],[(0,1,2)],'Plaster',0)
    roof('Central gable left',(-.65,-1.37,2.59),(0,-1.37,3.29),(0,.02,3.29),(-.65,.02,2.59))
    roof('Central gable right',(0,-1.37,3.29),(.65,-1.37,2.59),(.65,.02,2.59),(0,.02,3.29))
    line('Bay ochre fascia',[(-.65,-1.385,2.56),(0,-1.385,3.26),(.65,-1.385,2.56)],.030,'Trim')
    line('Bay ridge cap',[(0,-1.39,3.305),(0,.02,3.305)],.024,'Roof')
    for x in (-1.0,.98):
        for z in (.38,1.69):window(x,-.962,z,.235,.59)
    window(0,-1.201,1.77,.30,.74)
    for y in (-.48,.46):
        for z in (.38,1.69):window(1.321,y,z,.25,.59,True)
    box('Entrance door',(0,-1.215,.59),(.53,.049,1.13),'Door',.009)
    for x in (-.285,.285):box('Door stone jamb',(x,-1.225,.59),(.068,.065,1.17),'Trim')
    box('Door lintel',(0,-1.226,1.174),(.64,.07,.08),'Trim')
    box('Doorstep',(0,-1.30,.045),(.72,.35,.09),'Trim')
    for x in (-.127,.127):
        for z in (.37,.83):box('Recessed wooden door panel',(x,-1.246,z),(.18,.014,.34),'Door panel',.008)
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=6,radius=.020,location=(.16,-1.274,.60))
    finish(bpy.context.object,'Door handle','Brass',0)
    box('Cream chimney',(-.91,.21,3.46),(.30,.34,.75),'Plaster')
    box('Chimney neck band',(-.91,.21,3.81),(.35,.39,.055),'Trim')
    for x,y,w,d in ((-.91-.18,.21,.07,.48),(-.91+.18,.21,.07,.48),(-.91,.21-.205,.29,.07),(-.91,.21+.205,.29,.07)):
        box('Open chimney rim',(x,y,3.88),(w,d,.105),'Trim',.009)
    box('Recessed chimney opening',(-.91,.21,3.835),(.29,.33,.014),'Chimney cavity',0)
    for side in (-1,1):
        for j,(radius,z) in enumerate(((.18,.17),(.14,.36),(.095,.51))):
            bpy.ops.mesh.primitive_uv_sphere_add(segments=20,ring_count=12,location=(side*.94,-1.12,z))
            obj=bpy.context.object;obj.scale=(radius,radius,radius*.82)
            bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
            finish(obj,'Rounded entry shrub','Bush',0)
            for p in obj.data.polygons:p.use_smooth=True


def export(name='house',objects=None):
    deps=bpy.context.evaluated_depsgraph_get()
    records=[];positions=[];faces=[];offset=0
    for obj in objects if objects is not None else list(bpy.context.scene.objects):
        if obj.type not in ('MESH','CURVE'):continue
        me=bpy.data.meshes.new_from_object(obj.evaluated_get(deps),depsgraph=deps)
        me.transform(obj.matrix_world);me.calc_loop_triangles()
        positions.extend([v.co[:] for v in me.vertices])
        faces.extend([tuple(offset+i for i in t.vertices) for t in me.loop_triangles])
        offset+=len(me.vertices);records.append((obj,me))
    tree=BVHTree.FromPolygons(positions,faces,all_triangles=True)
    rays=[Vector((cos(i*2.39996)*.7,sin(i*2.39996)*.7,.7)) for i in range(6)]
    rows=[];indices=[];cache={};ao_cache={}
    for obj,me in records:
        bs=obj.data.materials[0].node_tree.nodes.get('Principled BSDF')
        rgb=bs.inputs['Base Color'].default_value[:3];rough=bs.inputs['Roughness'].default_value
        for tri in me.loop_triangles:
            if tri.area<1e-10:continue
            for li in tri.loops:
                vertex=me.vertices[me.loops[li].vertex_index];p=vertex.co
                n=me.corner_normals[li].vector.normalized()
                if n.length<.5:n=tri.normal.normalized()
                key=tuple(round(v/.025) for v in p)+tuple(round(v*3) for v in n)
                if key not in ao_cache:
                    rot=Vector((0,0,1)).rotation_difference(n);occlusion=0
                    for ray in rays:
                        hit,_,_,distance=tree.ray_cast(p+n*.004,rot@ray,.20)
                        if hit is not None:occlusion+=1-distance/.20
                    ao_cache[key]=max(.48,1-occlusion/len(rays)*.65)
                row=(*p,*n,*rgb,bs.inputs['Metallic'].default_value,rough,ao_cache[key],float(obj.get('joint',0)))
                if row not in cache:cache[row]=len(rows);rows.append(row)
                indices.append(cache[row])
        bpy.data.meshes.remove(me)
    RUNTIME.mkdir(parents=True,exist_ok=True)
    path=RUNTIME/(name+'.mch')
    with path.open('wb') as f:
        f.write(struct.pack('<4I',0x3448434D,1,len(rows),len(indices)))
        f.write(np.asarray(rows,dtype='<f4').tobytes());f.write(np.asarray(indices,dtype='<u4').tobytes())
    stats_name='mesh-stats.json' if name=='house' else name+'-stats.json'
    (OUT/stats_name).write_text(json.dumps({'vertices':len(rows),'triangles':len(indices)//3},indent=2))
    print('HOUSE_EXPORTED',len(rows),len(indices)//3,flush=True)
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects if objects is not None else list(bpy.context.scene.objects):
        if obj.type in ('MESH','CURVE'):obj.select_set(True)
    glb_name='VillageHouse.glb' if name=='house' else name+'.glb'
    bpy.ops.export_scene.gltf(filepath=str(OUT/glb_name),use_selection=True,export_format='GLB')


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    build();export()
    s=bpy.context.scene
    floor=box('Studio floor',(0,0,-.075),(200,200,.10),'Plaster',0)
    floor.hide_set(True)
    s.world=bpy.data.worlds.new('Warm studio');s.world.use_nodes=True
    s.world.node_tree.nodes.get('Background').inputs['Color'].default_value=(.65,.69,.72,1)
    s.world.node_tree.nodes.get('Background').inputs['Strength'].default_value=.55
    light=bpy.data.lights.new('Large softbox','AREA');light.energy=430;light.size=5
    obj=bpy.data.objects.new('Large softbox',light);s.collection.objects.link(obj);obj.location=(-3,-4,7)
    obj.rotation_euler=(Vector((0,0,1.8))-obj.location).to_track_quat('-Z','Y').to_euler()
    cam=bpy.data.cameras.new('House camera');cam.type='ORTHO';cam.ortho_scale=5.4
    obj=bpy.data.objects.new('House camera',cam);s.collection.objects.link(obj);obj.location=(6,-9,6)
    obj.rotation_euler=(Vector((0,0,1.78))-obj.location).to_track_quat('-Z','Y').to_euler();s.camera=obj
    s.render.engine='CYCLES';s.cycles.samples=32
    s.render.resolution_x=1100;s.render.resolution_y=1100
    s.render.filepath=str(OUT/'house-preview.png')
    s.view_settings.view_transform='AgX'
    for screen in bpy.data.screens:
        for area in screen.areas:
            if area.type=='VIEW_3D':
                space=area.spaces.active
                space.shading.type='MATERIAL'
                space.region_3d.view_location=(0,0,1.8)
                space.region_3d.view_distance=6.5
                space.region_3d.view_rotation=obj.rotation_euler.to_quaternion()
                space.region_3d.view_perspective='ORTHO'
    bpy.context.preferences.filepaths.save_version=0
    bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'VillageHouse.blend'))
    bpy.ops.render.render(write_still=True)


if __name__=='__main__':main()
