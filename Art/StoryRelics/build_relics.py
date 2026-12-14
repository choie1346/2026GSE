"""Editable village quest props: three inscribed name stones and a hollow bell.

All ornaments, inscriptions, and the bell's inner wall are real mesh geometry.
Run from the repository root with .venv-art/Scripts/python.
"""
from pathlib import Path
from math import pi, sin, cos
import json
import sys

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT.parent / 'VillageDetails'))
import bpy
import build_details as d
h = d.h
box, cyl, ball, ring = d.box, d.cylinder, d.sphere, d.ring
ASSETS = ('name-stone-el', 'name-stone-an', 'name-stone-ri', 'village-bell')


def stone_outline(name, points, depth, material, bevel=.035):
    n = len(points)
    vertices = [(x, y, z) for y in (-depth / 2, depth / 2) for x, z in points]
    # Outline is counter-clockwise in x/z; front normal faces negative Y.
    faces = [tuple(range(n)), tuple(range(2 * n - 1, n - 1, -1))]
    faces += [(i, n+i, n+(i+1) % n, (i+1) % n) for i in range(n)]
    return h.mesh(name, vertices, faces, material, bevel)


def inscription(letter):
    curve = bpy.data.curves.new('Carved Korean name ' + letter, 'FONT')
    curve.body = letter
    curve.font = bpy.data.fonts.load('C:/Windows/Fonts/malgunbd.ttf', check_existing=True)
    curve.align_x = 'CENTER'; curve.align_y = 'CENTER'
    curve.size = .68; curve.extrude = .009; curve.bevel_depth = .0025; curve.bevel_resolution = 1
    obj = bpy.data.objects.new('Raised silver name glyph ' + letter, curve)
    bpy.context.collection.objects.link(obj)
    obj.location = (0, -.185, .98); obj.rotation_euler.x = pi / 2
    obj.data.materials.append(h.MATERIALS['Silver'])
    bpy.ops.object.select_all(action='DESELECT');obj.select_set(True);bpy.context.view_layer.objects.active = obj
    bpy.ops.object.convert(target='MESH')
    return bpy.context.object


def name_stone(letter, variant):
    before = set(bpy.context.scene.objects)
    cyl('Walkable octagonal stone footing', (0, 0, .065), .70, .13, 'Stone', vertices=8)
    cyl('Gold line in the lower step', (0, 0, .142), .60, .024, 'Gold', vertices=8)
    cyl('Raised octagonal socket', (0, 0, .185), .55, .065, 'PaleStone', vertices=8)
    points = [(-.49, .23), (.49, .23), (.49, 1.35), (.33, 1.59), (0, 1.77), (-.33, 1.59), (-.49, 1.35)]
    stone_outline('Weathered teal memorial stone', points, .30, 'Stone', .045)
    inset = [(-.39, .43), (.39, .43), (.39, 1.31), (.25, 1.49), (0, 1.63), (-.25, 1.49), (-.39, 1.31)]
    face = stone_outline('Recessed dark inscription field', inset, .026, 'Teal', .016);face.location.y = -.154
    h.line('Fine raised brass memorial border', [(x, -.178, z) for x,z in inset+[inset[0]]], .012, 'Gold')
    inscription(letter)
    # A tiny moonstone and three distinct physical finials identify the siblings.
    ball('Moonstone inlay', (0, -.19, 1.46), (.070, .022, .084), 'Moonlight')
    for side in (-1, 1):
        h.line('Lower leaf engraving', [(side*.08,-.183,.59),(side*.19,-.185,.62),(side*.28,-.182,.73)], .010, 'Gold')
        ball('Small leaf relief', (side*.19,-.19,.65), (.054,.012,.023), 'Gold')
    for j in range(variant+1):
        ball('Memory bead', ((j-variant*.5)*.10,-.18,1.25), (.021,.012,.021), 'Moonlight')
    # Shallow fractures and moss stay around the edges, clear of the Korean glyph.
    h.line('Weathered upper crack', [(.43,.02,1.38),(.39,-.08,1.29),(.44,-.15,1.21)], .008, 'ShadowStone')
    for j in range(4):
        a=j*1.7+variant*.45
        ball('Moss on the stone footing', (cos(a)*.53,sin(a)*.40,.19), (.12,.075,.027), 'Moss')
    for j in range(3):
        x=-.36+j*.36
        ball('Old chisel marks', (x,.155,.72+j*.18), (.046,.015,.012), 'PaleStone')
    return list(set(bpy.context.scene.objects)-before)


def hollow_bell():
    # Closed cross-section includes outer shoulder, inner wall and open mouth lip.
    profile = [(.72,1.10),(.72,1.16),(.61,1.24),(.51,1.52),(.43,1.88),(.37,2.13),(.26,2.28),(.12,2.33),
               (.09,2.24),(.21,2.19),(.29,2.06),(.35,1.84),(.43,1.50),(.53,1.23),(.63,1.12)]
    count=48; vertices=[(r*cos(2*pi*i/count),r*sin(2*pi*i/count),z) for r,z in profile for i in range(count)]
    faces=[]
    for j in range(len(profile)):
        for i in range(count):
            k=(i+1)%count;n=(j+1)%len(profile)
            faces.append((j*count+i,j*count+k,n*count+k,n*count+i))
    obj=h.mesh('Hollow cast bronze bell with inner wall',vertices,faces,'Bronze',0)
    for f in obj.data.polygons:f.use_smooth=True


def village_bell():
    before=set(bpy.context.scene.objects)
    box('Walkable limestone bell terrace',(0,0,.075),(3.25,1.65,.15),'PaleStone',.045)
    for side in (-1,1):
        box('Pedestal under timber post',(side*1.16,0,.27),(.48,.61,.24),'Stone',.045)
        box('Carved oak bell post',(side*1.16,0,1.73),(.23,.29,2.72),'Oak',.045)
        for z in (.56,2.91):box('Brass post binding',(side*1.16,0,z),(.26,.32,.10),'Bronze',.015)
        h.line('Diagonal timber brace',[(side*1.16,0,2.30),(side*.55,0,3.02)],.085,'Oak')
        ball('Post fastening stud',(side*1.16,-.17,2.63),(.04,.025,.04),'Gold')
    box('Oak bell lintel',(0,0,3.03),(2.85,.36,.26),'Oak',.05)
    box('Deep teal gable face',(0,0,3.32),(2.91,.24,.39),'Teal',.035)
    h.roof('Patinated copper front roof',(-1.66,-.85,3.30),(1.66,-.85,3.30),(1.66,0,3.98),(-1.66,0,3.98))
    h.roof('Patinated copper rear roof',(-1.66,0,3.98),(1.66,0,3.98),(1.66,.85,3.30),(-1.66,.85,3.30))
    h.line('Gilded roof ridge',[(-1.70,0,4.00),(1.70,0,4.00)],.035,'Gold')
    for x in (-1.64,1.64):h.line('Curved roof edge',[(x,-.87,3.29),(x,0,3.99),(x,.87,3.29)],.035,'Bronze')
    for i in range(9):
        x=-1.44+i*.36
        for side in (-1,1):h.line('Individual copper tile seam',[(x,0,3.997),(x,side*.84,3.317)],.009,'RoofLight')
    box('Moon crest backing',(0,-.155,3.41),(.47,.07,.35),'Oak',.025)
    for j in range(20):
        a=.45+j*(2*pi-1.15)/19
        ball('Crescent crest relief',(.13*cos(a),-.207,3.42+.13*sin(a)),(.026,.013,.026),'Gold')
    h.line('Bell hanger',[(0,0,3.04),(0,0,2.60)],.048,'Bronze')
    ring('Forged suspension loop',(0,0,2.51),.14,.043,'Bronze').rotation_euler.x=pi/2
    hollow_bell()
    for z,radius,tube in ((1.12,.72,.035),(1.26,.60,.018),(1.77,.45,.014),(2.14,.35,.019)):
        ring('Cast ornamental bell ring',(0,0,z),radius,tube,'Gold')
    h.line('Clapper stem',[(0,0,2.21),(0,0,1.11)],.030,'ShadowStone')
    ball('Visible bronze clapper',(0,0,1.04),(.11,.11,.14),'Gold')
    for j in range(8):
        a=j*pi/4;path=[]
        for k in range(10):
            t=k/9;angle=a+.13*sin(t*pi*2);r=.565-.145*t
            path.append((r*cos(angle),r*sin(angle),1.34+t*.60))
        h.line('Cast leaf motif on bronze',path,.011,'Gold')
    h.line('Braided ringing rope',[(.17,-.05,2.72),(.74,-.12,2.64),(.82,-.20,1.70),(.83,-.22,.62)],.025,'Rope')
    ring('Rope hand loop',(.83,-.22,.51),.095,.022,'Rope').rotation_euler.x=pi/2
    for side in (-1,1):
        ball('Moss at pedestal',(side*1.37,.19,.16),(.17,.11,.028),'Moss')
    return list(set(bpy.context.scene.objects)-before)


def main():
    ROOT.mkdir(parents=True,exist_ok=True);h.OUT=ROOT;h.RUNTIME=ROOT.parents[1]/'SimpleGame/Assets/Environment'
    bpy.ops.wm.read_factory_settings(use_empty=True)
    palette={'Stone':((.32,.44,.44),.79,0),'PaleStone':((.57,.62,.58),.82,0),
             'ShadowStone':((.09,.17,.17),.88,0),'Teal':((.08,.23,.25),.52,0),
             'Oak':((.29,.14,.065),.65,0),'Gold':((.85,.59,.20),.32,.65),
             'Silver':((.75,.91,.87),.34,.45),'Bronze':((.64,.36,.12),.36,.72),
             'Roof':((.10,.30,.31),.51,.22),'RoofLight':((.25,.46,.45),.55,.12),
             'Moonlight':((.42,.84,.87),.28,.25),'Moss':((.24,.39,.22),.9,0),'Rope':((.60,.45,.24),.94,0)}
    for name,(color,rough,metal) in palette.items():
        h.material(name,color,rough);bs=h.MATERIALS[name].node_tree.nodes.get('Principled BSDF');bs.inputs['Metallic'].default_value=metal
    specs=[]
    for index,name in enumerate(ASSETS):
        objects=name_stone(('엘','안','리')[index],index) if index<3 else village_bell()
        h.export(name,objects)
        specs.append({'name':name,'glyph':('엘','안','리')[index] if index<3 else None,
                      'parts':sorted(obj.name for obj in objects),'ground_split_z':.23 if index<3 else .17,
                      **json.loads((ROOT/(name+'-stats.json')).read_text())})
        group=bpy.data.objects.new(name,None);bpy.context.collection.objects.link(group)
        for obj in objects:obj.parent=group
        group.location=(index*4,0,0)
    bpy.context.preferences.filepaths.save_version=0
    bpy.context.preferences.filepaths.file_preview_type='NONE'
    bpy.ops.wm.save_as_mainfile(filepath=str(ROOT/'Story-Relics.blend'))
    (ROOT/'assets.json').write_text(json.dumps({'style':'moonlit teal stone, silver names and antique bronze bell','assets':specs},ensure_ascii=False,indent=2)+'\n',encoding='utf-8')
    print('STORY_RELICS_COMPLETE',len(specs),flush=True)


if __name__=='__main__':main()
